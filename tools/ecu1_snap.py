"""Chụp nhanh trạng thái ECU1 (Hiwonder F407) khi test trên bus: đọc g_ecu1 qua ST-Link HOTPLUG.

CHỈ ĐỌC: không nạp, không dừng CPU, không gửi khung nào lên bus.

Dành cho firmware bản đo E6 / E8 (commit 00cf06b): g_ecu1 ở 0x200016D0, dài 0x110 byte.
Bản cũ f8c4682 đặt g_ecu1 ở 0x20001600 (0x4C byte) -> dùng --addr 0x20001600 --len 0x4C,
khi đó chỉ giải mã được phần chung, không có số đo thời gian.
Địa chỉ đổi mỗi khi build lại: kiểm bằng  grep -A1 "g_ecu1" ecu1_vcu/ecu1_vcu.map

Cách chạy (Git Bash, ST-Link cắm ở F407):
  python tools/ecu1_snap.py "B3 tat ECU2 lan 5"              # đọc 1 lần
  python tools/ecu1_snap.py --interval 10 "E8 lan 1"          # đọc 2 lần cách 10 s -> tải CPU, kiểm TIM2
  python tools/ecu1_snap.py --candump /tmp/x.log "..."        # thêm 3 s cuối log candump trên Jetson
  python tools/ecu1_snap.py --from-file doc.txt               # giải mã bản đọc đã lưu (không cần board)
"""
import argparse
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
BASH = "C:/Program Files/Git/bin/bash.exe"
JETSON = "nmt@192.168.1.5"

ADDR_DEFAULT = 0x200016D0   # bản đo 00cf06b
LEN_DEFAULT = 0x110
ECU1_MAGIC = 0x31554356     # "VCU1"
LOSS_SAMPLES = 20           # APP_MEAS_LOSS_SAMPLES trong ecu1_vcu/meas/AppMeas.h

# Tiêu chí E6 (docs/ke-hoach-kiem-thu-gd3.md): thời gian phát hiện trong [timeout, timeout + 10 ms].
# Timeout lấy từ DBC: Pedal 0x080 = 100 ms, BodyStatus 0x300 = 500 ms.
E6_WINDOW_US = {"Pedal": (100_000, 110_000), "Body": (500_000, 510_000)}

GEAR = {0: "P", 1: "R", 2: "N", 3: "D", 7: "SNA"}
DWL = {0: "Off", 1: "Reminder", 2: "Warning", 3: "Unknown"}

# Thứ tự trường trong Ecu1DebugType (ecu1_vcu/main.c). Mỗi trường 4 byte; sửa main.c thì sửa ở đây.
FIELDS = [
    "magic", "loops", "err", "isr", "heartbeat", "pins", "accel", "gear",            # +0x00..0x1C
    "speed", "rpm", "gearActual", "status", "soc", "battVoltage", "txBusy",          # +0x20..0x38
    "rxUnknownId", "esr", "rxFrames", "isrEmpty",                                    # +0x3C..0x48
    "tim2Us", "task10MaxUs", "task10SumUs", "task10Count",                           # +0x4C..0x58
    "isrMaxUs", "isrSumUs", "isrCount", "pedalLostCount", "bodyLostCount",           # +0x5C..0x6C
]
OFF_PEDAL_US = 0x70   # pedalLostUs[20]
OFF_BODY_US = 0xC0    # bodyLostUs[20]


def s32(x):
    """Đổi 32 bit không dấu sang có dấu (rpm, gear thô... khai int32_t trong main.c)."""
    return struct.unpack("<i", struct.pack("<I", x & 0xFFFFFFFF))[0]


def d32(new, old):
    """Hiệu hai bộ đếm 32 bit, đúng cả khi bộ đếm đã tràn (cùng cách AppMeas_Elapsed)."""
    return (new - old) & 0xFFFFFFFF


def parse_cli(text, base):
    """Tách các từ 32 bit từ kết quả 'STM32_Programmer_CLI -r32'. Trả dict offset -> giá trị.
    Mỗi dòng dạng '0x200016D0 : 31554356 00001234 ...'; offset tính theo địa chỉ đầu dòng."""
    words = {}
    for line in text.splitlines():
        m = re.match(r"^\s*0x([0-9A-Fa-f]{8})\s*:((?:\s+[0-9A-Fa-f]{8})+)", line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        for i, w in enumerate(m.group(2).split()):
            words[addr - base + 4 * i] = int(w, 16)
    return words


def read_board(addr, length):
    """Gọi scripts/stlink.sh read (HOTPLUG). Trả (dict offset -> từ, chuỗi ra gốc)."""
    out = subprocess.run([BASH, "scripts/stlink.sh", "read", "0x%08X" % addr, "0x%X" % length],
                         cwd=REPO, capture_output=True, text=True)
    text = out.stdout + out.stderr
    return parse_cli(text, addr), text


def to_struct(words):
    """Dict offset -> từ  thành  dict tên trường -> giá trị (chỉ các trường đọc được)."""
    g = {name: words[4 * i] for i, name in enumerate(FIELDS) if 4 * i in words}
    for key, off in (("pedalLostUs", OFF_PEDAL_US), ("bodyLostUs", OFF_BODY_US)):
        arr = [words.get(off + 4 * k) for k in range(LOSS_SAMPLES)]
        if all(v is not None for v in arr):
            g[key] = arr
    return g


def loss_samples(arr, count):
    """Mẫu E6 theo thứ tự cũ -> mới. Mẫu thứ k (đếm từ 0) nằm ở ô k % 20, nên khi đã quá 20 lần
    thì chỉ còn 20 mẫu gần nhất, mẫu cũ nhất ở ô count % 20."""
    if count <= LOSS_SAMPLES:
        return arr[:count]
    start = count % LOSS_SAMPLES
    return arr[start:] + arr[:start]


def fmt_loss(name, arr, count):
    lo, hi = E6_WINDOW_US[name]
    head = "E6 %-5s: %d lần bật cờ mất" % (name, count)
    if count == 0:
        return head + " (chưa có mẫu)"
    smp = loss_samples(arr, count)
    bad = [i for i, v in enumerate(smp) if not lo <= v <= hi]
    ms = ["%.1f" % (v / 1000) for v in smp]
    lines = [head + ", %d mẫu đang giữ (ms, cũ -> mới):" % len(smp),
             "    " + " ".join(ms),
             "    min %.1f  TB %.1f  max %.1f ms | tiêu chí [%d, %d] ms: %s" % (
                 min(smp) / 1000, sum(smp) / len(smp) / 1000, max(smp) / 1000, lo // 1000, hi // 1000,
                 "ĐẠT cả %d mẫu" % len(smp) if not bad else
                 "%d mẫu NGOÀI khoảng (thứ tự %s)" % (len(bad), ",".join(str(i + 1) for i in bad)))]
    if count > LOSS_SAMPLES:
        lines.append("    (đã quá %d lần: mẫu cũ bị ghi đè)" % LOSS_SAMPLES)
    return "\n".join(lines)


def decode(g):
    """Giải mã một lần đọc thành các dòng chữ."""
    if "magic" not in g:
        return "KHÔNG ĐỌC ĐƯỢC g_ecu1 (ST-Link chưa nối, board chưa cấp nguồn, hoặc sai địa chỉ)"
    if g["magic"] != ECU1_MAGIC:
        return "magic SAI 0x%08X (mong đợi 0x%08X): sai địa chỉ hoặc board không chạy ecu1_vcu" % (
            g["magic"], ECU1_MAGIC)
    st = g.get("status", 0)
    esr = g.get("esr", 0)
    L = [
        "magic OK  err 0x%X  loops %d  heartbeat %d" % (g["err"], g["loops"], g["heartbeat"]),
        "chân: PD3 (khoá điện) %s, PE1 (K1) %s  |  0x080 nhận: ga thô %d (%.1f %%), số %d (%s)" % (
            "thấp=ON" if g["pins"] & 1 else "cao=OFF", "nhấn" if g["pins"] & 2 else "nhả",
            s32(g["accel"]), s32(g["accel"]) * 0.5, s32(g["gear"]),
            GEAR.get(s32(g["gear"]), "ngoài dải")),
        # LED PE2 chưa lắp trên board: bit 17 (ledWarn) là lệnh SWC gửi ra chân, đọc bit này thay cho mắt nhìn
        "status: IGN %d  READY %d  PedalLost %d  BodyLost %d  DoorWarn %s  buzzer %d  ledWarn %d  LowBatt %d" % (
            st & 1, st >> 1 & 1, st >> 2 & 1, st >> 3 & 1, DWL.get(st >> 8 & 7, st >> 8 & 7),
            st >> 16 & 1, st >> 17 & 1, st >> 18 & 1),
        "gửi: GearActual %s  tốc độ %.2f km/h  rpm %d  SOC %.1f %%  pin %.1f V" % (
            GEAR.get(s32(g["gearActual"]), g["gearActual"]), s32(g["speed"]) * 0.01, s32(g["rpm"]),
            s32(g["soc"]) * 0.5, s32(g["battVoltage"]) * 0.1),
        "CAN: txBusy %d  rxUnknownId %d  ESR 0x%08X (TEC %d, REC %d, LEC %d, BOFF %d)" % (
            g["txBusy"], g["rxUnknownId"], esr, esr >> 16 & 0xFF, esr >> 24 & 0xFF, esr >> 4 & 7, esr >> 2 & 1),
    ]
    if "isrEmpty" in g:
        L.append("ngắt: isr %d  rxFrames %d  isrEmpty %d (vào thừa, hạn chế đã biết)" % (
            g["isr"], g["rxFrames"], g["isrEmpty"]))
    if "bodyLostCount" not in g:
        L.append("(không có phần đo thời gian: firmware cũ hoặc đọc thiếu byte)")
        return "\n".join(L)
    # E8: thời gian chạy (µs). Task_10ms tính cả lúc bị CanRxIsr cắt ngang.
    t_avg = g["task10SumUs"] / g["task10Count"] if g["task10Count"] else 0.0
    i_avg = g["isrSumUs"] / g["isrCount"] if g["isrCount"] else 0.0
    L.append("E8: tim2Us %d | Task_10ms max %d µs, TB %.1f µs (%d lần) | CanRxIsr max %d µs, TB %.1f µs (%d lần)" % (
        g["tim2Us"], g["task10MaxUs"], t_avg, g["task10Count"], g["isrMaxUs"], i_avg, g["isrCount"]))
    if "pedalLostUs" in g:
        L.append(fmt_loss("Pedal", g["pedalLostUs"], g["pedalLostCount"]))
    if "bodyLostUs" in g:
        L.append(fmt_loss("Body", g["bodyLostUs"], g["bodyLostCount"]))
    return "\n".join(L)


def compare(g0, g1, dt_wall):
    """Hai lần đọc: kiểm TIM2 chạy đúng 1 MHz và tính tải CPU (E8)."""
    need = ("tim2Us", "loops", "task10SumUs", "isrSumUs")
    if not all(k in g0 and k in g1 for k in need):
        return "Không so được hai lần đọc (thiếu trường đo)"
    dt_us = d32(g1["tim2Us"], g0["tim2Us"])
    d_loops = d32(g1["loops"], g0["loops"])
    busy = d32(g1["task10SumUs"], g0["task10SumUs"]) + d32(g1["isrSumUs"], g0["isrSumUs"])
    L = ["So 2 lần đọc (đồng hồ máy tính %.1f s):" % dt_wall]
    if dt_us == 0:
        L.append("  tim2Us ĐỨNG YÊN -> TIM2 không chạy. DỪNG, báo lại, không tự sửa")
        return "\n".join(L)
    # Task_10ms chạy mỗi 10 ms nên Δtim2Us phải ≈ Δloops × 10000 (cả hai đều lấy ở cuối Task_10ms)
    expect = d_loops * 10_000
    ratio = dt_us / expect if expect else float("nan")
    L.append("  Δtim2Us %d µs, Δloops %d (mong đợi %d µs) -> tỉ lệ %.4f %s" % (
        dt_us, d_loops, expect, ratio, "(TIM2 đúng 1 MHz)" if 0.99 <= ratio <= 1.01 else "(LỆCH: kiểm PSC/clock TIM2)"))
    L.append("  tải CPU (Task_10ms + CanRxIsr) = %d / %d µs = %.3f %% (tiêu chí < 1 %%)" % (
        busy, dt_us, 100.0 * busy / dt_us))
    d_isr = d32(g1["isrCount"], g0["isrCount"])
    L.append("  CanRxIsr +%d lần (%.1f /s)" % (d_isr, d_isr / (dt_us / 1e6)))
    return "\n".join(L)


def candump_tail(path, seconds=3.0):
    """3 s cuối của file candump trên Jetson, giải mã bằng can/vehicle.dbc (cần cantools trên laptop)."""
    import cantools
    db = cantools.database.load_file(str(REPO / "can" / "vehicle.dbc"))
    # LC_ALL=C: locale Jetson dùng dấu phẩy thập phân -> awk cắt mất phần lẻ của mốc thời gian
    cmd = ('export LC_ALL=C; F=%s; L=$(tail -n 1 $F | sed -E "s/^ *\\(([0-9.]+)\\).*/\\1/"); '
           'tail -n 900 $F | awk -v L=$L -v S=%s \'{t=substr($1,2,length($1)-2); if (L-t<=S) print}\'') % (path, seconds)
    out = subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8", JETSON, cmd],
                         capture_output=True, text=True, timeout=30).stdout
    last, count = {}, {}
    for line in out.splitlines():
        p = line.split()     # (mốc) can0 ID [DLC] byte...
        if len(p) < 4:
            continue
        cid = int(p[2], 16)
        last[cid] = bytes(int(b, 16) for b in p[4:])
        count[cid] = count.get(cid, 0) + 1
    for cid in (0x080, 0x300):
        count.setdefault(cid, 0)   # in cả số 0 để thấy ngay node nào đang tắt
    r = ["candump %.0f s cuối: " % seconds + "  ".join("%03X:%d" % (k, count[k]) for k in sorted(count))]
    for cid in sorted(last):
        try:
            sig = db.decode_message(cid, last[cid], decode_choices=True)
            r.append("  %03X %s" % (cid, "  ".join("%s=%s" % kv for kv in sig.items())))
        except Exception as e:   # khung lạ hoặc sai DLC: in thô
            r.append("  %03X thô %s (%s)" % (cid, last[cid].hex(" "), e.__class__.__name__))
    return "\n".join(r)


def main():
    ap = argparse.ArgumentParser(description="Đọc g_ecu1 của ECU1 qua ST-Link HOTPLUG (chỉ đọc)")
    ap.add_argument("label", nargs="?", default="", help="nhãn bước test, in ở đầu")
    ap.add_argument("--addr", type=lambda s: int(s, 0), default=ADDR_DEFAULT)
    ap.add_argument("--len", type=lambda s: int(s, 0), default=LEN_DEFAULT)
    ap.add_argument("--interval", type=float, default=0.0, help="đọc lần 2 sau N giây (tải CPU, kiểm TIM2)")
    ap.add_argument("--candump", metavar="FILE_TREN_JETSON", help="thêm 3 s cuối log candump")
    ap.add_argument("--from-file", metavar="FILE", help="giải mã kết quả -r32 đã lưu, không đọc board")
    ap.add_argument("--raw", action="store_true", help="in cả kết quả gốc của STM32_Programmer_CLI")
    a = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")   # console Windows mặc định cp1252

    print("=== %s  %s" % (time.strftime("%H:%M:%S"), a.label))
    if a.from_file:
        g = to_struct(parse_cli(Path(a.from_file).read_text(encoding="utf-8", errors="replace"), a.addr))
        print(decode(g))
        return
    words, text = read_board(a.addr, a.len)
    if a.raw:
        print(text)
    g0 = to_struct(words)
    print(decode(g0))
    if a.interval > 0 and g0.get("magic") == ECU1_MAGIC:
        t0 = time.monotonic()
        time.sleep(a.interval)
        words, text = read_board(a.addr, a.len)
        g1 = to_struct(words)
        print("--- lần 2, %s" % time.strftime("%H:%M:%S"))
        print(decode(g1))
        print(compare(g0, g1, time.monotonic() - t0))
    if a.candump:
        print(candump_tail(a.candump))


if __name__ == "__main__":
    main()
