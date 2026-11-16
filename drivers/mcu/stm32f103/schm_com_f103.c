/*
 * schm_com_f103.c — Vùng tới hạn của COM cho F103 KHÔNG có OS (ECU2, ECU3).
 * COM gọi SchM_Enter_Com / SchM_Exit_Com quanh đoạn đọc bộ đệm PDU nhận mà ISR CAN cũng ghi.
 * Ở đây: tắt toàn bộ ngắt (PRIMASK) rồi bật lại. Đoạn bị khoá rất ngắn (chép 8 byte).
 * ECU1 (Trampoline) có bản riêng dùng SuspendOSInterrupts / ResumeOSInterrupts.
 */
#include "stm32f1xx.h"
#include "SchM_Com.h"

/* Nhớ PRIMASK trước khi tắt: nếu nơi gọi đã tắt ngắt sẵn thì Exit KHÔNG được tự bật lại */
static uint32_t s_primask;

void SchM_Enter_Com(void)
{
    uint32_t pm = __get_PRIMASK();
    __disable_irq();
    s_primask = pm;
}

void SchM_Exit_Com(void)
{
    if (s_primask == 0U)
    {
        __enable_irq();
    }
}
