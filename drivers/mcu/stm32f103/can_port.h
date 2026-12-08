/*
 * can_port.h — Phần riêng chip của driver bxCAN, bản STM32F103.
 * Can.c include file này (KHÔNG include header chip trực tiếp); chọn chip bằng
 * include path: -I drivers/mcu/stm32f103 hoặc -I drivers/mcu/stm32f407.
 */
#ifndef CAN_PORT_H
#define CAN_PORT_H

#include "stm32f1xx.h"

/* Bật clock GPIOB + AFIO + CAN1, remap CAN1 ra PB8 (RX) / PB9 (TX), cấu hình 2 chân */
void can_port_init(void);

/* Bật IRQ "FIFO0 có khung" của CAN1 ở NVIC (bật FMPIE0 trong CAN1->IER là việc của Can.c).
 * Riêng chip vì tên IRQn khác nhau, dù cùng số IRQ 20:
 *   - F103: USB_LP_CAN1_RX0_IRQn — F103 dùng chung 1 vector cho USB (ưu tiên thấp) và CAN1 RX0,
 *     vì USB và CAN dùng chung vùng SRAM 512 byte nên không bao giờ chạy cùng lúc
 *   - F407: CAN1_RX0_IRQn — F4 có USB OTG riêng, CAN1 RX0 có vector riêng */
void can_port_enable_rx_irq(void);

/* Xoá cờ chờ (pending) của IRQ CAN RX0 ở NVIC. Can_IsrRx gọi khi FIFO0 đã rỗng, để không vào
 * ngắt thêm một lần thừa. An toàn vì ngắt theo mức: khung mới tới sau đó sẽ đặt lại cờ. */
void can_port_clear_rx_pending(void);

#endif /* CAN_PORT_H */
