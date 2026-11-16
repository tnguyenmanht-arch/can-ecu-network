/*
 * CanIf_Cfg.c — Bảng CanIf của ECU3_Body
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU3_Body
 */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x300U, 8U },   /* TxPduId 0: BodyStatus */
    { 0x310U, 8U },   /* TxPduId 1: LockStatus */
};
const uint8_t CanIf_TxPduCount = 2U;

const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x080U, 8U, 0U },   /* Pedal -> PDU nhận 0 của COM */
    { 0x100U, 8U, 1U },   /* VehSpeed -> PDU nhận 1 của COM */
    { 0x500U, 8U, 2U },   /* LockCommand -> PDU nhận 2 của COM */
};
const uint8_t CanIf_RxPduCount = 3U;
