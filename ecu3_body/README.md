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
(Đèn phanh theo Pedal đã kiểm ở "Bus 3 node 07/12" dưới đây.)

## Kết quả — Bus 3 node 07/12/2026

**07/12/2026 — ĐẠT 6/6 mục.** Kết quả 23/11 ở trên (phương án B, breadboard, cờ = 0) giữ nguyên để so sánh.

Bus: **Hiwonder F407** (`bus2_f407_rx`, R23 cố định, đầu bus) — **ECU2 PCB** (`ecu2_pedal`, TERM rút) — **ECU3 PCB** (TERM cắm, đầu bus).
Tắt nguồn đo CANH–CANL = **60 Ω**. ECU2, ECU3 cấp 5 V qua J13 bằng **2 dây riêng từ cùng một nguồn**; USB-C rút; GND bus chung; laptop rút sạc.
Một ST-Link, chuyển ECU3 → ECU2 → F407. STM32CubeIDE 2.3.0 (gcc 14.3.1).

Nạp: chỉ ECU3. Trước khi nạp đọc `0x20000020` = `0x45435533` (`ecu3_io_check`) để chắc là board ECU3. `scripts/stlink.sh flash ecu3_body/build/ecu3_body.elf`
22:01:13 (Device ID 0x410), `Download verified successfully`. Bản trên `main` (`SWC_BODY_TURN_SWAP = 1`); build 0 cảnh báo, FLASH 5368 B, RAM 1728 B.
ECU2 (`ecu2_pedal`) và F407 (`bus2_f407_rx`) không nạp lại. Đọc `g_ecu3` + CAN1 0x40006400 bằng HOTPLUG.

| # | Mục | Đọc được | Kết luận |
|---|---|---|---|
| 1 | ESR 3 node; F407 nhận 0x080 | **ECU3** (22:01:24 / 22:01:35): `err` 0, ESR 0 (TEC = REC = 0, LEC 0), TSR `0x1C000303`, BTR `0x00050008`, `tx_busy` 0, `rx_isr` 514 → 1062 (+548 / 10,9 s ≈ 50/s), `rx_unknown` 0, `brake` mã 0. **ECU2** (22:20:49 / 22:21:00): `err` 0, ESR 0, TSR `0x1C030303`, BTR `0x00050008`, `tx_busy` đứng yên 249. **F407** (`-r32 0x20000B00 0x24`): `g_rx_ok` = `g_rx_isr` 506 → 1043 (**+537 / 10,74 s ≈ 50,0 khung/s**), `g_esr` 0, `g_act_err` 0, `g_init_err` 0, ID 0x080 | ĐẠT |
| 2 | B2/B3 với cờ = 1 | trái: `pins` 0x02 (PB13) → `TurnL` 1, `TurnR` 0, `leds` bit 0 đổi 0/1, **vàng trái** nháy (22:03:39). Phải: `pins` 0x01 (PB12) → `TurnR` 1, `leds` bit 1 đổi 0/1, **vàng phải** nháy (22:04:48). Đếm tay: **46 lần / 30 s = 92 lần/phút** (lý thuyết 91; 23/11: 94) | ĐẠT |
| 3 | phanh ECU2 → đèn phanh ECU3 (mới) | giữ phanh trên ECU2: ECU3 `brake` 1 mã 0, `leds` 0x4, **đỏ sáng** (22:05:13); thả: `brake` 0 mã 0, đỏ tắt (22:05:25) | ĐẠT |
| 4 | mất ECU2 khi đang phanh | xem cách thử dưới. Rút: đỏ **tắt ngay**; `brake` giá trị 1 (giá trị cuối) **mã 2** (mất khung); `leds` 0x0; `rx_isr` đứng yên 3924; ESR ECU3 0 (F407 vẫn ACK); `tick` liên tục (22:11:10 / 22:11:14). Cắm lại: mã 0, `rx_isr` +303 / 6,1 s, ECU3 không reset (22:13:21 / 22:13:27) | ĐẠT, đúng thiết kế (`SwcBody.c`: mất Pedal quá 100 ms → tắt; COM timeout 0x080 = 100 ms) |
| 5 | B4–B9 | B4: SW4 phải `pins` 0x04 → `DoorFL` 1; trái → 0. B5: SW5 phải / giữa / trái → `Headlight` 1 / 0 / 2. B6: nút lần 1 `LockState` 1, `LockSource` 2, xanh sáng; lần 2 `LockState` 0, xanh tắt. B7: `speed` mã 2, không tự khoá. B8/B9: xem bảng dưới | ĐẠT |
| 6 | nhiệt SN65HVD230 | ECU2 và ECU3: Thắng chạm tay — **mát** (ECU3 chạy liên tục ~9 phút từ 22:10) | ĐẠT |

Cách thử mất ECU2 (mục 4): ECU2 và ECU3 lấy 5 V từ **cùng một nguồn** → ngắt nguồn chung làm **ECU3 tắt theo**.
Lần thử đầu (22:07) ngắt nguồn chung: đèn đỏ tắt vì ECU3 mất điện, ST-Link mất kết nối → **không dùng kết quả này**.
Làm lại: chỉ **tháo dây +5 V ở J13 của ECU2**, giữ GND và dây CAN; ECU3 vẫn có điện từ J13 của nó.

Tự phục hồi bus (B8/B9) trên bus 3 node — rút F407 thì ECU2 vẫn ACK cho ECU3, nên kiểm thêm bước rút cả hai:

| Bước | Giờ | Đọc ECU3 | Kết luận |
|---|---|---|---|
| (a) rút nguồn F407 | 22:17:23 / 22:17:27 | ESR 0, TSR `0x1C000303`, `tx_busy` 0, `rx_isr` +197 / 3,9 s (vẫn nhận Pedal) | ĐẠT (ECU2 ACK) |
| (b) tháo thêm +5 V ECU2 | 22:18:06 / 22:18:10 | ESR TEC **128**, LEC 3, BOFF 0; TSR `0x82000808`; `tx_busy` 1117 → 1915 (+798 / 4,0 s ≈ 200/s, như 23/11); `brake` mã 2 | ĐẠT |
| (c) cấp lại F407 | 22:18:33 / 22:18:37 | TEC 19 → **0**; TSR `0x1C030303`; `tx_busy` đứng yên 5413; `tick` liên tục (không reset) | ĐẠT |
| (d) cắm lại +5 V ECU2 | 22:19:10 / 22:19:16 | `brake` mã 0; `rx_isr` +302 / 6,1 s; ESR 0; `tx_busy` 5413 | ĐẠT |

Ghi nhận khác:
- `overrun` 0, `rx_unknown` 0, `err` 0 ở mọi lần đọc ECU3. Không lần đọc mailbox nào bắt được 0x300 khi đang gạt xi-nhan (mb0/mb1 đều đang chứa 0x310), nên B2/B3 lấy theo `body` trong `g_ecu3`;
  khi đọc ở B6, mb0 = 0x300 `00 00 00 00…` khớp trạng thái công tắc
- Cửa (SW4) không có LED: trong `ecu3_body` LED đỏ PB10 là **đèn phanh**, chỉ `ecu3_io_check` dùng nó báo cửa
- LED PE10 trên F407 tắt khi ECU2 mất nguồn: bộ lọc `bus2_f407_rx` chỉ nhận 0x080; 0x300/0x310 của ECU3 vẫn được ACK (TEC ECU3 = 0) nhưng bị lọc bỏ
- ECU2 (không thuộc tiêu chí): 22:21 công tắc ở P mà `gear_low` 0 (`gear` 7), 22:24 khung đã ra số 0 (có thể chưa vào hẳn khấc; không phải đường N đã biết).
  Ga 111 (22:20) → 200 (22:24), có thể chạm núm khi chuyển dây
- Lần đo F407 đầu tiên (22:24:04 → 22:24:15) chỉ +151 / 10,8 s vì ECU2 được cấp nguồn sau F407 ~7 s; đo lại khi cả hai đã chạy: ~50/s

### Việc còn mở

- **`LockSource` tự nhảy 3 → 2 (nút) lúc 22:01–22:05**, `LockState` vẫn 0, trong khi Thắng **không bấm nút khoá**. Theo `SwcBody.c`, `LockSource` = 2 chỉ được đặt khi PA7
  được nhận là bấm (sau chống dội 30 ms); `LockState` = 0 nghĩa là số lần nhận là chẵn. Sau khi ECU3 khởi động lại (22:10) không lặp lại, B6 đếm đúng.
  23/11 cũng có 3 → 2 giữa B3 và B4, khi đó ghi là bấm nhầm lúc gạt công tắc. **Chưa rõ nguyên nhân** (chạm tay khi gạt SW3 cạnh nút, hay nhiễu PA7).
- **Kế hoạch kiểm:** để ECU3 chạy yên 30 phút, không chạm công tắc/nút, rồi đọc lại. `g_ecu3` **không có bộ đếm nút riêng**: đọc `lock` (+0x18) —
  `LockSource` còn 3 (SNA lúc khởi động) là không có lần nhận bấm nào; = 2 là có (LockState cho biết chẵn/lẻ). Muốn đếm chính xác số lần
  cần thêm bộ đếm sườn PA7 vào `g_ecu3` (sửa `main.c`, chưa làm).

## Kết quả — nạp lại với `Can.c` mới (08/12/2026, build từ `main` `b9b908b`)

`Can.c` mới: `Can_IsrRx` trả số khung, đọc lại RF0R + DSB sau vòng đọc FIFO0 (commit `bc2afa6`). Bus lúc nạp: ECU1 (Hiwonder, firmware `f8c4682`), ECU2 (nạp lại 22:22), Jetson (`can0` + gateway systemd). ST-Link chuyển từ ECU2 sang ECU3. Thiết kế chỉ có 1 cửa (SW4 = `DoorFL`): `DoorFR`/`DoorRL`/`DoorRR` luôn 0, không phải lỗi.

| # | Kiểm | Giờ | Đọc được | Kết luận |
|---|---|---|---|---|
| 0 | Mốc, firmware cũ, trước khi nạp | 22:29:58 | `magic` 0x424F4459; `tick_ms` 501525 (~8,4 phút); `err` 0; `rx_isr` 50126 (~100/s); `tx_busy`, `rx_unknown`, `esr` 0; `lock` LockSource 3 (SNA) | — |
| 1 | Build sạch | 22:29 | 0 cảnh báo; text 5380, data 4, bss 1724; `g_ecu3` ở `0x20000020` | ĐẠT |
| 2 | `stlink.sh id` (trước khi nạp) | 22:31:53 | `0x410` (F103), 3,34 V | ĐẠT |
| 3 | Nạp `stlink.sh flash` | 22:31:53 | "Download verified successfully" | ĐẠT |
| 4 | Đọc `g_ecu3` 2 lần | 22:31:57 / 22:32:08 | `magic` 0x424F4459; `tick_ms` 3115 → 13622; **`rx_isr` 311 → 1362 (+1051 / 10,5 s = 100,0/s**, bằng bản cũ: 0x080 + 0x100, mỗi khung 50/s, không có lần vào ngắt thừa); `err`, `tx_busy`, `rx_unknown`, `overrun`, `esr` 0; CAN1 TSR `0x1C000303` (TXOK0/1), ESR 0, BTR `0x00050008` | ĐẠT |
| 5 | `candump` 0x300 / 0x310, 5 s | 22:32:16 | 0x300: 50 khung, chu kỳ TB 100,00 ms (min 99,99, max 100,00). 0x310: 50 khung, TB 100,00 ms (min 99,98, max 100,01) | ĐẠT |
| 6 | `can0` Jetson | 22:32:16 và 22:35:27 | ERROR-ACTIVE, berr-counter tx 0 rx 0; bus-errors, error-warn, error-pass, bus-off đều 0 | ĐẠT |
| 7 | Gateway (gói WebSocket) | 22:32 và 22:35:35 | `ECU3_Body` = `ok` (cả `ECU1_VCU`, `ECU2_Pedal`); `BodyLost` 0 | ĐẠT |
| 8 | SW4 mở / đóng | 22:34:53 / 22:34:55 | 0x300 byte 0 = `01` / `00` (`DoorFL`) | ĐẠT |
| 9 | SW3 trái / giữa / phải / giữa | 22:34:58 → 22:35:02 | byte 1 = `01` / `00` / `02` / `00` (`TurnLeft` rồi `TurnRight`) | ĐẠT |
| 10 | SW5 phải (cos) / giữa / trái (pha) / giữa | 22:35:04 → 22:35:09 | byte 2 = `01` / `00` / `02` / `00` (`LowBeam`, `Off`, `HighBeam`, `Off`) | ĐẠT |
| 11 | Đọc lại `g_ecu3` sau khi kiểm | 22:35:35 | `tick_ms` 221394, `rx_isr` 22129 (~100/s); `err`, `tx_busy`, `rx_unknown`, `esr` 0; CAN1 ESR 0 | ĐẠT |

Log `candump` (Jetson, `/tmp/ecu3_flash_20261208_223221.log`, 22:32:21 → 22:35:27): 0x300 1872 khung, khoảng cách lớn nhất 100,04 ms (chu kỳ TB 99,78 ms vì có thêm khung gửi theo sự kiện khi đổi trạng thái); 0x310 1868 khung, lớn nhất 100,25 ms, nội dung giữ `00 03 0F 03` suốt (Unlocked, LockSource SNA). Không gửi lệnh khoá 0x500.

Ghi thêm cho mục "Việc còn mở" ở trên: `LockSource` giữ 3 (SNA) suốt ~8,4 phút chạy bản cũ trước khi nạp và suốt ~3,7 phút sau khi nạp, **kể cả lúc gạt SW3 và SW5** → trong hai khoảng này không có lần nhận bấm nhầm nào ở PA7. Khoảng đo ngắn hơn kế hoạch 30 phút nên chưa kết luận.
