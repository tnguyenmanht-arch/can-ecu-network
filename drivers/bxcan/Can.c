/*
 * Can.c — Module Can (tầng MCAL), API theo drivers/bxcan/Can.h. Thay bxcan.c (GĐ 4).
 * Dùng chung F103 và F407: chỉ chạm thanh ghi CAN1->...; phần riêng chip
 * (clock, chân, IRQn) ở drivers/mcu/<chip>/can_port_<chip>.c, chọn bằng include path.
 *
 * Trạng thái (GĐ 5): ĐỦ 5 hàm API. Phần lõi chạm thanh ghi chuyển từ bxcan.c (GĐ 4, Thắng viết,
 * giữ dấu ở tag gd4-bxcan); phần mới GĐ 5: ABOM, 3 mailbox, lọc theo danh sách ID, ngắt nhận.
 * bxcan.c / bxcan.h đã xoá 16/11 khi mọi test chuyển sang Can.c; code GĐ 4 ở tag gd4-bxcan.
 *
 * Luồng gọi (ai gọi hàm nào):
 *   Khởi động : main/StartupHook -> Can_Init -> CanIf_Init -> Can_SetRxFilter -> Can_EnableRxIrq
 *   Gửi       : CanIf_Transmit -> Can_Write                      (chạy trong task)
 *   Nhận      : ngắt CAN RX0 -> Can_IsrRx -> CanIf_RxIndication  (chạy trong ISR)
 * Can.c gọi XUỐNG thanh ghi, báo LÊN CanIf bằng callback CanIf_RxIndication.
 */
#include "can_port.h"
#include "Can.h"
#include "CanIf.h"

/* Số vòng chờ tối đa khi đợi phần cứng (vào/thoát init).
 * Cùng giá trị với bxcan.h cũ (GĐ 4, tag gd4-bxcan). */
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

/* Số bank lọc dành cho CAN1.
 * F103: có đúng 14 bank. F407: 28 bank chia cho CAN1/CAN2, mặc định CAN1 dùng bank 0..13
 * (trường CAN2SB trong FMR = 14 sau reset), nên dùng chung 14 cho cả hai chip. */
#define CAN_FILTER_BANKS     14U

/* Chế độ danh sách 16 bit: mỗi bank chứa 4 ID (FR1 thấp/cao, FR2 thấp/cao) */
#define CAN_IDS_PER_BANK     4U
#define CAN_MAX_RX_IDS       (CAN_FILTER_BANKS * CAN_IDS_PER_BANK)   /* = 56 ID */

/* FIFO0 có 3 ngăn: một lần ngắt đọc tối đa 3 khung */
#define CAN_FIFO0_DEPTH      3U

/* Khởi tạo bxCAN: clock + chân, vào init, bật ABOM, ghi BTR, thoát init.
 * KHÔNG đặt bộ lọc: chưa gọi Can_SetRxFilter thì không nhận khung nào. */
Std_ReturnType Can_Init(uint32_t btr)
{
    /* ① Clock + chân: riêng từng chip (can_port_<chip>.c) */
    can_port_init();

    /* ② Vào chế độ init: chỉ trong init mới ghi được MCR, BTR */
    if (can_enter_init() != 0U)
    {
        return E_NOT_OK;
    }

    /* ③ ABOM = 1: bị bus-off thì phần cứng tự quay lại sau khi thấy 128 lần
     *    chuỗi 11 bit lặn (~2,8 ms ở 500 kbit/s), không cần phần mềm can thiệp.
     *    Không bật thì một lần nhiễu nặng làm node im lặng vĩnh viễn (bài học Mốc 1). */
    CAN1->MCR |= CAN_MCR_ABOM;

    /* ④ Bit timing: giá trị do nơi gọi tính theo APB1 của chip (bit 30 = LBKM loopback) */
    CAN1->BTR = btr;

    /* ⑤ Thoát init: bxCAN chờ 11 bit lặn liên tiếp trên bus rồi mới tham gia */
    if (can_exit_init() != 0U)
    {
        return E_NOT_OK;
    }

    return E_OK;
}

/* Đặt bộ lọc phần cứng: chỉ nhận đúng các ID 11 bit trong ids[0..n-1], vào FIFO0.
 * Dùng chế độ DANH SÁCH (list) thang 16 bit: so khớp nguyên ID, không cần mặt nạ.
 * Ví dụ ECU3 nhận {0x080, 0x100, 0x500} -> 1 bank: [0x080, 0x100, 0x500, 0x500]. */
Std_ReturnType Can_SetRxFilter(const uint16_t *ids, uint8_t n)
{
    uint32_t bank;
    uint32_t nbanks;
    uint32_t slot;
    uint16_t v[CAN_IDS_PER_BANK];   /* 4 ô của một bank, đã đổi sang định dạng 16 bit */
    uint32_t k;

    /* Kiểm tham số: quá sức chứa của 14 bank, hoặc có ID mà con trỏ rỗng */
    if ((n > CAN_MAX_RX_IDS) || ((n > 0U) && (ids == (const uint16_t *)0)))
    {
        return E_NOT_OK;
    }

    /* 1. Vào chế độ cấu hình bộ lọc (trong lúc FINIT = 1, bxCAN không nhận khung) */
    CAN1->FMR |= CAN_FMR_FINIT;

    /* 2. Tắt hết 14 bank của CAN1, xoá cấu hình cũ (gọi lại hàm này không bị sót bank cũ) */
    CAN1->FA1R &= ~((1UL << CAN_FILTER_BANKS) - 1UL);

    /* 3. Số bank cần dùng = làm tròn lên n / 4 */
    nbanks = ((uint32_t)n + CAN_IDS_PER_BANK - 1U) / CAN_IDS_PER_BANK;

    for (bank = 0U; bank < nbanks; bank++)
    {
        /* 3a. Lấp 4 ô. Thiếu ID thì lặp lại ID cuối cùng của danh sách.
         *     KHÔNG để ô = 0, vì ô 0 nghĩa là "nhận ID 0x000" -> nhận nhầm khung lạ. */
        for (slot = 0U; slot < CAN_IDS_PER_BANK; slot++)
        {
            k = bank * CAN_IDS_PER_BANK + slot;
            if (k >= n)
            {
                k = (uint32_t)n - 1U;
            }
            /* Định dạng 16 bit: STID[10:0] ở bit 15:5, RTR bit 4 = 0 (khung dữ liệu),
             * IDE bit 3 = 0 (ID chuẩn), bit 2:0 = 0 -> chỉ cần dịch ID trái 5 bit */
            v[slot] = (uint16_t)((ids[k] & 0x7FFU) << 5);
        }

        /* 3b. Bank này: chế độ list (FBM = 1), thang 16 bit (FSC = 0), vào FIFO0 (FFA = 0) */
        CAN1->FM1R  |=  (1UL << bank);
        CAN1->FS1R  &= ~(1UL << bank);
        CAN1->FFA1R &= ~(1UL << bank);

        /* 3c. Ghi 4 ID: mỗi thanh ghi 32 bit chứa 2 ô 16 bit (ô thấp | ô cao << 16) */
        CAN1->sFilterRegister[bank].FR1 = (uint32_t)v[0] | ((uint32_t)v[1] << 16);
        CAN1->sFilterRegister[bank].FR2 = (uint32_t)v[2] | ((uint32_t)v[3] << 16);

        /* 3d. Bật bank */
        CAN1->FA1R |= (1UL << bank);
    }

    /* 4. Thoát chế độ cấu hình bộ lọc -> bắt đầu nhận theo danh sách mới.
     *    n = 0 thì không bank nào bật -> không nhận khung nào (đúng ý "không cần nhận gì"). */
    CAN1->FMR &= ~CAN_FMR_FINIT;

    return E_OK;
}

/* Bật ngắt nhận. Có 2 công tắc nối tiếp, phải bật cả hai:
 *   ① trong khối bxCAN: FMPIE0 -> báo khi FIFO0 có ít nhất 1 khung
 *   ② ở NVIC của CPU: cho phép IRQ đó tới được CPU (riêng chip, nằm trong can_port)
 * Gọi SAU Can_SetRxFilter: đặt bộ lọc xong mới bật chuông. */
void Can_EnableRxIrq(void)
{
    CAN1->IER |= CAN_IER_FMPIE0;   /* ① */
    can_port_enable_rx_irq();      /* ② */
}

/* Nạp 1 khung vào mailbox trống rồi yêu cầu gửi, KHÔNG chờ gửi xong.
 * bxCAN có 3 mailbox gửi; khi nhiều mailbox cùng chờ, chip ưu tiên ID nhỏ hơn (TXFP = 0).
 * Chỉ gọi từ MỘT ngữ cảnh (Task_10ms ở ECU1, vòng chính ở F103): hàm không chống gọi chồng. */
Std_ReturnType Can_Write(uint16_t id, const uint8_t *data, uint8_t dlc)
{
    uint32_t mb;        /* số mailbox trống: 0, 1 hoặc 2 */
    uint8_t  b[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
    uint8_t  i;

    /* Kiểm tham số: CAN cổ điển tối đa 8 byte */
    if ((dlc > 8U) || ((dlc > 0U) && (data == (const uint8_t *)0)))
    {
        return E_NOT_OK;
    }

    /* ① TME0..2 là 3 "đèn quầy trống". Cả 3 tắt -> bận, tầng trên thử lại chu kỳ sau */
    if ((CAN1->TSR & (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2)) == 0U)
    {
        return CAN_BUSY;
    }

    /* ② CODE (bit 25:24) là "bảng số": phần cứng chỉ sẵn mailbox trống tiếp theo.
     *    Dịch số 24 viết tay: header CMSIS cũ của F407 (đi kèm Trampoline) không có CAN_TSR_CODE_Pos */
    mb = (CAN1->TSR & CAN_TSR_CODE) >> 24U;

    /* Chỉ chép đúng dlc byte, phần còn lại = 0 (nơi gọi không cần mảng đủ 8 byte) */
    for (i = 0U; i < dlc; i++)
    {
        b[i] = data[i];
    }

    /* ③ ID chuẩn 11 bit ở bit 31:21; IDE = 0, RTR = 0; CHƯA bật TXRQ */
    CAN1->sTxMailBox[mb].TIR  = (uint32_t)(id & 0x7FFU) << 21;

    /* ④ DLC ở bit 3:0 */
    CAN1->sTxMailBox[mb].TDTR = (uint32_t)dlc & 0xFU;

    /* ⑤ Byte 0–3 vào TDLR, byte 4–7 vào TDHR (little endian, như GĐ 4) */
    CAN1->sTxMailBox[mb].TDLR = ((uint32_t)b[3] << 24) | ((uint32_t)b[2] << 16)
                              | ((uint32_t)b[1] << 8)  |  (uint32_t)b[0];
    CAN1->sTxMailBox[mb].TDHR = ((uint32_t)b[7] << 24) | ((uint32_t)b[6] << 16)
                              | ((uint32_t)b[5] << 8)  |  (uint32_t)b[4];

    /* ⑥ Bấm nút gửi — làm SAU CÙNG. TXRQ ở bit 0 cho cả 3 mailbox,
     *    CMSIS chỉ đặt tên theo mailbox 0 */
    CAN1->sTxMailBox[mb].TIR |= CAN_TI0R_TXRQ;

    return E_OK;
}

/* Gọi từ hàm ngắt CAN RX0 của ứng dụng (tên vector riêng chip/OS nên KHÔNG đặt ở đây):
 *   F407 (Trampoline): ISR(CanRxIsr) { Can_IsrRx(); }
 *   F103 (không OS)  : void USB_LP_CAN1_RX0_IRQHandler(void) { Can_IsrRx(); }
 * Đọc tối đa 3 khung (độ sâu FIFO) — "chờ phần cứng luôn có giới hạn". Còn sót khung thì
 * ngắt (theo mức, kêu chừng nào FIFO còn khung) sẽ vào lại ngay, không mất khung.
 * Trả về số khung đã đọc (0 = vào ngắt mà FIFO rỗng), để ứng dụng đếm. */
uint8_t Can_IsrRx(void)
{
    uint16_t id;
    uint8_t  dlc;
    uint8_t  data[8];
    uint8_t  count = 0U;

    while (count < CAN_FIFO0_DEPTH)
    {
        /* Đọc khung trên cùng vào biến cục bộ + nhả ngăn FIFO ngay; trả 1 nếu FIFO rỗng */
        if (can_read_fifo0(&id, data, &dlc) != 0U)
        {
            break;
        }

        /* Báo lên CanIf: Can.c không biết ID này của ai, CanIf tra bảng */
        CanIf_RxIndication(id, data, dlc);

        count++;
    }

    /* Đọc lại RF0R + DSB: lệnh ghi RFOM0 cuối cùng chắc chắn tới bxCAN trước khi rời hàm.
     * HẠN CHẾ ĐÃ BIẾT (ECU1, Trampoline, 08/12): mỗi khung vẫn vào ISR thừa 1 lần với FIFO rỗng
     * (thoát ngay ở lượt kiểm đầu). Nguyên nhân KHÔNG phải ghi trễ: Trampoline chạy thân ISR2 ở
     * thread mode không đặc quyền, SAU khi ngắt phần cứng đã thoát -> lúc thoát FIFO còn khung, đường
     * IRQ (theo mức) còn cao, NVIC đặt lại cờ chờ. Không xoá cờ ở đây được: ghi NVIC->ICPR từ thread
     * mode không đặc quyền gây BusFault -> HardFault (thử 08/12, bản e3b8b14 đã revert).
     * Hướng sửa sau demo: CanRxIsr thành ISR loại 1 + SchM_Com dùng SuspendAllInterrupts. */
    (void)CAN1->RF0R;
    __DSB();

    return count;
}
