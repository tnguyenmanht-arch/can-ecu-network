/* vectors_ECU1_VCU.h — SINH TỰ ĐỘNG bởi gen_allmsg.py (cantools 45.1.0) từ can/vehicle.dbc. Không sửa tay. */
#ifndef VECTORS_H
#define VECTORS_H

#include "allmsg_types.h"

#define VEC_ECU_NAME "ECU1_VCU"

static const AllMsgCase VEC_TX[] = {
    { 0x100U, "VehSpeed/min", { 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 0 }, { COM_SIG_MotorRpm, -32768 }, { COM_SIG_GearActual, 0 } } },
    { 0x100U, "VehSpeed/max", { 0xFF, 0xFF, 0xFF, 0x7F, 0x07, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 65535 }, { COM_SIG_MotorRpm, 32767 }, { COM_SIG_GearActual, 7 } } },
    { 0x100U, "VehSpeed/sna", { 0xFF, 0xFF, 0x00, 0x80, 0x07, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 65535 }, { COM_SIG_MotorRpm, -32768 }, { COM_SIG_GearActual, 7 } } },
    { 0x100U, "VehSpeed/r0", { 0xC8, 0x86, 0x2C, 0xDD, 0x06, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 34504 }, { COM_SIG_MotorRpm, -8916 }, { COM_SIG_GearActual, 6 } } },
    { 0x100U, "VehSpeed/r1", { 0x85, 0x16, 0xFC, 0x0C, 0x06, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 5765 }, { COM_SIG_MotorRpm, 3324 }, { COM_SIG_GearActual, 6 } } },
    { 0x100U, "VehSpeed/r2", { 0xA9, 0xDF, 0x7B, 0x00, 0x06, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 57257 }, { COM_SIG_MotorRpm, 123 }, { COM_SIG_GearActual, 6 } } },
    { 0x100U, "VehSpeed/r3", { 0x41, 0x8A, 0x26, 0xFA, 0x06, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_VehicleSpeed, 35393 }, { COM_SIG_MotorRpm, -1498 }, { COM_SIG_GearActual, 6 } } },
    { 0x110U, "VcuStatus/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 0 }, { COM_SIG_ReadyState, 0 }, { COM_SIG_PedalLost, 0 }, { COM_SIG_BodyLost, 0 }, { COM_SIG_DoorWarnLevel, 0 } } },
    { 0x110U, "VcuStatus/max", { 0x0F, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 1 }, { COM_SIG_ReadyState, 1 }, { COM_SIG_PedalLost, 1 }, { COM_SIG_BodyLost, 1 }, { COM_SIG_DoorWarnLevel, 7 } } },
    { 0x110U, "VcuStatus/sna", { 0x0F, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 1 }, { COM_SIG_ReadyState, 1 }, { COM_SIG_PedalLost, 1 }, { COM_SIG_BodyLost, 1 }, { COM_SIG_DoorWarnLevel, 7 } } },
    { 0x110U, "VcuStatus/r0", { 0x02, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 0 }, { COM_SIG_ReadyState, 1 }, { COM_SIG_PedalLost, 0 }, { COM_SIG_BodyLost, 0 }, { COM_SIG_DoorWarnLevel, 3 } } },
    { 0x110U, "VcuStatus/r1", { 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 1 }, { COM_SIG_ReadyState, 1 }, { COM_SIG_PedalLost, 0 }, { COM_SIG_BodyLost, 0 }, { COM_SIG_DoorWarnLevel, 2 } } },
    { 0x110U, "VcuStatus/r2", { 0x08, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 0 }, { COM_SIG_ReadyState, 0 }, { COM_SIG_PedalLost, 0 }, { COM_SIG_BodyLost, 1 }, { COM_SIG_DoorWarnLevel, 3 } } },
    { 0x110U, "VcuStatus/r3", { 0x0D, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 5u, { { COM_SIG_IgnitionOn, 1 }, { COM_SIG_ReadyState, 0 }, { COM_SIG_PedalLost, 1 }, { COM_SIG_BodyLost, 1 }, { COM_SIG_DoorWarnLevel, 2 } } },
    { 0x400U, "Battery/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 0 }, { COM_SIG_BattVoltage, 0 }, { COM_SIG_LowBattWarn, 0 } } },
    { 0x400U, "Battery/max", { 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 255 }, { COM_SIG_BattVoltage, 65535 }, { COM_SIG_LowBattWarn, 1 } } },
    { 0x400U, "Battery/sna", { 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 255 }, { COM_SIG_BattVoltage, 65535 }, { COM_SIG_LowBattWarn, 1 } } },
    { 0x400U, "Battery/r0", { 0x69, 0x77, 0xEB, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 105 }, { COM_SIG_BattVoltage, 60279 }, { COM_SIG_LowBattWarn, 0 } } },
    { 0x400U, "Battery/r1", { 0x67, 0xA9, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 103 }, { COM_SIG_BattVoltage, 55465 }, { COM_SIG_LowBattWarn, 0 } } },
    { 0x400U, "Battery/r2", { 0xC4, 0xF3, 0xC7, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 196 }, { COM_SIG_BattVoltage, 51187 }, { COM_SIG_LowBattWarn, 0 } } },
    { 0x400U, "Battery/r3", { 0x29, 0xAB, 0x8A, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_Soc_pct, 41 }, { COM_SIG_BattVoltage, 35499 }, { COM_SIG_LowBattWarn, 0 } } },
};
#define VEC_TX_COUNT 21u

static const AllMsgCase VEC_RX[] = {
    { 0x080U, "Pedal/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 0 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 0 } } },
    { 0x080U, "Pedal/max", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 255 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 7 } } },
    { 0x080U, "Pedal/sna", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 255 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 7 } } },
    { 0x080U, "Pedal/r0", { 0x93, 0x01, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 147 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 6 } } },
    { 0x080U, "Pedal/r1", { 0x8D, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 141 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 0 } } },
    { 0x080U, "Pedal/r2", { 0x7B, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 123 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 3 } } },
    { 0x080U, "Pedal/r3", { 0x75, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 117 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 2 } } },
    { 0x300U, "BodyStatus/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 0 } } },
    { 0x300U, "BodyStatus/max", { 0x0F, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 1 } } },
    { 0x300U, "BodyStatus/sna", { 0x0F, 0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 1 } } },
    { 0x300U, "BodyStatus/r0", { 0x06, 0x02, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 1 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 0 } } },
    { 0x300U, "BodyStatus/r1", { 0x08, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 0 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 0 }, { COM_SIG_DoorRR, 1 } } },
    { 0x300U, "BodyStatus/r2", { 0x0D, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 1 } } },
    { 0x300U, "BodyStatus/r3", { 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 }, 4u, { { COM_SIG_DoorFL, 1 }, { COM_SIG_DoorFR, 0 }, { COM_SIG_DoorRL, 1 }, { COM_SIG_DoorRR, 0 } } },
};
#define VEC_RX_COUNT 14u

#endif /* VECTORS_H */
