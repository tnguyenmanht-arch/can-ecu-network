#!/usr/bin/env bash
# Nap / doc STM32 qua ST-Link (SWD) bang STM32_Programmer_CLI di kem STM32CubeIDE (Windows, Git Bash).
#
#   scripts/stlink.sh id                        -> chi doc Device ID, KHONG ghi (F103 = 0x410, F407 = 0x413)
#   scripts/stlink.sh flash <file .elf>         -> nap + verify + reset. CHI khi user da xac nhan
#   scripts/stlink.sh read <dia chi> <so byte>  -> doc RAM khi chip dang chay (HOTPLUG, khong dung CPU)
#
# Tim CLI bang vong for (khong dung ls: ls cua Git Bash co the them dau * vao ten file .exe).
set -euo pipefail

CUBE="${CUBEIDE_PLUGINS:-/c/ST/STM32CubeIDE_2.1.1/STM32CubeIDE/plugins}"
CLI=""
for f in "$CUBE"/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_*/tools/bin/STM32_Programmer_CLI.exe; do
  if [ -f "$f" ]; then CLI="$f"; fi
done
[ -n "$CLI" ] || { echo "Khong tim thay STM32_Programmer_CLI.exe trong $CUBE" >&2; exit 1; }

usage() {
  echo "Cach dung: $0 id | flash <file .elf> | read <dia chi> <so byte>" >&2
  exit 1
}

CMD="${1:-}"
[ $# -gt 0 ] && shift
case "$CMD" in
  id)
    "$CLI" -c port=SWD mode=HOTPLUG
    ;;
  flash)
    ELF="${1:-}"
    [ -f "$ELF" ] || { echo "Khong thay file: $ELF" >&2; exit 1; }
    "$CLI" -c port=SWD -w "$ELF" -v -rst
    ;;
  read)
    [ $# -eq 2 ] || usage
    "$CLI" -c port=SWD mode=HOTPLUG -r32 "$1" "$2"
    ;;
  *)
    usage
    ;;
esac
