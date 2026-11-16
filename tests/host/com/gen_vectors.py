"""
gen_vectors.py — Sinh vector "trọng tài" cho unit test COM bằng cantools (độc lập với Com.c).
Chạy:  python tests/host/com/gen_vectors.py > tests/host/com/golden_vectors.h
Cần:   pip install cantools
Ý tưởng: cantools là bộ mã hoá DBC chuẩn mà nhiều người dùng; nếu Com.c đóng gói ra đúng
từng byte như cantools thì vị trí bit / dấu / thứ tự byte của Com.c là đúng.
"""
import os
import cantools

DBC = os.path.join(os.path.dirname(__file__), "..", "..", "..", "can", "vehicle.dbc")
db = cantools.database.load_file(DBC)


def c_bytes(name, data):
    return "static const uint8_t %s[8] = {%s};" % (name, ", ".join("0x%02X" % b for b in data))


cases = [
    # tên mảng C, message, tín hiệu (giá trị VẬT LÝ theo DBC)
    ("GOLD_PEDAL_37_BRAKE_D", "Pedal", {"AccelPedal_pct": 37.0, "Brake": 1, "Gear": 3}),
    ("GOLD_PEDAL_SNA", "Pedal", {"AccelPedal_pct": 255 * 0.5, "Brake": 0, "Gear": 7}),
    ("GOLD_VEHSPEED_REV", "VehSpeed", {"VehicleSpeed": 12.34, "MotorRpm": -1500, "GearActual": 1}),
    ("GOLD_VEHSPEED_SNA", "VehSpeed", {"VehicleSpeed": 655.35, "MotorRpm": -32768, "GearActual": 7}),
    ("GOLD_BODY_DOOR_LOW", "BodyStatus", {"DoorFL": 1, "DoorFR": 0, "DoorRL": 0, "DoorRR": 0,
                                         "TurnLeft": 0, "TurnRight": 0, "Headlight": 1}),
    # dùng cho unit test RTE của ECU3 (tests/host/rte)
    ("GOLD_LOCKCMD_LOCK_5", "LockCommand", {"LockReq": 1, "LockCmdCounter": 5}),
    ("GOLD_LOCKSTATUS_LOCKED_5", "LockStatus", {"LockState": 1, "LockSource": 0,
                                              "LockCmdCounterEcho": 5, "LockCmdResult": 0}),
]

print("/* golden_vectors.h — SINH TỰ ĐỘNG bởi gen_vectors.py (cantools %s) từ can/vehicle.dbc. Không sửa tay. */"
      % cantools.__version__)
print("#ifndef GOLDEN_VECTORS_H\n#define GOLDEN_VECTORS_H\n#include <stdint.h>\n")
for cname, msg, sigs in cases:
    m = db.get_message_by_name(msg)
    data = m.encode(sigs, strict=False, padding=False)
    data = bytes(data) + bytes(8 - len(data))
    print("/* %s: %s */" % (msg, ", ".join("%s=%s" % kv for kv in sigs.items())))
    print(c_bytes(cname, data))
print("\n#endif")
