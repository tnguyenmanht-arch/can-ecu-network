/*
 * Rte_ECU3_Body.h — Lớp RTE của ECU3_Body: SWC đọc/ghi tín hiệu theo TÊN
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU3_Body
 */
#ifndef RTE_ECU3_BODY_H
#define RTE_ECU3_BODY_H

#include "Com.h"
#include "Com_Cfg.h"
#include "Rte_Types.h"

/* Giá trị là giá trị THÔ trên dây (F103 không có FPU nên không đổi sang số thực).
 * Giá trị vật lý = thô x hệ số + bù, ghi trong chú thích mỗi hàm. */

/* BodyStatus.DoorFL: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_DoorFL(int32_t raw)
{
    return Com_SendSignal(COM_SIG_DoorFL, raw);
}

/* BodyStatus.DoorFR: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_DoorFR(int32_t raw)
{
    return Com_SendSignal(COM_SIG_DoorFR, raw);
}

/* BodyStatus.DoorRL: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_DoorRL(int32_t raw)
{
    return Com_SendSignal(COM_SIG_DoorRL, raw);
}

/* BodyStatus.DoorRR: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_DoorRR(int32_t raw)
{
    return Com_SendSignal(COM_SIG_DoorRR, raw);
}

/* BodyStatus.TurnLeft: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_TurnLeft(int32_t raw)
{
    return Com_SendSignal(COM_SIG_TurnLeft, raw);
}

/* BodyStatus.TurnRight: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_TurnRight(int32_t raw)
{
    return Com_SendSignal(COM_SIG_TurnRight, raw);
}

/* BodyStatus.Headlight: thô x 1 + 0, [0..3] */
static inline Std_ReturnType Rte_Write_Headlight(int32_t raw)
{
    return Com_SendSignal(COM_SIG_Headlight, raw);
}

/* LockStatus.LockState: thô x 1 + 0, [0..3] */
static inline Std_ReturnType Rte_Write_LockState(int32_t raw)
{
    return Com_SendSignal(COM_SIG_LockState, raw);
}

/* LockStatus.LockSource: thô x 1 + 0, [0..3] */
static inline Std_ReturnType Rte_Write_LockSource(int32_t raw)
{
    return Com_SendSignal(COM_SIG_LockSource, raw);
}

/* LockStatus.LockCmdCounterEcho: thô x 1 + 0, [0..15] */
static inline Std_ReturnType Rte_Write_LockCmdCounterEcho(int32_t raw)
{
    return Com_SendSignal(COM_SIG_LockCmdCounterEcho, raw);
}

/* LockStatus.LockCmdResult: thô x 1 + 0, [0..3] */
static inline Std_ReturnType Rte_Write_LockCmdResult(int32_t raw)
{
    return Com_SendSignal(COM_SIG_LockCmdResult, raw);
}

/* Pedal.Brake: thô x 1 + 0, [0..1]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung) */
static inline Std_ReturnType Rte_Read_Brake(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_Brake, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    return RTE_E_OK;
}

/* VehSpeed.VehicleSpeed: thô x 0.01 + 0 km/h, [0..250]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung), RTE_E_INVALID (bên gửi báo SNA) */
static inline Std_ReturnType Rte_Read_VehicleSpeed(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_VehicleSpeed, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    if (*raw == 65535)    { return RTE_E_INVALID; }
    return RTE_E_OK;
}

/* LockCommand.LockReq: thô x 1 + 0, [0..3]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung), RTE_E_INVALID (bên gửi báo SNA) */
static inline Std_ReturnType Rte_Read_LockReq(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_LockReq, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    if (*raw == 3)        { return RTE_E_INVALID; }
    return RTE_E_OK;
}

/* LockCommand.LockCmdCounter: thô x 1 + 0, [0..15]. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung), RTE_E_INVALID (bên gửi báo SNA) */
static inline Std_ReturnType Rte_Read_LockCmdCounter(int32_t *raw)
{
    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_LockCmdCounter, raw);
    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }
    if (r != E_OK)          { return r; }
    if (*raw == 15)       { return RTE_E_INVALID; }
    return RTE_E_OK;
}

#endif /* RTE_ECU3_BODY_H */
