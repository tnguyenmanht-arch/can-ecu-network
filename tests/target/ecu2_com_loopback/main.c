/*
 * main.c — Test GHÉP 3 TẦNG trên STM32F103 (GĐ 5): COM + CanIf + Can chạy thật, loopback.
 *
 * Mỗi 10 ms (lịch cố định theo SysTick), đúng thứ tự Task_10ms của thiết kế:
 *   1. "SWC" giả: ghi Ga/Phanh/Số          -> Com_SendSignal (chỉ ghi bộ đệm)
 *   2. Com_MainFunctionRx                  -> kiểm timeout PDU nhận
 *   3. "SWC" giả: đọc lại Ga/Phanh/Số       -> Com_ReceiveSignal, so với giá trị đã ghi
 *   4. Com_MainFunctionTx                  -> Pedal tới hạn (20 ms) -> CanIf_Transmit -> Can_Write
 * Loopback (LBKM): khung tự quay về -> ngắt -> Can_IsrRx -> CanIf_RxIndication -> Com_RxIndication.
 *
 * Giá trị "SWC" ghi: bộ đếm k tăng mỗi 100 ms (0..200), Ga = k, Phanh = k & 1, Số = (k >> 1) & 3.
 * Ba tín hiệu cùng suy từ k nên lúc nào đọc cũng phải "khớp nhau" (kiểm đọc không bị xé giữa chừng),
 * và giữa mỗi khoảng 100 ms (sau ít nhất 2 lần gửi) Ga đọc lại phải bằng k (kiểm giá trị đi hết vòng).
 * Đọc các biến g_* bằng HOTPLUG (xem README.md).
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "Can.h"
#include "CanIf.h"
#include "Com.h"
#include "Com_Cfg.h"

#define APP_PERIOD_MS     10U
#define K_PERIOD_MS       100U   /* k đổi mỗi 100 ms */
#define K_CHECK_PHASE_MS  50U    /* kiểm bằng nhau ở giữa khoảng: đã qua >= 2 lần gửi 20 ms */
#define WARMUP_MS         200U   /* bỏ qua timeout lúc mới chạy (chưa có khung đầu) */

/* ===== Đồng hồ mili-giây ===== */
volatile uint32_t g_tick_ms = 0;
void SysTick_Handler(void) { g_tick_ms++; }

/* ===== Ngắt CAN RX0 của F103 -> MCAL ===== */
volatile uint32_t g_isr = 0;           /* số lần vào ngắt nhận */
void USB_LP_CAN1_RX0_IRQHandler(void)
{
    g_isr++;
    Can_IsrRx();
}

/* ===== Bộ đếm kiểm chứng ===== */
volatile uint8_t  g_clk_err     = 0;
volatile uint8_t  g_init_err    = 0;   /* 0 OK, 1 Can_Init lỗi, 2 CanIf_Init lỗi bộ lọc */
volatile uint32_t g_k           = 0;   /* giá trị Ga "SWC" đang ghi */
volatile uint32_t g_rx_match    = 0;   /* giữa khoảng 100 ms: Ga đọc lại == k */
volatile uint32_t g_rx_mismatch = 0;   /* giữa khoảng 100 ms: Ga đọc lại != k */
volatile uint32_t g_rx_torn     = 0;   /* 3 tín hiệu cùng PDU không khớp nhau (đọc bị xé) */
volatile uint32_t g_rx_timeout  = 0;   /* COM_E_TIMEOUT sau giai đoạn khởi động */
volatile uint32_t g_overrun     = 0;   /* lần lặp 10 ms bị trễ quá 1 chu kỳ */
volatile uint32_t g_canif_busy  = 0;   /* CanIf_GetStats: txBusy */
volatile uint32_t g_canif_dlc   = 0;   /* rxDlcError */
volatile uint32_t g_canif_unk   = 0;   /* rxUnknownId */
volatile int32_t  g_last_accel  = -1;  /* giá trị Ga đọc lại gần nhất (xem bằng mắt) */

int main(void)
{
    uint32_t t_last;
    uint32_t t_app = 0U;               /* ms kể từ lúc bắt đầu vòng lặp */
    int32_t  acc, brk, gear;
    Std_ReturnType r1, r2, r3;
    CanIf_StatsType st;

    g_clk_err = clock_init();
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);

    /* Khởi động đúng thứ tự thiết kế: Can -> CanIf (đặt lọc) -> COM -> bật ngắt nhận */
    if (Can_Init(0x40050008U) != E_OK)           /* 500 kbit/s, LBKM = 1 */
    {
        g_init_err = 1U;
        while (1) { }
    }
    CanIf_Init();
    CanIf_GetStats(&st);
    if (st.initError != 0U)
    {
        g_init_err = 2U;
        while (1) { }
    }
    Com_Init();
    Can_EnableRxIrq();

    t_last = g_tick_ms;
    while (1)
    {
        while ((g_tick_ms - t_last) < APP_PERIOD_MS) { }
        t_last += APP_PERIOD_MS;
        if ((g_tick_ms - t_last) >= APP_PERIOD_MS) { g_overrun++; }
        t_app += APP_PERIOD_MS;

        /* 1. "SWC" ghi: k đổi mỗi 100 ms */
        if ((t_app % K_PERIOD_MS) == 0U)
        {
            g_k = (g_k + 1U) % 201U;             /* Ga 0..200 = 0..100 % */
        }
        (void)Com_SendSignal(COM_SIG_AccelPedal_pct, (int32_t)g_k);
        (void)Com_SendSignal(COM_SIG_Brake, (int32_t)(g_k & 1U));
        (void)Com_SendSignal(COM_SIG_Gear, (int32_t)((g_k >> 1) & 3U));

        /* 2. Kiểm timeout PDU nhận */
        Com_MainFunctionRx();

        /* 3. "SWC" đọc lại */
        r1 = Com_ReceiveSignal(COM_SIG_AccelPedal_pct_Rx, &acc);
        r2 = Com_ReceiveSignal(COM_SIG_Brake_Rx, &brk);
        r3 = Com_ReceiveSignal(COM_SIG_Gear_Rx, &gear);
        if ((r1 != E_OK) || (r2 != E_OK) || (r3 != E_OK))
        {
            if (t_app > WARMUP_MS) { g_rx_timeout++; }
        }
        else
        {
            g_last_accel = acc;
            /* Ba tín hiệu cùng một khung -> phải cùng suy từ một k */
            if ((brk != (acc & 1)) || (gear != ((acc >> 1) & 3)))
            {
                g_rx_torn++;
            }
            /* Giữa khoảng 100 ms: giá trị đã đi hết vòng -> phải bằng k */
            if ((t_app % K_PERIOD_MS) == K_CHECK_PHASE_MS)
            {
                if (acc == (int32_t)g_k) { g_rx_match++; } else { g_rx_mismatch++; }
            }
        }

        /* 4. Gửi các PDU tới hạn */
        Com_MainFunctionTx();

        /* Chép bộ đếm của CanIf ra RAM để đọc HOTPLUG */
        CanIf_GetStats(&st);
        g_canif_busy = st.txBusy;
        g_canif_dlc  = st.rxDlcError;
        g_canif_unk  = st.rxUnknownId;
    }
}
