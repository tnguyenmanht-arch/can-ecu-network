#!/usr/bin/env bash
# Buổi 6 (E9), chạy TRÊN JETSON: candump (-x: khung do Jetson gửi có đuôi " T") + b6_lock.py (GỬI lệnh
# khoá qua gateway). Cần Thắng xác nhận gửi 0x500.
#   bash ~/can_tools/b6_run.sh <tên> [B]     (B: chỉ chạy pha B, xem b6_lock.py)
# Log ở ~/can_logs/<tên>_candump.log, _ws.log, _sends.csv, _gateway.log (journal của can-gateway)
set -u
export LC_ALL=C
TAG="${1:?thiếu tên}"
D=~/can_logs
T=~/can_tools
mkdir -p "$D"
SINCE="$(date '+%Y-%m-%d %H:%M:%S')"
candump -x -L can0,0:0,#FFFFFFFF > "$D/${TAG}_candump.log" &
CPID=$!
sleep 0.5
~/can-hmi-gateway/.venv/bin/python "$T/b6_lock.py" ws://127.0.0.1:8765 \
    "$D/${TAG}_ws.log" "$D/${TAG}_sends.csv" ${2:-}
RC=$?
sleep 0.5
kill "$CPID"; wait "$CPID" 2>/dev/null
journalctl -u can-gateway --since "$SINCE" --no-pager -o short-precise > "$D/${TAG}_gateway.log"
echo "# b6_lock rc=$RC"
ip -details -statistics link show can0 | grep -E -A1 'state ERROR|state BUS|re-started' | grep -v bitrate
wc -l "$D/${TAG}"_*
