/* Com_Cfg.c — Bảng COM cho test loopback ECU2 (xem Com_Cfg.h cùng thư mục). */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu              start len signed initRaw */
    { COM_DIR_TX, COM_TXPDU_Pedal,   0u,  8u,  0u,  255u },   /* AccelPedal_pct (SNA) */
    { COM_DIR_TX, COM_TXPDU_Pedal,   8u,  1u,  0u,    0u },   /* Brake */
    { COM_DIR_TX, COM_TXPDU_Pedal,  16u,  3u,  0u,    7u },   /* Gear (SNA) */
    { COM_DIR_RX, COM_RXPDU_Pedal,   0u,  8u,  0u,  255u },   /* AccelPedal_pct nhận lại */
    { COM_DIR_RX, COM_RXPDU_Pedal,   8u,  1u,  0u,    0u },   /* Brake nhận lại */
    { COM_DIR_RX, COM_RXPDU_Pedal,  16u,  3u,  0u,    7u },   /* Gear nhận lại */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType          cycle  minDelay */
    { 0u,             8u,  COM_SEND_CYCLIC,  20u,   0u },        /* 0x080 Pedal */
};

const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    /* dlc  timeout (GenMsgTimeoutTime của Pedal) */
    { 8u, 100u },
};
