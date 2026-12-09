/*
 * main.c — Firmware ECU1 VCU (Hiwonder V1.2, STM32F407, Trampoline OSEK). Bước E3.
 * Đặc tả: docs/ecu1-vcu-spec.md (mục 4: bảng task). Cấu hình OS: ecu1_vcu.oil.
 *
 *   main          : GPIO -> Can_Init -> CanIf_Init (bộ lọc 0x080, 0x300) -> Com_Init -> SwcVcu_Init
 *                   -> StartOS. KHÔNG bật ngắt CAN ở đây (HardFault 16/11, xem bus2_f407_rx).
 *   StartupHook   : Can_EnableRxIrq (OS đã khởi tạo xong, task chưa chạy).
 *   ISR2 CanRxIsr : Can_IsrRx -> CanIf_RxIndication -> Com_RxIndication (chép 8 byte). KHÔNG float.
 *   Task_10ms     : ①–⑦ theo bảng task (ưu tiên 2, USEFLOAT). Duy nhất task này gửi khung.
 *   Task_Heartbeat: đảo LED PE10 mỗi 500 ms (V-15).
 *
 * Chân (docs/hardware-pinmap.md mục 2, CLAUDE.md mục 6):
 *   PD3 vào  khoá điện, kéo lên 10 kΩ trên board, 0 = ON       PE1 vào  K1, kéo lên 10 kΩ, 0 = nhấn
 *   PA8 ra   buzzer, 1 = kêu                                   PE2 ra   LED cảnh báo rời, 1 = sáng
 *   PE10 ra  LED trên board, 0 = sáng
 * Clock 168 MHz do startup của Trampoline cấu hình (HSE 16 MHz, đã vá); main chỉ bật clock GPIO.
 * Target Trampoline dùng CMSIS cũ: BSRRL = đặt lên 1, BSRRH = xoá về 0.
 *
 * Đọc trạng thái bằng ST-Link HOTPLUG: struct g_ecu1 (địa chỉ lấy trong ecu1_vcu.map).
 *
 * Đo thời gian cho test E6 / E8 (09/12/2026, docs/ket-qua-kiem-thu.md, module meas/AppMeas):
 *   TIM2 chạy tự do 1 MHz, 32 bit (84 MHz / 84), không bật ngắt. Dùng TIM2 thay DWT vì DWT nằm
 *   ở vùng PPB, đọc từ task/ISR2 không đặc quyền sẽ BusFault (như NVIC->ICPR ngày 08/12).
 *   TIM2 không dùng ở đâu khác: OS dùng SysTick, OIL chỉ có nguồn ngắt CAN1_RX0.
 *   - E6: hàm bọc __wrap_CanIf_RxIndication (linker --wrap, chỉ build ECU1; BSW dùng chung không đổi)
 *     ghi mốc khi nhận 0x080 / 0x300; Task_10ms ghi mẫu lúc PedalLost / BodyLost lên 0 -> 1.
 *   - E8: thời gian chạy lâu nhất / cộng dồn của Task_10ms và CanRxIsr.
 */
#include "tpl_os.h"
#include "stm32f4xx.h"
#include "Can.h"
#include "CanIf.h"
#include "Com.h"
#include "Rte_ECU1_VCU.h"
#include "SwcVcu.h"
#include "AppMeas.h"

#define PIN_IGN       (3U)     /* PD3 */
#define PIN_K1        (1U)     /* PE1 */
#define PIN_BUZZER    (8U)     /* PA8 */
#define PIN_LED_WARN  (2U)     /* PE2 */
#define PIN_LED_HB    (10U)    /* PE10 */

#define CAN_BTR_F407_500K  (0x001A0005U)  /* APB1 42 MHz: chia 6, 1 + 11 + 2 tq -> 500 kbit/s, mẫu 85,7 % */
#define ECU1_MAGIC         (0x31554356UL) /* "VCU1" */

/* TIM2: clock timer APB1 = 2 × 42 MHz = 84 MHz (APB1 chia 4 nên timer nhân 2) -> chia 84 = 1 MHz */
#define TIM2_PSC_1MHZ      (84U - 1U)
#define MEAS_NOW_US()      (TIM2->CNT)

/* Khung đo E6 và độ dài tối thiểu CanIf chấp nhận (DBC: cả hai DLC 8; CanIf bỏ khung ngắn hơn) */
#define MEAS_ID_PEDAL      (0x080U)
#define MEAS_ID_BODY       (0x300U)
#define MEAS_MIN_DLC       (8U)

/* Bit lỗi khởi động trong g_ecu1.err */
#define ERR_CAN_INIT    (1UL << 0)
#define ERR_CANIF_INIT  (1UL << 1)

typedef struct
{
    uint32_t magic;       /* +0x00  0x31554356 */
    uint32_t loops;       /* +0x04  số lượt Task_10ms (+100/s) */
    uint32_t err;         /* +0x08  ERR_*, 0 = OK */
    uint32_t isr;         /* +0x0C  số lần CanRxIsr chạy */
    uint32_t heartbeat;   /* +0x10  số lần Task_Heartbeat chạy (+2/s) */
    uint32_t pins;        /* +0x14  pinsLow thô: bit 0 PD3 thấp, bit 1 PE1 thấp */
    int32_t  accel;       /* +0x18  AccelPedal_pct thô nhận được */
    int32_t  gear;        /* +0x1C  Gear thô nhận được */
    int32_t  speed;       /* +0x20  VehicleSpeed thô đang gửi (× 0,01 km/h) */
    int32_t  rpm;         /* +0x24  MotorRpm đang gửi */
    int32_t  gearActual;  /* +0x28  GearActual đang gửi */
    uint32_t status;      /* +0x2C  bit 0 Ign, 1 Ready, 2 PedalLost, 3 BodyLost, 8..10 DoorWarnLevel,
                                    16 buzzer, 17 LED PE2, 18 LowBattWarn */
    int32_t  soc;         /* +0x30  Soc_pct thô (× 0,5 %) */
    int32_t  battVoltage; /* +0x34  BattVoltage thô (× 0,1 V) */
    uint32_t txBusy;      /* +0x38  CanIf: lần Can_Write gặp 3 mailbox bận */
    uint32_t rxUnknownId; /* +0x3C  CanIf: khung ID lạ (bộ lọc đúng thì luôn 0) */
    uint32_t esr;         /* +0x40  CAN1->ESR: REC [31:24], TEC [23:16], LEC [6:4], BOFF bit 2 */
    uint32_t rxFrames;    /* +0x44  số khung Can_IsrRx đọc được (so với isr: bằng nhau = không vào thừa) */
    uint32_t isrEmpty;    /* +0x48  số lần vào CanRxIsr mà FIFO rỗng (vào thừa) */
    /* ---- Đo thời gian E6 / E8 (µs, TIM2 1 MHz) ---- */
    uint32_t tim2Us;          /* +0x4C  TIM2->CNT cuối Task_10ms: tăng ~10000 mỗi lượt = TIM2 đúng 1 MHz */
    uint32_t task10MaxUs;     /* +0x50  Task_10ms: lâu nhất (gồm cả lúc bị ISR cắt ngang) */
    uint32_t task10SumUs;     /* +0x54  Task_10ms: cộng dồn -> tải CPU = Δsum / Δthời gian */
    uint32_t task10Count;     /* +0x58  Task_10ms: số lần đã đo */
    uint32_t isrMaxUs;        /* +0x5C  CanRxIsr: lâu nhất */
    uint32_t isrSumUs;        /* +0x60  CanRxIsr: cộng dồn */
    uint32_t isrCount;        /* +0x64  CanRxIsr: số lần đã đo */
    uint32_t pedalLostCount;  /* +0x68  số lần PedalLost lên 0 -> 1 đã ghi (mẫu k ở ô k % 20) */
    uint32_t bodyLostCount;   /* +0x6C  số lần BodyLost lên 0 -> 1 đã ghi */
    uint32_t pedalLostUs[APP_MEAS_LOSS_SAMPLES]; /* +0x70  khung 0x080 cuối -> cờ PedalLost (µs) */
    uint32_t bodyLostUs[APP_MEAS_LOSS_SAMPLES];  /* +0xC0  khung 0x300 cuối -> cờ BodyLost (µs) */
} Ecu1DebugType;                                 /* 0x110 byte */

volatile Ecu1DebugType g_ecu1;

/* Trạng thái đo (AppMeas). ISR chỉ ghi lastRxUs / rxSeen của s_lossPedal, s_lossBody và s_runIsr;
 * Task_10ms ghi phần còn lại. Mỗi biến 32 bit đọc/ghi trong 1 lệnh nên không cần khoá ngắt. */
static AppMeas_LossType s_lossPedal;
static AppMeas_LossType s_lossBody;
static AppMeas_RunType  s_runTask10;
static AppMeas_RunType  s_runIsr;

/* Hàm thật trong bsw/canif/CanIf.c. Linker (--wrap=CanIf_RxIndication, ecu1_vcu.oil) đổi lời gọi
 * của Can.c sang __wrap_CanIf_RxIndication bên dưới; hàm bọc gọi lại hàm thật bằng tên __real_. */
void __real_CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc);
void __wrap_CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc);

DeclareTask(Task_10ms);
DeclareTask(Task_Heartbeat);

FUNC(int, OS_APPL_CODE) main(void)
{
    CanIf_StatsType st;

    g_ecu1.magic = ECU1_MAGIC;

    /* 1. Clock GPIOA (bit 0), GPIOD (bit 3), GPIOE (bit 4). CAN1 do Can_Init bật. */
    RCC->AHB1ENR |= (1U << 0) | (1U << 3) | (1U << 4);

    /* 2. Mức an toàn TRƯỚC khi chuyển sang output: buzzer im, LED cảnh báo tắt, LED nhịp tim tắt */
    GPIOA->BSRRH = (1U << PIN_BUZZER);
    GPIOE->BSRRH = (1U << PIN_LED_WARN);
    GPIOE->BSRRL = (1U << PIN_LED_HB);

    /* 3. MODER: 00 vào, 01 ra. PD3, PE1 đã có trở kéo lên trên board -> vào, không kéo trong chip */
    GPIOD->MODER &= ~(3U << (PIN_IGN * 2U));
    GPIOD->PUPDR &= ~(3U << (PIN_IGN * 2U));
    GPIOE->MODER &= ~((3U << (PIN_K1 * 2U)) | (3U << (PIN_LED_WARN * 2U)) | (3U << (PIN_LED_HB * 2U)));
    GPIOE->PUPDR &= ~(3U << (PIN_K1 * 2U));
    GPIOE->MODER |=  (1U << (PIN_LED_WARN * 2U)) | (1U << (PIN_LED_HB * 2U));
    GPIOA->MODER &= ~(3U << (PIN_BUZZER * 2U));
    GPIOA->MODER |=  (1U << (PIN_BUZZER * 2U));

    /* 4. Cho phép đọc RAM qua SWD HOTPLUG khi Idle ngủ bằng wfe */
    DBGMCU->CR |= DBGMCU_CR_DBG_SLEEP;

    /* 4b. TIM2 đếm tự do 1 MHz, 32 bit, không ngắt (đo E6 / E8). Ghi PSC rồi tạo sự kiện cập nhật (UG)
     *     để PSC có hiệu lực ngay, sau đó mới chạy. Làm ở đây vì main còn chạy đặc quyền. */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->CR1 = 0U;
    TIM2->PSC = TIM2_PSC_1MHZ;
    TIM2->ARR = 0xFFFFFFFFU;
    TIM2->CNT = 0U;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_CEN;
    AppMeas_LossInit(&s_lossPedal);
    AppMeas_LossInit(&s_lossBody);
    AppMeas_RunInit(&s_runTask10);
    AppMeas_RunInit(&s_runIsr);

    /* 5. Ngăn xếp CAN theo thứ tự thiết kế. Ngắt nhận bật ở StartupHook. */
    if (Can_Init(CAN_BTR_F407_500K) != E_OK) { g_ecu1.err |= ERR_CAN_INIT; }
    CanIf_Init();                                   /* bộ lọc: 0x080, 0x300 (CanIf_Cfg.c) */
    CanIf_GetStats(&st);
    if (st.initError != 0U) { g_ecu1.err |= ERR_CANIF_INIT; }
    Com_Init();                                     /* PDU nhận: coi là mất cho tới khung đầu tiên */
    SwcVcu_Init();

    StartOS(OSDEFAULTAPPMODE);                      /* không bao giờ trả về */
    return 0;
}

/* StartupHook: OS gọi bên trong StartOS, sau khi kernel khởi tạo, trước task đầu tiên.
 * Chỗ duy nhất an toàn để bật ngắt ISR loại 2 (OIL: STARTUPHOOK = TRUE). */
FUNC(void, OS_CODE) StartupHook(void)
{
    if ((g_ecu1.err & ERR_CAN_INIT) == 0U)
    {
        Can_EnableRxIrq();                          /* FMPIE0 + NVIC IRQ 20 (CAN1_RX0) */
    }
}

#define APP_Task_Task_10ms_START_SEC_CODE
#include "tpl_memmap.h"

/* Task_10ms (Alarm_10ms, ưu tiên 2, USEFLOAT): đúng thứ tự ①–⑦ của bảng task */
TASK(Task_10ms)
{
    SwcVcu_InType  in;
    SwcVcu_OutType out;
    CanIf_StatsType st;
    int32_t d;
    Std_ReturnType r;
    uint32_t i;
    uint32_t tStart = MEAS_NOW_US();                /* E8: mốc đầu task */
    uint32_t tNow;

    /* ① Đọc PD3, K1 (thô; SwcVcu chống dội 5 lần đọc) */
    in.pinsLow = 0U;
    if ((GPIOD->IDR & (1U << PIN_IGN)) == 0U) { in.pinsLow |= VCU_IN_IGN; }
    if ((GPIOE->IDR & (1U << PIN_K1))  == 0U) { in.pinsLow |= VCU_IN_K1; }

    /* ② COM nhận: chép bộ đệm ISR, kiểm timeout Pedal 100 ms, BodyStatus 500 ms; rồi đọc qua RTE */
    Com_MainFunctionRx();
    in.accelSt = Rte_Read_AccelPedal_pct(&in.accel);
    in.brakeSt = Rte_Read_Brake(&in.brake);
    in.gearSt  = Rte_Read_Gear(&in.gear);
    /* 4 cửa cùng một PDU: cùng mất hoặc cùng còn -> lấy mã trả về của DoorFL */
    in.doors   = 0U;
    in.bodySt  = Rte_Read_DoorFL(&d);  if (d != 0) { in.doors |= VCU_DOOR_FL; }
    r = Rte_Read_DoorFR(&d);           if (r == RTE_E_OK && d != 0) { in.doors |= VCU_DOOR_FR; }
    r = Rte_Read_DoorRL(&d);           if (r == RTE_E_OK && d != 0) { in.doors |= VCU_DOOR_RL; }
    r = Rte_Read_DoorRR(&d);           if (r == RTE_E_OK && d != 0) { in.doors |= VCU_DOOR_RR; }

    /* ③ khoá điện / READY  ④ số -> tốc độ -> vòng quay -> pin  ⑤ cảnh báo cửa (Bảng A) */
    SwcVcu_Step(&in, &out);

    /* E6: cờ mất vừa lên 0 -> 1 thì ghi mẫu = bây giờ − khung cuối của node đó */
    tNow = MEAS_NOW_US();
    AppMeas_LossOnFlag(&s_lossPedal, out.pedalLost, tNow);
    AppMeas_LossOnFlag(&s_lossBody,  out.bodyLost,  tNow);

    /* ⑤ Ra chân: buzzer PA8, LED PE2 */
    if (out.buzzer != 0U)  { GPIOA->BSRRL = (1U << PIN_BUZZER); }   else { GPIOA->BSRRH = (1U << PIN_BUZZER); }
    if (out.ledWarn != 0U) { GPIOE->BSRRL = (1U << PIN_LED_WARN); } else { GPIOE->BSRRH = (1U << PIN_LED_WARN); }

    /* ⑥ SWC ghi tín hiệu qua RTE (chỉ ghi bộ đệm COM) */
    (void)Rte_Write_VehicleSpeed(out.vehicleSpeed);
    (void)Rte_Write_MotorRpm(out.motorRpm);
    (void)Rte_Write_GearActual(out.gearActual);
    (void)Rte_Write_IgnitionOn((int32_t)out.ignitionOn);
    (void)Rte_Write_ReadyState((int32_t)out.readyState);
    (void)Rte_Write_PedalLost((int32_t)out.pedalLost);
    (void)Rte_Write_BodyLost((int32_t)out.bodyLost);
    (void)Rte_Write_DoorWarnLevel((int32_t)out.doorWarnLevel);
    (void)Rte_Write_Soc_pct(out.soc);
    (void)Rte_Write_BattVoltage(out.battVoltage);
    (void)Rte_Write_LowBattWarn((int32_t)out.lowBattWarn);

    /* ⑦ COM gửi PDU tới hạn: 0x100 mỗi 2 lượt, 0x110 mỗi 10 lượt, 0x400 mỗi 50 lượt */
    Com_MainFunctionTx();

    /* Chép trạng thái ra RAM để đọc HOTPLUG (thanh ghi ngoại vi đọc lúc CPU ngủ ra rác) */
    CanIf_GetStats(&st);
    g_ecu1.pins        = in.pinsLow;
    g_ecu1.accel       = in.accel;
    g_ecu1.gear        = in.gear;
    g_ecu1.speed       = out.vehicleSpeed;
    g_ecu1.rpm         = out.motorRpm;
    g_ecu1.gearActual  = out.gearActual;
    g_ecu1.status      = (uint32_t)out.ignitionOn | ((uint32_t)out.readyState << 1)
                       | ((uint32_t)out.pedalLost << 2) | ((uint32_t)out.bodyLost << 3)
                       | ((uint32_t)out.doorWarnLevel << 8)
                       | ((uint32_t)out.buzzer << 16) | ((uint32_t)out.ledWarn << 17)
                       | ((uint32_t)out.lowBattWarn << 18);
    g_ecu1.soc         = out.soc;
    g_ecu1.battVoltage = out.battVoltage;
    g_ecu1.txBusy      = st.txBusy;
    g_ecu1.rxUnknownId = st.rxUnknownId;
    g_ecu1.esr         = CAN1->ESR;
    g_ecu1.loops++;

    /* E6: chép mẫu ra g_ecu1 chỉ khi có mẫu mới (đỡ tốn thời gian task) */
    if (g_ecu1.pedalLostCount != s_lossPedal.count)
    {
        for (i = 0U; i < APP_MEAS_LOSS_SAMPLES; i++) { g_ecu1.pedalLostUs[i] = s_lossPedal.samplesUs[i]; }
        g_ecu1.pedalLostCount = s_lossPedal.count;
    }
    if (g_ecu1.bodyLostCount != s_lossBody.count)
    {
        for (i = 0U; i < APP_MEAS_LOSS_SAMPLES; i++) { g_ecu1.bodyLostUs[i] = s_lossBody.samplesUs[i]; }
        g_ecu1.bodyLostCount = s_lossBody.count;
    }

    /* E8: g_ecu1 hiện số đo tới lượt TRƯỚC; lượt này kết thúc ngay sau dòng cuối */
    g_ecu1.task10MaxUs = s_runTask10.maxUs;
    g_ecu1.task10SumUs = s_runTask10.sumUs;
    g_ecu1.task10Count = s_runTask10.count;
    tNow = MEAS_NOW_US();
    g_ecu1.tim2Us = tNow;
    AppMeas_RunEnd(&s_runTask10, tStart, tNow);

    TerminateTask();
}

#define APP_Task_Task_10ms_STOP_SEC_CODE
#include "tpl_memmap.h"

#define APP_Task_Task_Heartbeat_START_SEC_CODE
#include "tpl_memmap.h"

/* Task_Heartbeat (Alarm_Heartbeat 500 ms, ưu tiên 1): đảo LED PE10. LED đứng yên = OS treo (V-15) */
TASK(Task_Heartbeat)
{
    if ((GPIOE->ODR & (1U << PIN_LED_HB)) != 0U)
    {
        GPIOE->BSRRH = (1U << PIN_LED_HB);          /* -> 0: sáng */
    }
    else
    {
        GPIOE->BSRRL = (1U << PIN_LED_HB);          /* -> 1: tắt */
    }
    g_ecu1.heartbeat++;
    TerminateTask();
}

#define APP_Task_Task_Heartbeat_STOP_SEC_CODE
#include "tpl_memmap.h"

#define APP_ISR_CanRxIsr_START_SEC_CODE
#include "tpl_memmap.h"

/* ISR loại 2 CanRxIsr (CAN1_RX0): đọc hết FIFO0, nhả FIFO, chép 8 byte qua CanIf vào COM.
 * KHÔNG float (ISR không lưu ngữ cảnh FPU), không bóc tách tín hiệu. */
ISR(CanRxIsr)
{
    uint32_t tStart = MEAS_NOW_US();                /* E8: mốc đầu ISR */
    uint8_t n = Can_IsrRx();
    g_ecu1.isr++;
    g_ecu1.rxFrames += n;
    if (n == 0U) { g_ecu1.isrEmpty++; }
    AppMeas_RunEnd(&s_runIsr, tStart, MEAS_NOW_US());
    g_ecu1.isrMaxUs = s_runIsr.maxUs;
    g_ecu1.isrSumUs = s_runIsr.sumUs;
    g_ecu1.isrCount = s_runIsr.count;
}

/* Hàm bọc CanIf_RxIndication (E6). Can_IsrRx gọi hàm này cho MỖI khung, trong ISR.
 * Ghi mốc cho 0x080 / 0x300 đủ 8 byte (khung ngắn hơn bị CanIf bỏ, COM không nhận -> không tính),
 * rồi chuyển nguyên khung cho CanIf thật. Không float. */
void __wrap_CanIf_RxIndication(uint16_t canId, const uint8_t *data, uint8_t dlc)
{
    if (dlc >= MEAS_MIN_DLC)
    {
        if (canId == MEAS_ID_PEDAL)     { AppMeas_LossOnRx(&s_lossPedal, MEAS_NOW_US()); }
        else if (canId == MEAS_ID_BODY) { AppMeas_LossOnRx(&s_lossBody,  MEAS_NOW_US()); }
        else                            { /* ID khác: CanIf tự xử lý */ }
    }
    __real_CanIf_RxIndication(canId, data, dlc);
}

#define APP_ISR_CanRxIsr_STOP_SEC_CODE
#include "tpl_memmap.h"
