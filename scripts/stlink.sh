#!/usr/bin/env bash
# Nap / doc STM32 qua ST-Link (SWD) bang STM32_Programmer_CLI di kem STM32CubeIDE (Windows, Git Bash).
#
#   scripts/stlink.sh id                        -> chi doc Device ID, KHONG ghi (F103 = 0x410, F407 = 0x413)
#   scripts/stlink.sh flash <file .elf>         -> nap + verify + reset. CHI khi user da xac nhan
#                                                  (file ELF khong duoi nhu ecu1_vcu_exe: tu chep sang .elf)
#   scripts/stlink.sh read <dia chi> <so byte>  -> doc RAM khi chip dang chay (HOTPLUG, khong dung CPU)
#
# Tim CLI bang vong for (khong dung ls: ls cua Git Bash co the them dau * vao ten file .exe).
set -euo pipefail

# Thu muc plugins cua CubeIDE: lay tu bien CUBEIDE_PLUGINS; khong dat thi tu tim
# /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins, chon ban moi nhat (sort -V: 2.10.0 > 2.3.0).
if [ -z "${CUBEIDE_PLUGINS:-}" ]; then
  FOUND=""
  for d in /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins; do
    if [ -d "$d" ]; then FOUND="$FOUND$d"$'\n'; fi
  done
  CUBEIDE_PLUGINS="$(printf '%s' "$FOUND" | sort -V | tail -n 1)"
  [ -n "$CUBEIDE_PLUGINS" ] || { echo "Khong tim thay /c/ST/STM32CubeIDE_*/STM32CubeIDE/plugins; dat bien CUBEIDE_PLUGINS" >&2; exit 1; }
fi
CUBE="$CUBEIDE_PLUGINS"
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
    # CLI chi nhan file co duoi (.elf, .bin, .hex...). ELF cua Trampoline (<app>_exe) khong co duoi
    # -> chep sang thu muc tam voi duoi .elf roi nap ban chep (noi dung y het), xoa khi xong
    case "$(basename "$ELF")" in
      *.*) ;;
      *)
        TMPD="$(mktemp -d)"
        trap 'rm -rf "$TMPD"' EXIT
        cp "$ELF" "$TMPD/$(basename "$ELF").elf"
        echo "File khong co duoi: nap ban chep $TMPD/$(basename "$ELF").elf" >&2
        ELF="$TMPD/$(basename "$ELF").elf"
        ;;
    esac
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
