/*
 * schm_com_f407.c — Vùng tới hạn của COM cho ECU1 (STM32F407 + Trampoline OSEK).
 * COM gọi SchM_Enter_Com / SchM_Exit_Com quanh đoạn chép bộ đệm PDU nhận mà ISR2 CanRxIsr cũng ghi
 * (Com.c: Com_ReceiveSignal, Com_MainFunctionRx). Chỉ gọi từ task, không gọi từ ISR.
 *
 * Bản F103 (schm_com_f103.c) tắt ngắt bằng PRIMASK. Ở ECU1 KHÔNG được làm vậy: ngắt thuộc quyền OS,
 * nên dùng dịch vụ OSEK SuspendOSInterrupts / ResumeOSInterrupts. Hai hàm này chặn mọi ISR loại 2
 * (gồm CanRxIsr), cho phép lồng nhau (OS tự đếm), và không cần Resource.
 * Đoạn bị chặn rất ngắn (chép 8 byte hoặc đọc cờ), khung CAN tới trong lúc đó nằm chờ ở FIFO0
 * (3 chỗ) rồi được xử lý ngay sau ResumeOSInterrupts.
 */
#include "tpl_os.h"
#include "SchM_Com.h"

void SchM_Enter_Com(void)
{
    SuspendOSInterrupts();
}

void SchM_Exit_Com(void)
{
    ResumeOSInterrupts();
}
