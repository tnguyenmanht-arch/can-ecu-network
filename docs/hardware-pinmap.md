# Bảng chân và nối linh kiện (GĐ 6–7)

Chốt 16/11/2026. Một nguồn chung cho: vẽ KiCad, viết firmware ECU2/ECU3 (GĐ 6), chương phần cứng của báo cáo.
Thắng tự vẽ PCB bằng KiCad; tài liệu này chỉ quy định linh kiện và nối chân.

## 0. Lưu ý về board Yahboom F103 (ECU2, ECU3)

- Sơ đồ chân **giống hệt Blue Pill** STM32F103C8T6 bán trên thị trường.
- Nhưng board dùng **cổng USB-C** và **bị ngược so với Blue Pill** → **không lấy nguyên footprint Blue Pill** trong KiCad.
  Đối chiếu hướng đặt board và thứ tự chân hai hàng header trên **board thật** trước khi vẽ (in layout 1:1 ra giấy, đặt board lên thử).
- Các chân đã tránh: PA11/PA12 (USB), PA13/PA14 (SWD), PA15/PB3/PB4 (JTAG), PB2 (BOOT1), PB8/PB9 (CAN),
  PC13 (LED trên board, như Blue Pill), PC14/PC15 + PD0/PD1 (thạch anh), PA9/PA10 (UART nạp).

## 1. Một PCB dùng chung cho ECU2 và ECU3

Mỗi chức năng có chân riêng, không trùng nhau → PCB có đủ footprint, tấm nào làm ECU nào thì chỉ hàn phần đó.

### 1.1 Phần chung (CAN + nguồn) — hàn trên mọi tấm

| Linh kiện | Chân linh kiện | Nối tới |
|---|---|---|
| Module SN65HVD230 (header 4 chân cong 90° → socket cái 1×4, module đứng dựng) | 3.3V / GND | 3V3 / GND của board Yahboom |
| | CTX (D, TX) | **PB9** (CAN_TX, remap) |
| | CRX (R, RX) | **PB8** (CAN_RX, remap) |
| | CANH, CANL (header 2 chân chĩa lên) | 2 dây cái–cái ngắn → chân 1 của rail CANH / rail CANL |
| Tụ 100 nF + 10 µF | | sát chân 3V3–GND của module |
| 3 rail header đực 1×3 (CANH, CANL, GND) | chân 1 / 2 / 3 | dây từ module / bus vào / bus ra; GND đi kèm dây bus |
| Trở 120 Ω + jumper 2 chân | | CANH — 120 Ω — jumper — CANL; cắm jumper khi node ở **đầu bus** |
| (không cần lỗ test) | | đo thẳng trên rail |

Trở 120 Ω có sẵn trên module là con dán ghi **"121"** cạnh chữ CANH. Gỡ hay giữ: chốt sau khi đo CANH–CANL. Nếu gỡ thì trở cuối bus do jumper trên mạch quyết định.
Bus: Hiwonder (R23 cố định, đầu bus) — ECU2 — ECU3 — Jetson (đầu bus). Tắt nguồn đo CANH–CANL ≈ 60 Ω.

### 1.2 ECU2 Pedal

| Linh kiện | Nối chân | Ghi chú |
|---|---|---|
| Biến trở 10 kΩ tuyến tính | chân 1 → 560 Ω → **3V3**; chân 3 → 560 Ω → **GND**; con trượt → **PA1** (ADC1_IN1) | dải ~5–95 % (560 / 11 120 ≈ 5,0 %) |
| Trở 100 kΩ | **PA1 → GND** | đứt dây con trượt → ~0 % → SNA |
| Tụ 100 nF | **PA1 → GND** | lọc nhiễu ADC |
| Nút phanh | **PA2** ↔ GND | pull-up trong chip; nhấn = 0 |
| Công tắc xoay **RS26 2P6T** (gắn mặt hộp) → dây dupont → header **J9** 1×5 | J9: 1 GND ← chân A; 2–5 ← chân 1–4 (P/R/N/D) → 1 kΩ → **PA3–PA6** | pull-up trong chip; chân 5, 6, B, 7–12 để trống; đúng 1 chân = 0 là hợp lệ, 0 hoặc ≥ 2 chân = 0 → Gear = 7 (SNA) |

### 1.3 ECU3 Body

Đầu ra: chân → 330 Ω → LED (anode → cathode) → GND; chân = 1 thì sáng (~4 mA). Tránh LED xanh dương/trắng (Vf ~3 V, rất mờ ở 3,3 V).

| LED | Chân | Màu |
|---|---|---|
| Xi-nhan trái | **PB0** | vàng/cam |
| Xi-nhan phải | **PB1** | vàng/cam |
| Phanh | **PB10** | đỏ |
| Khoá (cơ cấu mô phỏng) | **PB11** | xanh lá |

Đầu vào: pull-up trong chip, công tắc kéo xuống GND, 1 kΩ nối tiếp. SW3–SW5 gắn mặt hộp, nối dây dupont xuống header 1×3 **J10–J12** (1 = chân A, 2 = chân giữa → GND, 3 = chân C).

| Linh kiện | Nối chân | Ý nghĩa |
|---|---|---|
| Công tắc gạt ON-OFF-ON (xi-nhan) | giữa → GND; **PB12** (trái), **PB13** (phải) | giữa: cả hai = 1 → tắt |
| Công tắc gạt 2 vị trí (cửa) | chung → GND; **PB14** | PB14 = 0 → cửa mở |
| Công tắc gạt ON-OFF-ON (đèn pha) | giữa → GND; **PB15** (cos), **PA8** (pha) | đủ 3 giá trị Off / LowBeam / HighBeam của DBC |
| Nút khoá/mở | **PA7** ↔ GND | nhấn = 0 |

### 1.4 Chân để dành (đưa ra header phụ)

PB5, PB6, PB7. PB6 = TIM4_CH1 (servo SG90 nếu làm phần mở rộng); PB6/PB7 = I2C1 (màn OLED nếu cần).

### 1.5 Gợi ý vẽ

Silkscreen ghi chức năng cạnh linh kiện ("PHANH", "SO P/R/N/D", "TERM 120Ω", "CAN IN/OUT"); 4 lỗ M3 để bắt cột đồng lên tấm mica.

## 2. ECU1 VCU (Hiwonder, không thuộc PCB trên)

**PE2** → 330 Ω → LED → GND. Dò schematic Hiwonder V1.1 để tìm số chân PE2 trên header H1 trước khi hàn.
Buzzer PA8, công tắc PD3 (khoá điện), nút K1 (PE1): có sẵn trên board.

## 3. Jetson (gateway)

Chốt 17/11/2026: **không làm tấm mạch riêng**. Jetson có sẵn bộ điều khiển CAN (mttcan, `can0`), chỉ cần module SN65HVD230 thứ tư
cắm thẳng vào J17 bằng 4 dây cái–cái: 3V3 → 3V3, GND → GND, CAN_TX → CTX, CAN_RX → CRX.

- **Giữ trở 120 Ω trên module này** (Jetson ở đầu bus).
- Dây CANH/CANL của bus bắt vào module. GND bus nối một chân GND trên header 40 chân của Jetson (ví dụ chân 6) — Jetson cấp nguồn riêng.
- J17 chân 1/2: Carrier Board Spec (Table 3-5) ghi 1 = CAN_TX, 2 = CAN_RX; Developer Guide ghi ngược lại → **đọc chữ in trên carrier board** trước khi cắm.

## 4. Mua sắm

Xem Sổ tay ĐAKS, mục GĐ 6. Thay đổi so với danh sách đó: đèn pha dùng **ON-OFF-ON** (cần 2 công tắc ON-OFF-ON, 1 công tắc gạt 2 vị trí);
thêm tụ 100 nF × ~3, 10 µF × 1 mỗi tấm, cầu đấu vít 3 chân × 2 mỗi tấm, header cái cho board Yahboom và module.

## 5. Nguồn (chốt 17/11/2026)

Pin 12V → tấm nguồn Hiwonder (tầng dưới của bộ điều khiển cũ, công tắc tổng):
- Cầu đấu **5V** → **J13** (KF301-2P) trên tấm ECU2 và ECU3 → **D5 1N5819** (chống cắm ngược) → chân 5V board Yahboom → ổn áp trên board → 3,3V.
- Cầu đấu **12V** → cổng nguồn **ECU1** (Hiwonder F407 nhận DC 5–12,6V). USB-C của ECU1 có diode chống dòng ngược → cắm laptop cùng lúc vẫn an toàn.
- Jetson: adapter riêng, chỉ nối GND chung bus.

Quy tắc: đang cấp nguồn qua J13 thì **không cắm USB-C** board Yahboom; nạp bằng ST-Link chỉ nối SWDIO, SWCLK, GND.
Pin lithium 3 cell: sạc khi xuống dưới ~10V; tắt công tắc tổng khi rời bàn.
