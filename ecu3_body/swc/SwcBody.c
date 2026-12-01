/*
 * SwcBody.c — Logic SWC thân xe ECU3. Xem SwcBody.h.
 *
 * ===== Đầu vào công tắc =====
 * Chống dội cả vector 6 bit: nhận khi 3 lần đọc liên tiếp (30 ms) giống nhau (như ECU2).
 *
 * ===== BodyStatus (0x300) =====
 *   DoorFL    = 1 khi SW4 đóng (cửa mở). DoorFR/RL/RR = 0 (DBC: bản cứng chỉ có 1 công tắc cửa).
 *   TurnLeft/TurnRight = trạng thái cần gạt SW3 (DBC: "KHÔNG phải trạng thái đèn").
 *     Cả 2 chân cùng đóng (ON-OFF-ON không thể có, nghĩa là chập) -> báo 0/0, không nháy.
 *   Headlight = SW5: chân cos đóng -> 1, chân pha đóng -> 2, không chân nào -> 0, cả hai -> 3 (SNA).
 *
 * ===== LED =====
 *   Xi-nhan: nháy khi cần gạt bật, 1,5 Hz (330 ms sáng / 330 ms tắt ≈ 91 lần/phút), sáng NGAY khi gạt.
 *     Nguồn: UN ECE R48 mục 6.5.7 — tần số nháy 90 ± 30 lần/phút.
 *   Phanh: theo Pedal.Brake. Mất khung Pedal (quá 100 ms) -> TẮT (không biết trạng thái phanh).
 *   Khoá : sáng = đang khoá.
 *
 * ===== Khoá cửa trung tâm (docs/can-network-architecture.md, mục 3–4) =====
 * ECU3 quyết định cuối cùng, hướng an toàn = MỞ ĐƯỢC:
 *   1. Nút trên ECU3: mỗi lần bấm đảo khoá/mở, LUÔN được (kể cả khi chạy nhanh). Nguồn = 2.
 *   2. Lệnh app (0x500, theo sự kiện, không timeout): lệnh MỚI = LockCmdCounter hợp lệ (0–14) và
 *      khác echo hiện tại. Lặp lại cùng counter (Jetson gửi lại) không xử lý lần hai.
 *        LockReq 1 khoá : đang khoá -> AlreadyInState; chưa -> khoá, Done, nguồn = 0
 *        LockReq 2 mở   : VehicleSpeed hợp lệ và > 15 km/h -> Rejected (giữ nguyên);
 *                         đang mở -> AlreadyInState; còn lại -> mở, Done, nguồn = 0
 *        LockReq 0      : "không làm gì" -> Done, không đổi trạng thái
 *        LockReq SNA (3): Rejected
 *      Mọi lệnh mới đều cập nhật echo = counter (DBC: "kể cả lệnh bị từ chối").
 *   3. Tự khoá theo tốc độ: VehicleSpeed vượt lên trên 15 km/h (sườn lên) -> khoá MỘT lần, nguồn = 1.
 *      Chỉ được tự khoá lại sau khi tốc độ xuống dưới 10 km/h. Đang khoá sẵn thì không đổi gì.
 *   4. Mất VehSpeed (timeout) hoặc SNA: KHÔNG tự khoá, KHÔNG chặn mở; giữ nguyên trạng thái "đã tự khoá".
 *   LockSource chỉ đổi khi trạng thái khoá thật sự đổi; trước lần đổi đầu tiên = SNA (3).
 */
#include "SwcBody.h"

#define DEBOUNCE_N        3U
#define BLINK_HALF_MS     330U        /* nửa chu kỳ nháy */
#define SPEED_LOCK_RAW    1500        /* 15,00 km/h: > ngưỡng này thì tự khoá / chặn mở từ app */
#define SPEED_REARM_RAW   1000        /* 10,00 km/h: < ngưỡng này thì cho tự khoá lại */
#define CNT_MAX_VALID     14

static uint8_t  s_dbLast;
static uint8_t  s_dbCount;
static uint8_t  s_stable;        /* pinsLow sau chống dội */
static uint8_t  s_prevStable;    /* để bắt sườn bấm nút */
static uint16_t s_blinkMs;       /* thời gian kể từ lúc cần gạt bật (quay vòng theo chu kỳ nháy) */
static uint8_t  s_prevTurn;      /* hướng gạt chu kỳ trước: 0 tắt, 1 trái, 2 phải */
static uint8_t  s_lock;          /* BODY_LOCK_UNLOCKED / LOCKED */
static uint8_t  s_source;
static uint8_t  s_echo;
static uint8_t  s_result;
static uint8_t  s_autoArmed;     /* 1 = được phép tự khoá ở lần vượt 15 km/h tới */

/* Đổi trạng thái khoá. Chỉ ghi nguồn khi thật sự đổi. */
static void set_lock(uint8_t state, uint8_t source)
{
    if (s_lock != state)
    {
        s_lock   = state;
        s_source = source;
    }
}

static uint8_t speed_valid(const SwcBody_InType *in)
{
    return (in->speedSt == RTE_E_OK) ? 1U : 0U;
}

static void process_app_command(const SwcBody_InType *in)
{
    uint8_t cnt;

    if ((in->cntSt != RTE_E_OK) || (in->cnt < 0) || (in->cnt > CNT_MAX_VALID))
    {
        return;                                   /* chưa có lệnh nào, hoặc counter SNA */
    }
    cnt = (uint8_t)in->cnt;
    if (cnt == s_echo)
    {
        return;                                   /* đã xử lý lệnh này rồi */
    }

    if (in->reqSt != RTE_E_OK)
    {
        s_result = BODY_RES_REJECTED;             /* LockReq = SNA */
    }
    else if (in->req == (int32_t)BODY_REQ_LOCK)
    {
        if (s_lock == BODY_LOCK_LOCKED) { s_result = BODY_RES_ALREADY; }
        else { set_lock(BODY_LOCK_LOCKED, BODY_SRC_APP); s_result = BODY_RES_DONE; }
    }
    else if (in->req == (int32_t)BODY_REQ_UNLOCK)
    {
        if ((speed_valid(in) != 0U) && (in->speed > SPEED_LOCK_RAW))
        {
            s_result = BODY_RES_REJECTED;         /* chạy > 15 km/h: app không được mở */
        }
        else if (s_lock == BODY_LOCK_UNLOCKED) { s_result = BODY_RES_ALREADY; }
        else { set_lock(BODY_LOCK_UNLOCKED, BODY_SRC_APP); s_result = BODY_RES_DONE; }
    }
    else
    {
        s_result = BODY_RES_DONE;                 /* LockReq 0: không làm gì */
    }
    s_echo = cnt;
}

static void process_auto_lock(const SwcBody_InType *in)
{
    if (speed_valid(in) == 0U)
    {
        return;                                   /* mất tốc độ: không tự khoá, giữ nguyên cờ */
    }
    if (in->speed < SPEED_REARM_RAW)
    {
        s_autoArmed = 1U;
    }
    else if ((in->speed > SPEED_LOCK_RAW) && (s_autoArmed != 0U))
    {
        s_autoArmed = 0U;                         /* chỉ một lần cho mỗi lần vượt ngưỡng */
        set_lock(BODY_LOCK_LOCKED, BODY_SRC_AUTO);
    }
    else
    {
        /* 10..15 km/h: vùng trễ, giữ nguyên */
    }
}

void SwcBody_Init(void)
{
    s_dbLast = 0U; s_dbCount = 0U; s_stable = 0U; s_prevStable = 0U;
    s_blinkMs = 0U; s_prevTurn = 0U;
    s_lock = BODY_LOCK_UNLOCKED;
    s_source = BODY_SRC_SNA;
    s_echo = BODY_ECHO_SNA;
    s_result = BODY_RES_SNA;
    s_autoArmed = 1U;
}

void SwcBody_Step(const SwcBody_InType *in, SwcBody_OutType *out)
{
    uint8_t raw, a, b, turn, leds = 0U;

    if ((in == (const SwcBody_InType *)0) || (out == (SwcBody_OutType *)0))
    {
        return;
    }

    /* --- Chống dội --- */
    raw = (uint8_t)(in->pinsLow & 0x3FU);
    if ((s_dbCount > 0U) && (raw == s_dbLast))
    {
        if (s_dbCount < DEBOUNCE_N) { s_dbCount++; }
    }
    else
    {
        s_dbLast  = raw;
        s_dbCount = 1U;
    }
    if (s_dbCount >= DEBOUNCE_N) { s_stable = raw; }

    /* --- Khoá: lệnh app, tự khoá, nút (nút xét sau cùng: người bấm tay là ý định mới nhất) --- */
    process_app_command(in);
    process_auto_lock(in);
    if (((s_stable & BODY_IN_LOCKBTN) != 0U) && ((s_prevStable & BODY_IN_LOCKBTN) == 0U))
    {
        set_lock((s_lock == BODY_LOCK_LOCKED) ? BODY_LOCK_UNLOCKED : BODY_LOCK_LOCKED, BODY_SRC_BUTTON);
    }
    s_prevStable = s_stable;

    /* --- Xi-nhan --- */
    a = ((s_stable & BODY_IN_SW3_A) != 0U) ? 1U : 0U;
    b = ((s_stable & BODY_IN_SW3_B) != 0U) ? 1U : 0U;
    if ((a != 0U) && (b != 0U))      { turn = 0U; }                      /* chập: bỏ qua */
    else if (a != 0U)                { turn = (SWC_BODY_TURN_SWAP == 0U) ? 1U : 2U; }
    else if (b != 0U)                { turn = (SWC_BODY_TURN_SWAP == 0U) ? 2U : 1U; }
    else                             { turn = 0U; }

    if (turn != s_prevTurn) { s_blinkMs = 0U; }   /* bật/đổi hướng: bắt đầu bằng pha SÁNG */
    s_prevTurn = turn;
    if (turn != 0U)
    {
        if (s_blinkMs < BLINK_HALF_MS)
        {
            leds |= (turn == 1U) ? BODY_LED_TURN_L : BODY_LED_TURN_R;
        }
        s_blinkMs = (uint16_t)(s_blinkMs + SWC_BODY_PERIOD_MS);
        if (s_blinkMs >= (2U * BLINK_HALF_MS)) { s_blinkMs = 0U; }
    }
    out->turnLeft  = (turn == 1U) ? 1U : 0U;
    out->turnRight = (turn == 2U) ? 1U : 0U;

    /* --- Đèn pha --- */
    a = ((s_stable & BODY_IN_SW5_A) != 0U) ? 1U : 0U;
    b = ((s_stable & BODY_IN_SW5_B) != 0U) ? 1U : 0U;
    if ((a != 0U) && (b != 0U))      { out->headlight = BODY_HEAD_SNA; }
    else if (a != 0U)                { out->headlight = (SWC_BODY_HEAD_SWAP == 0U) ? BODY_HEAD_LOW : BODY_HEAD_HIGH; }
    else if (b != 0U)                { out->headlight = (SWC_BODY_HEAD_SWAP == 0U) ? BODY_HEAD_HIGH : BODY_HEAD_LOW; }
    else                             { out->headlight = BODY_HEAD_OFF; }

    /* --- Cửa, phanh, khoá --- */
    out->doorFL = ((s_stable & BODY_IN_DOOR) != 0U) ? 1U : 0U;
    if ((in->brakeSt == RTE_E_OK) && (in->brake != 0)) { leds |= BODY_LED_BRAKE; }
    if (s_lock == BODY_LOCK_LOCKED)                     { leds |= BODY_LED_LOCK; }

    out->leds       = leds;
    out->lockState  = s_lock;
    out->lockSource = s_source;
    out->echo       = s_echo;
    out->result     = s_result;
}
