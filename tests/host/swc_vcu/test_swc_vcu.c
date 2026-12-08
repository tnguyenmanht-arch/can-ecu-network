/*
 * test_swc_vcu.c — Unit test SWC VCU (ECU1) trên PC, không cần board.
 * Kết quả mong đợi tính từ docs/ecu1-vcu-spec.md (công thức mục 5, bảng mục 6, Bảng A),
 * KHÔNG chép từ SwcVcu.c. Mỗi test ghi mã yêu cầu (V-xx) để truy vết.
 * Chạy: make -C tests/host/swc_vcu run
 */
#include <stdio.h>
#include <string.h>
#include "SwcVcu.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* Số từ spec mục 5 — viết lại ở đây, không include từ code */
#define SPEC_DT        0.01f
#define SPEC_ROLL      0.15f
#define SPEC_AERO      0.0012f
#define SPEC_BRAKE     6.0f
#define TOL_KMH        0.002f      /* sai số cho phép khi so tốc độ tính tay (km/h) */

static SwcVcu_InType  s_in;
static SwcVcu_OutType s_out;
static int g_level_sna = 0;        /* số lượt VCU gửi DoorWarnLevel ngoài 0..3 (phải = 0) */
static int g_steps = 0;

static void run(int n)
{
    int i;
    for (i = 0; i < n; i++)
    {
        SwcVcu_Step(&s_in, &s_out);
        g_steps++;
        if (s_out.doorWarnLevel > VCU_DWL_UNKNOWN) { g_level_sna++; }
    }
}

/* Bật nguồn: chưa có khung nào. COM trả timeout và giá trị ban đầu = SNA (Com_Init). */
static void reset(void)
{
    SwcVcu_Init();
    memset(&s_in, 0, sizeof(s_in));
    s_in.accelSt = RTE_E_MAX_AGE_EXCEEDED; s_in.accel = 255;
    s_in.brakeSt = RTE_E_MAX_AGE_EXCEEDED; s_in.brake = 0;
    s_in.gearSt  = RTE_E_MAX_AGE_EXCEEDED; s_in.gear  = 7;
    s_in.bodySt  = RTE_E_MAX_AGE_EXCEEDED; s_in.doors = 0U;
}

/* ECU2 gửi khung Pedal hợp lệ. 255 / 7 = SNA -> Rte_Read trả RTE_E_INVALID. */
static void pedal(int32_t accel, int32_t brake, int32_t gear)
{
    s_in.accelSt = (accel == 255) ? RTE_E_INVALID : RTE_E_OK; s_in.accel = accel;
    s_in.brakeSt = RTE_E_OK;                                   s_in.brake = brake;
    s_in.gearSt  = (gear == 7) ? RTE_E_INVALID : RTE_E_OK;     s_in.gear  = gear;
}

/* Mất khung Pedal quá 100 ms: COM báo timeout, bộ đệm giữ giá trị cũ */
static void pedal_lost(void)
{
    s_in.accelSt = RTE_E_MAX_AGE_EXCEEDED;
    s_in.brakeSt = RTE_E_MAX_AGE_EXCEEDED;
    s_in.gearSt  = RTE_E_MAX_AGE_EXCEEDED;
}

static void body(uint8_t doors) { s_in.bodySt = RTE_E_OK; s_in.doors = doors; }
static void body_lost(void)     { s_in.bodySt = RTE_E_MAX_AGE_EXCEEDED; }

/* Gạt khoá điện và giữ 50 ms (5 lượt) */
static void ign(int on)
{
    if (on) { s_in.pinsLow |= VCU_IN_IGN; } else { s_in.pinsLow &= (uint8_t)~VCU_IN_IGN; }
    run(5);
}

/* Bấm K1 50 ms rồi thả 50 ms */
static void k1_click(void)
{
    s_in.pinsLow |= VCU_IN_K1;              run(5);
    s_in.pinsLow &= (uint8_t)~VCU_IN_K1;    run(5);
}

/* Khoá điện ON, đạp phanh, bấm K1 -> READY; rồi nhả phanh, ga 0, cài D */
static void go_ready(void)
{
    reset();
    body(0U);
    pedal(0, 1, VCU_GEAR_P);
    ign(1);
    k1_click();
    pedal(0, 0, VCU_GEAR_D);
    run(1);
}

/* Đạp ga 100 % ở số gear cho tới khi tốc độ ≥ kmh */
static void drive_to(float kmh, int32_t gear)
{
    int i;
    pedal(200, 0, gear);
    for (i = 0; i < 100000 && s_out.speedKmh < kmh; i++) { run(1); }
}

/* Một bước trôi tự do (không kéo, không phanh) theo spec mục 5, tính bằng km/h */
static float coast_kmh(float kmh)
{
    float v = kmh / 3.6f;
    v -= (SPEC_ROLL + SPEC_AERO * v * v) * SPEC_DT;
    if (v < 0.0f) { v = 0.0f; }
    return v * 3.6f;
}

static float absf(float x) { return (x < 0.0f) ? -x : x; }

/* ---------------------------------------------------------------- */

/* UT-VCU-01: bật nguồn — số P, đứng yên, khoá điện OFF, mất Pedal và Body (COM coi chưa nhận = mất),
 * Bảng A = Unknown ngay lượt đầu, SOC 80 % -> 390 V. (spec 6.3, 6.4, mục 5) */
static void test_boot(void)
{
    reset(); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_P);
    CHECK(s_out.vehicleSpeed == 0 && s_out.motorRpm == 0);
    CHECK(s_out.ignitionOn == 0U && s_out.readyState == 0U);
    CHECK(s_out.pedalLost == 1U && s_out.bodyLost == 1U);
    CHECK(s_out.doorWarnLevel == VCU_DWL_UNKNOWN);
    CHECK(s_out.ledWarn == 1U && s_out.buzzer == 0U);
    CHECK(s_out.soc == 160);            /* 80 % / 0,5 */
    CHECK(s_out.battVoltage == 3900);   /* 350 + 0,5·80 = 390,0 V */
    CHECK(s_out.lowBattWarn == 0U);
}

/* UT-VCU-02 (V-10): khoá điện chống dội 50 ms cả hai chiều; nảy giữa chừng thì đếm lại */
static void test_ignition(void)
{
    reset(); body(0U);
    s_in.pinsLow = VCU_IN_IGN; run(4); CHECK(s_out.ignitionOn == 0U);   /* 40 ms: chưa */
    run(1);                            CHECK(s_out.ignitionOn == 1U);   /* 50 ms: ON */
    s_in.pinsLow = 0U;         run(4); CHECK(s_out.ignitionOn == 1U);
    run(1);                            CHECK(s_out.ignitionOn == 0U);   /* OFF cũng sau 50 ms */
    /* nảy: 30 ms thấp, 10 ms cao, 40 ms thấp -> chưa ON; thêm 10 ms -> ON */
    s_in.pinsLow = VCU_IN_IGN; run(3);
    s_in.pinsLow = 0U;         run(1);
    s_in.pinsLow = VCU_IN_IGN; run(4); CHECK(s_out.ignitionOn == 0U);
    run(1);                            CHECK(s_out.ignitionOn == 1U);
}

/* UT-VCU-03 (V-11): vào / ra READY */
static void test_ready(void)
{
    reset(); body(0U); pedal(0, 0, VCU_GEAR_P);
    ign(1);
    k1_click();                        CHECK(s_out.readyState == 0U);   /* thiếu phanh: bỏ qua */
    pedal(0, 1, VCU_GEAR_P);
    s_in.pinsLow |= VCU_IN_K1; run(4); CHECK(s_out.readyState == 0U);   /* K1 mới 40 ms */
    run(1);                            CHECK(s_out.readyState == 1U);   /* 50 ms: READY */
    run(20);                           CHECK(s_out.readyState == 1U);   /* giữ K1 không đảo lại */
    s_in.pinsLow &= (uint8_t)~VCU_IN_K1; run(5);
    k1_click();                        CHECK(s_out.readyState == 0U);   /* đứng yên: K1 ra READY */
    pedal(0, 0, VCU_GEAR_P);
    k1_click();                        CHECK(s_out.readyState == 0U);
    /* K1 nảy: 30 ms nhấn, 10 ms thả, 40 ms nhấn -> chưa; thêm 10 ms -> READY */
    pedal(0, 1, VCU_GEAR_P);
    s_in.pinsLow |= VCU_IN_K1;             run(3);
    s_in.pinsLow &= (uint8_t)~VCU_IN_K1;   run(1);
    s_in.pinsLow |= VCU_IN_K1;             run(4); CHECK(s_out.readyState == 0U);
    run(1);                                        CHECK(s_out.readyState == 1U);
    s_in.pinsLow &= (uint8_t)~VCU_IN_K1;   run(5);
    /* khoá điện OFF -> ra READY; K1 lúc OFF bị bỏ qua */
    ign(0);                            CHECK(s_out.readyState == 0U);
    k1_click();                        CHECK(s_out.readyState == 0U);
}

/* UT-VCU-04 (V-11, biên 1 km/h): bấm K1 lúc ≥ 1 km/h bị bỏ qua, < 1 km/h thì ra READY */
static void test_ready_1kmh(void)
{
    go_ready();
    drive_to(3.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_D);
    while (s_out.speedKmh >= 1.04f) { run(1); }        /* 5 lượt nhấn mất ~0,027 km/h */
    s_in.pinsLow |= VCU_IN_K1; run(4);
    CHECK(s_out.speedKmh >= 1.0f);                     /* điều kiện của phép thử: sườn nhấn lúc ≥ 1 km/h */
    run(1);                            CHECK(s_out.readyState == 1U);
    s_in.pinsLow &= (uint8_t)~VCU_IN_K1; run(5);
    while (s_out.speedKmh >= 1.0f) { run(1); }
    CHECK(s_out.speedKmh > 0.95f);                     /* vừa xuống dưới 1 km/h */
    k1_click();                        CHECK(s_out.readyState == 0U);
}

/* UT-VCU-05 (V-01): tăng tốc tính tay; ga lớn tăng nhanh hơn; P, N, chưa READY thì ga không tác dụng */
static void test_accel(void)
{
    float s50, s100;
    go_ready();
    CHECK(s_out.readyState == 1U && s_out.gearActual == VCU_GEAR_D);
    pedal(200, 0, VCU_GEAR_D);
    run(1);  /* v = 0 + 3,0·0,01 = 0,03 m/s = 0,108 km/h (lúc v = 0 chưa có cản lăn) */
    CHECK(s_out.vehicleSpeed == 11);
    CHECK(s_out.motorRpm == 9);                        /* 80 × 0,108 = 8,64 */
    run(1);  /* v = 0,03 + (3 − 0,15 − 0,0012·0,03²)·0,01 = 0,0585 m/s = 0,2106 km/h */
    CHECK(s_out.vehicleSpeed == 21);

    go_ready(); pedal(100, 0, VCU_GEAR_D); run(1);
    CHECK(s_out.vehicleSpeed == 5);                    /* 1,5·0,01 m/s = 0,054 km/h */
    run(99); s50 = s_out.speedKmh;
    go_ready(); pedal(200, 0, VCU_GEAR_D); run(100); s100 = s_out.speedKmh;
    CHECK(s100 > s50 && s50 > 0.0f);

    /* N và P: ga không tác dụng */
    go_ready(); pedal(0, 0, VCU_GEAR_N); run(1); CHECK(s_out.gearActual == VCU_GEAR_N);
    pedal(200, 0, VCU_GEAR_N); run(100);   CHECK(s_out.vehicleSpeed == 0);
    pedal(0, 0, VCU_GEAR_P); run(1);       CHECK(s_out.gearActual == VCU_GEAR_P);
    pedal(200, 0, VCU_GEAR_P); run(100);   CHECK(s_out.vehicleSpeed == 0);

    /* chưa READY (khoá điện ON, số D): ga không tác dụng */
    reset(); body(0U); pedal(0, 0, VCU_GEAR_D); ign(1);
    pedal(200, 0, VCU_GEAR_D); run(100);
    CHECK(s_out.readyState == 0U && s_out.gearActual == VCU_GEAR_D && s_out.vehicleSpeed == 0);
}

/* UT-VCU-06 (V-01): nhả ga thì chậm dần theo cản; phanh giảm nhanh hơn đúng 6 m/s²; phanh thắng ga */
static void test_decel_brake(void)
{
    float before;
    go_ready(); drive_to(36.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_D);
    before = s_out.speedKmh; run(1);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);
    before = s_out.speedKmh; pedal(0, 1, VCU_GEAR_D); run(1);
    CHECK(absf(s_out.speedKmh - (coast_kmh(before) - SPEC_BRAKE * SPEC_DT * 3.6f)) < TOL_KMH);
    /* phanh thắng ga: ga 100 % + phanh -> giảm như chỉ phanh, không có lực kéo */
    before = s_out.speedKmh; pedal(200, 1, VCU_GEAR_D); run(1);
    CHECK(absf(s_out.speedKmh - (coast_kmh(before) - SPEC_BRAKE * SPEC_DT * 3.6f)) < TOL_KMH);
    run(1000);                         CHECK(s_out.vehicleSpeed == 0);  /* không âm */
    run(100);                          CHECK(s_out.vehicleSpeed == 0);  /* đứng yên: ga + phanh không chạy */
}

/* UT-VCU-07 (V-01, V-03): tốc độ tối đa D 150 km/h ↔ 12000 rpm; R 20 km/h ↔ −1600 rpm */
static void test_vmax(void)
{
    go_ready(); pedal(200, 0, VCU_GEAR_D); run(6000);   /* 60 s ga hết cỡ */
    CHECK(s_out.vehicleSpeed == 15000);
    CHECK(s_out.motorRpm == 12000);
    go_ready(); pedal(0, 0, VCU_GEAR_R); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_R);
    pedal(200, 0, VCU_GEAR_R); run(1);
    CHECK(s_out.vehicleSpeed == 5);                     /* R kéo 0,5·3 = 1,5 m/s² -> 0,054 km/h */
    CHECK(s_out.motorRpm == -4);                        /* −80 × 0,054 = −4,32 */
    run(3000);
    CHECK(s_out.vehicleSpeed == 2000);
    CHECK(s_out.motorRpm == -1600);
}

/* UT-VCU-08 (V-02, spec 6.3): xe đang tiến */
static void test_gear_forward(void)
{
    reset(); run(1);                   CHECK(s_out.gearActual == VCU_GEAR_P);   /* khởi động P */
    body(0U);
    pedal(0, 0, VCU_GEAR_D); run(1);   CHECK(s_out.gearActual == VCU_GEAR_D);   /* đứng yên, không cần READY */
    pedal(0, 0, VCU_GEAR_R); run(1);   CHECK(s_out.gearActual == VCU_GEAR_R);
    pedal(0, 0, VCU_GEAR_N); run(1);   CHECK(s_out.gearActual == VCU_GEAR_N);
    pedal(0, 0, VCU_GEAR_P); run(1);   CHECK(s_out.gearActual == VCU_GEAR_P);

    go_ready(); drive_to(10.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_R); run(1);   CHECK(s_out.gearActual == VCU_GEAR_D);   /* D→R khi chạy: giữ */
    pedal(0, 0, VCU_GEAR_P); run(1);   CHECK(s_out.gearActual == VCU_GEAR_D);   /* vào P khi chạy: giữ */
    pedal(0, 0, VCU_GEAR_N); run(1);   CHECK(s_out.gearActual == VCU_GEAR_N);   /* N: luôn */
    pedal(0, 0, VCU_GEAR_R); run(1);   CHECK(s_out.gearActual == VCU_GEAR_N);   /* lách qua N: chặn */
    CHECK(s_out.motorRpm > 0);
    pedal(0, 0, VCU_GEAR_D); run(1);   CHECK(s_out.gearActual == VCU_GEAR_D);   /* cùng chiều: được */
}

/* UT-VCU-09 (V-02, V-03, spec 6.3): xe đang lùi; chặn lách qua N; dấu rpm theo chiều chạy */
static void test_gear_reverse(void)
{
    float prev = 0.0f;
    int ok_block = 1, switched = 0;
    go_ready();
    pedal(0, 0, VCU_GEAR_R); run(1);   CHECK(s_out.gearActual == VCU_GEAR_R);
    drive_to(5.0f, VCU_GEAR_R);
    pedal(0, 0, VCU_GEAR_D); run(1);   CHECK(s_out.gearActual == VCU_GEAR_R);   /* R→D khi lùi: giữ */
    CHECK(s_out.motorRpm < 0);
    pedal(0, 0, VCU_GEAR_N); run(1);   CHECK(s_out.gearActual == VCU_GEAR_N);
    CHECK(s_out.motorRpm < 0);                                                  /* trôi lùi ở N: rpm âm */
    CHECK(absf((float)s_out.motorRpm + 80.0f * s_out.speedKmh) <= 0.5f);
    /* gạt D và giữ: còn ≥ 1 km/h thì vẫn N; lượt đầu tiên tốc độ trước đó < 1 km/h thì vào D */
    pedal(0, 0, VCU_GEAR_D);
    while (!switched && s_out.speedKmh > 0.0f)
    {
        prev = s_out.speedKmh; run(1);
        if (s_out.gearActual == VCU_GEAR_D) { switched = 1; CHECK(prev < 1.0f); }
        else if (prev < 1.0f)               { ok_block = 0; break; }
    }
    CHECK(switched == 1 && ok_block == 1);
    /* Quyết định 08/12 (a): đổi chiều lùi -> tiến thì tốc độ = 0 (trước 08/12: còn ~0,99 km/h, rpm dương) */
    CHECK(s_out.vehicleSpeed == 0 && s_out.motorRpm == 0);
}

/* UT-VCU-10 (V-02, biên 1 km/h): vào P chỉ khi tốc độ < 1 km/h */
static void test_gear_p_1kmh(void)
{
    float prev = 0.0f;
    int bad = 0, got = 0, i;
    go_ready(); drive_to(2.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_P);
    for (i = 0; i < 2000 && !got; i++)
    {
        prev = s_out.speedKmh; run(1);
        if (s_out.gearActual == VCU_GEAR_P) { got = 1; if (prev >= 1.0f) { bad = 1; } }
        else if (prev < 1.0f)               { bad = 1; }
    }
    CHECK(got == 1 && bad == 0);
    CHECK(prev > 0.99f);                                /* chuyển đúng sát biên, không trễ */
}

/* UT-VCU-11 (V-02, tiêm lỗi): Gear SNA hoặc mất Pedal thì giữ số */
static void test_gear_hold(void)
{
    go_ready();
    pedal(0, 0, 7); run(3);            CHECK(s_out.gearActual == VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_R); pedal_lost(); run(15);
    CHECK(s_out.gearActual == VCU_GEAR_D && s_out.pedalLost == 1U);
    pedal(0, 0, VCU_GEAR_R); run(1);   CHECK(s_out.gearActual == VCU_GEAR_R);   /* có lại, đứng yên */
    /* Gear = 4, 5, 6: DBC không định nghĩa, Rte_Read_Gear vẫn trả RTE_E_OK (chỉ 7 là SNA).
     * Quyết định #1 (08/12): coi như SNA, giữ số cũ — kể cả lúc đứng yên (mọi số khác đều được vào). */
    pedal(0, 0, 4); run(3);            CHECK(s_out.gearActual == VCU_GEAR_R);
    pedal(0, 0, 5); run(3);            CHECK(s_out.gearActual == VCU_GEAR_R);
    pedal(0, 0, 6); run(3);            CHECK(s_out.gearActual == VCU_GEAR_R);
    pedal(0, 0, VCU_GEAR_N); run(1);   CHECK(s_out.gearActual == VCU_GEAR_N);   /* số hợp lệ vẫn vào được */
}

/* UT-VCU-12 (V-04): pin giảm theo % ga × thời gian; điện áp 350–400 V */
static void test_battery(void)
{
    go_ready(); pedal(200, 0, VCU_GEAR_D); run(1000);           /* 10 s ga 100 % */
    CHECK(absf(s_out.socPct - (80.0f - 0.05f * 10.0f)) < 0.01f); /* 79,5 % */
    CHECK(s_out.soc == 159);
    go_ready(); pedal(100, 0, VCU_GEAR_D); run(1000);           /* 10 s ga 50 % */
    CHECK(absf(s_out.socPct - 79.75f) < 0.01f);
    pedal(0, 0, VCU_GEAR_D); run(500);                          /* nhả ga: không tụt */
    CHECK(absf(s_out.socPct - 79.75f) < 0.01f);
    pedal(200, 1, VCU_GEAR_D); run(500);                        /* phanh thắng ga: không tụt */
    CHECK(absf(s_out.socPct - 79.75f) < 0.01f);

    reset();
    SwcVcu_TestSetSoc(0.0f);   run(1); CHECK(s_out.battVoltage == 3500 && s_out.soc == 0);
    SwcVcu_TestSetSoc(100.0f); run(1); CHECK(s_out.battVoltage == 4000 && s_out.soc == 200);
    SwcVcu_TestSetSoc(50.0f);  run(1); CHECK(s_out.battVoltage == 3750 && s_out.soc == 100);
    go_ready(); SwcVcu_TestSetSoc(0.001f); pedal(200, 0, VCU_GEAR_D); run(100);
    CHECK(s_out.socPct == 0.0f && s_out.soc == 0);              /* không âm */
}

/* UT-VCU-13 (V-04, biên 20 / 22 %): LowBattWarn có vùng trễ */
static void test_lowbatt(void)
{
    reset();
    SwcVcu_TestSetSoc(20.0f);  run(1); CHECK(s_out.lowBattWarn == 0U);   /* đúng 20 %: chưa < 20 */
    SwcVcu_TestSetSoc(19.99f); run(1); CHECK(s_out.lowBattWarn == 1U);
    SwcVcu_TestSetSoc(21.0f);  run(1); CHECK(s_out.lowBattWarn == 1U);   /* trong vùng trễ: giữ */
    SwcVcu_TestSetSoc(22.0f);  run(1); CHECK(s_out.lowBattWarn == 1U);   /* đúng 22 %: chưa > 22 */
    SwcVcu_TestSetSoc(22.01f); run(1); CHECK(s_out.lowBattWarn == 0U);
    SwcVcu_TestSetSoc(21.0f);  run(1); CHECK(s_out.lowBattWarn == 0U);   /* từ trên xuống vùng trễ: giữ 0 */
}

/* UT-VCU-14 (V-08, tiêm lỗi): mất Pedal khi đang chạy */
static void test_pedal_lost(void)
{
    float before;
    int i, coasting = 1;
    go_ready(); drive_to(20.0f, VCU_GEAR_D);
    pedal(200, 1, VCU_GEAR_D); pedal_lost();            /* bộ đệm còn Brake = 1 cũ: phải bị bỏ qua */
    before = s_out.speedKmh; run(1);
    CHECK(s_out.pedalLost == 1U);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);   /* chậm dần, không kéo, không phanh gấp */
    run(50);
    CHECK(s_out.readyState == 1U && s_out.gearActual == VCU_GEAR_D);  /* không ra READY, giữ số */
    /* Pedal có lại với ga 100 %: chưa có tác dụng cho tới khi ga về 0 một lần */
    pedal(200, 0, VCU_GEAR_D);
    for (i = 0; i < 50; i++)
    {
        before = s_out.speedKmh; run(1);
        if (absf(s_out.speedKmh - coast_kmh(before)) >= TOL_KMH) { coasting = 0; }
    }
    CHECK(coasting == 1 && s_out.pedalLost == 0U);
    pedal(0, 0, VCU_GEAR_D);   run(1);
    pedal(200, 0, VCU_GEAR_D); before = s_out.speedKmh; run(1);
    CHECK(s_out.speedKmh > before);                     /* đã nạp lại: tăng tốc */

    /* mất Pedal lúc đứng: Brake cũ = 1 không được tính -> K1 không vào READY */
    reset(); body(0U); pedal(0, 1, VCU_GEAR_P); ign(1); pedal_lost();
    k1_click(); CHECK(s_out.readyState == 0U && s_out.pedalLost == 1U);
}

/* UT-VCU-15 (V-08, tiêm lỗi): ga SNA — ga = 0 nhưng PedalLost = 0; phanh vẫn tác dụng */
static void test_accel_sna(void)
{
    float before;
    go_ready(); drive_to(20.0f, VCU_GEAR_D);
    pedal(255, 0, VCU_GEAR_D);
    before = s_out.speedKmh; run(1);
    CHECK(s_out.pedalLost == 0U);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);
    before = s_out.speedKmh; pedal(255, 1, VCU_GEAR_D); run(1);
    CHECK(absf(s_out.speedKmh - (coast_kmh(before) - SPEC_BRAKE * SPEC_DT * 3.6f)) < TOL_KMH);
    before = s_out.speedKmh; pedal(200, 0, VCU_GEAR_D); run(1);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);    /* hết SNA, chưa về 0: chưa kéo */
    pedal(0, 0, VCU_GEAR_D); run(1);
    before = s_out.speedKmh; pedal(200, 0, VCU_GEAR_D); run(1);
    CHECK(s_out.speedKmh > before);

    /* khởi động: khung Pedal đầu tiên đã có ga 100 % -> chưa tác dụng cho tới khi về 0 */
    reset(); body(0U); pedal(200, 1, VCU_GEAR_P); ign(1); k1_click();
    pedal(200, 0, VCU_GEAR_D); run(100);
    CHECK(s_out.readyState == 1U && s_out.vehicleSpeed == 0);
}

/* UT-VCU-16 (V-10): khoá điện OFF khi đang chạy -> ra READY, ga hết tác dụng, xe trôi */
static void test_ign_off_driving(void)
{
    float before;
    go_ready(); drive_to(20.0f, VCU_GEAR_D);
    s_in.pinsLow &= (uint8_t)~VCU_IN_IGN; run(4);
    CHECK(s_out.readyState == 1U);
    run(1);
    CHECK(s_out.ignitionOn == 0U && s_out.readyState == 0U);
    before = s_out.speedKmh; run(1);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);    /* vẫn đạp ga 100 % mà không kéo */
}

/* UT-VCU-17 (Bảng A, V-09): bật nguồn / mất ECU3 -> Unknown, LED 0,5 Hz (1 s bật, 1 s tắt), buzzer im */
static void test_unknown(void)
{
    int i, on = 0, buz = 0, first_off = -1;
    reset();
    for (i = 0; i < 200; i++)
    {
        run(1);
        CHECK(s_out.doorWarnLevel == VCU_DWL_UNKNOWN && s_out.bodyLost == 1U);
        if (s_out.ledWarn) { on++; } else if (first_off < 0) { first_off = i; }
        if (s_out.buzzer)  { buz++; }
    }
    CHECK(on == 100 && buz == 0 && first_off == 100);
    body(0U); run(1);                  CHECK(s_out.doorWarnLevel == VCU_DWL_OFF && s_out.ledWarn == 0U);
    /* khoá điện OFF, cửa mở, mất ECU3 -> vẫn Unknown (dòng 1 thắng) */
    body(VCU_DOOR_RR); run(1);         CHECK(s_out.doorWarnLevel == VCU_DWL_OFF);
    body_lost(); run(1);               CHECK(s_out.doorWarnLevel == VCU_DWL_UNKNOWN);
    CHECK(s_out.ignitionOn == 0U && s_out.ledWarn == 1U && s_out.buzzer == 0U);
}

/* UT-VCU-18 (Bảng A, V-06, V-07, biên 3 km/h và 2 km/h): Reminder -> Warning -> Reminder */
static void test_warning_band(void)
{
    int i, bad = 0, entered = -1, buzzer_mismatch = 0, on = 0, phase_bad = 0;
    go_ready();
    body(VCU_DOOR_FL); run(1);
    CHECK(s_out.doorWarnLevel == VCU_DWL_REMINDER && s_out.ledWarn == 1U && s_out.buzzer == 0U);
    run(100);                          CHECK(s_out.ledWarn == 1U && s_out.buzzer == 0U);   /* sáng liền */

    /* tăng tốc qua 2–3 km/h: Reminder (chưa > 3); lượt đầu tiên > 3 km/h: Warning, còi + LED bật ngay */
    pedal(200, 0, VCU_GEAR_D);
    for (i = 0; i < 2000 && entered < 0; i++)
    {
        run(1);
        if (s_out.speedKmh > 3.0f)
        {
            entered = i;
            CHECK(s_out.doorWarnLevel == VCU_DWL_WARNING && s_out.buzzer == 1U && s_out.ledWarn == 1U);
        }
        else if (s_out.doorWarnLevel != VCU_DWL_REMINDER) { bad = 1; }
    }
    CHECK(entered > 0 && bad == 0);

    /* nhịp 2 Hz: 25 lượt bật, 25 lượt tắt, còi cùng pha LED (đã chạy lượt 0 của pha bật) */
    pedal(10, 0, VCU_GEAR_D);
    for (i = 1; i < 100; i++)
    {
        run(1);
        if (s_out.buzzer != s_out.ledWarn) { buzzer_mismatch++; }
        if (s_out.ledWarn) { on++; }
        if (((i % 50) < 25) != (s_out.ledWarn == 1U)) { phase_bad++; }
    }
    CHECK(buzzer_mismatch == 0 && phase_bad == 0 && on == 49);

    /* chạy lên 10 km/h rồi trôi xuống: ≥ 2 km/h giữ Warning, lượt đầu < 2 km/h về Reminder */
    drive_to(10.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_D);
    bad = 0;
    for (i = 0; i < 5000; i++)
    {
        run(1);
        if (s_out.speedKmh >= 2.0f) { if (s_out.doorWarnLevel != VCU_DWL_WARNING) { bad = 1; } }
        else { CHECK(s_out.doorWarnLevel == VCU_DWL_REMINDER && s_out.buzzer == 0U); break; }
    }
    CHECK(bad == 0 && s_out.speedKmh > 1.99f);
}

/* UT-VCU-19 (Bảng A, V-06): đóng cửa / mất ECU3 khi đang Warning; Warning không cần khoá điện */
static void test_warning_exit(void)
{
    go_ready(); drive_to(10.0f, VCU_GEAR_D);
    body(VCU_DOOR_FR); run(1);         CHECK(s_out.doorWarnLevel == VCU_DWL_WARNING);
    body(0U); run(1);                  /* mọi cửa đóng: tắt ngay lượt này (≤ 200 ms) */
    CHECK(s_out.doorWarnLevel == VCU_DWL_OFF && s_out.buzzer == 0U && s_out.ledWarn == 0U);
    body(VCU_DOOR_RL); run(1);         CHECK(s_out.doorWarnLevel == VCU_DWL_WARNING);
    body_lost(); run(1);               /* mất ECU3: Unknown thắng, còi im */
    CHECK(s_out.doorWarnLevel == VCU_DWL_UNKNOWN && s_out.buzzer == 0U && s_out.ledWarn == 1U);

    /* khoá điện OFF khi đang 10 km/h, cửa mở: vẫn Warning; xuống < 2 km/h thì Off (không Reminder) */
    go_ready(); drive_to(10.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_D); ign(0);
    body(VCU_DOOR_FL); run(1);
    CHECK(s_out.ignitionOn == 0U && s_out.doorWarnLevel == VCU_DWL_WARNING && s_out.buzzer == 1U);
    while (s_out.speedKmh >= 2.0f) { run(1); }
    CHECK(s_out.doorWarnLevel == VCU_DWL_OFF && s_out.ledWarn == 0U);
}

/* Trôi ở số N (ga 0) cho tới khi tốc độ < kmh */
static void coast_n_below(float kmh)
{
    int i;
    pedal(0, 0, VCU_GEAR_N);
    for (i = 0; i < 100000 && s_out.speedKmh >= kmh; i++) { run(1); }
}

/* UT-VCU-20 (V-02, V-03, spec 6.3, quyết định 08/12 a): đổi chiều chạy thì tốc độ = 0;
 * vào lại số cùng chiều thì KHÔNG đặt lại tốc độ */
static void test_dir_change_zero(void)
{
    float before;

    /* Ca đúng: trôi tiến ở N, xuống dưới 1 km/h, gạt R -> R, tốc độ 0, rpm 0 (không phải −79) */
    go_ready(); drive_to(3.0f, VCU_GEAR_D);
    coast_n_below(1.0f);
    CHECK(s_out.speedKmh > 0.9f && s_out.gearActual == VCU_GEAR_N);   /* điều kiện phép thử: còn ~0,99 km/h */
    pedal(0, 0, VCU_GEAR_R); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_R);
    CHECK(s_out.vehicleSpeed == 0 && s_out.motorRpm == 0);
    run(10);                           CHECK(s_out.vehicleSpeed == 0);   /* ga 0: đứng yên, không trôi tiếp */

    /* Biên 1 km/h: lượt trước còn ≥ 1 km/h thì R bị chặn, tốc độ KHÔNG bị đặt 0 */
    go_ready(); drive_to(3.0f, VCU_GEAR_D);
    pedal(0, 0, VCU_GEAR_N);
    while (s_out.speedKmh >= 1.01f) { run(1); }
    CHECK(s_out.speedKmh >= 1.0f);
    before = s_out.speedKmh;
    pedal(0, 0, VCU_GEAR_R); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_N);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);           /* vẫn trôi như thường */

    /* Cùng chiều: trôi tiến ở N dưới 1 km/h, gạt D -> D, tốc độ trôi tiếp (không về 0) */
    go_ready(); drive_to(3.0f, VCU_GEAR_D);
    coast_n_below(1.0f);
    before = s_out.speedKmh;
    pedal(0, 0, VCU_GEAR_D); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_D);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH && s_out.vehicleSpeed > 0);

    /* Cùng chiều lùi: R -> N -> R dưới 1 km/h không đặt lại; vào P (không đổi chiều) cũng không */
    go_ready(); pedal(0, 0, VCU_GEAR_R); run(1); drive_to(3.0f, VCU_GEAR_R);
    coast_n_below(1.0f);
    before = s_out.speedKmh;
    pedal(0, 0, VCU_GEAR_R); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_R && s_out.motorRpm < 0);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);
    before = s_out.speedKmh;
    pedal(0, 0, VCU_GEAR_P); run(1);
    CHECK(s_out.gearActual == VCU_GEAR_P);
    /* P: cản lăn + phanh 6 m/s² (spec mục 5), không đặt 0 do đổi chiều */
    CHECK(absf(s_out.speedKmh - (coast_kmh(before) - SPEC_BRAKE * SPEC_DT * 3.6f)) < TOL_KMH ||
          (s_out.vehicleSpeed == 0 && coast_kmh(before) < SPEC_BRAKE * SPEC_DT * 3.6f));
}

/* UT-VCU-21 (V-01, V-08, spec 6.3, quyết định 08/12 b): mỗi lần GearActual đổi sang D hoặc R
 * (tự vào hay gạt tay) thì ga phải về 0 một lần mới có tác dụng */
static void test_gear_rearm(void)
{
    int i, switched = 0, bad = 0;
    float before;

    /* Ca "D tự vào khi ga 100 %" (bước 4, 08/12): lùi 20 km/h, giữ ga 100 %, gạt cần R -> N -> D
     * (cần số thật luôn đi qua N) -> giữ N tới < 1 km/h rồi D tự vào */
    go_ready(); pedal(0, 0, VCU_GEAR_R); run(1); drive_to(20.0f, VCU_GEAR_R);
    pedal(200, 0, VCU_GEAR_N); run(1);  CHECK(s_out.gearActual == VCU_GEAR_N);
    pedal(200, 0, VCU_GEAR_D);
    for (i = 0; i < 100000 && !switched; i++)
    {
        run(1);
        if (s_out.gearActual == VCU_GEAR_D) { switched = 1; }
        else if (s_out.gearActual != VCU_GEAR_N) { bad = 1; }
    }
    CHECK(switched == 1 && bad == 0);
    CHECK(s_out.vehicleSpeed == 0);                                        /* (a) */
    run(500);                                                              /* 5 s giữ ga 100 % */
    CHECK(s_out.gearActual == VCU_GEAR_D && s_out.readyState == 1U);
    CHECK(s_out.vehicleSpeed == 0);                                        /* (b): không tăng */
    pedal(150, 0, VCU_GEAR_D); run(100);
    CHECK(s_out.vehicleSpeed == 0);                                        /* ga đổi nhưng chưa về 0 */
    pedal(0, 0, VCU_GEAR_D); run(1);                                       /* về 0 một lần */
    pedal(200, 0, VCU_GEAR_D); run(1);
    CHECK(s_out.vehicleSpeed == 11);                                       /* như UT-VCU-05: 0,108 km/h */

    /* Gạt tay N -> D khi đứng yên, ga đang 100 %: ga chưa tác dụng */
    go_ready(); pedal(0, 0, VCU_GEAR_N); run(1);
    pedal(200, 0, VCU_GEAR_N); run(10);
    pedal(200, 0, VCU_GEAR_D); run(1);  CHECK(s_out.gearActual == VCU_GEAR_D);
    run(200);                           CHECK(s_out.vehicleSpeed == 0);
    pedal(0, 0, VCU_GEAR_D); run(1);
    pedal(200, 0, VCU_GEAR_D); run(1);  CHECK(s_out.vehicleSpeed == 11);

    /* Gạt tay N -> R, ga đang 100 %: ga chưa tác dụng; về 0 rồi đạp -> lùi (0,054 km/h, rpm −4) */
    go_ready(); pedal(0, 0, VCU_GEAR_N); run(1);
    pedal(200, 0, VCU_GEAR_N); run(10);
    pedal(200, 0, VCU_GEAR_R); run(200); CHECK(s_out.gearActual == VCU_GEAR_R && s_out.vehicleSpeed == 0);
    pedal(0, 0, VCU_GEAR_R); run(1);
    pedal(200, 0, VCU_GEAR_R); run(1);  CHECK(s_out.vehicleSpeed == 5 && s_out.motorRpm == -4);

    /* Biên: gạt D đúng lượt ga = 0 -> lượt sau đạp ga là có tác dụng ngay (không trễ thêm lượt) */
    go_ready(); pedal(0, 0, VCU_GEAR_N); run(1);
    pedal(0, 0, VCU_GEAR_D); run(1);    CHECK(s_out.gearActual == VCU_GEAR_D);
    pedal(200, 0, VCU_GEAR_D); run(1);  CHECK(s_out.vehicleSpeed == 11);

    /* Cùng chiều đang chạy: D -> N -> D ở 30 km/h, giữ ga 100 % -> vào D nhưng chỉ trôi */
    go_ready(); drive_to(30.0f, VCU_GEAR_D);
    pedal(200, 0, VCU_GEAR_N); run(1);  CHECK(s_out.gearActual == VCU_GEAR_N);
    before = s_out.speedKmh;
    pedal(200, 0, VCU_GEAR_D); run(1);  CHECK(s_out.gearActual == VCU_GEAR_D);
    CHECK(absf(s_out.speedKmh - coast_kmh(before)) < TOL_KMH);             /* không kéo */
    run(100);                           CHECK(s_out.speedKmh < before);
    pedal(0, 0, VCU_GEAR_D); run(1);
    before = s_out.speedKmh;
    pedal(200, 0, VCU_GEAR_D); run(1);  CHECK(s_out.speedKmh > before);    /* có tác dụng lại */

    /* Giữ nguyên D (không đổi số) thì ga giữ liên tục vẫn có tác dụng: không hạ cờ mỗi lượt */
    go_ready(); pedal(200, 0, VCU_GEAR_D); run(100);
    before = s_out.speedKmh; run(100);  CHECK(s_out.speedKmh > before && before > 0.0f);
}

int main(void)
{
    test_boot();
    test_ignition();
    test_ready();
    test_ready_1kmh();
    test_accel();
    test_decel_brake();
    test_vmax();
    test_gear_forward();
    test_gear_reverse();
    test_gear_p_1kmh();
    test_gear_hold();
    test_battery();
    test_lowbatt();
    test_pedal_lost();
    test_accel_sna();
    test_ign_off_driving();
    test_unknown();
    test_warning_band();
    test_warning_exit();
    test_dir_change_zero();
    test_gear_rearm();
    CHECK(g_level_sna == 0);           /* không lượt nào gửi DoorWarnLevel = SNA (spec 6.4) */

    printf("SwcVcu: %d/%d kiem tra dat (21 nhom test, %d luot Step)\n", g_check - g_fail, g_check, g_steps);
    return (g_fail == 0) ? 0 : 1;
}
