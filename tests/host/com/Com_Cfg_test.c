/* Com_Cfg_test.c — Bảng COM giả cho unit test (xem Com_Cfg.h cùng thư mục). */
#include "Com_Cfg.h"

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =
{
    /* dir          pdu                     start len signed initRaw */
    { COM_DIR_TX, COM_TXPDU_Pedal,           0u,  8u, 0u,  255u    },  /* AccelPedal_pct, SNA 255 */
    { COM_DIR_TX, COM_TXPDU_Pedal,           8u,  1u, 0u,    0u    },  /* Brake */
    { COM_DIR_TX, COM_TXPDU_Pedal,          16u,  3u, 0u,    7u    },  /* Gear, SNA 7 */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,      0u,  1u, 0u,    0u    },  /* DoorFL */
    { COM_DIR_TX, COM_TXPDU_BodyStatus,     16u,  2u, 0u,    3u    },  /* Headlight, SNA 3 */
    { COM_DIR_RX, COM_RXPDU_VehSpeed,        0u, 16u, 0u, 0xFFFFu  },  /* VehicleSpeed, SNA 0xFFFF */
    { COM_DIR_RX, COM_RXPDU_VehSpeed,       16u, 16u, 1u, 0x8000u  },  /* MotorRpm có dấu, SNA 0x8000 */
    { COM_DIR_RX, COM_RXPDU_VehSpeed,       32u,  3u, 0u,    7u    },  /* GearActual, SNA 7 */
    { COM_DIR_RX, COM_RXPDU_LockCommand,     0u,  2u, 0u,    3u    },  /* LockReq, SNA 3 */
    { COM_DIR_RX, COM_RXPDU_LockCommand,     8u,  4u, 0u,   15u    },  /* LockCmdCounter, SNA 15 */
};

const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =
{
    /* CanIf TxPduId  dlc  sendType                    cycle  minDelay */
    { 0u,             8u,  COM_SEND_CYCLIC,            20u,    0u },   /* Pedal */
    { 1u,             8u,  COM_SEND_CYCLIC_ON_CHANGE, 100u,   20u },   /* BodyStatus */
};

const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =
{
    /* dlc  timeout */
    { 8u, 100u },    /* VehSpeed */
    { 8u,   0u },    /* LockCommand: theo sự kiện, không giám sát */
};
