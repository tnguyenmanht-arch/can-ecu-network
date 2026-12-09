#!/usr/bin/env python3
"""Phân tích buổi 6 (E9): lệnh khoá qua gateway, vòng lệnh, chặn ID.

  python tools/b6_analyze.py tests/bus_logs/20261209_b6

Đọc <tên>_candump.log(.gz) (candump -x -L: đuôi " T" = khung do Jetson gửi), <tên>_ws.log(.gz),
<tên>_sends.csv, <tên>_gateway.log. In:
  (1) chặn ID: mọi khung " T" phải nằm trong 0x500-0x5FF; số dòng CHẶN của gateway = số lệnh chặn đã gửi;
      lệnh hợp lệ gửi đi = số khung 0x500 " T"
  (2) từng lệnh hợp lệ: khung 0x500 (counter), 0x310 trả lời (echo, kết quả, trạng thái, nguồn) so với
      mong đợi theo bảng B (B-05), các mốc gửi -> bus -> echo -> gói WS
  (3) vòng lệnh (gửi WS -> gói WS có echo): min / p50 / p95 / max, tiêu chí < 500 ms
  (4) 0x310: khoảng cách nhỏ nhất (B-09, >= 20 ms), khung lỗi
"""
import csv
import gzip
import json
import statistics
import sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")

RESULT = {0: "Done", 1: "Rejected", 2: "AlreadyInState", 3: "SNA"}
STATE = {0: "Unlocked", 1: "Locked", 2: "Fault", 3: "SNA"}
SOURCE = {0: "App", 1: "AutoSpeed", 2: "Ecu3Button", 3: "SNA"}
REQ = {1: "Lock", 2: "Unlock"}


def open_text(base, suffix):
    p = Path(str(base) + suffix)
    if p.exists():
        return p.open(encoding="utf-8")
    return gzip.open(str(p) + ".gz", "rt", encoding="utf-8")


def load_can(base):
    frames = []          # (t, id, data bytes, tx?)
    with open_text(base, "_candump.log") as f:
        for line in f:
            parts = line.split()
            if len(parts) < 3 or not parts[0].startswith("("):
                continue
            t = float(parts[0][1:-1])
            ident, _, data = parts[2].partition("#")
            frames.append((t, int(ident, 16), bytes.fromhex(data), len(parts) > 3 and parts[3] == "T"))
    return frames


def load_ws(base):
    pkts = []
    with open_text(base, "_ws.log") as f:
        for line in f:
            t, _, js = line.partition(" ")
            pkts.append((float(t), json.loads(js)))
    return pkts


def pct(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(round(q * (len(xs) - 1))))]


def main(base):
    base = Path(base)
    can = load_can(base)
    ws = load_ws(base)
    with open(str(base) + "_sends.csv", newline="", encoding="utf-8") as f:
        sends = list(csv.DictReader(f))
    gw = Path(str(base) + "_gateway.log").read_text(encoding="utf-8").splitlines()

    # ---- (1) chặn ID ----
    tx = [fr for fr in can if fr[3]]
    out_of_range = [fr for fr in tx if not (0x500 <= fr[1] <= 0x5FF)]
    blocked_sent = [s for s in sends if s["phase"].startswith("chan_")]
    valid_sent = [s for s in sends if not s["phase"].startswith("chan_")]
    n_block_log = sum(1 for l in gw if "CHẶN" in l)
    n_ok_log = sum(1 for l in gw if "Lệnh từ" in l)
    print("== (1) Chặn ID ==")
    print("khung Jetson gửi (T): %d, ID: %s; ngoài 0x500-0x5FF: %d"
          % (len(tx), sorted({"0x%03X" % fr[1] for fr in tx}), len(out_of_range)))
    print("lệnh phải chặn đã gửi: %d, dòng CHẶN trong log gateway: %d" % (len(blocked_sent), n_block_log))
    print("lệnh hợp lệ đã gửi: %d, dòng 'Lệnh từ ... -> bus': %d, khung 0x500 T: %d"
          % (len(valid_sent), n_ok_log, sum(1 for fr in tx if fr[1] == 0x500)))
    for s in blocked_sent:   # sau mỗi lệnh chặn 1 s không có khung T nào
        t0 = float(s["t"])
        n = sum(1 for fr in tx if t0 <= fr[0] < t0 + 1.0)
        print("  %-24s khung T trong 1 s sau: %d" % (s["phase"], n))

    # ---- (2) từng lệnh hợp lệ ----
    st310 = [(t, d) for t, i, d, _ in can if i == 0x310]
    t500 = [(t, d) for t, i, d, x in can if i == 0x500 and x]

    def status_before(t):
        prev = None
        for tt, d in st310:
            if tt >= t:
                break
            prev = d
        return prev

    print("\n== (2) Từng lệnh hợp lệ ==")
    print("%-18s %4s %-6s %3s | %8s %8s %8s | %-15s %-9s %-10s | %-15s %s"
          % ("pha", "seq", "lệnh", "ctr", "ws->bus", "bus->310", "310->ws", "kết quả", "trạng thái",
             "nguồn", "mong đợi", ""))
    loops, n_ok, n_bad = [], 0, 0
    last_ctr = None
    used500 = set()
    for s in valid_sent:
        ts = float(s["t"])
        ctr = int(s["cmd_seq"]) % 15
        req = {"lock": 1, "unlock": 2}[s["value"]]
        f500 = next(((t, d) for t, d in t500 if t >= ts and t not in used500), None)
        if f500 is None:
            print("%-18s %4s  KHÔNG thấy khung 0x500" % (s["phase"], s["cmd_seq"]))
            n_bad += 1
            continue
        used500.add(f500[0])
        prev = status_before(f500[0])
        speed_kmh = None
        for t, p in ws:
            if t >= f500[0]:
                break
            v = p["signals"].get("VehicleSpeed")
            speed_kmh = v if isinstance(v, (int, float)) else speed_kmh
        # mong đợi theo B-05
        if ctr == last_ctr:
            exp = "bỏ qua"
        elif req == 2 and speed_kmh is not None and speed_kmh > 15:
            exp = "Rejected"
        elif prev is not None and (prev[0] & 3) == (1 if req == 1 else 0):
            exp = "AlreadyInState"
        else:
            exp = "Done"
        # khung 0x310 đầu tiên sau 0x500 có echo = ctr (trong 300 ms)
        r = next(((t, d) for t, d in st310 if f500[0] < t < f500[0] + 0.3 and ((d[2] & 0xF) == ctr)
                  and (prev is None or (prev[2] & 0xF) != ctr)), None)
        if exp == "bỏ qua":
            ok = r is None and all((d[0] & 3) == (prev[0] & 3) for t, d in st310 if f500[0] < t < f500[0] + 0.9)
            print("%-18s %4s %-6s %3d | %8.2f %8s %8s | %-15s %-9s %-10s | %-15s %s"
                  % (s["phase"], s["cmd_seq"], REQ[req], ctr, (f500[0] - ts) * 1e3, "-", "-",
                     "không echo mới" if r is None else "CÓ echo", STATE[prev[0] & 3], "-", exp,
                     "ĐÚNG" if ok else "SAI"))
        else:
            if r is None:
                print("%-18s %4s  KHÔNG thấy 0x310 echo %d" % (s["phase"], s["cmd_seq"], ctr))
                n_bad += 1
                continue
            res = RESULT[(r[1][3]) & 3]
            w = next(((t, p) for t, p in ws if t >= r[0] and p["signals"].get("LockCmdCounterEcho") == ctr), None)
            ok = res == exp
            if exp == "Done":
                ok = ok and (r[1][0] & 3) == (1 if req == 1 else 0) and (r[1][1] & 3) == 0
            loop = (w[0] - ts) * 1e3 if w else None
            if loop is not None:
                loops.append(loop)
            print("%-18s %4s %-6s %3d | %8.2f %8.2f %8s | %-15s %-9s %-10s | %-15s %s"
                  % (s["phase"], s["cmd_seq"], REQ[req], ctr, (f500[0] - ts) * 1e3, (r[0] - f500[0]) * 1e3,
                     "%.2f" % ((w[0] - r[0]) * 1e3) if w else "-", res, STATE[r[1][0] & 3],
                     SOURCE[r[1][1] & 3], exp, "ĐÚNG" if ok else "SAI"))
        n_ok += ok
        n_bad += not ok
        last_ctr = ctr
    print("đúng mong đợi: %d / %d" % (n_ok, n_ok + n_bad))

    # ---- (3) vòng lệnh ----
    if loops:
        print("\n== (3) Vòng lệnh (gửi WS -> gói WS có echo), %d lệnh ==" % len(loops))
        print("min %.2f  p50 %.2f  p95 %.2f  max %.2f ms  TB %.2f ms  (tiêu chí < 500 ms: %s)"
              % (min(loops), pct(loops, .5), pct(loops, .95), max(loops), statistics.mean(loops),
                 "ĐẠT" if max(loops) < 500 else "KHÔNG ĐẠT"))

    # ---- (4) 0x310, khung lỗi, các lần tự khoá ----
    gaps = [(b[0] - a[0]) * 1e3 for a, b in zip(st310, st310[1:])]
    print("\n== (4) 0x310 ==")
    print("%d khung, khoảng cách min %.2f ms, max %.2f ms (B-09: >= 20 ms)" % (len(st310), min(gaps), max(gaps)))
    errs = [fr for fr in can if fr[1] & 0x20000000]
    print("khung lỗi: %d" % len(errs))
    prev = None
    for t, d in st310:
        if prev is not None and (d[0] & 3) != (prev[0] & 3) and (d[1] & 3) != 0:
            print("  %.3f trạng thái %s, nguồn %s" % (t, STATE[d[0] & 3], SOURCE[d[1] & 3]))
        prev = d


if __name__ == "__main__":
    main(sys.argv[1])
