"""
test_comgen_check.py — UT-05 vế hai: `comgen --check` phải bắt được DBC đã đổi mà gen/ chưa sinh lại.

    python tests/host/comgen_check/test_comgen_check.py      # cần cantools (comgen dùng)

Không đụng repo thật: chép tools/comgen/comgen.py, can/vehicle.dbc và <ecu>/gen của 3 ECU sang một thư mục
tạm có cùng cấu trúc (comgen tự tìm DBC theo vị trí file của nó), sửa DBC trong bản chép rồi chạy --check.

Ca kiểm (mỗi ca chạy cho 3 ECU):
  C0  bản chép nguyên vẹn                         -> mã 0 (khớp)
  C1  thêm message mới 0x120 (ECU3 nhận)          -> mã 1
  C2  dời vị trí bit Brake 8 -> 9 trong 0x080     -> mã 1
  C3  đổi chu kỳ VcuStatus 100 -> 50 ms            -> mã 1
  C4  chỉ sửa một câu comment (CM_) trong DBC     -> mã 1 (dòng tiêu đề file sinh ghi sha256 của DBC)
  C5  DBC nguyên vẹn nhưng xoá một file gen/       -> mã 1, báo "(chưa có)"
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
ECUS = ["ECU1_VCU", "ECU2_Pedal", "ECU3_Body"]

g_check = 0
g_fail = 0


def check(cond, what):
    global g_check, g_fail
    g_check += 1
    if not cond:
        g_fail += 1
        print("  LOI: %s" % what)


def make_copy(tmp):
    os.makedirs(os.path.join(tmp, "tools", "comgen"))
    os.makedirs(os.path.join(tmp, "can"))
    shutil.copy(os.path.join(REPO, "tools", "comgen", "comgen.py"), os.path.join(tmp, "tools", "comgen"))
    shutil.copy(os.path.join(REPO, "can", "vehicle.dbc"), os.path.join(tmp, "can"))
    for ecu in ECUS:
        shutil.copytree(os.path.join(REPO, ecu.lower(), "gen"), os.path.join(tmp, ecu.lower(), "gen"))


def edit_dbc(tmp, old, new):
    p = os.path.join(tmp, "can", "vehicle.dbc")
    with open(p, "rb") as f:
        text = f.read().decode("cp1252")
    assert text.count(old) == 1, "chuoi can sua phai xuat hien dung 1 lan: %r" % old
    with open(p, "wb") as f:
        f.write(text.replace(old, new).encode("cp1252"))


def run_check(tmp, ecu):
    env = dict(os.environ, PYTHONIOENCODING="utf-8")
    r = subprocess.run([sys.executable, os.path.join(tmp, "tools", "comgen", "comgen.py"), "--ecu", ecu, "--check"],
                       capture_output=True, text=True, encoding="utf-8", env=env)
    return r.returncode, r.stdout.strip()


def case(name, setup, expect_rc, expect_text=None):
    tmp = tempfile.mkdtemp(prefix="comgen_check_")
    try:
        make_copy(tmp)
        setup(tmp)
        for ecu in ECUS:
            rc, out = run_check(tmp, ecu)
            print("  %s %-10s ma %d  %s" % (name, ecu, rc, out[:110]))
            check(rc == expect_rc, "%s %s: ma %d, mong doi %d" % (name, ecu, rc, expect_rc))
            if expect_text:
                check(expect_text in out, "%s %s: thieu '%s' trong thong bao" % (name, ecu, expect_text))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main():
    print("UT-05: comgen --check bat DBC da doi ma gen/ chua sinh lai (ban chep tam, repo khong doi)")
    newline = "\r\n"
    case("C0", lambda t: None, 0)
    case("C1", lambda t: edit_dbc(t, "BO_ 1024 Battery:",
                                  "BO_ 288 E1Test: 8 ECU1_VCU" + newline +
                                  ' SG_ E1TestCounter : 0|8@1+ (1,0) [0|254] "" ECU3_Body,JETSON_GW' + newline +
                                  newline + "BO_ 1024 Battery:"), 1)
    case("C2", lambda t: edit_dbc(t, " SG_ Brake : 8|1@1+", " SG_ Brake : 9|1@1+"), 1)
    case("C3", lambda t: edit_dbc(t, 'BA_ "GenMsgCycleTime" BO_ 272 100;', 'BA_ "GenMsgCycleTime" BO_ 272 50;'), 1)
    case("C4", lambda t: edit_dbc(t, 'CM_ SG_ 272 BodyLost "1 = mat BodyStatus qua 500 ms."',
                                  'CM_ SG_ 272 BodyLost "1 = mat BodyStatus qua 500 ms (sua comment)."'), 1)

    def remove_gen(t):
        for ecu in ECUS:
            os.remove(os.path.join(t, ecu.lower(), "gen", "CanIf_Cfg.c"))
    case("C5", remove_gen, 1, "(chưa có)")

    print("TONG: %d kiem tra, %d loi" % (g_check, g_fail))
    return 0 if g_fail == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
