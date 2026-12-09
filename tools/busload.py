"""Tải bus CAN thật từ log candump (E3, M-01): dựng lại từng khung, đếm bit nhồi thật.

CHỈ NGHE BUS: --capture chạy `candump` trên Jetson (không gửi khung nào). Phân tích chạy trên laptop.

Mỗi khung dữ liệu (ISO 11898-1), phần có nhồi bit là SOF ... CRC:
  chuẩn 11 bit : SOF(1) ID(11) RTR(1) IDE(1) r0(1) DLC(4) DATA(8n) CRC(15)        = 34 + 8n bit
  mở rộng 29 bit: SOF(1) ID(11) SRR(1) IDE(1) ID(18) RTR(1) r1(1) r0(1) DLC(4) DATA(8n) CRC(15) = 54 + 8n bit
  phần không nhồi: CRC delim(1) ACK slot(1) ACK delim(1) EOF(7) + khoảng nghỉ IFS(3) = 13 bit
Nhồi bit: sau 5 bit giống nhau liên tiếp chèn 1 bit ngược; bit chèn cũng tính vào chuỗi kế tiếp.
Xấu nhất (Davis và cộng sự 2007): g + 8n + 13 + floor((g + 8n - 1) / 4), g = 34 (chuẩn) hoặc 54
  -> khung chuẩn 8 byte: 111 bit không nhồi, 135 bit xấu nhất (con số dùng khi tính 3,6 % ở GĐ 3).

Cách chạy (Git Bash):
  python tools/busload.py --selftest                                        # kiểm CRC, nhồi bit (không cần board)
  python tools/busload.py --capture 60 --out tests/bus_logs/b1_lan1_yen.log # ghi 60 s trên Jetson rồi phân tích
  python tools/busload.py tests/bus_logs/b1_lan1_yen.log [--window 1]       # phân tích log đã có
Log nhận cả 2 dạng: `candump -L` "(t) can0 080#0011..." và `candump -ta` "(t) can0 080 [8] 00 11 ...".
"""
import argparse
import random
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
JETSON = "nmt@192.168.1.5"
JETSON_LOG_DIR = "~/can_logs"          # giữ lại trên Jetson (không dùng /tmp: mất khi reboot)

BITRATE = 500_000
CRC15_POLY = 0x4599                    # x^15 + x^14 + x^10 + x^8 + x^7 + x^4 + x^3 + 1
TAIL_BITS = 13                         # CRC delim + ACK slot + ACK delim + EOF 7 + IFS 3

# Số liệu GĐ 3 (docs/can-network-architecture.md, DBC 1.0): mọi khung tính 135 bit
GD3_FRAMES_PER_S = 132
GD3_LOAD_PERIODIC = 3.6                # % theo chu kỳ
GD3_LOAD_WORST = 5.7                   # % khi 0x300, 0x310 gửi theo sự kiện tối đa (212 khung/s)

CAN_EFF_FLAG = 0x80000000
CAN_ERR_FLAG = 0x20000000


# ---------------------------------------------------------------- dựng khung, đếm bit

def to_bits(value, width):
    """Số -> danh sách bit, bit cao gửi trước (CAN gửi MSB trước)."""
    return [(value >> (width - 1 - i)) & 1 for i in range(width)]


def crc15(bits):
    """CRC-15 của CAN: thanh ghi khởi tạo 0, dịch từng bit (ISO 11898-1 mục 10.4.2.6)."""
    crc = 0
    for b in bits:
        nxt = b ^ ((crc >> 14) & 1)
        crc = (crc << 1) & 0x7FFF
        if nxt:
            crc ^= CRC15_POLY
    return crc


def stuffable_bits(can_id, ext, data, dlc=None, rtr=False):
    """Chuỗi bit SOF ... CRC (phần có nhồi) của một khung, chưa nhồi."""
    if dlc is None:
        dlc = len(data)
    bits = [0]                                              # SOF trội
    if ext:
        bits += to_bits(can_id >> 18, 11) + [1, 1]          # ID gốc, SRR, IDE = 1
        bits += to_bits(can_id & 0x3FFFF, 18) + [int(rtr), 0, 0]   # ID mở rộng, RTR, r1, r0
    else:
        bits += to_bits(can_id, 11) + [int(rtr), 0, 0]      # ID, RTR, IDE = 0, r0
    bits += to_bits(dlc, 4)
    if not rtr:
        for byte in data:
            bits += to_bits(byte, 8)
    bits += to_bits(crc15(bits), 15)
    return bits


def count_stuff(bits):
    """Số bit nhồi bên phát chèn vào chuỗi bits (đã gồm CRC)."""
    stuff, prev, run = 0, None, 0
    for b in bits:
        if b == prev:
            run += 1
        else:
            prev, run = b, 1
        if run == 5:
            stuff += 1
            prev, run = 1 - b, 1    # bit chèn ngược dấu, mở đầu chuỗi mới
    return stuff


def frame_bits(can_id, ext, data, rtr=False):
    """Trả (số bit trên dây gồm IFS, số bit nhồi)."""
    bits = stuffable_bits(can_id, ext, data, rtr=rtr)
    s = count_stuff(bits)
    return len(bits) + s + TAIL_BITS, s


def worst_bits(ext, n):
    """Cận trên số bit của khung n byte (Davis 2007)."""
    g = 54 if ext else 34
    return g + 8 * n + TAIL_BITS + (g + 8 * n - 1) // 4


# ---------------------------------------------------------------- đọc log candump

RE_L = re.compile(r"^\s*\(([0-9.]+)\)\s+\S+\s+([0-9A-Fa-f]+)#(R?)([0-9A-Fa-f]*)\s*$")
RE_TA = re.compile(r"^\s*\(([0-9.]+)\)\s+\S+\s+([0-9A-Fa-f]+)\s+\[(\d)\]\s*(remote request|(?:[0-9A-Fa-f]{2}\s*)*)\s*$")


def parse_line(line):
    """Một dòng candump -> (t, id, ext, data, rtr, là_khung_lỗi) hoặc None nếu không đọc được."""
    m = RE_L.match(line)
    if m:
        t, sid, r, payload = m.groups()
        data = bytes.fromhex(payload) if not r else b""
        rtr = bool(r)
    else:
        m = RE_TA.match(line)
        if not m:
            return None
        t, sid, dlc, payload = m.groups()
        rtr = payload.startswith("remote")
        data = b"" if rtr else bytes.fromhex(payload.replace(" ", ""))
    raw = int(sid, 16)
    ext = len(sid) == 8                  # candump in ID mở rộng 8 chữ số, ID chuẩn 3 chữ số
    err = ext and bool(raw & CAN_ERR_FLAG)
    can_id = raw & 0x1FFFFFFF
    return float(t), can_id, ext, data, rtr, err


def read_text(path):
    """Đọc file văn bản, nhận cả bản nén .gz (log dài trong tests/bus_logs được nén trước khi commit)."""
    path = Path(path)
    if not path.exists() and Path(str(path) + ".gz").exists():
        path = Path(str(path) + ".gz")
    if path.suffix == ".gz":
        import gzip
        with gzip.open(path, "rt", encoding="utf-8", errors="replace") as f:
            return f.read()
    return path.read_text(encoding="utf-8", errors="replace")


def load_log(path):
    frames, bad, errs = [], 0, 0
    for line in read_text(path).splitlines():
        if not line.strip():
            continue
        p = parse_line(line)
        if p is None:
            bad += 1
        elif p[5]:
            errs += 1
        else:
            frames.append(p[:5])
    return frames, bad, errs


# ---------------------------------------------------------------- phân tích

def dbc_names():
    try:
        import cantools
        db = cantools.database.load_file(str(REPO / "can" / "vehicle.dbc"))
        return {m.frame_id: m.name for m in db.messages}
    except Exception:
        return {}


def analyze(path, bitrate, window):
    frames, bad, errs = load_log(path)
    if len(frames) < 2:
        sys.exit("Log %s có %d khung, không đủ để tính" % (path, len(frames)))
    t0, t1 = frames[0][0], frames[-1][0]
    span = t1 - t0
    names = dbc_names()

    per = {}           # id -> dict
    bins = {}          # chỉ số cửa sổ -> [bit, khung]
    total_bits = total_worst = total_nostuff = 0
    for t, cid, ext, data, rtr in frames:
        bits, s = frame_bits(cid, ext, data, rtr)
        w = worst_bits(ext, 0 if rtr else len(data))
        d = per.setdefault((cid, ext), {"n": 0, "dlc": set(), "bits": [], "stuff": [], "worst": 0})
        d["n"] += 1
        d["dlc"].add(len(data))
        d["bits"].append(bits)
        d["stuff"].append(s)
        d["worst"] += w
        total_bits += bits
        total_worst += w
        total_nostuff += bits - s
        b = bins.setdefault(int((t - t0) // window), [0, 0])
        b[0] += bits
        b[1] += 1

    cap = span * bitrate
    print("=== %s" % path)
    print("Khoảng log %.3f s (khung đầu → khung cuối), %d khung, %.1f khung/s; dòng không đọc được %d, khung lỗi %d"
          % (span, len(frames), len(frames) / span, bad, errs))
    print()
    hdr = "%-5s %-12s %6s %8s %4s %15s %11s %9s %9s %9s" % (
        "ID", "Tên (DBC)", "Số", "khung/s", "DLC", "bit min/TB/max", "nhồi TB/max", "xấu nhất", "tải thật", "tải xấu")
    print(hdr)
    print("-" * len(hdr))
    for (cid, ext) in sorted(per):
        d = per[(cid, ext)]
        n = d["n"]
        bits = d["bits"]
        idtxt = ("%08X" if ext else "%03X") % cid
        dlc = "/".join(str(x) for x in sorted(d["dlc"]))
        print("%-5s %-12s %6d %8.2f %4s %5d/%5.1f/%3d %5.2f/%-5d %9.1f %8.3f%% %8.3f%%" % (
            idtxt, names.get(cid, "?")[:12], n, n / span, dlc,
            min(bits), sum(bits) / n, max(bits), sum(d["stuff"]) / n, max(d["stuff"]),
            d["worst"] / n, 100.0 * sum(bits) / cap, 100.0 * d["worst"] / cap))
    print("-" * len(hdr))

    load = 100.0 * total_bits / cap
    load_worst = 100.0 * total_worst / cap
    load_nostuff = 100.0 * total_nostuff / cap
    fps = len(frames) / span
    print("Tải thật (bit nhồi thật)          : %6.3f %%   (%d bit trong %.3f s = %.0f bit/s)"
          % (load, total_bits, span, total_bits / span))
    print("Nếu không có bit nhồi             : %6.3f %%" % load_nostuff)
    print("Nếu mọi khung xấu nhất (Davis)    : %6.3f %%" % load_worst)
    print("GĐ 3 tính từ DBC 1.0 (135 bit/khung): %.1f %% theo chu kỳ (%d khung/s), %.1f %% xấu nhất (212 khung/s)"
          % (GD3_LOAD_PERIODIC, GD3_FRAMES_PER_S, GD3_LOAD_WORST))
    print("Cùng số khung thật × 135 bit      : %6.3f %%   (%.1f khung/s, so với %d khung/s của GĐ 3)"
          % (100.0 * fps * 135 / bitrate, fps, GD3_FRAMES_PER_S))

    full = [v for k, v in bins.items() if (k + 1) * window <= span]   # bỏ cửa sổ cuối chưa đủ
    if full:
        loads = [100.0 * v[0] / (window * bitrate) for v in full]
        top = max(range(len(full)), key=lambda i: loads[i])
        print("Theo cửa sổ %.1f s (%d cửa sổ đủ): tải min %.3f %%, TB %.3f %%, max %.3f %% (%d khung trong cửa sổ max)"
              % (window, len(full), min(loads), sum(loads) / len(loads), loads[top], full[top][1]))
    return {"span": span, "frames": len(frames), "load": load, "load_worst": load_worst}


# ---------------------------------------------------------------- tự kiểm

def selftest():
    ok = True

    def check(cond, msg):
        nonlocal ok
        print(("ĐẠT  " if cond else "LỖI  ") + msg)
        ok = ok and cond

    # 1. Khung toàn 0 (ID 0, DLC 0): CRC = 0 vì thanh ghi khởi tạo 0 -> 34 bit 0 liền,
    #    nhồi sau mỗi 5 bit 0 -> 6 bit nhồi; tổng 34 + 6 + 13 = 53
    bits = stuffable_bits(0, False, b"")
    check(len(bits) == 34 and crc15(bits[:-15]) == 0, "khung ID 0 DLC 0: 34 bit, CRC 0")
    check(count_stuff(bits) == 6 and frame_bits(0, False, b"")[0] == 53, "khung ID 0 DLC 0: 6 bit nhồi, 53 bit")
    # 2. Chuỗi tay: 5 bit 1 -> nhồi 0; bit 0 nhồi + 4 bit 0 tiếp theo = 5 bit 0 -> nhồi tiếp
    check(count_stuff([1, 1, 1, 1, 1]) == 1, "11111 -> 1 bit nhồi")
    check(count_stuff([1, 1, 1, 1, 1, 0, 0, 0, 0]) == 2, "11111 0000 -> 2 bit nhồi (bit nhồi tính vào chuỗi sau)")
    check(count_stuff([1, 0] * 20) == 0, "1010... -> 0 bit nhồi")
    # 3. Độ dài không nhồi và cận xấu nhất khớp Davis 2007
    check(frame_bits(0x555, False, bytes([0x55] * 8))[0] - count_stuff(stuffable_bits(0x555, False, bytes([0x55] * 8))) == 111,
          "khung chuẩn 8 byte không nhồi = 111 bit")
    check(worst_bits(False, 8) == 135 and worst_bits(True, 8) == 160, "xấu nhất: chuẩn 8 byte 135, mở rộng 8 byte 160")
    # 4. Ngẫu nhiên: phần dư CRC = 0 khi chạy CRC qua cả trường CRC; không khung nào vượt cận Davis
    rnd = random.Random(2026)
    resid_ok = bound_ok = True
    for _ in range(20000):
        ext = rnd.random() < 0.2
        cid = rnd.getrandbits(29 if ext else 11)
        n = rnd.randint(0, 8)
        data = bytes(rnd.getrandbits(8) for _ in range(n))
        b = stuffable_bits(cid, ext, data)
        resid_ok &= crc15(b) == 0
        bound_ok &= frame_bits(cid, ext, data)[0] <= worst_bits(ext, n)
    check(resid_ok, "20000 khung ngẫu nhiên: CRC qua cả trường CRC = 0")
    check(bound_ok, "20000 khung ngẫu nhiên: không vượt cận Davis")
    # 5. Đọc được 2 dạng dòng candump
    a = parse_line("(1796807313.380757) can0 080#0000030000000000")
    b = parse_line(" (1796807313.420755)  can0  080   [8]  00 00 03 00 00 00 00 00")
    check(a is not None and b is not None and a[1:] == b[1:] and a[3] == bytes([0, 0, 3, 0, 0, 0, 0, 0]),
          "đọc dòng candump -L và -ta")
    e = parse_line("(1.0) can0 20000080#0000000000000000")
    check(e is not None and e[5], "nhận ra khung lỗi (CAN_ERR_FLAG)")
    print("TỰ KIỂM: " + ("ĐẠT" if ok else "KHÔNG ĐẠT"))
    return ok


# ---------------------------------------------------------------- ghi log trên Jetson

def capture(seconds, out):
    """Chạy candump -L -e trên Jetson trong `seconds` giây (chỉ nghe), giữ bản trên Jetson và chép về `out`."""
    out = Path(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    remote = "%s/%s" % (JETSON_LOG_DIR, out.name)
    # Chỉ lấy trạng thái lỗi (ERROR-ACTIVE, berr-counter, bus-errors). Bộ đếm "packets" của mttcan
    # không theo kịp số khung thật (09/12: +3 trong 5 s khi bus 132 khung/s) -> không dùng.
    stats = "ip -details -statistics link show can0 | grep -E -A1 'state ERROR|state BUS|re-started' | grep -v bitrate"
    # candump trên Jetson không cho -L đi cùng -e -> nhận khung lỗi bằng mặt nạ lỗi trong bộ lọc: #FFFFFFFF
    cmd = ("export LC_ALL=C; mkdir -p %s; echo '--- can0 truoc'; %s; "
           "timeout %d candump -L can0,0:0,#FFFFFFFF > %s; echo '--- can0 sau'; %s; wc -l %s"
           ) % (JETSON_LOG_DIR, stats, seconds, remote, stats, remote)
    print("Ghi %d s trên Jetson -> %s (chỉ nghe) ..." % (seconds, remote), flush=True)
    r = subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8", JETSON, cmd],
                       capture_output=True, text=True, timeout=seconds + 60)
    print(r.stdout.strip())
    if r.stderr.strip():
        print(r.stderr.strip(), file=sys.stderr)
    r2 = subprocess.run(["scp", "-q", "-o", "BatchMode=yes", "%s:%s" % (JETSON, remote), str(out)],
                        capture_output=True, text=True, timeout=60)
    if r2.returncode != 0:
        sys.exit("scp lỗi: %s" % r2.stderr.strip())
    print("Đã chép về %s" % out)
    return out


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")   # console Windows mặc định cp1252
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("logs", nargs="*", help="file log candump trên laptop")
    ap.add_argument("--bitrate", type=int, default=BITRATE)
    ap.add_argument("--window", type=float, default=1.0, help="độ dài cửa sổ tính tải lớn nhất, giây (mặc định 1)")
    ap.add_argument("--capture", type=int, metavar="GIAY", help="ghi candump trên Jetson N giây rồi phân tích")
    ap.add_argument("--out", help="file log lưu trên laptop khi dùng --capture")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()

    if a.selftest:
        sys.exit(0 if selftest() else 1)
    logs = list(a.logs)
    if a.capture:
        if not a.out:
            ap.error("--capture cần --out")
        logs.append(capture(a.capture, a.out))
    if not logs:
        ap.error("chưa có log (đưa đường dẫn hoặc dùng --capture)")
    for p in logs:
        analyze(p, a.bitrate, a.window)
        print()


if __name__ == "__main__":
    main()
