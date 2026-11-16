/* bus2_f407_rx.c — Test bus thật 2 board, phía NHẬN: Hiwonder V1.2 (ECU1)
 * Mốc 1 (31/10) chạy bằng bxcan.c; từ GĐ 5 (16/11) chuyển sang module Can (Can.h, MCAL).
 * Đây là lần đầu Can.c chạy trên F407 + Trampoline (ISR loại 2). Code Mốc 1 ở tag gd4-bxcan.
 * Vị trí: can-ecu-network/tests/target/bus2_f407_rx/bus2_f407_rx.c
 *
 * Chuỗi: F103 gửi 0x080 mỗi 100 ms → VP230 → PD0 → bộ lọc (chỉ 0x080) → FIFO0 → ngắt CAN1_RX0
 *        → ISR can_rx_isr → Can_IsrRx (đọc + nhả FIFO, tối đa 3 khung)
 *        → CanIf_RxIndication (bản GIẢ trong file này: chép bộ đệm, ActivateTask)
 *        → Task_CanRx (kiểm số thứ tự, đảo LED)
 *        Alarm_Esr 100 ms → Task_EsrCopy chép CAN1->ESR vào RAM (ngoại vi đọc HOTPLUG lúc CPU ngủ ra rác)
 * LED PE10: sáng khi mức THẤP. Buzzer PA8: kêu khi mức CAO.
 * Target Trampoline dùng CMSIS cũ: BSRRL = set (lên 1), BSRRH = reset (về 0). */
#include "tpl_os.h"
#include "stm32f4xx.h"
#include "Can.h"
#include "CanIf.h"

#define LED_PIN      (10U)      /* PE10 */
#define BUZZER_PIN   (8U)       /* PA8  */
#define CAN_BTR_F407_500K  (0x001A0005U)  /* BRP=5 (chia 6), TS1=10 (11 tq), TS2=1 (2 tq), LBKM=0 */

DeclareTask(Task_CanRx);        /* khai báo tên task để ISR gọi ActivateTask */

/* Bộ đệm 1 khung: ISR ghi, Task_CanRx đọc (chép trong Suspend/ResumeOSInterrupts) */
static uint16_t s_rx_id;
static uint8_t  s_rx_data[8];
static uint8_t  s_rx_dlc;

/* Số thứ tự (byte 0) của khung 0x080 trước đó; s_have_last = 0 khi chưa có khung nào */
static uint8_t  s_last_seq;
static uint8_t  s_have_last = 0U;

/* Bộ đếm kiểm chứng — đọc qua ST-Link */
volatile uint8_t  g_init_err = 0;   /* 0 OK, 1 Can_Init lỗi, 2 Can_SetRxFilter lỗi */
volatile uint32_t g_rx_isr   = 0;   /* số khung Can_IsrRx đưa lên CanIf (mọi ID qua bộ lọc) */
volatile uint32_t g_rx_ok    = 0;   /* số khung ID 0x080 Task_CanRx đã xử lý */
volatile uint32_t g_rx_gap   = 0;   /* số lần byte 0 không bằng lần trước + 1 (mất khung hoặc F103 reset) */
volatile uint32_t g_esr      = 0;   /* bản sao CAN1->ESR, cập nhật mỗi 100 ms */
volatile uint32_t g_act_err  = 0;   /* ActivateTask trả lỗi (task chưa chạy xong mà khung mới tới) */

#define APP_Task_Task_CanRx_START_SEC_CODE
#include "tpl_memmap.h"

/* Bíp ngắn trước StartOS: "main đã chạy tới đây" */
static void beep_once(void)
{
    volatile uint32_t i;
    GPIOA->BSRRL = (1U << BUZZER_PIN);             /* buzzer kêu: PA8 = 1 */
    for (i = 0; i < 2000000U; i++) { }             /* chờ thô ~0,1 s (SysTick chưa chạy) */
    GPIOA->BSRRH = (1U << BUZZER_PIN);             /* buzzer tắt: PA8 = 0 */
}

FUNC(int, OS_APPL_CODE) main(void)
{
    static const uint16_t rx_ids[1] = {0x080U};   /* danh sách ID ECU này nhận */

    /* 1. Bật clock GPIOA (bit 0) và GPIOE (bit 4) */
    RCC->AHB1ENR |= (1U << 0) | (1U << 4);

    /* 2. Đặt mức an toàn TRƯỚC khi chuyển sang output: LED tắt = mức cao, buzzer im = mức thấp */
    GPIOE->BSRRL = (1U << LED_PIN);
    GPIOA->BSRRH = (1U << BUZZER_PIN);

    /* 3. MODER: 2 bit mỗi chân, 01 = output; xoá trước rồi ghi */
    GPIOE->MODER &= ~(3U << (LED_PIN * 2U));
    GPIOE->MODER |=  (1U << (LED_PIN * 2U));
    GPIOA->MODER &= ~(3U << (BUZZER_PIN * 2U));
    GPIOA->MODER |=  (1U << (BUZZER_PIN * 2U));

    /* 4. Cho phép debug khi CPU ngủ (idle chạy wfe) */
    DBGMCU->CR |= DBGMCU_CR_DBG_SLEEP;

    /* 5. CAN1 theo thứ tự khởi động của thiết kế: Init → lọc ở đây, bật ngắt ở StartupHook
     *    - Can_Init: 500 kbit/s, chế độ thường, bật ABOM
     *    - Can_SetRxFilter: chỉ nhận 0x080 (ECU1 thật nhận nhiều ID hơn, CanIf_Init sẽ truyền danh sách)
     *    - KHÔNG bật ngắt ở đây: khung tới lúc này chỉ nằm chờ trong FIFO0 (FMPIE0 còn tắt) */
    if (Can_Init(CAN_BTR_F407_500K) != E_OK)
    {
        g_init_err = 1U;
    }
    else if (Can_SetRxFilter(rx_ids, 1U) != E_OK)
    {
        g_init_err = 2U;
    }

    beep_once();                         /* nghe bíp = main chạy tới đây */
    StartOS(OSDEFAULTAPPMODE);           /* không bao giờ trả về */
    return 0;
}

/* StartupHook: Trampoline gọi BÊN TRONG StartOS, sau khi kernel đã khởi tạo (tpl_init_os)
 * và trước khi task đầu tiên chạy (OIL: STARTUPHOOK = TRUE).
 * Đây là chỗ DUY NHẤT an toàn để bật ngắt ISR loại 2. Bản 16/11 đầu tiên bật ngắt trong main
 * (trước StartOS) -> khung của F103 tới trong lúc bíp -> Trampoline xử lý ISR2 khi kernel
 * chưa khởi tạo -> ghi vào địa chỉ sai -> BusFault IMPRECISERR -> HardFault, OS không bao giờ chạy.
 * Đúng như Can.h ghi: Can_EnableRxIrq "Ai gọi: StartupHook (ECU1)". */
FUNC(void, OS_CODE) StartupHook(void)
{
    if (g_init_err == 0U)
    {
        Can_EnableRxIrq();               /* FMPIE0 + NVIC IRQ 20 */
    }
}

/* Task nhận: chạy khi ISR kích hoạt; kiểm số thứ tự, đảo LED mỗi khung */
TASK(Task_CanRx)
{
    uint16_t id;
    uint8_t  data[8];
    uint8_t  i;

    SuspendOSInterrupts();                   /* chặn ISR2 trước khi chép bộ đệm */
    id = s_rx_id;
    for (i = 0U; i < 8U; i++) { data[i] = s_rx_data[i]; }
    ResumeOSInterrupts();                    /* mở lại */

    if (id == 0x080U)
    {
        g_rx_ok++;
        /* uint8_t quay vòng: 255 + 1 = 0 */
        if ((s_have_last != 0U) && (data[0] != (uint8_t)(s_last_seq + 1U)))
        {
            g_rx_gap++;
        }
        s_last_seq  = data[0];
        s_have_last = 1U;
    }

    if ((GPIOE->ODR & (1U << LED_PIN)) != 0U)    /* đang 1 (LED tắt) */
    {
        GPIOE->BSRRH = (1U << LED_PIN);          /* → 0: LED sáng */
    }
    else
    {
        GPIOE->BSRRL = (1U << LED_PIN);          /* → 1: LED tắt */
    }
    TerminateTask();
}

#define APP_Task_Task_CanRx_STOP_SEC_CODE
#include "tpl_memmap.h"

#define APP_Task_Task_EsrCopy_START_SEC_CODE
#include "tpl_memmap.h"

/* Task do Alarm_Esr gọi mỗi 100 ms: chép thanh ghi lỗi CAN ra RAM để đọc HOTPLUG không cần halt */
TASK(Task_EsrCopy)
{
    g_esr = CAN1->ESR;
    TerminateTask();
}

#define APP_Task_Task_EsrCopy_STOP_SEC_CODE
#include "tpl_memmap.h"

#define APP_ISR_can_rx_isr_START_SEC_CODE
#include "tpl_memmap.h"

/* ISR loại 2: ngắt CAN1_RX0 (FIFO0 có khung). Mọi việc đọc + nhả FIFO nằm trong Can_IsrRx (MCAL) */
ISR(can_rx_isr)
{
    Can_IsrRx();
}

/* CanIf GIẢ (stub), thay bsw/canif/CanIf.c khi chưa viết. Can_IsrRx gọi hàm này cho mỗi khung,
 * vẫn đang trong ngữ cảnh ISR loại 2 -> được phép gọi ActivateTask. */
void CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc)
{
    uint8_t i;

    s_rx_id  = canId;
    s_rx_dlc = dlc;
    for (i = 0U; i < 8U; i++) { s_rx_data[i] = data[i]; }   /* Can_IsrRx luôn đưa mảng 8 byte */

    g_rx_isr++;
    if (ActivateTask(Task_CanRx) != E_OK)                    /* giao việc xử lý cho task */
    {
        g_act_err++;
    }
}

#define APP_ISR_can_rx_isr_STOP_SEC_CODE
#include "tpl_memmap.h"
