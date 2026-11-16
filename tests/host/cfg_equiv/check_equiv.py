"""
check_equiv.py — So bảng VIẾT TAY với bảng comgen SINH cho một ECU (mặc định ECU2_Pedal).

    python tests/host/cfg_equiv/check_equiv.py              # cần gcc cho PC trên PATH
    python tests/host/cfg_equiv/check_equiv.py --cc C:/.../gcc.exe

Cách làm: biên dịch dump_cfg.c 2 lần (bảng tay ecu2_pedal/cfg, bảng sinh ecu2_pedal/gen),
chạy, so 2 bản in. Giống = comgen đọc DBC ra đúng bảng mà người đã đọc tay. In "GIONG HET" và trả 0;
khác thì in từng dòng khác và trả 1.
"""
import argparse
import difflib
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))


def build_and_run(cc, ecu, cfg_dir, tmp, tag):
    gen_dir = os.path.join(REPO, ecu.lower(), "gen")
    exe = os.path.join(tmp, "dump_%s.exe" % tag)
    cmd = [cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
           "-I", cfg_dir, "-I", gen_dir,                       # Com_Cfg.h lấy ở cfg_dir trước
           "-I", os.path.join(REPO, "bsw", "include"), "-I", os.path.join(REPO, "bsw", "com"),
           "-I", os.path.join(REPO, "bsw", "canif"),
           '-DRTE_HEADER="Rte_%s.h"' % ecu,
           os.path.join(HERE, "dump_cfg.c"),
           os.path.join(cfg_dir, "Com_Cfg.c"), os.path.join(cfg_dir, "CanIf_Cfg.c"),
           "-o", exe]
    subprocess.run(cmd, check=True)
    return subprocess.run([exe], check=True, capture_output=True, text=True).stdout.splitlines()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ecu", default="ECU2_Pedal")
    ap.add_argument("--hand", default=None, help="thư mục bảng viết tay (mặc định <ecu>/cfg)")
    ap.add_argument("--cc", default="gcc")
    a = ap.parse_args()
    hand = a.hand or os.path.join(REPO, a.ecu.lower(), "cfg")
    gen = os.path.join(REPO, a.ecu.lower(), "gen")
    with tempfile.TemporaryDirectory() as tmp:
        h = build_and_run(a.cc, a.ecu, hand, tmp, "hand")
        g = build_and_run(a.cc, a.ecu, gen, tmp, "gen")
    if h == g:
        print("Bang viet tay va bang comgen GIONG HET (%d dong) - %s" % (len(h), a.ecu))
        return 0
    print("KHAC NHAU:")
    for line in difflib.unified_diff(h, g, "viet_tay", "comgen", lineterm=""):
        print(line)
    return 1


if __name__ == "__main__":
    sys.exit(main())
