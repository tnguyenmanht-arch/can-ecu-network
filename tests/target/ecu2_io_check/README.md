# ecu2_io_check — kiểm đầu vào ECU2 trên breadboard (GĐ 6, bước 2)

Đọc phần cứng ECU2 **không qua CAN**: biến trở ga (PA1, ADC), nút phanh (PA2), công tắc xoay P/R/N/D (PA3–PA6).
Mục đích: chắc chắn chip đọc đúng mạch đã lắp trước khi ghép với COM/CAN và trước khi đặt in PCB.
Driver ADC mới dùng lại cho SWC ECU2 sau này: `drivers/mcu/stm32f103/adc_f103.c`.

```
Mỗi 10 ms:
  ADC kênh 1 (PA1) -> adc_raw, adc_mv, adc_min, adc_max
  IDR PA2..PA6     -> chống dội 30 ms -> brake, gear_bits, gear
Kết quả trong một struct g_io (13 × 32 bit), đọc bằng HOTPLUG không dừng CPU
```

Bước 1 (đo bằng đồng hồ, 23/11) đã đạt: không chập, PA1 khoảng 0,17 V và 3,13 V ở hai đầu, rút dây OUT về khoảng 0 V.

## Build

```bash
scripts/f103_build.sh tests/target/ecu2_io_check
```

Build thử 23/11 (arm-none-eabi-gcc 13.2.1): 0 cảnh báo; FLASH 1828 B, RAM 1624 B; `g_io` ở `0x20000020`.
Build bằng gcc của STM32CubeIDE địa chỉ có thể khác → kiểm lại:

```bash
arm-none-eabi-nm tests/target/ecu2_io_check/build/ecu2_io_check.elf | grep g_io
```

## Nối và nạp — CHỈ khi Thắng đã xác nhận

Tắt nguồn rồi mới cắm dây. ST-Link nối **SWDIO, SWCLK, GND** (không nối 3.3V); board cấp điện qua USB-C từ **cùng laptop** (laptop rút sạc).

```bash
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG          # phải thấy Device ID 0x410 (F103)
STM32_Programmer_CLI -c port=SWD -w tests/target/ecu2_io_check/build/ecu2_io_check.elf -v -rst
```

## Đọc

```bash
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -r32 0x20000020 0x34
```

| Offset | Trường | Ý nghĩa |
|---|---|---|
| +0x00 | `magic` | phải là `0x45435532`; khác là sai địa chỉ |
| +0x04 | `tick_ms` | tăng 1000/s |
| +0x08 | `err` | 0 = OK; bit 0 clock, bit 1 hiệu chuẩn ADC, bit 2 ADC đọc quá giờ |
| +0x0C | `adc_raw` | PA1, 0..4095 |
| +0x10 | `adc_mv` | PA1 quy ra mV (giả định VDDA = 3300 mV) |
| +0x14 / +0x18 | `adc_min` / `adc_max` | thô, nhỏ nhất / lớn nhất từ lúc reset |
| +0x1C | `brake` | 1 = đang bấm |
| +0x20 | `brake_presses` | số lần bấm |
| +0x24 | `gear_bits` | bit 0 P, 1 R, 2 N, 3 D; 1 = chân đang bị kéo xuống GND |
| +0x28 | `gear` | 0 P, 1 R, 2 N, 3 D, 7 = không hợp lệ |
| +0x2C | `gear_changes` | số lần đổi số |
| +0x30 | `overrun` | vòng 10 ms bị trễ |

Đổi số hex sang thập phân: `0x00000D2D` = 3373. Muốn xoá `adc_min`/`adc_max`: reset board (`-c port=SWD -rst`).

## Kịch bản kiểm và tiêu chí đạt

| # | Làm | Đọc | Đạt khi |
|---|---|---|---|
| 1 | Nạp xong, để yên | `magic`, `err`, `tick_ms`, `overrun` | `0x45435532`, 0, `tick_ms` tăng ~1000/s giữa 2 lần đọc, `overrun` = 0 |
| 2 | Vặn biến trở hết đầu này sang đầu kia vài lần | `adc_min`, `adc_max` | quy ra mV (× 3300 / 4095) lệch số đo đồng hồ bước 1 **≤ 50 mV** (khoảng 0,17 V ≈ 211 và 3,13 V ≈ 3885) |
| 3 | Để biến trở ở giữa, đo PA1 bằng đồng hồ | `adc_mv` | lệch đồng hồ ≤ 50 mV |
| 4 | Rút dây OUT | `adc_mv` | < 50 mV (R4 kéo xuống) |
| 5 | Giữ nút phanh, đọc; thả, đọc | `brake` | 1 khi giữ, 0 khi thả |
| 6 | Bấm nút 10 lần | `brake_presses` | tăng đúng 10 (chống dội không đếm thừa) |
| 7 | Xoay lần lượt P, R, N, D; mỗi nấc đọc một lần | `gear_bits`, `gear` | 1/0, 2/1, 4/2, 8/3 |
| 8 | Xoay sang nấc 5 hoặc 6 (để trống) | `gear` | 7 |

Ngưỡng 50 mV ở bước 2–4 cộng từ: sai số ADC ≤ 5 LSB ≈ 4 mV (datasheet STM32F103x8/B, bảng ADC accuracy, ET),
VDDA thật khác 3300 mV giả định (mỗi 1 % ≈ 31 mV ở 3,1 V) và sai số đồng hồ (~0,5 % số đọc).

## Kết quả

**23/11/2026 — ĐẠT cả 8 mục.** Board Yahboom F103 (board 1), cấp điện qua USB-C từ laptop (rút sạc), ST-Link SWDIO/SWCLK/GND.
`scripts/stlink.sh id`: Device ID 0x410. Nạp 13:56:38 (`scripts/stlink.sh flash …`): `Download verified successfully`.
`g_io` ở `0x20000020` (kiểm trong `build/ecu2_io_check.map`). Đọc bằng `scripts/stlink.sh read 0x20000020 0x34` (HOTPLUG, không halt).
`err` = 0 và `overrun` = 0 ở mọi lần đọc.

| # | Giờ đọc | Số đọc | Tiêu chí | |
|---|---|---|---|---|
| 1 | 13:56:53.325 / 13:56:56.659 | `magic` = `0x45435532`, `err` = 0, `tick_ms` 14778 → 18109 (+3331 trong ~3,33 s), `overrun` = 0 | như bảng trên | ✅ ĐẠT |
| 2 | 13:58:01.025 | `adc_min` = 203 → **164 mV** (đồng hồ 0,17 V, lệch 6 mV); `adc_max` = 3873 → **3121 mV** (đồng hồ 3,13 V, lệch 9 mV) | lệch ≤ 50 mV | ✅ ĐẠT |
| 3 | 13:59:21.361 / 13:59:22.694 | `adc_raw` 1591 / 1592, `adc_mv` = **1282 mV**; đồng hồ PA1 = **1,28 V** (lệch 2 mV) | lệch ≤ 50 mV | ✅ ĐẠT |
| 4 | 14:00:03.241 / 14:00:05.012 | rút dây OUT: `adc_raw` = 0, `adc_mv` = **0 mV** | < 50 mV | ✅ ĐẠT |
| 5 | 14:00:34.288 / 14:00:49.177 | giữ nút: `brake` = **1**; thả: `brake` = **0** | 1 / 0 | ✅ ĐẠT |
| 6 | 14:01:36.386 | `brake_presses` 1 → **11** sau 10 lần bấm | tăng đúng 10 | ✅ ĐẠT |
| 7 | P 14:03:03.416, R 14:03:49.767, N 14:04:21.864, D 14:04:41.363 | `gear_bits`/`gear`: P **1/0**, R **2/1**, N **4/2**, D **8/3** | 1/0, 2/1, 4/2, 8/3 | ✅ ĐẠT |
| 8 | 14:05:01.371 / 14:05:03.183 | nấc trống: `gear_bits` = 0, `gear` = **7** | 7 | ✅ ĐẠT |

Ghi chú:
- Mục 7, lần đọc đầu ở nấc P (14:01:56–14:02:06) ra `gear_bits` = 0, `gear` = 7: **tuột dây** công tắc số. Thắng cắm lại thì đạt. Trong lúc dây chập chờn `gear_changes` lên 11; sau đó mỗi lần xoay một nấc tăng +1…+3 (lúc qua giữa hai nấc không chân nào chạm GND nên có `gear` = 7 thoáng qua). `gear_changes` không nằm trong tiêu chí
- Từ mục 4 trở đi dây OUT của biến trở chưa cắm lại PA1 (`adc_raw` 0–1); không ảnh hưởng mục 5–8. `adc_min` về 0 từ lúc rút dây ở mục 4
