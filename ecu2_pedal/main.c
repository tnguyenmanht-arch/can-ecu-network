/*
 * main.c — Firmware ECU2 Pedal (STM32F103 Yahboom, không OS). GĐ 6.
 *
 * Mỗi 10 ms (vòng while + SysTick), đúng thứ tự Task_10ms của thiết kế:
 *   1. IoHwAb  : đọc PA1 (ADC, trung bình 4 lần), PA2 (phanh), PA3..PA6 (P/R/N/D)
 *   2. SWC     : SwcPedal_Step -> 3 giá trị thô theo DBC 1.0 (lọc, kiểm lỗi, giữ số)
 *   3. RTE     : Rte_Write_AccelPedal_pct / Brake / Gear -> Com_SendSignal (chỉ ghi bộ đệm)
 *   4. COM     : Com_MainFunctionRx (ECU2 không nhận gì, gọi cho đúng khung thiết kế)
 *                Com_MainFunctionTx -> tới hạn 20 ms -> CanIf_Transmit -> Can_Write -> bus
 * Khung 0x080 Pedal (8 byte): byte 0 ga (× 0,5 %), byte 1 bit 0 phanh, byte 2 bit 0..2 số.
 * Trước khi SWC đọc ổn định (30 ms đầu) COM gửi giá trị ban đầu trong bảng: ga 255, số 7 (SNA).
 *
 * CAN chế độ THƯỜNG (BTR 0x00050008 = 500 kbit/s, không loopback): khung chỉ gửi xong khi
 * có node khác ACK (Jetson / ECU1). Không có node nào: TEC tăng tới error passive, mailbox đầy,
 * txBusy tăng — bình thường, cắm node khác vào là tự gửi lại.
 *
 * Đọc trạng thái bằng ST-Link HOTPLUG: struct g_ecu2 (xem README.md).
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "adc_f103.h"
#include "Can.h"
#include "CanIf.h"
#include "Com.h"
#include "Rte_ECU2_Pedal.h"
#include "SwcPedal.h"

#define APP_PERIOD_MS   10U
#define ADC_CH_PEDAL    1U             /* PA1 = ADC1_IN1 */
#define ADC_AVG_N       4U             /* trung bình 4 lần đọc (~84 µs) cho bớt nhiễu */
#define CAN_BTR_500K    0x00050008U    /* APB1 36 MHz, 500 kbit/s, chế độ thường (bit 30 LBKM = 0) */
#define ECU2_MAGIC      0x50454431UL   /* "PED1" */

/* Bit lỗi trong g_ecu2.err */
#define ERR_CLOCK       (1UL << 0)
#define ERR_ADC_INIT    (1UL << 1)
#define ERR_ADC_READ    (1UL << 2)
#define ERR_CAN_INIT    (1UL << 3)
#define ERR_CANIF_INIT  (1UL << 4)

typedef struct
{
    uint32_t magic;      /* +0x00  0x50454431 */
    uint32_t tick_ms;    /* +0x04  tăng 1000/s */
    uint32_t err;        /* +0x08  bit lỗi khởi động/đọc ADC, 0 = OK */
    uint32_t adc;        /* +0x0C  PA1 trung bình, 0..4095 */
    uint32_t accel_raw;  /* +0x10  AccelPedal_pct thô đang gửi (0..200, 255 SNA) */
    uint32_t brake;      /* +0x14  Brake đang gửi */
    uint32_t gear;       /* +0x18  Gear đang gửi (0 P, 1 R, 2 N, 3 D, 7 SNA) */
    uint32_t gear_low;   /* +0x1C  4 bit thô P/R/N/D (1 = chân thấp), trước chống dội */
    uint32_t loops;      /* +0x20  số vòng 10 ms đã chạy */
    uint32_t tx_busy;    /* +0x24  CanIf: lần Can_Write gặp 3 mailbox bận */
    uint32_t esr;        /* +0x28  CAN1->ESR: bit 2 BOFF, 6:4 LEC, 23:16 TEC, 31:24 REC */
    uint32_t overrun;    /* +0x2C  vòng 10 ms bị trễ quá 1 chu kỳ */
} Ecu2DebugType;

volatile Ecu2DebugType g_ecu2;

void SysTick_Handler(void) { g_ecu2.tick_ms++; }

/* ===== IoHwAb: cấu hình và đọc chân (giống tests/target/ecu2_io_check, đã kiểm 23/11) ===== */
static void io_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    /* PA1 analog (0000); PA2..PA6 input pull-up (1000 + ODR = 1); PA0, PA7 giữ nguyên */
    GPIOA->CRL = (GPIOA->CRL & ~0x0FFFFFF0UL)
               | (0x0UL << 4) | (0x8UL << 8) | (0x8UL << 12)
               | (0x8UL << 16) | (0x8UL << 20) | (0x8UL << 24);
    GPIOA->BSRR = (1UL << 2) | (1UL << 3) | (1UL << 4) | (1UL << 5) | (1UL << 6);
}

/* Đọc toàn bộ đầu vào của một chu kỳ. Trả 0 = OK, 1 = có lần ADC quá giờ (giữ giá trị cũ). */
static uint8_t io_read(SwcPedal_InType *in)
{
    uint32_t sum = 0U;
    uint32_t idr;
    uint16_t v;
    uint8_t  i;

    for (i = 0U; i < ADC_AVG_N; i++)
    {
        if (adc_read(ADC_CH_PEDAL, &v) != ADC_OK)
        {
            return 1U;
        }
        sum += v;
    }
    in->adc = (uint16_t)((sum + ADC_AVG_N / 2U) / ADC_AVG_N);

    idr = ~GPIOA->IDR;                        /* đảo bit: 1 = chân bị kéo xuống GND */
    in->brakeLow = (uint8_t)((idr >> 2) & 0x1U);
    in->gearLow  = (uint8_t)((idr >> 3) & 0xFU);
    return 0U;
}

int main(void)
{
    SwcPedal_InType  in  = { 0U, 0U, 0U };   /* adc = 0 -> SWC báo SNA nếu ADC lỗi ngay lần đầu */
    SwcPedal_OutType out;
    CanIf_StatsType  st;
    uint32_t t_last;

    g_ecu2.magic = ECU2_MAGIC;

    if (clock_init() != CLOCK_OK) { g_ecu2.err |= ERR_CLOCK; }
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);

    io_init();
    if (adc_init() != ADC_OK) { g_ecu2.err |= ERR_ADC_INIT; }

    /* Khởi động đúng thứ tự thiết kế: Can -> CanIf (lọc: ECU2 không nhận ID nào) -> COM -> SWC.
       ECU2 không nhận khung nên KHÔNG bật ngắt nhận CAN. */
    if (Can_Init(CAN_BTR_500K) != E_OK) { g_ecu2.err |= ERR_CAN_INIT; }
    CanIf_Init();
    CanIf_GetStats(&st);
    if (st.initError != 0U) { g_ecu2.err |= ERR_CANIF_INIT; }
    Com_Init();
    SwcPedal_Init();

    t_last = g_ecu2.tick_ms;
    while (1)
    {
        while ((g_ecu2.tick_ms - t_last) < APP_PERIOD_MS) { }
        t_last += APP_PERIOD_MS;
        if ((g_ecu2.tick_ms - t_last) >= APP_PERIOD_MS) { g_ecu2.overrun++; }

        /* 1. Đọc phần cứng */
        if (io_read(&in) != 0U) { g_ecu2.err |= ERR_ADC_READ; }

        /* 2. SWC */
        SwcPedal_Step(&in, &out);

        /* 3. RTE -> COM (chỉ ghi bộ đệm) */
        (void)Rte_Write_AccelPedal_pct((int32_t)out.accelRaw);
        (void)Rte_Write_Brake((int32_t)out.brake);
        (void)Rte_Write_Gear((int32_t)out.gear);

        /* 4. COM: nhận (không có PDU nào) rồi gửi PDU tới hạn */
        Com_MainFunctionRx();
        Com_MainFunctionTx();

        /* Chép trạng thái ra RAM để đọc HOTPLUG */
        CanIf_GetStats(&st);
        g_ecu2.adc       = in.adc;
        g_ecu2.accel_raw = out.accelRaw;
        g_ecu2.brake     = out.brake;
        g_ecu2.gear      = out.gear;
        g_ecu2.gear_low  = in.gearLow;
        g_ecu2.tx_busy   = st.txBusy;
        g_ecu2.esr       = CAN1->ESR;
        g_ecu2.loops++;
    }
}
