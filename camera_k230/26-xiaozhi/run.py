#!/usr/bin/env python3
"""
小智语音助手 - MicroPython版本启动脚本
"""
import sys
sys.path.append("/sdcard/examples/26-xiaozhi")

import time
import _thread
import ujson
import usocket
import ssl
from machine import FPIOA, Pin
from xiaozhiclient import XiaoZhiClient
from lvgl_ai import XiaoZhi_UI
from libs.DisplayConfig import DisplayImage
from state import ListenMode, MessageBuilder, session_manager
import lvgl as lv

# ========================= 用户配置 =========================
# 项目运行参数统一在这里修改，其他文件不需要修改。
PROJECT_CONFIG = {
    "hardware": {
        # 立创·庐山派 K230-CanMV（标准版）：板载用户按键 GPIO53（下拉输入，按下为高电平 1）
        # 注：若使用庐山派 Lite-K230D，请改为 key_pin=64, led_pin=66, led_active_level=1
        "key_pin": 53,
        "key_active_level": 1,
        # 立创·庐山派 K230-CanMV（标准版）：板载 RGB LED 绿灯 GPIO20（红62/绿20/蓝63，低电平 0 点亮）
        "led_pin": 20,
        "led_active_level": 0,
    },
    "network": {
        # 可选值：default、lan、wifi_sta
        "type": "wifi_sta",
        # Wi-Fi 设备可选值：auto、usb、sdio、spi
        "wlan_device": "auto",
        "timeout": 20,
        "ssid": "hid84149210的Mate 70",
        "password": "11111111",
    },
    "xiaozhi": {
        "ota_url": "https://api.tenclass.net/xiaozhi/ota/",
        "websocket_url": "wss://api.tenclass.net:443/xiaozhi/v1/",
    },
    "webtts": {
        "app_id": "",
        "api_key": "",
        "api_secret": "",
        "sample_rate": 16000,
        "voice_name": "xiaoyan",
        "speed": 50,
    },
}
# ============================================================


def _apply_lushan_hardware_patch(client, hardware):
    """兼容从 SD 卡只读导入旧版 xiaozhiclient.py 时的硬件电平适配。

    在 IDE 中直接运行本文件（不修改 SD 卡）时，板端导入的是
    /sdcard/examples/26-xiaozhi/xiaozhiclient.py，其按键写死为 PULL_UP + 低电平有效。
    这里在运行期将按键和 LED 重新适配为庐山派硬件极性。
    """
    if getattr(client, "_SUPPORTS_ACTIVE_LEVEL", False):
        return

    key_pin = hardware["key_pin"]
    led_pin = hardware["led_pin"]
    key_active_level = hardware.get("key_active_level", 1)
    led_active_level = hardware.get("led_active_level", 0)
    key_pull = Pin.PULL_DOWN if key_active_level == 1 else Pin.PULL_UP

    fpioa = FPIOA()
    fpioa.set_function(key_pin, getattr(FPIOA, "GPIO%d" % key_pin))
    fpioa.set_function(led_pin, getattr(FPIOA, "GPIO%d" % led_pin))

    # 关键：K230 CanMV 中销毁旧 Pin 对象（GC 回收）会在内核注销该 GPIO，
    # 导致后续 value() 报 "set pin(xx) failed" 且读值异常。必须原地 .init() 复用原对象！
    if client.pin_led is not None:
        client.pin_led.init(Pin.OUT, pull=Pin.PULL_NONE, drive=7)
    else:
        client.pin_led = Pin(led_pin, Pin.OUT, pull=Pin.PULL_NONE, drive=7)
    client.pin_led.value(1 - led_active_level)

    if client.key_pin is not None:
        client.key_pin.init(Pin.IN, pull=key_pull, drive=7)
    else:
        client.key_pin = Pin(key_pin, Pin.IN, pull=key_pull, drive=7)

    def _set_led(on):
        client.pin_led.value(led_active_level if on else (1 - led_active_level))

    def _is_key_pressed():
        return client.key_pin.value() == key_active_level

    def _patched_gpio_triggle_thread():
        time.sleep(1)
        gpio_triggle = False
        while client.gpio_triggle_thread_run:
            if _is_key_pressed():
                time.sleep_ms(20)
                if _is_key_pressed():
                    _set_led(True)
                    if not client.websocket_started:
                        client.status_callback("网络连接中，请稍后。。。。")
                        client.connect_to_server()
                        continue

                    if not client.audio_manager.get_recorde_status():
                        print("按键按下，开始录音...")
                        client.audio_manager.stop_playing()
                        session_manager.set_audio_upload_enabled(True)
                        client.start_listening(mode=ListenMode.MODE_MANUAL)
                        client.status_callback("等待您的指令")
                        gpio_triggle = True
                        client.audio_manager.start_recording(client.send_audio)
                    time.sleep_ms(50)
            else:
                if gpio_triggle:
                    print("按键松开，停止录音")
                    _set_led(False)
                    gpio_triggle = False
                    if client.audio_manager.stop_recording() == 0:
                        client.stop_listening()
                        client.status_callback("获取指令结束")
                        time.sleep(1)
                    client.status_callback("等待按键唤醒")
                else:
                    time.sleep_ms(50)

            if (client.websocket_started and not client.wake_up_xiaozhi
                    and session_manager.can_send_audio()):
                client.send_iot()
                client.send_iot_state()
                client.wake_up_xiaozhi = True
                client.status_callback("等待按键唤醒")

    client.gpio_triggle_thread = _patched_gpio_triggle_thread
    print("已启用庐山派按键/LED 极性运行期适配: key=GPIO%d(有效=%d), led=GPIO%d(点亮=%d)" %
          (key_pin, key_active_level, led_pin, led_active_level))


def _decode_chunked_body(data):
    out = bytearray()
    pos = 0
    total = len(data)
    while pos < total:
        line_end = data.find(b"\r\n", pos)
        if line_end < 0:
            break
        size_str = data[pos:line_end].split(b";", 1)[0].strip()
        if not size_str:
            break
        chunk_len = int(size_str, 16)
        pos = line_end + 2
        if chunk_len == 0:
            break
        out.extend(data[pos:pos + chunk_len])
        pos += chunk_len + 2
    return bytes(out)


def _post_vision_photo(url, token, device_id, client_id, question, jpeg_bytes, redirects=2):
    try:
        return _post_vision_photo_once(
            url, token, device_id, client_id, question, jpeg_bytes, redirects
        )
    except OSError as e:
        if url.startswith("http://"):
            https_url = "https://" + url[7:]
            print("HTTP 视觉接口连接失败(%s)，自动切换 HTTPS: %s" % (e, https_url))
            return _post_vision_photo_once(
                https_url, token, device_id, client_id, question, jpeg_bytes, redirects
            )
        raise


def _post_vision_photo_once(url, token, device_id, client_id, question, jpeg_bytes, redirects=2):
    target = url
    is_https = False
    if target.startswith("https://"):
        is_https = True
        rest = target[8:]
        default_port = 443
    elif target.startswith("http://"):
        rest = target[7:]
        default_port = 80
    else:
        rest = target
        default_port = 80

    parts = rest.split("/", 1)
    host_port = parts[0]
    path = "/" + parts[1] if len(parts) > 1 else "/"
    if ":" in host_port:
        host, port_s = host_port.split(":", 1)
        port = int(port_s)
    else:
        host = host_port
        port = default_port

    boundary = "----XiaoZhiK230Boundary7MA4YWxk"
    q_bytes = (question or "请描述你看到的画面").encode("utf-8")
    part1 = (
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"question\"\r\n\r\n"
    ).encode("utf-8") + q_bytes + b"\r\n"
    part2_head = (
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"file\"; filename=\"camera.jpg\"\r\n"
        "Content-Type: image/jpeg\r\n\r\n"
    ).encode("utf-8")
    tail = ("\r\n--" + boundary + "--\r\n").encode("utf-8")
    content_len = len(part1) + len(part2_head) + len(jpeg_bytes) + len(tail)

    header_lines = [
        "POST %s HTTP/1.1" % path,
        "Host: %s" % host_port,
        "User-Agent: k230_canmv_lckfb/1.0",
        "Device-Id: %s" % device_id,
        "Client-Id: %s" % client_id,
        "Content-Type: multipart/form-data; boundary=%s" % boundary,
        "Content-Length: %d" % content_len,
        "Connection: close",
    ]
    if token:
        header_lines.append("Authorization: Bearer %s" % token)
    req_head = ("\r\n".join(header_lines) + "\r\n\r\n").encode("utf-8")

    sock = None
    try:
        addr_info = usocket.getaddrinfo(host, port, usocket.AF_INET, usocket.SOCK_STREAM)
        addr = addr_info[0][-1]
        sock = usocket.socket(usocket.AF_INET, usocket.SOCK_STREAM)
        sock.settimeout(20)
        sock.connect(addr)
        if is_https:
            sock = ssl.wrap_socket(sock, server_hostname=host)

        def _write_all(buf):
            mv = memoryview(buf)
            sent = 0
            n = len(mv)
            while sent < n:
                w = sock.write(mv[sent:sent + 2048])
                if not w:
                    raise OSError("socket write truncated")
                sent += w

        _write_all(req_head)
        _write_all(part1)
        _write_all(part2_head)
        _write_all(jpeg_bytes)
        _write_all(tail)

        resp = bytearray()
        while True:
            chunk = sock.read(1024)
            if not chunk:
                break
            resp.extend(chunk)
    finally:
        if sock:
            try:
                sock.close()
            except Exception:
                pass

    raw = bytes(resp)
    sep = raw.find(b"\r\n\r\n")
    if sep < 0:
        raise ValueError("invalid vision http response")
    head_text = raw[:sep].decode("utf-8", "ignore")
    body = raw[sep + 4:]
    lines = head_text.split("\r\n")
    status_code = int(lines[0].split(" ", 2)[1])
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()

    if status_code in (301, 302, 307, 308) and redirects > 0 and "location" in headers:
        return _post_vision_photo(
            headers["location"], token, device_id, client_id, question, jpeg_bytes, redirects - 1
        )

    if "chunked" in headers.get("transfer-encoding", "").lower():
        body = _decode_chunked_body(body)

    body_text = body.decode("utf-8", "ignore")
    if status_code != 200:
        raise RuntimeError("vision HTTP %d: %s" % (status_code, body_text[:200]))
    return body_text


def _apply_mcp_vision_patch(client, capture_photo_cb):
    """为小智注册 MCP 视觉拍照工具 self.camera.take_photo（兼容 SD 卡原版 xiaozhiclient.py）。"""
    if getattr(client, "_SUPPORTS_MCP_VISION", False):
        client.register_camera_callback(capture_photo_cb)
        return

    vision_state = {"url": "", "token": "", "busy": False}

    def _send_mcp(session_id, payload):
        if not client.websocket_started:
            return -1
        msg = MessageBuilder.build_mcp_message(
            session_id=session_id or client.session_id,
            payload=payload,
        )
        return client.ws_client.send_text(ujson.dumps(msg))

    def _send_result(session_id, req_id, result):
        return _send_mcp(session_id, {
            "jsonrpc": "2.0",
            "id": req_id,
            "result": result,
        })

    def _send_error(session_id, req_id, code, message):
        return _send_mcp(session_id, {
            "jsonrpc": "2.0",
            "id": req_id,
            "error": {"code": code, "message": message},
        })

    def _take_photo_worker(session_id, req_id, question):
        try:
            if not vision_state["url"]:
                raise RuntimeError("vision url is not configured")
            if client.status_callback:
                client.status_callback("正在拍照识别...")
            print("MCP拍照识物: question=%s" % question)
            jpeg_bytes = capture_photo_cb()
            if not jpeg_bytes:
                raise RuntimeError("failed to capture photo from camera")
            print("MCP拍照完成: %d bytes，正在上传分析..." % len(jpeg_bytes))
            result_text = _post_vision_photo(
                vision_state["url"],
                vision_state["token"],
                client.config.mac_address,
                client.config.uuid,
                question,
                jpeg_bytes,
            )
            print("MCP识物返回: %s" % result_text[:200])
            _send_result(session_id, req_id, {
                "content": [{"type": "text", "text": result_text}],
                "isError": False,
            })
        except Exception as e:
            print("MCP拍照识物异常: %s" % e)
            _send_result(session_id, req_id, {
                "content": [{"type": "text", "text": "拍照识别失败: %s" % e}],
                "isError": True,
            })
        finally:
            vision_state["busy"] = False

    def _patched_hanle_mcp_message(message):
        print("收到mcp消息 %s" % message)
        data = message.get("data", message) if isinstance(message, dict) else {}
        payload = data.get("payload", {}) if isinstance(data, dict) else {}
        if not isinstance(payload, dict):
            return

        session_id = data.get("session_id") or client.session_id
        method = payload.get("method", "")
        req_id = payload.get("id", None)
        params = payload.get("params", {}) or {}
        if req_id is None:
            return

        if method == "initialize":
            vision = params.get("capabilities", {}).get("vision", {})
            if isinstance(vision, dict) and vision.get("url"):
                vision_state["url"] = vision.get("url", "")
                vision_state["token"] = vision.get("token", "")
                print("MCP视觉接口已配置: %s" % vision_state["url"])
            _send_result(session_id, req_id, {
                "protocolVersion": "2024-11-05",
                "capabilities": {"tools": {}},
                "serverInfo": {
                    "name": "k230_canmv_lckfb",
                    "version": "1.0.0",
                },
            })
        elif method == "ping":
            _send_result(session_id, req_id, {})
        elif method == "tools/list":
            cursor = params.get("cursor", "")
            tools = []
            if not cursor:
                tools.append({
                    "name": "self.camera.take_photo",
                    "description": (
                        "Take a photo and explain it. Use this tool after the user asks you to see something.\n"
                        "Args:\n"
                        "  `question`: The question that you want to ask about the photo.\n"
                        "Return:\n"
                        "  A JSON object that provides the photo information."
                    ),
                    "inputSchema": {
                        "type": "object",
                        "properties": {
                            "question": {"type": "string"},
                        },
                        "required": ["question"],
                    },
                })
            _send_result(session_id, req_id, {"tools": tools})
        elif method == "tools/call":
            tool_name = params.get("name", "")
            arguments = params.get("arguments", {}) or {}
            if tool_name == "self.camera.take_photo":
                if vision_state["busy"]:
                    _send_result(session_id, req_id, {
                        "content": [{"type": "text", "text": "相机正在拍照识别中，请稍候"}],
                        "isError": True,
                    })
                    return
                vision_state["busy"] = True
                question = arguments.get("question", "请描述你看到的画面")
                _thread.start_new_thread(_take_photo_worker, (session_id, req_id, question))
            else:
                _send_error(session_id, req_id, -32601, "Unknown tool: %s" % tool_name)
        else:
            _send_error(session_id, req_id, -32601, "Method not found: %s" % method)

    client._hanle_mcp_message = _patched_hanle_mcp_message
    client._mcp_vision_state = vision_state
    print("已启用 MCP 视觉识物能力 (self.camera.take_photo)")


def main(project_config=PROJECT_CONFIG):
    """运行小智项目。"""
    hardware = project_config["hardware"]
    print("=" * 50)
    print("小智语音助手 - MicroPython版本")
    print("按键GPIO=%d, LED GPIO=%d" %
          (hardware["key_pin"], hardware["led_pin"]))
    print("=" * 50)
    
    
    # 回调函数定义
    def audio_download_callback(data, size):
        """音频下载回调"""
        pass
        #print(f"收到服务器音频数据: {size} bytes")
        # 在这里播放音频

    def status_callback(status):
        xiaozhi_gui.Update_status(status)
               
    def tts_state_callback(state):
        """TTS状态回调"""
        if state == 1:
            print("TTS开始播放")
            xiaozhi_gui.set_tts_playing(True)
            xiaozhi_gui.Update_status("说话中")
        else:
            print("TTS播放结束")
            xiaozhi_gui.set_tts_playing(False)
            xiaozhi_gui.Update_status("说话结束")
            
    def ws_state_callback(connected):
        """WebSocket状态回调"""
        if not xiaozhi_gui.ui_alive:
            return
        if connected:
            print("WebSocket连接成功")
            xiaozhi_gui.Update_status("网络已连接")
        else:
            print("WebSocket连接断开")
            xiaozhi_gui.Update_status("网络连接中断")
            time.sleep(1)
            if xiaozhi_gui.ui_alive:
                xiaozhi_gui.Update_status("等待按键唤醒")
            
    def text_callback(text):
        xiaozhi_gui.Update_text(text)
        
    def llm_callback(llm):
        xiaozhi_gui.Update_llm(llm)

    def capture_photo_jpeg():
        """从运行中的摄像头抓拍当前 RGBP888 帧，经 AI2D 转为标准 RGB888 并压缩为 JPEG。"""
        img = None
        for _ in range(20):
            img = xiaozhi_gui.img_2
            if img is not None:
                break
            time.sleep_ms(50)
        if img is None:
            raise RuntimeError("摄像头画面尚未就绪")
        resizer = DisplayImage([640, 360], planar=True)
        try:
            rgb_img = resizer.run(img.to_numpy_ref())
            jpeg_img = rgb_img.to_jpeg(quality=75)
            raw = bytes(jpeg_img.bytearray())
        finally:
            try:
                resizer.deinit()
            except Exception:
                pass
        if len(raw) < 4 or raw[0] != 0xFF or raw[1] != 0xD8:
            raise RuntimeError("JPEG 编码结果无效")
        return raw

    xiaozhi_client = XiaoZhiClient.get_instance(project_config)
    xiaozhi_gui = XiaoZhi_UI()
    xiaozhi_gui.user_gui_init()

    # 初始化设备
    print("正在初始化设备...")
    if xiaozhi_client.init_device(
            audio_download_callback,
            tts_state_callback,
            ws_state_callback) != 0:
        print("设备初始化失败")
        return

    _apply_lushan_hardware_patch(xiaozhi_client, hardware)
    _apply_mcp_vision_patch(xiaozhi_client, capture_photo_jpeg)
    print("设备初始化成功")
    
    # 激活设备
    print("正在激活设备...")
    if xiaozhi_client.active_device() != 0:
        print("设备激活失败")
        return
        
    print("设备激活成功")
    
    # 连接到服务器
    print("正在连接到小智服务器...")
    xiaozhi_client.connect_to_server()
    
    xiaozhi_client.register_update_callback(text_callback, llm_callback, status_callback)
    
    xiaozhi_client.start_key_trigle_thread()
    
    xiaozhi_client.start_face_wakeup_thread()
    
    print("小智语音助手已启动，按Ctrl+C退出")
    
    try:
        # 主循环
        while True:
            xiaozhi_gui.flush_ui_updates()
            time.sleep_ms(lv.task_handler())
            if xiaozhi_gui.get_person():
                xiaozhi_client.connect_to_server()
            reg_result, reg_name =  xiaozhi_gui.get_reg_result()
            xiaozhi_client.update_reg_result(reg_result, reg_name)
    except KeyboardInterrupt:
        print("\n正在关闭小智语音助手...")
    except Exception as e:
        # CanMV IDE 停止按钮抛的是 Exception("IDE interrupt")，不是 KeyboardInterrupt
        if "IDE interrupt" in str(e):
            print("\n正在关闭小智语音助手...")
        else:
            raise
    finally:
        # 停人脸 → 停 WS/音频；Display/LVGL 交给 [mpy] exit, reset，避免 lv already deinited
        try:
            xiaozhi_gui.begin_exit()
        except Exception as e:
            print("begin_exit: %s" % e)
        try:
            xiaozhi_client.deinit_device()
        except Exception as e:
            print("deinit_device: %s" % e)
        try:
            xiaozhi_gui.user_gui_deinit(release_display=False)
        except Exception as e:
            print("user_gui_deinit: %s" % e)
        print("小智语音助手已关闭")

if __name__ == "__main__":
    main()
