/* golden_vectors.h — SINH TỰ ĐỘNG bởi gen_vectors.py (cantools 45.1.2) từ can/vehicle.dbc. Không sửa tay. */
#ifndef GOLDEN_VECTORS_H
#define GOLDEN_VECTORS_H
#include <stdint.h>

/* Pedal: AccelPedal_pct=37.0, Brake=1, Gear=3 */
static const uint8_t GOLD_PEDAL_37_BRAKE_D[8] = {0x4A, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00};
/* Pedal: AccelPedal_pct=127.5, Brake=0, Gear=7 */
static const uint8_t GOLD_PEDAL_SNA[8] = {0xFF, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00};
/* VehSpeed: VehicleSpeed=12.34, MotorRpm=-1500, GearActual=1 */
static const uint8_t GOLD_VEHSPEED_REV[8] = {0xD2, 0x04, 0x24, 0xFA, 0x01, 0x00, 0x00, 0x00};
/* VehSpeed: VehicleSpeed=655.35, MotorRpm=-32768, GearActual=7 */
static const uint8_t GOLD_VEHSPEED_SNA[8] = {0xFF, 0xFF, 0x00, 0x80, 0x07, 0x00, 0x00, 0x00};
/* BodyStatus: DoorFL=1, DoorFR=0, DoorRL=0, DoorRR=0, TurnLeft=0, TurnRight=0, Headlight=1 */
static const uint8_t GOLD_BODY_DOOR_LOW[8] = {0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00};
/* LockCommand: LockReq=1, LockCmdCounter=5 */
static const uint8_t GOLD_LOCKCMD_LOCK_5[8] = {0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
/* LockStatus: LockState=1, LockSource=0, LockCmdCounterEcho=5, LockCmdResult=0 */
static const uint8_t GOLD_LOCKSTATUS_LOCKED_5[8] = {0x01, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00};

#endif
