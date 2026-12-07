/*
 * SwcBody.h — SWC thân xe của ECU3: công tắc, đèn, khoá cửa trung tâm.
 * C thuần: KHÔNG chạm thanh ghi, KHÔNG gọi COM -> unit test trên PC (tests/host/swc_body).
 *
 * Luồng ở ECU3 (vòng 10 ms trong main):
 *   Com_MainFunctionRx (timeout) -> Rte_Read_Brake / VehicleSpeed / LockReq / LockCmdCounter
 *   + đọc 6 chân công tắc
 *   -> SwcBody_Step
 *   -> 4 LED + Rte_Write_* (BodyStatus 0x300, LockStatus 0x310) -> Com_MainFunctionTx
 *
 * Quy tắc và nguồn của từng con số: xem SwcBody.c.
 */
#ifndef SWC_BODY_H
#define SWC_BODY_H

#include <stdint.h>
#include "Rte_Types.h"

#define SWC_BODY_PERIOD_MS   10U

/* Đảo chiều công tắc gạt. Cần gạt xoay quanh trục giữa nên gạt sang trái thì tiếp điểm PHẢI đóng;
 * chiều thực tế còn tuỳ công tắc hàn quay hướng nào. Lắp PCB xong gạt thử, ngược thì đổi 0 <-> 1
 * (hoặc build với -DSWC_BODY_TURN_SWAP=1), không phải hàn lại.
 * Breadboard 23/11 và PCB 07/12 (tests/target/ecu3_io_check): SW3 ngược quy ước mặt trước. Xoay công tắc 180°
 * không đổi được chiều (do đòn bẩy), trên PCB công tắc hàn thẳng nên không đảo dây J10 được -> bật cờ = 1.
 * Bọc #ifndef: unit test truyền -DSWC_BODY_TURN_SWAP=0U / 1U để kiểm cả hai giá trị. */
#ifndef SWC_BODY_TURN_SWAP
#define SWC_BODY_TURN_SWAP   1U   /* 0: chân 1 (PB12) = trái;  1: chân 3 (PB13) = trái */
#endif
#ifndef SWC_BODY_HEAD_SWAP
#define SWC_BODY_HEAD_SWAP   0U   /* 0: chân 1 (PB15) = cos;   1: chân 3 (PA8) = cos  */
#endif

/* Bit của pinsLow: 1 = chân đang bị kéo xuống GND (công tắc đóng) */
#define BODY_IN_SW3_A   (1U << 0)   /* PB12, SW3 chân 1 */
#define BODY_IN_SW3_B   (1U << 1)   /* PB13, SW3 chân 3 */
#define BODY_IN_DOOR    (1U << 2)   /* PB14, SW4: đóng = cửa MỞ */
#define BODY_IN_SW5_A   (1U << 3)   /* PB15, SW5 chân 1 */
#define BODY_IN_SW5_B   (1U << 4)   /* PA8,  SW5 chân 3 */
#define BODY_IN_LOCKBTN (1U << 5)   /* PA7,  nút khoá/mở */

/* Bit của leds: 1 = sáng */
#define BODY_LED_TURN_L (1U << 0)   /* PB0  */
#define BODY_LED_TURN_R (1U << 1)   /* PB1  */
#define BODY_LED_BRAKE  (1U << 2)   /* PB10 */
#define BODY_LED_LOCK   (1U << 3)   /* PB11: sáng = đang khoá */

/* Mã theo DBC 1.0 */
#define BODY_LOCK_UNLOCKED   0U
#define BODY_LOCK_LOCKED     1U
#define BODY_LOCK_SNA        3U
#define BODY_SRC_APP         0U
#define BODY_SRC_AUTO        1U
#define BODY_SRC_BUTTON      2U
#define BODY_SRC_SNA         3U
#define BODY_RES_DONE        0U
#define BODY_RES_REJECTED    1U
#define BODY_RES_ALREADY     2U
#define BODY_RES_SNA         3U
#define BODY_ECHO_SNA        15U
#define BODY_HEAD_OFF        0U
#define BODY_HEAD_LOW        1U
#define BODY_HEAD_HIGH       2U
#define BODY_HEAD_SNA        3U
#define BODY_REQ_NONE        0U
#define BODY_REQ_LOCK        1U
#define BODY_REQ_UNLOCK      2U

/* Mỗi tín hiệu nhận kèm mã trả về của Rte_Read_* (RTE_E_OK / RTE_E_INVALID / RTE_E_MAX_AGE_EXCEEDED) */
typedef struct
{
    uint8_t        pinsLow;   /* BODY_IN_*, đọc thô (SWC tự chống dội) */
    Std_ReturnType brakeSt;   int32_t brake;     /* Pedal.Brake */
    Std_ReturnType speedSt;   int32_t speed;     /* VehSpeed.VehicleSpeed, thô × 0,01 km/h */
    Std_ReturnType reqSt;     int32_t req;       /* LockCommand.LockReq */
    Std_ReturnType cntSt;     int32_t cnt;       /* LockCommand.LockCmdCounter */
} SwcBody_InType;

typedef struct
{
    uint8_t leds;        /* BODY_LED_* */
    /* BodyStatus 0x300 */
    uint8_t doorFL;      /* 1 = mở; DoorFR/RL/RR luôn 0 (bản cứng chỉ có 1 công tắc cửa) */
    uint8_t turnLeft;    /* trạng thái CẦN GẠT, không phải đèn đang sáng */
    uint8_t turnRight;
    uint8_t headlight;   /* 0 tắt, 1 cos, 2 pha, 3 SNA */
    /* LockStatus 0x310 */
    uint8_t lockState;
    uint8_t lockSource;
    uint8_t echo;        /* LockCmdCounterEcho */
    uint8_t result;      /* LockCmdResult */
} SwcBody_OutType;

/* Ai gọi: main lúc khởi động. Sau Init: mở khoá, nguồn SNA, echo 15, kết quả SNA, đèn tắt. */
void SwcBody_Init(void);

/* Ai gọi: vòng 10 ms của main (và unit test). Không chờ, không chạm phần cứng. */
void SwcBody_Step(const SwcBody_InType *in, SwcBody_OutType *out);

#endif /* SWC_BODY_H */
