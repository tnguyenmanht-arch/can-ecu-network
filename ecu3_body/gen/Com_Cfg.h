/*
 * Com_Cfg.h — Cấu hình COM của ECU3_Body
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU3_Body
 */
#ifndef COM_CFG_H
#define COM_CFG_H

#include "Com_Types.h"

#define COM_MAIN_PERIOD_MS  10u    /* Com_MainFunctionRx/Tx gọi mỗi 10 ms */

#define COM_NUM_SIGNALS     15u
#define COM_NUM_TX_PDU      2u
#define COM_NUM_RX_PDU      3u

/* Số hiệu tín hiệu = chỉ số trong Com_SignalConfig[] */
#define COM_SIG_DoorFL                 0u
#define COM_SIG_DoorFR                 1u
#define COM_SIG_DoorRL                 2u
#define COM_SIG_DoorRR                 3u
#define COM_SIG_TurnLeft               4u
#define COM_SIG_TurnRight              5u
#define COM_SIG_Headlight              6u
#define COM_SIG_LockState              7u
#define COM_SIG_LockSource             8u
#define COM_SIG_LockCmdCounterEcho     9u
#define COM_SIG_LockCmdResult          10u
#define COM_SIG_Brake                  11u
#define COM_SIG_VehicleSpeed           12u
#define COM_SIG_LockReq                13u
#define COM_SIG_LockCmdCounter         14u

/* Số hiệu PDU gửi = chỉ số trong Com_TxPduConfig[] */
#define COM_TXPDU_BodyStatus           0u   /* 0x300 */
#define COM_TXPDU_LockStatus           1u   /* 0x310 */

/* Số hiệu PDU nhận = chỉ số trong Com_RxPduConfig[] */
#define COM_RXPDU_Pedal                0u   /* 0x080 */
#define COM_RXPDU_VehSpeed             1u   /* 0x100 */
#define COM_RXPDU_LockCommand          2u   /* 0x500 */

extern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];
extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];
extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];

#endif /* COM_CFG_H */
