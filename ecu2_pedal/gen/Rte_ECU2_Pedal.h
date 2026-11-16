/*
 * Rte_ECU2_Pedal.h — Lớp RTE của ECU2_Pedal: SWC đọc/ghi tín hiệu theo TÊN
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU2_Pedal
 */
#ifndef RTE_ECU2_PEDAL_H
#define RTE_ECU2_PEDAL_H

#include "Com.h"
#include "Com_Cfg.h"
#include "Rte_Types.h"

/* Giá trị là giá trị THÔ trên dây (F103 không có FPU nên không đổi sang số thực).
 * Giá trị vật lý = thô x hệ số + bù, ghi trong chú thích mỗi hàm. */

/* Pedal.AccelPedal_pct: thô x 0.5 + 0 %, [0..100] */
static inline Std_ReturnType Rte_Write_AccelPedal_pct(int32_t raw)
{
    return Com_SendSignal(COM_SIG_AccelPedal_pct, raw);
}

/* Pedal.Brake: thô x 1 + 0, [0..1] */
static inline Std_ReturnType Rte_Write_Brake(int32_t raw)
{
    return Com_SendSignal(COM_SIG_Brake, raw);
}

/* Pedal.Gear: thô x 1 + 0, [0..7] */
static inline Std_ReturnType Rte_Write_Gear(int32_t raw)
{
    return Com_SendSignal(COM_SIG_Gear, raw);
}

#endif /* RTE_ECU2_PEDAL_H */
