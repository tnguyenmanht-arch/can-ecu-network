/*
 * CanIf_Cfg_test.c — Bảng CanIf giả lập ECU3 (Body) cho unit test trên PC.
 * Giống bảng thật của ECU3 theo DBC 1.0: nhận Pedal, VehSpeed, LockCommand; gửi BodyStatus, LockStatus.
 */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x300U, 8U },   /* TxPduId 0: BodyStatus */
    { 0x310U, 8U },   /* TxPduId 1: LockStatus */
};
const uint8_t CanIf_TxPduCount = (uint8_t)(sizeof(CanIf_TxPduConfig) / sizeof(CanIf_TxPduConfig[0]));

const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x080U, 8U, 0U },   /* Pedal       -> PDU nhận 0 của COM */
    { 0x100U, 8U, 1U },   /* VehSpeed    -> PDU nhận 1 */
    { 0x500U, 8U, 2U },   /* LockCommand -> PDU nhận 2 */
};
const uint8_t CanIf_RxPduCount = (uint8_t)(sizeof(CanIf_RxPduConfig) / sizeof(CanIf_RxPduConfig[0]));
