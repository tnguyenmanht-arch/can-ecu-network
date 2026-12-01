/*
 * adc_f103.c — ADC1 STM32F103, đọc đơn kênh bằng SWSTART. Xem giải thích trong adc_f103.h.
 * Trình tự theo Reference Manual RM0008, mục 11 (ADC): bật ADON -> chờ ổn định -> hiệu chuẩn -> đọc.
 */
#include "stm32f1xx.h"
#include "adc_f103.h"

/* Chờ một bit về 0 (hoặc lên 1), có giới hạn số vòng. Trả về 1 nếu quá giờ. */
static uint8_t wait_bit(volatile uint32_t *reg, uint32_t mask, uint32_t want)
{
    uint32_t n = 0U;
    while (((*reg) & mask) != want)
    {
        n++;
        if (n > ADC_WAIT_LOOPS)
        {
            return 1U;
        }
    }
    return 0U;
}

uint8_t adc_init(void)
{
    volatile uint32_t d;
    uint32_t ch;

    /* ① Clock ADC = PCLK2 ÷ 6 = 12 MHz (≤ 14 MHz). Đặt bộ chia TRƯỚC khi bật clock ADC1. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_ADCPRE) | RCC_CFGR_ADCPRE_DIV6;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    /* ② Chế độ đơn giản: không quét (SCAN = 0), không liên tục (CONT = 0), căn phải.
       Kích bằng phần mềm: EXTSEL = 111 (SWSTART) và phải bật EXTTRIG thì SWSTART mới có tác dụng. */
    ADC1->CR1 = 0U;
    ADC1->CR2 = ADC_CR2_EXTSEL | ADC_CR2_EXTTRIG;

    /* ③ Mọi kênh lấy mẫu 239,5 chu kỳ (SMP = 111): lâu nhất, chịu được trở nguồn lớn.
       Kênh 0–9 nằm ở SMPR2, kênh 10–17 ở SMPR1, mỗi kênh 3 bit. */
    for (ch = 0U; ch < 10U; ch++)
    {
        ADC1->SMPR2 |= (7UL << (3U * ch));
    }
    for (ch = 0U; ch < 8U; ch++)
    {
        ADC1->SMPR1 |= (7UL << (3U * ch));
    }

    /* ④ Một chuyển đổi trong chuỗi thường (L = 0). Kênh được chọn ở adc_read qua SQR3. */
    ADC1->SQR1 = 0U;

    /* ⑤ Bật ADC (lần ghi ADON đầu tiên chỉ đánh thức ADC, chưa chuyển đổi),
       chờ tSTAB ≥ 1 µs (datasheet). 200 vòng ở 72 MHz là vài µs. */
    ADC1->CR2 |= ADC_CR2_ADON;
    for (d = 0U; d < 200U; d++) { }

    /* ⑥ Hiệu chuẩn: xoá thanh ghi hiệu chuẩn cũ (RSTCAL), rồi chạy CAL. Phần cứng tự xoá bit khi xong.
       Ghi |= RSTCAL/CAL đổi thêm bit khác ngoài ADON nên KHÔNG vô tình kích chuyển đổi (RM0008). */
    ADC1->CR2 |= ADC_CR2_RSTCAL;
    if (wait_bit(&ADC1->CR2, ADC_CR2_RSTCAL, 0U) != 0U)
    {
        return ADC_ERR_CAL;
    }
    ADC1->CR2 |= ADC_CR2_CAL;
    if (wait_bit(&ADC1->CR2, ADC_CR2_CAL, 0U) != 0U)
    {
        return ADC_ERR_CAL;
    }
    return ADC_OK;
}

uint8_t adc_read(uint8_t channel, uint16_t *value)
{
    if (channel > 17U)
    {
        return ADC_ERR_CHANNEL;
    }

    /* Chọn kênh làm chuyển đổi thứ nhất (SQ1 = 5 bit thấp của SQR3), rồi kích bằng SWSTART */
    ADC1->SQR3 = channel;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    /* Chờ EOC = 1. Đọc DR sẽ tự xoá EOC. */
    if (wait_bit(&ADC1->SR, ADC_SR_EOC, ADC_SR_EOC) != 0U)
    {
        return ADC_ERR_TIMEOUT;
    }
    *value = (uint16_t)(ADC1->DR & 0x0FFFU);
    return ADC_OK;
}
