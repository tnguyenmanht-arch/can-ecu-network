# Kế hoạch kiểm thử ĐAKS (GĐ 3, bước 3f)

Chép nguyên từ Sổ tay ĐAKS, tab "Lộ trình", bước 3f (cập nhật 31/10/2026). Claude app chép vào repo ngày 09/12/2026 để Claude Code đối chiếu kết quả; bản gốc vẫn là Sổ tay.

Mã E1–E9 trùng mục 7 đề cương; UT/IT/BT là test phát triển. Ba hạng:
- **Lõi**: trả lời 3 câu hỏi đồ án, đo nhiều mẫu, có biểu đồ và nguồn trích, mỗi cái một mục trong chương đánh giá.
- **Kiểm chứng**: đạt/không đạt, gom một bảng.
- **Phát triển**: chạy mỗi lần build, báo cáo một đoạn.

Test nào cũng chạy; chỉ hạng Lõi được phân tích sâu. Số điều khoản cụ thể của các chuẩn phải tự tra lại trước khi ghi vào báo cáo.

| Mã | Hạng | Kiểm gì | Cách làm | Đạt khi | Nguồn trích | GĐ | Mã chức năng phủ |
|---|---|---|---|---|---|---|---|
| E1 | Lõi | BSW dùng chung F103/F407, cấu hình sinh từ DBC (câu hỏi 1) | Cùng Com.c, CanIf.c, Can.c build cho cả hai chip; thêm một message mới vào DBC rồi chỉ chạy comgen; dựa trên UT-01, UT-04, UT-05, IT-01, IT-02 | Không sửa tay dòng nào trong COM, CanIf | AUTOSAR Layered Software Architecture; SWS COM | 5–7 | — |
| E3 | Lõi | Tải bus (câu hỏi 2) | candump 60 s trên Jetson, đếm khung và bit | So với 3,6 % tính từ DBC 1.0, giải thích độ lệch | ISO 11898-1 (cấu trúc khung); Davis và cộng sự, Real-Time Systems 2007 (số bit xấu nhất của một khung) | 8 | V-05, P-05, B-02, B-09 |
| E4 | Lõi | Độ trễ đạp ga → VehSpeed đổi (câu hỏi 2) | Mốc thời gian candump trên Jetson (một đồng hồ): khung 0x080 có giá trị mới → khung 0x100 đầu tiên phản ánh nó; 1000 mẫu | Không vượt cận trên tính từ chu kỳ (khoảng 60 ms) | Davis 2007 (cận trên thời gian đáp ứng) | 8 | V-01 |
| E6 | Lõi | Thời gian phát hiện mất ECU (câu hỏi 2, 3) | Tắt nguồn ECU2 hoặc ECU3, đo từ khung cuối cùng của node đó tới lúc cờ PedalLost/BodyLost trong 0x110 bật; 20 lần mỗi node | Trong khoảng [timeout, timeout + 10 ms] | AUTOSAR SWS COM (giám sát hạn nhận); OSEK COM 3.0.3 | 8 | V-08, V-09, V-12, B-08 |
| E7 | Lõi | Giả lập lỗi (câu hỏi 3) | Script python-can gửi 0x080 sai độ dài (DLC 4), giá trị SNA, giá trị ngoài dải; rút node khi đang chạy; theo TH5a, TH5b | Bỏ qua khung sai (CanIf_RxIndication kiểm DLC, *sửa 09/12: bản Sổ tay ghi Com_RxIndication; code kiểm ở CanIf, UT-CANIF-07*); VCU về trạng thái an toàn; app báo không có dữ liệu, không treo | ISO 26262-6 (kiểm thử có tiêm lỗi); AUTOSAR SWS COM (xử lý giá trị không hợp lệ) | 8 | V-02, V-08, V-09, P-02, P-04, B-04, B-08, G-02, G-03 |
| E2 | Kiểm chứng | Chức năng và chu kỳ từng tín hiệu | Đổi đầu vào vật lý theo TH1–TH3, so giá trị giải mã trên Jetson; candump đo chu kỳ 7 khung | Đúng toàn bộ tín hiệu; chu kỳ lệch ≤ 10 % | Yêu cầu nội bộ: DBC 1.0 + bảng chức năng 3.0. Phương pháp: test dựa trên yêu cầu (ISO 26262-6; ASPICE SWE.6) | 6–8 | V-01…V-07, V-10…V-12, V-15, P-01…P-05, B-01…B-04, G-01 |
| E5 | Kiểm chứng | Độ trễ qua gateway | Jetson ghi lúc nhận khung và lúc gửi gói JSON tương ứng | ≤ 50 ms (đề xuất, để ĐACN đạt Q4 từ bus tới màn hình) | Yêu cầu nội bộ: Q4 trong đề xuất ĐACN (bản 5/10/2026) | 8 | G-01, G-02 |
| E8 | Kiểm chứng | Task ECU1 không trễ hạn | DWT đo thời gian chạy lâu nhất của Task_10ms và ISR2; đọc RAM qua SWD | Thời gian chạy lâu nhất ≪ 10 ms; tải CPU dưới 1 % | Liu & Layland 1973 (gán ưu tiên theo chu kỳ, cận tải CPU); OSEK OS 2.2.3 | 7 | — |
| E9 | Kiểm chứng | Khoá cửa, vòng lệnh, gateway chặn ID | Theo TH4; Jetson ghi lúc gửi 0x500 và lúc thấy echo; app yêu cầu gửi ID 0x080 | Bảng B đúng mọi dòng; vòng lệnh < 500 ms; không khung ngoài 0x500–0x5FF lọt ra bus | Yêu cầu nội bộ: bảng B (3.0, TH4). Lọc ID ở gateway: UNECE R155, ISO/SAE 21434 (bối cảnh an ninh mạng xe) | 8 | B-05…B-10, G-04, G-05 |
| UT-01 | Phát triển | Đóng gói, bóc tách mọi tín hiệu 7 khung | cantools làm trọng tài: đóng gói → Com.c bóc tách và ngược lại; min, max, SNA, số âm MotorRpm | 100 % khớp | ISO 26262-6 (kiểm chứng đơn vị phần mềm); ASPICE SWE.4; cantools làm trọng tài (test oracle) | 5 | — |
| UT-02 | Phát triển | Timeout của COM | Gọi Com_MainFunctionRx mỗi 10 ms giả lập, không có khung | Pedal báo mất đúng lượt thứ 10, không sớm hơn | ISO 26262-6; ASPICE SWE.4 | 5 | — |
| UT-03 | Phát triển | Gửi theo chu kỳ, khi đổi, khoảng cách tối thiểu | Đếm lời gọi CanIf_Transmit (hàm giả) trong 1 s | 0x100: 50 lần; 0x300 đổi liên tục vẫn ≤ 50 lần | ISO 26262-6; ASPICE SWE.4 | 5 | — |
| UT-04 | Phát triển | CanIf ánh xạ ID ↔ PDU | ID đúng và ID lạ | ID lạ bị bỏ | ISO 26262-6; ASPICE SWE.4 | 5 | — |
| UT-05 | Phát triển | comgen | So bảng viết tay của ECU2 với bản sinh; chạy --check | Giống nhau; --check bắt được DBC chưa sinh lại | ISO 26262-6; ASPICE SWE.4 | 5 | — |
| UT-06 | Phát triển | Logic SWC: bảng A, bảng B, READY, mô hình xe | SWC chạy trên PC với RTE giả | Mọi dòng bảng A, B đúng; vùng trễ đúng | ISO 26262-6; ASPICE SWE.4 | 6–7 | — |
| IT-01 | Phát triển | COM + CanIf + driver trên F103, loopback | Rte_Write → loopback → Rte_Read | Đọc lại đúng | ISO 26262-6 (tích hợp phần mềm); ASPICE SWE.5 | 5 | — |
| IT-02 | Phát triển | Như IT-01 trên F407 Trampoline, ISR2 | Như IT-01 | Như IT-01; không bão ngắt | ISO 26262-6 (tích hợp phần mềm); ASPICE SWE.5 | 7 | — |
| BT-01 | Phát triển | Bus thật 2 board (Mốc 1) | F103 gửi, F407 nhận ISR2 | ĐÃ ĐẠT 31/10 | ISO 11898-2 (lớp vật lý: trở đầu cuối, điện áp vi sai mức trội; đã đo 53,8 Ω và 2,31 V) | 2 | — |
| BT-03 | Phát triển | Phục hồi bus-off (ABOM) | Gây bus-off cho đúng một node: tháo dây RX của node đó, hoặc nạp node đó với bit timing sai; các node khác vẫn chạy | Node tự quay lại bus sau khi gỡ lỗi; đếm số lần và thời gian phục hồi | ISO 11898-1 (TEC/REC, bus-off) | 5–6 | — |

Tổng: 19 test (E1–E9, UT-01…06, IT-01…02, BT-01, BT-03).
