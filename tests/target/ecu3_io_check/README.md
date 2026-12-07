# ecu3_io_check — kiểm đầu vào/đầu ra ECU3 trên breadboard và PCB (GĐ 6, bước 2)

Đọc 3 công tắc gạt + nút khoá, bật 4 LED. **Không dùng CAN.** Bước 1 (đo bằng đồng hồ khi tắt nguồn, 23/11) đã đạt.

```
Mỗi 10 ms:
  đọc PB12..PB15, PA8, PA7 -> chống dội 30 ms -> turn, door, headlight, nút khoá
  LED PB0, PB1, PB10, PB11:
    Pha 1 (5 s đầu): lần lượt trái -> phải -> đỏ -> xanh, mỗi đèn 1 s, rồi cả 4 đèn 1 s
    Pha 2 (sau đó) : PB0 = gạt trái, PB1 = gạt phải, PB10 = cửa mở, PB11 = đảo mỗi lần bấm khoá
Kết quả trong struct g_io3 (13 × 32 bit), đọc HOTPLUG
```

## Build

```bash
scripts/f103_build.sh tests/target/ecu3_io_check
```

Build thử 23/11 (arm-none-eabi-gcc 13.2.1): 0 cảnh báo; FLASH 1692 B, RAM 1624 B; `g_io3` ở `0x20000020`.

## Nạp — CHỈ khi Thắng đã xác nhận (chạy cơ cấu chấp hành: LED)

```bash
scripts/stlink.sh id                                                  # 0x410
scripts/stlink.sh flash tests/target/ecu3_io_check/build/ecu3_io_check.elf
scripts/stlink.sh read 0x20000020 0x34
```

| Offset | Trường | Ý nghĩa |
|---|---|---|
| +0x00 | `magic` | `0x45435533` ("ECU3") |
| +0x04 | `tick_ms` | tăng 1000/s |
| +0x08 | `err` | 0 = OK (bit 0 clock) |
| +0x0C / +0x10 | `in_low` / `in_stable` | bit 0 PB12 trái, 1 PB13 phải, 2 PB14 cửa, 3 PB15 cos, 4 PA8 pha, 5 PA7 nút; 1 = chân bị kéo xuống |
| +0x14 | `turn` | 0 tắt, 1 trái, 2 phải, 3 cả hai (lỗi) |
| +0x18 | `door` | 1 = cửa mở |
| +0x1C | `headlight` | 0 tắt, 1 cos, 2 pha, 3 cả hai (lỗi) |
| +0x20 / +0x24 | `lock_presses` / `lock_state` | số lần bấm / đảo mỗi lần bấm |
| +0x28 | `led` | bit 0 PB0, 1 PB1, 2 PB10, 3 PB11 (đọc lại ODR) |
| +0x2C | `phase` | 1 chạy đèn, 2 theo công tắc |
| +0x30 | `overrun` | vòng 10 ms bị trễ |

## Kịch bản kiểm

| # | Làm | Nhìn / đọc | Đạt khi |
|---|---|---|---|
| 1 | nạp xong, nhìn 5 s đầu | LED | sáng lần lượt vàng trái → vàng phải → đỏ → xanh, rồi cả 4. **Xanh có rõ không?** (mờ hẳn so với đỏ → đổi R13 sang 120 Ω) |
| 2 | để yên, đọc 2 lần | `magic`, `err`, `tick_ms`, `phase`, `overrun` | `45435533`, 0, tăng, 2, 0 |
| 3 | gạt SW3 trái / giữa / phải | LED PB0, PB1; `turn` | trái: PB0 sáng, `turn` 1; giữa: tắt cả hai, 0; phải: PB1 sáng, 2 |
| 4 | gạt SW4 hai phía | LED đỏ; `door` | một phía đỏ sáng, `door` 1; phía kia tắt, 0 |
| 5 | gạt SW5 cos / giữa / pha | `headlight` | 1 / 0 / 2 |
| 6 | bấm nút khoá 5 lần | LED xanh; `lock_presses` | xanh đổi trạng thái mỗi lần bấm; `lock_presses` tăng đúng 5 |
| 7 | đặt cả 3 công tắc ở giữa/tắt, đọc | `in_low` | 0 (không chân nào bị kéo xuống) |

## Kết quả

Hai lần test: lần 1 trên breadboard (23/11), lần 2 trên PCB ECU3 (07/12). Giữ cả hai để so sánh.

### Lần 1 — breadboard

**23/11/2026 — ĐẠT 7/7** trên Yahboom F103 (breadboard), cấp điện USB-C từ laptop (đã rút sạc), ST-Link SWD.
Nạp 1 lần `build/ecu3_io_check.elf` (Device ID 0x410), verify đạt. Đọc `g_io3` bằng `scripts/stlink.sh read 0x20000020 0x34`.

Quy ước chiều gạt: nhìn **mặt có chữ ON-OFF-ON, chữ đọc xuôi**; "trái/phải" là hướng cần gạt nghiêng.

| # | Làm | Nhìn / đọc được | Kết luận |
|---|---|---|---|
| 1 | nạp xong, nhìn 5 s đầu | đúng thứ tự vàng trái → vàng phải → đỏ → xanh → cả 4. Xanh nhạt hơn đỏ một chút nhưng đủ nhìn | ĐẠT, giữ R13 |
| 2 | để yên, đọc 2 lần cách 3 s | `magic` 0x45435533, `err` 0, `tick_ms` +3363, `phase` 2, `overrun` 0 | ĐẠT |
| 3 | SW3 hai phía / giữa | một phía: `turn` 1, `in_low` có bit 0 (PB12), PB0 sáng; giữa: `turn` 0, PB0 + PB1 tắt; phía kia: `turn` 2, `in_low` 0x0A (PB13 + PB15), PB1 sáng | ĐẠT (chức năng). **Dây ngược quy ước**: gạt trái → `turn` 2, vàng phải sáng |
| 4 | SW4 phải / trái | phải: `door` 1, `in_low` 0x0E, đỏ PB10 sáng; trái: `door` 0, đỏ tắt | ĐẠT |
| 5 | SW5 phải / giữa / trái | phải: `headlight` 1 (cos, PB15); giữa: 0; trái: 2 (pha, `in_low` 0x12 = PA8) | ĐẠT |
| 6 | bấm nút khoá 5 lần | `lock_presses` 4 → 9 (+5; 4 lần trước đó là bấm thử), `lock_state` 1, xanh PB11 đổi mỗi lần bấm, sau lần 5 sáng | ĐẠT |
| 7 | SW3 giữa, SW4 trái, SW5 giữa, đọc 2 lần | `in_low` 0x00, `turn`/`door`/`headlight` 0, `overrun` 0 | ĐẠT |

Thanh ghi đọc thêm (HOTPLUG, khi đang chạy): GPIOA CRL `0x84444444`, ODR `0x0000A180` → PA7 input kéo lên; GPIOB CRL `0x44484422`,
CRH `0x88882244` → PB0/PB1/PB10/PB11 output, PB12–PB15 input kéo lên.

### Lần 2 — PCB ECU3

**07/12/2026 — ĐẠT 7/7** trên **PCB ECU3** vừa hàn xong (đã qua đo nguội và đo điện áp). Board Yahboom F103 cắm trên PCB,
cấp **5 V qua J13** (USB-C rút ra), ST-Link chỉ nối SWDIO/SWCLK/GND, laptop rút sạc. STM32CubeIDE 2.3.0 (gcc 14.3.1).
`scripts/stlink.sh id`: Device ID 0x410, đo 3,33 V. Build: 0 cảnh báo; FLASH 1692 B, RAM 1624 B (bằng bản 23/11); `g_io3` ở `0x20000020`.
Nạp 20:52:56 (`scripts/stlink.sh flash …`): `Download verified successfully`. Đọc `g_io3` bằng `-r32 0x20000020 0x34` (HOTPLUG).
`err` = 0 và `overrun` = 0 ở mọi lần đọc (lần cuối 20:58:24, board đã chạy ~5,5 phút). Cùng quy ước chiều gạt như lần 1.

| # | Giờ đọc | Làm | Nhìn / đọc được | Kết luận |
|---|---|---|---|---|
| 1 | — | nạp xong, nhìn 5 s đầu | đúng thứ tự vàng trái → vàng phải → đỏ → xanh → cả 4. **Xanh sáng rõ** | ĐẠT, giữ R13 |
| 2 | 20:53:06.798 / 20:53:10.547 | để yên, đọc 2 lần | `magic` 0x45435533, `err` 0, `tick_ms` 9704 → 13454 (+3750 trong ~3,75 s), `phase` 2, `overrun` 0 | ĐẠT |
| 3 | 20:54:22 / 20:54:42 / 20:55:07 | SW3 trái / giữa / phải | trái: `in_low` có PB13, `turn` 2, vàng phải PB1 sáng; giữa: `turn` 0, `in_low` không còn PB12/PB13, 2 LED vàng tắt; phải: `in_low` có PB12, `turn` 1, vàng trái PB0 sáng | ĐẠT (chức năng). **Vẫn ngược quy ước như lần 1** |
| 4 | 20:55:43 / 20:55:59 | SW4 phải / trái | phải: `in_low` có PB14, `door` 1, đỏ PB10 sáng; trái: `door` 0, đỏ tắt | ĐẠT |
| 5 | 20:56:17 / 20:56:27 / 20:56:38 | SW5 phải / giữa / trái | phải: PB15, `headlight` 1 (cos); giữa: 0; trái: PA8, 2 (pha) | ĐẠT |
| 6 | 20:57:54 | bấm nút khoá 5 lần | `lock_presses` 0 → **5**, `lock_state` 1, `led` 0x08; xanh PB11 đổi mỗi lần bấm, sau lần 5 sáng | ĐẠT |
| 7 | 20:58:21 / 20:58:24 | SW3 giữa, SW4 trái, SW5 giữa, đọc 2 lần | `in_low` 0x00, `in_stable` 0x00, `turn`/`door`/`headlight` 0 | ĐẠT |

Ghi chú:
- Mục 3: trước khi gạt, SW3 đã sẵn ở phía trái (lần đọc đầu 20:53:06 có PB13, `turn` 2) nên lần đọc "trái" không đổi so với lúc đầu
- Mục 5, lần đọc 20:56:38: PB12 mất (`turn` 1 → 0, vàng trái tắt) vì **SW3 bị chạm về giữa** lúc gạt SW5 (Thắng xác nhận SW3 ở giữa),
  không phải lỗi tiếp xúc. Trước đó PB12 ổn định qua 4 lần đọc liên tiếp (20:55:07 → 20:56:27)
- Không đọc thêm thanh ghi GPIO như lần 1; mục 7 (`in_low` 0x00) cho thấy pull-up hoạt động

So với lần 1 (breadboard):
- SW3 **ngược quy ước y như breadboard** (trái → PB13 → `turn` 2). Xem "Việc còn lại"
- Xanh PB11: breadboard "nhạt hơn đỏ một chút", PCB "sáng rõ"
- `lock_presses` tăng đúng 5 từ 0 (breadboard 4 → 9 vì 4 lần bấm thử trước đó)
- Chiều SW4, SW5 giống breadboard; không gặp lỗi tiếp xúc

Việc còn lại:
- **SW3 ngược chiều** so với quy ước mặt trước, đã kiểm lại trên PCB 07/12: **vẫn ngược**. Nguyên nhân là **cơ khí của công tắc gạt**:
  cần gạt là đòn bẩy xoay quanh trục giữa, gạt sang trái thì tiếp điểm phía phải đóng. Xoay công tắc 180° không đổi được chiều.
  Trên PCB công tắc hàn thẳng nên **không đảo dây chân 1 ↔ 3 ở J10 được** (phương án cũ bỏ).
  Giải pháp: bật cờ **`SWC_BODY_TURN_SWAP`** (`ecu3_body/swc/SwcBody.h`; 1 = chân 3 PB13 là trái) trong firmware `ecu3_body`.
  Bảng chân `docs/hardware-pinmap.md` (PB12 trái, PB13 phải) và `ecu3_io_check` giữ nguyên; `ecu3_io_check` báo theo chân nên vẫn ngược.
  Chưa bật cờ; bật xong phải chạy lại unit test `tests/host/swc_body` và kiểm lại xi-nhan trên bus (B2, B3 của `ecu3_body/README.md`).
- **SW5**: trái = pha, phải = cos (quy ước, chưa chốt chiều).
