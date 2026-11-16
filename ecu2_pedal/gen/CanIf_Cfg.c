/*
 * CanIf_Cfg.c — Bảng CanIf của ECU2_Pedal
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU2_Pedal
 */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x080U, 8U },   /* TxPduId 0: Pedal */
};
const uint8_t CanIf_TxPduCount = 1U;

const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x000U, 0U, 0U },   /* không nhận gì: 1 ô không dùng */
};
const uint8_t CanIf_RxPduCount = 0U;
