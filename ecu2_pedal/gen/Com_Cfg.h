/*
 * Com_Cfg.h — Cấu hình COM của ECU2_Pedal
 * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION "1.0", sha256 b81ba3eb20e7).
 * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu ECU2_Pedal
 */
#ifndef COM_CFG_H
#define COM_CFG_H

#include "Com_Types.h"

#define COM_MAIN_PERIOD_MS  10u    /* Com_MainFunctionRx/Tx gọi mỗi 10 ms */

#define COM_NUM_SIGNALS     3u
#define COM_NUM_TX_PDU      1u
#define COM_NUM_RX_PDU      0u

/* Số hiệu tín hiệu = chỉ số trong Com_SignalConfig[] */
#define COM_SIG_AccelPedal_pct         0u
#define COM_SIG_Brake                  1u
#define COM_SIG_Gear                   2u

/* Số hiệu PDU gửi = chỉ số trong Com_TxPduConfig[] */
#define COM_TXPDU_Pedal                0u   /* 0x080 */

extern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];
extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];
extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];

#endif /* COM_CFG_H */
