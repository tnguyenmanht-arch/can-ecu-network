/*
 * SwcPedal.h — SWC bàn đạp và cần số của ECU2. C thuần: KHÔNG chạm thanh ghi, KHÔNG gọi COM,
 * nên chạy được cả trên board lẫn trong unit test trên PC (tests/host/swc_pedal).
 *
 *   Đầu vào (mỗi 10 ms) : giá trị ADC PA1, chân phanh, 4 chân P/R/N/D — đọc thô từ phần cứng
 *   Đầu ra              : 3 giá trị THÔ đúng DBC 1.0 (BO_ 128 Pedal), main đưa qua Rte_Write_*
 *
 * Luồng ở ECU2 (vòng 10 ms trong main):
 *   đọc phần cứng -> SwcPedal_Step -> Rte_Write_AccelPedal_pct / Brake / Gear
 *   -> Com_MainFunctionTx (Pedal tới hạn 20 ms) -> CanIf -> Can -> bus
 *
 * Mọi ngưỡng và lý do chọn: xem SwcPedal.c.
 */
#ifndef SWC_PEDAL_H
#define SWC_PEDAL_H

#include <stdint.h>

#define SWC_PEDAL_PERIOD_MS   10U      /* SwcPedal_Step phải được gọi đúng mỗi 10 ms */

/* Giá trị SNA theo DBC 1.0 */
#define PEDAL_ACCEL_SNA       255U     /* AccelPedal_pct thô 255 */
#define PEDAL_GEAR_SNA        7U       /* Gear = 7 */

/* Mã số theo DBC 1.0 (tín hiệu Gear) */
#define PEDAL_GEAR_P          0U
#define PEDAL_GEAR_R          1U
#define PEDAL_GEAR_N          2U
#define PEDAL_GEAR_D          3U

typedef struct
{
    uint16_t adc;        /* PA1, 0..4095 (main đã lấy trung bình vài lần đọc) */
    uint8_t  brakeLow;   /* 1 = chân PA2 đang bị kéo xuống GND (đang bấm phanh) */
    uint8_t  gearLow;    /* bit0 P (PA3), bit1 R (PA4), bit2 N (PA5), bit3 D (PA6); 1 = chân bị kéo xuống GND */
} SwcPedal_InType;

typedef struct
{
    uint8_t accelRaw;    /* 0..200 (× 0,5 %), 255 = SNA */
    uint8_t brake;       /* 0 / 1 */
    uint8_t gear;        /* 0 P, 1 R, 2 N, 3 D, 7 SNA */
} SwcPedal_OutType;

/* Đặt lại mọi trạng thái: ga và số về SNA, phanh về 0 cho tới khi đọc ổn định.
 * Ai gọi: main, lúc khởi động. */
void SwcPedal_Init(void);

/* Một chu kỳ 10 ms: lọc, kiểm lỗi, quy đổi. Không chờ, không chạm phần cứng.
 * Ai gọi: vòng 10 ms của main (và unit test). */
void SwcPedal_Step(const SwcPedal_InType *in, SwcPedal_OutType *out);

#endif /* SWC_PEDAL_H */
