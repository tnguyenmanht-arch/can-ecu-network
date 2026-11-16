# bus2_f407_rx — test bus thật 2 board, phía NHẬN (Hiwonder V1.2, Trampoline)

Mốc 1 bước 2. Đi cặp với [`../bus2_f103_tx`](../bus2_f103_tx/README.md) (F103 gửi 0x080 mỗi 100 ms).

## Mục tiêu

```
F103 gửi 0x080 (byte 0 = số thứ tự) → bus → VP230 → PD0 → FIFO0 → ngắt CAN1_RX0 (IRQ 20)
  → ISR can_rx_isr (loại 2): can_receive = đọc + nhả FIFO0, ActivateTask(Task_CanRx)
  → Task_CanRx: ID 0x080 → g_rx_ok++, so byte 0 với lần trước + 1 (lệch → g_rx_gap++), đảo LED PE10
Alarm_Esr (100 tick) → Task_EsrCopy: g_esr = CAN1->ESR
```

> Sơ đồ trên và các mục tới hết "Gỡ lỗi 30–31/10" là bản **Mốc 1** (driver `bxcan.c`, code ở tag `gd4-bxcan`). Từ GĐ 5 ISR gọi `Can_IsrRx`, ngắt bật trong `StartupHook`: xem mục GĐ 5 ở cuối.

- Khung từ `f407_can_loopback` (code ở tag `gd4-bxcan`): giữ `main` (LED, bíp, `DBG_SLEEP`, `FMPIE0`, `NVIC_EnableIRQ`), ISR2 `can_rx_isr`, `Task_CanRx`; bỏ `Task_CanTx` và `Alarm_CanTx`
- CAN1 **chế độ thường**: `Can_Init(0x001A0005U)` = BRP 5 (chia 6), TS1 10 (11 tq), TS2 1 (2 tq), LBKM = 0 → 42 MHz / 6 / 14 = **500 kbit/s**, mẫu 85,7 %
- bxCAN F407 tự **ACK** mọi khung đúng trên bus (ở phần cứng, trước bộ lọc), nên F103 gửi xong được khi F407 đã thoát init
- `g_esr` có vì thanh ghi ngoại vi đọc HOTPLUG lúc IDLE ngủ `wfe` ra rác (`CLAUDE.md` mục 4); task chép ra RAM thì đọc không cần halt

## Build

```bash
scripts/trampoline_build.sh tests/target/bus2_f407_rx
```

Build 30/10: 0 lỗi, chỉ có cảnh báo RWX của linker script Trampoline (như mọi app trước); file app + `bxcan.c` + `can_port_f407.c` biên dịch riêng với `-Wall -Wextra`: 0 cảnh báo. text 7375 / data 2808 / bss 1069; `.bin` 10196 byte.

## Nạp (ST-Link ở H1) — CHỈ khi đã xác nhận

Đấu như `f407_blink`: H1 chân 3 SWCLK, chân 5 GND, chân 7 SWDIO, không nối 3.3V; board cấp điện qua USB-C (cổng download); công tắc 20 OFF, không motor/servo. Đấu bus: xem README bên gửi.

```bash
"C:/ST/STM32CubeIDE_2.1.1/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.400.202601091506/tools/bin/STM32_Programmer_CLI.exe" \
  -c port=SWD -w tests/target/bus2_f407_rx/bus2_f407_rx_exe.bin 0x08000000 -v -rst
```

## Đọc khi đang chạy

RAM đọc HOTPLUG không cần halt:

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=HOTPLUG -r32 0x20000B00 0x14 -r32 0x200000F0 4
```

Thanh ghi ngoại vi phải halt chớp nhoáng:

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=HOTPLUG -halt -r32 0x40006404 4 -r32 0x4000640C 4 -r32 0x40006414 4 -r32 0x40006418 4 -r32 0x4000641C 4 -r32 0xE000E100 4 -run
```

Địa chỉ (từ `bus2_f407_rx.map`, build 30/10; build lại thì kiểm lại):

| Biến | Địa chỉ | Kích thước | Ý nghĩa |
|---|---|---|---|
| `g_esr` | `0x20000B00` | 4 | bản sao `CAN1->ESR`, cập nhật mỗi 100 ms |
| `g_rx_gap` | `0x20000B04` | 4 | số lần byte 0 ≠ lần trước + 1 |
| `g_rx_ok` | `0x20000B08` | 4 | số khung 0x080 Task_CanRx đã xử lý |
| `g_rx_isr` | `0x20000B0C` | 4 | số lần ISR đọc được khung (mọi ID) |
| `g_init_err` | `0x20000B10` | 1 | byte thấp của word; 0 OK, 1 kẹt vào init, 2 kẹt thoát init. Byte kế: `s_have_last`, `s_last_seq`, `s_rx_dlc` |
| `tpl_time_counter` | `0x200000F0` | 4 | tăng ≈ 1000/s |
| `CAN1->MSR` / `RF0R` / `IER` / `ESR` / `BTR` | `0x40006404` / `0C` / `14` / `18` / `1C` | 4 | cần `-halt`. BTR phải = `0x001A0005` (bit 30 LBKM = 0) |
| `NVIC->ISER0` | `0xE000E100` | 4 | bit 20 = CAN1_RX0 |

Giải mã ESR: xem README bên gửi (REC [31:24], TEC [23:16], LEC [6:4], BOFF/EPVF/EWGF bit 2/1/0).

## Tiêu chí đạt (chung với bus2_f103_tx)

Đọc lần A, chờ 10 s, đọc lần B:

| Biến | Mong đợi |
|---|---|
| `g_init_err` | 0 |
| `g_rx_ok` | +~100 |
| `g_rx_isr` | +~100, bằng `g_rx_ok` (chỉ có 1 node gửi 0x080) |
| `g_rx_gap` | 0 (cộng 1 nếu F103 bị reset giữa chừng: số thứ tự quay về 0) |
| `g_esr` | TEC = REC = 0 |
| LED PE10 | nháy ~5 lần/s (đảo mỗi khung, 10 khung/s) |
| F103 | `g_tx_done` +~100, `g_tx_busy` +0, TEC = REC = 0 (xem README bên gửi) |

## Chẩn đoán

| Triệu chứng | Nghi ở đâu | Kiểm tiếp |
|---|---|---|
| `g_init_err` = 2 | PD0 không thấy 11 bit lặn nên không thoát init | Bus bị giữ trội (CANH chập CANL, dây TX/RX của transceiver nối sai) |
| F103 `g_tx_busy` tăng, `g_tx_done` đứng; ở đây mọi bộ đếm = 0 | **Không ai ACK** → F407 không thấy khung | F407 có chạy không (nghe bíp, `tpl_time_counter` tăng); dây CANH/CANL, GND chung; BTR 2 bên. Hiwonder: CANH/CANL ra ở header H1, đối chiếu board thật |
| F103 đạt (`g_tx_done` tăng) mà `g_rx_isr` = 0 | Khung tới bxCAN (đã ACK) nhưng **ngắt không tới** | `-halt`: `RF0R` FMP0 > 0 → khung nằm trong FIFO mà không ngắt: `IER` bit 1, `ISER0` bit 20. FMP0 = 0 → bộ lọc không cho qua: kiểm `can_filter_accept_all` trong `Can_Init` |
| `g_rx_isr` tăng mà `g_rx_ok` = 0 | Task_CanRx không chạy, hoặc ID khác 0x080 | `ActivateTask` trả lỗi (STATUS = EXTENDED); `s_rx_id` (0x20000B1C) |
| `g_rx_gap` > 0 và tăng dần | Mất khung | ISR ghi đè bộ đệm 1 khung trước khi task kịp chép (ACTIVATION = 1); hoặc FIFO tràn (`RF0R` FOVR0) |
| `g_rx_isr` tăng vọt, `tpl_time_counter` gần như đứng | Bão ngắt: FIFO không được nhả | ISR phải gọi `Can_IsrRx` (đọc + ghi `RFOM0`; Mốc 1 là `can_receive`) |
| TEC/REC > 0 tăng dần | Lỗi lẻ tẻ trên dây | Trở đầu cuối (≈ 60 Ω giữa CANH–CANL khi tắt nguồn), dây xoắn, tiếp xúc |

## Kết quả 31/10/2026 — ĐẠT

Bus thật 2 node: F103 **board 1** (`bus2_f103_tx`) + SN65HVD230, **bộ dây mới** ↔ Hiwonder V1.2 (`bus2_f407_rx`). Điện trở CANH–CANL đo khi tắt nguồn: **53,8 Ω** (2 trở 120 Ω song song, mong đợi ≈ 60 Ω). Đọc RAM bằng HOTPLUG, không halt; mỗi lần chỉ một ST-Link nên 2 phía đo lệch giờ nhau.

**Phía gửi — F103 board 1** (`-r32 0x20000020 0x18`):

| | Giờ | `g_tx_req` | `g_tx_done` | `g_tx_busy` | `g_tick_ms` | `g_esr` |
|---|---|---|---|---|---|---|
| A | 12:26:10.077 | 600 | 599 | 0 | 60009 | `0x00000000` |
| B | 12:26:20.364 | 702 | 701 | 0 | 70264 | `0x00000000` |
| Hiệu | | **+102** ✅ | **+102** ✅ | **+0** ✅ | +10255 ms | TEC = REC = 0, LEC = 0 ✅ |

`g_init_err` = 0, `g_clk_err` = 0. `g_tx_busy` = 0 từ lúc khởi động: có ACK ngay từ khung đầu.

**Phía nhận — F407** (`-r32 0x20000B00 0x14`):

| | Giờ | `g_rx_ok` | `g_rx_isr` | `g_rx_gap` | `s_last_seq` | `g_esr` |
|---|---|---|---|---|---|---|
| A | 12:29:55.870 | 461 | 461 | 0 | 204 | `0x00000000` |
| B | 12:30:06.180 | 564 | 564 | 0 | 51 | `0x00000000` |
| Hiệu | 10,31 s | **+103** ✅ | **+103** ✅ | **0** ✅ | 204 + 103 = 307 → 307 − 256 = 51 ✅ | TEC = REC = 0, LEC = 0 ✅ |

`g_init_err` = 0. Số thứ tự khớp tuyệt đối (qua cả lúc quay vòng 255 → 0), `g_rx_isr` = `g_rx_ok` (mọi khung là 0x080). **LED PE10 nháy đều** ✅.

## Gỡ lỗi 30–31/10

Lỗi nằm ở phía gửi (dây CAN RX → PB8 của F103 tiếp xúc chập chờn), phía F407 không phải sửa gì. Chi tiết: [`../bus2_f103_tx/README.md`](../bus2_f103_tx/README.md#gỡ-lỗi-3031-10).

## GĐ 5 (16/11): chuyển sang Can.h — lần đầu Can.c chạy trên F407 + Trampoline

### Thay đổi so với Mốc 1

```
Mốc 1:  main: Can_Init + CAN1->IER |= FMPIE0 + NVIC_EnableIRQ   (bxcan.c, nhận tất cả; tag gd4-bxcan)
        ISR can_rx_isr: can_receive → ActivateTask

GĐ 5:   main: Can_Init (bật ABOM) → Can_SetRxFilter({0x080}) → Can_EnableRxIrq
        ISR can_rx_isr: Can_IsrRx            (MCAL: đọc + nhả FIFO, tối đa 3 khung)
          → CanIf_RxIndication (stub trong bus2_f407_rx.c: chép bộ đệm, ActivateTask)
          → Task_CanRx (không đổi)
```

- OIL: `APP_SRC` `bxcan.c` → `Can.c`; thêm `CFLAGS -I../../../bsw/include`, `-I../../../bsw/canif`
- Biến mới `g_act_err`: số lần `ActivateTask` trả lỗi; không được tăng trong lúc đo (xem tiêu chí)
- `g_init_err`: 0 OK, 1 `Can_Init` lỗi, 2 `Can_SetRxFilter` lỗi
- `bsw/include/Std_Types.h` sửa cho khỏi xung đột với Trampoline (`E_OK`, `E_NOT_OK`, `Std_ReturnType`), xem chú thích đầu file đó
- **Bật ngắt CAN trong `StartupHook`, không trong `main`** (OIL `STARTUPHOOK = TRUE`). Xem mục "Gỡ lỗi 16/11" dưới

### Địa chỉ (build 16/11)

Từ `bus2_f407_rx.map` (đối chiếu `arm-none-eabi-nm`). Các biến `g_*` nằm liền nhau từ `0x20000B00`:

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=HOTPLUG -r32 0x20000B00 0x18 -r32 0x200000F0 4
```

| Biến | Địa chỉ | Kích thước |
|---|---|---|
| `g_act_err` | `0x20000B00` | 4 |
| `g_esr` | `0x20000B04` | 4 |
| `g_rx_gap` | `0x20000B08` | 4 |
| `g_rx_ok` | `0x20000B0C` | 4 |
| `g_rx_isr` | `0x20000B10` | 4 |
| `g_init_err` | `0x20000B14` | 1 (byte thấp của word; byte kế: `s_have_last`, `s_last_seq`) |
| `tpl_time_counter` | `0x200000F0` | 4 |

⚠️ Khác bảng địa chỉ Mốc 1 ở trên (thêm `g_act_err` nên mọi biến dời 4 byte).

### Tiêu chí đạt

Pha 1 (chạy thường) giống Mốc 1, thêm: `g_act_err` không tăng trong lúc đo (hiệu A→B = 0); giá trị ban đầu ≤ 2 là bình thường: 3 khung dồn trong FIFO0 trước StartupHook, một lần ngắt đọc hết 3, stub chỉ ActivateTask được lần đầu (ACTIVATION = 1). CanIf thật chép vào bộ đệm từng PDU nên không gặp; `-halt` đọc `CAN1->FA1R` = `0x1` (chỉ bank 0 bật), `FM1R` bit 0 = 1 (chế độ danh sách).

Pha 3 (sau khi F103 rút/cắm lại dây RX, xem README bên gửi): `g_rx_ok` lại +~100 / 10 s, `g_rx_gap` tăng 1–2, `g_act_err` không tăng (hiệu = 0, như Pha 1). REC trong `g_esr` có thể tăng trong lúc lỗi (F407 thấy cờ lỗi của F103) rồi giảm dần về 0 — F407 là bên nhận nên không bị bus-off.

### Pha 1 phía F407, 16/11 (bản StartupHook, commit `44fe7d1`) — ĐẠT

Nạp 16:00:34 (F103 đã chạy và gửi từ trước). `-r32 0x20000B00 0x18 -r32 0x200000F0 4`:

| | Giờ | `g_act_err` | `g_esr` | `g_rx_gap` | `g_rx_ok` | `g_rx_isr` | `g_init_err` | `s_last_seq` | `tpl_time_counter` |
|---|---|---|---|---|---|---|---|---|---|
| A | 16:00:43.732 | 2 | `0x00000000` | 0 | 92 | 94 | 0 | 15 | 9102 |
| B | 16:00:54.415 | 2 | `0x00000000` | 0 | 199 | 201 | 0 | 122 | 19795 |
| Hiệu | 10,68 s | **+0** ✅ | REC = TEC = 0, LEC = 0 ✅ | **0** ✅ | **+107** ✅ | **+107** ✅ | ✅ | +107 | +10693 |

`-halt … -run` (16:00:54.693): `FA1R` = `0x00000001` ✅, `FM1R` = `0x00000001` ✅.
`g_rx_isr − g_rx_ok` = 2 = `g_act_err`: đúng 2 khung bị ghi đè trong đợt dồn 3 khung lúc khởi động.

### Gỡ lỗi 16/11: HardFault vì bật ngắt CAN trước StartOS

**Triệu chứng (bản đầu tiên, `Can_EnableRxIrq()` gọi trong `main`):** Pha 1 F407 mọi bộ đếm = 0, `tpl_time_counter` = 0 (OS chưa từng chạy).

**Đọc bằng `-halt` (chỉ đọc):**

| Thanh ghi | Giá trị | Nghĩa |
|---|---|---|
| xPSR | `0x81000003` | exception 3 = HardFault |
| PC | `0x08001CAC` | vòng lặp vô tận trong `HardFault_Handler` |
| LR | `0xFFFFFFF1` | lỗi xảy ra khi CPU đang trong một ngắt khác (Handler mode) |
| NVIC IABR0 | bit 20 = 1 | ngắt **CAN1_RX0 đang active** khi HardFault chen vào |
| CFSR | `0x400` | IMPRECISERR: ghi dữ liệu vào địa chỉ sai (lỗi bus không chính xác) |
| HFSR | `0x40000000` | FORCED: BusFault bị nâng thành HardFault |
| CAN1 RF0R | `0x1B` | FIFO0 đầy 3 khung + tràn: không ai nhả FIFO nữa |

**Nguyên nhân:** F103 chạy trước, không ai ACK nên gửi lại liên tục → F407 vừa thoát init là có khung ngay, rơi vào lúc `beep_once()` (trước `StartOS`). Trampoline không khoá ngắt lúc reset (`tpl_startup.S` không có `cpsid`), nên ISR2 chạy khi kernel (`tpl_kern`) chưa khởi tạo → ghi sai địa chỉ → HardFault. Mốc 1 cũng bật ngắt trong `main` nhưng không gặp vì hôm đó khung đầu tiên tới sau `StartOS` (may mắn về thứ tự bật board).

**Sửa:** chuyển `Can_EnableRxIrq()` vào `StartupHook` — Trampoline gọi hook này bên trong `StartOS`, sau `tpl_init_os` (`os/tpl_os_os_kernel.c`). Đúng như thiết kế trong `Can.h`.

**Bài học:** với OS, **không bật ngắt ISR loại 2 trước `StartOS`**. Khởi tạo ngoại vi ở `main` được, nhưng công tắc ngắt phải bật trong `StartupHook`.

## Kết quả 16/11 — GĐ 5 — ĐẠT

Nhánh `feat/can-mcal`: F103 build từ `73fd560`, F407 từ `44fe7d1` (bật ngắt trong `StartupHook`).
Cách gây lỗi A: rút dây CAN RX ở phía module F103 khoảng 3 s rồi cắm lại (16:07:56).
Đọc RAM bằng HOTPLUG, không halt. Chỉ một ST-Link: đo F407 (Pha 1) → F103 (Pha 1, Pha 2, Pha 3) → F407 (Pha 3).

**F407** (`-r32 0x20000B00 0x18 -r32 0x200000F0 4`):

| | Giờ | `g_act_err` | `g_esr` | `g_rx_gap` | `g_rx_ok` | `g_rx_isr` | `g_init_err` | `s_last_seq` | `tpl_time_counter` |
|---|---|---|---|---|---|---|---|---|---|
| Pha 1 A | 16:00:43.732 | 2 | `0x00000000` | 0 | 92 | 94 | 0 | 15 | 9102 |
| Pha 1 B | 16:00:54.415 | 2 | `0x00000000` | 0 | 199 | 201 | 0 | 122 | 19795 |
| Pha 1 hiệu | 10,68 s | **+0** ✅ | TEC = REC = 0 ✅ | **0** ✅ | **+107** ✅ | **+107** ✅ | ✅ | | +10693 |
| Pha 3 E | 16:14:35.911 | 2 | `0x00000000` | 0 | 371 | 373 | 0 | 240 | 36972 |
| Pha 3 F | 16:14:46.777 | 2 | `0x00000000` | 0 | 479 | 481 | 0 | 92 | 47827 |
| Pha 3 hiệu | 10,87 s | **+0** ✅ | TEC = REC = 0 ✅ | **0** ✅ | **+108** ✅ | **+108** ✅ | ✅ | 240 + 108 − 256 = 92 ✅ | +10855 |

Pha 1 `-halt … -run`: `CAN1->FA1R` = `0x00000001` ✅ (chỉ bank 0), `FM1R` = `0x00000001` ✅ (chế độ danh sách).

- `g_act_err` = 2 ở cả hai lần khởi động, không tăng trong lúc đo (đạt tiêu chí "hiệu = 0"): 3 khung dồn trong FIFO0 trước `StartupHook`, một lần ngắt đọc hết 3, stub chỉ `ActivateTask` được lần đầu (`ACTIVATION = 1`); `g_rx_isr − g_rx_ok` = 2 khớp. CanIf thật chép vào bộ đệm từng PDU nên không gặp
- **Tiêu chí Pha 3 phía F407 sửa cho lần khởi động lại:** theo quy tắc cắm/rút khi tắt nguồn, Thắng **tắt F407** rồi mới chuyển ST-Link sang H1 và bật lại → bộ đếm F407 về 0. Nên Pha 3 phía F407 kiểm: `g_rx_ok` +~100 / 10 s, `g_rx_isr` cùng hiệu, `g_rx_gap` hiệu = 0, `g_act_err` hiệu = 0, TEC = REC = 0. **"`g_rx_gap` tăng 1–2" KHÔNG kiểm** (bộ đếm đã mất)
- **Bằng chứng F407 chạy tiếp sau đợt lỗi** (trước khi tắt để chuyển ST-Link): F103 được ACK +106 khung sau khi cắm lại dây RX, mà F407 là node duy nhất khác trên bus; và Thắng thấy **LED PE10 nháy lại** sau khi cắm dây RX — LED đảo trong `Task_CanRx`, nên cả chuỗi ISR → `Can_IsrRx` → CanIf stub → task vẫn chạy
- ⚠️ Lần đọc E/F đầu tiên (16:11) ra toàn số rác đứng yên vì **ST-Link vẫn nối với F103** (`0x20000B00` là vùng RAM F103 không dùng). Bài học: chạy `-c port=SWD mode=HOTPLUG` xem **Device ID** (F407 = `0x413`, F103 = `0x410`) trước khi đọc

**F103** (`-r32 0x20000020 0x2C`):

| | Giờ | `g_tx_done` | `g_tx_req` | `g_tx_busy` | `g_boff_enter` | `g_boff_exit` | `g_boff_ms` | `g_tec_max` | `g_esr` | `g_tick_ms` |
|---|---|---|---|---|---|---|---|---|---|---|
| Pha 1 A | 16:06:06.113 | 335 | 336 | 45 | 0 | 0 | 0 | 128 | `0x00000000` | 38131 |
| Pha 1 B | 16:06:16.934 | 443 | 444 | 45 | 0 | 0 | 0 | 128 | `0x00000000` | 48953 |
| Pha 1 hiệu | 10,82 s | **+108** ✅ | **+108** ✅ | **+0** ✅ | **+0** ✅ | 0 | 0 | — | TEC = REC = 0 ✅ | |
| Mốc (trước khi rút) | 16:06:28.689 | 561 | 562 | 45 | 0 | 0 | 0 | 128 | `0x00000000` | 60719 |
| Pha 3 C | 16:08:12.467 | 1557 | 1558 | 86 | 982 | 982 | 3412 | 248 | `0x00000000` | 164491 |
| Pha 3 D | 16:08:23.045 | 1663 | 1664 | 86 | 982 | 982 | 3412 | 248 | `0x00000000` | 175079 |
| Pha 3 C→D | 10,59 s | **+106** ✅ | +106 | +0 | +0 | +0 | +0 | — | BOFF 0, TEC = REC = 0 ✅ | |

`g_init_err` = 0, `g_clk_err` = 0, `g_abom` = 1 ở mọi lần đọc.

- Pha 1: `g_tx_busy` = 45 và `g_tec_max` = 128 có từ lúc khởi động (16:05:28): ~4,5 s đầu chưa có ACK (F407 chưa sẵn sàng) → TEC lên 128 (error passive, lỗi ACK), không bus-off. Tiêu chí tính theo hiệu nên không ảnh hưởng
- Pha 3: **`g_boff_enter` = 982 ≥ 1 ✅; `g_boff_exit` = `g_boff_enter` = 982 ✅** (lần nào vào bus-off cũng tự thoát nhờ ABOM); tổng thời gian bus-off `g_boff_ms` = 3412 ms ≈ thời gian rút dây; trong lúc lỗi `g_tx_busy` +41 (45 → 86), `g_tec_max` lên 248
- Pha 3: **`g_tx_done` lại +106 / 10,59 s mà không reset board ✅** — `g_tick_ms` liền mạch từ mốc (60719 → 175079)
