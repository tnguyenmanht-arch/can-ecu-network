"""
gen_allmsg.py — Sinh vector "trọng tài" cantools cho UT-01 đầy đủ: MỌI tín hiệu của 7 khung DBC 1.0.

    pip install cantools==45.1.0
    python tests/host/com_allmsg/gen_allmsg.py          # ghi vectors_<ecu>.h cạnh file này

Ý tưởng: dùng chính bảng COM comgen sinh cho từng ECU (ecu*/gen). Tín hiệu một ECU GỬI thì kiểm
đóng gói (Com_SendSignal -> byte gửi đi phải khớp cantools.encode); tín hiệu một ECU NHẬN thì kiểm
bóc tách (byte do cantools mã hoá -> Com_ReceiveSignal phải ra đúng giá trị thô). Chiều gửi/nhận lấy
thẳng từ DBC (senders / receivers), không chép logic của comgen.

Mỗi message có các bộ giá trị THÔ (raw, như trên dây):
  min  : nhỏ nhất theo số bit (có dấu: -2^(n-1))      max : lớn nhất theo số bit
  sna  : giá trị SNA (VAL_) nếu tín hiệu có, còn lại lấy max
  r0..r3 : ngẫu nhiên trong dải bit, seed cố định (chạy lại ra y hệt)
Dùng dải theo SỐ BIT (không theo [min|max] vật lý của DBC) để thử hết các bit của từng tín hiệu.

Cuối cùng kiểm phủ: mọi tín hiệu của mọi message phải được kiểm ít nhất một lần (đóng gói hoặc
bóc tách), không thì báo lỗi và trả mã 1.
"""
import os
import random
import sys

import cantools

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
DBC = os.path.join(REPO, "can", "vehicle.dbc")
ECUS = ["ECU1_VCU", "ECU2_Pedal", "ECU3_Body"]
N_RANDOM = 4


def raw_range(s):
    if s.is_signed:
        return -(1 << (s.length - 1)), (1 << (s.length - 1)) - 1
    return 0, (1 << s.length) - 1


def sna_raw(s):
    if s.choices:
        for value, label in s.choices.items():
            if str(label) == "SNA":
                return int(value)
    return None


def value_sets(msg, rng):
    """Danh sách (tên bộ, {tín hiệu: thô}) cho một message."""
    sets = []
    sets.append(("min", {s.name: raw_range(s)[0] for s in msg.signals}))
    sets.append(("max", {s.name: raw_range(s)[1] for s in msg.signals}))
    sna = {}
    for s in msg.signals:
        v = sna_raw(s)
        sna[s.name] = v if v is not None else raw_range(s)[1]
    sets.append(("sna", sna))
    for k in range(N_RANDOM):
        sets.append(("r%d" % k, {s.name: rng.randint(*raw_range(s)) for s in msg.signals}))
    return sets


def c_bytes(data):
    return "{ " + ", ".join("0x%02X" % b for b in data) + " }"


def gen_ecu(db, ecu, covered):
    rng = random.Random(20261209)      # seed cố định
    tx_cases, rx_cases = [], []
    for msg in sorted(db.messages, key=lambda m: m.frame_id):
        if ecu in msg.senders:
            sigs = list(msg.signals)
            direction = "TX"
        else:
            sigs = [s for s in msg.signals if ecu in s.receivers]
            direction = "RX"
        if not sigs:
            continue
        for set_name, raw in value_sets(msg, rng):
            data = msg.encode(raw, scaling=False, strict=False)
            # Bóc tách lại bằng cantools: giá trị thô đúng như trên dây (cắt theo số bit, có dấu)
            back = msg.decode(data, scaling=False, decode_choices=False)
            entry = (msg, set_name, data, [(s.name, int(back[s.name])) for s in sigs])
            (tx_cases if direction == "TX" else rx_cases).append(entry)
        for s in sigs:
            covered.setdefault((msg.name, s.name), set()).add("%s %s" % (ecu, direction))
    return tx_cases, rx_cases


def write_header(ecu, tx_cases, rx_cases):
    out = []
    out.append("/* vectors_%s.h — SINH TỰ ĐỘNG bởi gen_allmsg.py (cantools %s) từ can/vehicle.dbc. Không sửa tay. */\n"
               % (ecu, cantools.__version__))
    out.append("#ifndef VECTORS_H\n#define VECTORS_H\n\n#include \"allmsg_types.h\"\n\n")
    out.append("#define VEC_ECU_NAME \"%s\"\n\n" % ecu)
    for kind, cases in (("TX", tx_cases), ("RX", rx_cases)):
        out.append("static const AllMsgCase VEC_%s[] = {\n" % kind)
        for msg, set_name, data, sigs in cases:
            sig_txt = ", ".join("{ COM_SIG_%s, %d }" % (n, v) for n, v in sigs)
            out.append("    { 0x%03XU, \"%s/%s\", %s, %du, { %s } },\n"
                       % (msg.frame_id, msg.name, set_name, c_bytes(data), len(sigs), sig_txt))
        if not cases:
            out.append("    { 0U, \"(khong co)\", { 0 }, 0u, { { 0, 0 } } },\n")
        out.append("};\n#define VEC_%s_COUNT %du\n\n" % (kind, len(cases)))
    out.append("#endif /* VECTORS_H */\n")
    path = os.path.join(HERE, "vectors_%s.h" % ecu.lower())
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(out))
    return path


def main():
    db = cantools.database.load_file(DBC, strict=True)
    covered = {}
    for ecu in ECUS:
        tx_cases, rx_cases = gen_ecu(db, ecu, covered)
        path = write_header(ecu, tx_cases, rx_cases)
        print("ghi %s: %d ca dong goi, %d ca boc tach" % (os.path.relpath(path, REPO), len(tx_cases), len(rx_cases)))

    missing = []
    print("\nPhu tin hieu (message.tin hieu: ECU va chieu kiem):")
    for msg in sorted(db.messages, key=lambda m: m.frame_id):
        for s in msg.signals:
            where = covered.get((msg.name, s.name))
            print("  0x%03X %-12s %-20s %s" % (msg.frame_id, msg.name, s.name,
                                             ", ".join(sorted(where)) if where else "KHONG PHU"))
            if not where:
                missing.append("%s.%s" % (msg.name, s.name))
    n_sig = sum(len(m.signals) for m in db.messages)
    print("\n%d message, %d tin hieu, %d chua phu" % (len(db.messages), n_sig, len(missing)))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
