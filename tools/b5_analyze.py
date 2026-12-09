"""Buổi 5 (E2: chức năng và chu kỳ từng tín hiệu). CHỈ ĐỌC log, chạy trên laptop.

  (a) Chu kỳ từng khung (candump): min / TB / max khoảng cách, so chu kỳ DBC, đánh dấu lệch > 10 %.
      Khung "chu kỳ + sự kiện" (0x300, 0x310): khoảng cách lớn nhất ≤ chu kỳ + 10 %, nhỏ nhất ≥ 20 ms (B-02).
  (b) P-04: chuỗi Gear trong 0x080 khi đổi số; có Gear = 7 (SNA) xen giữa hai số hợp lệ không.
  (c) G-01: mỗi gói WebSocket, mỗi tín hiệu: giá trị phải bằng giá trị của tín hiệu đó trên một khung
      nhận trong 250 ms trước lúc nhận gói (hoặc khung cuối trước cửa sổ đó). Đếm khớp / lệch.
  (d) V-06 / V-07 / V-12: mỗi lần DoorFL đổi (0x300) -> khung 0x110 đầu tiên có DoorWarnLevel đúng mức
      mong đợi (theo VehicleSpeed lúc đó); thời gian phản ứng ≤ 200 ms. Nếu có CSV của e6_watch.py:
      bit buzzer / ledWarn theo DoorWarnLevel (V-06: nhấp nháy cả 2; V-07: ledWarn 1, buzzer 0).
  (e) Dòng thời gian các thay đổi chính (khoá điện, READY, số, phanh, cửa, xi-nhan, đèn) để đối chiếu TH1–TH3.

  python tools/b5_analyze.py --candump tests/bus_logs/X_candump.log [--ws X_ws.log] [--ecu1 X_ecu1.csv]
"""
import argparse
import bisect
import csv
import datetime
import io
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from busload import load_log, read_text  # noqa: E402

REPO = Path(__file__).resolve().parents[1]
WIN_G01 = 0.25
EVENT_IDS = {0x300, 0x310}          # gửi theo chu kỳ + ngay khi đổi (B-02, B-09)
MIN_GAP_EVENT = 0.020


def hh(t):
    return datetime.datetime.fromtimestamp(t).strftime("%H:%M:%S.%f")[:-3]


def load_db():
    import cantools
    return cantools.database.load_file(str(REPO / "can" / "vehicle.dbc"))


def val(v):
    return v.name if hasattr(v, "name") and hasattr(v, "value") else v


def decode_all(db, frames):
    """[(t, id, {tín hiệu: giá trị})] cho các khung DBC giải mã được."""
    out = []
    for t, cid, ext, d, rtr in frames:
        try:
            m = db.get_message_by_frame_id(cid)
            out.append((t, cid, {k: val(v) for k, v in m.decode(d, decode_choices=True).items()}))
        except Exception:
            pass
    return out


# ---------------------------------------------------------------- (a) chu kỳ
def periods(db, frames):
    print("=== (a) Chu kỳ từng khung")
    ok_all = True
    by = {}
    for t, cid, ext, d, rtr in frames:
        by.setdefault(cid, []).append(t)
    for cid in sorted(by):
        try:
            m = db.get_message_by_frame_id(cid)
        except KeyError:
            continue
        cyc = m.cycle_time
        ts = by[cid]
        if len(ts) < 2:
            continue
        gaps = [(b - a) * 1000 for a, b in zip(ts, ts[1:])]
        line = "  %03X %-12s %5d khung  khoảng cách min %7.2f  TB %7.2f  max %8.2f ms" % (
            cid, m.name, len(ts), min(gaps), sum(gaps) / len(gaps), max(gaps))
        if not cyc:
            print(line + "  (theo sự kiện, không có chu kỳ)")
            continue
        if cid in EVENT_IDS:
            ok = max(gaps) <= cyc * 1.1 and min(gaps) >= MIN_GAP_EVENT * 1000 - 0.5
            verdict = "chu kỳ %d ms + sự kiện: max ≤ %.0f, min ≥ 20 ms -> %s" % (cyc, cyc * 1.1, "ĐẠT" if ok else "XEM LẠI")
        else:
            ok = cyc * 0.9 <= min(gaps) and max(gaps) <= cyc * 1.1
            verdict = "chu kỳ %d ms ±10 %% [%.0f, %.0f] -> %s" % (cyc, cyc * 0.9, cyc * 1.1, "ĐẠT" if ok else "XEM LẠI")
            if not ok:
                bad = sum(1 for g in gaps if not cyc * 0.9 <= g <= cyc * 1.1)
                verdict += " (%d / %d khoảng ngoài dải)" % (bad, len(gaps))
        ok_all &= ok
        print(line + "  | " + verdict)
    return ok_all


# ---------------------------------------------------------------- (b) P-04
def gear_check(dec):
    print("\n=== (b) P-04: chuỗi Gear (0x080) khi đổi số")
    seq = [(t, s["Gear"]) for t, cid, s in dec if cid == 0x080]
    runs = []
    for t, g in seq:
        if runs and runs[-1][0] == g:
            runs[-1][2] = t
            runs[-1][3] += 1
        else:
            runs.append([g, t, t, 1])
    sna_between = 0
    for i, (g, t0, t1, n) in enumerate(runs):
        mark = ""
        if g == "SNA":
            prev = runs[i - 1][0] if i > 0 else None
            nxt = runs[i + 1][0] if i + 1 < len(runs) else None
            if prev not in (None, "SNA") and nxt not in (None, "SNA"):
                sna_between += 1
                mark = "  <- SNA xen giữa %s và %s (%.0f ms)" % (prev, nxt, (t1 - t0) * 1000 + 20)
        print("  %s  %-3s  %4d khung%s" % (hh(t0), g, n, mark))
    print("  Đổi số: %d lần; SNA xen giữa hai số hợp lệ: %d" % (len(runs) - 1, sna_between))
    return sna_between


# ---------------------------------------------------------------- (c) G-01
def g01(db, dec, ws_path):
    print("\n=== (c) G-01: giá trị trong gói WebSocket so với khung trên bus (cửa sổ %d ms)" % (WIN_G01 * 1000))
    sigs = {s.name: s for m in db.messages for s in m.signals if "JETSON_GW" in s.receivers}
    hist = {n: [] for n in sigs}      # tên -> [(t, giá trị)]
    for t, cid, s in dec:
        for k, v in s.items():
            if k in hist:
                hist[k].append((t, v))
    pkts = []
    for ln in read_text(ws_path).splitlines():
        if ln.strip():
            t, txt = ln.split(" ", 1)
            pkts.append((float(t), json.loads(txt)))
    t_lo, t_hi = dec[0][0] + 1.0, dec[-1][0]
    pkts = [p for p in pkts if t_lo <= p[0] <= t_hi]
    total_bad = 0
    for name in sorted(sigs):
        h = hist[name]
        if not h:
            print("  %-20s không có khung trên bus" % name)
            continue
        ts = [t for t, _ in h]
        scale = sigs[name].scale
        n = bad = nulls = 0
        ex = None
        for tr, p in pkts:
            pv = p["signals"].get(name)
            if pv is None:
                nulls += 1
                continue
            j1 = bisect.bisect_right(ts, tr)
            j0 = max(0, bisect.bisect_left(ts, tr - WIN_G01) - 1)
            cand = [h[j][1] for j in range(j0, j1)]

            def eq(a, b):
                if isinstance(a, str) or isinstance(b, str):
                    return str(a) == str(b)
                return abs(float(a) - float(b)) <= abs(scale) / 2 + 1e-9
            n += 1
            if not any(eq(c, pv) for c in cand):
                bad += 1
                if ex is None:
                    ex = "%s gói %r, bus %r" % (hh(tr), pv, cand[-3:])
        distinct = len({str(v) for _, v in h})
        total_bad += bad
        print("  %-20s %5d gói so, lệch %d, null %d | %d giá trị khác nhau trên bus%s" % (
            name, n, bad, nulls, distinct, ("  VD lệch: " + ex) if ex else ""))
    print("  Tổng lệch: %d" % total_bad)
    return total_bad


# ---------------------------------------------------------------- (d) V-06 / V-07
def door_warn(dec, ecu1_csv):
    print("\n=== (d) V-06 / V-07 / V-12: cửa -> DoorWarnLevel (0x110), yêu cầu ≤ 200 ms")
    speed = [(t, s["VehicleSpeed"]) for t, cid, s in dec if cid == 0x100]
    st = [(t, s) for t, cid, s in dec if cid == 0x110]
    sts = [t for t, _ in st]
    spt = [t for t, _ in speed]
    door = None
    res = []
    for t, cid, s in dec:
        if cid != 0x300:
            continue
        d = s["DoorFL"]
        if door is not None and d != door:
            j = bisect.bisect_right(spt, t) - 1
            v = speed[j][1] if j >= 0 else None
            k = bisect.bisect_right(sts, t) - 1
            ign = st[k][1]["IgnitionOn"] if k >= 0 else None
            if d == 1:
                want = 2 if (v is not None and v > 3.0) else (1 if ign == 1 else 0)
            else:
                want = 0
            names = {0: "Off", 1: "Reminder", 2: "Warning", 3: "Unknown"}
            hit = next(((tt, ss) for tt, ss in st[k + 1:] if ss["DoorWarnLevel"] in (want, names.get(want))), None)
            lat = (hit[0] - t) * 1000 if hit else None
            res.append(lat)
            print("  %s DoorFL %d→%d, %5.2f km/h, IGN %s → mong đợi %s: %s" % (
                hh(t), door, d, v or 0, ign, names[want],
                ("sau %.0f ms %s" % (lat, "ĐẠT" if lat <= 200 else "QUÁ 200 ms")) if hit else "KHÔNG THẤY"))
        door = d
    if ecu1_csv and Path(ecu1_csv).exists():
        rows = list(csv.DictReader(io.StringIO(read_text(ecu1_csv))))
        cnt = {}
        for r in rows:
            if not r.get("status"):
                continue
            s = int(r["status"])
            key = (s >> 8 & 7, s >> 16 & 1, s >> 17 & 1)
            cnt[key] = cnt.get(key, 0) + 1
        print("  g_ecu1 (đọc ~1 s/lần): số lần đọc theo (DoorWarnLevel, buzzer, ledWarn):")
        for k in sorted(cnt):
            print("    DWL %d  buzzer %d  ledWarn %d : %d" % (k[0], k[1], k[2], cnt[k]))
        v06 = {(b, l) for (w, b, l) in cnt if w == 2}
        v07 = {(b, l) for (w, b, l) in cnt if w == 1}
        if v06:
            print("  V-06 (DWL 2): thấy buzzer %s, ledWarn %s -> %s" % (
                sorted({b for b, _ in v06}), sorted({l for _, l in v06}),
                "nhấp nháy (thấy cả 0 và 1)" if len({l for _, l in v06}) == 2 else "chưa thấy đủ 0 và 1"))
        if v07:
            print("  V-07 (DWL 1): buzzer %s, ledWarn %s -> %s" % (
                sorted({b for b, _ in v07}), sorted({l for _, l in v07}),
                "ĐẠT (ledWarn luôn 1, buzzer im)" if v07 == {(0, 1)} else "XEM LẠI"))
    return res


# ---------------------------------------------------------------- (e) dòng thời gian
TRACK = {0x080: ("Brake", "Gear"), 0x100: ("GearActual",), 0x110: ("IgnitionOn", "ReadyState", "DoorWarnLevel"),
         0x300: ("DoorFL", "TurnLeft", "TurnRight", "Headlight")}


def timeline(dec):
    print("\n=== (e) Dòng thời gian thay đổi")
    last = {}
    vmax = vmin = 0.0
    rpm_neg = 0
    for t, cid, s in dec:
        if cid == 0x100:
            vmax = max(vmax, s["VehicleSpeed"])
            rpm_neg += s["MotorRpm"] < 0
        for k in TRACK.get(cid, ()):
            if k in last and last[k] != s[k]:
                print("  %s  %-14s %s → %s" % (hh(t), k, last[k], s[k]))
            last[k] = s[k]
    print("  Tốc độ lớn nhất %.2f km/h; khung 0x100 có MotorRpm < 0 (lùi): %d" % (vmax, rpm_neg))


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--candump", required=True)
    ap.add_argument("--ws")
    ap.add_argument("--ecu1")
    ap.add_argument("--only-periods", action="store_true")
    a = ap.parse_args()
    db = load_db()
    frames, bad, errs = load_log(a.candump)
    print("candump %s: %d khung, %s → %s, khung lỗi %d" % (a.candump, len(frames), hh(frames[0][0]), hh(frames[-1][0]), errs))
    periods(db, frames)
    if a.only_periods:
        return
    dec = decode_all(db, frames)
    gear_check(dec)
    if a.ws:
        g01(db, dec, a.ws)
    door_warn(dec, a.ecu1)
    timeline(dec)


if __name__ == "__main__":
    main()
