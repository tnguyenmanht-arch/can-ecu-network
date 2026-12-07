/*
 * test_swc_body.c — Unit test SWC Body (ECU3) trên PC, không cần board.
 * Kiểm công tắc -> BodyStatus, nháy xi-nhan, đèn phanh, và toàn bộ quy tắc khoá cửa trung tâm
 * (docs/can-network-architecture.md mục 3–4). Chạy: make -C tests/host/swc_body run
 */
#include <stdio.h>
#include "SwcBody.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* Chân SW3 nào là "trái" tuỳ cờ SWC_BODY_TURN_SWAP (SwcBody.h); không viết cứng chân A = trái.
 * Kiểm cả hai giá trị: make -C tests/host/swc_body run-swap */
#define PIN_TURN_LEFT   ((SWC_BODY_TURN_SWAP == 0U) ? BODY_IN_SW3_A : BODY_IN_SW3_B)
#define PIN_TURN_RIGHT  ((SWC_BODY_TURN_SWAP == 0U) ? BODY_IN_SW3_B : BODY_IN_SW3_A)

static SwcBody_InType  s_in;
static SwcBody_OutType s_out;

static void run(int n)
{
    int i;
    for (i = 0; i < n; i++) { SwcBody_Step(&s_in, &s_out); }
}

/* Khởi động: không công tắc nào, chưa có khung CAN nào (như Com_Init: Pedal/VehSpeed timeout,
 * LockCommand = SNA). */
static void reset(void)
{
    SwcBody_Init();
    s_in.pinsLow = 0U;
    s_in.brakeSt = RTE_E_MAX_AGE_EXCEEDED; s_in.brake = 0;
    s_in.speedSt = RTE_E_MAX_AGE_EXCEEDED; s_in.speed = 65535;
    s_in.reqSt   = RTE_E_INVALID;          s_in.req   = 3;
    s_in.cntSt   = RTE_E_INVALID;          s_in.cnt   = 15;
}

static void speed(int32_t raw) { s_in.speedSt = RTE_E_OK; s_in.speed = raw; }

/* Jetson gửi 1 lệnh: counter + req (khung 0x500 nằm nguyên trong bộ đệm COM cho tới lệnh sau) */
static void app_cmd(int32_t req, int32_t cnt)
{
    s_in.reqSt = (req == 3) ? RTE_E_INVALID : RTE_E_OK; s_in.req = req;
    s_in.cntSt = (cnt == 15) ? RTE_E_INVALID : RTE_E_OK; s_in.cnt = cnt;
}

/* Bấm và thả nút khoá (mỗi pha 50 ms > 30 ms chống dội) */
static void press_button(void)
{
    s_in.pinsLow |= BODY_IN_LOCKBTN;            run(5);
    s_in.pinsLow &= (uint8_t)~BODY_IN_LOCKBTN;  run(5);
}

/* UT-BODY-01: khởi động — mở khoá, nguồn/echo/kết quả SNA, đèn tắt, không có lệnh giả */
static void test_init(void)
{
    reset(); run(10);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);
    CHECK(s_out.lockSource == BODY_SRC_SNA);
    CHECK(s_out.echo == BODY_ECHO_SNA);
    CHECK(s_out.result == BODY_RES_SNA);
    CHECK(s_out.leds == 0U);
    CHECK(s_out.doorFL == 0U && s_out.turnLeft == 0U && s_out.turnRight == 0U);
    CHECK(s_out.headlight == BODY_HEAD_OFF);
}

/* UT-BODY-02: công tắc -> BodyStatus sau chống dội 30 ms */
static void test_switches(void)
{
    reset(); run(3);
    s_in.pinsLow = BODY_IN_DOOR;   run(2);  CHECK(s_out.doorFL == 0U);
                                   run(1);  CHECK(s_out.doorFL == 1U);
    s_in.pinsLow = BODY_IN_SW5_A;  run(3);  CHECK(s_out.headlight == BODY_HEAD_LOW);  CHECK(s_out.doorFL == 0U);
    s_in.pinsLow = BODY_IN_SW5_B;  run(3);  CHECK(s_out.headlight == BODY_HEAD_HIGH);
    s_in.pinsLow = BODY_IN_SW5_A | BODY_IN_SW5_B; run(3); CHECK(s_out.headlight == BODY_HEAD_SNA);
    s_in.pinsLow = PIN_TURN_LEFT;  run(3);  CHECK(s_out.turnLeft == 1U && s_out.turnRight == 0U);
    s_in.pinsLow = PIN_TURN_RIGHT; run(3);  CHECK(s_out.turnLeft == 0U && s_out.turnRight == 1U);
    s_in.pinsLow = BODY_IN_SW3_A | BODY_IN_SW3_B; run(3);                 /* chập: không báo, không nháy */
    CHECK(s_out.turnLeft == 0U && s_out.turnRight == 0U);
    CHECK((s_out.leds & (BODY_LED_TURN_L | BODY_LED_TURN_R)) == 0U);
}

/* UT-BODY-03: xi-nhan nháy 330 ms sáng / 330 ms tắt, sáng ngay khi gạt; TurnLeft giữ 1 suốt lúc nháy */
static void test_blink(void)
{
    int i, on = 0, off = 0, first_on = -1, rises = 0, prev = 0, cur;
    reset(); run(3);
    s_in.pinsLow = PIN_TURN_LEFT;
    for (i = 1; i <= 200; i++)                     /* 2 s */
    {
        run(1);
        cur = ((s_out.leds & BODY_LED_TURN_L) != 0U) ? 1 : 0;
        if (cur) { on++; if (first_on < 0) { first_on = i; } } else { off++; }
        if (cur && !prev) { rises++; }
        prev = cur;
        CHECK((s_out.leds & BODY_LED_TURN_R) == 0U);
    }
    CHECK(first_on == 3);                          /* ngay khi chống dội xong (30 ms) */
    CHECK(rises == 3);                             /* sáng ở chu kỳ 3, 69, 135 (cách nhau 660 ms) */
    CHECK(on >= 99 && on <= 101);                  /* ~50 % thời gian sáng */
    CHECK(s_out.turnLeft == 1U);
    s_in.pinsLow = 0U; run(3);
    CHECK((s_out.leds & BODY_LED_TURN_L) == 0U);   /* gạt về giữa: tắt ngay sau chống dội */
    (void)off;
}

/* UT-BODY-04: đèn phanh theo Pedal.Brake; mất khung Pedal -> tắt */
static void test_brake_led(void)
{
    reset();
    s_in.brakeSt = RTE_E_OK; s_in.brake = 1; run(1); CHECK((s_out.leds & BODY_LED_BRAKE) != 0U);
    s_in.brake = 0;                          run(1); CHECK((s_out.leds & BODY_LED_BRAKE) == 0U);
    s_in.brake = 1;                          run(1); CHECK((s_out.leds & BODY_LED_BRAKE) != 0U);
    s_in.brakeSt = RTE_E_MAX_AGE_EXCEEDED;   run(1); CHECK((s_out.leds & BODY_LED_BRAKE) == 0U);
}

/* UT-BODY-05: nút đảo khoá/mở, LUÔN mở được kể cả > 15 km/h; nguồn = nút */
static void test_button(void)
{
    reset(); speed(5000); run(3);                  /* 50 km/h -> tự khoá ngay */
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_AUTO);
    press_button();
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.lockSource == BODY_SRC_BUTTON);
    CHECK((s_out.leds & BODY_LED_LOCK) == 0U);
    press_button();
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_BUTTON);
    CHECK((s_out.leds & BODY_LED_LOCK) != 0U);
    CHECK(s_out.echo == BODY_ECHO_SNA);            /* nút không đụng tới echo của app */
}

/* UT-BODY-06: lệnh khoá từ app; gửi lặp cùng counter không xử lý lần 2; khoá lần nữa -> AlreadyInState */
static void test_app_lock(void)
{
    reset(); speed(0); run(3);
    app_cmd(1, 0); run(1);
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_APP);
    CHECK(s_out.echo == 0U && s_out.result == BODY_RES_DONE);
    press_button();                                /* người dùng mở bằng nút */
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);
    run(20);                                       /* khung 0x500 cũ vẫn nằm trong bộ đệm */
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);  /* không bị khoá lại bởi lệnh cũ */
    app_cmd(1, 1); run(1);
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.echo == 1U && s_out.result == BODY_RES_DONE);
    app_cmd(1, 2); run(1);
    CHECK(s_out.echo == 2U && s_out.result == BODY_RES_ALREADY);
}

/* UT-BODY-07: lệnh mở từ app bị từ chối khi > 15 km/h (đúng 15 km/h thì được); echo vẫn cập nhật */
static void test_app_unlock_speed(void)
{
    reset(); speed(1600); run(3);                  /* tự khoá */
    app_cmd(2, 5); run(1);
    CHECK(s_out.lockState == BODY_LOCK_LOCKED);
    CHECK(s_out.echo == 5U && s_out.result == BODY_RES_REJECTED);
    CHECK(s_out.lockSource == BODY_SRC_AUTO);       /* bị từ chối: nguồn không đổi */
    speed(1500); app_cmd(2, 6); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.result == BODY_RES_DONE);
    CHECK(s_out.lockSource == BODY_SRC_APP && s_out.echo == 6U);
    app_cmd(2, 7); run(1);
    CHECK(s_out.result == BODY_RES_ALREADY && s_out.echo == 7U);
}

/* UT-BODY-08: mất VehSpeed hoặc VehicleSpeed = SNA -> KHÔNG chặn mở */
static void test_unlock_without_speed(void)
{
    reset(); speed(3000); run(3);                  /* tự khoá ở 30 km/h */
    s_in.speedSt = RTE_E_MAX_AGE_EXCEEDED;         /* mất khung, giá trị cũ 3000 còn trong bộ đệm */
    app_cmd(2, 0); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.result == BODY_RES_DONE);
    app_cmd(1, 1); run(1);
    s_in.speedSt = RTE_E_INVALID; s_in.speed = 65535;
    app_cmd(2, 2); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.result == BODY_RES_DONE);
}

/* UT-BODY-09: LockReq 0 -> Done không đổi gì; LockReq SNA -> Rejected; counter SNA -> bỏ qua */
static void test_app_special(void)
{
    reset(); speed(0); run(3);
    app_cmd(0, 3); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.echo == 3U && s_out.result == BODY_RES_DONE);
    CHECK(s_out.lockSource == BODY_SRC_SNA);
    app_cmd(3, 4); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.echo == 4U && s_out.result == BODY_RES_REJECTED);
    app_cmd(1, 15); run(1);                        /* counter SNA: không phải lệnh */
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.echo == 4U);
    app_cmd(1, 14); run(1);                        /* 14 hợp lệ */
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.echo == 14U);
    app_cmd(2, 0); run(1);                         /* quay vòng 14 -> 0 */
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED && s_out.echo == 0U);
}

/* UT-BODY-10: tự khoá một lần ở sườn lên 15 km/h, trễ 10–15 km/h, khoá lại sau khi < 10 km/h */
static void test_auto_lock_hysteresis(void)
{
    reset(); speed(0); run(3);
    speed(1500); run(1);  CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);   /* đúng 15: chưa vượt */
    speed(1501); run(1);  CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_AUTO);
    press_button();       CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);   /* mở tay khi đang chạy */
    speed(3000); run(10); CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);   /* không tự khoá lại */
    speed(1200); run(1);  speed(1600); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);                         /* chưa xuống < 10 */
    speed(1000); run(1);  speed(1600); run(1);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);                         /* đúng 10: chưa < 10 */
    speed(999);  run(1);  speed(1600); run(1);
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_AUTO);
}

/* UT-BODY-11: mất VehSpeed -> không tự khoá; giữ nguyên nguồn khi đã khoá sẵn */
static void test_auto_lock_lost_speed(void)
{
    reset(); speed(0); run(3);
    s_in.speedSt = RTE_E_MAX_AGE_EXCEEDED; s_in.speed = 3000; run(10);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);
    s_in.speedSt = RTE_E_INVALID; s_in.speed = 65535; run(10);
    CHECK(s_out.lockState == BODY_LOCK_UNLOCKED);
    app_cmd(1, 0); run(1);                         /* app khoá trước */
    speed(0); run(1); speed(2000); run(1);         /* rồi vượt 15: đã khoá sẵn */
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.lockSource == BODY_SRC_APP);
}

/* UT-BODY-12: con trỏ NULL không làm hỏng trạng thái */
static void test_robust(void)
{
    reset(); app_cmd(1, 0); speed(0); run(1);
    SwcBody_Step((const SwcBody_InType *)0, &s_out);
    SwcBody_Step(&s_in, (SwcBody_OutType *)0);
    run(1);
    CHECK(s_out.lockState == BODY_LOCK_LOCKED && s_out.echo == 0U);
}

int main(void)
{
    test_init();
    test_switches();
    test_blink();
    test_brake_led();
    test_button();
    test_app_lock();
    test_app_unlock_speed();
    test_unlock_without_speed();
    test_app_special();
    test_auto_lock_hysteresis();
    test_auto_lock_lost_speed();
    test_robust();

    printf("SwcBody (SWC_BODY_TURN_SWAP = %u): %d/%d kiem tra dat\n",
           (unsigned)SWC_BODY_TURN_SWAP, g_check - g_fail, g_check);
    return (g_fail == 0) ? 0 : 1;
}
