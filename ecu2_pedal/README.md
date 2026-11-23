# ecu2_pedal — firmware ECU2 Pedal (STM32F103 Yahboom, không OS)

Đọc bàn đạp ga (biến trở), nút phanh, công tắc số P/R/N/D; gửi khung **0x080 Pedal** mỗi 20 ms theo DBC 1.0.

```
Mỗi 10 ms (main.c):
  IoHwAb : ADC PA1 (trung bình 4 lần), PA2, PA3..PA6
     ↓
  SWC    : swc/SwcPedal.c  — lọc, kiểm lỗi dây, giữ số khi xoay
     ↓
  RTE    : gen/Rte_ECU2_Pedal.h  — Rte_Write_AccelPedal_pct / Brake / Gear
     ↓
  COM    : bsw/com  — đóng gói, tới hạn 20 ms
     ↓
  CanIf  : PDU 0 -> ID 0x080
     ↓
  Can    : drivers/bxcan  — mailbox -> bus (500 kbit/s, chế độ thường)
```

| File | Vai trò |
|---|---|
| `main.c` | khởi động, vòng 10 ms, đọc chân (IoHwAb), struct `g_ecu2` để đọc HOTPLUG |
| `swc/SwcPedal.c/.h` | logic SWC, C thuần — unit test trên PC: `tests/host/swc_pedal` |
| `gen/` | bảng COM/CanIf + RTE do comgen sinh từ DBC (không sửa tay) |
| `cfg/` | bản cấu hình viết tay cũ, **không dùng** |

Phần cứng đầu vào đã kiểm riêng: `tests/target/ecu2_io_check` (23/11, đạt).

## Quy tắc của SWC (chi tiết và lý do: đầu file `swc/SwcPedal.c`)

| Tín hiệu | Quy tắc |
|---|---|
| Ga | ADC 300 → 0 %, 3750 → 100 %, tuyến tính, có vùng chết hai đầu (chịu được biến trở ±20 %). ADC < 100 hoặc > 4000 → **SNA (255) ngay**; hết lỗi phải 30 ms đọc tốt liên tiếp |
| Phanh | chống dội 30 ms |
| Số | chống dội 30 ms; 1 chân thấp → số; ≥ 2 chân → SNA (7) ngay; 0 chân → giữ số cũ tối đa 300 ms rồi SNA |
| Khởi động | 30 ms đầu gửi ga 255, số 7 (SNA) cho tới khi đọc ổn định |

Giới hạn đã biết: hở phía GND của biến trở làm PA1 lên ~90 % mà không phát hiện được (một rãnh biến trở).
ECU1 cần quy tắc "phanh thắng ga".

## Build và unit test

```bash
make -C tests/host/swc_pedal run        # unit test SWC trên PC: 61/61
scripts/f103_build.sh ecu2_pedal
```

Build thử 23/11 (arm-none-eabi-gcc 13.2.1): 0 cảnh báo; FLASH 4056 B, RAM 1672 B; `g_ecu2` ở `0x20000020`.
Mô phỏng chuỗi SWC → RTE → COM trên PC (ga 50 %, phanh, số D) ra `64 01 03 00 00 00 00 00`, trùng cantools.

## Nạp — CHỈ khi Thắng đã xác nhận

```bash
scripts/stlink.sh id                                    # Device ID 0x410
scripts/stlink.sh flash ecu2_pedal/build/ecu2_pedal.elf
scripts/stlink.sh read 0x20000020 0x30                  # đọc g_ecu2
```

| Offset | Trường | Ý nghĩa |
|---|---|---|
| +0x00 | `magic` | `0x50454431` ("PED1") |
| +0x04 | `tick_ms` | tăng 1000/s |
| +0x08 | `err` | 0 = OK; bit 0 clock, 1 hiệu chuẩn ADC, 2 đọc ADC, 3 Can_Init, 4 CanIf_Init |
| +0x0C | `adc` | PA1 trung bình 0..4095 |
| +0x10 / +0x14 / +0x18 | `accel_raw` / `brake` / `gear` | giá trị đang gửi (thô DBC) |
| +0x1C | `gear_low` | 4 bit P/R/N/D trước chống dội |
| +0x20 | `loops` | số vòng 10 ms |
| +0x24 | `tx_busy` | lần cả 3 mailbox bận |
| +0x28 | `esr` | CAN1->ESR: TEC = bit 23:16, REC = bit 31:24, LEC = bit 6:4, BOFF = bit 2 |
| +0x2C | `overrun` | vòng 10 ms bị trễ |

## Kiểm trên bus thật (ECU2 ↔ Jetson)

Nối (tắt hết nguồn khi cắm dây):

| Module SN65HVD230 của ECU2 | Nối tới |
|---|---|
| 3.3V / GND | 3V3 / GND của Yahboom |
| CTX | **PB9** |
| CRX | **PB8** |
| CANH / CANL | CANH / CANL của module Jetson |
| GND bus | GND Yahboom ↔ GND Jetson (header 40 chân, ví dụ chân 6) |

Hai node ở hai đầu bus → **giữ trở 120 Ω trên cả hai module**. Tắt nguồn đo CANH–CANL ≈ **60 Ω**.

Jetson:

```bash
sudo ip link set can0 down
sudo ip link set can0 type can bitrate 500000
sudo ip link set can0 up
candump -td can0,080:7FF
```

| # | Làm | Thấy trên `candump` | Đạt khi |
|---|---|---|---|
| 1 | để yên, nhả ga, số P | `080 [8] 00 00 00 00 00 00 00 00` | khoảng cách giữa 2 dòng ~0,020 s |
| 2 | đạp ga hết | byte 0 = `C8` (200 = 100 %) | |
| 3 | ga ở giữa | byte 0 khoảng `64` | đổi mượt khi vặn |
| 4 | rút dây OUT | byte 0 = `FF` ngay; cắm lại → về số đúng | |
| 5 | giữ phanh / thả | byte 1 = `01` / `00` | |
| 6 | xoay P, R, N, D | byte 2 = `00`, `01`, `02`, `03` | |
| 7 | xoay nhanh P → R | byte 2 đi thẳng `00` → `01` | **không** có `07` xen giữa |
| 8 | để ở nấc trống | byte 2 = `07` sau ~0,33 s | |
| 9 | đọc `g_ecu2` | `err` 0, TEC 0, `tx_busy` đứng yên giữa 2 lần đọc | |

## Kết quả

(chưa chạy)
