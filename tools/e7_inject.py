#!/usr/bin/env python3
"""E7 (buổi 4): Jetson GỬI 0x080 thay ECU2, tiêm khung lỗi xen giữa khung đúng. Chạy TRÊN JETSON.

⚠️ GỬI KHUNG lên bus, điều khiển mô hình xe ECU1. Chỉ chạy khi Thắng đã xác nhận ở lượt ngay trước,
   ECU2 đã tắt (tự kiểm 3 s không có 0x080, còn thì thoát mã 2, KHÔNG gửi gì). Chỉ gửi ID 0x080.
Dùng lại PedalSim của e4_ecu2_sim.py (cùng thư mục): nhịp 20 ms, pha C luôn chạy khi kết thúc / bị ngắt.

Mỗi pha giữ nguyên một kiểu khung trong vài giây (bảng PHASES). "chua_ve0" = gửi lại ga 30 % NGAY sau
khung lỗi, chưa qua ga 0 -> theo V-08 ga KHÔNG được có tác dụng; sau đó ga 0 một lúc rồi ga 30 % thì
ga có tác dụng lại. Ghi CSV giờ bắt đầu từng pha (time.time(), cùng đồng hồ với candump).
"""
import argparse
import signal
import sys
import time

from e4_ecu2_sim import GEAR_D, PedalSim, Stop, _on_signal

G30 = 60       # ga 30 % (thô 0,5 %/bit)
# (tên, ga thô, brake, số, DLC, giây, mong đợi)
PHASES = [
    ("hop_le_ga0",           0,   0, GEAR_D, 8, 1.0, "nap lai ga"),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 5.0, "tang toc"),
    ("dlc4",                 G30, 0, GEAR_D, 4, 5.0, "CanIf bo (rxDlcError), PedalLost 1, xe troi"),
    ("hop_le_ga30_chua_ve0", G30, 0, GEAR_D, 8, 3.0, "PedalLost 0, ga KHONG tac dung (chua ve 0)"),
    ("hop_le_ga0",           0,   0, GEAR_D, 8, 1.0, "nap lai ga"),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 4.0, "tang toc lai"),
    ("ga_sna_255",           255, 0, GEAR_D, 8, 4.0, "ga = 0, xe troi, PedalLost 0, gateway \"SNA\""),
    ("hop_le_ga30_chua_ve0", G30, 0, GEAR_D, 8, 3.0, "ga KHONG tac dung"),
    ("hop_le_ga0",           0,   0, GEAR_D, 8, 1.0, "nap lai ga"),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 4.0, "tang toc lai"),
    ("ga_ngoai_dai_220",     220, 0, GEAR_D, 8, 4.0, "ga = 0, xe troi"),
    ("hop_le_ga30_chua_ve0", G30, 0, GEAR_D, 8, 3.0, "ga KHONG tac dung"),
    ("hop_le_ga0",           0,   0, GEAR_D, 8, 1.0, "nap lai ga"),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 4.0, "tang toc lai"),
    ("so_sna_7",             G30, 0, 7,      8, 4.0, "GearActual giu D, ga van tac dung, gateway Gear \"SNA\""),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 2.0, ""),
    ("so_ngoai_dai_5",       G30, 0, 5,      8, 4.0, "GearActual giu D"),
    ("hop_le_ga30",          G30, 0, GEAR_D, 8, 2.0, ""),
]


def main():
    ap = argparse.ArgumentParser(description="E7: Jetson tiêm khung 0x080 lỗi (CHỈ khi Thắng đã xác nhận)")
    ap.add_argument("--if", dest="ifname", default="can0")
    ap.add_argument("--ready-timeout", type=float, default=300.0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    for s in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
        signal.signal(s, _on_signal)
    sim = PedalSim(a.ifname)
    rc = 0

    sim.run(3.0)
    if sim.n_pedal_rx:
        print("DUNG: con %d khung 0x080 trong 3 s (ECU2 chua tat). KHONG gui gi." % sim.n_pedal_rx, flush=True)
        return 2
    print("Pha 0: 3 s khong co 0x080. IGN=%s READY=%s toc do=%s" % (sim.ign, sim.ready, sim.speed), flush=True)

    f = open(a.out, "w", buffering=1)
    f.write("phase,name,t_start,accel_raw,brake,gear,dlc,seconds,expect\n")
    try:
        sim.accel, sim.brake = 0, 1
        sim.send_now()
        print("Pha A: ga 0 + Brake 1, cho READY...", flush=True)
        if not sim.run(a.ready_timeout, until=lambda: sim.ign == 1 and sim.ready == 1):
            print("DUNG: chua READY (IGN=%s READY=%s)" % (sim.ign, sim.ready), flush=True)
            return 3
        sim.run(1.0)
        sim.run(15.0, until=lambda: sim.speed == 0.0)
        for k, (name, acc, brk, gear, dlc, sec, exp) in enumerate(PHASES):
            sim.accel, sim.brake, sim.gear, sim.dlc = acc, brk, gear, dlc
            t = sim.send_now()
            f.write("%d,%s,%.6f,%d,%d,%d,%d,%.1f,%s\n" % (k, name, t, acc, brk, gear, dlc, sec, exp))
            print("%s  pha %2d %-22s ga %3d so %d DLC %d  (%s)  toc do %.2f" % (
                time.strftime("%H:%M:%S"), k, name, acc, gear, dlc, exp, sim.speed or 0), flush=True)
            sim.run(sec)
    except Stop as e:
        print("Dung giua chung: %s" % e, flush=True)
        rc = 5
    finally:
        for s in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            signal.signal(s, signal.SIG_IGN)
        if sim.sending:
            sim.accel, sim.brake, sim.gear, sim.dlc = 0, 1, GEAR_D, 8
            sim.send_now()
            stopped = sim.run(15.0, until=lambda: sim.speed == 0.0)
            sim.run(0.5)
            print("Pha C: ga 0 + Brake 1, toc do %s km/h (%s). Thoi gui." %
                  (sim.speed, "da dung" if stopped else "CHUA VE 0 sau 15 s"), flush=True)
        f.close()
        print("Tong: %d khung gui, %d loi gui" % (sim.tx_ok, sim.tx_err), flush=True)
    return rc


if __name__ == "__main__":
    sys.exit(main())
