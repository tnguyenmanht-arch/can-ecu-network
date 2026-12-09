#!/usr/bin/env python3
"""E5: client WebSocket CHỈ NGHE, ghi mọi gói gateway gửi kèm giờ nhận. Chạy TRÊN JETSON.

Giờ nhận lấy bằng time.time() (CLOCK_REALTIME), cùng đồng hồ với mốc thời gian của candump trên
cùng máy -> ghép trực tiếp được với log bus. Không dùng t_gw_ms trong gói: gateway tính nó từ
giờ hệ thống lúc khởi động + perf_counter, có thể trôi so với CLOCK_REALTIME.

Không gửi gì cho gateway (không lệnh khoá). Mỗi dòng: "<giờ nhận, giây> <gói JSON nguyên văn>".
Cần thư viện websockets: chạy bằng python của gateway (~/can-hmi-gateway/.venv/bin/python).
  python e5_ws_log.py ws://127.0.0.1:8765 ~/can_logs/x_ws.log
Dừng bằng SIGTERM / Ctrl-C (ghi theo từng dòng, không mất gói đã nhận).
"""
import asyncio
import sys
import time

from websockets.asyncio.client import connect


async def main(url, path):
    n = 0
    with open(path, "w", buffering=1) as f:
        async with connect(url, compression=None, max_size=None) as ws:
            async for msg in ws:
                f.write("%.6f %s\n" % (time.time(), msg))
                n += 1


if __name__ == "__main__":
    try:
        asyncio.run(main(sys.argv[1], sys.argv[2]))
    except KeyboardInterrupt:
        pass
