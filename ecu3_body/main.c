/*
 * main.c — Firmware ECU3 Body (STM32F103 Yahboom, không OS). GĐ 6.
 *
 * Mỗi 10 ms (vòng while + SysTick), đúng thứ tự Task_10ms của thiết kế:
 *   1. COM     : Com_MainFunctionRx — kiểm timeout Pedal / VehSpeed (100 ms)
 *   2. RTE     : Rte_Read_Brake / VehicleSpeed / LockReq / LockCmdCounter
 *   3. IoHwAb  : đọc 6 chân công tắc (PB12..PB15, PA8, PA7)
 *   4. SWC     : SwcBody_Step — chống dội, nháy xi-nhan, đèn phanh, khoá cửa trung tâm
 *   5. IoHwAb  : ghi 4 LED (PB0, PB1, PB10, PB11)
 *   6. RTE     : Rte_Write_* -> Com_SendSignal (chỉ ghi bộ đệm)
 *   7. COM     : Com_MainFunctionTx — 0x300 BodyStatus, 0x310 LockStatus: mỗi 100 ms
 *                và ngay khi đổi (cách nhau tối thiểu 20 ms)
 * Nhận: ngắt CAN RX0 -> Can_IsrRx -> CanIf_RxIndication (lọc 0x080, 0x100, 0x500) -> Com_RxIndication.
 *
 * Bảng chân: docs/hardware-pinmap.md mục 1.3 (PB10 = đèn PHANH theo Pedal.Brake).
 * Đọc trạng thái bằng ST-Link HOTPLUG: struct g_ecu3 (xem README.md).
 */
#include "stm32f1xx.h"
#include "clock_f103.h"
#include "Can.h"
#include "CanIf.h"
#include "Com.h"
#include "Rte_ECU3_Body.h"
#include "SwcBody.h"

#define APP_PERIOD_MS   10U
#define CAN_BTR_500K    0x00050008U    /* APB1 36 MHz, 500 kbit/s, chế độ thường */
#define ECU3_MAGIC      0x424F4459UL   /* "BODY" */

/* Bit lỗi trong g_ecu3.err */
#define ERR_CLOCK       (1UL << 0)
#define ERR_CAN_INIT    (1UL << 1)
#define ERR_CANIF_INIT  (1UL << 2)

typedef struct
{
    uint32_t magic;      /* +0x00  0x424F4459 */
    uint32_t tick_ms;    /* +0x04  tăng 1000/s */
    uint32_t err;        /* +0x08  bit lỗi khởi động, 0 = OK */
    uint32_t pins;       /* +0x0C  6 bit công tắc thô (BODY_IN_*) */
    uint32_t leds;       /* +0x10  4 bit LED (BODY_LED_*) */
    uint32_t body;       /* +0x14  byte0 DoorFL, byte1 TurnLeft, byte2 TurnRight, byte3 Headlight */
    uint32_t lock;       /* +0x18  byte0 LockState, byte1 LockSource, byte2 Echo, byte3 Result */
    uint32_t brake;      /* +0x1C  byte0 Brake nhận được, byte1 mã Rte_Read (0 OK, 2 mất khung) */
    uint32_t speed;      /* +0x20  bit 15:0 VehicleSpeed thô, bit 23:16 mã Rte_Read (0 OK, 1 SNA, 2 mất) */
    uint32_t lockcmd;    /* +0x24  byte0 LockReq, byte1 mã, byte2 LockCmdCounter, byte3 mã */
    uint32_t rx_isr;     /* +0x28  số lần vào ngắt nhận CAN */
    uint32_t tx_busy;    /* +0x2C  CanIf: 3 mailbox bận */
    uint32_t rx_unknown; /* +0x30  CanIf: ID lạ (phải 0) */
    uint32_t esr;        /* +0x34  CAN1->ESR: TEC bit 23:16, REC bit 31:24, LEC bit 6:4, BOFF bit 2 */
    uint32_t overrun;    /* +0x38  vòng 10 ms bị trễ */
} Ecu3DebugType;

volatile Ecu3DebugType g_ecu3;

void SysTick_Handler(void) { g_ecu3.tick_ms++; }

/* Ngắt CAN RX0 của F103 (dùng chung vector với USB, ECU3 không dùng USB) */
void USB_LP_CAN1_RX0_IRQHandler(void)
{
    g_ecu3.rx_isr++;
    Can_IsrRx();
}

/* ===== IoHwAb (giống tests/target/ecu3_io_check, đã kiểm 23/11) ===== */
static void io_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

    /* LED tắt TRƯỚC khi chuyển sang output */
    GPIOB->BRR = (1UL << 0) | (1UL << 1) | (1UL << 10) | (1UL << 11);
    /* 0010 = output push-pull 2 MHz; 1000 = input pull-up (ODR = 1) */
    GPIOB->CRL = (GPIOB->CRL & ~0x000000FFUL) | (0x2UL << 0) | (0x2UL << 4);           /* PB0, PB1 */
    GPIOB->CRH = (GPIOB->CRH & ~0xFFFFFF00UL)
               | (0x2UL << 8) | (0x2UL << 12)                                           /* PB10, PB11 */
               | (0x8UL << 16) | (0x8UL << 20) | (0x8UL << 24) | (0x8UL << 28);         /* PB12..PB15 */
    GPIOB->BSRR = (1UL << 12) | (1UL << 13) | (1UL << 14) | (1UL << 15);
    /* CRH của GPIOB chỉ ghi từ bit 8 trở lên: PB8/PB9 (CAN) do can_port_init cấu hình, không bị đè */

    GPIOA->CRL = (GPIOA->CRL & ~0xF0000000UL) | (0x8UL << 28);                          /* PA7 */
    GPIOA->CRH = (GPIOA->CRH & ~0x0000000FUL) | (0x8UL << 0);                           /* PA8 */
    GPIOA->BSRR = (1UL << 7) | (1UL << 8);
}

static uint8_t io_read_switches(void)
{
    uint32_t b = ~GPIOB->IDR;
    uint32_t a = ~GPIOA->IDR;
    uint8_t  v = 0U;

    if (b & (1UL << 12)) { v |= BODY_IN_SW3_A; }
    if (b & (1UL << 13)) { v |= BODY_IN_SW3_B; }
    if (b & (1UL << 14)) { v |= BODY_IN_DOOR; }
    if (b & (1UL << 15)) { v |= BODY_IN_SW5_A; }
    if (a & (1UL << 8))  { v |= BODY_IN_SW5_B; }
    if (a & (1UL << 7))  { v |= BODY_IN_LOCKBTN; }
    return v;
}

static void io_write_leds(uint8_t m)
{
    uint32_t on = 0U, off = 0U;

    if (m & BODY_LED_TURN_L) { on |= (1UL << 0);  } else { off |= (1UL << 0);  }
    if (m & BODY_LED_TURN_R) { on |= (1UL << 1);  } else { off |= (1UL << 1);  }
    if (m & BODY_LED_BRAKE)  { on |= (1UL << 10); } else { off |= (1UL << 10); }
    if (m & BODY_LED_LOCK)   { on |= (1UL << 11); } else { off |= (1UL << 11); }
    GPIOB->BSRR = on | (off << 16);
}

int main(void)
{
    SwcBody_InType  in;
    SwcBody_OutType out;
    CanIf_StatsType st;
    uint32_t t_last;

    g_ecu3.magic = ECU3_MAGIC;

    if (clock_init() != CLOCK_OK) { g_ecu3.err |= ERR_CLOCK; }
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);

    io_init();

    /* Khởi động đúng thứ tự thiết kế: Can -> CanIf (đặt lọc) -> COM -> SWC -> bật ngắt nhận */
    if (Can_Init(CAN_BTR_500K) != E_OK) { g_ecu3.err |= ERR_CAN_INIT; }
    CanIf_Init();
    CanIf_GetStats(&st);
    if (st.initError != 0U) { g_ecu3.err |= ERR_CANIF_INIT; }
    Com_Init();
    SwcBody_Init();
    Can_EnableRxIrq();

    t_last = g_ecu3.tick_ms;
    while (1)
    {
        while ((g_ecu3.tick_ms - t_last) < APP_PERIOD_MS) { }
        t_last += APP_PERIOD_MS;
        if ((g_ecu3.tick_ms - t_last) >= APP_PERIOD_MS) { g_ecu3.overrun++; }

        /* 1–2. Nhận: timeout rồi đọc tín hiệu */
        Com_MainFunctionRx();
        in.brakeSt = Rte_Read_Brake(&in.brake);
        in.speedSt = Rte_Read_VehicleSpeed(&in.speed);
        in.reqSt   = Rte_Read_LockReq(&in.req);
        in.cntSt   = Rte_Read_LockCmdCounter(&in.cnt);

        /* 3–5. Công tắc -> SWC -> LED */
        in.pinsLow = io_read_switches();
        SwcBody_Step(&in, &out);
        io_write_leds(out.leds);

        /* 6–7. Gửi */
        (void)Rte_Write_DoorFL((int32_t)out.doorFL);
        (void)Rte_Write_DoorFR(0);
        (void)Rte_Write_DoorRL(0);
        (void)Rte_Write_DoorRR(0);
        (void)Rte_Write_TurnLeft((int32_t)out.turnLeft);
        (void)Rte_Write_TurnRight((int32_t)out.turnRight);
        (void)Rte_Write_Headlight((int32_t)out.headlight);
        (void)Rte_Write_LockState((int32_t)out.lockState);
        (void)Rte_Write_LockSource((int32_t)out.lockSource);
        (void)Rte_Write_LockCmdCounterEcho((int32_t)out.echo);
        (void)Rte_Write_LockCmdResult((int32_t)out.result);
        Com_MainFunctionTx();

        /* Chép trạng thái ra RAM để đọc HOTPLUG */
        CanIf_GetStats(&st);
        g_ecu3.pins    = in.pinsLow;
        g_ecu3.leds    = out.leds;
        g_ecu3.body    = (uint32_t)out.doorFL | ((uint32_t)out.turnLeft << 8)
                       | ((uint32_t)out.turnRight << 16) | ((uint32_t)out.headlight << 24);
        g_ecu3.lock    = (uint32_t)out.lockState | ((uint32_t)out.lockSource << 8)
                       | ((uint32_t)out.echo << 16) | ((uint32_t)out.result << 24);
        g_ecu3.brake   = ((uint32_t)in.brake & 0xFFU) | ((uint32_t)in.brakeSt << 8);
        g_ecu3.speed   = ((uint32_t)in.speed & 0xFFFFU) | ((uint32_t)in.speedSt << 16);
        g_ecu3.lockcmd = ((uint32_t)in.req & 0xFFU) | ((uint32_t)in.reqSt << 8)
                       | (((uint32_t)in.cnt & 0xFFU) << 16) | ((uint32_t)in.cntSt << 24);
        g_ecu3.tx_busy    = st.txBusy;
        g_ecu3.rx_unknown = st.rxUnknownId;
        g_ecu3.esr        = CAN1->ESR;
    }
}
