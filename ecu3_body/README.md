# ecu3_body — firmware ECU3 Body (STM32F103 Yahboom, không OS)

Đọc công tắc cửa, xi-nhan, đèn pha, nút khoá; điều khiển 4 LED; khoá cửa trung tâm.
Gửi **0x300 BodyStatus** và **0x310 LockStatus** (100 ms + ngay khi đổi); nhận **0x080 Pedal** (phanh),
**0x100 VehSpeed** (tự khoá), **0x500 LockCommand** (lệnh app qua Jetson). Theo DBC 1.0.

```
Mỗi 10 ms (main.c):
  Com_MainFunctionRx (timeout 100 ms)
     ↓
  Rte_Read_Brake / VehicleSpeed / LockReq / LockCmdCounter  +  6 chân công tắc
     ↓
  SWC: swc/SwcBody.c — chống dội, nháy xi-nhan, đèn phanh, khoá cửa
     ↓
  4 LED  +  Rte_Write_* (11 tín hiệu)
     ↓
  Com_MainFunctionTx -> CanIf -> Can -> bus
Nhận: ngắt CAN RX0 -> Can_IsrRx -> CanIf (lọc 0x080, 0x100, 0x500) -> Com_RxIndication
```

| File | Vai trò |
|---|---|
| `main.c` | khởi động, vòng 10 ms, đọc/ghi chân (IoHwAb), ngắt CAN, struct `g_ecu3` |
| `swc/SwcBody.c/.h` | logic SWC, C thuần — unit test trên PC: `tests/host/swc_body` |
| `gen/` | bảng COM/CanIf + RTE do comgen sinh (không sửa tay) |

Phần cứng đã kiểm riêng: `tests/target/ecu3_io_check` (breadboard 23/11 và PCB 07/12, cả hai đạt 7/7).

## Quy tắc của SWC (chi tiết: đầu file `swc/SwcBody.c`)

| Chức năng | Quy tắc |
|---|---|
| Xi-nhan | báo trạng thái **cần gạt** lên CAN; LED nháy 330 ms sáng / 330 ms tắt (≈ 91 lần/phút, UN ECE R48: 90 ± 30), sáng ngay khi gạt |
| Đèn phanh | theo `Pedal.Brake`; mất khung Pedal quá 100 ms → tắt |
| Đèn pha | chỉ báo lên CAN: 0 tắt, 1 cos, 2 pha, cả hai chân → 3 (SNA) |
| Cửa | `DoorFL` = SW4; 3 cửa còn lại = 0 |
| Nút khoá | mỗi lần bấm đảo khoá/mở, **luôn được** |
| Lệnh app | lệnh mới = counter 0–14 khác echo; mở bị **từ chối khi > 15 km/h**; đã đúng trạng thái → AlreadyInState; echo cập nhật cả khi từ chối |
| Tự khoá | sườn lên qua 15 km/h → khoá **một lần**; chỉ tự khoá lại sau khi < 10 km/h |
| Mất VehSpeed | không tự khoá, không chặn mở |
| Đảo chiều công tắc | `SWC_BODY_TURN_SWAP`, `SWC_BODY_HEAD_SWAP` trong `SwcBody.h`. **Từ PCB 07/12: `SWC_BODY_TURN_SWAP = 1`** (PB13 = trái), `SWC_BODY_HEAD_SWAP = 0`. Xem mục dưới |

### Cấu hình cho PCB (07/12/2026): `SWC_BODY_TURN_SWAP = 1`

- SW3 (xi-nhan) ngược quy ước mặt trước (mặt có chữ ON-OFF-ON, chữ đọc xuôi) ở cả breadboard 23/11 và **PCB ECU3 07/12**
  (`tests/target/ecu3_io_check`, lần 2): gạt trái → PB13, gạt phải → PB12.
- Nguyên nhân là **cơ khí của công tắc gạt**: cần gạt là đòn bẩy xoay quanh trục giữa, gạt sang trái thì tiếp điểm phía phải đóng.
  Xoay công tắc 180° không đổi được chiều. Trên PCB công tắc hàn thẳng nên **không đảo dây chân 1 ↔ 3 ở J10 được**.
- Vì vậy đảo trong firmware: `ecu3_body/swc/SwcBody.h` đặt `SWC_BODY_TURN_SWAP = 1U` (bọc `#ifndef`, truyền `-D` được khi cần).
  Bảng chân `docs/hardware-pinmap.md` (PB12 = SW3 chân 1, PB13 = SW3 chân 3) giữ nguyên.
- Kết quả 23/11 ở mục "Kết quả" chạy với cờ = 0 trên breadboard. **Với cờ = 1 chưa kiểm trên bus**: phải nạp lại và kiểm B2, B3 (gạt trái → `TurnLeft`, LED PB0).
- SW5 (đèn pha) giữ `SWC_BODY_HEAD_SWAP = 0` (phải = cos, trái = pha), chiều chưa chốt.

## Build và unit test

```bash
make -C tests/host/swc_body run          # 263/263, cờ theo SwcBody.h
make -C tests/host/swc_body run-swap     # chạy cả SWC_BODY_TURN_SWAP = 0 và = 1, mỗi lần 263/263
scripts/f103_build.sh ecu3_body
```

Windows: dùng `mingw32-make` thay `make` (gcc của WinLibs).
Build 23/11 (gcc của STM32CubeIDE): 0 cảnh báo; FLASH 5368 B, RAM 1728 B; `g_ecu3` ở `0x20000020`.
Build 07/12 (cờ = 1; STM32CubeIDE 2.3.0, gcc 14.3.1): 0 cảnh báo; FLASH 5368 B, RAM 1728 B; `g_ecu3` ở `0x20000020`. **Chưa nạp.**
Unit test 07/12 (WinLibs gcc 16.1.0): `run` 263/263 (cờ = 1); `run-swap` 263/263 với cờ = 0 và 263/263 với cờ = 1.
Thử cố ý cho test và SWC lệch cờ (SWC = 1, test = 0): 158/263, lỗi đúng ở các kiểm tra trái/phải → test có bắt được chiều sai.
Mô phỏng chuỗi COM → SWC → COM trên PC (cửa mở, gạt trái, đèn pha, lệnh app khoá counter 5):
0x300 = `01 01 02 00 00 00 00 00`, 0x310 = `01 00 05 00 00 00 00 00` — trùng cantools.

## Nạp — CHỈ khi Thắng đã xác nhận (chạy cơ cấu chấp hành: LED)

```bash
scripts/stlink.sh id                                   # 0x410
scripts/stlink.sh flash ecu3_body/build/ecu3_body.elf
scripts/stlink.sh read 0x20000020 0x3C
```

| Offset | Trường | Ý nghĩa |
|---|---|---|
| +0x00 | `magic` | `0x424F4459` ("BODY") |
| +0x04 | `tick_ms` | tăng 1000/s |
| +0x08 | `err` | 0 = OK; bit 0 clock, 1 Can_Init, 2 CanIf_Init |
| +0x0C | `pins` | bit 0 PB12, 1 PB13, 2 PB14 cửa, 3 PB15, 4 PA8, 5 PA7 nút; 1 = đóng |
| +0x10 | `leds` | bit 0 xi-nhan trái, 1 phải, 2 phanh, 3 khoá |
| +0x14 | `body` | byte 0 DoorFL, 1 TurnLeft, 2 TurnRight, 3 Headlight |
| +0x18 | `lock` | byte 0 LockState, 1 LockSource, 2 Echo, 3 Result |
| +0x1C | `brake` | byte 0 Brake nhận, byte 1 mã (0 OK, 2 mất khung) |
| +0x20 | `speed` | bit 15:0 VehicleSpeed thô, bit 23:16 mã (0 OK, 1 SNA, 2 mất khung) |
| +0x24 | `lockcmd` | byte 0 LockReq, 1 mã, 2 LockCmdCounter, 3 mã |
| +0x28 | `rx_isr` | số lần ngắt nhận |
| +0x2C / +0x30 | `tx_busy` / `rx_unknown` | bộ đếm CanIf |
| +0x34 | `esr` | CAN1->ESR |
| +0x38 | `overrun` | vòng 10 ms bị trễ |

## Kiểm trên bus thật: ECU2 ↔ ECU3

Bus 2 node: ECU2 (`ecu2_pedal` đã nạp) — ECU3. **Không** nối Hiwonder vào lúc này (3 trở cuối bus → ~40 Ω).
Tắt nguồn đo CANH–CANL ≈ 60 Ω. GND hai board nối chung. ST-Link ở ECU3.

| # | Làm | Thấy | Đạt khi |
|---|---|---|---|
| 1 | bật cả hai, đọc 2 lần cách 10 s | `magic`, `err`, `rx_isr`, `rx_unknown`, `esr` | `424F4459`, 0, `rx_isr` +~500 (Pedal 50 khung/s), `rx_unknown` 0, TEC = REC = 0 |
| 2 | giữ nút phanh trên ECU2 / thả | LED đỏ ECU3; `brake` | sáng / tắt; `brake` byte 0 = 1 / 0, mã 0 |
| 3 | gạt xi-nhan trái, đếm số lần nháy trong 10 s | LED vàng trái; `body` byte 1 | 14–16 lần; byte 1 = 1 |
| 4 | gạt xi-nhan phải | LED vàng phải; `body` byte 2 | nháy; byte 2 = 1 |
| 5 | gạt công tắc cửa | `body` byte 0 | 1 khi mở |
| 6 | gạt đèn cos / giữa / pha | `body` byte 3 | 1 / 0 / 2 |
| 7 | bấm nút khoá 2 lần | LED xanh; `lock` | sáng rồi tắt; LockState 1 rồi 0, LockSource 2, Echo 15, Result 3 |
| 8 | không có VehSpeed | `speed` | mã 2 (mất khung), không tự khoá |
| 9 | rút USB-C ECU2 | LED đỏ; `brake` | đèn đỏ tắt (nếu đang phanh), mã 2. Không còn ai ACK: TEC ECU3 lên ~128 là bình thường |
| 10 | cắm lại USB-C ECU2 | `esr`, `brake` | TEC về 0, mã 0, ECU3 không reset |

Lệnh app (0x500) cần Jetson: chưa kiểm được trên bus; logic đã kiểm bằng unit test (UT-BODY-06 … 09).

## Phương án B: ECU3 ↔ ECU1 (Hiwonder chạy `tests/target/bus2_f407_rx`) — khi chưa có ECU2

F407 chỉ để **ACK** (bxCAN ACK mọi khung đúng ở phần cứng, trước bộ lọc). Nó không gửi gì, nên ECU3 không nhận
Pedal/VehSpeed và **không kiểm được đèn phanh**. Trở cuối bus: R23 trên Hiwonder + trở trên module ECU3 → ≈ 60 Ω.
ST-Link ở ECU3. Nội dung khung gửi đi đọc trực tiếp trong 3 mailbox của ECU3 (F103 không ngủ nên đọc HOTPLUG được):

```bash
scripts/stlink.sh read 0x40006400 0x20    # MCR MSR TSR RF0R RF1R IER ESR BTR
scripts/stlink.sh read 0x40006580 0x30    # mailbox 0..2: TIR TDTR TDLR TDHR (mỗi cái 16 byte)
```

TIR bit 31:21 = ID: `0x600000xx` là 0x300, `0x620000xx` là 0x310. TDLR = byte 3..0 (byte 0 ở 2 chữ số hex cuối).

| # | Làm | Thấy | Đạt khi |
|---|---|---|---|
| B1 | bật cả hai, đọc g_ecu3 + thanh ghi 2 lần cách 10 s | `magic`, `err`, TSR, ESR | `424F4459`, 0; TSR có TXOK; TEC = REC = 0; `tx_busy` đứng yên; `rx_isr` = 0 (không ai gửi) |
| B2 | gạt xi-nhan trái, đếm số lần nháy trong 10 s | LED vàng trái; `body` byte 1; mailbox 0x300 byte 1 | 14–16 lần; = 1; byte 1 = `01` |
| B3 | gạt xi-nhan phải | LED vàng phải; `body` byte 2; mailbox byte 1 | nháy; = 1; byte 1 = `02` (bit 9) |
| B4 | gạt công tắc cửa | `body` byte 0; mailbox 0x300 byte 0 | 1 khi mở; byte 0 = `01` |
| B5 | gạt đèn cos / giữa / pha | `body` byte 3; mailbox 0x300 byte 2 | 1 / 0 / 2 |
| B6 | bấm nút khoá 2 lần | LED xanh; `lock`; mailbox 0x310 | sáng rồi tắt; LockState 1 rồi 0, LockSource 2; 0x310 byte 0 = `01` rồi `00`, byte 1 = `02`, byte 2 = `0F`, byte 3 = `03` |
| B7 | đọc | `brake`, `speed` | mã 2 (mất khung): LED đỏ tắt, không tự khoá |
| B8 | rút USB-C Hiwonder | ESR ECU3 | TEC lên ~128, LEC = 3 (không ai ACK) — bình thường |
| B9 | cắm lại USB-C Hiwonder, đợi 2 s | ESR, `tx_busy` | TEC về 0, gửi tiếp, ECU3 không reset |

Chưa kiểm được ở phương án B: đèn phanh theo Pedal (mục 2, 9 bảng trên) và lệnh app 0x500 → chờ ECU2 / Jetson.

## Kết quả

**23/11/2026 — Phương án B (ECU3 ↔ ECU1): ĐẠT B1–B9.**

Node còn lại trên bus là **ECU1 Hiwonder F407 chạy `tests/target/bus2_f407_rx`** (chỉ ACK, không gửi), **không có ECU2 / Jetson**.
Tắt nguồn đo CANH–CANL = 62 Ω. ST-Link ở ECU3. Nạp 1 lần `build/ecu3_body.elf` (Device ID 0x410; trước khi nạp đọc
`0x20000020` = `0x45435533` để chắc là board ECU3), verify đạt. Đọc `g_ecu3` + `CAN1` 0x40006400 + 3 mailbox qua HOTPLUG.
0x300 và 0x310 thay nhau vào mb0/mb1, nên mỗi mục đọc 3–4 lần để bắt đủ cả hai khung.

Dây SW3 trên breadboard ngược quy ước mặt trước (xem `tests/target/ecu3_io_check`), firmware để `SWC_BODY_TURN_SWAP = 0`:
gạt theo phía cho đúng chân PB12 (trái) / PB13 (phải).

| # | Làm | Đọc được | Kết luận |
|---|---|---|---|
| B1 | bật cả hai, đọc 2 lần cách ~11 s | `magic` 0x424F4459, `err` 0; TSR `0x1C000303` (TXOK0/1); ESR 0; `tx_busy` 0 → 0; `rx_isr` 0 → 0; `tick` +11099; BTR `0x00050008`; mb0 0x300 `00 00 00 00…`, mb1 0x310 `00 03 0F 03…` (khởi động: LockSource 3 SNA) | ĐẠT |
| B2 | xi-nhan trái | `pins` 0x01, TurnLeft 1, 0x300 = `00 01 00…`, `leds` bit 0 đổi 1/0. Đếm tay: 17 lần / 10 s (lệch do bấm giờ; tối đa lý thuyết 16), đếm lại **47 lần / 30 s ≈ 94 lần/phút** (lý thuyết 46). Clock: `tick` +20765 ms trong 20,55 s (tỉ lệ 1,01) | ĐẠT |
| B3 | xi-nhan phải | `pins` 0x02, TurnRight 1, 0x300 = `00 02 00…`, `leds` bit 1 đổi 1/0 | ĐẠT |
| B4 | SW4 phải (cửa mở) | `pins` 0x04, DoorFL 1, 0x300 = `01 00 00…` | ĐẠT |
| B5 | SW5 phải / giữa / trái | Headlight 1 / 0 / 2; 0x300 byte 2 = `01` / `00` / `02` | ĐẠT |
| B6 | bấm nút khoá 2 lần | lần 1: xanh sáng, LockState 1, LockSource 2, 0x310 = `01 02 0F 03`; lần 2: xanh tắt, LockState 0, 0x310 = `00 02 0F 03` | ĐẠT |
| B7 | đọc | `brake` mã 2, đèn đỏ tắt; `speed` 65535 mã 2, không tự khoá (LockSource vẫn 2); `lockcmd` mã 1 (chưa nhận 0x500) | ĐẠT |
| B8 | rút USB-C Hiwonder | ESR `0x00800033`: TEC 128, LEC 3, EPVF 1, BOFF 0; TSR `0x41000008` (3 mailbox bận, TERR0); TIR TXRQ = 1; `tx_busy` +1040 / 5,2 s (≈ 200/s: 2 PDU mỗi vòng 10 ms) | ĐẠT |
| B9 | cắm lại USB-C Hiwonder, đợi 2 s | ESR 0; TSR `0x1C030303` (TXOK0/1/2); `tx_busy` 4979 → 4979; `tick` tăng liên tục (ECU3 không reset) | ĐẠT |

Ghi nhận khác:
- Giữa B3 và B4 LockSource 3 → 2: Thắng bấm nút khoá 2 lần khi gạt công tắc (đúng, không phải nhiễu).
- B5: có 1 lần đọc `DoorFL` = 0 (`pins` 0x08) giữa hai lần = 1 khi đang gạt SW5 cạnh SW4 → kiểm lại tiếp điểm SW4 / dây PB14 khi lắp PCB.
- `overrun` = 0, `rx_unknown` = 0 suốt phiên.

**Chưa kiểm: đèn phanh theo Pedal 0x080 (mục 2, 9 bảng ECU2 ↔ ECU3) và lệnh app 0x500 → chờ ECU2 / Jetson.**
Logic lệnh app đã kiểm bằng unit test (UT-BODY-06 … 09).
