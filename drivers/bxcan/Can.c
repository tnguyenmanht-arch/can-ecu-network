/*
 * Can.c — Module Can (tầng MCAL), API theo drivers/bxcan/Can.h. Thay dần bxcan.c.
 * Dùng chung F103 và F407: chỉ chạm thanh ghi CAN1->...; phần riêng chip
 * (clock, chân, IRQn) ở drivers/mcu/<chip>/can_port_<chip>.c, chọn bằng include path.
 *
 * Trạng thái (GĐ 5): KHUNG. Các chỗ "____" và thân rỗng do Thắng điền.
 * bxcan.c / bxcan.h giữ nguyên cho các test GĐ 4 (tests/target/*); file này chưa vào Makefile nào.
 */
#include "can_port.h"
#include "Can.h"
#include "CanIf.h"

/* Số vòng chờ tối đa khi đợi phần cứng (vào/thoát init).
 * Cùng giá trị với bxcan.h; khai lại ở đây vì Can.c không include bxcan.h. */
#define CAN_INIT_TIMEOUT 10000U

/* ===== Bài 10: vào chế độ init — chuyển từ bxcan.c (GĐ 4) ===== */
static uint8_t can_enter_init(void)
{
    uint32_t count = 0;

    CAN1->MCR &= ~CAN_MCR_SLEEP;   /* thoát chế độ ngủ (sau reset bxCAN đang ngủ) */
    CAN1->MCR |= CAN_MCR_INRQ;     /* yêu cầu vào init */

    /* chờ phần cứng xác nhận INAK = 1, có giới hạn */
    while ((CAN1->MSR & CAN_MSR_INAK) == 0)
    {
        count++;
        if (count > CAN_INIT_TIMEOUT)
        {
            return 1;              /* quá giờ */
        }
    }
    return 0;
}

/* ===== Bài 10: thoát chế độ init — chuyển từ bxcan.c (GĐ 4) ===== */
static uint8_t can_exit_init(void)
{
    uint32_t count = 0;

    CAN1->MCR &= ~CAN_MCR_INRQ;    /* yêu cầu rời init */

    /* chờ INAK về 0, có giới hạn */
    while ((CAN1->MSR & CAN_MSR_INAK) != 0)
    {
        count++;
        if (count > CAN_INIT_TIMEOUT)
        {
            return 1;              /* quá giờ */
        }
    }
    return 0;
}

/* ===== Bài 11: bộ lọc 0 nhận mọi khung vào FIFO0 — chuyển từ bxcan.c (GĐ 4) ===== */
static void can_filter_accept_all(void)
{
    /* 1. Vào chế độ cấu hình bộ lọc */
    CAN1->FMR |= CAN_FMR_FINIT;

    /* 2. Bộ lọc 0: chế độ mask (FBM0 = 0) */
    CAN1->FM1R &= ~CAN_FM1R_FBM0;

    /* 3. Bộ lọc 0: thang 32 bit (FSC0 = 1) */
    CAN1->FS1R |= CAN_FS1R_FSC0;

    /* 4. Bộ lọc 0: đưa vào FIFO0 (FFA0 = 0) */
    CAN1->FFA1R &= ~CAN_FFA1R_FFA0;

    /* 5. ID = 0, mask = 0 -> không quan tâm bit nào -> nhận tất cả */
    CAN1->sFilterRegister[0].FR1 = 0;   /* ID   */
    CAN1->sFilterRegister[0].FR2 = 0;   /* mask */

    /* 6. Bật bộ lọc 0 */
    CAN1->FA1R |= CAN_FA1R_FACT0;

    /* 7. Thoát chế độ cấu hình bộ lọc (FINIT = 1 thì không nhận khung) */
    CAN1->FMR &= ~CAN_FMR_FINIT;
}

/* ===== Bài 12: đọc 1 khung từ FIFO0 — chuyển từ bxcan.c (GĐ 4), tên cũ can_receive ===== */
static uint8_t can_read_fifo0(uint16_t *id, uint8_t *data, uint8_t *dlc)
{
    uint32_t lo, hi;

    /* Bước 1: FIFO0 có khung chờ không? (FMP0 = 0 thì rỗng) */
    if ((CAN1->RF0R & CAN_RF0R_FMP0) == 0)
    {
        return 1;
    }

    /* Bước 2: lấy ID 11 bit từ RIR */
    *id = (uint16_t)((CAN1->sFIFOMailBox[0].RIR >> 21) & 0x7FFU);

    /* Bước 3: lấy DLC từ RDTR */
    *dlc = (uint8_t)(CAN1->sFIFOMailBox[0].RDTR & 0xFU);

    /* Bước 4: tách byte (little endian) */
    lo = CAN1->sFIFOMailBox[0].RDLR;
    hi = CAN1->sFIFOMailBox[0].RDHR;
    data[0] = (uint8_t)(lo & 0xFFU);
    data[1] = (uint8_t)((lo >> 8) & 0xFFU);
    data[2] = (uint8_t)((lo >> 16) & 0xFFU);
    data[3] = (uint8_t)((lo >> 24) & 0xFFU);
    data[4] = (uint8_t)(hi & 0xFFU);
    data[5] = (uint8_t)((hi >> 8) & 0xFFU);
    data[6] = (uint8_t)((hi >> 16) & 0xFFU);
    data[7] = (uint8_t)((hi >> 24) & 0xFFU);

    /* Bước 5: nhả ô đầu FIFO0 — làm SAU CÙNG, dùng "=" vì RF0R có bit rc_w1 */
    CAN1->RF0R = CAN_RF0R_RFOM0;

    return 0;
}

/* ===================== API (Can.h) ===================== */

Std_ReturnType Can_Init(uint32_t btr)
{
    /* ① Clock + chân: riêng từng chip */
    can_port_init();

    /* ② Vào chế độ init */
    if (can_enter_init() != 0U) { return ____; }   /* (a) */

    /* ③ MỚI: tự thoát bus-off (bit ABOM trong MCR) */
    CAN1->MCR ____ ____;                            /* (b) */

    /* ④ Bit timing do nơi gọi truyền vào */
    CAN1->BTR = btr;

    /* Bộ lọc KHÔNG đặt ở đây nữa: CanIf_Init gọi
       Can_SetRxFilter với danh sách ID của ECU */

    /* ⑤ Thoát init */
    if (can_exit_init() != 0U) { return ____; }     /* (a) */

    return ____;                                    /* (c) */
}

Std_ReturnType Can_SetRxFilter(const uint16_t *ids, uint8_t n)
{
    /* TẠM — bước 4 Thắng viết lọc theo danh sách */
    (void)ids;
    (void)n;
    can_filter_accept_all();
    return E_OK;
}

void Can_EnableRxIrq(void)
{
    /* bước 3 — Thắng viết */
}

Std_ReturnType Can_Write(uint16_t id, const uint8_t *data,
                         uint8_t dlc)
{
    uint32_t mb;   /* số mailbox trống: 0, 1 hoặc 2 */

    /* ① Cả 3 mailbox đều bận thì báo bận */
    if ((CAN1->TSR & (CAN_TSR_TME0 | CAN_TSR_TME1
                      | CAN_TSR_TME2)) == ____)     /* (d) */
    {
        return ____;                                /* (e) */
    }

    /* ② Hỏi phần cứng mailbox nào trống: trường CODE */
    mb = (CAN1->TSR & ____) >> ____;                /* (f) */

    /* ③ ID chuẩn 11 bit (chưa bật TXRQ) */
    CAN1->sTxMailBox[mb].TIR  = (uint32_t)(id & 0x7FFU) << 21;
    /* ④ DLC */
    CAN1->sTxMailBox[mb].TDTR = dlc & 0xFU;
    /* ⑤ 8 byte: chép 2 dòng TDLR/TDHR từ can_send,
          thay [0] bằng [mb] */
    /* ⑥ Bấm nút gửi — làm SAU CÙNG */
    CAN1->sTxMailBox[mb].TIR |= ____;               /* (g) */

    return ____;                                    /* (h) */
}

void Can_IsrRx(void)
{
    /* bước 3 — Thắng viết */
}
