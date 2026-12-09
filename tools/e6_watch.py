"""Buổi 3 (E6 + E8): đọc g_ecu1 liên tục qua ST-Link HOTPLUG (CHỈ ĐỌC), ghi từng lần mất ECU.

Mỗi ~1 s đọc g_ecu1 (bản đo 00cf06b, 0x200016D0). Khi pedalLostCount / bodyLostCount tăng: in mẫu mới
(ms, từ khung cuối tới lượt Task_10ms thấy cờ mất) và kiểm tiêu chí [timeout, timeout + 10 ms].
Một lần đọc mà bộ đếm tăng > 1 -> có lần mất ngoài ý muốn (tiếp xúc chập chờn) -> đánh dấu "CHẬP".
Bộ đệm trong ECU1 chỉ giữ 20 mẫu gần nhất mỗi node; script này ghi lại mọi mẫu nên không mất mẫu nào
khi quá 20 (miễn mỗi lần mất cách nhau > 1 lần đọc).

Ghi CSV mọi lần đọc (thời gian, bộ đếm, tim2Us, tổng thời gian Task_10ms / CanRxIsr...) để tính tải
CPU E8 theo từng cửa sổ bằng --report.

  python tools/e6_watch.py --out tests/bus_logs/20261209_b3_ecu1.csv [--stop-file F]  # chạy tới khi bị dừng / có file F
  python tools/e6_watch.py --report tests/bus_logs/20261209_b3_ecu1.csv       # tổng kết E6, tải CPU
"""
import argparse
import csv
import signal
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ecu1_snap import (ADDR_DEFAULT, E6_WINDOW_US, ECU1_MAGIC, LEN_DEFAULT,  # noqa: E402
                       LOSS_SAMPLES, d32, read_board, to_struct)

COLS = ["t", "magic", "loops", "status", "esr", "txBusy", "tim2Us", "task10MaxUs", "task10SumUs",
        "task10Count", "isrMaxUs", "isrSumUs", "isrCount", "pedalLostCount", "bodyLostCount", "event"]


def new_samples(g, key_count, key_arr, old_count):
    """Các mẫu mới (µs) giữa old_count và count hiện tại, theo thứ tự cũ -> mới."""
    c = g[key_count]
    out = []
    for k in range(max(old_count, c - LOSS_SAMPLES), c):
        out.append(g[key_arr][k % LOSS_SAMPLES])
    return out


def watch(out_path, period, stop_file=None):
    stop = {"v": False}

    def _stop(*_):
        stop["v"] = True
    signal.signal(signal.SIGINT, _stop)
    signal.signal(signal.SIGTERM, _stop)
    f = open(out_path, "w", newline="", buffering=1)
    w = csv.writer(f)
    w.writerow(COLS)
    prev = None
    print("Theo dõi g_ecu1 mỗi ~%.1f s (chỉ đọc). Dừng bằng Ctrl-C / SIGTERM." % period, flush=True)
    while not stop["v"]:
        if stop_file and Path(stop_file).exists():   # dừng gọn khi chạy nền: tạo file này
            break
        t0 = time.time()
        words, _ = read_board(ADDR_DEFAULT, LEN_DEFAULT)
        g = to_struct(words)
        t = time.time()
        if g.get("magic") != ECU1_MAGIC or "pedalLostUs" not in g:
            print("%s  ĐỌC LỖI (magic %s)" % (time.strftime("%H:%M:%S"), hex(g.get("magic", 0))), flush=True)
            time.sleep(period)
            continue
        ev = []
        if prev is not None:
            if g["tim2Us"] == prev["tim2Us"]:
                ev.append("TIM2_DUNG")
            if g["loops"] < prev["loops"]:
                ev.append("ECU1_RESET")
            for name, kc, ka in (("Pedal", "pedalLostCount", "pedalLostUs"), ("Body", "bodyLostCount", "bodyLostUs")):
                inc = g[kc] - prev[kc]
                if inc <= 0:
                    continue
                lo, hi = E6_WINDOW_US[name]
                smp = new_samples(g, kc, ka, prev[kc])
                txt = " ".join("%.1f%s" % (v / 1000, "" if lo <= v <= hi else "(NGOÀI)") for v in smp)
                tag = "%s#%d %s ms" % (name, g[kc], txt)
                if inc > 1:
                    tag += " CHẬP(+%d trong 1 lần đọc)" % inc
                ev.append(tag)
        w.writerow([("%.3f" % t)] + [g.get(c, "") for c in COLS[1:-1]] + [";".join(ev)])
        if ev:
            st = g["status"]
            print("%s  %s  | PedalLost %d BodyLost %d" % (time.strftime("%H:%M:%S"), "  ".join(ev),
                                                         st >> 2 & 1, st >> 3 & 1), flush=True)
        prev = g
        dt = period - (time.time() - t0)
        if dt > 0:
            time.sleep(dt)
    f.close()
    print("Đã dừng.", flush=True)


def report(path, window):
    rows = list(csv.DictReader(open(path, newline="")))
    rows = [r for r in rows if r["tim2Us"]]
    if len(rows) < 2:
        sys.exit("ít hơn 2 lần đọc")
    num = lambda r, k: int(r[k])  # noqa: E731
    print("=== %s: %d lần đọc, %s → %s" % (path, len(rows), time.strftime("%H:%M:%S", time.localtime(float(rows[0]["t"]))),
                                         time.strftime("%H:%M:%S", time.localtime(float(rows[-1]["t"])))))
    # E6
    for name in ("Pedal", "Body"):
        lo, hi = E6_WINDOW_US[name]
        smp, chap = [], 0
        for r in rows:
            for e in r["event"].split(";"):
                if e.startswith(name + "#"):
                    vals = [float(x.replace("(NGOÀI)", "")) for x in e.split(" ")[1:] if x and x[0].isdigit()]
                    smp += vals
                    chap += "CHẬP" in e
        if smp:
            ok = sum(1 for v in smp if lo / 1000 <= v <= hi / 1000)
            s = sorted(smp)
            print("E6 %-5s: %d mẫu, min %.1f  TB %.1f  max %.1f ms; trong [%d, %d] ms: %d/%d; lần đọc có CHẬP: %d"
                  % (name, len(smp), s[0], sum(s) / len(s), s[-1], lo // 1000, hi // 1000, ok, len(smp), chap))
            print("   " + " ".join("%.1f" % v for v in smp))
        else:
            print("E6 %-5s: 0 mẫu" % name)
    # E8: tải CPU theo cửa sổ `window` giây (tính bằng TIM2 của chính ECU1)
    print("E8: Task_10ms lâu nhất %d µs, CanRxIsr lâu nhất %d µs (tính từ lúc khởi động ECU1)"
          % (num(rows[-1], "task10MaxUs"), num(rows[-1], "isrMaxUs")))
    i = 0
    loads = []
    while i < len(rows) - 1:
        j = i + 1
        while j < len(rows) - 1 and d32(num(rows[j], "tim2Us"), num(rows[i], "tim2Us")) < window * 1e6:
            j += 1
        dt = d32(num(rows[j], "tim2Us"), num(rows[i], "tim2Us"))
        busy = d32(num(rows[j], "task10SumUs"), num(rows[i], "task10SumUs")) + d32(num(rows[j], "isrSumUs"), num(rows[i], "isrSumUs"))
        if dt >= 0.5 * window * 1e6:
            loads.append((float(rows[i]["t"]), dt, busy))
        i = j
    for t, dt, busy in loads:
        print("   %s  %5.1f s  tải %.3f %%" % (time.strftime("%H:%M:%S", time.localtime(t)), dt / 1e6, 100.0 * busy / dt))
    if loads:
        v = [100.0 * b / d for _, d, b in loads]
        print("E8 tải CPU theo cửa sổ %.0f s: min %.3f  TB %.3f  max %.3f %% (tiêu chí < 1 %%)" % (window, min(v), sum(v) / len(v), max(v)))


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out")
    ap.add_argument("--period", type=float, default=1.0)
    ap.add_argument("--stop-file", help="dừng khi file này xuất hiện")
    ap.add_argument("--report")
    ap.add_argument("--window", type=float, default=60.0)
    a = ap.parse_args()
    if a.report:
        report(a.report, a.window)
    elif a.out:
        watch(a.out, a.period, a.stop_file)
    else:
        ap.error("cần --out hoặc --report")


if __name__ == "__main__":
    main()
