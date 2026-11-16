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

Chỉ build, không tự nạp. Nạp giống `tests/target/bxcan_loopback/README.md` (chỉ nạp khi Thắng xác nhận).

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
