/*
 * test_com_rate.c — UT-03 đúng như kế hoạch 3f: đếm số lần COM gửi mỗi PDU trong 1 s (100 lượt Com_MainFunctionTx
 * = 100 × 10 ms), dùng bảng comgen thật của từng ECU. Build 3 lần (-DECU_1 / -DECU_2 / -DECU_3).
 *   ECU1: 0x100 VehSpeed 20 ms -> 50 lần; 0x110 VcuStatus 100 ms -> 10; 0x400 Battery 500 ms -> 2
 *   ECU2: 0x080 Pedal 20 ms -> 50
 *   ECU3: 0x300 BodyStatus đổi giá trị MỖI lượt 10 ms (DoorFL bật/tắt) -> gửi theo sự kiện nhưng cách nhau
 *         ≥ 20 ms -> 50 lần, không hơn; 0x310 LockStatus không đổi -> chỉ theo chu kỳ 100 ms -> 10.
 *         Thêm: 0x300 KHÔNG đổi -> 10 lần (chu kỳ 100 ms).
 * Đếm ở trạng thái ổn định: chạy trước 100 lượt (bỏ giai đoạn khởi động), rồi mới đếm 100 lượt.
 * Số mong đợi lấy từ DBC (GenMsgCycleTime, GenMsgDelayTime), không chép từ Com.c.
 * Chạy: mingw32-make -C tests/host/com_rate run
 */
#include <stdio.h>
#include <string.h>
#include "Com.h"
#include "Com_Cfg.h"
#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "SchM_Com.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI dong %d: %s\n", __LINE__, #cond); } } while (0)

#define MAX_TX_PDU 8
static int s_count[MAX_TX_PDU];

Std_ReturnType CanIf_Transmit(PduIdType txPduId, const PduInfoType *pduInfo)
{
    (void)pduInfo;
    if (txPduId < MAX_TX_PDU) { s_count[txPduId]++; }
    return E_OK;
}

void SchM_Enter_Com(void) { }
void SchM_Exit_Com(void)  { }

/* Số đếm 1 s của PDU có CAN ID canId (tra trong bảng CanIf của ECU) */
static int count_of(uint16_t canId)
{
    uint8_t i;
    for (i = 0U; i < CanIf_TxPduCount; i++) { if (CanIf_TxPduConfig[i].canId == canId) { return s_count[i]; } }
    return -1;
}

/* Chạy n lượt; toggle != 0: mỗi lượt đổi DoorFL trước khi gọi Com_MainFunctionTx (chỉ ECU3) */
static void run(int n, int toggle)
{
    int k;
    for (k = 0; k < n; k++)
    {
#ifdef ECU_3
        if (toggle != 0) { (void)Com_SendSignal(COM_SIG_DoorFL, (int32_t)(k & 1)); }
#else
        (void)toggle;
#endif
        Com_MainFunctionTx();
    }
}

static void measure(int toggle)
{
    Com_Init();
    run(100, toggle);                       /* bỏ 1 s đầu */
    memset(s_count, 0, sizeof(s_count));
    run(100, toggle);                       /* đếm đúng 1 s */
}

int main(void)
{
#if defined(ECU_1)
    printf("UT-03 (ECU1_VCU): dem lan gui trong 1 s\n");
    measure(0);
    printf("  0x100 %d, 0x110 %d, 0x400 %d\n", count_of(0x100U), count_of(0x110U), count_of(0x400U));
    CHECK(count_of(0x100U) == 50);
    CHECK(count_of(0x110U) == 10);
    CHECK(count_of(0x400U) == 2);
#elif defined(ECU_2)
    printf("UT-03 (ECU2_Pedal): dem lan gui trong 1 s\n");
    measure(0);
    printf("  0x080 %d\n", count_of(0x080U));
    CHECK(count_of(0x080U) == 50);
#elif defined(ECU_3)
    printf("UT-03 (ECU3_Body): dem lan gui trong 1 s\n");
    measure(0);
    printf("  khong doi : 0x300 %d, 0x310 %d\n", count_of(0x300U), count_of(0x310U));
    CHECK(count_of(0x300U) == 10);
    CHECK(count_of(0x310U) == 10);
    measure(1);
    printf("  0x300 doi moi 10 ms: 0x300 %d, 0x310 %d\n", count_of(0x300U), count_of(0x310U));
    CHECK(count_of(0x300U) <= 50);          /* tiêu chí kế hoạch: đổi liên tục vẫn ≤ 50 lần */
    CHECK(count_of(0x300U) >= 49);          /* và thật sự gửi theo sự kiện (không chỉ 10 lần chu kỳ) */
    CHECK(count_of(0x310U) == 10);
#else
#error "Can -DECU_1, -DECU_2 hoac -DECU_3"
#endif
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
