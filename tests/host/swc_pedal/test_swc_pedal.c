/*
 * test_swc_pedal.c — Unit test SWC Pedal (ECU2) trên PC, không cần board.
 * Kiểm quy đổi ga, phát hiện lỗi dây, chống dội phanh/số, giữ số khi xoay giữa 2 nấc.
 * Chạy: make -C tests/host/swc_pedal run
 */
#include <stdio.h>
#include "SwcPedal.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static SwcPedal_InType  s_in;
static SwcPedal_OutType s_out;

/* Chạy n chu kỳ 10 ms với đầu vào hiện tại */
static void run(int n)
{
    int i;
    for (i = 0; i < n; i++) { SwcPedal_Step(&s_in, &s_out); }
}

static void reset(uint16_t adc, uint8_t brake, uint8_t gear)
{
    SwcPedal_Init();
    s_in.adc = adc; s_in.brakeLow = brake; s_in.gearLow = gear;
}

/* UT-PED-01: khởi động — ga và số là SNA cho tới khi đọc ổn định 3 lần (30 ms) */
static void test_startup(void)
{
    reset(1000, 0, 0x1);
    run(1);
    CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    CHECK(s_out.gear == PEDAL_GEAR_SNA);
    run(1);
    CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    CHECK(s_out.gear == PEDAL_GEAR_SNA);
    run(1);
    CHECK(s_out.accelRaw != PEDAL_ACCEL_SNA);
    CHECK(s_out.gear == PEDAL_GEAR_P);
}

/* UT-PED-02: quy đổi ga theo số đo thật 23/11 và hai đầu biến trở ±20 % */
static void test_accel_map(void)
{
    reset(203, 0, 0x1);  run(3);  CHECK(s_out.accelRaw == 0);     /* nhả hết, đo thật 164 mV */
    s_in.adc = 175;      run(1);  CHECK(s_out.accelRaw == 0);     /* biến trở 12 kΩ, nhả hết */
    s_in.adc = 251;      run(1);  CHECK(s_out.accelRaw == 0);     /* biến trở 8 kΩ, nhả hết */
    s_in.adc = 300;      run(1);  CHECK(s_out.accelRaw == 0);
    s_in.adc = 2025;     run(1);  CHECK(s_out.accelRaw == 100);   /* giữa dải = 50 % */
    s_in.adc = 3750;     run(1);  CHECK(s_out.accelRaw == 200);
    s_in.adc = 3845;     run(1);  CHECK(s_out.accelRaw == 200);   /* biến trở 8 kΩ, đạp hết */
    s_in.adc = 3873;     run(1);  CHECK(s_out.accelRaw == 200);   /* đạp hết, đo thật 3121 mV */
    s_in.adc = 3920;     run(1);  CHECK(s_out.accelRaw == 200);   /* biến trở 12 kΩ, đạp hết */
    s_in.adc = 317;      run(1);  CHECK(s_out.accelRaw == 1);     /* 17 × 200 / 3450 = 0,99 -> làm tròn 1 */
    s_in.adc = 308;      run(1);  CHECK(s_out.accelRaw == 0);     /* 0,46 -> 0 */
}

/* UT-PED-03: đứt dây con trượt (ADC ~0) -> SNA NGAY; cắm lại phải 3 lần tốt mới hết SNA */
static void test_accel_open_wire(void)
{
    reset(2025, 0, 0x1); run(3);  CHECK(s_out.accelRaw == 100);
    s_in.adc = 0;        run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 99;       run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 100;      run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);   /* tốt lần 1 */
                         run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);   /* tốt lần 2 */
                         run(1);  CHECK(s_out.accelRaw == 0);                 /* tốt lần 3 */
}

/* UT-PED-04: chập con trượt lên 3V3 (ADC > 4000) -> SNA ngay, KHÔNG được báo 100 % */
static void test_accel_short_high(void)
{
    reset(2025, 0, 0x1); run(3);
    s_in.adc = 4000;     run(1);  CHECK(s_out.accelRaw == 200);
    s_in.adc = 4001;     run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 4095;     run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 2025;     run(2);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
                         run(1);  CHECK(s_out.accelRaw == 100);
}

/* UT-PED-05: lỗi chập chờn: tốt 2 lần rồi lại lỗi -> đếm lại từ đầu */
static void test_accel_flicker(void)
{
    reset(2025, 0, 0x1); run(3);
    s_in.adc = 0;        run(1);
    s_in.adc = 2025;     run(2);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 0;        run(1);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
    s_in.adc = 2025;     run(2);  CHECK(s_out.accelRaw == PEDAL_ACCEL_SNA);
                         run(1);  CHECK(s_out.accelRaw == 100);
}

/* UT-PED-06: phanh — chống dội 30 ms, dội 1–2 chu kỳ không đổi trạng thái */
static void test_brake_debounce(void)
{
    reset(2025, 0, 0x1); run(5);  CHECK(s_out.brake == 0);
    s_in.brakeLow = 1;   run(2);  CHECK(s_out.brake == 0);
                         run(1);  CHECK(s_out.brake == 1);
    s_in.brakeLow = 0;   run(1);  CHECK(s_out.brake == 1);     /* dội 1 chu kỳ */
    s_in.brakeLow = 1;   run(1);  CHECK(s_out.brake == 1);
    s_in.brakeLow = 0;   run(2);  CHECK(s_out.brake == 1);     /* dội 2 chu kỳ */
    s_in.brakeLow = 1;   run(5);  CHECK(s_out.brake == 1);
    s_in.brakeLow = 0;   run(3);  CHECK(s_out.brake == 0);     /* thả thật */
}

/* UT-PED-07: đủ 4 số P R N D */
static void test_gear_decode(void)
{
    reset(2025, 0, 0x1); run(3);  CHECK(s_out.gear == PEDAL_GEAR_P);
    s_in.gearLow = 0x2;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_R);
    s_in.gearLow = 0x4;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_N);
    s_in.gearLow = 0x8;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_D);
    s_in.gearLow = 0x1;  run(2);  CHECK(s_out.gear == PEDAL_GEAR_D);   /* chưa đủ 30 ms */
                         run(1);  CHECK(s_out.gear == PEDAL_GEAR_P);
}

/* UT-PED-08: xoay giữa 2 nấc (0 chân thấp) dưới 300 ms -> giữ số cũ, KHÔNG nháy SNA */
static void test_gear_transition_hold(void)
{
    reset(2025, 0, 0x1); run(3);  CHECK(s_out.gear == PEDAL_GEAR_P);
    s_in.gearLow = 0x0;  run(25); CHECK(s_out.gear == PEDAL_GEAR_P);   /* 250 ms giữa 2 nấc */
    s_in.gearLow = 0x2;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_R);
}

/* UT-PED-09: 0 chân thấp quá lâu (đứt dây chung / nấc trống) -> SNA, về nấc hợp lệ thì hết */
static void test_gear_none_timeout(void)
{
    int i, sna_at = -1;
    reset(2025, 0, 0x8); run(3);  CHECK(s_out.gear == PEDAL_GEAR_D);
    s_in.gearLow = 0x0;
    for (i = 1; i <= 40; i++)
    {
        run(1);
        if ((sna_at < 0) && (s_out.gear == PEDAL_GEAR_SNA)) { sna_at = i; }
    }
    /* 30 ms chống dội + 300 ms giữ: SNA ở chu kỳ thứ 32 (đã ở 0 chân 320 ms) */
    CHECK(sna_at == 32);
    CHECK(s_out.gear == PEDAL_GEAR_SNA);
    s_in.gearLow = 0x4;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_N);
}

/* UT-PED-10: >= 2 chân thấp (chập) -> SNA sau chống dội, không giữ số cũ */
static void test_gear_two_pins(void)
{
    reset(2025, 0, 0x1); run(3);
    s_in.gearLow = 0x3;  run(2);  CHECK(s_out.gear == PEDAL_GEAR_P);
                         run(1);  CHECK(s_out.gear == PEDAL_GEAR_SNA);
    s_in.gearLow = 0x0;  run(10); CHECK(s_out.gear == PEDAL_GEAR_SNA);   /* không quay lại P */
    s_in.gearLow = 0xF;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_SNA);
}

/* UT-PED-11: khởi động ở nấc trống -> SNA ngay (chưa có số hợp lệ để giữ) */
static void test_gear_startup_none(void)
{
    reset(2025, 0, 0x0); run(3);  CHECK(s_out.gear == PEDAL_GEAR_SNA);
    s_in.gearLow = 0x2;  run(3);  CHECK(s_out.gear == PEDAL_GEAR_R);
}

/* UT-PED-12: bit thừa ở trên 4 bit thấp bị bỏ qua; con trỏ NULL không làm hỏng */
static void test_robust(void)
{
    reset(2025, 0, 0x14);  run(3);  CHECK(s_out.gear == PEDAL_GEAR_N);
    SwcPedal_Step((const SwcPedal_InType *)0, &s_out);
    SwcPedal_Step(&s_in, (SwcPedal_OutType *)0);
    CHECK(s_out.gear == PEDAL_GEAR_N);
}

int main(void)
{
    test_startup();
    test_accel_map();
    test_accel_open_wire();
    test_accel_short_high();
    test_accel_flicker();
    test_brake_debounce();
    test_gear_decode();
    test_gear_transition_hold();
    test_gear_none_timeout();
    test_gear_two_pins();
    test_gear_startup_none();
    test_robust();

    printf("SwcPedal: %d/%d kiem tra dat\n", g_check - g_fail, g_check);
    return (g_fail == 0) ? 0 : 1;
}
