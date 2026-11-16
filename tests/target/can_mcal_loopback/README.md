# can_mcal_loopback — test module Can (MCAL) trên STM32F103 (GĐ 5)

Kiểm 4 phần mới của `drivers/bxcan/Can.c` so với `bxcan.c` (GĐ 4), ở chế độ **loopback**
(chip tự nhận khung mình gửi, không cần node thứ hai):

| Phần mới | Cách test | Dấu hiệu đạt |
|---|---|---|
| 3 mailbox | mỗi 100 ms gửi dồn 4 khung: 0x080, 0x100, 0x300, 0x500 | khung thứ 4 gặp `CAN_BUSY` rồi gửi lại được |
| Lọc theo danh sách | `Can_SetRxFilter({0x080, 0x100, 0x500})`, 0x300 không có trong danh sách | 0x300 không bao giờ tới CanIf |
| Ngắt nhận | khung vào qua `USB_LP_CAN1_RX0_IRQHandler → Can_IsrRx → CanIf_RxIndication` | bộ đếm theo ID tăng đều |
| ABOM | đọc lại bit ABOM trong `CAN1->MCR` | `g_abom = 1` |

`CanIf_RxIndication` trong `main.c` là bản **giả (stub)**: chỉ đếm khung theo ID và kiểm nội dung.
Khi có `bsw/canif/CanIf.c` thật thì bỏ stub.

## Build

```bash
scripts/f103_build.sh tests/target/can_mcal_loopback
```

Chỉ build, không tự nạp. Nạp qua ST-Link, chỉ khi Thắng xác nhận:

```bash
STM32_Programmer_CLI.exe -c port=SWD -w tests/target/can_mcal_loopback/build/can_mcal_loopback.elf -v -rst
```

## Tiêu chí đạt (sau 10 s = 100 chu kỳ)

| Biến | Mong đợi | Nếu sai thì nghi |
|---|---|---|
| `g_clk_err`, `g_init_err` | 0 | clock / kẹt init |
| `g_abom` | 1 | Can_Init không bật ABOM |
| `g_tx_ok` | ≈ 400 | — |
| `g_tx_busy` | ≈ 100 (1 lần/chu kỳ) | 0 → chỉ có < 4 khung dồn, hoặc mailbox giải phóng quá nhanh |
| `g_tx_fail` | 0 | mailbox kẹt, không gửi được |
| `g_rx_080`, `g_rx_100`, `g_rx_500` | ≈ 100 mỗi biến | 0 hết → quên bật ngắt (FMPIE0 hoặc NVIC) hoặc bộ lọc sai |
| `g_rx_other` | 0 | bộ lọc để lọt ID ngoài danh sách |
| `g_rx_bad` | 0 | đọc sai byte / đọc lại khung cũ |
| `g_isr` | 100 … 300 | rất lớn và tăng liên tục → bão ngắt (không nhả FIFO) |

## Kết quả 16/11/2026 — ĐẠT

Board F103 Yahboom (board 1), loopback, không nối bus. Build từ commit `cb88ffe`, nạp lúc 15:25:23
(`-w … .elf -v -rst`: Device ID 0x410, `Download verified successfully`). Đọc RAM bằng HOTPLUG, không halt:

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=HOTPLUG -r32 0x20000020 0x34
```

Địa chỉ (từ `build/can_mcal_loopback.map`): `g_rx_bad` 0x20000020, `g_rx_other` 0x24, `g_rx_500` 0x28,
`g_rx_100` 0x2C, `g_rx_080` 0x30, `g_isr` 0x34, `g_tx_fail` 0x38, `g_tx_busy` 0x3C, `g_tx_ok` 0x40,
`g_seq` 0x44 (1 byte), `g_abom` 0x48, `g_init_err` 0x4C (1 byte), `g_clk_err` 0x4D (1 byte), `g_tick_ms` 0x50.

| Biến | A (15:25:47.530) | B (15:25:57.629) | Hiệu | Tiêu chí | |
|---|---|---|---|---|---|
| `g_clk_err` | 0 | 0 | — | 0 | ✅ |
| `g_init_err` | 0 | 0 | — | 0 | ✅ |
| `g_abom` | 1 | 1 | — | 1 | ✅ |
| `g_tx_ok` | 952 | 1356 | **+404** | ≈ 400 | ✅ |
| `g_tx_busy` | 238 | 339 | **+101** | ≈ 100 | ✅ |
| `g_tx_fail` | 0 | 0 | 0 | 0 | ✅ |
| `g_rx_080` | 238 | 339 | **+101** | ≈ 100 | ✅ |
| `g_rx_100` | 238 | 339 | **+101** | ≈ 100 | ✅ |
| `g_rx_500` | 238 | 339 | **+101** | ≈ 100 | ✅ |
| `g_rx_other` | 0 | 0 | 0 | 0 | ✅ |
| `g_rx_bad` | 0 | 0 | 0 | 0 | ✅ |
| `g_isr` | 714 | 1017 | **+303** | 100 … 300 | ✅ (xem ghi chú) |
| `g_seq` (1 byte) | 238 | 83 | +101 (238 + 101 − 256 = 83) | — | |
| `g_tick_ms` | 23892 | 33983 | +10091 ms | — | |

- Khoảng đo 10,09 s = **101 chu kỳ**, nên mọi bộ đếm "≈ 100" ra 101 và `g_tx_ok` ra 4 × 101 = 404
- Số liệu tích luỹ khớp tuyệt đối: lần A sau 238 chu kỳ có `g_tx_ok` = 4 × 238 = 952, mỗi `g_rx_*` = 238, `g_isr` = 3 × 238 = 714
- **3 mailbox:** mỗi chu kỳ đúng 1 lần `CAN_BUSY` (khung thứ 4), gửi lại được, `g_tx_fail` = 0
- **Lọc danh sách:** gửi 4 ID/chu kỳ nhưng chỉ 3 ID tới CanIf, `g_rx_other` = 0 → 0x300 bị phần cứng bỏ
- **Ngắt nhận:** khung vào qua `USB_LP_CAN1_RX0_IRQHandler → Can_IsrRx → CanIf_RxIndication`, nội dung đúng (`g_rx_bad` = 0)
- **`g_isr`** = 3,0 lần/chu kỳ, tức mỗi khung một lần ngắt (+303 trong 101 chu kỳ; quy về 100 chu kỳ là 300, đúng cận trên của tiêu chí). Không phải bão ngắt: không tăng vọt, và bằng đúng số khung được nhận
- **ABOM:** bit ABOM trong `CAN1->MCR` = 1 sau `Can_Init`. Phần tự thoát bus-off thật chưa kiểm (cần test bus 2 board)
