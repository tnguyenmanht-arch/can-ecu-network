/*
 * test_com_allmsg.c — UT-01 đầy đủ: đóng gói / bóc tách MỌI tín hiệu của 7 khung DBC 1.0, cantools làm trọng tài.
 * Build 3 lần, mỗi lần với bảng comgen của một ECU (thư mục gen của ECU: Com_Cfg.c, CanIf_Cfg.c) và vectors_<ecu>.h:
 *   - ca TX (ECU gửi message): Com_SendSignal từng tín hiệu -> Com_MainFunctionTx tới khi PDU đó được gửi
 *     -> 8 byte bắt ở CanIf_Transmit giả phải khớp cantools.encode
 *   - ca RX (ECU nhận tín hiệu): Com_RxIndication(8 byte cantools) -> Com_MainFunctionRx
 *     -> Com_ReceiveSignal phải ra đúng giá trị thô cantools.decode
 * PDU tra theo CAN ID trong bảng CanIf của ECU (không đoán thứ tự). Vector: gen_allmsg.py.
 * Chạy: mingw32-make -C tests/host/com_allmsg run
 */
#include <stdio.h>
#include <string.h>
#include "Com.h"
#include "Com_Cfg.h"
#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "SchM_Com.h"
#include VEC_HEADER

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond, name) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s: %s (dong %d)\n", (name), #cond, __LINE__); } } while (0)

/* ===== CanIf giả: ghi lại PDU và 8 byte của lần gửi gần nhất ===== */
static int       s_txHit;
static PduIdType s_txWant;
static uint8_t   s_txData[8];

Std_ReturnType CanIf_Transmit(PduIdType txPduId, const PduInfoType *pduInfo)
{
    if (txPduId == s_txWant && s_txHit == 0)
    {
        memcpy(s_txData, pduInfo->SduDataPtr, 8);
        s_txHit = 1;
    }
    return E_OK;
}

/* Vùng tới hạn: trên PC không có ngắt */
void SchM_Enter_Com(void) { }
void SchM_Exit_Com(void)  { }

static int find_tx(uint16_t canId)
{
    uint8_t i;
    for (i = 0U; i < CanIf_TxPduCount; i++) { if (CanIf_TxPduConfig[i].canId == canId) { return (int)i; } }
    return -1;
}

static int find_rx(uint16_t canId)
{
    uint8_t i;
    for (i = 0U; i < CanIf_RxPduCount; i++)
    {
        if (CanIf_RxPduConfig[i].canId == canId) { return (int)CanIf_RxPduConfig[i].comRxPduId; }
    }
    return -1;
}

static void run_tx(const AllMsgCase *c)
{
    int pdu = find_tx(c->canId);
    uint8_t k;
    int tick;

    CHECK(pdu >= 0, c->name);
    if (pdu < 0) { return; }
    Com_Init();
    for (k = 0U; k < c->nSig; k++)
    {
        CHECK(Com_SendSignal(c->sigs[k].sig, c->sigs[k].raw) == E_OK, c->name);
    }
    s_txWant = (PduIdType)pdu;
    s_txHit = 0;
    for (tick = 0; tick < 100 && s_txHit == 0; tick++) { Com_MainFunctionTx(); }   /* 1 s đủ cho 0x400 500 ms */
    CHECK(s_txHit == 1, c->name);
    CHECK(memcmp(s_txData, c->data, 8) == 0, c->name);
    if (memcmp(s_txData, c->data, 8) != 0)
    {
        printf("    COM : %02X %02X %02X %02X %02X %02X %02X %02X\n", s_txData[0], s_txData[1], s_txData[2],
               s_txData[3], s_txData[4], s_txData[5], s_txData[6], s_txData[7]);
        printf("    cantools: %02X %02X %02X %02X %02X %02X %02X %02X\n", c->data[0], c->data[1], c->data[2],
               c->data[3], c->data[4], c->data[5], c->data[6], c->data[7]);
    }
}

static void run_rx(const AllMsgCase *c)
{
    int pdu = find_rx(c->canId);
    uint8_t k;
    int32_t v;

    CHECK(pdu >= 0, c->name);
    if (pdu < 0) { return; }
    Com_Init();
    Com_RxIndication((PduIdType)pdu, c->data);
    Com_MainFunctionRx();
    for (k = 0U; k < c->nSig; k++)
    {
        v = 0x7FFFFFFF;
        CHECK(Com_ReceiveSignal(c->sigs[k].sig, &v) == E_OK, c->name);
        CHECK(v == c->sigs[k].raw, c->name);
        if (v != c->sigs[k].raw) { printf("    tin hieu %u: COM %ld, cantools %ld\n", c->sigs[k].sig, (long)v, (long)c->sigs[k].raw); }
    }
}

/* Số ca qua biến hằng thay vì so thẳng với macro: ECU2 có VEC_RX_COUNT = 0, so "i < 0u" thì gcc
 * cảnh báo "luôn sai" (-Wtype-limits), giống cách Com.c làm với COM_NUM_RX_PDU */
static const uint32_t s_nTx = VEC_TX_COUNT;
static const uint32_t s_nRx = VEC_RX_COUNT;

int main(void)
{
    uint32_t i;

    printf("UT-01 day du (%s): %u ca dong goi, %u ca boc tach, vector cantools\n",
           VEC_ECU_NAME, (unsigned)s_nTx, (unsigned)s_nRx);
    for (i = 0U; i < s_nTx; i++) { run_tx(&VEC_TX[i]); }
    for (i = 0U; i < s_nRx; i++) { run_rx(&VEC_RX[i]); }
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
