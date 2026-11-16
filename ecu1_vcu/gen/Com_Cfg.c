/*
 * Com_Cfg.c — Bảng COM của ECU1_VCU
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU1_VCU
 */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu                          start len signed initRaw */
    { COM_DIR_TX, COM_TXPDU_VehSpeed,            0u, 16u, 0u,     0xFFFFu },   /* VehSpeed.VehicleSpeed: 0|16@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_VehSpeed,           16u, 16u, 1u,     0x8000u },   /* VehSpeed.MotorRpm: 16|16@1-, SNA */
    { COM_DIR_TX, COM_TXPDU_VehSpeed,           32u,  3u, 0u,        0x7u },   /* VehSpeed.GearActual: 32|3@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_VcuStatus,           0u,  1u, 0u,          0u },   /* VcuStatus.IgnitionOn: 0|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_VcuStatus,           1u,  1u, 0u,          0u },   /* VcuStatus.ReadyState: 1|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_VcuStatus,           2u,  1u, 0u,          0u },   /* VcuStatus.PedalLost: 2|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_VcuStatus,           3u,  1u, 0u,          0u },   /* VcuStatus.BodyLost: 3|1@1+, không có SNA */
    { COM_DIR_TX, COM_TXPDU_VcuStatus,           8u,  3u, 0u,        0x7u },   /* VcuStatus.DoorWarnLevel: 8|3@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_Battery,             0u,  8u, 0u,       0xFFu },   /* Battery.Soc_pct: 0|8@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_Battery,             8u, 16u, 0u,     0xFFFFu },   /* Battery.BattVoltage: 8|16@1+, SNA */
    { COM_DIR_TX, COM_TXPDU_Battery,            24u,  1u, 0u,          0u },   /* Battery.LowBattWarn: 24|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_Pedal,               0u,  8u, 0u,       0xFFu },   /* Pedal.AccelPedal_pct: 0|8@1+, SNA */
    { COM_DIR_RX, COM_RXPDU_Pedal,               8u,  1u, 0u,          0u },   /* Pedal.Brake: 8|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_Pedal,              16u,  3u, 0u,        0x7u },   /* Pedal.Gear: 16|3@1+, SNA */
    { COM_DIR_RX, COM_RXPDU_BodyStatus,          0u,  1u, 0u,          0u },   /* BodyStatus.DoorFL: 0|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_BodyStatus,          1u,  1u, 0u,          0u },   /* BodyStatus.DoorFR: 1|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_BodyStatus,          2u,  1u, 0u,          0u },   /* BodyStatus.DoorRL: 2|1@1+, không có SNA */
    { COM_DIR_RX, COM_RXPDU_BodyStatus,          3u,  1u, 0u,          0u },   /* BodyStatus.DoorRR: 3|1@1+, không có SNA */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType                     cycle  minDelay */
    { 0u,            8u,  COM_SEND_CYCLIC,               20u,     0u },   /* 0x100 VehSpeed */
    { 1u,            8u,  COM_SEND_CYCLIC,              100u,     0u },   /* 0x110 VcuStatus */
    { 2u,            8u,  COM_SEND_CYCLIC,              500u,     0u },   /* 0x400 Battery */
};

const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    /* dlc  timeout */
    { 8u,  100u },   /* 0x080 Pedal */
    { 8u,  500u },   /* 0x300 BodyStatus */
};
