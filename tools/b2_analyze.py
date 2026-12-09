"""Phân tích buổi 2: E4 (trễ ga -> VehicleSpeed) và E5 (trễ bus -> gói WebSocket). Chạy trên laptop.

E4. Mỗi bước ga = khung 0x080 đầu tiên có ga khác khung trước (lúc Brake = 0), mốc t = giờ candump của khung
    đó (khung Jetson tự gửi, candump thấy qua echo của driver = lúc khung đã ra bus xong).
    "0x100 phản ánh bước ga" = khung 0x100 đầu tiên sau t mà độ dốc tốc độ (hiệu hai khung 0x100 liên tiếp)
    lệch khỏi độ dốc ngay trước bước ít nhất NGUONG đơn vị 0,01 km/h, đúng chiều (ga tăng -> dốc tăng).
    Ga 0 <-> 60 % đổi gia tốc 1,8 m/s² = 6,5 đơn vị mỗi lượt 10 ms; sai số làm tròn ±1 -> NGUONG = 3.
    Trễ = giờ khung 0x100 đó - t. Không thấy trong 200 ms -> "không phát hiện" (báo riêng, không bỏ im lặng).
E5. Mỗi lần một tín hiệu gateway nhận (receiver JETSON_GW trong DBC) đổi giá trị trên bus, mốc t = giờ candump.
    Trễ = giờ client nhận gói đầu tiên chứa giá trị đó HOẶC giá trị mới hơn của tín hiệu ấy (gói "phản ánh"
    lần đổi). Hai nhóm (tiêu chí Thắng duyệt 09/12): ALERT_SIGNALS p95 ≤ 50 ms; còn lại (chu kỳ) p95 ≤ 100 ms.
    Giờ nhận gói do e5_ws_log.py ghi bằng time.time() trên Jetson, cùng đồng hồ với candump.

  python tools/b2_analyze.py --selftest
  python tools/b2_analyze.py tests/bus_logs/<tên>            # đọc <tên>_candump.log, _ws.log, _steps.csv (hoặc .gz)
"""
import argparse
import bisect
import json
import math
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from busload import load_log, read_text  # noqa: E402

REPO = Path(__file__).resolve().parents[1]
ID_PEDAL, ID_SPEED = 0x080, 0x100
NGUONG = 3                 # đơn vị 0,01 km/h
WIN_E4 = 0.200             # s
E4_BOUND_MS = 60.0         # cận trên ~60 ms (Davis 2007, kế hoạch GĐ 3)
E5_LIMIT_MS = {"cảnh báo": 50.0, "chu kỳ": 100.0}

# Chép từ gateway.py (repo can-hmi-android, simulator/gateway.py, bản đang chạy trên Jetson 09/12)
ALERT_SIGNALS = (
    "DoorFL", "DoorFR", "DoorRL", "DoorRR", "TurnLeft", "TurnRight", "Headlight", "LowBattWarn",
    "LockState", "LockCmdResult", "LockCmdCounterEcho",
    "IgnitionOn", "ReadyState", "PedalLost", "BodyLost", "DoorWarnLevel",
)


def pct(xs, p):
    """Phân vị kiểu nearest-rank (giá trị thật có trong mẫu)."""
    s = sorted(xs)
    return s[max(0, math.ceil(p / 100.0 * len(s)) - 1)]


def stats_line(ms):
    if not ms:
        return "0 mẫu"
    return "%d mẫu: min %.2f  p50 %.2f  p95 %.2f  max %.2f  TB %.2f ms" % (
        len(ms), min(ms), pct(ms, 50), pct(ms, 95), max(ms), sum(ms) / len(ms))


# ------------------------------------------------------------------ E4

def e4_steps(pedal):
    """pedal: [(t, ga thô, brake)] -> [(t, ga cũ, ga mới)] chỉ khi Brake = 0 ở cả hai khung."""
    out = []
    for (t0, a0, b0), (t1, a1, b1) in zip(pedal, pedal[1:]):
        if a1 != a0 and b0 == 0 and b1 == 0:
            out.append((t1, a0, a1))
    return out


def e4_latencies(steps, speed):
    """speed: [(t, tốc độ thô)]. Trả (danh sách trễ ms theo bước hoặc None, số bước bỏ vì thiếu dữ liệu)."""
    ts = [t for t, _ in speed]
    res = []
    for t, a_old, a_new in steps:
        k0 = bisect.bisect_left(ts, t) - 1          # khung 0x100 cuối cùng trước bước
        if k0 < 1:
            res.append(None)
            continue
        d_ref = speed[k0][1] - speed[k0 - 1][1]
        sign = 1 if a_new > a_old else -1
        lat = None
        for k in range(k0 + 1, len(speed)):
            if speed[k][0] - t > WIN_E4:
                break
            d = speed[k][1] - speed[k - 1][1]
            if sign * (d - d_ref) >= NGUONG:
                lat = (speed[k][0] - t) * 1000.0
                break
        res.append(lat)
    return res


def run_e4(frames, steps_csv):
    pedal = [(t, d[0], d[1] & 1) for t, cid, ext, d, rtr in frames if cid == ID_PEDAL and not ext]
    speed = [(t, d[0] | (d[1] << 8)) for t, cid, ext, d, rtr in frames if cid == ID_SPEED and not ext]
    steps = e4_steps(pedal)
    lats = e4_latencies(steps, speed)
    ok = [x for x in lats if x is not None]
    print("=== E4: trễ bước ga (0x080) -> khung 0x100 đầu tiên phản ánh")
    print("Bước ga thấy trên bus: %d (lên %d, xuống %d); phát hiện được %d; KHÔNG phát hiện trong %d ms: %d"
          % (len(steps), sum(1 for s in steps if s[2] > s[1]), sum(1 for s in steps if s[2] < s[1]),
             len(ok), WIN_E4 * 1000, len(lats) - len(ok)))
    print("Trễ: " + stats_line(ok))
    for name, sel in (("ga tăng", lambda s: s[2] > s[1]), ("ga giảm", lambda s: s[2] < s[1])):
        sub = [x for s, x in zip(steps, lats) if x is not None and sel(s)]
        print("  %s: %s" % (name, stats_line(sub)))
    if ok:
        print("So cận ~%.0f ms: %d mẫu vượt -> %s" % (E4_BOUND_MS, sum(1 for x in ok if x > E4_BOUND_MS),
              "ĐẠT" if max(ok) <= E4_BOUND_MS and len(ok) == len(lats) else "XEM LẠI"))
        hist = {}
        for x in ok:
            hist[int(x // 5)] = hist.get(int(x // 5), 0) + 1
        print("Phân bố (5 ms): " + "  ".join("%d–%d:%d" % (k * 5, k * 5 + 5, hist[k]) for k in sorted(hist)))
    # Đối chiếu giờ gửi trong CSV (time.time() trước send) với giờ echo trên candump
    if steps_csv and (Path(steps_csv).exists() or Path(steps_csv + ".gz").exists()):
        rows = [ln.split(",") for ln in read_text(steps_csv).splitlines()[1:] if ln.strip()]
        sends = [float(r[1]) for r in rows]
        tstep = [s[0] for s in steps]
        dly = []
        for ts_ in sends:
            j = bisect.bisect_left(tstep, ts_)
            if j < len(tstep) and tstep[j] - ts_ < 0.05:
                dly.append((tstep[j] - ts_) * 1000.0)
        print("CSV: %d bước gửi; khớp với bước trên bus %d; giờ gửi -> echo candump: %s"
              % (len(sends), len(dly), stats_line(dly)))
    return ok, lats


# ------------------------------------------------------------------ E5

def _eq(bus_v, pkt_v, scale):
    if isinstance(pkt_v, str) or isinstance(bus_v, str):
        return str(bus_v) == str(pkt_v)
    return abs(float(bus_v) - float(pkt_v)) <= abs(scale) / 2.0 + 1e-9


def run_e5(frames, ws_path):
    import cantools
    db = cantools.database.load_file(str(REPO / "can" / "vehicle.dbc"))
    sigs = {}          # tên -> (scale, message)
    for m in db.messages:
        for s in m.signals:
            if "JETSON_GW" in s.receivers:
                sigs[s.name] = (s.scale, m)

    # thay đổi trên bus
    changes = {n: [] for n in sigs}
    last = {}
    for t, cid, ext, d, rtr in frames:
        try:
            m = db.get_message_by_frame_id(cid)
        except KeyError:
            continue
        try:
            dec = m.decode(d, decode_choices=True)
        except Exception:
            continue
        for s in m.signals:
            if s.name not in sigs:
                continue
            v = dec[s.name]
            v = v.name if hasattr(v, "name") and hasattr(v, "value") else v
            if s.name in last and not _eq(last[s.name], v, s.scale):
                changes[s.name].append((t, v))
            last[s.name] = v

    # gói WebSocket
    pkts = []
    for ln in read_text(ws_path).splitlines():
        if not ln.strip():
            continue
        t, txt = ln.split(" ", 1)
        pkts.append((float(t), json.loads(txt)))
    if not pkts:
        sys.exit("Không có gói nào trong %s" % ws_path)
    t_first, t_last = pkts[0][0], pkts[-1][0]

    print("=== E5: trễ bus -> gói WebSocket (client trên Jetson)")
    gaps = [(b[0] - a[0]) * 1000 for a, b in zip(pkts, pkts[1:])]
    print("Gói: %d trong %.1f s; khoảng cách giữa hai gói: %s" % (len(pkts), t_last - t_first, stats_line(gaps)))
    groups = {"cảnh báo": [], "chu kỳ": []}
    for name in sorted(sigs):
        ch = [(t, v) for t, v in changes[name] if t_first <= t <= t_last - 1.0]
        if not ch:
            continue
        cts = [t for t, _ in changes[name]]
        # với mỗi gói: chỉ số lần đổi mới nhất mà gói đang phản ánh
        refl = []
        best = -1
        for tr, p in pkts:
            pv = p.get("signals", {}).get(name)
            j = bisect.bisect_right(cts, tr) - 1
            idx = -1
            if pv is not None:
                for jj in range(j, max(-1, j - 200), -1):
                    if _eq(changes[name][jj][1], pv, sigs[name][0]):
                        idx = jj
                        break
            best = max(best, idx)
            refl.append((tr, best))
        # Gói đầu tiên (giờ nhận ≥ t) phản ánh lần đổi i. Cả t và i tăng dần, `best` không giảm
        # -> một con trỏ chạy một chiều là đủ.
        lat, miss = [], 0
        p = 0
        for t, v in ch:
            i = bisect.bisect_left(cts, t)
            while p < len(refl) and (refl[p][0] < t or refl[p][1] < i):
                p += 1
            if p < len(refl):
                lat.append((refl[p][0] - t) * 1000.0)
            else:
                miss += 1
        grp = "cảnh báo" if name in ALERT_SIGNALS else "chu kỳ"
        groups[grp] += lat
        print("  %-20s %-8s %s%s" % (name, grp, stats_line(lat), ("; không thấy gói: %d" % miss) if miss else ""))
    res = {}
    for g, xs in groups.items():
        lim = E5_LIMIT_MS[g]
        verdict = ("ĐẠT" if xs and pct(xs, 95) <= lim else ("CHƯA CÓ MẪU" if not xs else "KHÔNG ĐẠT"))
        print("Nhóm %-8s: %s -> p95 ≤ %.0f ms: %s" % (g, stats_line(xs), lim, verdict))
        res[g] = xs
    return res


# ------------------------------------------------------------------ tự kiểm E4 bằng ECU1 giả

def _fake_ecu1(seed=1, n_steps=300):
    """Mô phỏng: Task 10 ms (pha ngẫu nhiên) đọc ga mới nhất đã nhận, tích phân mô hình SwcVcu,
    gửi 0x100 mỗi 2 lượt (+0,25 ms thời gian khung). Trả (pedal, speed, trễ thật ms theo bước)."""
    rnd = random.Random(seed)
    A_MAX, ROLL, AERO, DT = 3.0, 0.15, 0.0012, 0.01
    phase = rnd.uniform(0, 0.01)
    # khung 0x080: nhịp 20 ms, bước ga ở thời điểm ngẫu nhiên
    pedal, t, accel = [], 1.0, 0
    step_t = []
    t_next_step = 1.5
    for i in range(n_steps):
        while t + 0.02 < t_next_step:
            t += 0.02
            pedal.append((t, accel, 0))
        t = t_next_step
        accel = 120 if accel == 0 else 0
        pedal.append((t, accel, 0))
        step_t.append(t)
        t_next_step = t + rnd.uniform(0.2, 0.3)
    t_end = t + 0.5
    speed, v, k = [], 0.0, 0
    first_new = {}
    tt = phase
    used_step = -1
    while tt < t_end:
        j = bisect.bisect_right([p[0] for p in pedal], tt) - 1      # khung 0x080 mới nhất đã nhận
        g = pedal[j][1] * 0.5 if j >= 0 else 0.0
        a = A_MAX * g / 100.0 - AERO * v * v - (ROLL if v > 0 else 0.0)
        v = max(0.0, v + a * DT)
        si = bisect.bisect_right(step_t, tt) - 1                     # bước mới nhất mà lượt này đã thấy
        if si > used_step:
            used_step = si
            first_new.setdefault(si, None)
        if k % 2 == 0:
            t_tx = tt + 0.00025
            speed.append((t_tx, int(round(v * 3.6 * 100))))
            for s in list(first_new):
                if first_new[s] is None:
                    first_new[s] = t_tx
        k += 1
        tt += 0.01
    true_ms = [(first_new[i] - step_t[i]) * 1000.0 if first_new.get(i) else None for i in range(n_steps)]
    return pedal, speed, true_ms


def selftest():
    ok = True
    total = bad = 0
    for seed in range(1, 6):
        pedal, speed, true_ms = _fake_ecu1(seed)
        steps = e4_steps(pedal)
        got = e4_latencies(steps, speed)
        for a, b in zip(true_ms, got):
            total += 1
            if a is None or b is None or abs(a - b) > 1e-6:
                bad += 1
    print("%s  E4 phát hiện trên ECU1 giả: %d/%d bước đúng trễ thật" % ("ĐẠT" if bad == 0 else "LỖI", total - bad, total))
    ok &= bad == 0
    print("%s  phân vị: pct([1..100], 95) = 95" % ("ĐẠT" if pct(list(range(1, 101)), 95) == 95 else "LỖI"))
    ok &= pct(list(range(1, 101)), 95) == 95
    print("TỰ KIỂM: " + ("ĐẠT" if ok else "KHÔNG ĐẠT"))
    return ok


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("base", nargs="?", help="đường dẫn chung, không có _candump.log")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        sys.exit(0 if selftest() else 1)
    if not a.base:
        ap.error("thiếu đường dẫn")
    frames, bad, errs = load_log(a.base + "_candump.log")
    print("candump: %d khung, dòng không đọc được %d, khung lỗi %d" % (len(frames), bad, errs))
    run_e4(frames, a.base + "_steps.csv")
    print()
    ws = a.base + "_ws.log"
    if Path(ws).exists() or Path(ws + ".gz").exists():
        run_e5(frames, ws)


if __name__ == "__main__":
    main()
