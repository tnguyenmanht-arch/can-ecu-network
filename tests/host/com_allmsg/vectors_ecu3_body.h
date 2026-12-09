/* vectors_ECU3_Body.h — SINH TỰ ĐỘNG bởi gen_allmsg.py (cantools 45.1.0) từ can/vehicle.dbc. Không sửa tay. */
#ifndef VECTORS_H
#define VECTORS_H

#include "allmsg_types.h"

#define VEC_ECU_NAME "ECU3_Body"

static const AllMsgCase VEC_TX[] = {
    { 0x300U, "BodyStatus/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 0 }, { COM_SIG_TurnLeft, 0 }, { COM_SIG_TurnRight, 0 }, { COM_SIG_Headlight, 0 } } },
    { 0x300U, "BodyStatus/max", { 0x0F, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 1 }, { COM_SIG_TurnLeft, 1 }, { COM_SIG_TurnRight, 1 }, { COM_SIG_Headlight, 3 } } },
    { 0x300U, "BodyStatus/sna", { 0x0F, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 1 }, { COM_SIG_TurnLeft, 1 }, { COM_SIG_TurnRight, 1 }, { COM_SIG_Headlight, 3 } } },
    { 0x300U, "BodyStatus/r0", { 0x02, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 0 }, { COM_SIG_TurnLeft, 0 }, { COM_SIG_TurnRight, 1 }, { COM_SIG_Headlight, 2 } } },
    { 0x300U, "BodyStatus/r1", { 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 0 }, { COM_SIG_TurnLeft, 0 }, { COM_SIG_TurnRight, 0 }, { COM_SIG_Headlight, 2 } } },
    { 0x300U, "BodyStatus/r2", { 0x0A, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 1 }, { COM_SIG_TurnLeft, 1 }, { COM_SIG_TurnRight, 0 }, { COM_SIG_Headlight, 1 } } },
    { 0x300U, "BodyStatus/r3", { 0x03, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 }, 7u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 0 }, { COM_SIG_TurnLeft, 1 }, { COM_SIG_TurnRight, 1 }, { COM_SIG_Headlight, 1 } } },
    { 0x310U, "LockStatus/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 0 }, { COM_SIG_LockSource, 0 }, { COM_SIG_LockCmdCounterEcho, 0 }, { COM_SIG_LockCmdResult, 0 } } },
    { 0x310U, "LockStatus/max", { 0x03, 0x03, 0x0F, 0x03, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 3 }, { COM_SIG_LockSource, 3 }, { COM_SIG_LockCmdCounterEcho, 15 }, { COM_SIG_LockCmdResult, 3 } } },
    { 0x310U, "LockStatus/sna", { 0x03, 0x03, 0x0F, 0x03, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 3 }, { COM_SIG_LockSource, 3 }, { COM_SIG_LockCmdCounterEcho, 15 }, { COM_SIG_LockCmdResult, 3 } } },
    { 0x310U, "LockStatus/r0", { 0x00, 0x01, 0x0B, 0x02, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 0 }, { COM_SIG_LockSource, 1 }, { COM_SIG_LockCmdCounterEcho, 11 }, { COM_SIG_LockCmdResult, 2 } } },
    { 0x310U, "LockStatus/r1", { 0x03, 0x01, 0x09, 0x01, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 3 }, { COM_SIG_LockSource, 1 }, { COM_SIG_LockCmdCounterEcho, 9 }, { COM_SIG_LockCmdResult, 1 } } },
    { 0x310U, "LockStatus/r2", { 0x02, 0x03, 0x0A, 0x02, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 2 }, { COM_SIG_LockSource, 3 }, { COM_SIG_LockCmdCounterEcho, 10 }, { COM_SIG_LockCmdResult, 2 } } },
    { 0x310U, "LockStatus/r3", { 0x00, 0x02, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_LockState, 0 }, { COM_SIG_LockSource, 2 }, { COM_SIG_LockCmdCounterEcho, 2 }, { COM_SIG_LockCmdResult, 2 } } },
};
#define VEC_TX_COUNT 14u

static const AllMsgCase VEC_RX[] = {
    { 0x080U, "Pedal/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 0 } } },
    { 0x080U, "Pedal/max", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 1 } } },
    { 0x080U, "Pedal/sna", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 1 } } },
    { 0x080U, "Pedal/r0", { 0x93, 0x01, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 1 } } },
    { 0x080U, "Pedal/r1", { 0x8D, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 1 } } },
    { 0x080U, "Pedal/r2", { 0x7B, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 0 } } },
    { 0x080U, "Pedal/r3", { 0x75, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_Brake, 0 } } },
    { 0x100U, "VehSpeed/min", { 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 0 } } },
    { 0x100U, "VehSpeed/max", { 0xFF, 0xFF, 0xFF, 0x7F, 0x07, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 65535 } } },
    { 0x100U, "VehSpeed/sna", { 0xFF, 0xFF, 0x00, 0x80, 0x07, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 65535 } } },
    { 0x100U, "VehSpeed/r0", { 0xC8, 0x86, 0x2C, 0xDD, 0x06, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 34504 } } },
    { 0x100U, "VehSpeed/r1", { 0x85, 0x16, 0xFC, 0x0C, 0x06, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 5765 } } },
    { 0x100U, "VehSpeed/r2", { 0xA9, 0xDF, 0x7B, 0x00, 0x06, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 57257 } } },
    { 0x100U, "VehSpeed/r3", { 0x41, 0x8A, 0x26, 0xFA, 0x06, 0x00, 0x00, 0x00 }, 1u, { { COM_SIG_VehicleSpeed, 35393 } } },
    { 0x500U, "LockCommand/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 0 }, { COM_SIG_LockCmdCounter, 0 } } },
    { 0x500U, "LockCommand/max", { 0x03, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 3 }, { COM_SIG_LockCmdCounter, 15 } } },
    { 0x500U, "LockCommand/sna", { 0x03, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 3 }, { COM_SIG_LockCmdCounter, 15 } } },
    { 0x500U, "LockCommand/r0", { 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 0 }, { COM_SIG_LockCmdCounter, 5 } } },
    { 0x500U, "LockCommand/r1", { 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 1 }, { COM_SIG_LockCmdCounter, 7 } } },
    { 0x500U, "LockCommand/r2", { 0x01, 0x0E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 1 }, { COM_SIG_LockCmdCounter, 14 } } },
    { 0x500U, "LockCommand/r3", { 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 2u, { { COM_SIG_LockReq, 0 }, { COM_SIG_LockCmdCounter, 6 } } },
};
#define VEC_RX_COUNT 21u

#endif /* VECTORS_H */
