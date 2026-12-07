#!/usr/bin/env bash
# Build 1 target STM32F103 (bare-metal, Makefile) tren Windows (Git Bash). CHI BUILD, khong nap.
#
#   scripts/f103_build.sh tests/target/can_mcal_loopback          -> build
#   scripts/f103_build.sh tests/target/can_mcal_loopback clean    -> xoa build/
#
# Dung arm-none-eabi-gcc va make di kem STM32CubeIDE (khong can cai them).
set -euo pipefail

APP_DIR="${1:?Cach dung: $0 <thu muc target co Makefile> [target make...]}"
shift

REPO="$(cd "$(dirname "$0")/.." && pwd)"
# Thu muc plugins cua CubeIDE: lay tu bien CUBEIDE_PLUGINS; khong dat thi tu tim
# /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins, chon ban moi nhat (sort -V: 2.10.0 > 2.3.0).
# Tim bang vong for, khong dung ls (ls cua Git Bash co the them dau * vao ten).
if [ -z "${CUBEIDE_PLUGINS:-}" ]; then
  FOUND=""
  for d in /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins; do
    if [ -d "$d" ]; then FOUND="$FOUND$d"$'\n'; fi
  done
  CUBEIDE_PLUGINS="$(printf '%s' "$FOUND" | sort -V | tail -n 1)"
  [ -n "$CUBEIDE_PLUGINS" ] || { echo "Khong tim thay /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins; dat bien CUBEIDE_PLUGINS" >&2; exit 1; }
fi
CUBE="$CUBEIDE_PLUGINS"
ARM_BIN="${ARM_BIN:-$(ls -d "$CUBE"/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin | head -1)}"
MAKE_BIN="${MAKE_BIN:-$(ls -d "$CUBE"/com.st.stm32cube.ide.mcu.externaltools.make.*/tools/bin | head -1)}"

for p in "$ARM_BIN/arm-none-eabi-gcc.exe" "$MAKE_BIN/make.exe"; do
  [ -f "$p" ] || { echo "Khong tim thay: $p" >&2; exit 1; }
done
export PATH="$ARM_BIN:$MAKE_BIN:$PATH"

make -C "$REPO/$APP_DIR" "$@"
