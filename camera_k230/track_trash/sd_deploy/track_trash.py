"""
智能扫地小车 - K230 视觉识别纸屑垃圾与主动追击引导脚本
适用平台: CanMV-K230-LP4 V3.0 (摄像头 CSI2 id=2 + LCD 800x480 + UART2 IO5/IO6)
部署方式: 将本文件夹整个复制到 K230 SD 卡（如 /sdcard/track_trash/），
          再配合根目录 /sdcard/main.py 上电自动启动。

串口协议 (115200 8N1, K230 UART2 -> MCU_B USART3 PB10/PB11):
    6 字节定长二进制帧:
      Byte 0: 0xAA (帧头 1)
      Byte 1: 0x55 (帧头 2)
      Byte 2: found (0=无有效目标, 1=锁定垃圾)
      Byte 3: err_x (int8 补码, -100~+100, 负=目标在左, 正=目标在右)
      Byte 4: prox_y (uint8, 0~100, 目标底边纵向近度, 越大越靠近车头盲区)
      Byte 5: checksum = (found ^ err_x_u8 ^ prox_y) & 0xFF
"""

from libs.PipeLine import PipeLine
from libs.YOLO import YOLO11
from media.sensor import Sensor
from machine import FPIOA, UART
import os
import sys
import gc
import time

# ==================== 硬件与检测可调参数 ====================
MODEL_FILENAME = "yolo11n_det_320.kmodel"
LABELS = {0: "trash"}
MODEL_INPUT_SIZE = [320, 320]
RGB888P_SIZE = [640, 360]

# LCD 显示设置（CanMV-K230-LP4 V3.0 800x480 MIPI LCD）
# 若你的固件要求 "st7701"，脚本会自动兼容回退
DISPLAY_MODES_TRY = ("lcd", "st7701")
DISPLAY_SIZE = [800, 480]

# 摄像头方向（依据板子资料：CSI2 需 id=2，默认 vflip=True；如画面左右颠倒请改 HMIRROR=True）
SENSOR_ID = 2
SENSOR_HMIRROR = False
SENSOR_VFLIP = False

# UART2 引脚配置（CanMV-K230-LP4 V3.0 40Pin 排针默认: Pin17=IO5 TX, Pin20=IO6 RX）
UART_TX_PIN = 5
UART_RX_PIN = 6
UART_BAUDRATE = 115200
UART_SEND_INTERVAL_MS = 60  # 约 16Hz 上报，兼顾实时性与串口负载

# YOLO11 检测与地面 ROI 过滤参数
# 摄像头离地 30cm、偏离竖直 55°：画面顶部 20% 以上为远景/墙面背景，过滤以减少误检
CONF_THRESH = 0.50
NMS_THRESH = 0.45
ROI_MIN_Y_BOTTOM_RATIO = 0.20  # 目标框底边低于此比例才视为地面垃圾
MIN_BOX_AREA_RATIO = 0.0005    # 过滤极小噪点框
MAX_BOX_AREA_RATIO = 0.45      # 过滤整屏误检大框

# 目标锁定防抖参数
CONFIRM_FRAMES = 2      # 连续检测到 2 帧才正式锁定
LOST_HOLD_MS = 350      # 偶发漏检 350ms 内保持上一目标，防车头抽搐
EMA_ALPHA = 0.55        # 位置指数平滑系数（越大越跟手，越小越稳）

# 帧头定义（与 car_protocol.h 保持一致）
VISION_HDR1 = 0xAA
VISION_HDR2 = 0x55


def resolve_model_path():
    """自动查找 .kmodel 路径，兼容多种 SD 卡存放位置"""
    candidates = []
    try:
        script_dir = os.path.dirname(__file__)
        if script_dir:
            candidates.append(script_dir + "/" + MODEL_FILENAME)
    except Exception:
        pass
    candidates.extend([
        "/sdcard/track_trash/" + MODEL_FILENAME,
        "/sdcard/sd_deploy/" + MODEL_FILENAME,
        "/sdcard/" + MODEL_FILENAME,
    ])
    for p in candidates:
        try:
            os.stat(p)
            return p
        except OSError:
            continue
    raise OSError("未找到模型文件: " + MODEL_FILENAME + "，已查找: " + str(candidates))


def init_uart2():
    fpioa = FPIOA()
    fpioa.set_function(UART_TX_PIN, FPIOA.UART2_TXD)
    fpioa.set_function(UART_RX_PIN, FPIOA.UART2_RXD)
    return UART(UART.UART2, baudrate=UART_BAUDRATE, bits=UART.EIGHTBITS,
                parity=UART.PARITY_NONE, stop=UART.STOPBITS_ONE)


def send_vision_frame(uart, found, err_x, prox_y):
    f = 1 if found else 0
    ex = int(max(-100, min(100, round(err_x))))
    py = int(max(0, min(100, round(prox_y))))
    ex_u8 = ex & 0xFF
    chk = (f ^ ex_u8 ^ py) & 0xFF
    uart.write(bytes([VISION_HDR1, VISION_HDR2, f, ex_u8, py, chk]))


def extract_boxes(res):
    """
    兼容 CanMV K230 不同固件版本下 YOLO11.run() 的返回格式，
    统一转换为 [(x, y, w, h, score, cls_id), ...]（坐标系与 display_size 对齐）。
    """
    parsed = []
    if not res:
        return parsed

    boxes = None
    ids = None
    scores = None

    if isinstance(res, dict):
        boxes = res.get("boxes", [])
        ids = res.get("idx", res.get("ids", []))
        scores = res.get("scores", [])
    elif isinstance(res, (list, tuple)):
        if len(res) == 3 and isinstance(res[0], (list, tuple)):
            boxes, ids, scores = res[0], res[1], res[2]
        elif len(res) > 0 and isinstance(res[0], (list, tuple)) and len(res[0]) >= 4:
            # 列表项直接是 [x, y, w, h, score, cls] 或 [x1, y1, x2, y2, score, cls]
            for item in res:
                x, y, a, b = float(item[0]), float(item[1]), float(item[2]), float(item[3])
                sc = float(item[4]) if len(item) > 4 else 1.0
                cid = int(item[5]) if len(item) > 5 else 0
                parsed.append((x, y, a, b, sc, cid))
            return parsed

    if boxes is None:
        return parsed

    n = len(boxes)
    for i in range(n):
        b = boxes[i]
        if len(b) < 4:
            continue
        x, y, w, h = float(b[0]), float(b[1]), float(b[2]), float(b[3])
        sc = float(scores[i]) if (scores is not None and i < len(scores)) else 1.0
        cid = int(ids[i]) if (ids is not None and i < len(ids)) else 0
        parsed.append((x, y, w, h, sc, cid))
    return parsed


def select_best_trash(dets, disp_w, disp_h):
    """
    从候选框中筛选地面有效纸屑，优先选最靠近车头(底边 y2 最大)且靠近中线的目标。
    返回: (cx, y2, bx, by, bw, bh, score) 或 None
    """
    img_area = float(disp_w * disp_h)
    best = None
    best_priority = -1e9

    for x, y, w, h, score, cls_id in dets:
        if score < CONF_THRESH:
            continue
        if w <= 1 or h <= 1:
            continue

        area_ratio = (w * h) / img_area
        if area_ratio < MIN_BOX_AREA_RATIO or area_ratio > MAX_BOX_AREA_RATIO:
            continue

        cx = x + w * 0.5
        y2 = y + h
        # 过滤画面顶部远景/墙面区域
        if y2 < disp_h * ROI_MIN_Y_BOTTOM_RATIO:
            continue

        # 评分：越靠近画面底边（越近车头）权重越高，其次靠近中线
        prox = y2 / float(disp_h)
        center_penalty = abs(cx - disp_w * 0.5) / float(disp_w * 0.5)
        priority = prox * 2.0 - center_penalty * 0.6 + score * 0.2
        if priority > best_priority:
            best_priority = priority
            best = (cx, y2, int(x), int(y), int(w), int(h), score)

    return best


def create_pipeline():
    last_err = None
    for mode in DISPLAY_MODES_TRY:
        try:
            pl = PipeLine(
                rgb888p_size=RGB888P_SIZE,
                display_size=DISPLAY_SIZE,
                display_mode=mode,
            )
            pl.create(
                sensor=Sensor(id=SENSOR_ID, width=1920, height=1080),
                hmirror=SENSOR_HMIRROR,
                vflip=SENSOR_VFLIP,
            )
            print("[K230] PipeLine initialized with display_mode =", mode)
            return pl
        except Exception as e:
            last_err = e
            print("[K230] display_mode", mode, "failed:", e)
    raise last_err


def run_app():
    kmodel_path = resolve_model_path()
    print("[K230] Loading model:", kmodel_path)

    uart = init_uart2()
    pl = create_pipeline()
    disp_w, disp_h = pl.get_display_size()

    yolo = YOLO11(
        task_type="detect",
        mode="video",
        kmodel_path=kmodel_path,
        labels=LABELS,
        rgb888p_size=RGB888P_SIZE,
        model_input_size=MODEL_INPUT_SIZE,
        display_size=[disp_w, disp_h],
        conf_thresh=CONF_THRESH,
        nms_thresh=NMS_THRESH,
        max_boxes_num=30,
        debug_mode=0,
    )
    yolo.config_preprocess()

    hit_streak = 0
    locked = False
    smooth_err_x = 0.0
    smooth_prox_y = 0.0
    last_seen_ms = 0
    last_uart_ms = 0
    roi_line_y = int(disp_h * ROI_MIN_Y_BOTTOM_RATIO)
    center_x = disp_w // 2
    clock = time.clock()

    print("[K230] Trash tracking started. Disp:", disp_w, "x", disp_h)

    try:
        while True:
            os.exitpoint()
            clock.tick()
            now_ms = time.ticks_ms()

            img = pl.get_frame()
            res = yolo.run(img)

            # 绘制 YOLO 检测框
            pl.osd_img.clear()
            yolo.draw_result(res, pl.osd_img)

            # 绘制中线与地面 ROI 辅助参考线
            pl.osd_img.draw_line(center_x, roi_line_y, center_x, disp_h - 1,
                                 color=(180, 0, 255, 255), thickness=2)
            pl.osd_img.draw_line(0, roi_line_y, disp_w - 1, roi_line_y,
                                 color=(160, 255, 255, 0), thickness=1)

            dets = extract_boxes(res)
            best = select_best_trash(dets, disp_w, disp_h)

            if best is not None:
                cx, y2, bx, by, bw, bh, score = best
                raw_err_x = (cx - disp_w * 0.5) / (disp_w * 0.5) * 100.0
                raw_prox_y = (y2 / float(disp_h)) * 100.0

                hit_streak = min(hit_streak + 1, CONFIRM_FRAMES)
                if not locked:
                    smooth_err_x = raw_err_x
                    smooth_prox_y = raw_prox_y
                    if hit_streak >= CONFIRM_FRAMES:
                        locked = True
                else:
                    smooth_err_x = EMA_ALPHA * raw_err_x + (1.0 - EMA_ALPHA) * smooth_err_x
                    smooth_prox_y = EMA_ALPHA * raw_prox_y + (1.0 - EMA_ALPHA) * smooth_prox_y

                last_seen_ms = now_ms

                # 在锁定目标的底边中点画绿色准星，方便 LCD 直观核对坐标
                tx, ty = int(cx), int(min(disp_h - 1, y2))
                pl.osd_img.draw_rectangle(bx, by, bw, bh, color=(255, 0, 255, 0), thickness=3)
                pl.osd_img.draw_cross(tx, ty, color=(255, 255, 0, 0), size=12, thickness=2)
            else:
                hit_streak = 0
                if locked and time.ticks_diff(now_ms, last_seen_ms) > LOST_HOLD_MS:
                    locked = False

            # 定时向 MCU_B 发送视觉目标帧
            if time.ticks_diff(now_ms, last_uart_ms) >= UART_SEND_INTERVAL_MS:
                last_uart_ms = now_ms
                if locked:
                    send_vision_frame(uart, 1, smooth_err_x, smooth_prox_y)
                else:
                    send_vision_frame(uart, 0, 0, 0)

            # LCD 左上角状态栏
            fps = clock.fps()
            if locked:
                hud = "LOCK X:%+4d Y:%3d FPS:%.1f" % (int(smooth_err_x), int(smooth_prox_y), fps)
                hud_color = (255, 0, 255, 0)
            else:
                hud = "SEARCH  FPS:%.1f" % fps
                hud_color = (255, 255, 255, 0)
            pl.osd_img.draw_string_advanced(10, 10, 28, hud, color=hud_color)

            pl.show_image()
            gc.collect()
    except KeyboardInterrupt:
        print("[K230] Stopped by user.")
    except Exception as e:
        sys.print_exception(e)
    finally:
        try:
            send_vision_frame(uart, 0, 0, 0)
        except Exception:
            pass
        yolo.deinit()
        pl.destroy()


if __name__ == "__main__":
    run_app()
