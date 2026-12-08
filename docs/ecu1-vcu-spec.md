# ECU1 VCU — Đặc tả (bước E1)

ECU1 chạy trên board Hiwonder V1.2 (STM32F407, Trampoline OSEK). Nó nhận `Pedal` và `BodyStatus`,
chạy mô hình xe và pin, rồi gửi `VehSpeed`, `VcuStatus`, `Battery`. Nó cũng cảnh báo cửa mở ngay tại
chỗ bằng buzzer và LED.

Nguồn của tài liệu này:
- Sổ tay ĐAKS, tab "Lộ trình", GĐ 3: bảng chức năng (bước 3.0, chốt 29/10/2026), bảng thiết kế task
  (chốt 30/10/2026), Bảng A cảnh báo cửa.
- `can/vehicle.dbc` bản 1.0.
- Các quyết định của Thắng ngày 08/12/2026 (mục 7).

Chưa có code. Code viết ở các bước sau, trên nhánh `feat/ecu1-vcu`.

## 1. Phần cứng dùng

| Chân | Chức năng | Mức tích cực | Mã |
|---|---|---|---|
| PD3 | Khoá điện (công tắc số 1, kéo lên 10 kΩ) | 0 = ON (gạt về phía cổng USB-C) | V-10 |
| PE1 | Nút K1 (kéo lên 10 kΩ) | 0 = đang nhấn | V-11 |
| PA8 | Buzzer (qua S8050) | 1 = kêu | V-06 |
| PE2 | LED cảnh báo rời, nối PE2 → 330 Ω → LED → GND | 1 = sáng | V-06, V-07, V-09 |
| PE10 | LED trên board (nhịp tim) | 0 = sáng | V-15 |
| PD0 / PD1 | CAN1 RX / TX, đã nối sẵn tới VP230, R23 120 Ω hàn cố định | — | — |

PE2 chưa xác nhận đã hàn (xem mục 7).

## 2. Bảng chức năng V-01…V-15

Lấy nguyên từ Sổ tay. Cột "Tín hiệu DBC / chân" là phần thêm vào để đối chiếu với `vehicle.dbc`.

| Mã | Trạng thái | Yêu cầu "Khi … thì …" | Tín hiệu DBC / chân | Nguồn |
|---|---|---|---|---|
| V-01 | Giữ | Khi READY, đang ở số D hoặc R (ở P và N ga không có tác dụng), `Brake` = 0 và `AccelPedal_pct` > 0 thì `VehicleSpeed` tăng, ga càng lớn tăng càng nhanh. Ga = 0 thì giảm dần do lực cản; `Brake` = 1 thì giảm nhanh hơn. Tốc độ không âm, không vượt tối đa của mô hình | vào: `AccelPedal_pct`, `Brake`; ra: `VehicleSpeed` | Kiến trúc |
| V-02 | Giữ | `GearActual` theo `Gear` người lái yêu cầu, trừ: chuyển D↔R hoặc vào P khi `VehicleSpeed` ≥ 1 km/h thì giữ số cũ; `Gear` = SNA hoặc mất `Pedal` thì giữ số cũ | vào: `Gear`; ra: `GearActual` | DBC |
| V-03 | Giữ | `MotorRpm` = k × `VehicleSpeed`, mang dấu âm khi xe đang lùi. `VehicleSpeed` luôn không dấu. *(Sửa 08/12, bản Sổ tay ghi "âm khi `GearActual` = R": mô-tơ nối thẳng bánh xe nên chiều quay theo chiều xe chạy, kể cả khi trôi ở N)* | ra: `MotorRpm` | DBC |
| V-04 | Giữ | Khi xe chạy, `Soc_pct` giảm theo tải (tỉ lệ % ga × thời gian); `BattVoltage` tính từ SOC, trong 350–400 V. `LowBattWarn` = 1 khi `Soc_pct` < 20 %, về 0 khi > 22 %. Pin là mô hình, không đo | ra: `Soc_pct`, `BattVoltage`, `LowBattWarn` | DBC |
| V-05 | Giữ | VCU gửi `VehSpeed` mỗi 20 ms và `Battery` mỗi 500 ms (sai lệch ≤ 10 %), kể cả khi khoá điện OFF hoặc chưa READY | 0x100, 0x400 | DBC |
| V-06 | Giữ | Khi có ít nhất một cửa mở (`DoorFL..RR` = 1) và `VehicleSpeed` > 3 km/h thì trong ≤ 200 ms buzzer PA8 bíp ngắt quãng 2 Hz và LED PE2 nháy cùng nhịp. Tắt trong ≤ 200 ms khi mọi cửa đóng hoặc tốc độ < 2 km/h (vùng trễ 2–3 km/h để không bật tắt liên tục quanh ngưỡng). Ưu tiên hơn V-07 | vào: `DoorFL..RR`, `VehicleSpeed`; ra: PA8, PE2, `DoorWarnLevel` = 2 | Kiến trúc, chung với ĐACN |
| V-07 | Giữ | Khi khoá điện ON, có cửa mở và `VehicleSpeed` ≤ 3 km/h thì trong ≤ 200 ms LED PE2 sáng liên tục, buzzer im (nhắc nhẹ) | ra: PE2, `DoorWarnLevel` = 1 | Thắng, 28/10 |
| V-08 | Giữ | Khi không nhận `Pedal` quá 100 ms, hoặc nhận `AccelPedal_pct` = SNA, thì VCU coi ga = 0 (xe chậm dần về 0, không phanh gấp), vẫn gửi `VehSpeed` như thường, báo lỗi qua V-12. Khi `Pedal` có lại, ga chỉ có tác dụng sau khi `AccelPedal_pct` về 0 một lần. Không ngắt khỏi bus | vào: timeout 0x080, `AccelPedal_pct`; ra: `PedalLost` | Kiến trúc, câu 3.4 |
| V-09 | Giữ | Khi không nhận `BodyStatus` quá 500 ms thì trạng thái cửa là "không biết": tắt V-06, V-07; LED PE2 nháy chậm 0,5 Hz, buzzer im; báo lỗi qua V-12. Có lại `BodyStatus` thì hoạt động bình thường | vào: timeout 0x300; ra: `BodyLost`, `DoorWarnLevel` = 3, PE2 | Mới, 29/10 |
| V-10 | Giữ | Khi PD3 = 0 ổn định 5 lần đọc liên tiếp, 40–50 ms tuỳ pha *(sửa 08/12, Sổ tay ghi "≥ 50 ms")* (công tắc số 1 gạt về phía USB-C) thì khoá điện ON; PD3 = 1 thì OFF. Khi OFF: READY = 0, ga không tác dụng, xe chậm dần về 0, VCU vẫn gửi mọi message | vào: PD3; ra: `IgnitionOn` | Ý tưởng 22/10 |
| V-11 | Giữ | Khi khoá điện ON, `Brake` = 1 và bấm K1 (PE1, chống dội 5 lần đọc liên tiếp, 40–50 ms tuỳ pha) thì READY = 1. Chưa READY thì bỏ qua ga. READY về 0 khi khoá điện OFF, hoặc khi bấm K1 lúc `VehicleSpeed` < 1 km/h; bấm K1 khi xe đang chạy thì bỏ qua | vào: PE1, `Brake`; ra: `ReadyState` | Ý tưởng 22/10 |
| V-12 | Giữ | VCU gửi một message trạng thái mới mỗi 100 ms gồm: khoá điện, READY, trạng thái cảnh báo cửa (0 tắt, 1 nhắc nhẹ V-07, 2 cảnh báo V-06, 3 mất ECU3 V-09), cờ mất `Pedal`, cờ mất `BodyStatus`. Tên, ID, vị trí bit chốt ở 3b | 0x110 `VcuStatus` (DBC 1.0) | ĐACN, 25/10 |
| V-13 | Để sau | Đo điện áp nguồn thật qua PB0 (ADC, cầu chia 1/11). Phần mở rộng, cần thầy duyệt | PB0 | Ý tưởng 22/10 |
| V-14 | Để sau | Mô-tơ M1 + encoder thay mô hình tốc độ. Phần mở rộng, cần thầy duyệt; chỉ làm nếu xong GĐ 8 sớm | — | Ý tưởng 22/10 |
| V-15 | Giữ | Khi OS chạy, LED PE10 (hàn sẵn trên board) đảo mỗi 500 ms; LED đứng yên nghĩa là OS treo. Khác LED cảnh báo rời PE2 | PE10 | Bring-up |

**Đối chiếu với mã tạm C1–C15** (báo cáo đọc đặc tả ngày 08/12):

| Mã tạm | Mã chính thức |
|---|---|
| C2 khoá điện | V-10 |
| C3 READY | V-11 |
| C4 mất `Pedal` | V-08, V-12 |
| C5 mất `BodyStatus` | V-09, V-12 |
| C6 lọc ga | V-01, V-08, V-10, V-11 |
| C7 cài số | V-02 |
| C8 mô hình xe | V-01, V-03 |
| C9 mô hình pin | V-04 |
| C10 mức cảnh báo cửa | V-06, V-07, V-09 (Bảng A) |
| C11 buzzer + LED PE2 | V-06, V-07, V-09 |
| C12 gửi khung theo chu kỳ | V-05, V-12 |
| C14 nhịp tim PE10 | V-15 |
| C1 ISR nhận CAN, C13 bật ngắt trong `StartupHook`, C15 struct `g_ecu1` để đọc qua SWD | hạ tầng, không có mã V (mục 4) |

## 3. Message ECU1 nhận và gửi (DBC 1.0)

| ID | Message | Chiều | Chu kỳ | Timeout | Tín hiệu ECU1 dùng |
|---|---|---|---|---|---|
| 0x080 | `Pedal` | nhận từ ECU2 | 20 ms | 100 ms | `AccelPedal_pct` (0,5 %, 255 SNA), `Brake`, `Gear` (0 P, 1 R, 2 N, 3 D, 7 SNA) |
| 0x300 | `BodyStatus` | nhận từ ECU3 | 100 ms + khi đổi (cách ≥ 20 ms) | 500 ms | `DoorFL`, `DoorFR`, `DoorRL`, `DoorRR` |
| 0x100 | `VehSpeed` | gửi | 20 ms | (bên nhận: 100 ms) | `VehicleSpeed` (0,01 km/h), `MotorRpm` (1 rpm, có dấu), `GearActual` |
| 0x110 | `VcuStatus` | gửi | 100 ms | (bên nhận: 500 ms) | `IgnitionOn`, `ReadyState`, `PedalLost`, `BodyLost`, `DoorWarnLevel` |
| 0x400 | `Battery` | gửi | 500 ms | (bên nhận: 2500 ms) | `Soc_pct` (0,5 %), `BattVoltage` (0,1 V), `LowBattWarn` |

Bộ lọc phần cứng chỉ nhận 0x080 và 0x300. Bảng COM, CanIf và hàm `Rte_Read_*` / `Rte_Write_*` đã sinh sẵn
trong `ecu1_vcu/gen/` (khớp DBC 1.0, sha256 `b81ba3eb20e7`). ECU3 dùng `VehicleSpeed` để tự khoá cửa, nên
0x100 là khung an toàn của ECU1.

## 4. Thiết kế task

ECU1 dùng 1 ISR và 2 task (Sổ tay, chốt 30/10). Gần như mọi việc gom vào `Task_10ms` và chạy theo chiều
dữ liệu, nên không cần Resource.

| Task / ISR | Việc làm | Chu kỳ / kích hoạt | Ưu tiên | Dữ liệu dùng chung | USEFLOAT | Lý do |
|---|---|---|---|---|---|---|
| ISR2 `CanRxIsr` | Lấy khung khỏi FIFO0, nhả FIFO, chép nguyên 8 byte vào bộ đệm của ID đó, đánh dấu vừa nhận. Không bóc tách tín hiệu | Ngắt CAN1_RX0, theo sự kiện. Bộ lọc chỉ nhận 0x080, 0x300: khoảng 60 khung/s, xấu nhất 100 | Trên mọi task | Bộ đệm Rx: ISR ghi, `Task_10ms` đọc trong `SuspendOSInterrupts` / `ResumeOSInterrupts` | Không (ISR cấm float) | ISR ngắn, vài µs; phải nhả FIFO để không bão ngắt |
| `Task_10ms` | ① đọc PD3, K1 + chống dội 50 ms; ② `Com_MainFunctionRx` (chép bộ đệm, bóc tách, timeout `Pedal` 100 ms, `BodyStatus` 500 ms); ③ khoá điện / READY; ④ mô hình xe: số → tốc độ → vòng quay → pin; ⑤ cảnh báo cửa → buzzer, LED PE2; ⑥ SWC ghi tín hiệu qua `Rte_Write`; ⑦ `Com_MainFunctionTx` (0x100 mỗi 2 lượt, 0x110 mỗi 10 lượt, 0x400 mỗi 50 lượt) | Alarm 10 ms | 2 | Mọi biến điều khiển chỉ task này dùng; chỉ task này gửi khung | Có (mô hình dùng số thực, F407 có FPU) | Các việc là một chuỗi dữ liệu liền nhau cùng nhịp; tách task chỉ sinh thêm dữ liệu dùng chung và Resource |
| `Task_Heartbeat` | Đảo LED PE10 (V-15) | Alarm 500 ms | 1 | Không | Không | Ưu tiên thấp nhất: còn nháy là OS còn dư thời gian cho mọi task |
| Idle | `wfe`, CPU ngủ | Khi không task nào READY | 0 | — | — | Có sẵn trong Trampoline |

Ánh xạ sang code hiện có (bảng task viết trước GĐ 5, khi chưa có tên module):
- ISR: `Can_IsrRx` → `CanIf_RxIndication` → COM chép 8 byte vào bộ đệm PDU.
  Đồng hồ timeout được đặt lại ở `Com_MainFunctionRx` (bước ②), không đặt trong ISR.
- "Chỉ task này gửi khung": `Com_MainFunctionTx` → `CanIf_Transmit` → `Can_Write`.
  `Can.c` không chống gọi chồng, nên chỉ `Task_10ms` được gọi chuỗi này.
- Vùng tới hạn của COM: `SchM_Enter_Com` / `SchM_Exit_Com` ở file mới `drivers/mcu/stm32f407/schm_com_f407.c`,
  gọi `SuspendOSInterrupts` / `ResumeOSInterrupts`.
- Khởi động: `main` gọi `Can_Init`, `CanIf_Init` (bộ lọc), `Com_Init`, rồi `StartOS`.
  `StartupHook` (`STARTUPHOOK = TRUE`) gọi `Can_EnableRxIrq`. Bật ngắt trong `main` gây HardFault (16/11).
- `main` đặt `DBGMCU->CR |= DBG_SLEEP` để đọc RAM qua SWD HOTPLUG được khi Idle ngủ.

**Hạn chế đã biết: `CanRxIsr` vào thừa 1 lần mỗi khung** (đo trên bus thật 08/12, Thắng chọn giữ nguyên tới sau demo):
- Trampoline chạy thân ISR2 ở **thread mode không đặc quyền**, **sau khi** ngắt phần cứng
  (`CAN1_RX0_IRQ_Handler`) đã thoát. Lúc thoát, FIFO0 còn khung nên đường IRQ (theo mức) còn cao và NVIC đặt
  lại cờ chờ. Thân ISR2 đọc và nhả FIFO xong thì CPU vào ngắt thêm một lần: FIFO rỗng, `Can_IsrRx` thoát ngay
  ở lượt kiểm đầu. Không mất khung, không hỏng dữ liệu; tốn khoảng 60 lần vào ngắt thừa mỗi giây.
- Chứng cứ:
  - `g_ecu1.isrEmpty` ≈ `g_ecu1.rxFrames` ≈ 60/s, `isr` ≈ 120/s (bản `bc2afa6`, 21:50).
  - Đọc lại `RF0R` + `__DSB()` không hết, nên không phải ghi trễ.
  - Thử xoá cờ bằng `NVIC_ClearPendingIRQ` (bản `e3b8b14`, nạp 21:54) → HardFault ngay khung đầu:
    CFSR = 0x00008200 (PRECISERR, BFARVALID), **BFAR = 0xE000E280 = `NVIC->ICPR0`**, HFSR = FORCED,
    **CONTROL.nPRIV = 1**. Thread mode không đặc quyền không được ghi NVIC. Bản đó đã revert.
- Hướng sửa sau demo: đổi `CanRxIsr` thành **ISR loại 1** (chạy ngay trong ngắt phần cứng, có đặc quyền, nhả
  FIFO trước khi thoát), và `SchM_Enter/Exit_Com` dùng **`SuspendAllInterrupts` / `ResumeAllInterrupts`**
  (`SuspendOSInterrupts` không chặn ISR1, nên COM sẽ có tranh chấp). Phải sửa OIL và kiểm lại trên bus.

## 5. Mô hình xe và pin

Hằng số lấy y hệt `simulator/ecu_sim.py` của ĐACN. Mô hình chỉ để số liệu trông hợp lý, không phải xe thật.
`Task_10ms` tính mỗi lượt với dt = 0,01 s, bằng số thực (`float`).

| Hằng | Giá trị | Đơn vị | Ý nghĩa |
|---|---|---|---|
| `A_MAX` | 3,0 | m/s² | gia tốc khi ga 100 % ở số D |
| `ROLL` | 0,15 | m/s² | cản lăn, chỉ khi v > 0 |
| `AERO` | 0,0012 | 1/m | cản gió, a = AERO · v² |
| `BRAKE_DECEL` | 6,0 | m/s² | giảm tốc khi `Brake` = 1; cũng dùng khi ở P |
| `V_MAX_D` | 150 | km/h | tốc độ tối đa số D |
| `V_MAX_R` | 20 | km/h | tốc độ tối đa số R |
| `K_RPM` | 80 | rpm/(km/h) | 150 km/h ↔ 12000 rpm |
| `DRAIN` | 0,05 | %/s ở ga 100 % | tốc độ tụt pin (cố ý nhanh để thấy số chạy) |
| `SOC_INIT` | 80 | % | SOC mỗi lần khởi động (ECU1 không lưu SOC) |
| `LOW_ON` / `LOW_OFF` | 20 / 22 | % | ngưỡng bật / tắt `LowBattWarn` |

**Ga hiệu dụng** `g` (%) bằng 0 khi có bất kỳ điều kiện nào sau đây, còn lại bằng `AccelPedal_pct`:
- chưa READY (V-11), hoặc khoá điện OFF (V-10);
- `GearActual` là P hoặc N (V-01);
- `Brake` = 1: **phanh thắng ga**;
- mất `Pedal` hoặc `AccelPedal_pct` = SNA (V-08);
- chưa "nạp lại" sau lỗi (V-08): khi `Pedal` có lại, `g` = 0 cho tới lượt đầu tiên `AccelPedal_pct` = 0.

Khi mất `Pedal`, VCU coi `Brake` = 0 (V-08: chậm dần, không phanh gấp).

**`PedalLost`** (V-08, V-12) giữ đúng nghĩa DBC: = 1 **chỉ khi** không nhận khung `Pedal` quá 100 ms.
Ga SNA (khung vẫn tới, `AccelPedal_pct` = 255) thì ga = 0 nhưng `PedalLost` = 0; app tự thấy "SNA" qua
tín hiệu `AccelPedal_pct` mà gateway gửi lên. Đây là cách hiểu chốt 08/12 cho câu "báo lỗi qua V-12" của V-08.

**Tốc độ** (v tính bằng m/s, chỉ độ lớn):

```
a_kéo = A_MAX · g/100          ở D
      = 0,5 · A_MAX · g/100    ở R
      = 0                      ở P, N
a_cản = AERO · v² + ROLL·[v > 0] + BRAKE_DECEL·[Brake = 1] + BRAKE_DECEL·[GearActual = P]
v     = min( max(0, v + (a_kéo − a_cản) · dt), v_max )      v_max = V_MAX_R ở R, V_MAX_D ở số khác
VehicleSpeed [km/h] = 3,6 · v
```

**Vòng quay** (V-03): `MotorRpm = K_RPM × VehicleSpeed` ở mọi số, mang dấu âm khi xe đang lùi
(`dir` = lùi, mục 6.3). Mô-tơ nối thẳng bánh xe (xe điện một cấp số), nên chiều quay theo chiều xe chạy:
lùi rồi về N mà xe còn trôi lùi thì rpm vẫn âm. Tối đa 150 × 80 = 12000 rpm, vừa dải ±12000 của DBC.

**Pin** (V-04):

```
Soc_pct     = max(0, Soc_pct − DRAIN · g/100 · dt)
BattVoltage = 350 + 0,5 · Soc_pct          [V]   (0 % → 350 V, 100 % → 400 V)
LowBattWarn : 0 → 1 khi Soc_pct < 20 ;  1 → 0 khi Soc_pct > 22
```

Công thức `BattVoltage` là giả định tuyến tính để vừa dải 350–400 V của V-04 (Thắng duyệt 08/12).
**Việc sau, repo ĐACN:** bộ giả lập (`simulator/ecu_sim.py`) đang dùng 340 + 0,6 · SOC, cần đổi sang
350 + 0,5 · SOC cho khớp ECU1 thật.

**Đổi sang giá trị thô khi `Rte_Write`:**

| Tín hiệu | Giá trị thô |
|---|---|
| `VehicleSpeed` | round(km/h × 100) |
| `MotorRpm` | round(rpm), int16 |
| `GearActual` | 0 P, 1 R, 2 N, 3 D |
| `Soc_pct` | round(% × 2) |
| `BattVoltage` | round(V × 10) |

## 6. Logic trạng thái

### 6.1 Khoá điện (V-10)

PD3 đọc mỗi 10 ms (bước ①). Mức mới phải đọc được 5 lần đọc liên tiếp (40–50 ms tuỳ pha) mới đổi
`IgnitionOn`: lần đọc đầu tiên rơi vào bất kỳ chỗ nào trong 10 ms đầu sau khi chân đổi mức.
Áp dụng cả chiều ON → OFF. PD3 = 0 là ON.

### 6.2 READY (V-11)

K1 chống dội 5 lần đọc liên tiếp (40–50 ms tuỳ pha); chỉ xét **sườn nhấn** (từ nhả sang nhấn sau chống dội).

```
NOT_READY ──[IgnitionOn = 1 ∧ Brake = 1 ∧ sườn nhấn K1]──► READY
READY ──[IgnitionOn = 0]──► NOT_READY                     (ở mọi tốc độ)
READY ──[sườn nhấn K1 ∧ VehicleSpeed < 1 km/h]──► NOT_READY
```

- Bấm K1 khi không đủ điều kiện thì bỏ qua.
- Mất `Pedal` **không** làm ra khỏi READY; chỉ làm ga = 0 (V-08). Lúc mất `Pedal`, `Brake` coi là 0,
  nên không vào READY được.

### 6.3 Cài số (V-02)

Mỗi lượt, nếu `Gear` hợp lệ (không SNA) và `Pedal` không mất thì xét yêu cầu. Đổi số không cần READY.
VCU nhớ thêm **chiều chạy** `dir` (tiến / lùi) = số kéo gần nhất đã cài (D → tiến, R → lùi).

| Yêu cầu | Được cài khi | Không thì |
|---|---|---|
| N | luôn | — |
| P | `VehicleSpeed` < 1 km/h | giữ số cũ |
| D | `VehicleSpeed` < 1 km/h, hoặc `dir` = tiến | giữ số cũ |
| R | `VehicleSpeed` < 1 km/h, hoặc `dir` = lùi | giữ số cũ |

Hàng D và R chặn cả việc **lách qua N** để đổi chiều: đang lùi ≥ 1 km/h, về N rồi gạt D thì vẫn giữ N.
Khi khởi động: `GearActual` = P, `dir` = tiến. `dir` chỉ đổi khi cài được D hoặc R; vào P, N giữ nguyên `dir`.
`dir` cũng quyết định dấu `MotorRpm` (V-03).

Hai quy tắc thêm khi cài được số (Thắng quyết 08/12 tối, sau bước 4 test trên bus thật):

- **(a) `dir` đổi (D ↔ R) thì tốc độ = 0.** Đổi chiều chỉ xảy ra khi < 1 km/h (bảng trên), nên đây là giản
  lược mô hình: bỏ bước nhảy < 1 km/h. Trước đó mô hình giữ độ lớn tốc độ, xe đang trôi lùi 1,01 km/h vào D
  thì lượt sau thành tiến 1,10 km/h (`MotorRpm` −81 → +88). Vào lại số cùng chiều, hoặc vào P, N: không đặt lại.
- **(b) Mỗi khi `GearActual` đổi sang D hoặc R** (tự vào theo quyết định #4 hay gạt tay) thì ga phải về 0
  một lần mới có tác dụng (dùng lại cơ chế V-08). Giữ nguyên D hoặc R thì không ảnh hưởng. Nếu ga đang
  = 0 đúng lượt số vào thì ga có tác dụng ngay từ lượt sau.

### 6.4 Mức cảnh báo cửa — Bảng A

Kiểm từ trên xuống mỗi lượt `Task_10ms`, gặp dòng đúng đầu tiên thì dừng. Thứ tự dòng là thứ tự ưu tiên.
"Có cửa mở" = ít nhất một trong `DoorFL..RR` = 1.

| Thứ tự | Điều kiện | `DoorWarnLevel` | Buzzer PA8 | LED PE2 | Mã |
|---|---|---|---|---|---|
| 1 | Mất `BodyStatus` quá 500 ms | 3 Unknown | im | nháy 0,5 Hz | V-09 |
| 2 | Có cửa mở và tốc độ > 3 km/h (chỉ tắt khi < 2 km/h) | 2 Warning | bíp 2 Hz | nháy 2 Hz | V-06 |
| 3 | Có cửa mở và khoá điện ON | 1 Reminder | im | sáng liền | V-07 |
| 4 | Còn lại | 0 Off | im | tắt | — |

- Dòng 2 viết đủ: có cửa mở ∧ (v > 3 km/h ∨ (mức lượt trước = Warning ∧ v ≥ 2 km/h)). Đóng hết cửa
  thì rời Warning ngay.
- Dòng 1 thắng cả khi khoá điện OFF. Dòng 2 không cần khoá điện.
- Lúc khởi động, COM coi `BodyStatus` là mất cho tới khung đầu tiên (`Com.c`, `Com_Init`), nên mức là
  Unknown trong khoảng 0,5 s đầu.
- VCU không bao giờ gửi `DoorWarnLevel` = 7 (SNA).
- Nhịp nháy đếm bằng số lượt `Task_10ms`: 2 Hz = 25 lượt bật / 25 lượt tắt; 0,5 Hz = 100 / 100.
  Buzzer và LED PE2 ở Warning bật tắt **cùng pha**.

## 7. Quyết định 08/12/2026

| Chủ đề | Quyết định |
|---|---|
| Task | ISR2 `CanRxIsr` (chỉ chép 8 byte, không float) + `Task_10ms` (ưu tiên 2, `USEFLOAT`, thứ tự ①–⑦) + `Task_Heartbeat` 500 ms (PE10). Không Resource |
| Hằng số mô hình | Y hệt `ecu_sim.py`: `A_MAX` 3, `ROLL` 0,15, `AERO` 0,0012, `BRAKE` 6, `V_MAX` 150 / 20 km/h, 80 rpm/(km/h). SOC khởi đầu 80 % |
| Pin | Theo V-04: 350–400 V; `LowBattWarn` bật < 20 %, tắt > 22 % |
| Ga và phanh | Phanh thắng ga |
| `MotorRpm` | 80 × km/h ở mọi số, âm khi xe đang lùi theo `dir` (V-03 sửa, vì mô-tơ nối thẳng bánh xe) |
| `PedalLost` | Chỉ khi mất khung `Pedal` quá 100 ms (nghĩa DBC). Ga SNA → ga = 0, không bật `PedalLost` |
| Chỗ tự thêm trong spec | Đồng ý cả 6: `BattVoltage` = 350 + 0,5·SOC; R kéo 0,5 × `A_MAX` và `DRAIN` 0,05 %/s theo `ecu_sim.py`; mất `Pedal` coi `Brake` = 0; PD3 chống dội cả hai chiều; nhớ `dir` để chặn lách qua N; nháy 50 % đếm theo lượt `Task_10ms` |
| Việc sau (ĐACN) | Giả lập đổi `BattVoltage` sang 350 + 0,5·SOC |
| `GearActual` | Theo V-02; khởi động ở P; chặn cả đổi chiều lách qua N khi ≥ 1 km/h |
| READY | Theo V-10, V-11; K1 chống dội 5 lần đọc liên tiếp (40–50 ms tuỳ pha). Mất `Pedal`: không ra READY, ga = 0, ga chỉ có tác dụng lại sau khi `AccelPedal_pct` về 0 một lần (V-08) |
| Bảng A | Lúc khởi động tính là mất (Unknown khoảng 0,5 s); Unknown ưu tiên cả khi khoá điện OFF; Warning không cần khoá điện; luôn gửi mọi khung; không gửi SNA |
| Còi Warning | Bíp ngắt quãng 2 Hz cùng nhịp LED PE2 |
| Phân công | File OIL (`ecu1_vcu/ecu1_vcu.oil`) do Claude app viết theo yêu cầu của Thắng. Claude Code viết `SwcVcu`, `main`, `schm_com_f407.c` |
| LED PE2 | Chưa điền (đã hàn / chưa hàn) |

**Chốt thêm sau E2** (8 chỗ `SwcVcu` tự chọn khi viết code, Thắng đồng ý cả 8 ngày 08/12):

| # | Chủ đề | Quyết định |
|---|---|---|
| 1 | `Gear` = 4, 5, 6 | DBC không định nghĩa: xử lý như SNA, giữ số cũ |
| 2 | Ga thô 201–254 | Vượt 100 % nhưng không phải SNA: coi là không hợp lệ như SNA (ga = 0, phải về 0 một lần mới có tác dụng lại) |
| 3 | Tốc độ dùng trong một lượt | READY và cài số dùng tốc độ của lượt trước; Bảng A dùng tốc độ vừa tính trong lượt |
| 4 | Lệnh cài số bị chặn | Không bỏ đi mà chờ: khi đủ điều kiện thì tự vào, không cần gạt lại. Lý do: `Gear` là vị trí cần số, ECU2 gửi liên tục mỗi 20 ms, nên cần số còn ở D nghĩa là người lái vẫn đang yêu cầu D. *(Lý do này bỏ sót trường hợp đang giữ ga; bổ sung ở #10)* |
| 5 | Ga lúc khởi động | Khởi động tính là mất `Pedal` (V-08), nên phải nhả ga về 0 một lần thì ga mới có tác dụng |
| 6 | Vùng trễ 2–3 km/h của Warning | Chỉ giữ Warning khi lượt trước đang là Warning. Đóng cửa (về Off) rồi mở lại lúc 2,5 km/h thì ra Reminder, không ra Warning |
| 7 | Chống dội PD3, K1 | 5 lần đọc liên tiếp giống nhau, lần đọc đầu tiên thấy mức mới cũng tính: 40–50 ms tuỳ pha (cùng cách ECU2, ECU3) |
| 8 | Pha nháy | Mỗi lần vào mức mới (Warning, Unknown) thì bắt đầu ở pha bật, để đáp ứng ≤ 200 ms của V-06 |

**Chốt thêm sau bước 4 test trên bus thật** (Thắng quyết 08/12 tối, chi tiết ở mục 6.3):

| # | Chủ đề | Quyết định |
|---|---|---|
| 9 | Đổi chiều chạy | `dir` đổi (D ↔ R) thì tốc độ = 0 (giản lược mô hình, bước nhảy < 1 km/h) |
| 10 | Số kéo vừa vào | Mỗi khi `GearActual` đổi sang D hoặc R (tự vào hay gạt tay) thì ga phải về 0 một lần mới có tác dụng (cơ chế V-08). **Bổ sung cho #4:** lý do của #4 ghi chiều 08/12 bỏ sót trường hợp người lái đang giữ ga lúc số bị chặn tự vào. Test bước 4: lùi 20 km/h, gạt D, giữ ga 100 % → D tự vào lúc < 1 km/h và xe lao lên 150 km/h không cần thao tác thêm |

## 8. Đối chiếu với DBC 1.0

Duyệt 08/12. Không sửa DBC lúc này; các lệch "đã biết" để dành cho DBC 1.1.

| # | Chủ đề | DBC 1.0 ghi | Spec | Kết luận 08/12 |
|---|---|---|---|---|
| 1 | Tốc độ tối đa | `CM_ SG_ 256 VehicleSpeed`: "mo hinh gioi han 250" | `V_MAX_D` = 150 km/h (250 × 80 rpm vượt ±12000) | **Lệch đã biết**, sửa comment ở DBC 1.1 |
| 2 | Dấu `MotorRpm` | `CM_ SG_ 256 MotorRpm`: "am khi lui (so R)" | Âm khi xe đang lùi (theo `dir`), kể cả trôi lùi ở N | **Đã khớp**: spec sửa V-03 theo nghĩa "âm khi lùi" của DBC |
| 3 | `PedalLost` khi ga SNA | `CM_ SG_ 272 PedalLost`: "1 = mat Pedal qua 100 ms" | `PedalLost` chỉ báo mất khung; ga SNA → ga = 0, `PedalLost` = 0 | **Đã khớp**: giữ nghĩa DBC, app thấy SNA qua `AccelPedal_pct` |
| 4 | Cờ mất lúc khởi động | `PedalLost` / `BodyLost`: mất "qua 100 ms" / "qua 500 ms" | Mất ngay từ lúc khởi động, trước khi hết 100 / 500 ms | **Lệch đã biết**, giữ có chủ ý. Ghi chú khi viết báo cáo |
| 5 | `LowBattWarn` có vùng trễ | `CM_ SG_ 1024 LowBattWarn`: "1 = Soc duoi nguong" | Bật < 20 %, tắt > 22 % | **Lệch đã biết**, giữ. Trong mô hình SOC chỉ giảm nên không gặp; ghi vùng trễ ở DBC 1.1 |
