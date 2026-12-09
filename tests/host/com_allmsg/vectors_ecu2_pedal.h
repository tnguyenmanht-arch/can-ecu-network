/* vectors_ECU2_Pedal.h — SINH TỰ ĐỘNG bởi gen_allmsg.py (cantools 45.1.0) từ can/vehicle.dbc. Không sửa tay. */
#ifndef VECTORS_H
#define VECTORS_H

#include "allmsg_types.h"

#define VEC_ECU_NAME "ECU2_Pedal"

static const AllMsgCase VEC_TX[] = {
    { 0x080U, "Pedal/min", { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 0 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 0 } } },
    { 0x080U, "Pedal/max", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 255 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 7 } } },
    { 0x080U, "Pedal/sna", { 0xFF, 0x01, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 255 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 7 } } },
    { 0x080U, "Pedal/r0", { 0x93, 0x01, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 147 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 6 } } },
    { 0x080U, "Pedal/r1", { 0x8D, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 141 }, { COM_SIG_Brake, 1 }, { COM_SIG_Gear, 0 } } },
    { 0x080U, "Pedal/r2", { 0x7B, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 123 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 3 } } },
    { 0x080U, "Pedal/r3", { 0x75, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 }, 3u, { { COM_SIG_AccelPedal_pct, 117 }, { COM_SIG_Brake, 0 }, { COM_SIG_Gear, 2 } } },
};
#define VEC_TX_COUNT 7u

static const AllMsgCase VEC_RX[] = {
    { 0U, "(khong co)", { 0 }, 0u, { { 0, 0 } } },
};
#define VEC_RX_COUNT 0u

#endif /* VECTORS_H */
