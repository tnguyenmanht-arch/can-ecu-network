/*
 * main.c — Kiểm phần cứng đầu vào ECU2 Pedal trên breadboard (GĐ 6, bước 2). KHÔNG dùng CAN.
 *
 * Mỗi 10 ms đọc:
 *   PA1 (ADC1 kênh 1) : biến trở ga -> giá trị thô 0..4095, quy ra mV, ghi lại min/max
 *   PA2               : nút phanh (pull-up trong chip, bấm = kéo xuống GND = 0)
 *   PA3..PA6          : công tắc xoay P/R/N/D (pull-up trong chip, nấc đang chọn = 0)
 * Nút và công tắc qua bộ chống dội: chỉ nhận trạng thái mới khi 3 lần đọc liên tiếp (30 ms) giống nhau.
 *
 * Mọi kết quả nằm trong MỘT struct g_io (mỗi trường 32 bit) để đọc một lệnh qua ST-Link HOTPLUG.
 * Từ đầu struct có magic = 0x45435532 ("ECU2") để biết đọc đúng địa chỉ. Xem README.md.
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "adc_f103.h"

#define APP_PERIOD_MS   10U
#define DEBOUNCE_N      3U            /* số lần đọc giống nhau liên tiếp để nhận trạng thái mới */
#define ADC_CH_PEDAL    1U            /* PA1 = ADC1_IN1 */
#define VDDA_MV         3300U         /* VDDA của board Yahboom nối 3V3 */
#define IO_MAGIC        0x45435532UL  /* "ECU2" */

/* Bit lỗi trong g_io.err */
#define ERR_CLOCK       (1UL << 0)    /* clock_init không lên 72 MHz */
#define ERR_ADC_INIT    (1UL << 1)    /* hiệu chuẩn ADC quá giờ */
#define ERR_ADC_READ    (1UL << 2)    /* có lần chuyển đổi quá giờ */

/* Số (theo DBC 1.0, tín hiệu Gear): P 0, R 1, N 2, D 3, SNA 7 */
#define GEAR_SNA        7U

typedef struct
{
    uint32_t magic;          /* +0x00  0x45435532 */
    uint32_t tick_ms;        /* +0x04  tăng 1000/s */
    uint32_t err;            /* +0x08  bit lỗi, 0 = OK */
    uint32_t adc_raw;        /* +0x0C  PA1, 0..4095 */
    uint32_t adc_mv;         /* +0x10  PA1 quy ra mV */
    uint32_t adc_min;        /* +0x14  nhỏ nhất từ lúc reset (thô) */
    uint32_t adc_max;        /* +0x18  lớn nhất từ lúc reset (thô) */
    uint32_t brake;          /* +0x1C  1 = đang bấm phanh (sau chống dội) */
    uint32_t brake_presses;  /* +0x20  số lần bấm (đếm cạnh thả -> bấm) */
    uint32_t gear_bits;      /* +0x24  bit0 P, bit1 R, bit2 N, bit3 D; 1 = chân đang bị kéo xuống GND */
    uint32_t gear;           /* +0x28  0 P, 1 R, 2 N, 3 D, 7 = không hợp lệ (0 hoặc ≥ 2 chân) */
    uint32_t gear_changes;   /* +0x2C  số lần gear đổi giá trị */
    uint32_t overrun;        /* +0x30  vòng 10 ms bị trễ quá 1 chu kỳ */
} IoCheckType;

volatile IoCheckType g_io;

void SysTick_Handler(void) { g_io.tick_ms++; }

/* ===== Chống dội: nhận giá trị mới khi đọc giống nhau DEBOUNCE_N lần liên tiếp ===== */
typedef struct
{
    uint32_t stable;     /* giá trị đã chốt */
    uint32_t last;       /* giá trị đọc lần trước */
    uint32_t count;      /* số lần liên tiếp đọc được 'last' */
} DebounceType;

static uint32_t debounce(DebounceType *d, uint32_t raw)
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
    if (d->count >= DEBOUNCE_N)
    {
        d->stable = raw;
    }
    return d->stable;
}

/* ===== Cấu hình chân PA1..PA6 ===== */
static void gpio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

    /* Mỗi chân 4 bit trong CRL (chân 0..7): [CNF1 CNF0 MODE1 MODE0]
       PA1      : 0000 = analog (tắt bộ đệm số, ADC đọc được)
       PA2..PA6 : 1000 = input pull-up/pull-down; chọn pull-UP bằng ODR = 1
       PA0, PA7 : giữ nguyên (mặc định sau reset: input thả nổi) */
    GPIOA->CRL = (GPIOA->CRL & ~0x0FFFFFF0UL)
               | (0x0UL << 4)              /* PA1 */
               | (0x8UL << 8)              /* PA2 */
               | (0x8UL << 12)             /* PA3 */
               | (0x8UL << 16)             /* PA4 */
               | (0x8UL << 20)             /* PA5 */
               | (0x8UL << 24);            /* PA6 */
    GPIOA->BSRR = (1UL << 2) | (1UL << 3) | (1UL << 4) | (1UL << 5) | (1UL << 6);  /* ODR = 1 -> pull-up */
}

/* 4 bit P/R/N/D -> số theo DBC. Hợp lệ khi đúng MỘT chân bị kéo xuống. */
static uint32_t gear_decode(uint32_t bits)
{
    switch (bits)
    {
        case 0x1U: return 0U;   /* P */
        case 0x2U: return 1U;   /* R */
        case 0x4U: return 2U;   /* N */
        case 0x8U: return 3U;   /* D */
        default:   return GEAR_SNA;
    }
}

int main(void)
{
    DebounceType db_brake = { 0U, 0U, 0U };
    DebounceType db_gear  = { 0U, 0U, 0U };
    uint32_t t_last, idr, brake, gbits, gear;
    uint32_t brake_prev = 0U;
    uint32_t gear_prev  = GEAR_SNA;
    uint16_t raw;

    g_io.magic   = IO_MAGIC;
    g_io.adc_min = 4095U;
    g_io.adc_max = 0U;
    g_io.gear    = GEAR_SNA;

    if (clock_init() != CLOCK_OK) { g_io.err |= ERR_CLOCK; }
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);

    gpio_init();
    if (adc_init() != ADC_OK) { g_io.err |= ERR_ADC_INIT; }

    t_last = g_io.tick_ms;
    while (1)
    {
        while ((g_io.tick_ms - t_last) < APP_PERIOD_MS) { }
        t_last += APP_PERIOD_MS;
        if ((g_io.tick_ms - t_last) >= APP_PERIOD_MS) { g_io.overrun++; }

        /* --- Biến trở ga (PA1) --- */
        if (adc_read(ADC_CH_PEDAL, &raw) == ADC_OK)
        {
            g_io.adc_raw = raw;
            g_io.adc_mv  = ((uint32_t)raw * VDDA_MV) / 4095U;
            if (raw < g_io.adc_min) { g_io.adc_min = raw; }
            if (raw > g_io.adc_max) { g_io.adc_max = raw; }
        }
        else
        {
            g_io.err |= ERR_ADC_READ;
        }

        /* --- Nút phanh và công tắc số: đọc cùng một lần IDR. Đảo bit để 1 = bị kéo xuống GND --- */
        idr   = ~GPIOA->IDR;
        brake = debounce(&db_brake, (idr >> 2) & 0x1U);     /* PA2 */
        gbits = debounce(&db_gear,  (idr >> 3) & 0xFU);     /* PA3..PA6 */
        gear  = gear_decode(gbits);

        if ((brake == 1U) && (brake_prev == 0U)) { g_io.brake_presses++; }
        if (gear != gear_prev)                   { g_io.gear_changes++; }
        brake_prev = brake;
        gear_prev  = gear;

        g_io.brake     = brake;
        g_io.gear_bits = gbits;
        g_io.gear      = gear;
    }
}
