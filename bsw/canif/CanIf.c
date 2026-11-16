/*
 * CanIf.c — CAN Interface (tầng ECU Abstraction, AUTOSAR). C thuần, không chạm thanh ghi.
 * Việc duy nhất: đổi qua lại giữa "PDU số mấy" (phía COM) và "CAN ID nào" (phía driver Can).
 *
 *   Gửi : COM  --TxPduId-->  CanIf_Transmit  --CAN ID-->  Can_Write
 *   Nhận: Can_IsrRx --CAN ID--> CanIf_RxIndication --RxPduId--> Com_RxIndication
 *   Khởi động: CanIf_Init lấy danh sách CAN ID nhận trong bảng -> Can_SetRxFilter
 *
 * Bảng tra (CanIf_TxPduConfig, CanIf_RxPduConfig) nằm ở CanIf_Cfg.c riêng từng ECU.
 * Vì vậy file này giống hệt nhau trên ECU1, ECU2, ECU3, và không đổi khi DBC đổi.
 */
#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "Can.h"
#include "Com.h"

/* Sức chứa bộ lọc phần cứng của Can.c: 14 bank x 4 ID (chế độ danh sách 16 bit) */
#define CANIF_MAX_RX_IDS  56U

/* CAN cổ điển: tối đa 8 byte dữ liệu */
#define CANIF_MAX_DLC     8U

/* Bộ đếm chẩn đoán. rxUnknownId, rxDlcError bị ISR ghi; task đọc qua CanIf_GetStats.
 * Mỗi biến 32 bit đọc/ghi trong 1 lệnh trên Cortex-M nên không cần khoá ngắt. */
static volatile CanIf_StatsType s_stats;

/* Lấy danh sách CAN ID nhận từ bảng, đặt bộ lọc phần cứng.
 * Gọi sau Can_Init, trước Can_EnableRxIrq. */
void CanIf_Init(void)
{
    uint16_t ids[CANIF_MAX_RX_IDS];
    uint8_t  i;

    s_stats.rxUnknownId = 0U;
    s_stats.rxDlcError  = 0U;
    s_stats.txBusy      = 0U;
    s_stats.initError   = 0U;

    /* Bảng quá sức chứa bộ lọc = lỗi cấu hình: không đặt lọc (không nhận gì), báo initError */
    if (CanIf_RxPduCount > CANIF_MAX_RX_IDS)
    {
        s_stats.initError = 1U;
        (void)Can_SetRxFilter((const uint16_t *)0, 0U);
        return;
    }

    for (i = 0U; i < CanIf_RxPduCount; i++)
    {
        ids[i] = CanIf_RxPduConfig[i].canId;
    }

    if (Can_SetRxFilter(ids, CanIf_RxPduCount) != E_OK)
    {
        s_stats.initError = 1U;
    }
}

/* PDU số txPduId -> CAN ID trong bảng -> Can_Write.
 * Trả kết quả của Can_Write (E_OK hoặc CAN_BUSY) để COM biết thử lại chu kỳ sau;
 * E_NOT_OK nếu tham số sai (lỗi lập trình, không phải lỗi bus). */
Std_ReturnType CanIf_Transmit(PduIdType txPduId, const PduInfoType *pduInfo)
{
    const CanIf_TxPduConfigType *cfg;
    Std_ReturnType r;

    /* ① PDU có trong bảng không */
    if (txPduId >= CanIf_TxPduCount)
    {
        return E_NOT_OK;
    }

    /* ② Dữ liệu hợp lệ: có con trỏ, đúng số byte của DBC (sai = COM và bảng CanIf lệch nhau) */
    cfg = &CanIf_TxPduConfig[txPduId];
    if ((pduInfo == (const PduInfoType *)0) || (pduInfo->SduDataPtr == (uint8_t *)0) ||
        (pduInfo->SduLength != cfg->dlc) || (pduInfo->SduLength > CANIF_MAX_DLC))
    {
        return E_NOT_OK;
    }

    /* ③ Đổi sang CAN ID, giao cho driver */
    r = Can_Write(cfg->canId, pduInfo->SduDataPtr, pduInfo->SduLength);
    if (r == CAN_BUSY)
    {
        s_stats.txBusy++;
    }
    return r;
}

/* Chạy TRONG ISR (Can_IsrRx gọi cho từng khung): phải ngắn, không chờ, không bóc tách.
 * CAN ID -> tra bảng -> PDU nhận của COM. ID lạ hoặc khung thiếu byte thì bỏ. */
void CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc)
{
    uint8_t i;

    /* Tra tuyến tính: mỗi ECU nhận vài ID (ECU1 nhiều nhất ~4), không cần tìm nhị phân */
    for (i = 0U; i < CanIf_RxPduCount; i++)
    {
        if (CanIf_RxPduConfig[i].canId == canId)
        {
            /* Kiểm DLC: khung ngắn hơn DBC thì bóc tách sẽ đọc byte rác -> bỏ (test E7) */
            if (dlc < CanIf_RxPduConfig[i].dlc)
            {
                s_stats.rxDlcError++;
                return;
            }
            Com_RxIndication(CanIf_RxPduConfig[i].comRxPduId, data);
            return;
        }
    }

    /* Bộ lọc phần cứng đã chặn ID ngoài danh sách; tới được đây là cấu hình lệch -> đếm, bỏ */
    s_stats.rxUnknownId++;
}

void CanIf_GetStats(CanIf_StatsType *stats)
{
    if (stats == (CanIf_StatsType *)0)
    {
        return;
    }
    stats->rxUnknownId = s_stats.rxUnknownId;
    stats->rxDlcError  = s_stats.rxDlcError;
    stats->txBusy      = s_stats.txBusy;
    stats->initError   = s_stats.initError;
}
