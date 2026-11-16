/*
 * test_canif.c — Unit test CanIf chạy trên PC (gcc), không cần board (GĐ 5, hạng "Phát triển").
 * Thay 2 tầng kề bên bằng bản GIẢ (stub) có ghi lại lời gọi:
 *   - tầng dưới: Can_SetRxFilter, Can_Write   (thay drivers/bxcan/Can.c)
 *   - tầng trên: Com_RxIndication             (thay bsw/com/Com.c)
 * rồi kiểm CanIf gọi đúng hàm, đúng tham số, trả đúng mã.
 * Chạy: make -C tests/host/canif   (ra "TONG: n test, 0 loi")
 */
#include <stdio.h>
#include <string.h>
#include "CanIf.h"
#include "Can.h"
#include "Com.h"

/* ===== Khung test tối giản ===== */
static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* ===== Stub tầng dưới: Can ===== */
static uint16_t s_filter_ids[64];
static uint8_t  s_filter_n;
static int      s_filter_calls;

Std_ReturnType Can_SetRxFilter(const uint16_t *ids, uint8_t n)
{
    uint8_t i;
    s_filter_calls++;
    s_filter_n = n;
    for (i = 0U; i < n; i++) { s_filter_ids[i] = ids[i]; }
    return E_OK;
}

static int            s_write_calls;
static uint16_t       s_write_id;
static uint8_t        s_write_dlc;
static const uint8_t *s_write_data;
static Std_ReturnType s_write_ret = E_OK;   /* test đặt giá trị Can_Write sẽ trả */

Std_ReturnType Can_Write(uint16_t id, const uint8_t *data, uint8_t dlc)
{
    s_write_calls++;
    s_write_id   = id;
    s_write_data = data;
    s_write_dlc  = dlc;
    return s_write_ret;
}

/* ===== Stub tầng trên: COM ===== */
static int            s_com_calls;
static PduIdType      s_com_pdu;
static const uint8_t *s_com_data;

void Com_RxIndication(PduIdType rxPduId, const uint8_t *data)
{
    s_com_calls++;
    s_com_pdu  = rxPduId;
    s_com_data = data;
}

static void reset_stubs(void)
{
    s_filter_calls = 0; s_filter_n = 0;
    s_write_calls = 0;  s_write_ret = E_OK; s_write_id = 0; s_write_dlc = 0; s_write_data = 0;
    s_com_calls = 0;    s_com_pdu = 0xFF;   s_com_data = 0;
}

/* ===== Các test ===== */

/* UT-CANIF-01: Init đặt bộ lọc đúng danh sách ID nhận của ECU, đúng thứ tự bảng */
static void test_init_sets_filter(void)
{
    CanIf_StatsType st;
    reset_stubs();
    CanIf_Init();
    CanIf_GetStats(&st);
    CHECK(s_filter_calls == 1);
    CHECK(s_filter_n == 3U);
    CHECK(s_filter_ids[0] == 0x080U && s_filter_ids[1] == 0x100U && s_filter_ids[2] == 0x500U);
    CHECK(st.initError == 0U && st.rxUnknownId == 0U && st.rxDlcError == 0U && st.txBusy == 0U);
}

/* UT-CANIF-02: Gửi PDU 1 -> Can_Write với CAN ID 0x310, đúng con trỏ dữ liệu, 8 byte */
static void test_transmit_maps_id(void)
{
    uint8_t buf[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    PduInfoType info = { buf, 8U };
    reset_stubs();
    CHECK(CanIf_Transmit(1U, &info) == E_OK);
    CHECK(s_write_calls == 1);
    CHECK(s_write_id == 0x310U);
    CHECK(s_write_dlc == 8U);
    CHECK(s_write_data == buf);
}

/* UT-CANIF-03: Driver bận -> trả nguyên CAN_BUSY cho COM, đếm txBusy */
static void test_transmit_busy_passthrough(void)
{
    uint8_t buf[8] = {0};
    PduInfoType info = { buf, 8U };
    CanIf_StatsType st;
    CanIf_Init();
    reset_stubs();
    s_write_ret = CAN_BUSY;
    CHECK(CanIf_Transmit(0U, &info) == CAN_BUSY);
    CHECK(s_write_id == 0x300U);
    CanIf_GetStats(&st);
    CHECK(st.txBusy == 1U);
}

/* UT-CANIF-04: Tham số sai -> E_NOT_OK và KHÔNG gọi driver */
static void test_transmit_bad_args(void)
{
    uint8_t buf[8] = {0};
    PduInfoType ok    = { buf, 8U };
    PduInfoType short7 = { buf, 7U };      /* lệch DLC trong bảng */
    PduInfoType nullp = { 0, 8U };
    reset_stubs();
    CHECK(CanIf_Transmit(2U, &ok) == E_NOT_OK);      /* chỉ có PDU 0, 1 */
    CHECK(CanIf_Transmit(0U, 0) == E_NOT_OK);        /* con trỏ rỗng */
    CHECK(CanIf_Transmit(0U, &nullp) == E_NOT_OK);
    CHECK(CanIf_Transmit(0U, &short7) == E_NOT_OK);
    CHECK(s_write_calls == 0);
}

/* UT-CANIF-05: Nhận 0x100 -> COM PDU 1, chuyển nguyên con trỏ dữ liệu (không chép, không bóc tách) */
static void test_rx_known_id(void)
{
    uint8_t d[8] = {9, 8, 7, 6, 5, 4, 3, 2};
    reset_stubs();
    CanIf_RxIndication(0x100U, d, 8U);
    CHECK(s_com_calls == 1);
    CHECK(s_com_pdu == 1U);
    CHECK(s_com_data == d);
    reset_stubs();
    CanIf_RxIndication(0x500U, d, 8U);
    CHECK(s_com_calls == 1 && s_com_pdu == 2U);
}

/* UT-CANIF-06: ID không có trong bảng -> bỏ, đếm rxUnknownId, COM không bị gọi */
static void test_rx_unknown_id(void)
{
    uint8_t d[8] = {0};
    CanIf_StatsType st;
    CanIf_Init();
    reset_stubs();
    CanIf_RxIndication(0x300U, d, 8U);
    CanIf_GetStats(&st);
    CHECK(s_com_calls == 0);
    CHECK(st.rxUnknownId == 1U);
}

/* UT-CANIF-07: Khung thiếu byte (DLC 5 < 8) -> bỏ, đếm rxDlcError (tiêm lỗi E7) */
static void test_rx_short_dlc(void)
{
    uint8_t d[8] = {0};
    CanIf_StatsType st;
    CanIf_Init();
    reset_stubs();
    CanIf_RxIndication(0x080U, d, 5U);
    CanIf_GetStats(&st);
    CHECK(s_com_calls == 0);
    CHECK(st.rxDlcError == 1U);
}

int main(void)
{
    printf("Unit test CanIf (bang gia lap ECU3)\n");
    test_init_sets_filter();
    test_transmit_maps_id();
    test_transmit_busy_passthrough();
    test_transmit_bad_args();
    test_rx_known_id();
    test_rx_unknown_id();
    test_rx_short_dlc();
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
