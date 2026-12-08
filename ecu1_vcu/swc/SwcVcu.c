/*
 * SwcVcu.c — Logic SWC của ECU1 VCU. Xem SwcVcu.h và docs/ecu1-vcu-spec.md.
 *
 * Thứ tự trong một lượt SwcVcu_Step (10 ms):
 *   1. Chống dội PD3, K1 (V-10, V-11): nhận mức mới khi 5 lần đọc liên tiếp (50 ms) giống nhau.
 *   2. Pedal (V-08): mất khung -> PedalLost = 1, ga = 0, Brake coi = 0. Ga SNA -> ga = 0, PedalLost = 0.
 *      Sau mỗi lần ga không hợp lệ (mất khung / SNA / lúc khởi động), ga chỉ có tác dụng lại khi
 *      AccelPedal_pct về 0 một lần ("nạp lại").
 *   3. Khoá điện, READY (V-10, V-11) — dùng tốc độ của lượt trước.
 *   4. Cài số (V-02, spec mục 6.3) — dùng tốc độ của lượt trước. Nhớ chiều chạy s_dir.
 *   5. Mô hình xe (V-01, V-03) và pin (V-04), spec mục 5.
 *   6. Mức cảnh báo cửa theo Bảng A (V-06, V-07, V-09) — dùng tốc độ VỪA tính.
 *   7. Nhịp buzzer / LED PE2, đổi sang giá trị thô.
 *
 * Toàn bộ số thực là float (FPU F407 chỉ làm float 32 bit; double sẽ chạy bằng phần mềm, rất chậm).
 */
#include "SwcVcu.h"

/* ===== Hằng số (spec mục 5; y hệt simulator/ecu_sim.py của ĐACN) ===== */
#define DT_S            0.01f      /* 10 ms */
#define A_MAX           3.0f       /* m/s², ga 100 % ở số D */
#define R_FACTOR        0.5f       /* số R kéo bằng nửa số D */
#define ROLL            0.15f      /* m/s², cản lăn (chỉ khi v > 0) */
#define AERO            0.0012f    /* 1/m, cản gió a = AERO · v² */
#define BRAKE_DECEL     6.0f       /* m/s², phanh; cũng dùng khi ở P */
#define V_MAX_D_KMH     150.0f
#define V_MAX_R_KMH     20.0f
#define K_RPM           80.0f      /* rpm mỗi km/h */
#define KMH_PER_MS      3.6f

#define SOC_INIT        80.0f      /* % */
#define DRAIN_PCT_S     0.05f      /* %/s ở ga 100 % */
#define VOLT_EMPTY      350.0f     /* V ở SOC 0 % */
#define VOLT_PER_PCT    0.5f       /* V mỗi % SOC -> 400 V ở 100 % */
#define LOW_ON_PCT      20.0f      /* LowBattWarn bật khi SOC < 20 % */
#define LOW_OFF_PCT     22.0f      /* tắt khi SOC > 22 % */

#define STOP_KMH        1.0f       /* < 1 km/h: được vào P, đổi chiều, ra khỏi READY bằng K1 */
#define WARN_ON_KMH     3.0f       /* Warning khi > 3 km/h */
#define WARN_OFF_KMH    2.0f       /* rời Warning khi < 2 km/h */

#define DEBOUNCE_N      5U         /* 5 lượt × 10 ms = 50 ms */
#define ACCEL_RAW_MAX   200        /* 100 % (thô × 0,5) */

/* Nhịp nháy, đếm bằng số lượt 10 ms (spec mục 6.4) */
#define WARN_PERIOD     50U        /* 2 Hz: 25 bật / 25 tắt */
#define UNK_PERIOD      200U       /* 0,5 Hz: 100 bật / 100 tắt */

#define DIR_FWD         0U
#define DIR_REV         1U

/* Chống dội một chân: nhận mức mới khi DEBOUNCE_N lần đọc liên tiếp giống nhau */
typedef struct
{
    uint8_t last;     /* lần đọc trước */
    uint8_t count;    /* số lần liên tiếp bằng last */
    uint8_t stable;   /* mức đã chống dội */
} Debounce;

static Debounce s_ign;
static Debounce s_k1;
static uint8_t  s_k1Prev;        /* K1 đã chống dội ở lượt trước, để bắt sườn nhấn */
static uint8_t  s_ready;
static uint8_t  s_gear;          /* GearActual */
static uint8_t  s_dir;           /* chiều chạy: DIR_FWD / DIR_REV */
static uint8_t  s_accelArmed;    /* 1 = ga đã về 0 sau lần không hợp lệ / lần vào D, R gần nhất */
static float    s_v;             /* tốc độ, m/s, luôn ≥ 0 */
static float    s_soc;           /* % */
static uint8_t  s_lowBatt;
static uint8_t  s_level;         /* DoorWarnLevel */
static uint16_t s_blink;         /* đếm lượt kể từ khi vào mức hiện tại (quay vòng theo chu kỳ nháy) */

static void debounce(Debounce *d, uint8_t raw)
{
    if (raw == d->last)
    {
        if (d->count < DEBOUNCE_N) { d->count++; }
    }
    else
    {
        d->last  = raw;
        d->count = 1U;
    }
    if (d->count >= DEBOUNCE_N) { d->stable = raw; }
}

/* Làm tròn nửa lên, đối xứng quanh 0 (tránh kéo math.h vào firmware) */
static int32_t round_f(float x)
{
    return (x >= 0.0f) ? (int32_t)(x + 0.5f) : -(int32_t)(-x + 0.5f);
}

/* Bảng cài số, spec mục 6.3. kmh = tốc độ lượt trước. */
static void change_gear(uint8_t req, float kmh)
{
    uint8_t stopped = (kmh < STOP_KMH) ? 1U : 0U;
    uint8_t ok = 0U;

    switch (req)
    {
        case VCU_GEAR_N: ok = 1U;                                              break;
        case VCU_GEAR_P: ok = stopped;                                         break;
        case VCU_GEAR_D: ok = (stopped != 0U || s_dir == DIR_FWD) ? 1U : 0U;   break;
        case VCU_GEAR_R: ok = (stopped != 0U || s_dir == DIR_REV) ? 1U : 0U;   break;
        default:         ok = 0U;                                              break;
    }
    if (ok != 0U)
    {
        uint8_t newDir = s_dir;
        if (req == VCU_GEAR_D) { newDir = DIR_FWD; }  /* chỉ D, R đổi chiều; P, N giữ nguyên */
        if (req == VCU_GEAR_R) { newDir = DIR_REV; }
        /* Quyết định 08/12 (a): đổi chiều chạy thì tốc độ = 0. Chỉ đổi được khi < 1 km/h (bảng trên),
         * nên đây là giản lược mô hình (bỏ bước nhảy < 1 km/h), tránh xe "lật chiều" tức thì */
        if (newDir != s_dir) { s_v = 0.0f; }
        /* Quyết định 08/12 (b): số kéo (D, R) vừa vào, tự vào hay gạt tay, thì ga phải về 0
         * một lần mới có tác dụng (dùng lại cơ chế V-08). Tránh xe tự lao đi khi lệnh số bị
         * chặn tự vào lúc người lái đang giữ ga */
        if (req != s_gear && (req == VCU_GEAR_D || req == VCU_GEAR_R)) { s_accelArmed = 0U; }
        s_gear = req;
        s_dir  = newDir;
    }
}

void SwcVcu_Init(void)
{
    s_ign.last = 0U; s_ign.count = 0U; s_ign.stable = 0U;
    s_k1.last  = 0U; s_k1.count  = 0U; s_k1.stable  = 0U;
    s_k1Prev     = 0U;
    s_ready      = 0U;
    s_gear       = VCU_GEAR_P;
    s_dir        = DIR_FWD;
    s_accelArmed = 0U;          /* lúc khởi động COM coi Pedal là mất -> phải thấy ga = 0 một lần */
    s_v          = 0.0f;
    s_soc        = SOC_INIT;
    s_lowBatt    = 0U;
    s_level      = VCU_DWL_OFF;
    s_blink      = 0U;
}

void SwcVcu_TestSetSoc(float socPct)
{
    s_soc = socPct;
}

void SwcVcu_Step(const SwcVcu_InType *in, SwcVcu_OutType *out)
{
    float   kmhPrev = s_v * KMH_PER_MS;   /* tốc độ lượt trước, cho READY và cài số */
    uint8_t k1Edge;
    uint8_t pedalLost;
    uint8_t brakeEff;
    uint8_t accelValid;
    uint8_t bodyLost;
    uint8_t doorOpen;
    uint8_t level;
    float   g = 0.0f;                     /* ga hiệu dụng, % */
    float   aDrive = 0.0f;
    float   aRes;
    float   vMax;
    float   kmh;
    float   rpm;

    /* 1. Chống dội PD3, K1 */
    debounce(&s_ign, ((in->pinsLow & VCU_IN_IGN) != 0U) ? 1U : 0U);
    debounce(&s_k1,  ((in->pinsLow & VCU_IN_K1)  != 0U) ? 1U : 0U);
    k1Edge   = (s_k1.stable != 0U && s_k1Prev == 0U) ? 1U : 0U;
    s_k1Prev = s_k1.stable;

    /* 2. Pedal (V-08). Ba tín hiệu cùng một PDU nên cùng mất hoặc cùng còn. */
    pedalLost = (in->accelSt == RTE_E_MAX_AGE_EXCEEDED || in->brakeSt == RTE_E_MAX_AGE_EXCEEDED ||
                 in->gearSt  == RTE_E_MAX_AGE_EXCEEDED) ? 1U : 0U;
    brakeEff  = (pedalLost == 0U && in->brakeSt == RTE_E_OK && in->brake == 1) ? 1U : 0U;
    accelValid = (pedalLost == 0U && in->accelSt == RTE_E_OK &&
                  in->accel >= 0 && in->accel <= ACCEL_RAW_MAX) ? 1U : 0U;

    /* 3. Khoá điện, READY (V-10, V-11) */
    if (s_ign.stable == 0U)
    {
        s_ready = 0U;                    /* khoá điện OFF: ra khỏi READY ở mọi tốc độ */
    }
    else if (k1Edge != 0U)
    {
        if (s_ready == 0U)
        {
            if (brakeEff != 0U) { s_ready = 1U; }        /* thiếu phanh: bỏ qua */
        }
        else if (kmhPrev < STOP_KMH)
        {
            s_ready = 0U;                                /* đang chạy (≥ 1 km/h): bỏ qua */
        }
    }

    /* 4. Cài số (V-02): Gear SNA, ngoài 0..3, hoặc mất Pedal -> giữ số cũ */
    if (pedalLost == 0U && in->gearSt == RTE_E_OK && in->gear >= 0 && in->gear <= (int32_t)VCU_GEAR_D)
    {
        change_gear((uint8_t)in->gear, kmhPrev);   /* có thể hạ s_accelArmed (quyết định 08/12 b) */
    }

    /* 4b. Nạp lại ga (V-08): đặt SAU cài số, để số vừa vào mà ga đang 0 thì có tác dụng ngay lượt này */
    if (accelValid == 0U)
    {
        s_accelArmed = 0U;               /* mất khung / SNA / ngoài dải: phải nạp lại */
    }
    else if (in->accel == 0)
    {
        s_accelArmed = 1U;               /* ga về 0 một lần: từ lượt này ga có tác dụng */
    }

    /* 5a. Ga hiệu dụng (V-01, V-08, V-10, V-11): phanh thắng ga; P, N ga không tác dụng */
    if (s_ready != 0U && accelValid != 0U && s_accelArmed != 0U && brakeEff == 0U &&
        (s_gear == VCU_GEAR_D || s_gear == VCU_GEAR_R))
    {
        g = (float)in->accel * 0.5f;
    }

    /* 5b. Tốc độ (spec mục 5) */
    if (s_gear == VCU_GEAR_D)      { aDrive = A_MAX * g / 100.0f; }
    else if (s_gear == VCU_GEAR_R) { aDrive = R_FACTOR * A_MAX * g / 100.0f; }
    aRes = AERO * s_v * s_v;
    if (s_v > 0.0f)               { aRes += ROLL; }
    if (brakeEff != 0U)           { aRes += BRAKE_DECEL; }
    if (s_gear == VCU_GEAR_P)     { aRes += BRAKE_DECEL; }
    s_v += (aDrive - aRes) * DT_S;
    if (s_v < 0.0f) { s_v = 0.0f; }
    vMax = ((s_gear == VCU_GEAR_R) ? V_MAX_R_KMH : V_MAX_D_KMH) / KMH_PER_MS;
    if (s_v > vMax) { s_v = vMax; }
    kmh = s_v * KMH_PER_MS;

    /* 5c. Vòng quay (V-03): mô-tơ nối thẳng bánh xe -> dấu theo chiều chạy, ở mọi số */
    rpm = K_RPM * kmh;
    if (s_dir == DIR_REV) { rpm = -rpm; }

    /* 5d. Pin (V-04) */
    s_soc -= DRAIN_PCT_S * (g / 100.0f) * DT_S;
    if (s_soc < 0.0f) { s_soc = 0.0f; }
    if (s_lowBatt == 0U && s_soc < LOW_ON_PCT)        { s_lowBatt = 1U; }
    else if (s_lowBatt != 0U && s_soc > LOW_OFF_PCT)  { s_lowBatt = 0U; }

    /* 6. Bảng A: kiểm từ trên xuống, dòng đúng đầu tiên thắng */
    bodyLost = (in->bodySt == RTE_E_MAX_AGE_EXCEEDED) ? 1U : 0U;
    doorOpen = (bodyLost == 0U && (in->doors & 0x0FU) != 0U) ? 1U : 0U;
    if (bodyLost != 0U)
    {
        level = VCU_DWL_UNKNOWN;                                           /* V-09 */
    }
    else if (doorOpen != 0U &&
             (kmh > WARN_ON_KMH || (s_level == VCU_DWL_WARNING && kmh >= WARN_OFF_KMH)))
    {
        level = VCU_DWL_WARNING;                                           /* V-06, không cần khoá điện */
    }
    else if (doorOpen != 0U && s_ign.stable != 0U)
    {
        level = VCU_DWL_REMINDER;                                          /* V-07 */
    }
    else
    {
        level = VCU_DWL_OFF;
    }

    /* 7. Nhịp buzzer / LED: vào mức mới thì bắt đầu ở pha BẬT (đáp ứng ≤ 200 ms của V-06) */
    if (level != s_level) { s_blink = 0U; }
    s_level = level;
    out->buzzer  = 0U;
    out->ledWarn = 0U;
    if (level == VCU_DWL_WARNING)
    {
        out->ledWarn = (s_blink < (WARN_PERIOD / 2U)) ? 1U : 0U;
        out->buzzer  = out->ledWarn;                                       /* cùng pha */
        s_blink = (uint16_t)((s_blink + 1U) % WARN_PERIOD);
    }
    else if (level == VCU_DWL_UNKNOWN)
    {
        out->ledWarn = (s_blink < (UNK_PERIOD / 2U)) ? 1U : 0U;            /* buzzer im */
        s_blink = (uint16_t)((s_blink + 1U) % UNK_PERIOD);
    }
    else if (level == VCU_DWL_REMINDER)
    {
        out->ledWarn = 1U;                                                 /* sáng liền */
    }

    /* Giá trị thô cho Rte_Write_* */
    out->vehicleSpeed  = round_f(kmh * 100.0f);
    out->motorRpm      = round_f(rpm);
    out->gearActual    = (int32_t)s_gear;
    out->ignitionOn    = s_ign.stable;
    out->readyState    = s_ready;
    out->pedalLost     = pedalLost;
    out->bodyLost      = bodyLost;
    out->doorWarnLevel = level;
    out->soc           = round_f(s_soc * 2.0f);
    out->battVoltage   = round_f((VOLT_EMPTY + VOLT_PER_PCT * s_soc) * 10.0f);
    out->lowBattWarn   = s_lowBatt;
    out->speedKmh      = kmh;
    out->socPct        = s_soc;
}
