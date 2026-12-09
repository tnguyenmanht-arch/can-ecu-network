/*
 * AppMeas.c — Đo thời gian cho test E6 / E8 trên ECU1. Mô tả: AppMeas.h.
 * Chỉ số nguyên (ISR gọi được: ISR không lưu ngữ cảnh FPU).
 */
#include "AppMeas.h"

uint32_t AppMeas_Elapsed(uint32_t startUs, uint32_t endUs)
{
    /* Phép trừ không dấu là phép trừ mod 2^32: start 0xFFFFFF00, end 0x00000100 -> 0x200 */
    return endUs - startUs;
}

void AppMeas_LossInit(AppMeas_LossType *m)
{
    uint32_t i;

    m->lastRxUs = 0U;
    m->rxSeen   = 0U;
    m->prevLost = 0U;
    m->count    = 0U;
    for (i = 0U; i < APP_MEAS_LOSS_SAMPLES; i++)
    {
        m->samplesUs[i] = 0U;
    }
}

void AppMeas_RunInit(AppMeas_RunType *r)
{
    r->maxUs = 0U;
    r->sumUs = 0U;
    r->count = 0U;
}

void AppMeas_LossOnRx(AppMeas_LossType *m, uint32_t nowUs)
{
    m->lastRxUs = nowUs;    /* ghi mốc TRƯỚC rồi mới bật rxSeen: task thấy rxSeen = 1 thì mốc đã đúng */
    m->rxSeen   = 1U;
}

void AppMeas_LossOnFlag(AppMeas_LossType *m, uint8_t lost, uint32_t nowUs)
{
    uint8_t isLost = (lost != 0U) ? 1U : 0U;

    if ((isLost == 1U) && (m->prevLost == 0U) && (m->rxSeen != 0U))
    {
        m->samplesUs[m->count % APP_MEAS_LOSS_SAMPLES] = AppMeas_Elapsed(m->lastRxUs, nowUs);
        m->count++;
    }
    m->prevLost = isLost;
}

void AppMeas_RunEnd(AppMeas_RunType *r, uint32_t startUs, uint32_t endUs)
{
    uint32_t dt = AppMeas_Elapsed(startUs, endUs);

    if (dt > r->maxUs)
    {
        r->maxUs = dt;
    }
    r->sumUs += dt;
    r->count++;
}
