# can-ecu-network

Mô phỏng một mạng ECU ô tô trên bàn qua CAN, phần mềm chia tầng theo kiểu AUTOSAR Classic.
Đồ án tốt nghiệp, chương trình Kỹ sư chuyên sâu Ô tô số, Đại học Bách khoa Hà Nội.

```
 ECU1 VCU            ECU2 Pedal          ECU3 Body           Jetson Orin Nano
 STM32F407           STM32F103           STM32F103           Linux, SocketCAN
 Trampoline (OSEK)   bare-metal          bare-metal          gateway → HMI Android
     │                   │                   │                   │
═════╧═══════════════════╧═══════════════════╧═══════════════════╧═════  CAN 500 kbit/s
```

- Hợp đồng duy nhất giữa các ECU là file [`can/vehicle.dbc`](can/vehicle.dbc) (7 message).
- Mỗi ECU chia tầng **SWC → RTE → COM → CanIf → Can (driver)**. COM và CanIf viết bằng C thuần, dùng chung cho mọi chip; chỉ phần chạm chân và clock là riêng từng chip.
- Kiến trúc chi tiết: [`docs/can-network-architecture.md`](docs/can-network-architecture.md). Bảng chân: [`docs/hardware-pinmap.md`](docs/hardware-pinmap.md).

## Trạng thái (cập nhật 08/12/2026)

| Phần | Trạng thái |
|---|---|
| DBC 7 message, tài liệu kiến trúc | ✅ Xong |
| Trampoline (OSEK) build và chạy trên STM32F407 | ✅ Xong |
| Module **Can** (MCAL) cho bxCAN: 3 mailbox, lọc theo danh sách ID, ngắt nhận, tự phục hồi bus-off | ✅ Chạy trên F103 và F407 |
| Module **CanIf**, **COM**, **RTE** (RTE và bảng cấu hình sinh bằng comgen) | ✅ Unit test trên PC, chạy trên F103 |
| Driver ADC cho F103 | ✅ Chạy trên board |
| **ECU2 Pedal**: ga (ADC), phanh, cần số P/R/N/D; phát hiện đứt dây, chống dội | ✅ Firmware chạy trên bus thật |
| **ECU3 Body**: cửa, xi-nhan, đèn, khoá cửa trung tâm (nút, lệnh từ app, tự khoá theo tốc độ) | ✅ Firmware chạy trên bus thật |
| Mạch ECU2 / ECU3 | ✅ Kiểm trên breadboard và PCB (07/12); bus 3 node F407 + ECU2 + ECU3 đạt 6/6 |
| **ECU1 VCU** (ứng dụng trên Trampoline) | 🔧 Chưa làm |
| **Gateway Jetson** → HMI Android | ✅ Chạy trên bus thật (08/12): Jetson Orin Nano `can0` (mttcan, 500 kbit/s), `candump` thấy 0x080 đều 20 ms ±10 µs; gateway của app ĐACN (repo `can-hmi-android`) gửi JSON ~20 gói/s qua Wi-Fi; app hiện đúng xi-nhan, cửa, đèn pha, phanh, khoá, lệnh khoá từ app tới ECU3 đúng; ECU1 chưa chạy nên app báo mất tín hiệu ECU1 (đúng thiết kế) |

## Kết quả đã đo

| Test | Kết quả |
|---|---|
| Bus thật F103 → F407, khung 0x080 mỗi 100 ms, ~10 s | 102/102 khung có ACK, F407 không mất khung, thanh ghi lỗi (ESR) hai phía = 0 |
| Rút dây CAN RX ~3 s rồi cắm lại | Tự thoát bus-off **982/982 lần**, gửi lại bình thường, không cần reset |
| `can_mcal_loopback`, `ecu2_com_loopback` (F103) | Đạt: 3 mailbox, lọc đúng ID, ngắt nhận; COM + CanIf + Can ghi vào đọc lại khớp |
| Mạch vào/ra ECU2 / ECU3 trên breadboard (`ecu2_io_check`, `ecu3_io_check`) | Đạt 8/8 và 7/7 mục; ADC lệch đồng hồ đo 2–9 mV |
| ECU2 Pedal trên bus (F407 chạy `bus2_f407_rx` làm node nhận) | ~50 khung 0x080/s; byte ga/phanh/số đúng DBC; rút dây biến trở → ga báo SNA (`FF`) ngay; rút node nhận → TEC 128, cắm lại tự gửi tiếp, không reset |
| ECU3 Body trên bus (F407 chạy `bus2_f407_rx` làm node nhận) | Đạt 9/9 mục: 0x300/0x310 đúng DBC, xi-nhan ~94 lần/phút, khoá bằng nút, tự phục hồi bus |
| Unit test trên PC | CanIf 25/25 · COM 35/35 · RTE 15/15 · SwcPedal 61/61 · SwcBody 263/263 |

Chưa kiểm trên bus: tự khoá theo tốc độ (cần khung tốc độ từ ECU1),
ECU2 xoay nhanh cần số P → R không lọt mã SNA (cần chạy `candump` trên Jetson lúc xoay). Các phần này đã kiểm bằng unit test.
Đã kiểm trên bus: đèn phanh ECU3 theo khung của ECU2 (bus 3 node 07/12), lệnh khoá từ app qua gateway Jetson (08/12).
Chi tiết từng test, lệnh nạp và ghi chép gỡ lỗi: README trong `tests/target/*`, `ecu2_pedal/`, `ecu3_body/`.

## Chạy unit test trên PC

Cần `gcc` và `make` (Windows: `mingw32-make`).

```bash
make -C tests/host/canif && tests/host/canif/test_canif
make -C tests/host/com   && tests/host/com/test_com
make -C tests/host/rte       run
make -C tests/host/swc_pedal run
make -C tests/host/swc_body  run
```

Kiểm tra cấu hình đã sinh có còn khớp DBC không (cần `pip install cantools`):

```bash
python tools/comgen/comgen.py --ecu ECU2_Pedal --check
```

## Clone

Trampoline (hệ điều hành OSEK của ECU1) là submodule trỏ tới
[fork có vá](https://github.com/tnguyenmanht-arch/trampoline/tree/amr-f407). **Không dùng `--recursive`**:
Trampoline có nhiều submodule nặng mà dự án không cần.

```bash
git clone https://github.com/tnguyenmanht-arch/can-ecu-network.git
cd can-ecu-network
git submodule update --init third_party/trampoline
git -C third_party/trampoline submodule update --init --depth 1 machines/cortex-m/CMSIS_5
```

**Trên Windows:** Trampoline có đường dẫn file rất dài. Nếu gặp lỗi `Filename too long`, chạy
`git config --global core.longpaths true` hoặc clone vào thư mục có đường dẫn ngắn (ví dụ `C:\Users\<tên>\Documents\`).

Build goil và app Trampoline: [`docs/trampoline-setup.md`](docs/trampoline-setup.md).
Build firmware F103: `scripts/f103_build.sh <thư mục>`. Nạp và đọc RAM qua ST-Link: `scripts/stlink.sh`.

## Thư mục

| Thư mục | Nội dung |
|---|---|
| `can/` | File DBC |
| `bsw/` | COM, CanIf và kiểu dữ liệu chung (dùng cho mọi chip) |
| `drivers/` | Module Can cho bxCAN (`drivers/bxcan/`) và phần riêng từng chip: chân, clock, ADC, vùng tới hạn (`drivers/mcu/<chip>/`) |
| `ecu2_pedal/`, `ecu3_body/` | Firmware ECU: `main.c`, SWC trong `swc/`, cấu hình sinh trong `gen/` |
| `ecu1_vcu/` | Cấu hình sinh cho ECU1 (`gen/`); ứng dụng chưa viết |
| `tools/comgen/` | Sinh cấu hình COM/CanIf/RTE từ DBC |
| `tools/dwt/` | Đo thời gian thực thi bằng bộ đếm DWT của Cortex-M |
| `tests/host/` | Unit test chạy trên PC |
| `tests/target/` | Chương trình test chạy trên board, mỗi thư mục có README ghi kết quả |
| `docs/` | Kiến trúc mạng CAN, bảng chân, cài đặt Trampoline, bring-up board. `docs/archive/` là tài liệu hướng đề tài cũ |
| `f407_bringup/` | Firmware kiểm tra board Hiwonder (STM32F407) khi mới nhận. Không phải firmware ECU1 |
| `scripts/` | Build F103, nạp/đọc qua ST-Link |
| `third_party/trampoline/` | Submodule Trampoline |

## Cách làm

Dự án làm cùng Claude Code (trợ lý AI) theo quy trình ghi trong [`CLAUDE.md`](CLAUDE.md):
thiết kế → viết code → review → test trên board, mỗi bước có kết quả ghi lại trong README của test.
