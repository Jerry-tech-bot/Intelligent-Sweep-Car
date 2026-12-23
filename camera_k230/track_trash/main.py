import os
import sys
import time

# 上电缓冲 1.5 秒，等待 SD 卡和外设稳定，也方便连 IDE 时 Ctrl+C 中断
time.sleep_ms(1500)

APP_DIR = None
for d in ("/sdcard/track_trash", "/sdcard/sd_deploy"):
    try:
        os.stat(d + "/track_trash.py")
        APP_DIR = d
        break
    except OSError:
        pass

if APP_DIR is None:
    print("[main.py] 未找到 track_trash.py，请将 sd_deploy 复制到 /sdcard/track_trash 或 /sdcard/sd_deploy")
else:
    if APP_DIR not in sys.path:
        sys.path.insert(0, APP_DIR)
    try:
        import track_trash
        track_trash.run_app()
    except Exception as e:
        print("[main.py] 启动失败:")
        sys.print_exception(e)