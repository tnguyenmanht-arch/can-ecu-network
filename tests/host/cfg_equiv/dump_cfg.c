/*
 * dump_cfg.c — In toàn bộ bảng cấu hình COM + CanIf của MỘT ECU ra màn hình, dạng chữ.
 * check_equiv.py biên dịch file này 2 lần: với bảng VIẾT TAY (ecu2_pedal/cfg) và với bảng
 * comgen SINH (ecu2_pedal/gen), rồi so 2 kết quả. Giống hệt nhau = comgen đọc DBC đúng như người.
 * So sau khi biên dịch (không so chữ trong file .c) nên khác chú thích, khoảng trắng, 0xFF/255 không sao.
 * Include thêm Rte_<ECU>.h do comgen sinh: nếu bảng viết tay thiếu/đặt sai tên COM_SIG_* thì lỗi biên dịch.
 */
#include <stdio.h>
#include "Com_Cfg.h"
#include "CanIf_Cfg.h"
#include RTE_HEADER

int main(void)
{
    unsigned i;
    /* Qua biến: ECU2 có COM_NUM_RX_PDU = 0, so thẳng "i < 0u" thì gcc cảnh báo luôn sai */
    const unsigned nSig = COM_NUM_SIGNALS, nTx = COM_NUM_TX_PDU, nRx = COM_NUM_RX_PDU;
    const unsigned cTx = CanIf_TxPduCount, cRx = CanIf_RxPduCount;

    printf("COM_MAIN_PERIOD_MS=%u NUM_SIGNALS=%u NUM_TX_PDU=%u NUM_RX_PDU=%u\n",
           (unsigned)COM_MAIN_PERIOD_MS, (unsigned)COM_NUM_SIGNALS,
           (unsigned)COM_NUM_TX_PDU, (unsigned)COM_NUM_RX_PDU);

    for (i = 0u; i < nSig; i++)
    {
        const Com_SignalConfigType *s = &Com_SignalConfig[i];
        printf("SIG %u: dir=%u pdu=%u start=%u len=%u signed=%u init=0x%lX\n", i,
               s->dir, s->pduIndex, s->startBit, s->bitLength, s->isSigned, (unsigned long)s->initRaw);
    }
    for (i = 0u; i < nTx; i++)
    {
        const Com_TxPduConfigType *p = &Com_TxPduConfig[i];
        printf("TXPDU %u: canif=%u len=%u type=%u cycle=%u minDelay=%u\n", i,
               p->canIfTxPduId, p->length, p->sendType, p->cycleMs, p->minDelayMs);
    }
    for (i = 0u; i < nRx; i++)
    {
        printf("RXPDU %u: len=%u timeout=%u\n", i, Com_RxPduConfig[i].length, Com_RxPduConfig[i].timeoutMs);
    }
    printf("CANIF TX count=%u RX count=%u\n", CanIf_TxPduCount, CanIf_RxPduCount);
    for (i = 0u; i < cTx; i++)
    {
        printf("CANIF TX %u: id=0x%03X dlc=%u\n", i, CanIf_TxPduConfig[i].canId, CanIf_TxPduConfig[i].dlc);
    }
    for (i = 0u; i < cRx; i++)
    {
        printf("CANIF RX %u: id=0x%03X dlc=%u comPdu=%u\n", i, CanIf_RxPduConfig[i].canId,
               CanIf_RxPduConfig[i].dlc, CanIf_RxPduConfig[i].comRxPduId);
    }
    return 0;
}
