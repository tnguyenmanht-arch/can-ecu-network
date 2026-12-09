"""Phân tích buổi 4 (E7, tiêm lỗi 0x080): mỗi pha xem ECU1 và gateway phản ứng thế nào. Chạy trên laptop.

Đọc <tên>_phases.csv (giờ bắt đầu từng pha), <tên>_candump.log(.gz), <tên>_ws.log(.gz).
Mỗi pha, bỏ 0,3 s đầu (chờ ECU1 phản ứng: timeout Pedal 100 ms + chu kỳ 0x110 100 ms) rồi xem:
  ECU1 (candump): PedalLost (0x110), GearActual (0x100), độ dốc VehicleSpeed (km/h/s: > 0 = ga có tác dụng)
  gateway (gói WS): AccelPedal_pct, Gear, trạng thái ecu.ECU2_Pedal
và so với mong đợi của pha.

  python tools/b4_analyze.py tests/bus_logs/20261209_b4
"""
import csv
import datetime
import io
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from busload import load_log, read_text  # noqa: E402

SKIP = 0.3
GEAR = {0: "P", 1: "R", 2: "N", 3: "D"}


def hh(t):
    return datetime.datetime.fromtimestamp(t).strftime("%H:%M:%S.%f")[:-3]


def slope(pts):
    """Độ dốc bình phương tối thiểu, km/h/s."""
    if len(pts) < 2:
        return None
    n = len(pts)
    mt = sum(t for t, _ in pts) / n
    mv = sum(v for _, v in pts) / n
    den = sum((t - mt) ** 2 for t, _ in pts)
    return sum((t - mt) * (v - mv) for t, v in pts) / den if den else None


def expect_ok(name, lost, gears, sl, ws_acc, ws_gear, ws_ecu2):
    """Trả (đạt?, lý do) theo tên pha."""
    if name == "hop_le_ga0":
        return True, "nạp lại ga"
    if name == "hop_le_ga30":
        return (lost == {0} and sl is not None and sl > 0.5), "ga có tác dụng (dốc > 0)"
    if name == "hop_le_ga30_chua_ve0":
        return (lost == {0} and sl is not None and sl < 0), "ga KHÔNG tác dụng (chưa về 0): dốc < 0"
    if name == "dlc4":
        return (lost == {1} and sl is not None and sl < 0 and "timeout" in ws_ecu2), \
            "PedalLost 1, xe trôi, gateway ECU2 timeout"
    if name == "ga_sna_255":
        return (lost == {0} and sl is not None and sl < 0 and ws_acc == {"SNA"}), \
            "PedalLost 0, ga = 0 (dốc < 0), gateway AccelPedal_pct \"SNA\""
    if name == "ga_ngoai_dai_220":
        return (lost == {0} and sl is not None and sl < 0), "PedalLost 0, ga = 0 (dốc < 0)"
    if name == "so_sna_7":
        return (gears == {"D"} and sl is not None and sl > 0 and ws_gear == {"SNA"}), \
            "GearActual giữ D, ga vẫn tác dụng, gateway Gear \"SNA\""
    if name == "so_ngoai_dai_5":
        return (gears == {"D"} and sl is not None and sl > 0), "GearActual giữ D, ga vẫn tác dụng"
    return True, ""


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    base = sys.argv[1]
    phases = list(csv.DictReader(io.StringIO(read_text(base + "_phases.csv"))))
    frames, bad, errs = load_log(base + "_candump.log")
    pkts = []
    ws = Path(base + "_ws.log")
    if ws.exists() or Path(str(ws) + ".gz").exists():
        for ln in read_text(ws).splitlines():
            if ln.strip():
                t, txt = ln.split(" ", 1)
                pkts.append((float(t), json.loads(txt)))
    print("candump %d khung (lỗi %d), %d gói WS, %d pha" % (len(frames), errs, len(pkts), len(phases)))

    starts = [float(p["t_start"]) for p in phases]
    n_ok = 0
    for k, p in enumerate(phases):
        t0 = starts[k]
        t1 = starts[k + 1] if k + 1 < len(phases) else t0 + float(p["seconds"])
        a, b = t0 + SKIP, t1
        sent = [(c, len(d)) for t, c, e, d, r in frames if c == 0x080 and t0 <= t < t1]
        lost = {(d[0] >> 2) & 1 for t, c, e, d, r in frames if c == 0x110 and a <= t < b}
        sp = [(t, (d[0] | d[1] << 8) / 100.0) for t, c, e, d, r in frames if c == 0x100 and a <= t < b]
        gears = {GEAR.get(d[4] & 7, str(d[4] & 7)) for t, c, e, d, r in frames if c == 0x100 and a <= t < b}
        sl = slope(sp)
        # lần đầu PedalLost đổi so với trước pha (đo phản ứng)
        before = [(d[0] >> 2) & 1 for t, c, e, d, r in frames if c == 0x110 and t < t0]
        flip = next((t for t, c, e, d, r in frames if c == 0x110 and t >= t0 and before and ((d[0] >> 2) & 1) != before[-1]), None)
        wsp = [q for t, q in pkts if a <= t < b]
        ws_acc = {json.dumps(q["signals"].get("AccelPedal_pct")).strip('"') for q in wsp}
        ws_gear = {json.dumps(q["signals"].get("Gear")).strip('"') for q in wsp}
        ws_ecu2 = {q.get("ecu", {}).get("ECU2_Pedal") for q in wsp}
        ok, why = expect_ok(p["name"], lost, gears, sl, ws_acc, ws_gear, ws_ecu2)
        n_ok += ok
        print("\n[%2s] %s  %-22s ga %s số %s DLC %s, %.1f s, %d khung 0x080 (DLC %s)" % (
            p["phase"], hh(t0), p["name"], p["accel_raw"], p["gear"], p["dlc"], t1 - t0, len(sent),
            ",".join(sorted({str(x[1]) for x in sent}))))
        print("     ECU1: PedalLost %s%s | GearActual %s | tốc độ %.2f → %.2f km/h, dốc %s km/h/s" % (
            sorted(lost), (" (đổi sau %.0f ms)" % ((flip - t0) * 1000)) if flip and flip < t1 else "",
            sorted(gears), sp[0][1] if sp else float("nan"), sp[-1][1] if sp else float("nan"),
            "%.2f" % sl if sl is not None else "?"))
        print("     gateway: AccelPedal_pct %s | Gear %s | ECU2 %s" % (sorted(ws_acc), sorted(ws_gear), sorted(x for x in ws_ecu2 if x)))
        print("     mong đợi: %s -> %s" % (why, "ĐẠT" if ok else "KHÔNG ĐẠT"))
    print("\nTổng: %d/%d pha đạt mong đợi" % (n_ok, len(phases)))


if __name__ == "__main__":
    main()
