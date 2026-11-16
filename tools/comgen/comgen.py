#!/usr/bin/env python3
"""
comgen.py — Sinh bảng cấu hình COM / CanIf và lớp RTE cho MỘT ECU từ can/vehicle.dbc.

    python tools/comgen/comgen.py --ecu ECU2_Pedal            # sinh vào ecu2_pedal/gen/
    python tools/comgen/comgen.py --ecu ECU2_Pedal --check    # chỉ kiểm gen/ có khớp DBC không

Sinh 4 file (cùng thư mục <ecu>/gen/):
    Com_Cfg.h, Com_Cfg.c   bảng tín hiệu + PDU gửi/nhận cho bsw/com/Com.c
    CanIf_Cfg.c            bảng PDU <-> CAN ID cho bsw/canif/CanIf.c
    Rte_<ECU>.h            Rte_Write_<tín hiệu> / Rte_Read_<tín hiệu> cho SWC

Quy tắc đọc DBC (giống hệt khi viết tay ecu2_pedal/cfg/):
    PDU gửi  = message có ECU này là bên gửi (BO_ ... <ECU>), xếp theo CAN ID tăng dần
    PDU nhận = message do ECU khác gửi mà có ít nhất 1 tín hiệu ECU này nhận, xếp theo CAN ID
    Tín hiệu gửi = mọi tín hiệu của PDU gửi; tín hiệu nhận = chỉ tín hiệu có ECU này trong danh sách nhận
    startBit/bitLength/isSigned lấy từ "start|len@1+/-"; initRaw = giá trị "SNA" trong VAL_ nếu có, không thì 0
    sendType/cycle/minDelay = GenMsgSendType / GenMsgCycleTime / GenMsgDelayTime; timeout = GenMsgTimeoutTime

--check (câu tự kiểm 5.4): sửa DBC mà quên chạy comgen thì bảng trong gen/ lệch DBC.
--check sinh lại trong bộ nhớ, so với file trên đĩa (bỏ qua khác biệt CRLF/LF), lệch thì báo
file nào và trả mã 1 để script build dừng lại.

Cần: pip install cantools
"""
import argparse
import hashlib
import os
import sys

import cantools

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DBC_PATH = os.path.join(REPO, "can", "vehicle.dbc")
SEND_TYPE = {"Cyclic": "COM_SEND_CYCLIC",
             "CyclicAndOnChange": "COM_SEND_CYCLIC_ON_CHANGE",
             "Event": "COM_SEND_EVENT"}


class ComgenError(Exception):
    pass


# ----------------------------------------------------------------------------- đọc DBC

def dbc_attr(message, name, db):
    """Giá trị thuộc tính BA_ của message, không có thì lấy mặc định BA_DEF_DEF_."""
    attrs = message.dbc.attributes if message.dbc else {}
    if name in attrs:
        return attrs[name].value
    definition = db.dbc.attribute_definitions.get(name)
    return definition.default_value if definition is not None else 0


def sna_raw(signal):
    """Giá trị thô của SNA (theo VAL_), cắt theo số bit; không có SNA -> None."""
    if not signal.choices:
        return None
    for value, label in signal.choices.items():
        if str(label) == "SNA":
            return int(value) & ((1 << signal.length) - 1)
    return None


def check_signal(message, signal):
    if signal.byte_order != "little_endian":
        raise ComgenError("%s.%s: chỉ hỗ trợ Intel (@1), DBC ghi Motorola" % (message.name, signal.name))
    if not 1 <= signal.length <= 32:
        raise ComgenError("%s.%s: dài %d bit, Com.c chỉ hỗ trợ 1..32" % (message.name, signal.name, signal.length))
    if signal.start + signal.length > 8 * message.length:
        raise ComgenError("%s.%s: vượt quá %d byte của message" % (message.name, signal.name, message.length))


def build_model(db, ecu):
    nodes = [n.name for n in db.nodes]
    if ecu not in nodes:
        raise ComgenError("Không có node %s trong DBC (có: %s)" % (ecu, ", ".join(nodes)))

    msgs = sorted(db.messages, key=lambda m: m.frame_id)
    tx = [m for m in msgs if ecu in m.senders]
    rx = [m for m in msgs if ecu not in m.senders and any(ecu in s.receivers for s in m.signals)]

    signals = []                                    # (dir, pduIdx, message, signal)
    for i, m in enumerate(tx):
        for s in m.signals:
            check_signal(m, s)
            signals.append(("TX", i, m, s))
    for i, m in enumerate(rx):
        for s in m.signals:
            if ecu in s.receivers:
                check_signal(m, s)
                signals.append(("RX", i, m, s))

    names = [s.name for _, _, _, s in signals]
    dup = {n for n in names if names.count(n) > 1}
    if dup:
        raise ComgenError("Tên tín hiệu trùng: %s" % ", ".join(sorted(dup)))
    return tx, rx, signals


# ----------------------------------------------------------------------------- sinh file

def header(dbc_version, dbc_hash, ecu, what):
    return ("/*\n"
            " * %s — %s\n"
            " * SINH TỰ ĐỘNG bởi tools/comgen/comgen.py từ can/vehicle.dbc (VERSION \"%s\", sha256 %s).\n"
            " * KHÔNG SỬA TAY: sửa DBC rồi chạy  python tools/comgen/comgen.py --ecu %s\n"
            " */\n") % (what[0], what[1], dbc_version, dbc_hash, ecu)


def gen_com_cfg_h(ecu, tx, rx, signals, hdr):
    out = [hdr("Com_Cfg.h", "Cấu hình COM của %s" % ecu)]
    out.append("#ifndef COM_CFG_H\n#define COM_CFG_H\n\n#include \"Com_Types.h\"\n\n")
    out.append("#define COM_MAIN_PERIOD_MS  10u    /* Com_MainFunctionRx/Tx gọi mỗi 10 ms */\n\n")
    out.append("#define COM_NUM_SIGNALS     %du\n" % len(signals))
    out.append("#define COM_NUM_TX_PDU      %du\n" % len(tx))
    out.append("#define COM_NUM_RX_PDU      %du\n\n" % len(rx))
    out.append("/* Số hiệu tín hiệu = chỉ số trong Com_SignalConfig[] */\n")
    for i, (_, _, _, s) in enumerate(signals):
        out.append("#define COM_SIG_%-22s %du\n" % (s.name, i))
    if tx:
        out.append("\n/* Số hiệu PDU gửi = chỉ số trong Com_TxPduConfig[] */\n")
        for i, m in enumerate(tx):
            out.append("#define COM_TXPDU_%-20s %du   /* 0x%03X */\n" % (m.name, i, m.frame_id))
    if rx:
        out.append("\n/* Số hiệu PDU nhận = chỉ số trong Com_RxPduConfig[] */\n")
        for i, m in enumerate(rx):
            out.append("#define COM_RXPDU_%-20s %du   /* 0x%03X */\n" % (m.name, i, m.frame_id))
    out.append("\nextern const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS];\n")
    out.append("extern const Com_TxPduConfigType  Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)];\n")
    out.append("extern const Com_RxPduConfigType  Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)];\n")
    out.append("\n#endif /* COM_CFG_H */\n")
    return "".join(out)


def gen_com_cfg_c(ecu, tx, rx, signals, db, hdr):
    out = [hdr("Com_Cfg.c", "Bảng COM của %s" % ecu), "#include \"Com_Cfg.h\"\n\n"]
    out.append("const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] =\n{\n")
    out.append("    /* dir          pdu                          start len signed initRaw */\n")
    for d, _, m, s in signals:
        sna = sna_raw(s)
        pdu = "COM_%sPDU_%s," % (d, m.name)
        note = "SNA" if sna is not None else "không có SNA"
        out.append("    { COM_DIR_%s, %-28s %3du, %2du, %du, %10su },   /* %s.%s: %d|%d@1%s, %s */\n" % (
            d, pdu, s.start, s.length, 1 if s.is_signed else 0, ("0x%X" % sna) if sna is not None else "0",
            m.name, s.name, s.start, s.length, "-" if s.is_signed else "+", note))
    out.append("};\n\n")

    out.append("const Com_TxPduConfigType Com_TxPduConfig[COM_ALLOC(COM_NUM_TX_PDU)] =\n{\n")
    if tx:
        out.append("    /* CanIf TxPduId  dlc  sendType                     cycle  minDelay */\n")
        for i, m in enumerate(tx):
            st = SEND_TYPE[m.send_type or "Cyclic"]
            cyc = int(dbc_attr(m, "GenMsgCycleTime", db)) if st != "COM_SEND_EVENT" else 0
            out.append("    { %du, %12du,  %-28s %4du,  %4du },   /* 0x%03X %s */\n" % (
                i, m.length, st + ",", cyc, int(dbc_attr(m, "GenMsgDelayTime", db)), m.frame_id, m.name))
    else:
        out.append("    { 0u, 0u, COM_SEND_CYCLIC, 0u, 0u },   /* không gửi gì: 1 ô không dùng (C không cho mảng rỗng) */\n")
    out.append("};\n\n")

    out.append("const Com_RxPduConfigType Com_RxPduConfig[COM_ALLOC(COM_NUM_RX_PDU)] =\n{\n")
    if rx:
        out.append("    /* dlc  timeout */\n")
        for m in rx:
            out.append("    { %du, %4du },   /* 0x%03X %s */\n" % (
                m.length, int(dbc_attr(m, "GenMsgTimeoutTime", db)), m.frame_id, m.name))
    else:
        out.append("    { 0u, 0u },   /* không nhận gì: 1 ô không dùng (C không cho mảng rỗng) */\n")
    out.append("};\n")
    return "".join(out)


def gen_canif_cfg_c(ecu, tx, rx, hdr):
    out = [hdr("CanIf_Cfg.c", "Bảng CanIf của %s" % ecu), "#include \"CanIf_Cfg.h\"\n\n"]
    out.append("const CanIf_TxPduConfigType CanIf_TxPduConfig[] =\n{\n")
    for i, m in enumerate(tx):
        out.append("    { 0x%03XU, %dU },   /* TxPduId %d: %s */\n" % (m.frame_id, m.length, i, m.name))
    if not tx:
        out.append("    { 0x000U, 0U },   /* không gửi gì: 1 ô không dùng */\n")
    out.append("};\nconst uint8_t CanIf_TxPduCount = %dU;\n\n" % len(tx))
    out.append("const CanIf_RxPduConfigType CanIf_RxPduConfig[] =\n{\n")
    for i, m in enumerate(rx):
        out.append("    { 0x%03XU, %dU, %dU },   /* %s -> PDU nhận %d của COM */\n" % (m.frame_id, m.length, i, m.name, i))
    if not rx:
        out.append("    { 0x000U, 0U, 0U },   /* không nhận gì: 1 ô không dùng */\n")
    out.append("};\nconst uint8_t CanIf_RxPduCount = %dU;\n" % len(rx))
    return "".join(out)


def gen_rte_h(ecu, signals, hdr):
    guard = "RTE_%s_H" % ecu.upper()
    out = [hdr("Rte_%s.h" % ecu, "Lớp RTE của %s: SWC đọc/ghi tín hiệu theo TÊN" % ecu)]
    out.append("#ifndef %s\n#define %s\n\n" % (guard, guard))
    out.append("#include \"Com.h\"\n#include \"Com_Cfg.h\"\n#include \"Rte_Types.h\"\n\n")
    out.append("/* Giá trị là giá trị THÔ trên dây (F103 không có FPU nên không đổi sang số thực).\n"
               " * Giá trị vật lý = thô x hệ số + bù, ghi trong chú thích mỗi hàm. */\n\n")
    for d, _, m, s in signals:
        unit = (" " + s.unit) if s.unit else ""
        phys = "thô x %g + %g%s, [%s..%s]" % (s.scale, s.offset, unit, s.minimum, s.maximum)
        if d == "TX":
            out.append("/* %s.%s: %s */\n" % (m.name, s.name, phys))
            out.append("static inline Std_ReturnType Rte_Write_%s(int32_t raw)\n{\n"
                       "    return Com_SendSignal(COM_SIG_%s, raw);\n}\n\n" % (s.name, s.name))
        else:
            sna = sna_raw(s)
            out.append("/* %s.%s: %s. Trả RTE_E_OK, RTE_E_MAX_AGE_EXCEEDED (mất khung)%s */\n" % (
                m.name, s.name, phys, ", RTE_E_INVALID (bên gửi báo SNA)" if sna is not None else ""))
            out.append("static inline Std_ReturnType Rte_Read_%s(int32_t *raw)\n{\n" % s.name)
            out.append("    Std_ReturnType r = Com_ReceiveSignal(COM_SIG_%s, raw);\n" % s.name)
            out.append("    if (r == COM_E_TIMEOUT) { return RTE_E_MAX_AGE_EXCEEDED; }\n")
            out.append("    if (r != E_OK)          { return r; }\n")
            if sna is not None:
                sna_val = sna - (1 << s.length) if (s.is_signed and sna >> (s.length - 1)) else sna
                out.append("    if (*raw == %d)%s{ return RTE_E_INVALID; }\n" % (sna_val, " " * max(1, 9 - len(str(sna_val)))))
            out.append("    return RTE_E_OK;\n}\n\n")
    out.append("#endif /* %s */\n" % guard)
    return "".join(out)


def generate(ecu):
    db = cantools.database.load_file(DBC_PATH)
    with open(DBC_PATH, "rb") as f:
        raw = f.read().replace(b"\r\n", b"\n")              # băm giống nhau trên Windows/Linux
    dbc_hash = hashlib.sha256(raw).hexdigest()[:12]
    dbc_version = db.version or "?"
    tx, rx, signals = build_model(db, ecu)

    def hdr(name, what):
        return header(dbc_version, dbc_hash, ecu, (name, what))

    return {
        "Com_Cfg.h": gen_com_cfg_h(ecu, tx, rx, signals, hdr),
        "Com_Cfg.c": gen_com_cfg_c(ecu, tx, rx, signals, db, hdr),
        "CanIf_Cfg.c": gen_canif_cfg_c(ecu, tx, rx, hdr),
        "Rte_%s.h" % ecu: gen_rte_h(ecu, signals, hdr),
    }


def main():
    ap = argparse.ArgumentParser(description="Sinh Com_Cfg / CanIf_Cfg / Rte từ can/vehicle.dbc")
    ap.add_argument("--ecu", required=True, help="tên node trong DBC, ví dụ ECU2_Pedal")
    ap.add_argument("--out", help="thư mục ra (mặc định <ecu viết thường>/gen)")
    ap.add_argument("--check", action="store_true", help="chỉ kiểm, không ghi; lệch thì trả mã 1")
    args = ap.parse_args()

    out_dir = args.out or os.path.join(REPO, args.ecu.lower(), "gen")
    try:
        files = generate(args.ecu)
    except ComgenError as e:
        print("comgen: LỖI DBC: %s" % e)
        return 2

    if args.check:
        stale = []
        for name, text in files.items():
            path = os.path.join(out_dir, name)
            if not os.path.exists(path):
                stale.append(name + " (chưa có)")
                continue
            with open(path, encoding="utf-8") as f:
                if f.read().replace("\r\n", "\n") != text:
                    stale.append(name)
        if stale:
            print("comgen --check: KHÔNG KHỚP DBC -> chạy lại comgen --ecu %s. File lệch: %s"
                  % (args.ecu, ", ".join(stale)))
            return 1
        print("comgen --check: %s khớp DBC (%d file)" % (args.ecu, len(files)))
        return 0

    os.makedirs(out_dir, exist_ok=True)
    for name, text in files.items():
        with open(os.path.join(out_dir, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("comgen: ghi %s" % os.path.relpath(os.path.join(out_dir, name), REPO))
    return 0


if __name__ == "__main__":
    sys.exit(main())
