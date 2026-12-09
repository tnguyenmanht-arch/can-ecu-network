#!/usr/bin/env python3
"""E4 (+ E5): Jetson GỬI khung 0x080 Pedal thay ECU2 để đo trễ ga -> VehicleSpeed. Chạy TRÊN JETSON.

⚠️ Script này GỬI KHUNG lên bus và điều khiển mô hình xe của ECU1. Chỉ chạy khi Thắng đã xác nhận
   ở lượt ngay trước, ECU2 đã tắt (script tự kiểm 3 s không có 0x080 trước khi gửi, còn thì thoát).
Chỉ gửi đúng một ID: 0x080 (DLC 8, Gear = D). Không đụng gateway.

Các pha:
  0. Nghe 3 s: còn 0x080 trên bus (ECU2 chưa tắt) -> thoát mã 2, KHÔNG gửi gì.
  A. Gửi ga 0 + Brake 1 mỗi 20 ms, chờ 0x110 IgnitionOn = 1 và ReadyState = 1 (Thắng bấm K1).
     Nếu ECU1 đã READY sẵn thì đi tiếp luôn (bấm K1 lúc đứng yên sẽ TẮT READY).
  B. Nhả phanh, N bước ga luân phiên 0 % <-> CAO % (mặc định 60 %). Mỗi bước giữ ngẫu nhiên
     0,20–0,30 s; khung đổi ga gửi ngay lúc đổi (lệch pha ngẫu nhiên so với Task_10ms của ECU1),
     sau đó tiếp tục nhịp 20 ms. Ga 0 <-> 60 % đổi gia tốc 1,8 m/s² -> độ dốc VehicleSpeed đổi
     ~6,5 đơn vị 0,01 km/h mỗi lượt 10 ms, đủ để b2_analyze.py nhận ra khung 0x100 đầu tiên phản ánh.
     Tốc độ tự cân bằng quanh ~90 km/h (cản gió); vượt 130 km/h thì dừng sang pha C.
  C. (luôn chạy, kể cả khi Ctrl-C / SIGTERM / SIGHUP / lỗi) ga 0 + Brake 1 tới khi VehicleSpeed = 0
     (tối đa 15 s), rồi DỪNG GỬI hẳn. ECU1 sau đó báo PedalLost (đúng, ECU2 vẫn tắt).

Ghi CSV: bước, giờ gửi (time.time(), cùng đồng hồ với candump), ga thô, tốc độ đọc được trước bước.
"""
import argparse
import random
import signal
import socket
import struct
import sys
import time

CAN_FMT = "=IB3x8s"           # struct can_frame của SocketCAN
ID_PEDAL, ID_SPEED, ID_STATUS = 0x080, 0x100, 0x110
GEAR_D = 3
PERIOD = 0.020                # chu kỳ 0x080 theo DBC
V_ABORT_KMH = 130.0


class Stop(Exception):
    pass


def _on_signal(signum, frame):
    raise Stop("tín hiệu %d" % signum)


class PedalSim:
    def __init__(self, ifname):
        self.sock = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
        # Chỉ nhận 0x080 (kiểm ECU2 còn gửi), 0x100, 0x110. Khung mình gửi không quay về socket này.
        filt = struct.pack("=6I", ID_PEDAL, 0x7FF, ID_SPEED, 0x7FF, ID_STATUS, 0x7FF)
        self.sock.setsockopt(socket.SOL_CAN_RAW, socket.CAN_RAW_FILTER, filt)
        self.sock.bind((ifname,))
        self.sock.setblocking(False)
        self.speed = None      # km/h, từ 0x100
        self.ign = None
        self.ready = None
        self.n_pedal_rx = 0    # số khung 0x080 của node khác
        self.accel = 0         # thô, 0,5 %/bit
        self.brake = 1
        self.gear = GEAR_D     # e7_inject.py đổi sang 7 (SNA) / 5 (ngoài dải) để tiêm lỗi
        self.dlc = 8           # e7_inject.py đổi sang 4 (khung ngắn hơn DBC)
        self.sending = False
        self.next_tx = 0.0
        self.tx_ok = 0
        self.tx_err = 0

    def poll(self):
        while True:
            try:
                raw = self.sock.recv(16)
            except BlockingIOError:
                return
            cid, dlc, data = struct.unpack(CAN_FMT, raw)
            cid &= 0x1FFFFFFF
            if cid == ID_PEDAL:
                self.n_pedal_rx += 1
            elif cid == ID_SPEED and dlc >= 2:
                self.speed = (data[0] | (data[1] << 8)) * 0.01
            elif cid == ID_STATUS and dlc >= 1:
                self.ign = data[0] & 1
                self.ready = (data[0] >> 1) & 1

    def _tx(self):
        data = bytes([self.accel, self.brake, self.gear, 0, 0, 0, 0, 0])
        try:
            # struct can_frame luôn 8 byte dữ liệu; can_dlc quyết định số byte thật ra bus
            self.sock.send(struct.pack(CAN_FMT, ID_PEDAL, self.dlc, data))
            self.tx_ok += 1
        except OSError:
            self.tx_err += 1   # hàng đợi gửi đầy (bus có vấn đề): đếm, không dừng

    def send_now(self):
        """Gửi ngay khung với giá trị hiện tại, nhịp 20 ms tính lại từ đây. Trả giờ gửi (time.time())."""
        t = time.time()
        self._tx()
        self.next_tx = time.monotonic() + PERIOD
        self.sending = True
        return t

    def run(self, seconds, until=None):
        """Giữ nhịp 20 ms trong `seconds` giây hoặc tới khi until() đúng. Trả True nếu until() đúng."""
        end = time.monotonic() + seconds
        while True:
            now = time.monotonic()
            self.poll()
            if until is not None and until():
                return True
            if now >= end:
                return False
            if self.sending and now >= self.next_tx:
                self._tx()
                self.next_tx += PERIOD
                if self.next_tx < now:            # bị trễ (máy bận): bắt lại nhịp, không gửi dồn
                    self.next_tx = now + PERIOD
            time.sleep(0.0005)


def main():
    ap = argparse.ArgumentParser(description="E4: Jetson gửi 0x080 thay ECU2 (CHỈ khi Thắng đã xác nhận)")
    ap.add_argument("--if", dest="ifname", default="can0")
    ap.add_argument("--steps", type=int, default=1000)
    ap.add_argument("--high", type=float, default=60.0, help="ga mức cao, %% (mặc định 60)")
    ap.add_argument("--hold-min", type=float, default=0.20)
    ap.add_argument("--hold-max", type=float, default=0.30)
    ap.add_argument("--ready-timeout", type=float, default=300.0, help="chờ READY tối đa, giây")
    ap.add_argument("--seed", type=int, default=20261209)
    ap.add_argument("--out", required=True, help="file CSV ghi từng bước")
    a = ap.parse_args()

    for s in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
        signal.signal(s, _on_signal)
    rnd = random.Random(a.seed)
    high_raw = int(round(a.high * 2))
    assert 0 < high_raw <= 200
    sim = PedalSim(a.ifname)
    rc = 0
    done = 0

    # ---- Pha 0: ECU2 phải im
    sim.run(3.0)
    if sim.n_pedal_rx:
        print("DUNG: con %d khung 0x080 trong 3 s (ECU2 chua tat). KHONG gui gi." % sim.n_pedal_rx, flush=True)
        return 2
    print("Pha 0: 3 s khong co 0x080. IGN=%s READY=%s toc do=%s" % (sim.ign, sim.ready, sim.speed), flush=True)

    f = open(a.out, "w", buffering=1)
    f.write("step,t_send,accel_raw,speed_before_kmh\n")
    try:
        # ---- Pha A: phanh, chờ READY
        sim.accel, sim.brake = 0, 1
        t0 = sim.send_now()
        print("Pha A: gui ga 0 + Brake 1 tu %.3f. Cho READY (K1)..." % t0, flush=True)
        if not sim.run(a.ready_timeout, until=lambda: sim.ign == 1 and sim.ready == 1):
            print("DUNG: qua %.0f s chua READY (IGN=%s READY=%s)" % (a.ready_timeout, sim.ign, sim.ready), flush=True)
            return 3
        print("READY luc %.3f" % time.time(), flush=True)
        sim.run(1.0)
        sim.run(15.0, until=lambda: sim.speed == 0.0)
        # ---- Pha B: nhả phanh, bước ga
        sim.brake = 0
        sim.send_now()
        sim.run(0.5)
        print("Pha B: %d buoc ga 0 <-> %.1f %%" % (a.steps, a.high), flush=True)
        for i in range(a.steps):
            if sim.speed is not None and sim.speed > V_ABORT_KMH:
                print("DUNG: toc do %.1f km/h > %.0f" % (sim.speed, V_ABORT_KMH), flush=True)
                rc = 4
                break
            if sim.ready != 1:
                print("CANH BAO: ECU1 mat READY o buoc %d" % i, flush=True)
            v = sim.speed
            sim.accel = high_raw if i % 2 == 0 else 0
            t = sim.send_now()
            f.write("%d,%.6f,%d,%s\n" % (i, t, sim.accel, "" if v is None else "%.2f" % v))
            done = i + 1
            sim.run(rnd.uniform(a.hold_min, a.hold_max))
            if done % 100 == 0:
                print("  %d buoc, toc do %.2f km/h, tx loi %d" % (done, sim.speed or 0, sim.tx_err), flush=True)
    except Stop as e:
        print("Dung giua chung: %s" % e, flush=True)
        rc = 5
    finally:
        # ---- Pha C: luôn về ga 0 + phanh tới khi dừng xe, rồi thôi gửi
        for s in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            signal.signal(s, signal.SIG_IGN)
        if sim.sending:
            sim.accel, sim.brake = 0, 1
            sim.send_now()
            stopped = sim.run(15.0, until=lambda: sim.speed == 0.0)
            sim.run(0.5)
            print("Pha C: ga 0 + Brake 1, toc do %s km/h (%s). Thoi gui." %
                  (sim.speed, "da dung" if stopped else "CHUA VE 0 sau 15 s"), flush=True)
        f.close()
        print("Tong: %d buoc, %d khung gui, %d loi gui" % (done, sim.tx_ok, sim.tx_err), flush=True)
    return rc


if __name__ == "__main__":
    sys.exit(main())
