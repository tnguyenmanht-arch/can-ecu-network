# ECU1 VCU — Hiwonder F407 + Trampoline

Đặc tả: `docs/ecu1-vcu-spec.md`. Build (chỉ build): `scripts/trampoline_build.sh ecu1_vcu` → `ecu1_vcu_exe` (ELF, không có đuôi).

Nạp (CHỈ khi Thắng đã xác nhận): `scripts/stlink.sh flash ecu1_vcu/ecu1_vcu_exe`. `STM32_Programmer_CLI` không nhận file thiếu đuôi nên script tự chép sang thư mục tạm với đuôi `.elf` rồi nạp bản chép.

## Biến gỡ lỗi `g_ecu1` (0x20001600, 0x44 byte, đọc HOTPLUG)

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
| +20 | vehicleSpeed (raw) | | |

```bash
scripts/stlink.sh read 0x20001600 0x44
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

## Việc còn dở

- **ISR CAN gọi gấp đôi số khung** (08/12): `isr` ~120/s trong khi ECU1 nhận 60 khung/s. Nghi ghi `RFOM0` ở cuối ISR là "late write": lệnh ghi tới bxCAN chưa xong khi CPU thoát ngắt, đường IRQ CAN1_RX0 vẫn ở mức cao nên NVIC đặt lại cờ pending và ISR chạy thêm một lần với FIFO rỗng. Lần nạp sau: thêm bộ đếm số khung đọc được (khác với số lần vào ISR) để khẳng định; đúng thì mới sửa `Can_IsrRx` (đọc lại `RF0R` hoặc `__DSB()` trước khi thoát).
