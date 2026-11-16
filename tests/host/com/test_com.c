/*
 * test_com.c — Unit test COM chạy trên PC (gcc), không cần board (GĐ 5, hạng "Phát triển").
 * Thay 2 phía kề bên bằng bản GIẢ có ghi lại lời gọi:
 *   - tầng dưới: CanIf_Transmit (ghi lại PDU + 8 byte gửi đi, trả mã do test đặt)
 *   - vùng tới hạn: SchM_Enter_Com / SchM_Exit_Com (đếm số lần vào/ra)
 * Byte mong đợi lấy từ golden_vectors.h do cantools sinh (trọng tài độc lập với Com.c).
 * Chạy: mingw32-make -C tests/host/com run
 */
#include <stdio.h>
#include <string.h>
#include "Com.h"
#include "Com_Cfg.h"
#include "CanIf.h"
#include "Can.h"          /* CAN_BUSY */
#include "SchM_Com.h"
#include "golden_vectors.h"

/* ===== Khung test tối giản ===== */
static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* ===== Stub tầng dưới: CanIf ===== */
static int            s_tx_calls;
static PduIdType      s_tx_pdu;
static uint8_t        s_tx_data[8];
static uint8_t        s_tx_len;
static Std_ReturnType s_tx_ret = E_OK;

Std_ReturnType CanIf_Transmit(PduIdType txPduId, const PduInfoType *pduInfo)
{
    s_tx_calls++;
    s_tx_pdu = txPduId;
    s_tx_len = pduInfo->SduLength;
    memcpy(s_tx_data, pduInfo->SduDataPtr, 8);
    return s_tx_ret;
}

/* ===== Stub vùng tới hạn ===== */
static int s_enter, s_exit;
void SchM_Enter_Com(void) { s_enter++; }
void SchM_Exit_Com(void)  { s_exit++; }

static void reset(void)
{
    Com_Init();
    s_tx_calls = 0; s_tx_pdu = 0xFF; s_tx_len = 0; s_tx_ret = E_OK;
    memset(s_tx_data, 0, sizeof(s_tx_data));
}

/* Gọi Com_MainFunctionTx n lần (= n x 10 ms) */
static void tick_tx(int n) { while (n-- > 0) { Com_MainFunctionTx(); } }
static void tick_rx(int n) { while (n-- > 0) { Com_MainFunctionRx(); } }

/* ===== Đóng gói (câu tự kiểm 5.1) ===== */

/* UT-COM-01: Ga 37 % (thô 74), phanh 1, số D (3) -> 8 byte khớp cantools */
static void test_pack_pedal_vs_cantools(void)
{
    reset();
    CHECK(Com_SendSignal(COM_SIG_AccelPedal_pct, 74) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_Brake, 1) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_Gear, 3) == E_OK);
    tick_tx(2);                                           /* 20 ms -> tới chu kỳ Pedal */
    CHECK(s_tx_calls == 1 && s_tx_pdu == 0u && s_tx_len == 8u);
    CHECK(memcmp(s_tx_data, GOLD_PEDAL_37_BRAKE_D, 8) == 0);
}

/* UT-COM-02: Mới Com_Init, chưa ghi gì -> PDU gửi đi là SNA, khớp cantools */
static void test_init_sends_sna(void)
{
    reset();
    tick_tx(2);
    CHECK(s_tx_calls == 1);
    CHECK(memcmp(s_tx_data, GOLD_PEDAL_SNA, 8) == 0);
}

/* UT-COM-03: Ghi Gear không đè bit của tín hiệu khác cùng PDU; ghi giá trị dài hơn 3 bit bị cắt */
static void test_pack_no_clobber(void)
{
    reset();
    Com_SendSignal(COM_SIG_AccelPedal_pct, 74);
    Com_SendSignal(COM_SIG_Brake, 1);
    Com_SendSignal(COM_SIG_Gear, 0);
    Com_SendSignal(COM_SIG_Gear, 3);
    Com_SendSignal(COM_SIG_Gear, 0xFB);                   /* 0b11111011 -> chỉ giữ 3 bit thấp = 3 */
    tick_tx(2);
    CHECK(memcmp(s_tx_data, GOLD_PEDAL_37_BRAKE_D, 8) == 0);
}

/* ===== Bóc tách (câu tự kiểm 5.2) ===== */

/* UT-COM-04: Khung VehSpeed do cantools mã hoá -> bóc tách ra 1234, -1500 (CÓ DẤU), 1 */
static void test_unpack_signed_vs_cantools(void)
{
    int32_t v;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_REV);
    tick_rx(1);
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == E_OK && v == 1234);
    CHECK(Com_ReceiveSignal(COM_SIG_MotorRpm, &v) == E_OK && v == -1500);
    CHECK(Com_ReceiveSignal(COM_SIG_GearActual, &v) == E_OK && v == 1);
}

/* UT-COM-05: SNA của tín hiệu có dấu là 0x8000 -> ra -32768, không phải 32768 */
static void test_unpack_signed_sna(void)
{
    int32_t v;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_SNA);
    tick_rx(1);
    CHECK(Com_ReceiveSignal(COM_SIG_MotorRpm, &v) == E_OK && v == -32768);
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == E_OK && v == 0xFFFF);
}

/* ===== Timeout (câu tự kiểm 5.3) ===== */

/* UT-COM-06: Chưa nhận khung nào -> COM_E_TIMEOUT + giá trị SNA (SWC biết "chưa có dữ liệu") */
static void test_rx_before_first_frame(void)
{
    int32_t v;
    reset();
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == COM_E_TIMEOUT && v == 0xFFFF);
    CHECK(Com_ReceiveSignal(COM_SIG_MotorRpm, &v) == COM_E_TIMEOUT && v == -32768);
}

/* UT-COM-07: Timeout 100 ms ĐÚNG: 90 ms chưa báo, 100 ms báo; khung mới tới -> hết timeout */
static void test_timeout_exact(void)
{
    int32_t v;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_REV);
    tick_rx(1);                                           /* t = 0: thấy khung */
    tick_rx(9);                                           /* t = 90 ms */
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == E_OK);
    tick_rx(1);                                           /* t = 100 ms */
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == COM_E_TIMEOUT);
    CHECK(v == 1234);                                     /* vẫn trả giá trị cũ */
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_REV);
    tick_rx(1);
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == E_OK);
}

/* UT-COM-08: PDU theo sự kiện (LockCommand) không bao giờ timeout; trước khung đầu là SNA 15 */
static void test_event_rx_no_timeout(void)
{
    int32_t v;
    reset();
    CHECK(Com_ReceiveSignal(COM_SIG_LockCmdCounter, &v) == E_OK && v == 15);
    tick_rx(100);                                         /* 1 s không có khung */
    CHECK(Com_ReceiveSignal(COM_SIG_LockReq, &v) == E_OK && v == 3);
}

/* ===== Gửi theo chu kỳ / khi đổi ===== */

/* UT-COM-09: Pedal 20 ms: 100 ms gọi 10 lần -> đúng 5 lần gửi */
static void test_cyclic_rate(void)
{
    reset();
    tick_tx(10);
    CHECK(s_tx_calls == 5 + 1);   /* Pedal 5 lần + BodyStatus 1 lần (chu kỳ 100 ms) */
}

/* UT-COM-10: CanIf báo bận -> lần sau gửi lại, không mất khung */
static void test_busy_retry(void)
{
    reset();
    s_tx_ret = CAN_BUSY;
    tick_tx(2);                                           /* t = 20 ms: thử gửi Pedal, bận */
    CHECK(s_tx_calls == 1);
    s_tx_ret = E_OK;
    tick_tx(1);                                           /* t = 30 ms: thử lại ngay */
    CHECK(s_tx_calls == 2 && s_tx_pdu == 0u);
}

/* UT-COM-11: BodyStatus đổi giá trị -> gửi ngay ở lần gọi kế (đã qua 20 ms); ghi lại CÙNG giá trị thì không */
static void test_on_change(void)
{
    reset();
    tick_tx(3);                                           /* 30 ms: Pedal gửi 1 lần (20 ms) */
    s_tx_calls = 0;
    Com_SendSignal(COM_SIG_DoorFL, 1);                    /* cửa mở */
    Com_SendSignal(COM_SIG_Headlight, 1);
    tick_tx(1);                                           /* 40 ms: BodyStatus gửi vì đổi */
    CHECK(s_tx_calls == 2);                               /* Pedal (40 ms) + BodyStatus */
    CHECK(s_tx_pdu == 1u && memcmp(s_tx_data, GOLD_BODY_DOOR_LOW, 8) == 0);
    s_tx_calls = 0;
    Com_SendSignal(COM_SIG_DoorFL, 1);                    /* cùng giá trị -> không gửi thêm */
    tick_tx(1);                                           /* 50 ms: không ai tới hạn */
    CHECK(s_tx_calls == 0);
}

/* UT-COM-12: Đổi 2 lần sát nhau -> lần 2 phải chờ đủ minDelay 20 ms */
static void test_on_change_min_delay(void)
{
    reset();
    Com_SendSignal(COM_SIG_DoorFL, 1);
    tick_tx(1);                                           /* 10 ms: chưa đủ 20 ms từ lúc khởi động */
    tick_tx(1);                                           /* 20 ms: gửi BodyStatus (+ Pedal) */
    s_tx_calls = 0;
    Com_SendSignal(COM_SIG_DoorFL, 0);
    tick_tx(1);                                           /* 30 ms: mới 10 ms từ lần gửi -> chờ */
    CHECK(s_tx_calls == 0);
    tick_tx(1);                                           /* 40 ms: đủ 20 ms -> gửi (+ Pedal) */
    CHECK(s_tx_calls == 2 && s_tx_pdu == 1u);
}

/* ===== Tham số sai, vùng tới hạn ===== */

/* UT-COM-13: Ghi tín hiệu nhận / số hiệu sai / con trỏ rỗng -> E_NOT_OK; PDU nhận sai số -> bỏ qua */
static void test_bad_args(void)
{
    int32_t v;
    reset();
    CHECK(Com_SendSignal(COM_SIG_VehicleSpeed, 1) == E_NOT_OK);   /* tín hiệu NHẬN */
    CHECK(Com_SendSignal(COM_NUM_SIGNALS, 1) == E_NOT_OK);
    CHECK(Com_ReceiveSignal(COM_SIG_Brake, &v) == E_NOT_OK);      /* tín hiệu GỬI */
    CHECK(Com_ReceiveSignal(COM_SIG_MotorRpm, 0) == E_NOT_OK);
    Com_RxIndication(COM_NUM_RX_PDU, GOLD_VEHSPEED_REV);          /* không được ghi lung tung */
    tick_rx(1);
    CHECK(Com_ReceiveSignal(COM_SIG_VehicleSpeed, &v) == COM_E_TIMEOUT && v == 0xFFFF);
}

/* UT-COM-14: Mọi lần vào vùng tới hạn đều có ra (không bỏ quên ngắt bị khoá) */
static void test_schm_balanced(void)
{
    int32_t v;
    s_enter = 0; s_exit = 0;
    reset();
    tick_rx(5);
    Com_ReceiveSignal(COM_SIG_MotorRpm, &v);
    CHECK(s_enter > 0 && s_enter == s_exit);
}

int main(void)
{
    printf("Unit test COM (bang gia lap, vector cantools)\n");
    test_pack_pedal_vs_cantools();
    test_init_sends_sna();
    test_pack_no_clobber();
    test_unpack_signed_vs_cantools();
    test_unpack_signed_sna();
    test_rx_before_first_frame();
    test_timeout_exact();
    test_event_rx_no_timeout();
    test_cyclic_rate();
    test_busy_retry();
    test_on_change();
    test_on_change_min_delay();
    test_bad_args();
    test_schm_balanced();
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
