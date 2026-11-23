/*
 * adc_f103.h — ADC1 của STM32F103, đọc từng kênh một bằng phần mềm (CMSIS, không HAL)
 *
 *   Clock ADC = PCLK2 72 MHz ÷ 6 = 12 MHz (tối đa cho phép 14 MHz, datasheet STM32F103x8/B)
 *   Thời gian lấy mẫu 239,5 chu kỳ + 12,5 chu kỳ chuyển đổi = 252 chu kỳ ≈ 21 µs / lần đọc
 *   Kết quả 12 bit căn phải: 0..4095 ứng với 0..VDDA (board Yahboom: VDDA = 3V3)
 *
 * Gọi adc_init() SAU clock_init() (bộ chia ADC tính theo PCLK2 72 MHz).
 * Chân analog do người gọi tự cấu hình (CRL/CRH: MODE = 00, CNF = 00).
 *
 * Giá trị trả về:
 *   adc_init : 0 = OK, 1 = hiệu chuẩn (RSTCAL/CAL) không xong trong thời gian chờ
 *   adc_read : 0 = OK, 1 = kênh > 17, 2 = chuyển đổi không xong (EOC không lên)
 */
#ifndef ADC_F103_H
#define ADC_F103_H

#include <stdint.h>

#define ADC_OK            0U
#define ADC_ERR_CAL       1U
#define ADC_ERR_CHANNEL   1U
#define ADC_ERR_TIMEOUT   2U

/* Số vòng chờ tối đa. Một lần chuyển đổi ~21 µs ≈ 1500 chu kỳ CPU ở 72 MHz,
   mỗi vòng chờ vài chu kỳ -> 10000 vòng dư nhiều lần. Hiệu chuẩn ~7 µs. */
#define ADC_WAIT_LOOPS    10000U

uint8_t adc_init(void);
uint8_t adc_read(uint8_t channel, uint16_t *value);

#endif /* ADC_F103_H */
