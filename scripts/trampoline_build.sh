#!/usr/bin/env bash
# Build 1 app Trampoline (OSEK) tren Windows (Git Bash). CHI BUILD, khong nap.
#
#   scripts/trampoline_build.sh tests/target/fpu_check [target]
#
# target mac dinh: cortex-m/armv7em/stm32f407/stm32f4discovery
# Yeu cau (xem docs/trampoline-setup.md):
#   - Trampoline la submodule tai third_party/trampoline (fork, branch amr-f407)
#   - goil da build: third_party/trampoline/goil/makefile-unix/goil.exe
#   - WinLibs GCC (goil can DLL runtime cua no) + GNU Tools for STM32 trong CubeIDE
set -euo pipefail

APP_DIR="${1:?Cach dung: $0 <thu muc app chua file .oil> [target]}"
TARGET="${2:-cortex-m/armv7em/stm32f407/stm32f4discovery}"

REPO="$(cd "$(dirname "$0")/.." && pwd)"
TPL="${TRAMPOLINE_DIR:-$REPO/third_party/trampoline}"
WINLIBS="${WINLIBS_BIN:-/c/winlibs/winlibs-x86_64-posix-seh-gcc-16.1.0-mingw-w64msvcrt-14.0.0-r4/mingw64/bin}"
# Toolchain ARM trong CubeIDE: khong dat ARM_BIN thi tu tim, lay ban CubeIDE moi nhat
# (cung cach scripts/stlink.sh, scripts/f103_build.sh tim thu muc plugins)
if [ -z "${ARM_BIN:-}" ]; then
  FOUND=""
  for d in /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin; do
    if [ -d "$d" ]; then FOUND="$FOUND$d"$'\n'; fi
  done
  ARM_BIN="$(printf '%s' "$FOUND" | sort -V | tail -n 1)"
  [ -n "$ARM_BIN" ] || { echo "Khong tim thay GNU Tools for STM32 trong C:/ST/STM32CubeIDE_*; dat bien ARM_BIN" >&2; exit 1; }
fi

for p in "$TPL/goil/makefile-unix/goil.exe" "$WINLIBS/g++.exe" "$ARM_BIN/arm-none-eabi-gcc.exe"; do
  [ -f "$p" ] || { echo "Khong tim thay: $p" >&2; exit 1; }
done
# make.py (va build goil) can Python 3 that. Thu "python" roi "py -3"; KHONG dung "python3"
# vi tren Windows no thuong la alias Microsoft Store (stub, khong chay duoc)
PY=""
for cand in "python" "py -3"; do
  if $cand -c "import sys; assert sys.version_info >= (3, 6)" >/dev/null 2>&1; then PY="$cand"; break; fi
done
[ -n "$PY" ] || { echo "Khong co Python 3 (can cho make.py va de build goil); cai Python roi mo shell moi" >&2; exit 1; }
export PATH="$ARM_BIN:$WINLIBS:$TPL/goil/makefile-unix:$PATH"

cd "$REPO/$APP_DIR"
OIL="$(ls *.oil | head -1)"
# goil can duong dan templates TUONG DOI (make.py goi lai goil tu thu muc app)
TEMPLATES="$($PY -c "import os,sys;print(os.path.relpath(sys.argv[1]).replace(os.sep,'/'))" "$TPL/goil/templates")/"

goil --target="$TARGET" --templates="$TEMPLATES" "$OIL"
$PY make.py
