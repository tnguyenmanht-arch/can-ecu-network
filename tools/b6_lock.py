#!/usr/bin/env python3
"""Buổi 6 (E9): client WebSocket GỬI lệnh khoá qua gateway và ghi mọi gói nhận được. Chạy TRÊN JETSON.

Đi đúng đường của app: client -> gateway (ws://127.0.0.1:8765) -> 0x500 trên bus. Script không mở
socket CAN, không tự gửi khung nào; mọi khung lên bus đều do gateway gửi (và gateway chỉ được gửi
0x500-0x5FF).

Pha A (xe phải đứng yên, VehicleSpeed = 0; không thì dừng, mã 2):
  A1  8 lệnh phải bị gateway CHẶN (ID ngoài 0x500-0x5FF: Pedal 0x080, VehSpeed, LockStatus, Battery;
      JSON hỏng; sai version; value sai; cmd_seq âm), cách nhau 1 s.
  A2  40 lệnh hợp lệ lock, lock, unlock, unlock... cmd_seq 1..40 (counter = cmd_seq % 15, qua 14 -> 0
      hai lần), cách nhau 0,5 s -> Done / AlreadyInState xen kẽ.
  A3  gửi lại cmd_seq 40 với value ngược -> ECU3 phải bỏ qua (counter trùng lần trước); rồi cmd_seq 41
      unlock -> Done. Kết thúc pha A ở trạng thái Unlocked.
Pha B (Thắng lái, mỗi bước chờ tối đa 120 s, quá thì bỏ các bước sau):
  B1  chờ VehicleSpeed > 15 (ECU3 tự khoá, LockSource = AutoSpeed); tới > 20 km/h gửi unlock -> Rejected
  B2  chờ VehicleSpeed < 5 rồi gửi unlock -> Done (mở được khi chậm)
  B3  chờ VehicleSpeed > 15 lần hai -> tự khoá lần hai (đã xuống dưới 10 km/h)
  B4  chờ VehicleSpeed < 1 -> hết
Ghi: <ws_log> mỗi dòng "<time.time()> <JSON>"; <send_csv> các lệnh đã gửi (t, pha, cmd_seq, value, text).
  ~/can-hmi-gateway/.venv/bin/python b6_lock.py ws://127.0.0.1:8765 ws.log sends.csv [B]
Tham số thứ 4 = B: bỏ pha A, đầu pha B gửi 1 lệnh unlock lúc đứng yên (cmd_seq 42) để chắc chắn đang mở,
rồi chạy B1-B4 với cmd_seq 43, 44.
"""
import asyncio
import csv
import json
import sys
import time

from websockets.asyncio.client import connect

BLOCKED = [
    ("chan_pedal_0x080", '{"version":1,"cmd":"Pedal","AccelPedal_pct":100,"data":"DEADBEEF"}'),
    ("chan_vehspeed_0x100", '{"version":1,"cmd":"VehSpeed","VehicleSpeed":200}'),
    ("chan_lockstatus_0x310", '{"version":1,"cmd":"LockStatus","LockState":0}'),
    ("chan_battery_0x400", '{"version":1,"cmd":"Battery"}'),
    ("chan_json_hong", '{"version":1,"cmd":"LockCommand",'),
    ("chan_version_2", '{"version":2,"cmd":"LockCommand","value":"unlock","cmd_seq":5}'),
    ("chan_value_open", '{"version":1,"cmd":"LockCommand","value":"open","cmd_seq":5}'),
    ("chan_seq_am", '{"version":1,"cmd":"LockCommand","value":"unlock","cmd_seq":-1}'),
]


class Run:
    def __init__(self, ws, wsf, sw):
        self.ws, self.wsf, self.sw = ws, wsf, sw
        self.speed = None          # VehicleSpeed mới nhất (None nếu null / SNA)
        self.t_pkt = 0.0

    async def reader(self):
        async for msg in self.ws:
            t = time.time()
            self.wsf.write("%.6f %s\n" % (t, msg))
            try:
                v = json.loads(msg).get("signals", {}).get("VehicleSpeed")
                self.speed = float(v) if isinstance(v, (int, float)) else None
            except (ValueError, AttributeError):
                pass
            self.t_pkt = t

    async def send(self, phase, text, seq="", value=""):
        t = time.time()
        await self.ws.send(text)
        self.sw.writerow(["%.6f" % t, phase, seq, value, text])
        print("%.3f %-22s %s" % (t, phase, text), flush=True)

    async def lock(self, phase, value, seq):
        txt = json.dumps({"version": 1, "cmd": "LockCommand", "value": value, "cmd_seq": seq})
        await self.send(phase, txt, seq, value)

    async def wait_speed(self, cond, label, timeout=120.0):
        t_end = time.monotonic() + timeout
        print("# chờ %s ..." % label, flush=True)
        while time.monotonic() < t_end:
            if self.speed is not None and cond(self.speed):
                print("# %s: VehicleSpeed = %.2f" % (label, self.speed), flush=True)
                return True
            await asyncio.sleep(0.02)
        print("# HẾT GIỜ chờ %s (VehicleSpeed = %s) -> bỏ các bước sau" % (label, self.speed), flush=True)
        return False


async def main(url, ws_path, send_path, mode="AB"):
    with open(ws_path, "w", buffering=1) as wsf, open(send_path, "w", newline="", buffering=1) as sf:
        sw = csv.writer(sf)
        sw.writerow(["t", "phase", "cmd_seq", "value", "text"])
        async with connect(url, compression=None, max_size=None) as ws:
            r = Run(ws, wsf, sw)
            rd = asyncio.create_task(r.reader())
            await asyncio.sleep(1.5)
            # pha A cần đứng yên; chỉ pha B: < 10 km/h là đủ (lệnh mở B0 không bị Rejected, B-07 vượt 15 km/h hợp lệ)
            if r.speed is None or r.speed > (10.0 if mode == "B" else 0.0):
                print("# DỪNG: xe không đứng yên (VehicleSpeed = %s), không gửi gì" % r.speed, flush=True)
                rd.cancel()
                return 2
            seq = 42
            if mode == "B":
                await r.lock("B0_mo_truoc", "unlock", seq); seq += 1
                await asyncio.sleep(1.0)
                print("# Thắng lái: > 20 km/h, rồi < 5 km/h, rồi > 15 km/h, rồi dừng", flush=True)
            # A1: lệnh phải bị chặn
            for name, text in (BLOCKED if mode != "B" else []):
                await r.send(name, text)
                await asyncio.sleep(1.0)
            # A2: 40 lệnh hợp lệ
            pattern = ["lock", "lock", "unlock", "unlock"]
            if mode != "B":
                for sq in range(1, 41):
                    await r.lock("A2", pattern[(sq - 1) % 4], sq)
                    await asyncio.sleep(0.5)
                # A3: trùng counter -> bỏ qua; rồi lệnh mới
                await r.lock("A3_trung_counter", "lock", 40)
                await asyncio.sleep(1.0)
                await r.lock("A3_moi", "unlock", 41)
                await asyncio.sleep(1.0)
            # Pha B: Thắng lái
            ok = await r.wait_speed(lambda v: v > 20.0, "B1 > 20 km/h", 180.0)
            if ok:
                await r.lock("B1_mo_khi_nhanh", "unlock", seq); seq += 1
                await asyncio.sleep(0.5)
                ok = await r.wait_speed(lambda v: v < 5.0, "B2 < 5 km/h")
            if ok:
                await r.lock("B2_mo_khi_cham", "unlock", seq); seq += 1
                await asyncio.sleep(0.5)
                ok = await r.wait_speed(lambda v: v > 15.0, "B3 > 15 km/h lần hai")
            if ok:
                await asyncio.sleep(1.0)
                await r.wait_speed(lambda v: v < 1.0, "B4 dừng")
            await asyncio.sleep(1.0)
            rd.cancel()
    return 0


if __name__ == "__main__":
    try:
        sys.exit(asyncio.run(main(*sys.argv[1:5])))
    except KeyboardInterrupt:
        sys.exit(130)
