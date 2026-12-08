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

Build thử 23/11 (arm-none-eabi-gcc 13.2.1): 0 cảnh báo; FLASH 3972 B, RAM 1672 B; `g_ecu2` ở `0x20000020`.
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

**23/11/2026 — ĐẠT trên bus thật (mục 1–6, 8; mục 7 chưa kiểm được).**

Node nhận là **ECU1 Hiwonder F407 chạy `tests/target/bus2_f407_rx`** (build 16/11), **không phải Jetson** (J17 chưa hàn).
Không có `candump`: dữ liệu đọc ở `s_rx_data` (`0x20000B18`, 8 byte) và `s_rx_id` (`0x20000B20`) của F407 qua ST-Link HOTPLUG.
Bus: SN65HVD230 (ECU2) ↔ VP230 + R23 (Hiwonder), tắt nguồn đo CANH–CANL ≈ 60 Ω. Chỉ có một ST-Link, chuyển qua lại giữa 2 board.

Nạp: F407 `bus2_f407_rx_exe.bin` @ 0x08000000 (Device ID 0x413), F103 `build/ecu2_pedal.elf` (0x410), mỗi board 1 lần, verify đạt.

### Phía ECU2 (đọc `g_ecu2` và thanh ghi CAN1 của F103)

| Bước | Điều kiện | Đọc được | Kết luận |
|---|---|---|---|
| Sau nạp | F407 đang chạy (chỉ gạt công tắc 20, USB-C còn cắm → vẫn có điện) | `magic` 0x50454431, `err` 0, `tick` +3453 / ~3,5 s, `tx_busy` 0, ESR 0, TSR `0x1C000003` (TXOK0 = 1), BTR `0x00050008`, mailbox 0: ID 0x080, DLC 8 | ĐẠT |
| Rút USB-C Hiwonder | không node ACK | ESR `0x00800033`: TEC 128, LEC 3 (ACK), EPVF 1, BOFF 0; TSR `0x82000008` (TXOK0 0, TERR0 1, 3 mailbox bận); `tx_busy` +340 / 3,4 s | ĐẠT (TEC dừng ở 128: lỗi ACK không đẩy node error passive lên bus-off) |
| Cắm lại USB-C | F407 ACK lại | ESR 0; TSR `0x1C030303` (TXOK0/1/2 = 1); `tx_busy` đứng yên 5704; `tick` tăng liên tục (F103 không reset) | ĐẠT |
| Số P | | `gear_low` 0x1, `gear` 0 | ĐẠT |

### Phía ECU1 (F407 `bus2_f407_rx`)

| | Đọc được | Kết luận |
|---|---|---|
| `g_init_err` | 0 | ĐẠT |
| `g_rx_ok` / `g_rx_isr` | +518 / +518 trong ~10,4 s (≈ 50 khung/s, chu kỳ ~20 ms) | ĐẠT |
| `s_rx_id` | 0x080 | ĐẠT |
| `g_esr` | 0 | ĐẠT |
| `g_act_err` | 2, không tăng suốt phiên (2 khung tới trước `StartupHook`, như GĐ 5) | ĐẠT |
| `g_rx_gap` | bỏ qua (byte 0 giờ là ga, không phải số thứ tự) | — |

### Bảng "Kiểm trên bus thật" (đọc `s_rx_data`, byte 0 ga, byte 1 phanh, byte 2 số)

| # | Làm | Đọc được | Kết luận |
|---|---|---|---|
| 1 | nhả ga (biến trở hết đầu thấp, 0,17 V), số P | `00 00 00 00 00 00 00 00`; `rx_ok` +518 / ~10,4 s → ~20 ms | ĐẠT |
| 2 | ga hết cỡ | byte 0 = `C8` | ĐẠT |
| 3 | ga ở giữa (~1,38 V) | byte 0 = `52`/`53` (82–83); vặn từ từ: `3F 3A 33 2D 2A 24 1E 18`, giảm đều 3–7 mỗi bước | ĐẠT |
| 4 | rút dây OUT | byte 0 = `FF`; cắm lại (biến trở ở đầu thấp) → `00`; vặn hết cỡ → `C8` | ĐẠT |
| 5 | giữ phanh / thả | byte 1 = `01` / `00` | ĐẠT |
| 6 | P, R, N, D | byte 2 = `00`, `01`, `02`, `03` | ĐẠT (lần đầu ở R đọc `07`: dây/núm công tắc; chỉnh lại thì `01`) |
| 7 | xoay nhanh P → R | — | **chưa kiểm được** (đọc rời rạc không bắt được khung `07` thoáng qua), chờ `candump` Jetson |
| 8 | nấc trống | byte 2 = `07` | ĐẠT (giá trị); mốc 0,33 s không đo được bằng đọc rời rạc, đã có trong unit test |

Ghi chú: biến trở ở 0,17 V cho ADC ~211 (< 300 → 0 %, > 100 → không SNA).
Mục 9 (`err` 0, TEC 0, `tx_busy` đứng yên) đã có ở bảng phía ECU2.

## Kết quả — PCB 07/12/2026

**07/12/2026 — ĐẠT trên bus thật với PCB ECU2 (mục 1–6, 8 của bảng trên; rút nguồn node nhận; nhiệt SN65HVD230). Mục 7 vẫn chưa kiểm được.**
Kết quả 23/11 ở trên (breadboard) giữ nguyên để so sánh.

Phần cứng: board Yahboom F103 cắm trên **PCB ECU2**, cấp 5 V qua **J13**, USB-C rút ra. Jumper **TERM** trên PCB cắm (ECU2 ở đầu bus),
trở "121" trên module SN65HVD230 **đã gỡ**; đầu kia là Hiwonder (R23 cố định). CANH, CANL, GND nối từ rail ECU2 sang cổng CAN của Hiwonder.
Tắt nguồn đo CANH–CANL = **63 Ω**. Một ST-Link, chuyển qua lại giữa 2 board (tắt nguồn rồi mới cắm/rút dây).

Build và nạp (STM32CubeIDE 2.3.0, arm-none-eabi-gcc 14.3.1; `scripts/` tự tìm CubeIDE):

- `scripts/f103_build.sh ecu2_pedal`: 0 cảnh báo; FLASH 3972 B, RAM 1672 B; `g_ecu2` vẫn ở `0x20000020`
- `scripts/stlink.sh id` → Device ID 0x410; `scripts/stlink.sh flash ecu2_pedal/build/ecu2_pedal.elf` 18:56:52, `Download verified successfully`
- F407 **không nạp lại**. Máy không còn `bus2_f407_rx_exe.bin` (bị gitignore, repo clone lại) để so từng byte Flash, nên nhận diện chương trình
  bằng cách đọc (bằng chứng gián tiếp): Device ID 0x413; `-halt … -run` đọc CAN1: BTR `0x001A0005`, MCR `0x00010040` (ABOM),
  `FM1R` = `FA1R` = 1, `FS1R` = 0, bộ lọc bank 0 `0x10001000` (danh sách 16 bit, ID 0x080), IER `0x2` (FMPIE0), `NVIC->ISER0` bit 20;
  trong RAM có alarm chu kỳ 100 tick (`Alarm_Esr`) → khớp `bus2_f407_rx` bản GĐ 5

Đọc: ECU2 `-r32 0x20000020 0x30 -r32 0x40006400 0x20` (HOTPLUG); F407 `-r32 0x20000B00 0x24` (HOTPLUG; `s_rx_data` ở `0x20000B18`, `s_rx_id` ở `0x20000B20`).

| # | Làm | Đọc được | Kết luận |
|---|---|---|---|
| 1 | để yên | F407 (19:03:46 → 19:03:56, 10,5 s): `g_rx_ok` 922 → 1445, `g_rx_isr` 922 → 1445 (**+523 ≈ 49,8 khung/s**), `s_rx_id` 0x080, `g_esr` 0, `g_act_err` 0, `g_init_err` 0. ECU2 (18:57:03 / 18:57:06): `magic` 0x50454431, `err` 0, `overrun` 0, `tx_busy` 0, ESR 0, TSR `0x1C000003`, BTR `0x00050008` | ĐẠT |
| 2 | ga hết đầu thấp / hết cỡ | byte 0 = `00` (19:04:38) / `C8` (19:05:02) | ĐẠT |
| 3 | ga ở giữa, đồng hồ J7 OUT = **1,39 V** | byte 0 = `53` (83), 3 lần đọc giống nhau (19:06:07). Tính: 1,39 V → ADC ≈ 1725 → (1725 − 300) / 3450 × 200 ≈ 82,6 | ĐẠT |
| 3b | vặn từ từ từ giữa về đầu thấp (~12 s) | 19:06:38–50: `53 52 51 4D 48 42 40 3B 35 2D 29 26 21 1E 1C 18 16 12 0F 0B 07 03 00`, giảm đều, không tăng ngược, không lọt `FF`; `g_esr` 0 suốt lúc đo | ĐẠT |
| 4 | rút dây OUT ở J7 (ga đang `70`) | byte 0 = **`FF`** (19:10:27), byte 1, 2 không đổi; cắm lại → `70` (19:11:45) | ĐẠT |
| 5 | giữ phanh / thả | byte 1 = `01` (19:07:08) / `00` (19:07:19) | ĐẠT |
| 6 | P, R, N, D | byte 2 = `00` (19:07:52), `01` (19:08:03), `02` (19:08:12, 4 lần đọc ổn định), `03` (19:08:23) | ĐẠT, lần đầu ở cả 4 nấc |
| 7 | xoay nhanh P → R | — | **chưa kiểm được**, vẫn chờ `candump` Jetson |
| 8 | nấc trống (nấc 5) | byte 2 = `07` (19:08:37) | ĐẠT (giá trị) |

Rút nguồn node nhận (đọc ECU2, ST-Link ở F103; bật Hiwonder trước rồi mới cấp J13):

| Bước | Giờ | Đọc được | Kết luận |
|---|---|---|---|
| Mốc | 19:15:29 / 19:15:33 | ESR 0, TSR `0x1C000003`, `tx_busy` 0, `tick_ms` 7856 → 11256 | — |
| Rút nguồn Hiwonder | 19:16:13 / 19:16:17 | ESR **`0x00800033`**: TEC 128, LEC 3 (ACK), EPVF 1, **BOFF 0**; TSR `0x82000008` (TERR0, 3 mailbox bận); `tx_busy` 361 → 703 (+342 / 3,4 s); `err` 0, `overrun` 0 | ĐẠT |
| Cấp lại Hiwonder | 19:16:31 / 19:16:34 | ESR 0; TSR `0x1C030303` (TXOK0/1/2); `tx_busy` đứng yên 1663; `tick_ms` 51866 → 55285 → 69360 → 72811 liền mạch (F103 **không reset**); **LED PE10 nháy lại** | ĐẠT |
| Nhiệt SN65HVD230 | sau ~20 phút chạy (lần chạy liên tục cuối ~2 phút) | Thắng chạm tay: **mát** | ĐẠT |

So với 23/11 (breadboard):

- Tốc độ khung như cũ (~50 khung/s; 23/11: +518 / 10,4 s). `g_act_err` = 0 (23/11: 2) vì lần này ECU2 bật sau F407, không có khung dồn trong FIFO0 trước `StartupHook`
- Ga giữa `53` ở 1,39 V (23/11: `52`/`53` ở 1,38 V); vặn từ từ giảm đều như cũ
- Rút nguồn node nhận: ESR, TSR và tốc độ tăng `tx_busy` **giống hệt** 23/11 (`0x00800033`, `0x82000008`, +340 / 3,4 s, cấp lại `0x1C030303`)
- Số: đạt ngay lần đầu cả 4 nấc (23/11: R lần đầu ra `07` do dây). Đường N (PA5) từng chập chờn ở `ecu2_io_check` 07/12, lần này không gặp; vẫn chưa sửa
- Mới: F407 khởi động lại trong lúc ECU2 đang gửi liên tục không có ACK vẫn nhận lại bình thường (LED nháy) → cách bật ngắt trong `StartupHook` (16/11) vẫn đúng.
  Sau lần khởi động lại này chỉ quan sát LED, **chưa đọc bộ đếm phía F407** (ST-Link đang ở ECU2)

## Kết quả — nạp lại với `Can.c` mới (08/12/2026, build từ `main` `97b2d2c`)

`Can.c` mới: `Can_IsrRx` trả số khung đã đọc, đọc lại RF0R + DSB sau vòng đọc FIFO0 (commit `bc2afa6`). ECU2 chỉ gửi 0x080, không bật ngắt nhận nên thay đổi này không làm đổi hành vi. Nạp lại để firmware trên bus khớp với `main`.

Bus lúc nạp: ECU1 (Hiwonder, firmware `f8c4682`), ECU3, Jetson (`can0` + gateway systemd) đang chạy. ST-Link chuyển sang ECU2 khi ECU2 tắt nguồn.

| # | Kiểm | Giờ | Đọc được | Kết luận |
|---|---|---|---|---|
| 1 | Build sạch | 22:22 | 0 cảnh báo; text 3968, data 4, bss 1668 (FLASH 3972 B, RAM 1672 B); `g_ecu2` ở `0x20000020` | ĐẠT |
| 2 | `stlink.sh id` | 22:22 | Device ID `0x410` (F103), 3,33 V | ĐẠT |
| 3 | Nạp `stlink.sh flash` | 22:22:38 | "Download verified successfully" | ĐẠT |
| 4 | Đọc `g_ecu2` 2 lần | 22:22:42 / 22:22:47 | `magic` 0x50454431; `tick_ms` 3951 → 9445; `loops` 395 → 944 (≈ 100/s); `err` 0, `tx_busy` 0, `overrun` 0, `esr` 0; CAN1 TSR `0x1C000003` (TXOK0), ESR 0, BTR `0x00050008` | ĐẠT |
| 5 | `candump` 0x080, 5 s | 22:23:04 | 250 khung; chu kỳ TB 20,00 ms (min 19,99, max 20,00) | ĐẠT |
| 6 | `can0` Jetson | 22:23:04 và 22:24:51 | ERROR-ACTIVE, berr-counter tx 0 rx 0; bus-errors, error-warn, error-pass, bus-off đều 0 | ĐẠT |
| 7 | Gateway (gói WebSocket) | 22:23 và 22:25 | `ECU2_Pedal` = `ok` (cả `ECU1_VCU`, `ECU3_Body`); `PedalLost` 0 | ĐẠT |
| 8 | Thắng vặn ga 0 → max → 0 | 22:24:17 → 22:24:24 | byte 0 tăng từ `01` (22:24:17,5) tới `C8` (22:24:18,9), về `00` (22:24:23,9); gặp 156 giá trị khác nhau từ `00` đến `C8`, không có `FF` | ĐẠT |
| 9 | Thắng gạt D → N → R → P → R → N → D | 22:24:33 → 22:24:41 | byte 2: `03` → `02` → `01` → `00` → `01` → `02` → `03`, không lọt nấc trống `07` | ĐẠT |
| 10 | Đọc lại `g_ecu2` sau khi kiểm | 22:25:01 | `err` 0, `tx_busy` 0, `overrun` 0, `esr` 0; CAN1 ESR 0 | ĐẠT |

Log `candump` (Jetson, `/tmp/ecu2_flash_20261208_222320.log`, 22:23:20 → 22:24:51): 4582 khung trong 91,6 s = **50,0 khung/s**, khoảng cách lớn nhất giữa 2 khung 20,06 ms → ECU1 không thể vào `PedalLost` trong lúc kiểm. Phanh (byte 1) giữ `00` suốt lần này, không kiểm.
