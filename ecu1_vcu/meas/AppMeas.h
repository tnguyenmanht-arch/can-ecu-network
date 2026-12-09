/*
 * AppMeas.h — Đo thời gian cho test E6 (phát hiện mất ECU) và E8 (thời gian chạy task/ISR) trên ECU1.
 * Kế hoạch: docs/ket-qua-kiem-thu.md (Thắng duyệt 09/12/2026, quyết định 5).
 *
 * Module này C thuần: KHÔNG đọc thanh ghi. Mốc thời gian (uint32_t, đơn vị µs) do main.c đọc từ
 * TIM2->CNT (TIM2 chạy tự do 1 MHz, 32 bit, tràn sau ~71,6 phút) rồi truyền vào.
 * Nhờ vậy phần tính toán chạy được trên PC: tests/host/app_meas.
 *
 * Tràn 32 bit: hiệu "sau − trước" tính bằng phép trừ không dấu (mod 2^32) nên vẫn đúng khi bộ đếm
 * đã quay về 0 giữa hai mốc, miễn khoảng cách thật < 2^32 µs (~71,6 phút).
 */
#ifndef APP_MEAS_H
#define APP_MEAS_H

#include <stdint.h>

/* Số mẫu thời gian phát hiện lưu cho mỗi node (E6: 20 lần mỗi node) */
#define APP_MEAS_LOSS_SAMPLES  20U

/* Thời gian phát hiện mất một node (ECU2 qua 0x080, ECU3 qua 0x300) */
typedef struct
{
    volatile uint32_t lastRxUs;   /* mốc lúc nhận khung hợp lệ gần nhất (ISR ghi) */
    volatile uint8_t  rxSeen;     /* 1 = đã nhận ít nhất 1 khung từ lúc khởi động (ISR ghi) */
    uint8_t  prevLost;            /* cờ mất ở lượt Task_10ms trước */
    uint32_t count;               /* tổng số lần phát hiện đã ghi (có thể > 20) */
    uint32_t samplesUs[APP_MEAS_LOSS_SAMPLES]; /* mẫu thứ k ở ô k % 20: giữ 20 mẫu gần nhất */
} AppMeas_LossType;

/* Thời gian chạy của một đoạn code (task hoặc ISR) */
typedef struct
{
    uint32_t maxUs;    /* lâu nhất từ lúc khởi động */
    uint32_t sumUs;    /* cộng dồn (tràn sau ~71,6 phút chạy; đọc hai lần lấy hiệu để tính tải CPU) */
    uint32_t count;    /* số lần chạy */
} AppMeas_RunType;

/* Hiệu thời gian end − start (µs), đúng cả khi bộ đếm 32 bit tràn giữa hai mốc.
 * Ai gọi: mọi hàm dưới; main.c. Chạy ở: task hoặc ISR. Không float. */
uint32_t AppMeas_Elapsed(uint32_t startUs, uint32_t endUs);

/* Xoá về 0. Gọi trong main trước StartOS. */
void AppMeas_LossInit(AppMeas_LossType *m);
void AppMeas_RunInit(AppMeas_RunType *r);

/* Có khung hợp lệ của node: ghi mốc. Ai gọi: ISR (qua hàm bọc CanIf_RxIndication). */
void AppMeas_LossOnRx(AppMeas_LossType *m, uint32_t nowUs);

/* Mỗi lượt Task_10ms, sau SwcVcu_Step: lost = cờ PedalLost / BodyLost lượt này.
 * Sườn 0 -> 1 và đã từng nhận khung: ghi mẫu = nowUs − lastRxUs.
 * Mất ngay từ lúc khởi động (chưa nhận khung nào) thì KHÔNG ghi: không có "khung cuối" để đo. */
void AppMeas_LossOnFlag(AppMeas_LossType *m, uint8_t lost, uint32_t nowUs);

/* Kết thúc một lần chạy: cập nhật max, tổng, số lần. Ai gọi: cuối Task_10ms / cuối ISR. */
void AppMeas_RunEnd(AppMeas_RunType *r, uint32_t startUs, uint32_t endUs);

#endif /* APP_MEAS_H */
