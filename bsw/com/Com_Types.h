/*
 * Com_Types.h — Kiểu bảng cấu hình của COM (dùng chung mọi ECU).
 * Mỗi ECU có Com_Cfg.h + Com_Cfg.c riêng (hiện viết tay ở <ecu>/cfg/, sau này comgen sinh
 * vào <ecu>/gen/). Com.c chỉ đọc bảng: không biết ECU nào, không biết DBC.
 *
 * Ba bảng:
 *   Com_SignalConfig[] : mỗi tín hiệu nằm ở PDU nào, bit nào, dài bao nhiêu, có dấu không
 *   Com_TxPduConfig[]  : mỗi PDU gửi: gửi kiểu gì, chu kỳ bao nhiêu
 *   Com_RxPduConfig[]  : mỗi PDU nhận: timeout bao nhiêu
 */
#ifndef COM_TYPES_H
#define COM_TYPES_H

#include <stdint.h>
#include "ComStack_Types.h"

/* Chiều của tín hiệu */
#define COM_DIR_TX  0u
#define COM_DIR_RX  1u

/* Kiểu gửi của PDU (thuộc tính GenMsgSendType trong DBC) */
#define COM_SEND_CYCLIC            0u   /* chỉ theo chu kỳ */
#define COM_SEND_CYCLIC_ON_CHANGE  1u   /* theo chu kỳ VÀ ngay khi có tín hiệu đổi giá trị */
#define COM_SEND_EVENT             2u   /* chỉ khi có lệnh ghi tín hiệu (không chu kỳ) */

/* Một tín hiệu. Vị trí bit theo quy ước Intel (little endian) của DBC:
 * startBit = vị trí bit THẤP NHẤT tính từ bit 0 của byte 0; bit 8 = bit 0 của byte 1 ... */
typedef struct
{
    uint8_t  dir;        /* COM_DIR_TX / COM_DIR_RX */
    uint8_t  pduIndex;   /* chỉ số trong Com_TxPduConfig (TX) hoặc Com_RxPduConfig (RX) */
    uint8_t  startBit;   /* 0..63 */
    uint8_t  bitLength;  /* 1..32 */
    uint8_t  isSigned;   /* 1 = bù 2 (ví dụ MotorRpm) */
    uint32_t initRaw;    /* giá trị thô lúc Com_Init; tín hiệu có SNA thì để SNA */
} Com_SignalConfigType;

/* Một PDU gửi */
typedef struct
{
    PduIdType canIfTxPduId;  /* số PDU truyền cho CanIf_Transmit (chỉ số trong CanIf_TxPduConfig) */
    uint8_t   length;        /* số byte (DLC theo DBC) */
    uint8_t   sendType;      /* COM_SEND_* */
    uint16_t  cycleMs;       /* GenMsgCycleTime; 0 = không gửi theo chu kỳ */
    uint16_t  minDelayMs;    /* GenMsgDelayTime: khoảng tối thiểu giữa 2 lần gửi do đổi giá trị */
} Com_TxPduConfigType;

/* Một PDU nhận */
typedef struct
{
    uint8_t   length;        /* số byte (DLC theo DBC) */
    uint16_t  timeoutMs;     /* GenMsgTimeoutTime; 0 = không giám sát (PDU theo sự kiện) */
} Com_RxPduConfigType;

/* C không cho mảng 0 phần tử: ECU không có PDU nhận vẫn cấp 1 ô (không dùng tới) */
#define COM_ALLOC(n)  (((n) > 0u) ? (n) : 1u)

#endif /* COM_TYPES_H */
