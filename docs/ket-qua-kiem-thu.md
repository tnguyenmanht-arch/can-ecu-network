# Kết quả kiểm thử ĐAKS — đối chiếu với kế hoạch GĐ 3 (bước 3f)

Cập nhật 09/12/2026, theo các quyết định Thắng duyệt cùng ngày. Kế hoạch gốc: `docs/ke-hoach-kiem-thu-gd3.md` (19 test, chép từ Sổ tay). Bảng chức năng P/B/G: `docs/bang-chuc-nang-3.0.md`; mã V: `docs/ecu1-vcu-spec.md`.

Nguồn kết quả: `ecu1_vcu/README.md`, `ecu2_pedal/README.md`, `ecu3_body/README.md`, `tests/target/*/README.md`, unit test `tests/host/*` (chạy lại toàn bộ 09/12 trên nhánh `docs/test-report`), repo ĐACN `can-hmi-android` (`simulator/`). Đến 16:06 ngày 09/12 các kết quả mới đều là test trên máy tính; 16:06 nạp bản đo `00cf06b` lên ECU1 (mục 4, buổi 0).

**Firmware cho mọi test bus (E2–E9): ECU1 `00cf06b`** (bản đo TIM2, `g_ecu1` ở `0x200016D0`, 0x110 byte; nạp 09/12 16:06, kết quả nạp: `ecu1_vcu/README.md`), ECU2 `97b2d2c`, ECU3 `b9b908b` (nạp 08/12). Số đo bus trước 09/12 16:06 là của ECU1 `f8c4682` / `eb1d725`.

Trạng thái: **Đạt** = đã chạy đúng cách làm (hoặc cách làm Thắng đã chấp nhận) và đạt tiêu chí. **Chạy một phần** = có kết quả nhưng thiếu số mẫu hoặc thiếu một phần cách làm. **Chưa chạy** = chưa có số đo nào.

## 1. Tóm tắt

| Trạng thái | Số test | Mã |
|---|---|---|
| Đạt | 12 | E1, E3, UT-01, UT-02, UT-03, UT-04, UT-05, UT-06, IT-01, IT-02, BT-01, BT-03 |
| Chạy một phần | 5 | E2, E6, E7, E8, E9 |
| Chưa chạy | 2 | E4, E5 |

Hạng Lõi (5 test cho chương đánh giá): **E1, E3 đạt**; E6, E7 chạy một phần; E4 chưa chạy. Mọi test còn lại đều cần board (lịch ở mục 4).

Ba phép đo bổ sung (mục 3): M-01 đạt (buổi 1, 09/12); M-02 chạy một phần (lần đọc sau nạp, 09/12); M-03 chưa chạy.

Thay đổi so với bản 09/12 sáng (`b620e60`): E1, UT-01, UT-03, UT-05 chuyển sang Đạt (test máy tính, mục 2); IT-02, BT-03 Đạt theo quyết định của Thắng; BT-01 thêm số đo 2,31 V; E5 có tiêu chí hai nhóm; E6 chọn đo bên trong ECU1; E8 đổi từ DWT sang TIM2; E2, E7, E9 đối chiếu theo mã (mục 2.1). Chiều 09/12: Thắng đổi lịch, nạp bản đo `00cf06b` **trước** buổi 1 (buổi 0, đã nạp 16:06, đạt); E8 có lần đọc đầu lúc đứng yên → Chạy một phần; buổi 3 không còn nạp. Buổi 1 làm xong 16:11–16:15: E3, M-01 → Đạt; log lần 2 có thêm số cho B-02 (E2) và dòng "mở khi > 15 km/h → Rejected" (E9).

## 2. Bảng đối chiếu 19 test

| Mã | Tên | Hạng | Nguồn chuẩn | Tiêu chí | Kết quả đã có (số đo, ngày, commit) | Trạng thái | Còn thiếu gì | Việc cần làm trên board |
|---|---|---|---|---|---|---|---|---|
| E1 | BSW dùng chung F103/F407, cấu hình sinh từ DBC | Lõi | AUTOSAR Layered Software Architecture; SWS COM | Không sửa tay dòng nào trong COM, CanIf | **Thí nghiệm thêm message, 09/12**, nhánh nháp `tmp/e1-them-message` (`dcb45f4`, chỉ ở máy, không merge): thêm `BO_ 288 E1Test` (0x120, ECU1 → ECU3, JETSON_GW, 1 tín hiệu 8 bit, chu kỳ 100 ms, timeout 500 ms). Trước khi sinh lại: `comgen --check` báo lệch (rc 1) cho cả 3 ECU. Sau `comgen`: chỉ DBC + 12 file `gen/` đổi; `bsw/`, `drivers/`, `main.c`, `swc/` của 3 ECU **không đổi dòng nào**. Build 3 app 0 cảnh báo (ecu1 13707 → 13735 B, ecu3 5380 → 5400 B, ecu2 3968 B không đổi vì ECU2 không gửi/nhận 0x120); `tests/host/rte` 15/15, `cfg_equiv` giống hệt. Trước đó: cùng `Com.c`, `CanIf.c`, `Can.c` build cho F103 (ECU2, ECU3) và F407 Trampoline (ECU1), 08/12 `ec681bc` | Đạt | — (thí nghiệm không nạp: tiêu chí là "không sửa tay", không phải chạy message mới trên bus) | — |
| E3 | Tải bus | Lõi | ISO 11898-1; Davis và cộng sự 2007 | So với 3,6 % tính từ DBC 1.0, giải thích độ lệch | **Buổi 1, 09/12, ECU1 `00cf06b`**, candump 60 s trên Jetson (chỉ nghe), `tools/busload.py` dựng lại từng khung (CRC-15, bit nhồi thật). Log: `tests/bus_logs/20261209_b1_lan1_yen.log`, `..._lan2_lai.log`. **Lần 1 (để yên, READY, D, 0 km/h, 16:10:57)**: 7919 khung = **132,0 khung/s**, mọi khung 8 byte, bit nhồi 11–16 / khung → **tải thật 3,326 %** (không nhồi 2,931 %, mọi khung xấu nhất 3,564 %). **Lần 2 (lái 14–113 km/h, gạt SW3/SW4/SW5, 16:14:08)**: 7933 khung = 132,2 khung/s (0x300 +10, 0x310 +3 khung theo sự kiện, 0x500 2 khung từ app) → **tải thật 3,253 %**; cửa sổ 1 s lớn nhất 3,315 %. 0 khung lỗi, berr-counter Jetson 0 trước và sau. **Giải thích độ lệch so với 3,6 %**: số khung khớp (132/s); 3,6 % tính mọi khung 135 bit (bit nhồi xấu nhất), thật mỗi khung 111 bit + 11–16 bit nhồi ≈ 126 bit. Lần 2 thấp hơn lần 1 vì dữ liệu tốc độ khác 0 làm ít chuỗi bit giống nhau hơn (0x100: 16 → 9,2 bit nhồi TB). 5,7 % (0x300, 0x310 mỗi cái 50 khung/s) không tạo được bằng tay: gạt công tắc chỉ thêm 13 khung trong 60 s | Đạt | Ghi chú: CRC-15 trong `busload.py` kiểm bằng tự khớp (phần dư = 0, `--selftest`), chưa so với khung mẫu ngoài; số bit không phụ thuộc CRC quá 1–2 bit nhồi | — |
| E4 | Độ trễ đạp ga → VehSpeed đổi | Lõi | Davis 2007 (cận trên thời gian đáp ứng) | Không vượt cận trên ~60 ms; 1000 mẫu | Chưa có. 08/12 chỉ quan sát định tính (ga tăng thì tốc độ tăng) | Chưa chạy | Toàn bộ: script tạo bước ga, script phân tích, 1000 mẫu | Buổi 2 (mục 4) |
| E6 | Thời gian phát hiện mất ECU | Lõi | AUTOSAR SWS COM; OSEK COM 3.0.3 | Trong [timeout, timeout + 10 ms]; 20 lần mỗi node | **1 mẫu trên bus**, 08/12 21:27 (`eb1d725`): khung 0x300 cuối → 0x110 `BodyLost` = 1 sau **570 ms** (timeout 500 ms; số này gồm cả 0…100 ms chờ chu kỳ 0x110 nên không so được với tiêu chí). **Mã đo bên trong ECU1 đã nạp 09/12 16:06** (`00cf06b`, buổi 0; sau nạp chưa có mẫu, `pedalLostCount` = `bodyLostCount` = 0): ISR ghi giờ TIM2 (1 µs) khi nhận 0x080 / 0x300 đủ 8 byte; `Task_10ms` ghi khoảng cách tới lượt thấy `PedalLost` / `BodyLost` đổi 0 → 1; giữ 20 mẫu mỗi node trong `g_ecu1` (`pedalLostUs[20]`, `bodyLostUs[20]`, `g_ecu1` ở `0x200016D0`) | Chạy một phần | 20 mẫu PedalLost (mong đợi 100–110 ms), 20 mẫu BodyLost (500–510 ms) | Buổi 3 (mục 4), không nạp |
| E7 | Giả lập lỗi | Lõi | ISO 26262-6; AUTOSAR SWS COM | Bỏ qua khung sai; VCU về trạng thái an toàn; app báo không có dữ liệu, không treo | Theo mã: mục 2.1. Đạt trên bus: P-02 (ga `FF`), P-04 (số `07` ở nấc trống), V-08 (mất Pedal), V-09 (mất Body), B-04 (mất Pedal → tắt đèn phanh), B-08 (mất VehSpeed → không tự khoá). Chỉ có unit test: kiểm DLC trong `CanIf_RxIndication` (UT-CANIF-07), ga SNA và số SNA ở ECU1 (UT-VCU-11, 15) | Chạy một phần | Script python-can gửi 0x080 **DLC 4, SNA, ngoài dải** trên bus thật chưa chạy. G-02 (`null` khi mất ECU) và G-03 (chuỗi `"SNA"`) mới thấy trên mô phỏng, chưa ghi trên bus thật. TH5a, TH5b không có trong repo | Buổi 4 (mục 4) |
| E2 | Chức năng và chu kỳ từng tín hiệu | Kiểm chứng | Yêu cầu nội bộ (DBC 1.0 + bảng 3.0); ISO 26262-6; ASPICE SWE.6 | Đúng toàn bộ tín hiệu; chu kỳ lệch ≤ 10 % | Theo mã: mục 2.1. Đạt trên bus: V-01…V-03, V-05…V-07, V-10…V-12 (08/12), P-01, P-03, P-05, B-01, B-03, phần "phanh sáng" của B-04, G-01. **Chu kỳ**: 0x080 20,00 ms (min 19,99, max 20,06), 0x300 / 0x310 100,00 ms (08/12, 22:23–22:35); 0x100 / 0x110 / 0x400 chỉ có đếm 5 s (250 / 50 / 10) | Chạy một phần | V-04 chỉ unit test (Thắng quyết). P-04 "xoay nhanh P → R không có `07` xen giữa" chưa kiểm trên bus. B-02 khoảng cách tối thiểu 20 ms chỉ có test máy tính (UT-03). Thống kê chu kỳ min/max cho 0x100, 0x110, 0x400. Chưa có bảng so **từng tín hiệu** candump ↔ gói gateway. LED PE2 chưa lắp: V-06/V-07 kiểm bằng bit `ledWarn` | Buổi 5 (mục 4) |
| E5 | Độ trễ qua gateway | Kiểm chứng | **Yêu cầu nội bộ, phân bổ từ Q4 ĐACN** (cảnh báo ≤ 100 ms, chu kỳ ≤ 150 ms bus → màn hình) | Tín hiệu cảnh báo (`ALERT_SIGNALS`): **p95 ≤ 50 ms**. Tín hiệu chu kỳ: **p95 ≤ 100 ms**. (Thắng duyệt 09/12) | Chưa có trên bus thật. Hạ tầng Q9 có sẵn (`gateway.py --perf-log`, `analyze_perf.py`), mới chạy thử với client giả trên Linux | Chưa chạy | Script ghép candump + gói WebSocket trên Jetson (cùng đồng hồ); tách hai nhóm tín hiệu | Buổi 2 (mục 4), chạy cùng E4 |
| E8 | Task ECU1 không trễ hạn | Kiểm chứng | Liu & Layland 1973; OSEK OS 2.2.3 | Thời gian chạy lâu nhất ≪ 10 ms; tải CPU < 1 % | **Đọc lần đầu sau nạp, 09/12 16:06:19 → 16:06:30** (`00cf06b`, khoá điện ON, chưa READY, đứng yên): Δ`tim2Us` = 10 240 000 µs = Δloops × 10 ms (TIM2 đúng 1 MHz); `Task_10ms` lâu nhất **72 µs**, TB 69,1 µs; `CanRxIsr` lâu nhất **3 µs**, TB 1,5 µs; tải CPU **0,71 %**. Cách đo: TIM2 chạy tự do 1 MHz (thay DWT, xem mục 5), đo `Task_10ms` và `CanRxIsr` (lâu nhất, tổng, số lần, đơn vị µs) trong `g_ecu1`. Tải CPU = Δ(`task10SumUs` + `isrSumUs`) / Δ`tim2Us` giữa hai lần đọc. Unit test `tests/host/app_meas` 23/23 (gồm tràn 32 bit). Kiểm lệnh VFP: đường ISR 0 lệnh | Chạy một phần | Số đo khi đang lái + gạt công tắc (3 lần đọc cách 1 phút). Tải 0,71 % lúc đứng yên đã gần tiêu chí < 1 % | Buổi 3 (mục 4), không nạp |
| E9 | Khoá cửa, vòng lệnh, gateway chặn ID | Kiểm chứng | Bảng B (3.0, TH4); UNECE R155, ISO/SAE 21434 | Bảng B đúng mọi dòng; vòng lệnh < 500 ms; không khung ngoài 0x500–0x5FF lọt ra bus | Theo mã: mục 2.1. Đạt trên bus: B-06 (nút khoá), B-07 (tự khoá > 15 km/h, 08/12), B-09 (0x310 100 ms, echo 15 lúc khởi động), B-10 (LED khoá). B-05, G-04, G-05: unit test UT-BODY-05…11 (263/263) và mô phỏng (Q9d 52 lệnh, `test_client.py --raw` bị chặn) | Chạy một phần | Đã thấy trên bus 09/12 (buổi 1 lần 2, xem B-05): 2 lệnh Unlock lúc ~49 km/h → Rejected, ECU3 trả lời sau 5,6–6,8 ms. Còn: các dòng bảng B khác trên bus; vòng lệnh tính từ app (< 500 ms); chưa thử app xin gửi 0x080 trên bus thật | Buổi 6 (mục 4), **cần xác nhận gửi 0x500** |
| UT-01 | Đóng gói, bóc tách mọi tín hiệu 7 khung | Phát triển | ISO 26262-6; ASPICE SWE.4; cantools làm trọng tài | 100 % khớp | 09/12 (`3911cb6`): `tests/host/com` 35/35 + **`tests/host/com_allmsg`** mới: vector cantools 45.1.0 cho **cả 7 khung, 27/27 tín hiệu**, theo từng ECU với bảng `gen/` thật của ECU đó (min, max, SNA, 4 giá trị ngẫu nhiên seed cố định, giá trị biên từng bit). ECU1 21 ca gửi / 14 ca nhận (252 phép so), ECU2 7 / 0 (42), ECU3 14 / 21 (196): 0 lỗi | Đạt | Ghi chú: mở rộng dấu (tín hiệu có dấu) chỉ kiểm ở `tests/host/com` (MotorRpm âm), vì không ECU nào **nhận** tín hiệu có dấu; thử bỏ mở rộng dấu thì `com` báo 3 lỗi, `com_allmsg` không báo | — |
| UT-02 | Timeout của COM | Phát triển | ISO 26262-6; ASPICE SWE.4 | Báo mất đúng lượt thứ 10 | UT-COM-07: 90 ms chưa báo, 100 ms báo; UT-COM-06, 08 (35/35, chạy lại 09/12) | Đạt | — | — |
| UT-03 | Gửi chu kỳ, khi đổi, khoảng cách tối thiểu | Phát triển | ISO 26262-6; ASPICE SWE.4 | 0x100: 50 lần/1 s; 0x300 đổi liên tục ≤ 50 lần | 09/12 (`3911cb6`): **`tests/host/com_rate`**, chạy `Com_MainFunctionTx` 100 lượt 10 ms sau 100 lượt khởi động: 0x100 = **50**, 0x110 = 10, 0x400 = 2, 0x080 = 50; 0x300 đổi **mỗi lượt** = **50** (≤ 50, ≥ 49), 0x300 đứng yên = 10, 0x310 = 10. Thử bỏ khoảng cách tối thiểu thì 0x300 = 100, test báo lỗi. Trước đó: UT-COM-09, 11, 12 | Đạt | — | — |
| UT-04 | CanIf ánh xạ ID ↔ PDU | Phát triển | ISO 26262-6; ASPICE SWE.4 | ID lạ bị bỏ | UT-CANIF-01…07, 25/25 (chạy lại 09/12). Trên bus: `rxUnknownId` = 0 ở ECU1, ECU3 | Đạt | — | — |
| UT-05 | comgen | Phát triển | ISO 26262-6; ASPICE SWE.4 | Giống nhau; `--check` bắt được DBC chưa sinh lại | `tests/host/cfg_equiv`: bảng tay ECU2 và bảng sinh **giống hệt** (09/12). **`tests/host/comgen_check`** mới (09/12, `3911cb6`, 21/21): chép comgen + DBC + `gen/` vào thư mục tạm (DBC thật không bị đụng); DBC nguyên → rc 0; thêm message, dời bit, đổi chu kỳ, sửa comment, xoá một file `gen/` → rc 1. Cài `cantools` 45.1.0 cho Python 3.12 (cùng bản Jetson); sinh lại `golden_vectors.h` bằng 45.1.0 ra giống hệt bản 45.1.2 đã commit | Đạt | Ghi chú: `--check` so cả mã băm sha256 của DBC trong đầu file sinh, nên **chỉ sửa comment** cũng báo lệch (chặt hơn cần, an toàn) | — |
| UT-06 | Logic SWC: bảng A, bảng B, READY, mô hình xe | Phát triển | ISO 26262-6; ASPICE SWE.4 | Mọi dòng bảng A, B đúng; vùng trễ đúng | SwcVcu 363/363, SwcBody 263/263, SwcPedal 61/61 (chạy lại 09/12) | Đạt | — | — |
| IT-01 | COM + CanIf + driver trên F103, loopback | Phát triển | ISO 26262-6; ASPICE SWE.5 | Đọc lại đúng | `tests/target/ecu2_com_loopback`, 16/11 (nhánh `feat/com`): `g_isr` +505 / 10 s, `g_rx_match` +101, mismatch / torn / timeout = 0 | Đạt | Test đi qua `Com_SendSignal` / `Com_ReceiveSignal`, không qua `Rte_Write` / `Rte_Read` (RTE kiểm riêng bằng `tests/host/rte` 15/15) | — |
| IT-02 | Như IT-01 trên F407 Trampoline, ISR2 | Phát triển | ISO 26262-6; ASPICE SWE.5 | Đọc lại đúng; không bão ngắt | **Thắng chấp nhận kết quả bus thật thay loopback (09/12).** ECU1 chạy đủ COM + CanIf + Can + ISR2 trên bus 4 node, 08/12 (`f8c4682`): nhận đúng 0x080 / 0x300 (các chức năng E4 ở `ecu1_vcu/README.md`), gửi 0x100 / 0x110 / 0x400 đúng 20 / 100 / 500 ms. Trước đó: `f407_can_loopback` (23/10, driver), `bus2_f407_rx` (16/11, Can.c + ISR2). Ngắt: `isrEmpty` ≈ `rxFrames` (vào thừa 1 lần mỗi khung, có giới hạn, không phải bão; hạn chế đã biết, CLAUDE.md mục 3) | Đạt | — | — |
| BT-01 | Bus thật 2 board (Mốc 1) | Phát triển | ISO 11898-2 | Đã đạt | 31/10: F103 +102 khung có ACK, F407 +103, ESR 0; CANH–CANL 53,8 Ω (`tests/target/bus2_f103_tx/README.md`); **vi sai mức trội 2,31 V (Sổ tay, đo 31/10)**. Bus 4 node 08/12: 60 Ω | Đạt | — | — |
| BT-03 | Phục hồi bus-off (ABOM) | Phát triển | ISO 11898-1 | Tự quay lại bus; đếm số lần và thời gian phục hồi | **16/11**, bus 2 node: F103 `bus2_f103_tx` (bản `Can.c` có ABOM) + F407 `bus2_f407_rx`. **Cách gây lỗi hôm đó:** khi cả hai board đang chạy, rút riêng đầu dupont dây CAN RX (giữa PB8 và chân R của SN65HVD230) phía module F103, giữ ~3 s rồi cắm lại; không đụng nguồn, GND, CANH/CANL. Kết quả: **982/982** lần vào bus-off đều tự thoát, tổng 3412 ms bus-off (≈ thời gian rút dây), gửi lại +106 khung/10 s, F103 không reset (`tests/target/bus2_f103_tx/README.md`, pha 3). Thắng chấp nhận kết quả này (09/12) | Đạt | Ghi chú: cách rút dây khi đang chạy **không còn được dùng** (quy tắc chỉ cắm/rút khi tắt nguồn), không làm lại. Không làm firmware BTR sai (Thắng quyết 09/12) | — |

### 2.1. E2, E7, E9 theo mã chức năng

Mã P, B, G: `docs/bang-chuc-nang-3.0.md`. Mã V: `docs/ecu1-vcu-spec.md`. "Bus" = đã thấy trên bus thật; "Máy tính" = chỉ có unit test hoặc mô phỏng.

**E2 — chức năng và chu kỳ**

| Mã | Kết quả đã có | Mức | Còn thiếu |
|---|---|---|---|
| V-01…V-03, V-05…V-07, V-10…V-12 | Bus 4 node 08/12 (`eb1d725`, `f8c4682`), kể cả quyết định #9, #10; chi tiết `ecu1_vcu/README.md` | Bus | V-05: thống kê chu kỳ 0x100 / 0x400 (mới có đếm 5 s). V-06, V-07: LED PE2 chưa lắp, đọc bit `ledWarn` (bit 17 `status`) |
| V-04 | UT-VCU (pin, `LowBattWarn` 20 / 22 %) | Máy tính | Thắng quyết chỉ unit test (cần ~20 phút ga 100 %) |
| P-01 | 07/12: J7 OUT 1,39 V → `53` (tính ra 82,6 %), vặn từ giữa về đầu thấp giảm đều tới `00`, không lọt `FF`; 08/12: ga `00` → `C8`. Vùng chết dưới 3 %: SwcPedal 61/61 | Bus | — |
| P-03 | Phanh ECU2 → ECU3 sáng / tắt (07/12); chống dội 30 ms (≥ 20 ms) trong SwcPedal | Bus | — |
| P-04 | P/R/N/D = `00` … `03` (23/11, 07/12, 08/12) | Bus | "Xoay nhanh P → R không có `07` xen giữa" chưa kiểm được (đọc rời rạc qua SWD); làm bằng candump. Phần SNA thuộc E7 |
| P-05 | 0x080 chu kỳ 20,00 ms (min 19,99, max 20,06), 08/12 | Bus | — |
| B-01 | SW4 → `DoorFL`, SW3 → `TurnLeft` / `TurnRight`, SW5 → `Headlight` (08/12, log 0x300 byte 0–2); `DoorFR/RL/RR` luôn 0 đúng thiết kế | Bus | — |
| B-02 | 0x300 100,00 ms (min 99,99, max 100,00); có thêm khung theo sự kiện khi gạt (log 08/12). Khoảng cách tối thiểu 20 ms: UT-03 (`com_rate`). **Bus 09/12 (buổi 1 lần 2, gạt SW3/SW4/SW5 24 lần đổi dữ liệu trong 60 s): khoảng cách nhỏ nhất giữa hai khung 0x300 = 20,0 ms** | Bus + máy tính | — |
| B-03 | Xi-nhan nháy 92 lần/phút (≈ 1,53 Hz), 07/12 | Bus | — |
| B-04 (phần phanh sáng) | 07/12 mục 3 | Bus | Phần "mất Pedal → tắt" thuộc E7 |
| G-01 | Gateway giải mã đủ 7 message, gửi theo tên tín hiệu, 3 ECU `ok` (08/12) | Bus | Bảng so từng tín hiệu candump ↔ gói WebSocket |
| G-06 | candump bằng tay khi đo | Bus | Chưa tự chạy cùng gateway (ghi chú bảng 3.0) |

**E7 — giả lập lỗi**

| Mã | Kết quả đã có | Mức | Còn thiếu |
|---|---|---|---|
| P-02 | Rút dây OUT → byte 0 = `FF` ngay, cắm lại về đúng (23/11, 07/12) | Bus | — |
| P-04 (SNA) | Nấc trống → `07` (23/11); hai chân cùng lúc → SNA: SwcPedal | Bus + máy tính | — |
| V-02 | Số SNA hoặc mất Pedal → giữ số cũ: UT-VCU-15; mất Pedal trên bus giữ D (08/12) | Bus + máy tính | Gửi số SNA (7) và ngoài dải (4…6) trên bus |
| V-08 | Mất Pedal ở ~10 km/h → `PedalLost` 1, xe trôi chậm dần, ECU1 vẫn gửi đủ; có lại Pedal thì ga chỉ tác dụng sau khi về 0 (08/12). Ga SNA: UT-VCU-11 | Bus + máy tính | Gửi ga SNA và ngoài dải (201…254) trên bus |
| V-09 | Mất Body → `BodyLost` 1, `DoorWarnLevel` 3, buzzer im (08/12) | Bus | — |
| B-04 (mất Pedal) | Đang phanh, tháo +5 V ECU2 → đèn phanh tắt ngay, `brake` mã 2 (07/12) | Bus | — |
| B-08 | Không có VehSpeed → không tự khoá (23/11, 07/12, bus không có ECU1); UT-BODY | Bus + máy tính | — |
| CanIf DLC | Khung ngắn hơn DBC bị bỏ trong `CanIf_RxIndication`: UT-CANIF-07 (kế hoạch sửa 09/12) | Máy tính | Gửi 0x080 DLC 4 trên bus |
| G-02 | Kịch bản `mat_ecu` trên mô phỏng: tín hiệu `null`, `ecu.<tên>` = `"timeout"` | Máy tính | Ghi gói gateway khi mất ECU trên bus thật |
| G-03 | Mô phỏng: SNA gửi chuỗi `"SNA"`. Bus 08/12: 0x310 `LockSource` = 3 (SNA) suốt lúc chạy | Máy tính | Ghi gói gateway có `"SNA"` trên bus thật |

**E9 — khoá cửa, vòng lệnh, chặn ID**

| Mã | Kết quả đã có | Mức | Còn thiếu |
|---|---|---|---|
| B-05 | UT-BODY-05…11 (Rejected khi > 15 km/h, AlreadyInState, Done, bỏ LockReq 0/3, counter 15). **Bus 09/12 (log buổi 1 lần 2, lệnh từ app qua gateway, không phải script):** 16:15:01,56 và 16:15:02,94 hai khung 0x500 `LockReq` = Unlock, counter 1 / 2, lúc xe 49,9 / 48,1 km/h → 0x310 `LockCmdResult` = **Rejected**, echo 1 / 2, `LockState` giữ 1; 0x310 trả lời sau 6,8 / 5,6 ms (tính từ khung 0x500 trên bus) | Bus + máy tính | Lock / Unlock khi ≤ 15 km/h (Done, AlreadyInState) trên bus; vòng lệnh tính từ app |
| B-06 | Nút khoá: LockState 1 / 0, LockSource 2 (23/11, 07/12) | Bus | — |
| B-07 | Tự khoá khi VehicleSpeed vượt 15 km/h (08/12); vùng trễ 10 km/h: SwcBody | Bus + máy tính | Vượt 15 km/h lần hai (sau khi < 10 km/h) trên bus |
| B-09 | 0x310 100,00 ms (min 99,98, max 100,01); lúc khởi động `00 03 0F 03` (echo 15) (08/12) | Bus | Khung theo sự kiện sau lệnh 0x500 |
| B-10 | LED khoá xanh sáng = khoá (07/12, B6); LockState không bằng 2: SwcBody | Bus + máy tính | — |
| G-04 | `LockCmdCounter` = `cmd_seq % 15`; Q9d trên mô phỏng 52 lệnh | Máy tính | Vòng lệnh trên bus thật (< 500 ms) |
| G-05 | `gw_tx_allowed` (0x500–0x5FF) + chốt kiểm trước `bus.send`; `test_client.py --raw` xin 0x080 bị chặn trên mô phỏng | Máy tính | Thử xin 0x080 trên bus thật, candump không có khung đó |

## 3. Ba phép đo bổ sung

| Mã | Tên | Liên quan | Tiêu chí / so sánh | Kết quả đã có | Trạng thái | Việc cần làm trên board |
|---|---|---|---|---|---|---|
| M-01 | Tải bus thật | E3 | So với 3,6 % (theo chu kỳ) và 5,7 % (xấu nhất) tính ở GĐ 3 từ DBC 1.0 | 09/12 buổi 1: để yên **3,326 %**, lái + gạt **3,253 %** (cửa sổ 1 s max 3,315 %); 132 khung/s; chi tiết ở E3 | Đạt | — |
| M-02 | Thời gian chạy `Task_10ms` (TIM2 1 MHz) | E8 | Lâu nhất, trung bình; tải CPU | Đọc sau nạp 09/12 (đứng yên): lâu nhất 72 µs, TB 69,1 µs, tải 0,71 % (cùng số ở E8) | Chạy một phần | Buổi 3, cùng lần đọc E8 |
| M-03 | Trễ đầu-cuối ECU2 → app | E4, E5, Q9 ĐACN | Từ khung 0x080 trên bus tới lúc app nhận gói chứa giá trị mới | Chưa có. App có `PerfLog` (giờ nhận từng gói), gateway có `seq` và `t_gw_ms` trong gói | Chưa chạy | Buổi 7 (tuỳ chọn) |

## 4. Lịch các buổi trên board

Thứ tự theo ưu tiên test Lõi (Thắng duyệt 09/12): **E3 → E4 + E5 → E6 + E8 → E7 → E2 → E9**. Chiều 09/12 Thắng đổi lịch: **nạp bản đo trước tiên (buổi 0)** để mọi test bus đo trên cùng firmware `00cf06b`. Thời gian là phần Thắng phải có mặt. Mọi lần nạp đều cần Thắng xác nhận ở lượt ngay trước, mỗi board riêng. Script trên Jetson chỉ nghe bus (candump), trừ khi ghi rõ là **gửi khung**.

| Buổi | Test | Script (Claude Code viết) | Thắng thao tác | Thời gian | Nạp? | Cần xác nhận riêng |
|---|---|---|---|---|---|---|
| 0 | Nạp ECU1 | Đã có: `scripts/stlink.sh flash`, `tools/ecu1_snap.py --interval 10` | Xác nhận nạp; F407 lấy nguồn USB-A Jetson, ST-Link 3 dây | 5 phút | **Nạp ECU1 `00cf06b`: xong 09/12 16:06, đạt** (magic, err 0, loops 100/s, ESR 0, TIM2 1 MHz) | Nạp ECU1 (đã xác nhận) |
| 1 | E3, M-01 | `tools/busload.py`: đọc log candump, dựng lại khung (SOF, ID, DLC, data, CRC-15), đếm bit nhồi thật, cộng ACK/EOF/IFS → tải % theo từng ID; so với 3,6 % và với số bit xấu nhất theo Davis 2007 (135 bit cho khung 8 byte) | Bật đủ 4 node. Lần 1 (60 s): để yên. Lần 2 (60 s): READY, lái, gạt SW3/SW4/SW5 liên tục để có khung sự kiện 0x300 / 0x310. Giữ log để dùng lại cho E2 | 10 phút | Không | Không. **Xong 09/12 16:11–16:15, đạt** |
| 2 | E4, E5 | `tools/e4_ecu2_sim.py` trên Jetson, **gửi khung 0x080** thay ECU2: phanh + đứng yên → bước ga 0 → 100 % → chờ 0x100 có tốc độ > 0 → ga 0 + phanh tới khi về 0; lặp 1000 lần, khoảng nghỉ ngẫu nhiên để lệch pha với `Task_10ms`. `tools/e4_analyze.py`: trễ khung 0x080 mới → khung 0x100 đầu tiên có tốc độ > 0. E5: client WebSocket trên Jetson ghi `seq`, `t_gw_ms`, giá trị; ghép với candump (cùng đồng hồ) → trễ khung → gói đầu tiên có giá trị mới, tính p95 riêng nhóm `ALERT_SIGNALS` và nhóm chu kỳ | Tắt nguồn ECU2 (tháo +5 V J13, giữ GND + CAN). Khoá điện ON; script gửi phanh để Thắng bấm K1 vào READY; đóng hết cửa (tránh buzzer). Để có mẫu cảnh báo cho E5: gạt SW3/SW4 khoảng 50 lần trong lúc chạy | 25 phút | Không | **Jetson gửi 0x080** |
| 3 | E6, E8, M-02 | Đã có: mã đo trong `ecu1_vcu` (`00cf06b`, đã nạp ở buổi 0); `tools/ecu1_snap.py` đọc `g_ecu1` (`0x200016D0`, 0x110 byte), in 20 mẫu mỗi node (min / TB / max), tải CPU giữa hai lần đọc | E8: lái, gạt công tắc, đọc 3 lần cách 1 phút. E6: tắt/bật ECU2 20 lần (tháo +5 V J13, chờ ~3 s, cắm lại, chờ ~5 s), rồi ECU3 20 lần; đọc `g_ecu1` sau mỗi 20 lần | 40 phút | Không (bản đo giữ lại được; trả về `f8c4682` là thêm 1 lần nạp) | Không |
| 4 | E7 | `tools/e7_inject.py` trên Jetson, **gửi khung 0x080** thay ECU2, mỗi pha 10 s: hợp lệ → DLC 4 → ga SNA (0xFF) → ga ngoài dải (201…254) → số ngoài dải (4…6) và SNA (7) → hợp lệ. Ghi candump + `g_ecu1` mỗi pha + gói WebSocket (cho G-02, G-03) | Tắt nguồn ECU2. Khoá điện ON, READY, D. Nhìn app: ô ga / ô ECU2 báo không có dữ liệu, app không treo. Một lần tháo +5 V ECU3 để ghi gói `null` (G-02) | 20 phút | Không | **Jetson gửi 0x080** |
| 5 | E2 | `tools/period_check.py` (dùng lại log buổi 1): min / TB / max chu kỳ 6 khung định kỳ, đánh dấu lệch > 10 %; khoảng cách nhỏ nhất giữa hai khung 0x300. Script ghi gói WebSocket để so từng tín hiệu với candump | Chạy TH1–TH3 một lượt theo Sổ tay (khoá điện, READY, ga, phanh, số, cửa, xi-nhan, đèn); xoay nhanh P → R vài lần (P-04); khi cửa mở đọc bit `ledWarn` bằng `tools/ecu1_snap.py` (LED PE2 chưa lắp) | 20 phút | Không | Không |
| 6 | E9 | Client WebSocket gửi lock/unlock 50 lần (giống Q9d), ghi giờ gửi; candump 0x500 / 0x310 → vòng lệnh. Gửi lệnh thô xin ID 0x080 với dữ liệu dễ nhận (`DE AD BE EF…`) → candump không có khung đó, log gateway báo "CHẶN". Bảng B từng dòng theo TH4 | Lái > 15 km/h rồi bấm mở trên app (phải Rejected); < 15 km/h mở được; nhìn LED xanh ECU3 | 20 phút | Không | **Gửi lệnh khoá 0x500** |
| 7 (tuỳ chọn) | M-03 | Ghép 3 log: candump (giờ khung 0x080), gói gateway (`seq`, `t_gw_ms`), `PerfLog` của app (giờ nhận theo `seq`); hiệu chỉnh lệch đồng hồ điện thoại ↔ Jetson | Mở app (bản có log), vặn ga ~5 phút, lấy log bằng `adb pull` | 15 phút | Không | Không |

Tổng phần có mặt: ~2 giờ 15 phút cho buổi 1–6, không còn lần nạp nào (lần nạp duy nhất là ECU1 ở buổi 0, đã xong 09/12). Buổi 2 và 4 cùng cách đấu (ECU2 tắt, Jetson gửi 0x080): nếu làm cùng ngày thì đổi lại thứ tự buổi 3 ↔ 4 bớt được một lần tháo/cắm ECU2; Thắng chọn.

Đã xong, không cần board: E1, UT-01, UT-03, UT-05 (09/12). Bỏ khỏi lịch theo quyết định 09/12: IT-02 loopback F407, BT-03 firmware BTR sai.

## 5. Rủi ro và điểm cần chú ý

1. **E8, E6 — vì sao TIM2 thay DWT.** `DWT->CYCCNT` nằm trong vùng PPB (0xE0001004); thân ISR2 của Trampoline chạy không đặc quyền (CONTROL = 0x01, ghi `NVIC->ICPR` gây HardFault, 08/12), truy cập PPB từ đó gây BusFault. TIM2 nằm ở vùng ngoại vi như GPIO/CAN mà task và ISR2 đã truy cập được. Đã kiểm: TIM2 không dùng ở chỗ nào khác trong `ecu1_vcu` và OIL (nguồn ngắt duy nhất là CAN1_RX0; OS dùng SysTick). TIM2 cấu hình trong `main` (còn đặc quyền), PSC 83 → 1 MHz từ 84 MHz; tràn sau ~71,6 phút, phép trừ không dấu xử lý đúng (unit test). **Đã kiểm trên board 09/12 16:06**: `tim2Us` tăng 10 240 000 µs trong 1024 lượt `Task_10ms` (đúng 1 MHz), không BusFault / HardFault. Mỗi buổi vẫn đọc 2 lần cách 10 s; nếu `tim2Us` đứng yên hay bằng 0 thì dừng, báo lại, không tự sửa.
2. **Địa chỉ `g_ecu1` đổi** từ `0x20001600` (0x4C byte, `f8c4682`) sang `0x200016D0` (0x110 byte, bản đo). `tools/ecu1_snap.py` mặc định đọc địa chỉ mới (bản cũ: `--addr 0x20001600 --len 0x4C`); kiểm `magic` trước khi tin số đọc. Build lại thì lấy lại địa chỉ trong `ecu1_vcu/ecu1_vcu.map`.
3. **E6 — ý nghĩa mẫu.** Mẫu đo từ lúc ISR nhận khung cuối của node (giờ TIM2 trong `CanIf_RxIndication`, bọc bằng `--wrap` để BSW dùng chung không đổi) tới lượt `Task_10ms` đầu tiên thấy cờ mất bật. COM đếm timeout theo bước 10 ms của `Com_MainFunctionRx`, nên mong đợi mẫu nằm trong [timeout, timeout + 10 ms]; ngoài khoảng đó là kết quả cần báo, không chỉnh tiêu chí sau khi đo.
4. **E5 — nhóm chu kỳ.** Gateway gửi gói định kỳ mỗi 50 ms, chỉ gửi ngay khi tín hiệu trong `ALERT_SIGNALS` hoặc trạng thái ECU đổi. Tín hiệu chu kỳ (ga, tốc độ) vì vậy trễ 0…50 ms + xử lý; tiêu chí p95 ≤ 100 ms còn dư. Danh sách `ALERT_SIGNALS` (gateway.py): `DoorFL`, `DoorFR`, `DoorRL`, `DoorRR`, `TurnLeft`, `TurnRight`, `Headlight`, `LowBattWarn`, `LockState`, `LockCmdResult`, `LockCmdCounterEcho`, `IgnitionOn`, `ReadyState`, `PedalLost`, `BodyLost`, `DoorWarnLevel`.
5. **E4, E7 — Jetson gửi 0x080.** Script test gửi khung thay ECU2 khi ECU2 tắt. Không đổi `gateway.py` (gateway vẫn chỉ gửi 0x500–0x5FF). Cần Thắng đồng ý vì khung này điều khiển mô hình xe của ECU1.
6. **LED PE2 chưa lắp** (CLAUDE.md, 09/12). V-06, V-07 kiểm bằng bit `ledWarn` (bit 17 của `g_ecu1.status`, `tools/ecu1_snap.py` in sẵn) thay mắt nhìn; ghi rõ cách kiểm này trong báo cáo. Kiểm ở buổi 5.
7. **Nhánh nháp `tmp/e1-them-message`** (`dcb45f4`) chỉ ở máy, có DBC thêm 0x120. Không merge, không nạp bản build từ nhánh này. Xoá nhánh khi Thắng đã xem.
