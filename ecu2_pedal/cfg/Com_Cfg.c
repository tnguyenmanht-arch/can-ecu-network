/*
 * Com_Cfg.c — Bảng COM của ECU2 (Pedal), VIẾT TAY theo can/vehicle.dbc 1.0:
 *
 *   BO_ 128 Pedal: 8 ECU2_Pedal                         GenMsgCycleTime 20, Cyclic
 *    SG_ AccelPedal_pct : 0|8@1+   (0.5,0)  -> start 0,  dài 8, không dấu, SNA = 255
 *    SG_ Brake          : 8|1@1+   (1,0)    -> start 8,  dài 1, không dấu, không có SNA -> 0
 *    SG_ Gear           : 16|3@1+  (1,0)    -> start 16, dài 3, không dấu, SNA = 7
 *
 * Đọc "16|3@1+": start bit 16, dài 3 bit, @1 = Intel (little endian), + = không dấu.
 * Lúc bật nguồn, PDU chứa SNA: ECU1 thấy "chưa có dữ liệu ga/số" cho tới khi SWC ghi giá trị thật.
 */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu              start len signed initRaw */
    { COM_DIR_TX,   COM_TXPDU_Pedal,  0u,  8u,  0u,   255u },   /* AccelPedal_pct (SNA) */
    { COM_DIR_TX,   COM_TXPDU_Pedal,  8u,  1u,  0u,     0u },   /* Brake */
    { COM_DIR_TX,   COM_TXPDU_Pedal, 16u,  3u,  0u,     7u },   /* Gear (SNA) */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType          cycle  minDelay */
    { 0u,             8u,  COM_SEND_CYCLIC,  20u,   0u },        /* 0x080 Pedal */
};

/* ECU2 không nhận PDU nào; C không cho mảng rỗng nên có 1 ô không dùng (COM_NUM_RX_PDU = 0) */
const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    { 0u, 0u },
};
