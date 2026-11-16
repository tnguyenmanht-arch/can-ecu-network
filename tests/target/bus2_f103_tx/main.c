/*
 * main.c — Test bus thật 2 board, phía GỬI: STM32F103 (ECU2 tạm thời).
 * Mốc 1 (31/10) chạy bằng bxcan.c; từ GĐ 5 (16/11) chuyển sang module Can (Can.h, MCAL).
 * Code Mốc 1 còn nguyên ở tag gd4-bxcan.
 *
 * Mỗi 100 ms gửi khung 0x080, 8 byte, byte 0 = số thứ tự 0–255 quay vòng, các byte khác 0.
 * Chế độ thường (LBKM = 0): khung chỉ gửi xong khi có node khác ACK (ở đây là F407).
 *
 * MỚI ở GĐ 5 — theo dõi bus-off để kiểm ABOM (tự thoát bus-off):
 *   SysTick (1 ms) đọc CAN1->ESR, bắt cạnh bit BOFF: 0 -> 1 = vào bus-off, 1 -> 0 = tự thoát.
 *   Gây lỗi bằng cách rút dây CAN RX (PB8 <- chân R của SN65HVD230) vài giây rồi cắm lại:
 *   PB8 có pull-up nên luôn đọc "lặn" -> mỗi bit trội gửi đi đọc lại thành lặn -> lỗi bit
 *   (LEC = 5) -> TEC +8 mỗi lần -> bus-off. Đúng lỗi đã gặp ở Mốc 1 (đầu dupont loe).
 * Đọc các biến g_* qua ST-Link HOTPLUG (xem README.md).
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "Can.h"

/* ===== Đồng hồ mili-giây + theo dõi bus-off ===== */
volatile uint32_t g_tick_ms     = 0;

volatile uint32_t g_esr         = 0;   /* bản sao CAN1->ESR, cập nhật mỗi 1 ms */
volatile uint32_t g_boff_enter  = 0;   /* số lần vào bus-off (cạnh BOFF 0 -> 1) */
volatile uint32_t g_boff_exit   = 0;   /* số lần tự thoát bus-off (cạnh BOFF 1 -> 0) nhờ ABOM */
volatile uint32_t g_boff_ms     = 0;   /* tổng số ms nằm trong bus-off */
volatile uint32_t g_tec_max     = 0;   /* TEC lớn nhất từng thấy (8 bit thấp của bộ đếm 9 bit) */
volatile uint32_t g_abom        = 0;   /* đọc lại bit ABOM sau Can_Init: phải = 1 */

static uint8_t s_boff_last = 0U;       /* trạng thái BOFF ở lần đọc trước */

void SysTick_Handler(void)
{
    uint32_t esr;
    uint32_t tec;
    uint8_t  boff;

    g_tick_ms++;                                       /* ngắt mỗi 1 ms */

    esr  = CAN1->ESR;
    g_esr = esr;
    boff = ((esr & CAN_ESR_BOFF) != 0U) ? 1U : 0U;
    tec  = (esr & CAN_ESR_TEC) >> CAN_ESR_TEC_Pos;

    if (tec > g_tec_max) { g_tec_max = tec; }

    if ((boff != 0U) && (s_boff_last == 0U)) { g_boff_enter++; }   /* vừa vào bus-off */
    if ((boff == 0U) && (s_boff_last != 0U)) { g_boff_exit++;  }   /* vừa tự thoát   */
    if (boff != 0U) { g_boff_ms++; }

    s_boff_last = boff;
}

/* ===== Bộ đếm gửi, đọc bằng debugger ===== */
volatile uint8_t  g_clk_err  = 0;   /* kết quả clock_init(): 0 OK */
volatile uint8_t  g_init_err = 0;   /* 0 OK, 1 Can_Init lỗi, 2 Can_SetRxFilter lỗi */
volatile uint32_t g_tx_req   = 0;   /* số khung Can_Write nhận (E_OK) */
volatile uint32_t g_tx_busy  = 0;   /* số lần Can_Write trả CAN_BUSY (cả 3 mailbox đang chờ) */
volatile uint32_t g_tx_done  = 0;   /* số khung TSR báo TXOK = đã có node ACK */

/* Đếm các mailbox vừa gửi xong (RQCPx = 1): TXOKx = 1 thì cộng g_tx_done, rồi xoá cờ.
 * RQCPx là bit rc_w1: ghi 1 xoá luôn TXOKx, ALSTx, TERRx -> dùng "=" không dùng "|=".
 * Ghi "=" chỉ chứa RQCP thì các bit khác của TSR được ghi 0 -> không bị ảnh hưởng. */
static void check_tx_done(void)
{
    static const uint32_t rqcp[3] = {CAN_TSR_RQCP0, CAN_TSR_RQCP1, CAN_TSR_RQCP2};
    static const uint32_t txok[3] = {CAN_TSR_TXOK0, CAN_TSR_TXOK1, CAN_TSR_TXOK2};
    uint32_t tsr = CAN1->TSR;
    uint32_t i;

    for (i = 0U; i < 3U; i++)
    {
        if ((tsr & rqcp[i]) != 0U)
        {
            if ((tsr & txok[i]) != 0U)
            {
                g_tx_done++;
            }
            CAN1->TSR = rqcp[i];
        }
    }
}

int main(void)
{
    const uint16_t tx_id = 0x080U;     /* khung Pedal */
    uint8_t  tx[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
    uint8_t  seq = 0U;                 /* bộ đếm byte 0, uint8_t tự quay vòng 255 -> 0 */
    uint32_t t_last;
    Std_ReturnType r;

    /* 72 MHz từ HSE. Lỗi thì vẫn chạy tiếp ở HSI 8 MHz, không dừng, để còn đọc bộ đếm */
    g_clk_err = clock_init();
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);   /* ngắt mỗi 1 ms */

    /* BRP=8, TS1=5, TS2=0, SJW=0, LBKM=0 (APB1 = 36 MHz): 500 kbit/s, 8 tq, mẫu 87,5 % */
    if (Can_Init(0x00050008U) != E_OK)
    {
        g_init_err = 1U;
        while (1) { }                          /* dừng để đọc mã lỗi */
    }
    g_abom = ((CAN1->MCR & CAN_MCR_ABOM) != 0U) ? 1U : 0U;

    /* Bên gửi không cần nhận khung nào: danh sách rỗng = không bật bank lọc nào.
     * (Vẫn ACK khung của node khác: ACK làm ở phần cứng, trước bộ lọc.)
     * Không gọi Can_EnableRxIrq vì không có gì để nhận. */
    if (Can_SetRxFilter((const uint16_t *)0, 0U) != E_OK)
    {
        g_init_err = 2U;
        while (1) { }
    }

    t_last = g_tick_ms;
    while (1)
    {
        /* 1. Chờ đủ 100 ms kể từ lần gửi trước (lịch cố định, không trôi) */
        while ((g_tick_ms - t_last) < 100U) { }
        t_last += 100U;

        /* 2. Đếm các khung trước đã gửi xong */
        check_tx_done();

        /* 3. Gửi khung mới; bận thì đếm bận, giữ nguyên số thứ tự */
        tx[0] = seq;
        r = Can_Write(tx_id, tx, 8U);
        if (r == CAN_BUSY)
        {
            g_tx_busy++;
            continue;
        }
        if (r == E_OK)
        {
            g_tx_req++;
            seq++;
        }
    }
}
