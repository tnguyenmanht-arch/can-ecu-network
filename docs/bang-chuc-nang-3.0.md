# Bảng chức năng ĐAKS (GĐ 3, bước 3.0)

Chép từ Sổ tay ĐAKS, tab "Lộ trình", bước 3.0 (chốt 29/10/2026). Claude app chép vào repo ngày 09/12/2026 để đối chiếu test E2, E7, E9 theo mã. Bản gốc vẫn là Sổ tay.

**Mã V-01…V-15 (ECU1 VCU):** bản hiện hành nằm ở `docs/ecu1-vcu-spec.md` (đã cập nhật sau E2/E3, có các quyết định 08/12). Không chép lại ở đây để tránh hai bản lệch nhau.

## ECU2 Pedal

F103 không có OS: vòng `while(1)` + SysTick 1 ms, đọc đầu vào mỗi 10 ms, COM gửi mỗi 20 ms.

| Mã | Yêu cầu "Khi … thì …" | Nguồn |
|---|---|---|
| P-01 | Đọc biến trở bằng ADC 12 bit, quy về AccelPedal_pct 0–100 % (bước 0,5 %); dưới 3 % coi là 0 | DBC |
| P-02 | Thêm 2 trở nối tiếp hai đầu biến trở và 1 trở kéo xuống ở chân ADC để dải hợp lệ khoảng 5–95 % thang ADC; ra ngoài dải (đứt dây) thì AccelPedal_pct = 255 (SNA) | DBC |
| P-03 | Nút phanh ổn định ≥ 20 ms mới đổi Brake | DBC |
| P-04 | Công tắc xoay 4 vị trí, mỗi vị trí 1 chân GPIO → Gear 0 P, 1 R, 2 N, 3 D; đọc ổn định ≥ 20 ms mới đổi (chống dội lúc xoay qua giữa hai vị trí); không chân nào hoặc hai chân cùng lúc thì Gear = 7 (SNA) | DBC |
| P-05 | Gửi Pedal mỗi 20 ms; ba tín hiệu lấy từ cùng một lượt đọc (PedalGroup) | DBC |

## ECU3 Body

Đầu ra vật lý là 4 LED rời (xi-nhan trái, xi-nhan phải, phanh, khoá) + trở 330 Ω; LED trên board làm nhịp tim. App hiển thị lại các trạng thái này từ bus (tầng 3).

| Mã | Yêu cầu "Khi … thì …" | Nguồn |
|---|---|---|
| B-01 | Đọc công tắc cửa (nối DoorFL), công tắc gạt 3 vị trí ON-OFF-ON làm cần xi-nhan (2 chân GPIO: gạt trái → TurnLeft = 1, gạt phải → TurnRight = 1), công tắc đèn pha; chống dội 20 ms. Ba cửa còn lại gửi 0 | DBC |
| B-02 | Gửi BodyStatus mỗi 100 ms và ngay khi đổi, hai lần gửi cách nhau ≥ 20 ms | DBC |
| B-03 | Khi cần xi-nhan bật thì LED xi-nhan bên đó nháy 1,5 Hz. Trên bus chỉ gửi trạng thái cần gạt, không gửi từng nhịp đèn | Kiến trúc |
| B-04 | Khi Brake = 1 thì LED phanh sáng; mất Pedal quá 100 ms thì LED phanh tắt | Kiến trúc |
| B-05 | Khi nhận LockCommand có LockCmdCounter khác lần trước và khác 15 thì xử lý: lệnh mở khi VehicleSpeed > 15 km/h → Rejected; đã đúng trạng thái → AlreadyInState; còn lại thực hiện → Done, LockSource = 0. Trả LockCmdCounterEcho. LockReq = 0 hoặc 3 thì bỏ qua, không echo | Kiến trúc, DBC |
| B-06 | Nút trên ECU3 đảo khoá ↔ mở, luôn được kể cả khi đang chạy, LockSource = 2 | Kiến trúc |
| B-07 | Khi VehicleSpeed vượt từ ≤ 15 lên > 15 km/h mà đang mở thì tự khoá một lần, LockSource = 1; xuống dưới 10 km/h thì lần vượt sau mới tự khoá lại | Kiến trúc |
| B-08 | Mất VehSpeed quá 100 ms thì không tự khoá và không chặn lệnh mở | Kiến trúc |
| B-09 | Gửi LockStatus mỗi 100 ms và ngay khi đổi (cách nhau ≥ 20 ms); lúc khởi động LockCmdCounterEcho = 15 | DBC |
| B-10 | Cơ cấu khoá là LED khoá (sáng = khoá); không phát hiện được lỗi nên LockState không bằng 2. Servo SG90 để phần mở rộng | Kiến trúc |

## Jetson gateway

Jetson không làm việc an toàn nào: tắt Jetson thì ECU1–ECU3 vẫn chạy đúng, app chỉ mất hiển thị.

| Mã | Yêu cầu "Khi … thì …" | Nguồn |
|---|---|---|
| G-01 | Nhận mọi khung trên can0 (500 kbit/s), giải mã theo vehicle.dbc, gửi sang app theo tên tín hiệu; dùng lại gateway.py của ĐACN (--interface socketcan --channel can0) | ĐACN 25/10 |
| G-02 | Message quá timeout trong DBC thì gửi null cho mọi tín hiệu của message đó | ĐACN 25/10 |
| G-03 | Giá trị SNA gửi đúng như DBC (chuỗi "SNA"), phân biệt với mất ECU (null) | Đề xuất 29/10 |
| G-04 | Lệnh từ app → LockCommand, LockCmdCounter = cmd_seq % 15; chỉ gửi theo sự kiện | ĐACN 25/10, DBC |
| G-05 | Mọi ID ngoài 0x500–0x5FF bị chặn và ghi log | Kiến trúc |
| G-06 | Ghi log toàn bộ bus (candump) để tính tải bus và độ trễ ở GĐ 8 | Kiến trúc mục 9 |

Ghi chú 09/12: G-06 hiện làm bằng tay (candump khi đo), chưa tự chạy cùng gateway.
