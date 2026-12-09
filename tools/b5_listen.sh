#!/usr/bin/env bash
# Buổi 5 (E2), chạy TRÊN JETSON: CHỈ NGHE. candump + client WebSocket trong <giây> giây, không gửi khung nào.
#   bash ~/can_tools/b5_listen.sh <tên> <giây>
# Log ở ~/can_logs/<tên>_candump.log, <tên>_ws.log
set -u
export LC_ALL=C
TAG="${1:?thiếu tên}"
SEC="${2:?thiếu số giây}"
D=~/can_logs
T=~/can_tools
mkdir -p "$D"
timeout "$SEC" candump -L can0,0:0,#FFFFFFFF > "$D/${TAG}_candump.log" &
timeout "$SEC" ~/can-hmi-gateway/.venv/bin/python "$T/e5_ws_log.py" ws://127.0.0.1:8765 "$D/${TAG}_ws.log" &
wait
ip -details -statistics link show can0 | grep -E -A1 'state ERROR|state BUS|re-started' | grep -v bitrate
wc -l "$D/${TAG}"_*
