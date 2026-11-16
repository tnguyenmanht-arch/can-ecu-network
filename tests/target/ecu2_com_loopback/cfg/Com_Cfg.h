/*
 * Com_Cfg.h — Bảng COM cho TEST ghép 3 tầng trên F103 (loopback).
 * Giống bảng thật của ECU2 (gửi Pedal 0x080 mỗi 20 ms), THÊM chiều nhận 0x080 để chip tự nhận lại
 * khung mình gửi (LBKM) và kiểm giá trị đi hết vòng COM -> CanIf -> Can -> Can -> CanIf -> COM.
 */
#ifndef COM_CFG_H
#define COM_CFG_H

#include "Com_Types.h"

#define COM_MAIN_PERIOD_MS  10u
#define COM_NUM_SIGNALS     6u
#define COM_NUM_TX_PDU      1u
#define COM_NUM_RX_PDU      1u

/* Gửi (giống ecu2_pedal/cfg) */
#define COM_SIG_AccelPedal_pct     0u
#define COM_SIG_Brake              1u
#define COM_SIG_Gear               2u
/* Nhận lại chính khung đó (chỉ có ở test) */
#define COM_SIG_AccelPedal_pct_Rx  3u
#define COM_SIG_Brake_Rx           4u
#define COM_SIG_Gear_Rx            5u

#define COM_TXPDU_Pedal     0u
#define COM_RXPDU_Pedal     0u

extern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];
extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];
extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];

#endif /* COM_CFG_H */
