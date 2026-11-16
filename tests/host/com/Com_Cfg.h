/*
 * Com_Cfg.h — Bảng COM GIẢ cho unit test trên PC. Gom đủ các kiểu tín hiệu/PDU cần kiểm,
 * lấy đúng vị trí bit từ can/vehicle.dbc 1.0:
 *   TX PDU 0 Pedal      (Cyclic 20 ms)                   : AccelPedal_pct, Brake, Gear
 *   TX PDU 1 BodyStatus (CyclicAndOnChange 100 ms, 20 ms) : DoorFL, Headlight
 *   RX PDU 0 VehSpeed   (timeout 100 ms)                  : VehicleSpeed, MotorRpm (CÓ DẤU), GearActual
 *   RX PDU 1 LockCommand (sự kiện, không timeout)         : LockReq, LockCmdCounter
 */
#ifndef COM_CFG_H
#define COM_CFG_H

#include "Com_Types.h"

#define COM_MAIN_PERIOD_MS  10u
#define COM_NUM_SIGNALS     10u
#define COM_NUM_TX_PDU      2u
#define COM_NUM_RX_PDU      2u

#define COM_SIG_AccelPedal_pct   0u
#define COM_SIG_Brake            1u
#define COM_SIG_Gear             2u
#define COM_SIG_DoorFL           3u
#define COM_SIG_Headlight        4u
#define COM_SIG_VehicleSpeed     5u
#define COM_SIG_MotorRpm         6u
#define COM_SIG_GearActual       7u
#define COM_SIG_LockReq          8u
#define COM_SIG_LockCmdCounter   9u

#define COM_TXPDU_Pedal          0u
#define COM_TXPDU_BodyStatus     1u
#define COM_RXPDU_VehSpeed       0u
#define COM_RXPDU_LockCommand    1u

extern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];
extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];
extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];

#endif /* COM_CFG_H */
