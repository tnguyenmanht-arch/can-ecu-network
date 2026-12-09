/*
 * test_app_meas.c — Unit test module đo thời gian AppMeas (ECU1, test E6 / E8) trên PC.
 * Trọng tâm: hiệu thời gian khi bộ đếm TIM2 32 bit tràn, và chỉ ghi mẫu ở sườn 0 -> 1 của cờ mất.
 * Giá trị mong đợi tính tay ở comment từng ca, KHÔNG gọi lại AppMeas_Elapsed để tính.
 * Chạy: make -C tests/host/app_meas run
 */
#include <stdio.h>
#include <stdint.h>
#include "AppMeas.h"

static int g_fail = 0;
static int g_check = 0;
#define CHECK(cond) do { g_check++; if (!(cond)) { g_fail++; \
    printf("  LOI %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* UT-MEAS-01: hiệu thời gian, có tràn 32 bit */
static void test_elapsed(void)
{
    CHECK(AppMeas_Elapsed(100U, 350U) == 250U);
    CHECK(AppMeas_Elapsed(5U, 5U) == 0U);
    CHECK(AppMeas_Elapsed(0xFFFFFF00U, 0x00000100U) == 0x200U);       /* 0x100 trước tràn + 0x100 sau */
    CHECK(AppMeas_Elapsed(0xFFFFFFFFU, 0x00000000U) == 1U);
    CHECK(AppMeas_Elapsed(0x00000000U, 0xFFFFFFFFU) == 0xFFFFFFFFU);  /* khoảng dài nhất đo được */
}

/* UT-MEAS-02: mất ngay từ lúc khởi động (chưa có khung nào) -> không ghi mẫu */
static void test_lost_at_startup(void)
{
    AppMeas_LossType m;
    AppMeas_LossInit(&m);
    AppMeas_LossOnFlag(&m, 1U, 1000U);
    AppMeas_LossOnFlag(&m, 1U, 11000U);
    CHECK(m.count == 0U);
    /* Khung đầu tới, hết mất, rồi mất lại: lần này mới ghi */
    AppMeas_LossOnRx(&m, 20000U);
    AppMeas_LossOnFlag(&m, 0U, 21000U);
    AppMeas_LossOnFlag(&m, 1U, 125000U);
    CHECK(m.count == 1U);
    CHECK(m.samplesUs[0] == 105000U);    /* 125000 − 20000 */
}

/* UT-MEAS-03: cờ mất giữ 1 nhiều lượt -> chỉ 1 mẫu; mất số khác 0/1 vẫn tính là mất */
static void test_one_sample_per_edge(void)
{
    AppMeas_LossType m;
    AppMeas_LossInit(&m);
    AppMeas_LossOnRx(&m, 0U);
    AppMeas_LossOnFlag(&m, 0U, 10000U);
    AppMeas_LossOnFlag(&m, 2U, 104000U);  /* 2 != 0 -> mất */
    AppMeas_LossOnFlag(&m, 1U, 114000U);
    AppMeas_LossOnFlag(&m, 1U, 124000U);
    CHECK(m.count == 1U);
    CHECK(m.samplesUs[0] == 104000U);
}

/* UT-MEAS-04: phục hồi rồi mất lại -> mẫu thứ hai đo từ khung CUỐI (không phải khung đầu) */
static void test_recover_and_lose_again(void)
{
    AppMeas_LossType m;
    AppMeas_LossInit(&m);
    AppMeas_LossOnRx(&m, 1000U);
    AppMeas_LossOnFlag(&m, 0U, 2000U);
    AppMeas_LossOnFlag(&m, 1U, 102000U);      /* mẫu 1: 101000 */
    AppMeas_LossOnRx(&m, 200000U);            /* node có lại */
    AppMeas_LossOnFlag(&m, 0U, 202000U);
    AppMeas_LossOnRx(&m, 220000U);
    AppMeas_LossOnRx(&m, 240000U);            /* khung cuối */
    AppMeas_LossOnFlag(&m, 0U, 242000U);
    AppMeas_LossOnFlag(&m, 1U, 343000U);      /* mẫu 2: 343000 − 240000 = 103000 */
    CHECK(m.count == 2U);
    CHECK(m.samplesUs[0] == 101000U);
    CHECK(m.samplesUs[1] == 103000U);
}

/* UT-MEAS-05: khung cuối ngay trước khi TIM2 tràn, phát hiện sau khi tràn.
 * lastRx = 0xFFFFC000 (còn 16384 µs nữa thì tràn); phát hiện sau 100000 µs
 * -> now = 100000 − 16384 = 83616 = 0x000146A0. Mẫu phải là 100000, không phải số khổng lồ. */
static void test_sample_across_wrap(void)
{
    AppMeas_LossType m;
    AppMeas_LossInit(&m);
    AppMeas_LossOnRx(&m, 0xFFFFC000U);
    AppMeas_LossOnFlag(&m, 0U, 0xFFFFE000U);
    AppMeas_LossOnFlag(&m, 1U, 0x000146A0U);
    CHECK(m.count == 1U);
    CHECK(m.samplesUs[0] == 100000U);
}

/* UT-MEAS-06: 25 lần mất -> count 25, giữ 20 mẫu gần nhất (mẫu k ở ô k % 20) */
static void test_ring_buffer(void)
{
    AppMeas_LossType m;
    uint32_t k;
    uint32_t t = 0U;
    AppMeas_LossInit(&m);
    for (k = 0U; k < 25U; k++)
    {
        AppMeas_LossOnRx(&m, t);
        AppMeas_LossOnFlag(&m, 0U, t + 10U);
        AppMeas_LossOnFlag(&m, 1U, t + 100000U + k);   /* mẫu k = 100000 + k */
        t += 1000000U;
    }
    CHECK(m.count == 25U);
    CHECK(m.samplesUs[0] == 100020U);    /* ô 0: mẫu 20 đè mẫu 0 */
    CHECK(m.samplesUs[4] == 100024U);    /* ô 4: mẫu 24 */
    CHECK(m.samplesUs[5] == 100005U);    /* ô 5: mẫu 5 chưa bị đè */
    CHECK(m.samplesUs[19] == 100019U);
}

/* UT-MEAS-07: thời gian chạy: max, tổng, số lần; một lần chạy cắt ngang lúc tràn */
static void test_run(void)
{
    AppMeas_RunType r;
    AppMeas_RunInit(&r);
    AppMeas_RunEnd(&r, 1000U, 1035U);                 /* 35 */
    AppMeas_RunEnd(&r, 0xFFFFFFF0U, 0x00000020U);     /* 0x10 + 0x20 = 48 */
    AppMeas_RunEnd(&r, 5000U, 5012U);                 /* 12 */
    CHECK(r.maxUs == 48U);
    CHECK(r.sumUs == 95U);                            /* 35 + 48 + 12 */
    CHECK(r.count == 3U);
}

int main(void)
{
    printf("Unit test AppMeas (do thoi gian E6 / E8, ECU1)\n");
    test_elapsed();
    test_lost_at_startup();
    test_one_sample_per_edge();
    test_recover_and_lose_again();
    test_sample_across_wrap();
    test_ring_buffer();
    test_run();
    printf("7 nhom test\n");
    printf("TONG: %d kiem tra, %d loi\n", g_check, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
