# ECU1 VCU — Hiwonder F407 + Trampoline

Đặc tả: `docs/ecu1-vcu-spec.md`. Build (chỉ build): `scripts/trampoline_build.sh ecu1_vcu` → `ecu1_vcu_exe` (ELF, không có đuôi).

Nạp (CHỈ khi Thắng đã xác nhận): `scripts/stlink.sh flash ecu1_vcu/ecu1_vcu_exe`. `STM32_Programmer_CLI` không nhận file thiếu đuôi nên script tự chép sang thư mục tạm với đuôi `.elf` rồi nạp bản chép.

## Biến gỡ lỗi `g_ecu1` (đọc HOTPLUG)

Địa chỉ đổi theo bản build, luôn lấy lại trong `ecu1_vcu.map` (`grep g_ecu1 ecu1_vcu/ecu1_vcu.map`):
- tới `f8c4682` (chạy trên board 08/12 → 09/12 16:06): **0x20001600**, 0x4C byte;
- bản có đo thời gian E6 / E8 (`00cf06b`, **đang chạy trên board từ 09/12 16:06**): **0x200016D0**, 0x110 byte.

| Offset | Trường | Offset | Trường |
|---|---|---|---|
| +00 | magic = 0x31554356 ("VCU1") | +24 | motorRpm |
| +04 | loops (Task_10ms) | +28 | gearActual |
| +08 | err (Can_Init / CanIf_Init) | +2C | status: bit0 ign, 1 ready, 2 pedalLost, 3 bodyLost, 8–9 DoorWarnLevel, 16 buzzer, 17 LED PE2, 18 lowBatt |
| +0C | isr (số lần vào CanRxIsr) | +30 | soc (raw, 0,5 %) |
| +10 | heartbeat (Task_Heartbeat) | +34 | battVoltage (raw, 0,1 V) |
| +14 | pins (bit0 PD3 thấp, bit1 PE1 thấp) | +38 | txBusy |
| +18 | accel (raw 0x080) | +3C | rxUnknownId |
| +1C | gear (raw 0x080) | +40 | CAN1->ESR |
| +20 | vehicleSpeed (raw) | +44 | rxFrames (số khung `Can_IsrRx` đọc được, từ bản sau `40854bb`) |
| | | +48 | isrEmpty (số lần vào ISR mà FIFO rỗng) |

Phần đo thời gian (bản 09/12, đơn vị µs, TIM2 chạy tự do 1 MHz; module `meas/AppMeas.c`, test `tests/host/app_meas`):

| Offset | Trường | Dùng cho |
|---|---|---|
| +4C | tim2Us: TIM2->CNT cuối Task_10ms (tăng ~10000 mỗi lượt `loops` nếu TIM2 đúng 1 MHz) | kiểm thước đo |
| +50 / +54 / +58 | task10MaxUs / task10SumUs / task10Count | E8 |
| +5C / +60 / +64 | isrMaxUs / isrSumUs / isrCount (CanRxIsr) | E8 |
| +68 / +6C | pedalLostCount / bodyLostCount: số lần cờ lên 0 → 1 đã ghi | E6 |
| +70 … +BC | pedalLostUs[20]: khung 0x080 cuối → PedalLost = 1 (mẫu k ở ô k % 20) | E6 |
| +C0 … +10C | bodyLostUs[20]: khung 0x300 cuối → BodyLost = 1 | E6 |

Tải CPU (E8) = Δ(task10SumUs + isrSumUs) / Δ(tim2Us) giữa hai lần đọc. Mốc "khung cuối" ghi trong hàm bọc
`__wrap_CanIf_RxIndication` (linker `--wrap`, chỉ build ECU1), BSW dùng chung không đổi.

```bash
scripts/stlink.sh read 0x20001600 0x4C     # bản f8c4682
scripts/stlink.sh read 0x200016D0 0x110    # bản đo E6 / E8 (09/12)
```

## Kết quả

### 08/12/2026 — nạp lần đầu trên bus 4 node (build `eb1d725`), chưa kiểm chức năng

Nạp: Device ID 0x413, 3,33 V, 18520 B tại 0x08000000, "Download verified successfully". ECU2, ECU3, Jetson đang bật; khoá điện OFF. CANH–CANL đo khi tắt nguồn: **60 Ω** (2 trở 120 Ω ở 2 đầu bus).

| | 18:18:19 | 18:18:24 | Hiệu (5,27 s) |
|---|---|---|---|
| magic | 0x31554356 | 0x31554356 | |
| loops | 464 | 991 | +527 (~100/s) |
| err | 0 | 0 | |
| isr | 556 | 1190 | +634 (~120/s) |
| heartbeat | 9 | 19 | +10 (~1,9/s) |
| pins / status | 0 / 0 | 0 / 0 | |
| accel / gear | 200 / 7 | 200 / 7 | |
| speed / gearActual | 0 / 0 (P) | 0 / 0 | |
| soc / battVoltage | 160 (80 %) / 3900 (390,0 V) | như trước | |
| txBusy / rxUnknownId | 0 / 0 | 0 / 0 | |
| ESR | 0 | 0 | TEC 0, REC 0, LEC 0, không bus-off |

Đếm trên Jetson (`candump` 5 s, chỉ nghe): 0x080 250, 0x100 250, 0x110 50, 0x300 50, 0x310 50, 0x400 10 khung → ECU1 gửi đúng 20 / 100 / 500 ms. Jetson ERROR-ACTIVE, berr tx 0 rx 0.

**ĐẠT** tiêu chí nạp lần đầu (Thắng duyệt bước 1, 08/12). Ghi chú:
- `isr` ~120/s = đúng **2 lần** số khung ECU1 nhận (0x080 50/s + 0x300 10/s). Nghi vào ISR lần hai khi FIFO đã rỗng (ghi `RFOM0` xong thoát ngắt ngay, đường IRQ chưa kịp hạ nên ngắt treo lại). Vô hại (lần hai đọc FMP = 0 rồi thoát), chưa sửa: xem "Việc còn dở".
- 0x080 từ ECU2 đang là `C8 00 07`: ga raw 200 (100 %), số = 7 (SNA). ECU1 chỉ chép lại; ga không có tác dụng khi chưa về 0 một lần (V-08).

### 08/12/2026 — bước 2: test chức năng 6 bước (build `eb1d725`, không nạp lại)

Thắng tự test trên bàn, theo dõi bằng `g_ecu1` + candump Jetson + app ĐACN. CANH–CANL = 60 Ω.

| Mục | Nội dung kiểm | Kết quả |
|---|---|---|
| V-10 | Công tắc PD3 → khoá điện ON/OFF; OFF thì READY = 0, xe chậm dần | Đạt |
| V-11 | Khoá điện ON + phanh + K1 → READY; K1 lúc < 1 km/h → hết READY; chưa READY thì ga không tác dụng | Đạt |
| V-01 | Ga ở D tăng tốc, nhả ga chậm dần, phanh giảm nhanh; rpm = 80 × km/h | Đạt |
| V-02 | `GearActual` theo `Gear`, giữ số cũ khi đổi D↔R hoặc vào P lúc ≥ 1 km/h | Đạt |
| V-06 | Cửa mở + > 3 km/h → buzzer + LED PE2 bíp/nháy 2 Hz, tắt khi đóng cửa hoặc < 2 km/h | Đạt |
| V-07 | Khoá điện ON, cửa mở, ≤ 3 km/h → LED PE2 sáng liên tục, buzzer im | Đạt |
| ECU3 tự khoá | ECU3 tự khoá khi `VehicleSpeed` (ECU1 gửi) vượt 15 km/h | Đạt |
| V-04 | SOC giảm theo ga, `LowBattWarn` < 20 % / > 22 % | Kiểm bằng unit test (biên 20/22 %, `tests/host/swc_vcu`), **không test trên board** vì cần ~20 phút ga 100 % |

Mẫu đọc lúc 18:28 (xe trôi ở D sau khi nhả ga): 11,87 → 2,96 → 0 km/h trong 31 s (~0,155 m/s², khớp ROLL 0,15); rpm = 80 × km/h; SOC 78,5 % → 389,2 V = 350 + 0,5·SOC; 0x110 trên bus khớp `g_ecu1`.

Sau khi bật lại toàn bộ lúc 21:10 (đọc 21:19): IGN 1, READY 0, SOC 80 % (khởi động lại), ESR 0, rxUnknownId 0, nhưng **`txBusy` = 679** và đứng yên (21:19:56 → 21:20:01 không đổi). Nghi dồn lúc bật nguồn: F407 lên trước khi có node khác ACK → 3 mailbox đầy → `Can_Write` trả BUSY (~11 s × 62 khung/s). Đọc lại 21:39:14 và 21:39:24 (cách 10 s, bus đủ 4 node): vẫn 679, không tăng → **do thứ tự bật nguồn: F407 lên trước, không node nào ACK** nên 3 mailbox đầy một lúc. Chạy bình thường thì `txBusy` không tăng.

### 08/12/2026 — bước 3: tiêm lỗi (build `eb1d725`, không nạp lại) — ĐẠT

Theo dõi: đọc `g_ecu1` HOTPLUG sau mỗi thao tác + candump trên Jetson (`/tmp/ecu1_func_20261208_211940.log`, chỉ nghe). Trong suốt bước 3–4: ESR = 0, rxUnknownId = 0, `txBusy` đứng ở 679; `isr` luôn ≈ 2 × số khung ECU1 nhận (chỉ 0x300: ~19/s; chỉ 0x080: ~100/s), khớp nghi ngờ ISR gọi gấp đôi.

**3a. Mất Pedal (tắt nguồn ECU2 khi đang chạy ~10 km/h) — ĐẠT.** Theo candump, ECU2 im từ 21:23:47,4 đến 21:24:32,1 (44,7 s).

| | 21:23:52 | 21:23:57 | Mong đợi |
|---|---|---|---|
| PedalLost (g_ecu1 và 0x110) | 1 | 1 | 1 |
| READY / IGN | 1 / 1 | 1 / 1 | vẫn READY |
| speed / rpm | 6,79 km/h / 543 | 4,18 km/h / 335 | chậm dần (~0,145 m/s² = trôi, không phanh gấp) |
| gearActual | D | D | mất Pedal giữ số (V-02) |
| BodyLost / DoorWarn / buzzer | 0 / Off / 0 | 0 / Off / 0 | |
| ESR / rxUnknownId | 0 / 0 | 0 / 0 | |
| candump 3 s: 0x080 / 0x300 / 0x100 | 0 / 30 / 150 | 0 / 31 / 150 | ECU1 vẫn gửi đủ |

Bật lại ECU2 (21:24:32,1), giữ ga: 2 khung đầu `FF 00 07` (ga SNA, số SNA), rồi ga 2 % → tăng tới 100 %. **Tốc độ đứng 0,00 km/h suốt 34 s** (READY 1, D, không phanh). Ga về 0 lần đầu lúc 21:25:06,2; đạp lại thì tốc độ bắt đầu tăng lúc 21:25:13,3 (ga 5,5 %), 21:25:30 → 13,75 km/h, 21:25:34 → 17,32 km/h, PedalLost 0. Đúng V-08: ga chỉ có tác dụng sau khi về 0 một lần.

**3b. Mất Body (mở cửa khi > 3 km/h rồi tắt nguồn ECU3) — ĐẠT.**

| Giờ (candump) | Sự kiện | Kết quả |
|---|---|---|
| 21:27:21,75 | 0x300: cửa FL mở, 27,46 km/h | |
| 21:27:21,82 | 0x110 DoorWarn = 2 (Warning) | sau 70 ms (≤ 200 ms) ✅ |
| 21:27:45,05 | khung 0x300 cuối (tắt ECU3) | |
| 21:27:45,62 | 0x110 BodyLost = 1, DoorWarn = 3 (Unknown) | sau 570 ms (timeout 500 ms + chu kỳ 0x110) ✅ |
| 21:28:35,14 | 0x300 có lại (khung đầu cửa = 0, sau đó FL = 1) | ECU3 im 50 s |
| 21:28:35,22 | 0x110 BodyLost = 0, DoorWarn = 2 (Warning, cửa vẫn mở, 28,2 km/h) | về bình thường ✅ |

`g_ecu1` khi mất Body (21:27:50, 21:27:53): BodyLost 1, DoorWarn 3, **buzzer 0**, LED PE2 1 (nhịp 0,5 Hz), READY 1, D, 27,9 km/h, rpm 2232, ESR 0; candump 3 s: 0x300 = 0, 0x080 = 151.
`g_ecu1` sau khi bật lại ECU3 (21:29:02): BodyLost 0, DoorWarn 2, 28,31 km/h; đọc riêng `status` 6 lần liên tiếp: 4 × `0x00000203`, 2 × `0x00030203` → **buzzer và LED PE2 bật/tắt cùng nhịp** ở Warning (Bảng A). ESR 0, rxUnknownId 0.

### 08/12/2026 — bước 4: số R (build `eb1d725`, không nạp lại) — ĐẠT

Khoá số (V-02, mục 6.3 spec), theo candump 0x080 (cần số) / 0x100 (`GearActual`):

| Giờ | Cần số | GearActual | Tốc độ | |
|---|---|---|---|---|
| 21:31:10,7 | D → N | N | 16,9 km/h tiến | về N lúc chạy được ✅ |
| 21:31:12 → 21:31:33 | R, N, R, P, R | giữ N | ≥ 1 km/h | chặn R và P, chặn cả lách qua N ✅ |
| 21:31:34,6 / 35,9 | D / N | D / N | 3,2 km/h | cùng chiều được ✅ |
| 21:31:37,6 → 21:31:40,0 | R | N → **R** khi < 1 km/h | 0,99 | ✅ |

Lùi (V-01, V_MAX R): ga ≤ 5,5 % xe đứng yên (lực kéo lùi 0,5 × 3 × 0,055 ≈ 0,08 m/s² < ROLL 0,15; cần ga > ~10 %). Ga 100 %: 21:32:54 → 21:33:00 tăng 0,74 → **20,00 km/h, rpm −1600** (= −80 × 20), giữ 20,00 suốt 44 s. `g_ecu1` 21:33:08 / 21:33:12: gearActual R, 20,00 km/h, rpm −1600, READY 1, buzzer 0, ESR 0 ✅.

Gạt D khi đang lùi 20 km/h: 21:33:44,72 cần qua N → GearActual N; 21:33:46,12 cần D (ga 100 %) → **giữ N** ✅, xe trôi lùi 18,6 → 1,0 km/h (~0,18 m/s² = ROLL + AERO), rpm vẫn âm; 21:34:17,25 (< 1 km/h) → GearActual D; ga vẫn 100 % nên tăng tới **150,00 km/h, 12000 rpm** (V_MAX D) lúc 21:34:41 ✅. `g_ecu1` 21:33:56: cần D, gearActual N, 13,16 km/h, rpm −1053.

Hai điểm đúng spec nhưng cần Thắng quyết (chưa sửa):
1. **Đổi chiều tức thì dưới 1 km/h**: vào D lúc đang trôi lùi 1,01 km/h → lượt sau thành tiến 1,10 km/h (rpm −81 → +88); vào R lúc trôi tiến 0,99 km/h → rpm −79. Mô hình giữ độ lớn tốc độ khi `dir` đổi. Có thể đặt tốc độ = 0 khi đổi chiều.
2. **Số tự vào khi đang giữ ga**: theo quyết định #4 (cần số gửi liên tục, lệnh bị chặn tự vào khi đủ điều kiện), D tự vào lúc 21:34:17 trong khi ga 100 % → xe lao lên 150 km/h không cần thao tác thêm. Có thể bắt ga về 0 một lần sau khi số tự vào (giống V-08).

### 08/12/2026 — nạp lần 2 (`bc2afa6`: đọc lại RF0R + DSB, bộ đếm rxFrames / isrEmpty)

Nạp 21:50:39 (18868 B, verified). Ga 0, khoá điện OFF. Đọc 2 lần cách 10,33 s:

| | 21:50:43,3 | 21:50:53,7 | Hiệu | Theo giây |
|---|---|---|---|---|
| loops | 363 | 1396 | +1033 | ~100/s |
| isr | 434 | 1676 | +1242 | ~120/s |
| rxFrames | 217 | 838 | +621 | 60,1/s (0x080 + 0x300) |
| isrEmpty | 218 | 838 | +620 | **60/s** |
| err / ESR / txBusy / rxUnknownId | 0 | 0 | | |

**KHÔNG ĐẠT phần ISR**: isr = rxFrames + isrEmpty, mỗi khung đúng 1 lần vào thừa với FIFO rỗng. Đọc lại RF0R + DSB không hết → không phải ghi trễ. Nghi Trampoline chạy thân ISR2 sau khi ngắt phần cứng đã thoát (lúc đó FIFO còn khung, đường IRQ theo mức còn cao → NVIC đặt lại cờ chờ). Bản sửa tiếp: `can_port_clear_rx_pending()` (`NVIC_ClearPendingIRQ`) khi FIFO đã rỗng, chờ nạp.

### 08/12/2026 — nạp lần 3 (`e3b8b14`: `NVIC_ClearPendingIRQ` khi FIFO rỗng) — KHÔNG ĐẠT, đã revert

Nạp 21:54:02 (18900 B, verified). Đọc 21:54:05 và 21:54:15: magic đúng nhưng loops, heartbeat, isr, rxFrames **đều 0** → OS không chạy task. Dừng CPU chớp nhoáng đọc thanh ghi:

| Thanh ghi | Giá trị | Ý nghĩa |
|---|---|---|
| PC | 0x080032D0 | `HardFault_Handler` |
| CFSR | 0x00008200 | PRECISERR + BFARVALID (lỗi bus, địa chỉ xác định) |
| BFAR | 0xE000E280 | `NVIC->ICPR0` = lệnh ghi của `NVIC_ClearPendingIRQ` |
| HFSR | 0x40000000 | FORCED (lỗi bus đẩy lên HardFault) |
| CONTROL | 0x01 | nPRIV = 1: thread mode không đặc quyền |
| ISPR0 | 0x00100000 | IRQ 20 (CAN1_RX0) đang chờ |

→ Thân ISR2 của Trampoline chạy ở thread mode không đặc quyền, không ghi được NVIC. Khẳng định luôn nguyên nhân vào ISR thừa (thân ISR2 chạy sau khi ngắt phần cứng đã thoát). Thắng chọn hướng 1 (08/12): revert `e3b8b14`, giữ `bc2afa6` (bộ đếm `rxFrames`, `isrEmpty`), ghi hạn chế đã biết (spec mục 4).

**Hạn chế đã biết**: mỗi khung CAN vào `CanRxIsr` thừa 1 lần với FIFO rỗng (isrEmpty ≈ rxFrames ≈ 60/s), vô hại. Chi tiết và hướng sửa sau demo (ISR loại 1 + `SchM_Com` dùng `SuspendAllInterrupts`): `docs/ecu1-vcu-spec.md` mục 4.

### 08/12/2026 — nạp lần 4 (`f8c4682` = `bc2afa6` + revert) và kiểm quyết định #9, #10 — ĐẠT

Nạp 21:58:15 (18868 B, verified). Đọc 21:58:19 và 21:58:29 (10,31 s): loops +1033 (~100/s), heartbeat +20 (~2/s), rxFrames +620 (60,1/s), isrEmpty +620 (≈ rxFrames, hạn chế đã biết), isr +1240; err 0, ESR 0, txBusy 0, rxUnknownId 0.

**(a) Đổi chiều thì tốc độ = 0 (#9) — ĐẠT** (candump 0x080 / 0x100):

| Giờ | Cần số / ga | GearActual | Tốc độ, rpm |
|---|---|---|---|
| 22:00:18,9 | R, ga 0, đứng yên | R | 0 |
| 22:00:26,7 | R, ga 11 % | R | bắt đầu lùi ngay (ga 0 lúc vào R nên không phải nạp lại) |
| 22:00:39 | R, ga 0 | R | lùi 14,41 km/h, −1153 |
| 22:00:45,7 / 22:00:52,4 | N / D | N, **giữ N** | trôi lùi |
| 22:01:03,54 | D | N | lùi 1,03 km/h, −82 |
| **22:01:03,62** | D | **D** | **0,00, rpm 0** (bản `eb1d725`: tiến 1,10 km/h, +88) |

**(b) Số tự vào khi đang giữ ga (#10) — ĐẠT**:

| Giờ | Sự kiện | GearActual | Tốc độ |
|---|---|---|---|
| 22:02:57 → 22:03:05 | R, ga 46 % | R | 20,00 km/h lùi, −1600 |
| 22:03:06,3 / 22:03:07,1 | cần qua N sang D, sau đó ga 100 % | N, giữ N | trôi lùi 19,99 → 1,03 km/h |
| **22:03:38,82** | D tự vào | **D** | **0,00, rpm 0** (#9) |
| 22:03:38,82 → 22:04:35,48 | giữ ga 100 % (~57 s) | D | **đứng yên 0,00** (bản `eb1d725`: lao lên 150 km/h) |
| 22:04:36,26 | ga về 0 lần đầu | D | 0,00 |
| 22:04:37,44 / 22:04:37,54 | đạp lại 1,5 % → 8 % | D | bắt đầu tăng 0,01 km/h |
| 22:04:50 | ga 35,5 % | D | 37,17 km/h, 2973 rpm |

`g_ecu1` 22:03:47 (đang giữ ga 100 %, D): READY 1, gearActual D, speed 0, rpm 0, ESR 0, txBusy 0, rxFrames = isrEmpty = 19925. Ghi chú: ECU2 thỉnh thoảng gửi `Gear` = 7 (SNA) lúc cần số đang chuyển vị trí (22:02:42–43, 22:02:58); ECU1 giữ số, đúng V-02.

### 09/12/2026 — nạp lần 5: bản đo E6 / E8 (`00cf06b`, TIM2 1 MHz) — ĐẠT

Thắng đổi lịch và xác nhận nạp trước buổi 1, để mọi test trên bus (E2–E9) đo trên cùng firmware. Nguồn F407 từ cổng USB-A của Jetson, ST-Link 3 dây ở H1. Build lại từ HEAD `f4e5b49` (mã ECU1, BSW, driver, `gen/` không đổi từ `00cf06b`): 0 cảnh báo, `g_ecu1` ở **0x200016D0**, 0x110 byte. Device ID 0x413, 3,34 V. Nạp 16:06:14, 19344 B tại 0x08000000, "Download verified successfully".

Đọc bằng `python tools/ecu1_snap.py --interval 10` lúc 16:06:19 và 16:06:30 (đồng hồ máy tính 10,2 s):

| | 16:06:19 | 16:06:30 | Hiệu |
|---|---|---|---|
| magic / err | OK / 0 | OK / 0 | |
| loops | 407 | 1431 | +1024 (100/s) |
| heartbeat | 8 | 28 | +20 (2/s) |
| rxFrames / isrEmpty | 243 / 243 | 862 / 862 | +619 (60,4 khung/s; vào thừa, hạn chế đã biết) |
| isr | 486 | 1724 | +1238 (120,9/s) |
| ESR / txBusy / rxUnknownId | 0 / 0 / 0 | 0 / 0 / 0 | |
| **tim2Us** | 4 070 139 | 14 310 139 | **+10 240 000 µs** = Δloops × 10 ms → TIM2 đúng 1 MHz |
| Task_10ms lâu nhất / TB | 72 µs / 69,1 µs | 72 µs / 69,1 µs | |
| CanRxIsr lâu nhất / TB | 3 µs / 1,5 µs | 3 µs / 1,5 µs | |
| E6: số lần bật cờ mất Pedal / Body | 0 / 0 | 0 / 0 | chưa có mẫu (chưa tiêm lỗi) |

Tải CPU (Task_10ms + CanRxIsr) giữa hai lần đọc = 72 666 / 10 240 000 µs = **0,71 %**. Trạng thái lúc đọc: khoá điện ON, READY 0, ECU2 gửi ga thô 78 (39 %) ở D, tốc độ 0, đúng vì chưa READY.

**ĐẠT** tiêu chí sau nạp (magic, err = 0, loops ~100/s, ESR = 0, tim2Us tăng 1 000 000/s, không HardFault). Từ đây board chạy `00cf06b`. Đây chưa phải số đo E8 chính thức (đo ở buổi 3, khi đang lái): tải 0,71 % lúc đứng yên đã khá gần tiêu chí < 1 %.

## Việc còn dở

- **ISR CAN vào thừa** (hạn chế đã biết, xem trên): sau demo đổi `CanRxIsr` sang ISR loại 1 + `SchM_Com` dùng `SuspendAllInterrupts`/`ResumeAllInterrupts`, sửa OIL, kiểm lại trên bus.
- **Trước demo: nạp lại ECU2, ECU3 với `Can.c` mới** (bản `bc2afa6`: đọc lại RF0R + DSB, `Can_IsrRx` trả số khung; build F103 đạt 0 cảnh báo, chưa nạp).
