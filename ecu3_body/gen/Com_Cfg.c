/*
 * Com_Cfg.c — Bảng COM của ECU3_Body
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU3_Body
 */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu                          start len signed initRaw */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          0u,  1u, 0u,          0u },   /* BodyStatus.DoorFL: 0|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          1u,  1u, 0u,          0u },   /* BodyStatus.DoorFR: 1|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          2u,  1u, 0u,          0u },   /* BodyStatus.DoorRL: 2|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          3u,  1u, 0u,          0u },   /* BodyStatus.DoorRR: 3|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          8u,  1u, 0u,          0u },   /* BodyStatus.TurnLeft: 8|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,          9u,  1u, 0u,          0u },   /* BodyStatus.TurnRight: 9|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,         16u,  2u, 0u,        0x3u },   /* BodyStatus.Headlight: 16|2@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_LockStatus,          0u,  2u, 0u,        0x3u },   /* LockStatus.LockState: 0|2@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_LockStatus,          8u,  2u, 0u,        0x3u },   /* LockStatus.LockSource: 8|2@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_LockStatus,         16u,  4u, 0u,        0xFu },   /* LockStatus.LockCmdCounterEcho: 16|4@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_LockStatus,         24u,  2u, 0u,        0x3u },   /* LockStatus.LockCmdResult: 24|2@1+, SNA */
    { COM_DIR_RX, COM_RXPDU_Pedal,               8u,  1u, 0u,          0u },   /* Pedal.Brake: 8|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_VehSpeed,            0u, 16u, 0u,     0xFFFFu },   /* VehSpeed.VehicleSpeed: 0|16@1+, SNA */
    { COM_DIR_RX, COM_RXPDU_LockCommand,         0u,  2u, 0u,        0x3u },   /* LockCommand.LockReq: 0|2@1+, SNA */
    { COM_DIR_RX, COM_RXPDU_LockCommand,         8u,  4u, 0u,        0xFu },   /* LockCommand.LockCmdCounter: 8|4@1+, SNA */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType                     cycle  minDelay */
    { 0u,            8u,  COM_SEND_CYCLIC_ON_CHANGE,    100u,    20u },   /* 0x300 BodyStatus */
    { 1u,            8u,  COM_SEND_CYCLIC_ON_CHANGE,    100u,    20u },   /* 0x310 LockStatus */
};

const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    /* dlc  timeout */
    { 8u,  100u },   /* 0x080 Pedal */
    { 8u,  100u },   /* 0x100 VehSpeed */
    { 8u,    0u },   /* 0x500 LockCommand */
};
