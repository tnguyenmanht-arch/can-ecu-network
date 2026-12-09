#!/usr/bin/env bash
# Buổi 2 (E4 + E5), chạy TRÊN JETSON: candump (chỉ nghe) + client WebSocket (chỉ nghe) + e4_ecu2_sim.py (GỬI 0x080).
# ⚠️ Chỉ chạy khi Thắng đã xác nhận cho Jetson gửi 0x080, ECU2 đã tắt.
#   bash ~/can_tools/b2_run.sh <tên> [tham số thêm cho e4_ecu2_sim.py]
# Log ở ~/can_logs/<tên>_candump.log, <tên>_ws.log, <tên>_steps.csv
set -u
export LC_ALL=C
TAG="${1:?thiếu tên}"; shift
D=~/can_logs
T=~/can_tools
mkdir -p "$D"

candump -L can0,0:0,#FFFFFFFF > "$D/${TAG}_candump.log" &
CPID=$!
~/can-hmi-gateway/.venv/bin/python "$T/e5_ws_log.py" ws://127.0.0.1:8765 "$D/${TAG}_ws.log" &
WPID=$!
sleep 1

python3 -u "$T/e4_ecu2_sim.py" --out "$D/${TAG}_steps.csv" "$@"
RC=$?

sleep 1
kill -TERM "$WPID" 2>/dev/null   # tiến trình nền của bash không tương tác bỏ qua SIGINT -> dùng TERM
kill "$CPID" 2>/dev/null
wait 2>/dev/null
echo "e4_ecu2_sim rc=$RC"
ip -details -statistics link show can0 | grep -E -A1 'state ERROR|state BUS|re-started' | grep -v bitrate
wc -l "$D/${TAG}"_*
exit "$RC"
