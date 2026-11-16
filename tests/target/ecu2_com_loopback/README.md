# ecu2_com_loopback — test ghép 3 tầng COM + CanIf + Can trên STM32F103 (GĐ 5)

Lần đầu **cả ba tầng chạy thật cùng nhau** trên board (trước đó COM, CanIf chỉ được unit test trên PC
với tầng kề bên là bản giả). Loopback (LBKM = 1): chip tự nhận lại khung mình gửi, không cần node khác.

```
Mỗi 10 ms (vòng while + SysTick), đúng thứ tự Task_10ms của thiết kế:
  1. "SWC" giả ghi Ga/Phanh/Số  -> Com_SendSignal
  2. Com_MainFunctionRx          -> kiểm timeout
  3. "SWC" giả đọc lại           -> Com_ReceiveSignal, so sánh
  4. Com_MainFunctionTx          -> Pedal mỗi 20 ms -> CanIf_Transmit -> Can_Write
Khung quay về: ngắt -> Can_IsrRx -> CanIf_RxIndication -> Com_RxIndication
```

Bảng cấu hình riêng của test ở `cfg/`: giống `ecu2_pedal/cfg` (gửi 0x080 Pedal 20 ms) **thêm** chiều nhận
0x080 (timeout 100 ms) để đọc lại. Vùng tới hạn COM dùng bản thật cho F103 không OS:
`drivers/mcu/stm32f103/schm_com_f103.c` (tắt/bật ngắt bằng PRIMASK).

Giá trị "SWC" ghi: `k` tăng mỗi 100 ms (0..200); Ga = k, Phanh = k & 1, Số = (k >> 1) & 3.
- Mỗi 10 ms: ba tín hiệu đọc lại phải **khớp nhau** (cùng suy từ một k) → không bị đọc xé giữa 2 khung.
- Ở giữa mỗi khoảng 100 ms (đã qua ≥ 2 lần gửi): Ga đọc lại phải **bằng k** → giá trị đi hết vòng.

## Build

```bash
scripts/f103_build.sh tests/target/ecu2_com_loopback
```

## Nạp — CHỈ khi Thắng đã xác nhận

```bash
STM32_Programmer_CLI -c port=SWD -w tests/target/ecu2_com_loopback/build/ecu2_com_loopback.elf -v -rst
```

## Đọc (HOTPLUG, không halt)

Địa chỉ từ build 16/11 (`arm-none-eabi-nm`); build lại thì kiểm lại trong `build/ecu2_com_loopback.map`.

```bash
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -r32 0x20000000 4 -r32 0x20000024 0x30
```

| Biến | Địa chỉ | Ý nghĩa |
|---|---|---|
| `g_last_accel` | `0x20000000` | Ga đọc lại gần nhất (int32) |
| `g_canif_unk` / `g_canif_dlc` / `g_canif_busy` | `0x20000024` / `28` / `2C` | bộ đếm CanIf |
| `g_overrun` | `0x20000030` | vòng 10 ms bị trễ |
| `g_rx_timeout` | `0x20000034` | COM_E_TIMEOUT sau khởi động |
| `g_rx_torn` | `0x20000038` | 3 tín hiệu cùng PDU không khớp nhau |
| `g_rx_mismatch` / `g_rx_match` | `0x2000003C` / `40` | so Ga với k giữa khoảng 100 ms |
| `g_k` | `0x20000044` | giá trị "SWC" đang ghi |
| `g_init_err` / `g_clk_err` | `0x20000048` / `49` | byte; 0 OK |
| `g_isr` | `0x2000004C` | số lần ngắt nhận = số khung |
| `g_tick_ms` | `0x20000050` | tăng 1000/s |

## Tiêu chí đạt (đọc A, chờ 10 s, đọc B)

| Biến | Mong đợi sau 10 s | Nếu sai thì nghi |
|---|---|---|
| `g_init_err`, `g_clk_err` | 0 | 1: Can_Init; 2: bảng CanIf quá 56 ID |
| `g_isr` | **+~500** (1 khung / 20 ms) | +~1000: chu kỳ COM sai; 0: ngắt/bộ lọc |
| `g_rx_match` | **+~100** | 0 mà `g_isr` tăng: sai vị trí bit / sai PDU |
| `g_rx_mismatch` | +0 | giá trị đến trễ hoặc sai |
| `g_rx_torn` | +0 | vùng tới hạn COM không bảo vệ được bộ đệm |
| `g_rx_timeout` | +0 | khung không về kịp 100 ms |
| `g_overrun` | +0 | vòng 10 ms làm quá lâu |
| `g_canif_busy`, `g_canif_dlc`, `g_canif_unk` | 0 | — |
| `g_k` | đổi qua lại 0..200 | — |

## Kết quả 16/11/2026 — ĐẠT

Board F103 (loopback, không nối bus). Build nhánh `feat/com` (0 cảnh báo; FLASH 4024 B, RAM 1680 B).
Kiểm Device ID 0x410 rồi nạp 16:53:12 (`-w … .elf -v -rst`): `Download verified successfully`.

| Biến | A (16:53:39.994) | B (16:53:50.081) | Hiệu | Tiêu chí | |
|---|---|---|---|---|---|
| `g_init_err` / `g_clk_err` | 0 / 0 | 0 / 0 | — | 0 | ✅ |
| `g_isr` | 1353 | 1858 | **+505** | +~500 | ✅ |
| `g_rx_match` | 271 | 372 | **+101** | +~100 | ✅ |
| `g_rx_mismatch` | 0 | 0 | +0 | +0 | ✅ |
| `g_rx_torn` | 0 | 0 | +0 | +0 | ✅ |
| `g_rx_timeout` | 0 | 0 | +0 | +0 | ✅ |
| `g_overrun` | 0 | 0 | +0 | +0 | ✅ |
| `g_canif_busy` / `g_canif_dlc` / `g_canif_unk` | 0 / 0 / 0 | 0 / 0 / 0 | — | 0 | ✅ |
| `g_k` | 69 | 170 | +101 | đổi qua lại 0..200 | ✅ |
| `g_last_accel` | 69 | 170 | +101 | — | |
| `g_tick_ms` | 27077 | 37171 | +10094 | — | |

- Khoảng đo 10,09 s: `g_isr` +505 = 50 khung/s (Pedal 20 ms), `g_rx_match` +101 = 1 lần/100 ms
- `g_k` đã quay vòng: sau 270 khoảng 100 ms, k = 270 mod 201 = 69 (A); 371 mod 201 = 170 (B). `g_rx_match` = 271 → mọi khoảng 100 ms từ lúc khởi động đều khớp
- `g_last_accel` = `g_k` ở cả hai lần: Ga đi hết vòng SWC → `Com_SendSignal` → `CanIf_Transmit` → `Can_Write` → loopback → `Can_IsrRx` → `CanIf_RxIndication` → `Com_RxIndication` → `Com_ReceiveSignal`
- `g_rx_torn` = 0: vùng tới hạn COM (`schm_com_f103.c`, PRIMASK) giữ được 3 tín hiệu cùng PDU nhất quán
