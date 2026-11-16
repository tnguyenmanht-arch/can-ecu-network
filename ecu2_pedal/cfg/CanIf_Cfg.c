/*
 * CanIf_Cfg.c — Bảng CanIf của ECU2 (Pedal), VIẾT TAY theo can/vehicle.dbc 1.0.
 * Gửi 0x080 Pedal (8 byte); không nhận ID nào -> CanIf_Init đặt bộ lọc rỗng.
 */
#include "CanIf_Cfg.h"

const CanIf_TxPduConfigType CanIf_TxPduConfig[] =
{
    { 0x080U, 8U },   /* TxPduId 0: Pedal (COM_TXPDU_Pedal dùng canIfTxPduId = 0) */
};
const uint8_t CanIf_TxPduCount = 1U;

/* Không nhận gì: 1 ô không dùng vì C không cho mảng rỗng */
const CanIf_RxPduConfigType CanIf_RxPduConfig[] =
{
    { 0x000U, 0U, 0U },
};
const uint8_t CanIf_RxPduCount = 0U;
