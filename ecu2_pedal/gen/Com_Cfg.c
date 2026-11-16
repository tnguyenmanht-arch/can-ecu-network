/*
 * Com_Cfg.c — Bảng COM của ECU2_Pedal
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU2_Pedal
 */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu                          start len signed initRaw */
    { COM_DIR_TX, COM_TXPDU_Pedal,               0u,  8u, 0u,       0xFFu },   /* Pedal.AccelPedal_pct: 0|8@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_Pedal,               8u,  1u, 0u,          0u },   /* Pedal.Brake: 8|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_Pedal,              16u,  3u, 0u,        0x7u },   /* Pedal.Gear: 16|3@1+, SNA */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType                     cycle  minDelay */
    { 0u,            8u,  COM_SEND_CYCLIC,               20u,     0u },   /* 0x080 Pedal */
};

const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    { 0u, 0u },   /* không nhận gì: 1 ô không dùng (C không cho mảng rỗng) */
};
