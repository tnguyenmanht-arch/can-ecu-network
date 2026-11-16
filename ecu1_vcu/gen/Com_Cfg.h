/*
 * Com_Cfg.h — Cấu hình COM của ECU1_VCU
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU1_VCU
 */
#ifndef COM_CFG_H
#define COM_CFG_H

#include "Com_Types.h"

#define COM_MAIN_PERIOD_MS  10u    /* Com_MainFunctionRx/Tx gọi mỗi 10 ms */

#define COM_NUM_SIGNALS     18u
#define COM_NUM_TX_PDU      3u
#define COM_NUM_RX_PDU      2u

/* Số hiệu tín hiệu = chỉ số trong Com_SignalConfig[] */
#define COM_SIG_VehicleSpeed           0u
#define COM_SIG_MotorRpm               1u
#define COM_SIG_GearActual             2u
#define COM_SIG_IgnitionOn             3u
#define COM_SIG_ReadyState             4u
#define COM_SIG_PedalLost              5u
#define COM_SIG_BodyLost               6u
#define COM_SIG_DoorWarnLevel          7u
#define COM_SIG_Soc_pct                8u
#define COM_SIG_BattVoltage            9u
#define COM_SIG_LowBattWarn            10u
#define COM_SIG_AccelPedal_pct         11u
#define COM_SIG_Brake                  12u
#define COM_SIG_Gear                   13u
#define COM_SIG_DoorFL                 14u
#define COM_SIG_DoorFR                 15u
#define COM_SIG_DoorRL                 16u
#define COM_SIG_DoorRR                 17u

/* Số hiệu PDU gửi = chỉ số trong Com_TxPduConfig[] */
#define COM_TXPDU_VehSpeed             0u   /* 0x100 */
#define COM_TXPDU_VcuStatus            1u   /* 0x110 */
#define COM_TXPDU_Battery              2u   /* 0x400 */

/* Số hiệu PDU nhận = chỉ số trong Com_RxPduConfig[] */
#define COM_RXPDU_Pedal                0u   /* 0x080 */
#define COM_RXPDU_BodyStatus           1u   /* 0x300 */

extern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];
extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];
extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];

#endif /* COM_CFG_H */
