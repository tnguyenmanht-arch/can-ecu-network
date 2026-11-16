/*
 * CanIf_Cfg.c — Bảng CanIf của ECU1_VCU
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU1_VCU
 */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x100U, 8U },   /* TxPduId 0: VehSpeed */
    { 0x110U, 8U },   /* TxPduId 1: VcuStatus */
    { 0x400U, 8U },   /* TxPduId 2: Battery */
};
const uint8_t CanIf_TxPduCount = 3U;

const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x080U, 8U, 0U },   /* Pedal -> PDU nhận 0 của COM */
    { 0x300U, 8U, 1U },   /* BodyStatus -> PDU nhận 1 của COM */
};
const uint8_t CanIf_RxPduCount = 2U;
