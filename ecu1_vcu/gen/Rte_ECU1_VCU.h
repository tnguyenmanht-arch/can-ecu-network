/*
 * Rte_ECU1_VCU.h — Lớp RTE của ECU1_VCU: SWC đọc/ghi tín hiệu theo TÊN
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU1_VCU
 */
#ifndef RTE_ECU1_VCU_H
#define RTE_ECU1_VCU_H

#include "Com.h"
#include "Com_Cfg.h"
#include "Rte_Types.h"

/* Giá trị là giá trị THÔ trên dây (F103 không có FPU nên không đổi sang số thực).
 * Giá trị vật lý = thô x hệ số + bù, ghi trong chú thích mỗi hàm. */

/* VehSpeed.VehicleSpeed: thô x 0.01 + 0 km/h, [0..250] */
static inline Std_ReturnType Rte_Write_VehicleSpeed(int32_t raw)
{
    return Com_SendSignal(COM_SIG_VehicleSpeed, raw);
}

/* VehSpeed.MotorRpm: thô x 1 + 0 rpm, [-12000..12000] */
static inline Std_ReturnType Rte_Write_MotorRpm(int32_t raw)
{
    return Com_SendSignal(COM_SIG_MotorRpm, raw);
}

/* VehSpeed.GearActual: thô x 1 + 0, [0..7] */
static inline Std_ReturnType Rte_Write_GearActual(int32_t raw)
{
    return Com_SendSignal(COM_SIG_GearActual, raw);
}

/* VcuStatus.IgnitionOn: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_IgnitionOn(int32_t raw)
{
    return Com_SendSignal(COM_SIG_IgnitionOn, raw);
}

/* VcuStatus.ReadyState: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_ReadyState(int32_t raw)
{
    return Com_SendSignal(COM_SIG_ReadyState, raw);
}

/* VcuStatus.PedalLost: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_PedalLost(int32_t raw)
{
    return Com_SendSignal(COM_SIG_PedalLost, raw);
}

/* VcuStatus.BodyLost: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_BodyLost(int32_t raw)
{
    return Com_SendSignal(COM_SIG_BodyLost, raw);
}

/* VcuStatus.DoorWarnLevel: thô x 1 + 0, [0..7] */
static inline Std_ReturnType Rte_Write_DoorWarnLevel(int32_t raw)
{
    return Com_SendSignal(COM_SIG_DoorWarnLevel, raw);
}

/* Battery.Soc_pct: thô x 0.5 + 0 %, [0..100] */
static inline Std_ReturnType Rte_Write_Soc_pct(int32_t raw)
{
    return Com_SendSignal(COM_SIG_Soc_pct, raw);
}

/* Battery.BattVoltage: thô x 0.1 + 0 V, [0..500] */
static inline Std_ReturnType Rte_Write_BattVoltage(int32_t raw)
{
    return Com_SendSignal(COM_SIG_BattVoltage, raw);
}

/* Battery.LowBattWarn: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_LowBattWarn(int32_t raw)
{
    return Com_SendSignal(COM_SIG_LowBattWarn, raw);
}

/* Pedal.AccelPedal_pct: thô x 0.5 + 0 %, [0..100]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung), RTE_E_INVALID (bên gửi báo SNA) */
static inline Std_ReturnType Rte_Read_AccelPedal_pct(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_AccelPedal_pct, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    if (*raw == 255)      { return RTE_E_INVALID; }
    return RTE_E_OK;
}

/* Pedal.Brake: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_Brake(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_Brake, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

/* Pedal.Gear: thô x 1 + 0, [0..7]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung), RTE_E_INVALID (bên gửi báo SNA) */
static inline Std_ReturnType Rte_Read_Gear(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_Gear, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    if (*raw == 7)        { return RTE_E_INVALID; }
    return RTE_E_OK;
}

/* BodyStatus.DoorFL: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_DoorFL(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_DoorFL, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

/* BodyStatus.DoorFR: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_DoorFR(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_DoorFR, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

/* BodyStatus.DoorRL: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_DoorRL(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_DoorRL, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

/* BodyStatus.DoorRR: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_DoorRR(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_DoorRR, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

#endif /* RTE_ECU1_VCU_H */
