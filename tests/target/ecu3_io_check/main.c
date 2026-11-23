/*
 * main.c — Kiểm phần cứng ECU3 Body trên breadboard (GĐ 6, bước 2). KHÔNG dùng CAN.
 *
 * Đầu vào (pull-up trong chip, gạt/bấm = kéo xuống GND = 0), chống dội 30 ms:
 *   PB12 xi-nhan trái, PB13 xi-nhan phải  (SW3 ON-OFF-ON)
 *   PB14 cửa                              (SW4, 0 = cửa mở)
 *   PB15 đèn cos, PA8 đèn pha             (SW5 ON-OFF-ON)
 *   PA7  nút khoá
 * Đầu ra LED (chân = 1 thì sáng, qua 330 Ω):
 *   PB0 xi-nhan trái, PB1 xi-nhan phải, PB10 phanh (đỏ), PB11 khoá (xanh lá)
 *
 * Hai pha:
 *   Pha 1 (5 s đầu sau reset): sáng lần lượt PB0 -> PB1 -> PB10 -> PB11, mỗi đèn 1 s, rồi cả 4 đèn 1 s
 *          -> so độ sáng 4 màu cùng lúc
 *   Pha 2 (sau đó, mãi mãi): LED theo công tắc để kiểm bằng mắt
 *          PB0 = gạt xi-nhan trái, PB1 = gạt phải, PB10 = cửa mở, PB11 = đảo mỗi lần bấm nút khoá
 *          (đèn pha không có LED riêng: đọc qua ST-Link)
 * Muốn xem lại Pha 1: reset board (scripts/stlink.sh flash … có -rst, hoặc rút/cắm USB-C).
 *
 * Kết quả trong struct g_io3 (mỗi trường 32 bit), đọc qua ST-Link HOTPLUG. Xem README.md.
 */
#include "stm32f1xx.h"
#include "clock_f103.h"

#define APP_PERIOD_MS   10U
#define DEBOUNCE_N      3U              /* 3 × 10 ms */
#define PHASE1_STEP_MS  1000U           /* mỗi bước chạy đèn 1 s */
#define PHASE1_STEPS    5U              /* 4 đèn lần lượt + cả 4 cùng lúc */
#define IO3_MAGIC       0x45435533UL    /* "ECU3" */

/* Bit trong in_low / in_stable: 1 = chân đang bị kéo xuống GND */
#define IN_TURN_L   (1U << 0)   /* PB12 */
#define IN_TURN_R   (1U << 1)   /* PB13 */
#define IN_DOOR     (1U << 2)   /* PB14 */
#define IN_LOW      (1U << 3)   /* PB15 */
#define IN_HIGH     (1U << 4)   /* PA8  */
#define IN_LOCK     (1U << 5)   /* PA7  */

/* Bit trong led: 1 = đang sáng */
#define LED_TURN_L  (1U << 0)   /* PB0  */
#define LED_TURN_R  (1U << 1)   /* PB1  */
#define LED_BRAKE   (1U << 2)   /* PB10 */
#define LED_LOCK    (1U << 3)   /* PB11 */

typedef struct
{
    uint32_t magic;        /* +0x00  0x45435533 */
    uint32_t tick_ms;      /* +0x04  tăng 1000/s */
    uint32_t err;          /* +0x08  bit 0: clock_init lỗi; 0 = OK */
    uint32_t in_low;       /* +0x0C  6 bit thô (trước chống dội), xem IN_* */
    uint32_t in_stable;    /* +0x10  6 bit sau chống dội */
    uint32_t turn;         /* +0x14  0 tắt, 1 trái, 2 phải, 3 cả hai (lỗi) */
    uint32_t door;         /* +0x18  1 = cửa mở */
    uint32_t headlight;    /* +0x1C  0 tắt, 1 cos, 2 pha, 3 cả hai (lỗi) — mã theo DBC Headlight */
    uint32_t lock_presses; /* +0x20  số lần bấm nút khoá */
    uint32_t lock_state;   /* +0x24  đảo mỗi lần bấm (0/1) */
    uint32_t led;          /* +0x28  4 bit đọc lại từ ODR, xem LED_* */
    uint32_t phase;        /* +0x2C  1 = chạy đèn, 2 = LED theo công tắc */
    uint32_t overrun;      /* +0x30  vòng 10 ms bị trễ */
} Io3CheckType;

volatile Io3CheckType g_io3;

void SysTick_Handler(void) { g_io3.tick_ms++; }

static void gpio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

    /* LED: đặt mức 0 (tắt) TRƯỚC khi chuyển chân sang output */
    GPIOB->BRR = (1UL << 0) | (1UL << 1) | (1UL << 10) | (1UL << 11);

    /* Mỗi chân 4 bit [CNF1 CNF0 MODE1 MODE0]:
       0010 = output push-pull 2 MHz (LED); 1000 = input pull-up/down, chọn pull-UP bằng ODR = 1 */
    GPIOB->CRL = (GPIOB->CRL & ~0x000000FFUL) | (0x2UL << 0) | (0x2UL << 4);          /* PB0, PB1 */
    GPIOB->CRH = (GPIOB->CRH & ~0xFFFFFF00UL)
               | (0x2UL << 8) | (0x2UL << 12)                                          /* PB10, PB11 */
               | (0x8UL << 16) | (0x8UL << 20) | (0x8UL << 24) | (0x8UL << 28);        /* PB12..PB15 */
    GPIOB->BSRR = (1UL << 12) | (1UL << 13) | (1UL << 14) | (1UL << 15);              /* pull-up */

    GPIOA->CRL = (GPIOA->CRL & ~0xF0000000UL) | (0x8UL << 28);                         /* PA7 */
    GPIOA->CRH = (GPIOA->CRH & ~0x0000000FUL) | (0x8UL << 0);                          /* PA8 */
    GPIOA->BSRR = (1UL << 7) | (1UL << 8);                                             /* pull-up */
}

/* Đọc 6 đầu vào, 1 = chân bị kéo xuống GND */
static uint32_t inputs_read(void)
{
    uint32_t b = ~GPIOB->IDR;
    uint32_t a = ~GPIOA->IDR;
    uint32_t v = 0U;

    if (b & (1UL << 12)) { v |= IN_TURN_L; }
    if (b & (1UL << 13)) { v |= IN_TURN_R; }
    if (b & (1UL << 14)) { v |= IN_DOOR; }
    if (b & (1UL << 15)) { v |= IN_LOW; }
    if (a & (1UL << 8))  { v |= IN_HIGH; }
    if (a & (1UL << 7))  { v |= IN_LOCK; }
    return v;
}

/* Bật/tắt 4 LED theo mặt nạ LED_*: một lần ghi BSRR (nửa thấp bật, nửa cao tắt) */
static void leds_set(uint32_t m)
{
    uint32_t on = 0U;
    uint32_t off = 0U;

    if (m & LED_TURN_L) { on |= (1UL << 0);  } else { off |= (1UL << 0);  }
    if (m & LED_TURN_R) { on |= (1UL << 1);  } else { off |= (1UL << 1);  }
    if (m & LED_BRAKE)  { on |= (1UL << 10); } else { off |= (1UL << 10); }
    if (m & LED_LOCK)   { on |= (1UL << 11); } else { off |= (1UL << 11); }
    GPIOB->BSRR = on | (off << 16);
}

static uint32_t leds_readback(void)
{
    uint32_t o = GPIOB->ODR;
    uint32_t m = 0U;

    if (o & (1UL << 0))  { m |= LED_TURN_L; }
    if (o & (1UL << 1))  { m |= LED_TURN_R; }
    if (o & (1UL << 10)) { m |= LED_BRAKE; }
    if (o & (1UL << 11)) { m |= LED_LOCK; }
    return m;
}

/* Hai bit "trái/cos" và "phải/pha" -> 0 tắt, 1, 2, 3 = cả hai (công tắc ON-OFF-ON không thể) */
static uint32_t two_way(uint32_t s, uint32_t bit_a, uint32_t bit_b)
{
    uint32_t a = (s & bit_a) ? 1U : 0U;
    uint32_t b = (s & bit_b) ? 1U : 0U;
    return a | (b << 1);
}

int main(void)
{
    static const uint32_t phase1_pattern[PHASE1_STEPS] =
        { LED_TURN_L, LED_TURN_R, LED_BRAKE, LED_LOCK,
          LED_TURN_L | LED_TURN_R | LED_BRAKE | LED_LOCK };
    uint32_t t_last, t_app = 0U;
    uint32_t raw, last = 0U, cnt = 0U, stable = 0U, prev = 0U;
    uint32_t step, m;

    g_io3.magic = IO3_MAGIC;
    g_io3.phase = 1U;

    if (clock_init() != CLOCK_OK) { g_io3.err |= 1U; }
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);

    gpio_init();

    t_last = g_io3.tick_ms;
    while (1)
    {
        while ((g_io3.tick_ms - t_last) < APP_PERIOD_MS) { }
        t_last += APP_PERIOD_MS;
        if ((g_io3.tick_ms - t_last) >= APP_PERIOD_MS) { g_io3.overrun++; }
        t_app += APP_PERIOD_MS;

        /* --- Đầu vào + chống dội trên cả vector 6 bit --- */
        raw = inputs_read();
        if ((cnt > 0U) && (raw == last))
        {
            if (cnt < DEBOUNCE_N) { cnt++; }
        }
        else
        {
            last = raw;
            cnt  = 1U;
        }
        if (cnt >= DEBOUNCE_N) { stable = raw; }

        if (((stable & IN_LOCK) != 0U) && ((prev & IN_LOCK) == 0U))
        {
            g_io3.lock_presses++;
            g_io3.lock_state ^= 1U;
        }
        prev = stable;

        g_io3.in_low    = raw;
        g_io3.in_stable = stable;
        g_io3.turn      = two_way(stable, IN_TURN_L, IN_TURN_R);
        g_io3.door      = (stable & IN_DOOR) ? 1U : 0U;
        g_io3.headlight = two_way(stable, IN_LOW, IN_HIGH);

        /* --- Đầu ra LED --- */
        step = t_app / PHASE1_STEP_MS;
        if (step < PHASE1_STEPS)
        {
            m = phase1_pattern[step];                     /* Pha 1: chạy đèn */
        }
        else
        {
            g_io3.phase = 2U;                             /* Pha 2: theo công tắc */
            m = 0U;
            if (stable & IN_TURN_L)    { m |= LED_TURN_L; }
            if (stable & IN_TURN_R)    { m |= LED_TURN_R; }
            if (stable & IN_DOOR)      { m |= LED_BRAKE; }
            if (g_io3.lock_state != 0U) { m |= LED_LOCK; }
        }
        leds_set(m);
        g_io3.led = leds_readback();
    }
}
