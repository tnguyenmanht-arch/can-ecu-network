/*
 * SwcPedal.c — Logic SWC bàn đạp + cần số của ECU2. Xem SwcPedal.h.
 *
 * ===== Ga (AccelPedal_pct) =====
 * Mạch: 3V3 — 560 Ω — biến trở 10 kΩ — 560 Ω — GND, con trượt -> PA1, 100 kΩ + tụ từ PA1 xuống GND.
 * Đo thật 23/11 (tests/target/ecu2_io_check): nhả hết 203 (164 mV), đạp hết 3873 (3121 mV).
 *
 *   ADC < 100         -> SNA ngay   (đứt dây con trượt hoặc phía 3V3: trở 100 kΩ kéo PA1 về ~0 V)
 *   100 ..  299       -> 0 %        (vùng chết dưới)
 *   300 .. 3750       -> 0..200 thô (tuyến tính, × 0,5 % = 0..100 %)
 *   3751 .. 4000      -> 200 (100 %) (vùng chết trên)
 *   ADC > 4000        -> SNA ngay   (con trượt chạm 3V3)
 *
 * Vì sao 300 và 3750 chứ không lấy sát số đo 203 / 3873:
 *   biến trở than thông dụng sai số ±20 % (ví dụ Bourns PTV09: ±20 %). Biến trở 8 kΩ (−20 %) cho
 *   hai đầu 560/9120 = 6,1 % (≈ 251) và 8560/9120 = 93,9 % (≈ 3845); 12 kΩ (+20 %) cho 4,3 % (≈ 175)
 *   và 95,7 % (≈ 3920). Ngưỡng 300 / 3750 đảm bảo với mọi biến trở trong dải đó, nhả hết đọc đúng 0 %
 *   và đạp hết đọc đúng 100 % (đổi biến trở hay sang PCB không phải chỉnh lại).
 * Vì sao lỗi 100 / 4000: nằm giữa dải hợp lệ thấp nhất (175) và 0 V, giữa cao nhất (3920) và 4095.
 * Lỗi báo NGAY 1 lần đọc (an toàn trước), hết lỗi phải 3 lần đọc liên tiếp (30 ms) mới tin lại.
 * Giới hạn đã biết: hở phía GND của biến trở (đứt 560 Ω dưới) KHÔNG phát hiện được — PA1 lên ~90 %.
 *   Một rãnh biến trở thì không phân biệt được với đạp ga thật; xe thật dùng 2 rãnh. ECU1 cần quy tắc
 *   "phanh thắng ga" (Brake = 1 thì bỏ ga).
 *
 * ===== Phanh (Brake) =====
 * Chống dội: nhận trạng thái mới khi 3 lần đọc liên tiếp (30 ms) giống nhau. DBC: không có SNA.
 *
 * ===== Số (Gear) =====
 * Chống dội 30 ms trên cả mẫu 4 bit (DBC: "doc on dinh >= 20 ms moi doi"). Sau chống dội:
 *   đúng 1 chân thấp -> số tương ứng
 *   >= 2 chân thấp   -> SNA ngay (chập dây / công tắc hỏng)
 *   0 chân thấp      -> GIỮ số hợp lệ cuối thêm tối đa 300 ms rồi mới SNA.
 * Lý do giữ 300 ms: RS26 ngắt trước rồi mới nối, giữa 2 nấc không chân nào thấp; xoay tay chậm
 *   khoảng này dài hơn 30 ms (thấy ở ecu2_io_check: gear = 7 thoáng qua). 300 ms là lựa chọn thiết kế
 *   của dự án (không lấy từ tiêu chuẩn): đủ cho 1 lần xoay tay qua 1 nấc, vẫn ngắn để đứt dây được báo
 *   SNA nhanh. Lúc khởi động chưa có số hợp lệ nào -> 0 chân thấp là SNA ngay.
 */
#include "SwcPedal.h"

/* ---- Ngưỡng ga (thô ADC 12 bit), lý do ở đầu file ---- */
#define ACCEL_FAULT_LOW     100U
#define ACCEL_ADC_0PCT      300U
#define ACCEL_ADC_100PCT    3750U
#define ACCEL_FAULT_HIGH    4000U
#define ACCEL_RAW_MAX       200U     /* 100 % / 0,5 % */
#define ACCEL_RECOVER_N     3U       /* số lần đọc tốt liên tiếp để hết SNA */

/* ---- Chống dội và giữ số ---- */
#define DEBOUNCE_N          3U       /* 3 × 10 ms = 30 ms */
#define GEAR_HOLD_MS        300U

typedef struct
{
    uint8_t stable;      /* giá trị đã chốt */
    uint8_t last;        /* giá trị đọc lần trước */
    uint8_t count;       /* số lần liên tiếp đọc được 'last' */
    uint8_t settled;     /* 1 = đã có giá trị chốt đầu tiên */
} Debounce;

static Debounce s_dbBrake;
static Debounce s_dbGear;
static uint8_t  s_accelGood;     /* số lần đọc ga hợp lệ liên tiếp (bão hoà ở ACCEL_RECOVER_N) */
static uint8_t  s_gearLast;      /* số hợp lệ gần nhất, PEDAL_GEAR_SNA nếu chưa có */
static uint16_t s_gearNoneMs;    /* đã ở trạng thái "0 chân thấp" bao lâu */

static void debounce_reset(Debounce *d)
{
    d->stable = 0U; d->last = 0U; d->count = 0U; d->settled = 0U;
}

static void debounce_step(Debounce *d, uint8_t raw)
{
    if ((d->count > 0U) && (raw == d->last))
    {
        if (d->count < DEBOUNCE_N) { d->count++; }
    }
    else
    {
        d->last  = raw;
        d->count = 1U;
    }
    if (d->count >= DEBOUNCE_N)
    {
        d->stable  = raw;
        d->settled = 1U;
    }
}

/* ADC -> thô 0..200, hoặc 255 khi lỗi */
static uint8_t accel_step(uint16_t adc)
{
    uint32_t v;

    if ((adc < ACCEL_FAULT_LOW) || (adc > ACCEL_FAULT_HIGH))
    {
        s_accelGood = 0U;                    /* lỗi: SNA ngay, đếm lại từ đầu */
        return PEDAL_ACCEL_SNA;
    }
    if (s_accelGood < ACCEL_RECOVER_N)
    {
        s_accelGood++;
        if (s_accelGood < ACCEL_RECOVER_N)
        {
            return PEDAL_ACCEL_SNA;          /* chưa đủ 3 lần tốt liên tiếp */
        }
    }

    if (adc <= ACCEL_ADC_0PCT)   { return 0U; }
    if (adc >= ACCEL_ADC_100PCT) { return (uint8_t)ACCEL_RAW_MAX; }

    /* Tuyến tính, làm tròn gần nhất: (adc − 300) × 200 / 3450 */
    v = ((uint32_t)(adc - ACCEL_ADC_0PCT) * ACCEL_RAW_MAX
         + (ACCEL_ADC_100PCT - ACCEL_ADC_0PCT) / 2U)
        / (ACCEL_ADC_100PCT - ACCEL_ADC_0PCT);
    return (uint8_t)v;
}

static uint8_t gear_step(uint8_t lowBits)
{
    uint8_t b;

    debounce_step(&s_dbGear, (uint8_t)(lowBits & 0x0FU));
    if (s_dbGear.settled == 0U)
    {
        return PEDAL_GEAR_SNA;               /* mới khởi động, chưa đọc ổn định */
    }

    b = s_dbGear.stable;
    switch (b)
    {
        case 0x1U: s_gearLast = PEDAL_GEAR_P; s_gearNoneMs = 0U; return s_gearLast;
        case 0x2U: s_gearLast = PEDAL_GEAR_R; s_gearNoneMs = 0U; return s_gearLast;
        case 0x4U: s_gearLast = PEDAL_GEAR_N; s_gearNoneMs = 0U; return s_gearLast;
        case 0x8U: s_gearLast = PEDAL_GEAR_D; s_gearNoneMs = 0U; return s_gearLast;
        case 0x0U:
            /* Giữa 2 nấc: giữ số cũ tối đa GEAR_HOLD_MS */
            if (s_gearNoneMs < GEAR_HOLD_MS)
            {
                s_gearNoneMs += SWC_PEDAL_PERIOD_MS;
            }
            if (s_gearNoneMs >= GEAR_HOLD_MS)
            {
                s_gearLast = PEDAL_GEAR_SNA;  /* quá lâu: coi như đứt dây, phải về nấc hợp lệ mới hết */
            }
            return s_gearLast;
        default:
            /* >= 2 chân thấp: lỗi, SNA ngay và quên số cũ */
            s_gearLast   = PEDAL_GEAR_SNA;
            s_gearNoneMs = 0U;
            return PEDAL_GEAR_SNA;
    }
}

void SwcPedal_Init(void)
{
    debounce_reset(&s_dbBrake);
    debounce_reset(&s_dbGear);
    s_accelGood  = 0U;
    s_gearLast   = PEDAL_GEAR_SNA;
    s_gearNoneMs = 0U;
}

void SwcPedal_Step(const SwcPedal_InType *in, SwcPedal_OutType *out)
{
    if ((in == (const SwcPedal_InType *)0) || (out == (SwcPedal_OutType *)0))
    {
        return;
    }

    out->accelRaw = accel_step(in->adc);

    debounce_step(&s_dbBrake, (uint8_t)(in->brakeLow & 1U));
    out->brake = s_dbBrake.stable;           /* chưa chốt lần đầu thì vẫn 0 (không phanh) */

    out->gear = gear_step(in->gearLow);
}
