/* CanIf_Cfg.c — Bảng CanIf cho test loopback ECU2: gửi 0x080 và nhận lại 0x080. */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x080U, 8U },          /* TxPduId 0: Pedal */
};
const uint8_t CanIf_TxPduCount = 1U;

const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x080U, 8U, 0U },      /* 0x080 -> PDU nhận 0 của COM (chỉ có ở test) */
};
const uint8_t CanIf_RxPduCount = 1U;
