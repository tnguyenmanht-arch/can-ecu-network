/*
 * test_rte_ecu3.c — Unit test lớp RTE trên PC, dùng CHÍNH các file comgen sinh cho ECU3
 * (ecu3_body/gen: Rte_ECU3_Body.h, Com_Cfg.h/.c) + Com.c thật. Kiểm cả chuỗi
 * DBC -> comgen -> bảng -> COM -> RTE, đúng như SWC của ECU3 sẽ gọi.
 * Chỉ thay bằng bản giả: CanIf_Transmit (ghi lại byte gửi) và SchM_Enter/Exit_Com.
 * Byte so sánh lấy từ tests/host/com/golden_vectors.h (cantools sinh).
 * Chạy: mingw32-make -C tests/host/rte run
 */
#include <stdio.h>
#include <string.h>
#include "Rte_ECU3_Body.h"
#include "CanIf.h"
#include "SchM_Com.h"
#include "golden_vectors.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* ===== Stub CanIf + SchM ===== */
static int       s_tx_calls;
static PduIdType s_tx_pdu;
static uint8_t   s_tx_data[8];

Std_ReturnType CanIf_Transmit(PduIdType txPduId, const PduInfoType *pduInfo)
{
    s_tx_calls++;
    s_tx_pdu = txPduId;
    memcpy(s_tx_data, pduInfo->SduDataPtr, 8);
    return E_OK;
}
void SchM_Enter_Com(void) { }
void SchM_Exit_Com(void)  { }

static void reset(void)
{
    Com_Init();
    s_tx_calls = 0; s_tx_pdu = 0xFF; memset(s_tx_data, 0, 8);
}

/* UT-RTE-01: Vừa bật nguồn, chưa có khung VehSpeed -> RTE_E_MAX_AGE_EXCEEDED (SWC biết "mất dữ liệu") */
static void test_read_before_first_frame(void)
{
    int32_t v;
    reset();
    CHECK(Rte_Read_VehicleSpeed(&v) == RTE_E_MAX_AGE_EXCEEDED);
    CHECK(Rte_Read_Brake(&v) == RTE_E_MAX_AGE_EXCEEDED);
}

/* UT-RTE-02: Khung VehSpeed bình thường (12,34 km/h) -> RTE_E_OK, thô 1234 */
static void test_read_ok(void)
{
    int32_t v;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_REV);
    Com_MainFunctionRx();
    CHECK(Rte_Read_VehicleSpeed(&v) == RTE_E_OK && v == 1234);
}

/* UT-RTE-03: ECU1 gửi VehicleSpeed = 65535 (SNA, "không biết") -> RTE_E_INVALID, KHÁC với mất khung */
static void test_read_sna(void)
{
    int32_t v;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_SNA);
    Com_MainFunctionRx();
    CHECK(Rte_Read_VehicleSpeed(&v) == RTE_E_INVALID && v == 65535);
}

/* UT-RTE-04: Có khung rồi mất 100 ms -> RTE_E_MAX_AGE_EXCEEDED (timeout VehSpeed theo DBC = 100 ms) */
static void test_read_timeout(void)
{
    int32_t v;
    int i;
    reset();
    Com_RxIndication(COM_RXPDU_VehSpeed, GOLD_VEHSPEED_REV);
    Com_MainFunctionRx();
    for (i = 0; i < 9; i++) { Com_MainFunctionRx(); }
    CHECK(Rte_Read_VehicleSpeed(&v) == RTE_E_OK);
    Com_MainFunctionRx();
    CHECK(Rte_Read_VehicleSpeed(&v) == RTE_E_MAX_AGE_EXCEEDED);
}

/* UT-RTE-05: Lúc bật nguồn số phiếu khoá = 15 (SNA) -> RTE_E_INVALID: LockCtrl bỏ qua, không khoá nhầm
 * (thiết kế 3e); LockCommand là PDU theo sự kiện nên KHÔNG báo mất khung */
static void test_lock_counter_init_sna(void)
{
    int32_t v;
    reset();
    CHECK(Rte_Read_LockCmdCounter(&v) == RTE_E_INVALID && v == 15);
    CHECK(Rte_Read_LockReq(&v) == RTE_E_INVALID && v == 3);
}

/* UT-RTE-06: Lệnh khoá thật (LockReq = Lock, số phiếu 5) -> RTE_E_OK, đúng giá trị */
static void test_lock_command(void)
{
    int32_t req, cnt;
    reset();
    Com_RxIndication(COM_RXPDU_LockCommand, GOLD_LOCKCMD_LOCK_5);
    Com_MainFunctionRx();
    CHECK(Rte_Read_LockReq(&req) == RTE_E_OK && req == 1);
    CHECK(Rte_Read_LockCmdCounter(&cnt) == RTE_E_OK && cnt == 5);
}

/* UT-RTE-07: Phanh từ khung Pedal (ECU3 chỉ nhận Brake trong khung đó) */
static void test_brake_from_pedal(void)
{
    int32_t b;
    reset();
    Com_RxIndication(COM_RXPDU_Pedal, GOLD_PEDAL_37_BRAKE_D);
    Com_MainFunctionRx();
    CHECK(Rte_Read_Brake(&b) == RTE_E_OK && b == 1);
}

/* UT-RTE-08: SWC ghi LockStatus qua RTE -> sau tối đa minDelay 20 ms (do đổi giá trị) khung ra đúng byte cantools */
static void test_write_lockstatus(void)
{
    int i;
    reset();
    Rte_Write_LockState(1);
    Rte_Write_LockSource(0);
    Rte_Write_LockCmdCounterEcho(5);
    Rte_Write_LockCmdResult(0);
    for (i = 0; i < 2 && !(s_tx_calls > 0 && s_tx_pdu == COM_TXPDU_LockStatus); i++)
    {
        Com_MainFunctionTx();
    }
    CHECK(s_tx_pdu == COM_TXPDU_LockStatus);
    CHECK(memcmp(s_tx_data, GOLD_LOCKSTATUS_LOCKED_5, 8) == 0);
}

/* UT-RTE-09: SWC ghi BodyStatus (cửa trước trái mở, đèn cos) -> đúng byte cantools */
static void test_write_bodystatus(void)
{
    int i;
    reset();
    Rte_Write_DoorFL(1);  Rte_Write_DoorFR(0);  Rte_Write_DoorRL(0);  Rte_Write_DoorRR(0);
    Rte_Write_TurnLeft(0); Rte_Write_TurnRight(0); Rte_Write_Headlight(1);
    for (i = 0; i < 2 && !(s_tx_calls > 0 && s_tx_pdu == COM_TXPDU_BodyStatus); i++)
    {
        Com_MainFunctionTx();
    }
    CHECK(s_tx_pdu == COM_TXPDU_BodyStatus);
    CHECK(memcmp(s_tx_data, GOLD_BODY_DOOR_LOW, 8) == 0);
}

int main(void)
{
    printf("Unit test RTE ECU3 (file comgen sinh + Com.c that)\n");
    test_read_before_first_frame();
    test_read_ok();
    test_read_sna();
    test_read_timeout();
    test_lock_counter_init_sna();
    test_lock_command();
    test_brake_from_pedal();
    test_write_lockstatus();
    test_write_bodystatus();
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
