/*
 * Com.c — Module COM (tầng Services, AUTOSAR): đổi qua lại giữa "tín hiệu có tên" (phía SWC/RTE)
 * và "8 byte trong một PDU" (phía CanIf). C thuần, không chạm thanh ghi, giống hệt trên mọi ECU.
 *
 *   Gửi : SWC -> Rte_Write -> Com_SendSignal   : đóng gói vào bộ đệm PDU gửi (chưa gửi)
 *         Task_10ms -> Com_MainFunctionTx      : PDU tới hạn -> CanIf_Transmit
 *   Nhận: ISR -> CanIf_RxIndication -> Com_RxIndication : CHỈ chép 8 byte + cờ "có khung mới"
 *         Task_10ms -> Com_MainFunctionRx      : có khung mới -> đặt lại đồng hồ; quá hạn -> timeout
 *         SWC -> Rte_Read -> Com_ReceiveSignal : bóc tách từ bộ đệm PDU nhận
 *
 * Bảng (tín hiệu ở bit nào, PDU nào chu kỳ bao nhiêu) nằm ở Com_Cfg.c riêng từng ECU.
 * Giá trị trao đổi là giá trị THÔ (raw) như trên dây; đổi sang đơn vị (×0.5 %, ×0.01 km/h) là việc của RTE/SWC.
 */
#include "Com.h"
#include "Com_Cfg.h"
#include "CanIf.h"
#include "SchM_Com.h"

/* Chu kỳ gọi Com_MainFunctionRx/Tx (Task_10ms) */
#ifndef COM_MAIN_PERIOD_MS
#define COM_MAIN_PERIOD_MS  10u
#endif

/* CAN cổ điển: mỗi PDU tối đa 8 byte */
#define COM_PDU_MAX_LEN  8u

/* Số PDU lấy qua biến hằng thay vì so thẳng với macro: ECU2 có COM_NUM_RX_PDU = 0, so
 * "i < 0u" thì gcc cảnh báo "luôn sai" (-Wtype-limits). Vòng lặp vẫn chạy 0 lần như ý muốn. */
static const uint8_t s_numTx  = COM_NUM_TX_PDU;
static const uint8_t s_numRx  = COM_NUM_RX_PDU;
static const uint8_t s_numSig = COM_NUM_SIGNALS;

/* ===================== Bộ nhớ chạy (RAM) ===================== */

/* PDU gửi: chỉ task đụng tới (SWC ghi, MainFunctionTx đọc) -> không cần khoá ngắt */
static uint8_t  s_txBuf[COM_ALLOC(COM_NUM_TX_PDU)][COM_PDU_MAX_LEN];
static uint16_t s_txCycleCnt[COM_ALLOC(COM_NUM_TX_PDU)];   /* ms kể từ lần gửi theo chu kỳ trước */
static uint16_t s_txSinceSend[COM_ALLOC(COM_NUM_TX_PDU)];  /* ms kể từ lần gửi bất kỳ trước */
static uint8_t  s_txPending[COM_ALLOC(COM_NUM_TX_PDU)];    /* 1 = có tín hiệu đổi / có lệnh, chờ gửi */

/* PDU nhận: ISR ghi (Com_RxIndication), task đọc -> chép/đọc cờ trong SchM_Enter/Exit_Com */
static uint8_t  s_rxBuf[COM_ALLOC(COM_NUM_RX_PDU)][COM_PDU_MAX_LEN];
static volatile uint8_t s_rxNew[COM_ALLOC(COM_NUM_RX_PDU)];   /* 1 = ISR vừa chép khung mới */
static uint16_t s_rxAge[COM_ALLOC(COM_NUM_RX_PDU)];           /* ms kể từ khung gần nhất */
static uint8_t  s_rxTimedOut[COM_ALLOC(COM_NUM_RX_PDU)];      /* 1 = quá timeout hoặc chưa nhận lần nào */

/* ===================== Đóng gói / bóc tách bit ===================== */

/* 8 byte -> 1 số 64 bit theo thứ tự Intel: byte 0 là 8 bit thấp nhất.
 * Nhờ vậy "tín hiệu ở startBit, dài len" chỉ còn là 1 phép dịch + 1 mặt nạ trên số 64 bit. */
static uint64_t com_load64(const uint8_t *buf)
{
    uint64_t v = 0u;
    uint8_t  i;
    for (i = 0u; i < COM_PDU_MAX_LEN; i++)
    {
        v |= (uint64_t)buf[i] << (8u * i);
    }
    return v;
}

static void com_store64(uint8_t *buf, uint64_t v)
{
    uint8_t i;
    for (i = 0u; i < COM_PDU_MAX_LEN; i++)
    {
        buf[i] = (uint8_t)(v >> (8u * i));
    }
}

/* Mặt nạ len bit thấp: len = 3 -> 0b111 */
static uint64_t com_lenMask(uint8_t len)
{
    return (len >= 64u) ? ~(uint64_t)0u : (((uint64_t)1u << len) - 1u);
}

/* Ghi raw vào [startBit, startBit+len) của buf, KHÔNG đụng các bit khác.
 * Ví dụ Gear (start 16, len 3) = 3: mask = 0b111 << 16; xoá 3 bit đó rồi OR (3 << 16). */
static void com_pack(uint8_t *buf, uint8_t startBit, uint8_t len, uint32_t raw)
{
    uint64_t v    = com_load64(buf);
    uint64_t mask = com_lenMask(len) << startBit;

    v = (v & ~mask) | (((uint64_t)raw << startBit) & mask);
    com_store64(buf, v);
}

/* Đọc len bit từ startBit. Tín hiệu có dấu: bit cao nhất = 1 thì lấp đầy các bit phía trên bằng 1
 * (mở rộng dấu), để 0xFA24 (16 bit) ra -1500 chứ không phải 64036. */
static int32_t com_unpack(const uint8_t *buf, uint8_t startBit, uint8_t len, uint8_t isSigned)
{
    uint64_t lm  = com_lenMask(len);
    uint64_t raw = (com_load64(buf) >> startBit) & lm;

    if ((isSigned != 0u) && (len < 64u) && ((raw >> (len - 1u)) & 1u))
    {
        raw |= ~lm;                        /* mở rộng dấu */
    }
    return (int32_t)(uint32_t)raw;
}

/* ===================== API ===================== */

void Com_Init(void)
{
    uint8_t i, j;
    const Com_SignalConfigType *s;

    for (i = 0u; i < s_numTx; i++)
    {
        for (j = 0u; j < COM_PDU_MAX_LEN; j++) { s_txBuf[i][j] = 0u; }
        s_txCycleCnt[i]  = 0u;
        s_txSinceSend[i] = 0u;
        s_txPending[i]   = 0u;
    }
    for (i = 0u; i < s_numRx; i++)
    {
        for (j = 0u; j < COM_PDU_MAX_LEN; j++) { s_rxBuf[i][j] = 0u; }
        s_rxNew[i] = 0u;
        s_rxAge[i] = 0u;
        /* Chưa nhận khung nào: PDU có giám sát thì coi như timeout (SWC biết "chưa có dữ liệu");
         * PDU theo sự kiện (timeout 0) thì không bao giờ timeout, giá trị là initRaw (thường SNA) */
        s_rxTimedOut[i] = (Com_RxPduConfig[i].timeoutMs > 0u) ? 1u : 0u;
    }

    /* Ghi giá trị ban đầu (SNA nếu tín hiệu có SNA) vào cả bộ đệm gửi lẫn nhận */
    for (i = 0u; i < s_numSig; i++)
    {
        s = &Com_SignalConfig[i];
        if (s->dir == COM_DIR_TX)
        {
            com_pack(s_txBuf[s->pduIndex], s->startBit, s->bitLength, s->initRaw);
        }
        else
        {
            com_pack(s_rxBuf[s->pduIndex], s->startBit, s->bitLength, s->initRaw);
        }
    }
}

Std_ReturnType Com_SendSignal(Com_SignalIdType signalId, int32_t rawValue)
{
    const Com_SignalConfigType *s;
    uint8_t  p;
    int32_t  old;

    if (signalId >= s_numSig)
    {
        return E_NOT_OK;
    }
    s = &Com_SignalConfig[signalId];
    if (s->dir != COM_DIR_TX)
    {
        return E_NOT_OK;
    }
    p = s->pduIndex;

    /* So với giá trị đang có (cùng cách bóc tách) để biết có "đổi" không */
    old = com_unpack(s_txBuf[p], s->startBit, s->bitLength, s->isSigned);
    com_pack(s_txBuf[p], s->startBit, s->bitLength, (uint32_t)rawValue);

    if (Com_TxPduConfig[p].sendType == COM_SEND_EVENT)
    {
        s_txPending[p] = 1u;                            /* mỗi lần ghi là một lệnh */
    }
    else if ((Com_TxPduConfig[p].sendType == COM_SEND_CYCLIC_ON_CHANGE) &&
             (com_unpack(s_txBuf[p], s->startBit, s->bitLength, s->isSigned) != old))
    {
        s_txPending[p] = 1u;                            /* đổi giá trị -> gửi sớm */
    }
    return E_OK;
}

Std_ReturnType Com_ReceiveSignal(Com_SignalIdType signalId, int32_t *rawValue)
{
    const Com_SignalConfigType *s;
    uint8_t copy[COM_PDU_MAX_LEN];
    uint8_t timedOut;
    uint8_t j;

    if ((signalId >= s_numSig) || (rawValue == (int32_t *)0))
    {
        return E_NOT_OK;
    }
    s = &Com_SignalConfig[signalId];
    if (s->dir != COM_DIR_RX)
    {
        return E_NOT_OK;
    }

    /* Chép nguyên PDU ra bản sao trong vùng tới hạn: ISR không thể ghi đè giữa chừng,
     * nên các tín hiệu trong cùng PDU luôn cùng một khung (nhất quán) */
    SchM_Enter_Com();
    for (j = 0u; j < COM_PDU_MAX_LEN; j++) { copy[j] = s_rxBuf[s->pduIndex][j]; }
    timedOut = s_rxTimedOut[s->pduIndex];
    SchM_Exit_Com();

    *rawValue = com_unpack(copy, s->startBit, s->bitLength, s->isSigned);
    return (timedOut != 0u) ? COM_E_TIMEOUT : E_OK;
}

/* Chạy trong ISR: chỉ chép byte + bật cờ, không bóc tách, không đếm giờ -> ngắn */
void Com_RxIndication(PduIdType rxPduId, const uint8_t *data)
{
    uint8_t j;

    if ((rxPduId >= s_numRx) || (data == (const uint8_t *)0))
    {
        return;
    }
    for (j = 0u; j < Com_RxPduConfig[rxPduId].length; j++)
    {
        s_rxBuf[rxPduId][j] = data[j];
    }
    s_rxNew[rxPduId] = 1u;
}

/* Mỗi 10 ms: có khung mới -> tuổi = 0, hết timeout; không có -> tuổi += 10 ms, đủ hạn -> timeout.
 * Khung tới ngay trước lần gọi T thì timeout được báo ở lần gọi T + timeoutMs (không sớm hơn). */
void Com_MainFunctionRx(void)
{
    uint8_t i;

    for (i = 0u; i < s_numRx; i++)
    {
        SchM_Enter_Com();
        if (s_rxNew[i] != 0u)
        {
            s_rxNew[i]      = 0u;
            s_rxAge[i]      = 0u;
            s_rxTimedOut[i] = 0u;
        }
        else if ((Com_RxPduConfig[i].timeoutMs > 0u) && (s_rxTimedOut[i] == 0u))
        {
            s_rxAge[i] = (uint16_t)(s_rxAge[i] + COM_MAIN_PERIOD_MS);
            if (s_rxAge[i] >= Com_RxPduConfig[i].timeoutMs)
            {
                s_rxTimedOut[i] = 1u;
            }
        }
        SchM_Exit_Com();
    }
}

/* Mỗi 10 ms: PDU nào tới hạn chu kỳ, hoặc có tín hiệu đổi (đã qua minDelay), thì gửi.
 * CanIf/Can báo bận -> giữ nguyên trạng thái, lần gọi sau thử lại (không mất khung). */
void Com_MainFunctionTx(void)
{
    uint8_t i;
    uint8_t due;
    const Com_TxPduConfigType *c;
    PduInfoType info;

    for (i = 0u; i < s_numTx; i++)
    {
        c = &Com_TxPduConfig[i];
        due = 0u;

        if (s_txSinceSend[i] < 0xFFFFu - COM_MAIN_PERIOD_MS)
        {
            s_txSinceSend[i] = (uint16_t)(s_txSinceSend[i] + COM_MAIN_PERIOD_MS);
        }

        if (c->cycleMs > 0u)
        {
            if (s_txCycleCnt[i] < c->cycleMs)               /* dừng đếm khi đã tới hạn (bận lâu không tràn) */
            {
                s_txCycleCnt[i] = (uint16_t)(s_txCycleCnt[i] + COM_MAIN_PERIOD_MS);
            }
            if (s_txCycleCnt[i] >= c->cycleMs)
            {
                due = 1u;                                   /* tới chu kỳ */
            }
        }
        if ((s_txPending[i] != 0u) && (s_txSinceSend[i] >= c->minDelayMs))
        {
            due = 1u;                                       /* đổi giá trị / có lệnh */
        }

        if (due != 0u)
        {
            info.SduDataPtr = s_txBuf[i];
            info.SduLength  = c->length;
            if (CanIf_Transmit(c->canIfTxPduId, &info) == E_OK)
            {
                s_txCycleCnt[i]  = 0u;   /* chu kỳ tính lại từ lần gửi này */
                s_txSinceSend[i] = 0u;
                s_txPending[i]   = 0u;
            }
            /* CAN_BUSY / E_NOT_OK: giữ nguyên, thử lại ở lần gọi sau */
        }
    }
}
