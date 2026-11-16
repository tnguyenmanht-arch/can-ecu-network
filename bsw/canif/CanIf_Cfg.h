/*
 * CanIf_Cfg.h — Kiểu bảng cấu hình của CanIf (dùng chung mọi ECU).
 * Mỗi ECU có MỘT file CanIf_Cfg.c riêng chứa 2 bảng dưới (sau này comgen sinh từ DBC,
 * hiện viết tay). CanIf.c chỉ đọc bảng, không biết ECU nào, không biết DBC.
 *
 * Ví dụ ECU3 (Body):
 *   CanIf_TxPduConfig[] = { {0x300, 8}, {0x310, 8} }        TxPduId 0 = BodyStatus, 1 = LockStatus
 *   CanIf_RxPduConfig[] = { {0x080, 8, 0}, {0x100, 8, 1},   0x080 Pedal  -> PDU nhận 0 của COM
 *                           {0x500, 8, 2} }                 0x500 LockCommand -> PDU nhận 2
 */
#ifndef CANIF_CFG_H
#define CANIF_CFG_H

#include <stdint.h>
#include "ComStack_Types.h"

/* Một PDU gửi. Chỉ số trong mảng CHÍNH LÀ TxPduId mà COM truyền vào CanIf_Transmit. */
typedef struct
{
    uint16_t canId;     /* CAN ID 11 bit */
    uint8_t  dlc;       /* số byte theo DBC */
} CanIf_TxPduConfigType;

/* Một PDU nhận: CAN ID nào thì đưa lên PDU nhận số mấy của COM. */
typedef struct
{
    uint16_t  canId;        /* CAN ID 11 bit */
    uint8_t   dlc;          /* số byte tối thiểu theo DBC; khung ngắn hơn bị bỏ */
    PduIdType comRxPduId;   /* chỉ số PDU nhận trong bảng của COM */
} CanIf_RxPduConfigType;

extern const CanIf_TxPduConfigType CanIf_TxPduConfig[];
extern const uint8_t               CanIf_TxPduCount;
extern const CanIf_RxPduConfigType CanIf_RxPduConfig[];
extern const uint8_t               CanIf_RxPduCount;

#endif /* CANIF_CFG_H */
