/*
 * main.c — Test loopback cho module Can (MCAL, drivers/bxcan/Can.c) trên STM32F103 (GĐ 5 ĐAKS).
 * Kiểm 4 phần mới của Can.c so với bxcan.c (GĐ 4):
 *   ① 3 mailbox      : mỗi chu kỳ gửi dồn 4 khung -> khung thứ 4 phải gặp CAN_BUSY rồi gửi lại được
 *   ② lọc danh sách  : chỉ nhận {0x080, 0x100, 0x500}; khung 0x300 phải bị phần cứng bỏ
 *   ③ ngắt nhận      : khung đi vào qua ngắt -> Can_IsrRx -> CanIf_RxIndication (bản GIẢ ở dưới)
 *   ④ ABOM           : đọc bit ABOM trong CAN1->MCR = 1 (bus-off thật thì kiểm ở test bus 2 board)
 * Loopback (LBKM = 1): chip tự nhận khung mình gửi, không cần node thứ hai.
 * Đọc các biến g_* bằng Live Expressions trong CubeIDE hoặc STM32_Programmer_CLI.
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "Can.h"
#include "CanIf.h"

/* ===== Đồng hồ mili-giây ===== */
volatile uint32_t g_tick_ms = 0;

void SysTick_Handler(void)
{
    g_tick_ms++;                       /* ngắt mỗi 1 ms */
}

/* ===== Bộ đếm, đọc bằng debugger ===== */
volatile uint8_t  g_clk_err    = 0;    /* clock_init(): 0 OK */
volatile uint8_t  g_init_err   = 0;    /* 0 OK, 1 Can_Init lỗi, 2 Can_SetRxFilter lỗi */
volatile uint32_t g_abom       = 0;    /* đọc lại bit ABOM sau Can_Init: phải = 1 */
volatile uint8_t  g_seq        = 0;    /* số thứ tự chu kỳ, ghi vào byte 1 của mọi khung */

volatile uint32_t g_tx_ok      = 0;    /* số khung nạp được vào mailbox */
volatile uint32_t g_tx_busy    = 0;    /* số lần gặp CAN_BUSY (đủ 3 mailbox đang bận) */
volatile uint32_t g_tx_fail    = 0;    /* chờ mailbox quá 5 ms vẫn bận -> bỏ khung */

volatile uint32_t g_isr        = 0;    /* số lần vào hàm ngắt CAN RX0 */
volatile uint32_t g_rx_080     = 0;    /* khung nhận được theo từng ID */
volatile uint32_t g_rx_100     = 0;
volatile uint32_t g_rx_500     = 0;
volatile uint32_t g_rx_other   = 0;    /* ID ngoài danh sách lọt qua bộ lọc: phải = 0 */
volatile uint32_t g_rx_bad     = 0;    /* sai DLC / sai nội dung: phải = 0 */

/* ===== CanIf GIẢ (stub): thay cho bsw/canif/CanIf.c khi chưa viết.
 * Can_IsrRx gọi hàm này trong ngắt cho mỗi khung. Ở đây chỉ đếm + kiểm nội dung. ===== */
void CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc)
{
    /* Khung đúng: 8 byte, byte 0 = 8 bit thấp của ID, byte 1 = số chu kỳ hiện tại */
    if ((dlc != 8U) || (data[0] != (uint8_t)(canId & 0xFFU)) || (data[1] != g_seq))
    {
        g_rx_bad++;
    }

    switch (canId)
    {
        case 0x080U: g_rx_080++;   break;
        case 0x100U: g_rx_100++;   break;
        case 0x500U: g_rx_500++;   break;
        default:     g_rx_other++; break;
    }
}

/* ===== Hàm ngắt CAN RX0 của F103 (vector số 20, dùng chung tên với USB) ===== */
void USB_LP_CAN1_RX0_IRQHandler(void)
{
    g_isr++;
    Can_IsrRx();
}

/* Gửi 1 khung; nếu cả 3 mailbox bận thì đếm 1 lần BUSY rồi thử lại tới khi được,
 * tối đa 5 ms (một khung ở 500 kbit/s chỉ mất ~0,25 ms nên 5 ms là rất dư). */
static void send_frame(uint16_t id)
{
    uint8_t  d[8] = {0U};
    uint32_t t_start = g_tick_ms;
    Std_ReturnType r;

    d[0] = (uint8_t)(id & 0xFFU);      /* để bên nhận kiểm ID khớp nội dung */
    d[1] = g_seq;                      /* để bên nhận phát hiện khung cũ */

    r = Can_Write(id, d, 8U);
    if (r == CAN_BUSY)
    {
        g_tx_busy++;
        while (r == CAN_BUSY)
        {
            if ((g_tick_ms - t_start) >= 5U)
            {
                g_tx_fail++;
                return;
            }
            r = Can_Write(id, d, 8U);
        }
    }

    if (r == E_OK)
    {
        g_tx_ok++;
    }
    else
    {
        g_tx_fail++;                   /* E_NOT_OK: tham số sai, không được xảy ra */
    }
}

int main(void)
{
    /* ECU giả này nhận 3 ID (giống ECU3: Pedal, VehSpeed, LockCommand) */
    static const uint16_t rx_ids[] = {0x080U, 0x100U, 0x500U};
    uint32_t t_last;

    /* 72 MHz từ HSE, APB1 = 36 MHz; lỗi thì vẫn chạy ở HSI để còn đọc bộ đếm */
    g_clk_err = clock_init();
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);   /* ngắt mỗi 1 ms */

    /* Thứ tự khởi động giống thiết kế: Init -> lọc -> bật ngắt */
    if (Can_Init(0x40050008U) != E_OK)         /* 500 kbit/s, LBKM = 1 (loopback) */
    {
        g_init_err = 1U;
        while (1) { }                          /* dừng để đọc mã lỗi */
    }
    g_abom = (CAN1->MCR & CAN_MCR_ABOM) ? 1U : 0U;

    if (Can_SetRxFilter(rx_ids, (uint8_t)(sizeof(rx_ids) / sizeof(rx_ids[0]))) != E_OK)
    {
        g_init_err = 2U;
        while (1) { }
    }

    Can_EnableRxIrq();

    t_last = g_tick_ms;
    while (1)
    {
        /* Lịch cố định 100 ms */
        while ((g_tick_ms - t_last) < 100U) { }
        t_last += 100U;

        g_seq++;

        /* Gửi dồn 4 khung liền nhau: 3 khung đầu lấp đủ 3 mailbox,
         * khung thứ 4 phải gặp CAN_BUSY. 0x300 KHÔNG có trong danh sách lọc. */
        send_frame(0x080U);
        send_frame(0x100U);
        send_frame(0x300U);
        send_frame(0x500U);
    }
}
