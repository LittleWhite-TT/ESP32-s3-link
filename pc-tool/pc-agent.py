#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32-S3 MacroPad v5.13.0 电脑端伴侣程序（pc-agent.py）

作用：
  通过 USB 串口（固件自带的 CDC 配置口，115200）向 MacroPad 的 ST7735S 屏幕推送：
    - 电脑状态：CPU / 内存 / GPU 占用、CPU / GPU 温度、网络速率、CPU 频率
    - 天气：Open-Meteo 免费接口（无需 API Key），按城市或经纬度查询；
            含风速与空气质量（欧洲 AQI + PM2.5，获取失败不影响天气主体）
    - 动画：把 GIF / 图片缩放到 160x128 后以 RGB565 二进制帧推流到「动画」页
  同时后台运行“游戏/音乐遥测桥”（v5.8.2，默认开启，--no-game-bridge 可关闭）：
    - 欧卡2 (ETS2)：读取游戏目录已安装的遥测插件共享内存 Local\\Ets2TelemetryServer
    - CS2：本机 HTTP 接收游戏 GSI（自动写入 gamestate_integration_macropad.cfg，端口 3052）
    - 两类游戏遥测都打包成紧凑 UDP 包，按设备当前 IP 发到 UDP 20779（WiFi），
      设备在“游戏模式”页双击编码器即可在 DiRT / 欧卡2 / CS2 之间切换
    - 音乐模式（v5.4.0 / v5.5.0）：通过 Windows SMTC（winsdk）读取正在播放的歌名 / 歌手 / 进度 / 播放状态，
      按歌名 + 歌手从网易云音乐拉取 LRC 同步歌词（缓存），2Hz 发到设备 UDP 20780；
      v5.5.0 起酷狗音乐（20.1.x，SMTC 时间轴恒为 0）额外通过只读内存时间轴读取播放位置 / 总时长；
      v5.6.0 起通过 WASAPI 回环（soundcard + numpy）采集系统音频，计算 16 段频谱 / 电平 / 节拍脉冲随包发送（15Hz）
    - 收音机 FM（v5.11.0）：按设备 RADIO? 状态用 Windows MediaPlayer 播放网络电台，WASAPI 回环频谱联动音乐页 / 收音机页；
      v5.11.3 起设备端「电脑音量」= Windows 默认播放设备系统主音量（Core Audio，纯 ctypes）：设备调节 → 电脑系统音量，
      鼠标 / 键盘改电脑音量 → 自动 RADIO vol= 写回设备，双向同步；无音频输出设备时退回仅调节播放器音量
      v5.10.7 起音乐模式 SMTC 轮询重构：会话管理器只请求一次并缓存、查询放到独立 smtc-worker 线程（约 3Hz）、
      多会话优先选正在播放的会话、连续失败退避重建；15Hz 发送线程不再被 SMTC 慢查询 / 超时阻塞

设计：
  - 只发文本命令 PC / WEA / ANIMSTREAM，不占用 HID 键盘/手柄输出
  - 固件 v5.0.0 起设备端自带 WiFi + 在线天气/NTP（在配置工具网页或屏幕菜单里设置），
    不运行本程序也能显示在线天气 / 网络信息页；本程序仍可推送电脑状态、GIF 与电脑端天气
  - 同一时间只能有一个程序占用串口：常规模式运行本程序时请关闭配置工具网页、Arduino 串口监视器
  - v5.1.0 新增 --yield-port：每次推送后释放串口并休眠到下次推送，方便随时用配置工具改配置；
    配置工具占用串口期间本程序自动等待，配置工具断开后自动恢复推送（不能与 --gif 推流同时使用）
  - v5.1.0 新增 --log-file：把日志写入文件（配合 pythonw / 开机自启脚本隐藏运行时查看运行状态）
  - 设备固件要求 v4.0.0+（INFO? 含 display 能力位、protocol >= 3；v5.0.0 为 protocol 4，v5.1.0 为 protocol 5，
    v5.8.2 为 protocol 11），旧固件会给出明确提示
  - 连接 v4.0.0 固件（无 aqi 能力位 / protocol < 4）时，WEA 命令自动只发 v4 认识的字段，
    省略 wind / aqi / pm25（v4 对未知字段返回 ERR:unknown field）

安装依赖：
  pip install pyserial psutil            # 必需
  pip install Pillow                     # 仅 --gif 需要
  pip install winsdk                     # 音乐模式（Windows SMTC）需要；不装则其他功能照常
  pip install soundcard numpy            # 音乐律动（WASAPI 系统音频回环频谱）需要；不装则频谱保持静止

常用示例：
  python pc-agent.py                         # 自动探测串口，只推电脑状态
  python pc-agent.py --port COM5             # 指定串口（或设置环境变量 MACROPAD_PORT）
  python pc-agent.py --city Beijing          # 电脑状态 + 天气（建议英文/拼音城市名）
  python pc-agent.py --lat 39.90 --lon 116.40 --city-label Beijing
  python pc-agent.py --gif cat.gif --fps 8   # 电脑状态 + GIF 推流（每 3 秒刷新一次状态）
  python pc-agent.py --gif cat.gif --once    # 推一轮状态并完整推一遍 GIF 后退出
  python pc-agent.py --list-ports            # 列出本机串口

文本协议（详见 docs/guide.md）：
  PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..
  WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..]
  ANIMSTREAM [ack=1] -> OK 后进入二进制推帧模式：
      [0xA5][0x5A][0x01] + 160*128*2 字节 RGB565 大端像素   = 一帧
      [0xA5][0x5A][0x00]                                   = 结束并回到文本模式，固件回 OK
      v5.10.11：固件 INFO? caps 含 anim-ack 时发送 ANIMSTREAM ack=1，每帧按「帧头+4096B」分块写入，
      每块 4096B 负载后等待设备回一行 ANIMACK 再发下一块（避免 USB CDC 接收队列溢出丢字节 → GIF 彩色斑点 / 帧错位）；
      旧固件回退 4096B 分块 + 5ms 间隔。
"""

from __future__ import annotations

import argparse
import asyncio
import atexit
import ctypes
import http.server
import json
import math
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import textwrap
import threading
import time
import traceback
import unicodedata
import urllib.error
import urllib.parse
import urllib.request

try:
    import ctypes.wintypes as _wt
except Exception:  # 非 Windows 平台仅禁用酷狗内存时间轴
    _wt = None

AGENT_VERSION = "5.13.0"
BAUDRATE = 115200

# v5.3/v5.4 本地图片 / GIF 文件限制（在线配置工具与 --gif 保持一致，避免超大文件卡死/耗尽内存）
IMG_MAX_STATIC_BYTES = 1024 * 1024          # 静态图片最大 1 MB
GIF_MAX_FILE_BYTES = 4 * 1024 * 1024        # GIF 最大 4 MB（v5.4 帧数上限降为 10）
IMG_MAX_DIM = 1000                          # 单边最大 1000px
IMG_MAX_AREA = 1000 * 1000                  # 像素面积最大 1,000,000
MUSIC_UDP_PORT = 20780
MUSIC_MAGIC0, MUSIC_MAGIC1, MUSIC_PACKET_VERSION = 0x4D, 0x55, 2   # v5.6：包尾追加 16 段音频频谱
MUSIC_RATE = 15.0                           # v5.6：音乐状态 / 歌词 / 频谱发送频率（15Hz；设备端 25fps 平滑插值）
MUSIC_BANDS = 16

# 推帧协议常量（必须与固件一致）
GIF_W = 160
GIF_H = 128
FRAME_BYTES = GIF_W * GIF_H * 2            # 40960
ANIM_SYNC_FRAME = b"\xA5\x5A\x01"
ANIM_END = b"\xA5\x5A\x00"
# v5.10.11：分块推帧（帧头 3B + 每 4096B 负载为一块）。固件支持 anim-ack 时逐块等 ANIMACK；
# 旧固件每块后留 5ms 间隔，避免 40KB 背靠背写入挤爆 USB CDC 接收队列导致丢字节（GIF 彩色斑点）。
ANIM_CHUNK_BYTES = 4096
ANIM_ACK_TIMEOUT = 4.0
ANIM_LEGACY_GAP = 0.005
FPS_MAX = 8    # v5.9.2：USB 串口实时推流每帧 40KB（约 90ms）上限约 8fps，更高会背靠背写导致设备接收掉速卡顿
GIF_MAX_FRAMES = 10

# 设备主动上报的事件行（等待命令回复时要跳过）
EVENT_PREFIXES = ("BTN_ACTION", "SOUND:", "BRIGHTNESS:", "WHEEL:", "DISP:", "GAME:", "RADIO:")


# ---------------------------------------------------------------------------
# 终端输出
# ---------------------------------------------------------------------------
def configure_console():
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            try:
                stream.reconfigure(errors="replace")
            except Exception:
                pass


_LOG_FP = None


def open_log_file(path):
    """--log-file：追加写入 UTF-8 日志；超过 2MB 时启动前轮换为 .old（pythonw / 开机自启隐藏运行时用）。"""
    global _LOG_FP
    try:
        full = os.path.abspath(path)
        parent = os.path.dirname(full)
        if parent:
            os.makedirs(parent, exist_ok=True)
        try:
            if os.path.exists(full) and os.path.getsize(full) > 2 * 1024 * 1024:
                old = full + ".old"
                try:
                    os.replace(full, old)
                except Exception:
                    pass
        except Exception:
            pass
        _LOG_FP = open(full, "a", encoding="utf-8")
    except Exception as exc:
        if sys.stderr:
            try:
                sys.stderr.write(f"[警告] 无法打开日志文件 {path}: {exc}\n")
            except Exception:
                pass


def _file_log(line):
    if _LOG_FP is None:
        return
    try:
        _LOG_FP.write(line + "\n")
        _LOG_FP.flush()
    except Exception:
        pass


def log(msg):
    line = time.strftime("[%H:%M:%S] ") + msg
    if sys.stdout:
        try:
            sys.stdout.write(line + "\n")
            sys.stdout.flush()
        except Exception:
            pass
    _file_log(line)


def warn(msg):
    line = time.strftime("[%H:%M:%S] ") + msg
    if sys.stderr:
        try:
            sys.stderr.write(line + "\n")
            sys.stderr.flush()
        except Exception:
            pass
    _file_log(line)


def _log_exception(prefix, exc):
    """v5.9.3：把未捕获异常 / 线程异常写入日志文件，便于定位（pythonw 无控制台时也不会静默消失）。"""
    try:
        import traceback as _tb
        tb = "".join(_tb.format_exception(type(exc), exc, exc.__traceback__)).rstrip()
        _file_log(time.strftime("[%H:%M:%S] ") + prefix + ": " + tb)
    except Exception:
        pass


def die(msg, code=2):
    line = "[错误] " + msg
    if sys.stderr:
        try:
            sys.stderr.write(line + "\n")
            sys.stderr.flush()
        except Exception:
            pass
    _file_log(line)
    raise SystemExit(code)


def die_missing(pkg, pip_name, hint=""):
    msg = f"缺少 Python 依赖：{pkg}\n        请先执行: {sys.executable} -m pip install {pip_name}"
    if hint:
        msg += "\n" + hint
    die(msg, 2)


try:
    import serial
    from serial.tools import list_ports
except ImportError:
    die_missing("pyserial", "pyserial", "        安装后重新运行本脚本。")

try:
    import psutil
except ImportError:
    die_missing("psutil", "psutil", "        只推 GIF 不需要 psutil 时仍需安装（脚本启动时会检查）。")


# ---------------------------------------------------------------------------
# 异常类型
# ---------------------------------------------------------------------------
class DeviceError(Exception):
    """与设备通信失败（断开 / 写超时 / 回复 ERR）"""


class DeviceTimeout(DeviceError):
    pass


class HandshakeError(Exception):
    """串口能打开但 PING / INFO? 没有正常回复"""


class OldFirmwareError(HandshakeError):
    """设备是 v3 或更早固件，不支持屏幕命令"""


class PortOpenError(Exception):
    pass


class NoDeviceError(Exception):
    pass


class WeatherError(Exception):
    pass


class GifError(Exception):
    pass


# ---------------------------------------------------------------------------
# 串口链路：按行读取 + 跳过事件 + 等待终端回复
# ---------------------------------------------------------------------------
class Link:
    def __init__(self, ser):
        self.ser = ser
        self.buf = bytearray()
        self.info = None

    def close(self):
        try:
            self.ser.close()
        except Exception:
            pass

    def write(self, data):
        try:
            self.ser.write(data)
        except serial.SerialException as exc:
            raise DeviceError(f"串口写入失败: {exc}")

    def send_line(self, text):
        self.write((text + "\n").encode("ascii", "replace"))

    def drain_input(self):
        try:
            n = self.ser.in_waiting
            if n:
                self.ser.read(n)
        except Exception:
            pass
        self.buf.clear()

    def read_line(self, timeout):
        deadline = time.monotonic() + timeout
        while True:
            nl = self.buf.find(b"\n")
            if nl >= 0:
                raw = bytes(self.buf[:nl])
                del self.buf[:nl + 1]
                return raw.decode("utf-8", "replace").strip()
            remain = deadline - time.monotonic()
            if remain <= 0:
                return None
            try:
                waiting = self.ser.in_waiting
            except serial.SerialException as exc:
                raise DeviceError(f"串口读取失败: {exc}")
            self.ser.timeout = min(0.05, max(0.005, remain))
            try:
                chunk = self.ser.read(waiting if waiting > 0 else 1)
            except serial.SerialException as exc:
                raise DeviceError(f"串口读取失败: {exc}")
            if chunk:
                self.buf.extend(chunk)
                # v5.10.1：单行上限 4096 → 65536。v5.10.0 固件 INFO? 的 JSON 已约 4173 字节（protocol 13 新增
                # pcStyles / netStyles / gameGaugeStyles / gameSettings / musicVis 等字段），旧上限会在收到换行前
                # 清空缓冲，导致握手报 “INFO? 没有返回 JSON”、pc-agent 一直等待设备。
                if len(self.buf) > 65536 and b"\n" not in self.buf:
                    self.buf.clear()

    def wait_response(self, timeout):
        """等待 OK / ERR:.. / JSON:.. / PONG；跳过按键、声音、切页等异步事件与开机横幅。"""
        deadline = time.monotonic() + timeout
        while True:
            remain = deadline - time.monotonic()
            if remain <= 0:
                return None
            line = self.read_line(remain)
            if line is None:
                return None
            if not line:
                continue
            if line.startswith(EVENT_PREFIXES):
                continue
            if line == "OK" or line.startswith(("ERR:", "JSON:", "PONG")):
                return line
            # 其它是开机横幅或噪声，忽略继续等

    def command(self, text, timeout=1.5):
        self.send_line(text)
        return self.wait_response(timeout)

    def command_ok(self, text, timeout=1.5):
        resp = self.command(text, timeout)
        name = text.split(" ", 1)[0]
        if resp is None:
            raise DeviceTimeout(f"{name} 超时无回复")
        if resp != "OK":
            raise DeviceError(f"{name} -> {resp}")
        return resp


# ---------------------------------------------------------------------------
# 串口探测：ESP32 原生 USB → CH340 / CP210x → FTDI → 其它 USB 串口
# ---------------------------------------------------------------------------
def _port_ids(p):
    vid, pid = p.vid, p.pid
    if vid is None or pid is None:
        m = re.search(r"VID:PID=([0-9A-Fa-f]{4}):([0-9A-Fa-f]{4})", p.hwid or "")
        if m:
            vid, pid = int(m.group(1), 16), int(m.group(2), 16)
    return vid, pid


def _is_usb_port(p):
    """只把 USB 串口当作候选；蓝牙虚拟串口、主板自带 COM1 等一律跳过。"""
    vid, _ = _port_ids(p)
    hwid = (p.hwid or "").upper()
    desc = ((p.description or "") + " " + (p.manufacturer or "")).lower()
    if "bluetooth" in desc or "蓝牙" in desc or hwid.startswith(("BTHENUM", "BTHMODEM")):
        return False
    if (p.device or "").upper() == "COM1":
        return False
    if vid is not None:
        return True
    return "USB" in hwid or "VID:PID" in hwid


def port_rank(p):
    vid, _ = _port_ids(p)
    if vid == 0x303A:
        return 0          # ESP32-S3 原生 USB CDC (TinyUSB)
    if vid in (0x1A86, 0x10C4):
        return 1          # CH340 / CP210x
    if vid == 0x0403:
        return 2          # FTDI
    return 3


def _dev_key(dev):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", dev or "")]


def list_serial_ports():
    ports = [p for p in list_ports.comports() if _is_usb_port(p)]
    return sorted(ports, key=lambda p: (port_rank(p), _dev_key(p.device)))


def cmd_list_ports():
    ports = list_serial_ports()
    if not ports:
        print("没有发现 USB 串口设备（检查 USB 数据线 / 驱动，或板子是否已烧录本固件）。")
        return 1
    print("检测到的 USB 串口（自动探测按此顺序尝试）：")
    for p in ports:
        vid, pid = _port_ids(p)
        ids = f"{vid:04X}:{pid:04X}" if vid is not None and pid is not None else "----:----"
        tag = {0: "<- ESP32 原生 USB（优先）", 1: "<- CH340 / CP210x", 2: "<- FTDI"}.get(port_rank(p), "")
        desc = " ".join(x for x in (p.description, f"[{p.manufacturer}]" if p.manufacturer else "") if x)
        print(f"  {p.device:<12} VID:PID={ids}  {desc}  {tag}".rstrip())
    return 0


def open_serial(port):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = BAUDRATE
    ser.bytesize = serial.EIGHTBITS
    ser.parity = serial.PARITY_NONE
    ser.stopbits = serial.STOPBITS_ONE
    ser.timeout = 0.05
    ser.write_timeout = 5.0
    ser.xonxoff = False
    ser.rtscts = False
    ser.dsrdtr = False
    # ESP32-S3 原生 USB（VID 0x303A，TinyUSB CDC）只有在主机 DTR=1 时 tud_cdc_connected() 才为真，
    # 固件的 Serial 才会真正把数据发出来；DTR=0 时设备能收到命令但主机收不到任何回复。
    # 而 CH340 / CP2102 / FTDI 等 UART 桥的 DTR/RTS 接着自动复位电路，保持 False 避免复位或进入下载模式。
    native_usb = False
    try:
        for p in list_ports.comports():
            if (p.device or "").upper() == (port or "").upper():
                native_usb = (_port_ids(p)[0] == 0x303A)
                break
    except Exception:
        native_usb = False
    try:
        ser.dtr = bool(native_usb)
        ser.rts = False
    except Exception:
        pass
    try:
        ser.open()
    except serial.SerialException as exc:
        raise PortOpenError(f"无法打开 {port}: {exc}")
    if native_usb:
        try:
            ser.dtr = True
            ser.rts = False
        except Exception:
            pass
    return ser


def handshake(ser):
    """PING -> PONG，INFO? -> 检查 v4 屏幕能力；失败时关闭串口并抛异常。"""
    link = Link(ser)
    try:
        time.sleep(0.08)
        link.drain_input()
        pong = False
        for _ in range(3):
            if link.command("PING", timeout=0.6) == "PONG":
                pong = True
                break
            time.sleep(0.12)
            link.drain_input()
        if not pong:
            raise HandshakeError("PING 没有返回 PONG（可能不是 MacroPad 串口，或设备未运行）")
        # v5.10.1：INFO? 响应已超过 4KB，等待时间放宽到 3 秒；并清掉残留回复后最多尝试 4 次。
        # 暂停 → 立即启动 pc-agent 时，设备串口发送队列里可能还留着上一条连接未发完的回复（OK / 事件），
        # 或者 INFO? 因队列暂时放不下而被固件丢弃；直接读到的第一行可能不是 JSON 或等到超时。
        # 清空残留并重试即可稳定连接，不必等下一轮 10 秒重连。
        resp = None
        for info_try in range(4):
            link.drain_input()
            resp = link.command("INFO?", timeout=3.0)
            if resp and resp.startswith("JSON:"):
                break
            time.sleep(0.25 * (info_try + 1))
        if not resp or not resp.startswith("JSON:"):
            raise HandshakeError("INFO? 没有返回 JSON")
        try:
            info = json.loads(resp[5:])
        except Exception:
            raise HandshakeError("INFO? 返回内容无法解析")
        if not isinstance(info, dict):
            raise HandshakeError("INFO? 返回格式不对")
        version = str(info.get("version", "?"))
        try:
            protocol = int(info.get("protocol", 0))
        except Exception:
            protocol = 0
        caps = info.get("caps") if isinstance(info.get("caps"), list) else []
        if protocol < 3 or "display" not in caps:
            raise OldFirmwareError(
                f"设备固件 v{version}（protocol {protocol}）不支持屏幕显示，需要 v4.0.0 及以上固件（v5.0.0 为 protocol 4）")
        link.info = info
        return link
    except Exception:
        try:
            ser.close()
        except Exception:
            pass
        raise


def try_port(port):
    ser = open_serial(port)
    return handshake(ser)


def connect_explicit(port):
    try:
        return try_port(port), port
    except OldFirmwareError:
        raise
    except (PortOpenError, HandshakeError, DeviceError, serial.SerialException, OSError) as exc:
        raise NoDeviceError(str(exc))


def connect_auto():
    ports = list_serial_ports()
    if not ports:
        raise NoDeviceError("没有发现 USB 串口设备（检查数据线 / 驱动 / 是否已烧录固件）")
    errors = []
    for p in ports:
        try:
            return try_port(p.device), p.device
        except OldFirmwareError as exc:
            raise OldFirmwareError(f"{p.device}: {exc}")
        except (PortOpenError, HandshakeError, DeviceError, serial.SerialException, OSError) as exc:
            errors.append(f"{p.device}: {exc}")
    raise NoDeviceError("没有探测到 v4.0.0 及以上 MacroPad（" + "；".join(errors) + "）")


# ---------------------------------------------------------------------------
# 电脑状态采集
# ---------------------------------------------------------------------------
def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


class Telemetry:
    def __init__(self):
        self.net_prev = None
        self.nv_fail = 0
        self.nv_disabled = shutil.which("nvidia-smi") is None
        self.temp_supported = hasattr(psutil, "sensors_temperatures")
        try:
            psutil.cpu_percent(interval=None)      # 预热：第一次调用只建立基准
        except Exception:
            pass
        self._read_net(time.monotonic())           # 网络速率基准

    def _read_net(self, now):
        try:
            io = psutil.net_io_counters()
        except Exception:
            return 0, 0
        if io is None:
            return 0, 0
        cur = (int(io.bytes_sent), int(io.bytes_recv))
        if self.net_prev is None:
            self.net_prev = (cur[0], cur[1], now)
            return 0, 0
        s0, r0, t0 = self.net_prev
        self.net_prev = (cur[0], cur[1], now)
        dt = now - t0
        if dt <= 0.05:
            return 0, 0
        up = max(0, cur[0] - s0) / dt / 1024.0
        down = max(0, cur[1] - r0) / dt / 1024.0
        return int(clamp(round(up), 0, 1000000)), int(clamp(round(down), 0, 1000000))

    def _clock_mhz(self):
        try:
            f = psutil.cpu_freq()
        except Exception:
            return 0
        if not f:
            return 0
        try:
            cur = float(getattr(f, "current", 0) or 0)
        except (TypeError, ValueError):
            return 0
        if cur <= 0:
            return 0
        return int(clamp(round(cur), 0, 10000))

    def _cpu_temp(self):
        if not self.temp_supported:
            return -999
        try:
            temps = psutil.sensors_temperatures() or {}
        except Exception:
            return -999
        preferred = ("coretemp", "k10temp", "zenpower", "cpu_thermal", "soc_thermal", "cpu-thermal", "acpitz")
        keys = [k for k in preferred if k in temps] + [k for k in temps if k not in preferred]
        for k in keys:
            for entry in temps.get(k) or []:
                cur = getattr(entry, "current", None)
                if cur is None:
                    continue
                try:
                    cur = float(cur)
                except (TypeError, ValueError):
                    continue
                if -40.0 <= cur <= 150.0:
                    return int(clamp(round(cur), -100, 200))
        return -999

    def _gpu(self):
        if self.nv_disabled:
            return -1, -999
        try:
            flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
            out = subprocess.run(
                ["nvidia-smi", "--query-gpu=utilization.gpu,temperature.gpu", "--format=csv,noheader,nounits"],
                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=1.5,
                creationflags=flags, check=False)
            text = (out.stdout or b"").decode("utf-8", "replace").strip()
            if out.returncode != 0 or not text:
                self.nv_fail += 1
                if self.nv_fail >= 3:
                    self.nv_disabled = True
                return -1, -999
            parts = [x.strip() for x in text.splitlines()[0].split(",")]
            util, temp = -1, -999
            if len(parts) >= 1:
                try:
                    util = int(clamp(round(float(parts[0])), 0, 100))
                except ValueError:
                    util = -1
            if len(parts) >= 2:
                try:
                    t = round(float(parts[1]))
                    if -100 <= t <= 200:
                        temp = int(t)
                except ValueError:
                    temp = -999
            self.nv_fail = 0
            return util, temp
        except FileNotFoundError:
            self.nv_disabled = True
            return -1, -999
        except Exception:
            self.nv_fail += 1
            if self.nv_fail >= 3:
                self.nv_disabled = True
            return -1, -999

    def collect(self):
        try:
            cpu = int(clamp(round(psutil.cpu_percent(interval=None)), 0, 100))
        except Exception:
            cpu = 0
        try:
            mem = int(clamp(round(psutil.virtual_memory().percent), 0, 100))
        except Exception:
            mem = 0
        gpu, gpu_temp = self._gpu()
        cpu_temp = self._cpu_temp()
        clock = self._clock_mhz()
        up, down = self._read_net(time.monotonic())
        return {"cpu": cpu, "mem": mem, "gpu": gpu, "cputemp": cpu_temp, "gputemp": gpu_temp,
                "up": up, "down": down, "clock": clock}

    @staticmethod
    def format_line(d):
        return (f"PC cpu={d['cpu']};mem={d['mem']};gpu={d['gpu']};cputemp={d['cputemp']};"
                f"gputemp={d['gputemp']};up={d['up']};down={d['down']};clock={d['clock']}")


def fmt_rate(kb):
    if kb < 1000:
        return f"{kb}K/s"
    return f"{kb / 1024.0:.1f}M/s"


def stats_summary(d):
    gpu = "-" if d["gpu"] < 0 else f"{d['gpu']}%"
    if d["gputemp"] > -100:
        gpu += f" {d['gputemp']}C"
    cpu = f"{d['cpu']}%"
    if d["cputemp"] > -100:
        cpu += f" {d['cputemp']}C"
    return (f"CPU {cpu} | RAM {d['mem']}% | GPU {gpu} | "
            f"up {fmt_rate(d['up'])} down {fmt_rate(d['down'])}")


# ---------------------------------------------------------------------------
# 天气（Open-Meteo，无需 API Key）
# ---------------------------------------------------------------------------
WMO_DESC = {
    0: "Clear sky", 1: "Mainly clear", 2: "Partly cloudy", 3: "Overcast",
    45: "Fog", 48: "Rime fog",
    51: "Light drizzle", 53: "Drizzle", 55: "Dense drizzle", 56: "Freezing drizzle", 57: "Freezing drizzle",
    61: "Light rain", 63: "Rain", 65: "Heavy rain", 66: "Freezing rain", 67: "Freezing rain",
    71: "Light snow", 73: "Snow", 75: "Heavy snow", 77: "Snow grains",
    80: "Light showers", 81: "Showers", 82: "Heavy showers", 85: "Snow showers", 86: "Snow showers",
    95: "Thunderstorm", 96: "Thunderstorm", 99: "Thunderstorm",
}


def wmo_desc(code):
    return WMO_DESC.get(int(code), "Unknown")


def ascify(text, maxlen, fallback=""):
    """转成固件能显示的 ASCII：去掉重音/非 ASCII，去掉协议分隔符 ; 和 =，限制长度。"""
    if text:
        s = unicodedata.normalize("NFKD", str(text))
        s = "".join(ch for ch in s if 0x20 <= ord(ch) <= 0x7E)
        s = s.replace(";", " ").replace("=", " ")
        s = " ".join(s.split())[:maxlen].strip()
        if s:
            return s
    return fallback[:maxlen]


def http_get_json(url):
    req = urllib.request.Request(url, headers={"User-Agent": f"ESP32-S3-MacroPad-pc-agent/{AGENT_VERSION}"})
    try:
        with urllib.request.urlopen(req, timeout=8) as resp:
            body = resp.read()
    except urllib.error.HTTPError as exc:
        raise WeatherError(f"天气接口 HTTP {exc.code}")
    except Exception as exc:
        raise WeatherError(f"网络请求失败: {exc}")
    try:
        return json.loads(body.decode("utf-8"))
    except Exception as exc:
        raise WeatherError(f"天气接口返回无法解析: {exc}")


class Weather:
    def __init__(self, args):
        self.city = args.city
        self.lat = args.lat
        self.lon = args.lon
        self.label = args.city_label
        self.geo = None

    def _geocode(self):
        params = urllib.parse.urlencode({"name": self.city, "count": 1, "language": "en", "format": "json"})
        data = http_get_json("https://geocoding-api.open-meteo.com/v1/search?" + params)
        results = data.get("results") or []
        if not results:
            raise WeatherError(f'找不到城市 "{self.city}"（换个英文/拼音城市名，或改用 --lat/--lon）')
        r = results[0]
        label = self.label or r.get("name") or self.city
        return {"lat": r["latitude"], "lon": r["longitude"], "label": label}

    def fetch(self, extended=True):
        """返回 (WEA 命令行, 摘要 dict)；失败抛 WeatherError。

        extended=True 时追加 v5.0.0 的 wind / aqi / pm25 字段；连接 v4.0.0 固件时
        传 False，只发 v4 固件认识的字段（v4 对未知字段返回 ERR:unknown field）。
        """
        if self.geo is None:
            if self.lat is not None and self.lon is not None:
                label = self.label or f"{self.lat:.2f},{self.lon:.2f}"
                self.geo = {"lat": self.lat, "lon": self.lon, "label": label}
            else:
                self.geo = self._geocode()
        params = urllib.parse.urlencode({
            "latitude": self.geo["lat"], "longitude": self.geo["lon"],
            "current": "temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m",
            "daily": "temperature_2m_max,temperature_2m_min",
            "forecast_days": 1, "timezone": "auto",
        })
        data = http_get_json("https://api.open-meteo.com/v1/forecast?" + params)
        cur = data.get("current") or {}
        daily = data.get("daily") or {}
        if cur.get("temperature_2m") is None:
            raise WeatherError("天气接口没有返回当前温度")
        try:
            temp = int(clamp(round(float(cur["temperature_2m"])), -90, 70))
        except (TypeError, ValueError):
            raise WeatherError("天气接口温度格式不对")
        hum = -1
        if cur.get("relative_humidity_2m") is not None:
            try:
                hum = int(clamp(round(float(cur["relative_humidity_2m"])), 0, 100))
            except (TypeError, ValueError):
                hum = -1
        wind = -1
        if cur.get("wind_speed_10m") is not None:
            try:
                wind = int(clamp(round(float(cur["wind_speed_10m"])), 0, 300))
            except (TypeError, ValueError):
                wind = -1
        code = 0
        if cur.get("weather_code") is not None:
            try:
                code = int(clamp(round(float(cur["weather_code"])), 0, 99))
            except (TypeError, ValueError):
                code = 0
        tmax_list = daily.get("temperature_2m_max") or []
        tmin_list = daily.get("temperature_2m_min") or []
        try:
            tmax = int(clamp(round(float(tmax_list[0])), -90, 70))
        except Exception:
            tmax = temp
        try:
            tmin = int(clamp(round(float(tmin_list[0])), -90, 70))
        except Exception:
            tmin = temp

        # 空气质量（欧洲 AQI + PM2.5）：单独接口，失败只留 -1，不影响天气主体
        aqi = -1
        pm25 = -1
        try:
            aq_params = urllib.parse.urlencode({
                "latitude": self.geo["lat"], "longitude": self.geo["lon"],
                "current": "european_aqi,pm2_5", "timezone": "auto",
            })
            aq = http_get_json("https://air-quality-api.open-meteo.com/v1/air-quality?" + aq_params)
            aq_cur = aq.get("current") or {}
            if aq_cur.get("european_aqi") is not None:
                aqi = int(clamp(round(float(aq_cur["european_aqi"])), 0, 500))
            if aq_cur.get("pm2_5") is not None:
                pm25 = int(clamp(round(float(aq_cur["pm2_5"])), 0, 2000))
        except Exception:
            aqi, pm25 = -1, -1

        city = ascify(self.geo["label"], 23, "Local")
        desc = ascify(wmo_desc(code), 23, "Unknown")
        line = (f"WEA city={city};temp={temp};desc={desc};hum={hum};"
                f"tmin={tmin};tmax={tmax};code={code}")
        if extended:
            line += f";wind={wind};aqi={aqi};pm25={pm25}"
        summary = {"city": city, "temp": temp, "desc": desc, "hum": hum,
                   "tmin": tmin, "tmax": tmax, "code": code,
                   "wind": wind, "aqi": aqi, "pm25": pm25}
        return line, summary


# ---------------------------------------------------------------------------
# GIF / 图片 -> 160x128 RGB565 大端帧
# ---------------------------------------------------------------------------
def rgb_to_rgb565be(raw_rgb):
    """RGB888 字节流 -> RGB565 大端字节流（固件以 swapBytes=false 原样推给 ST7735S）。"""
    r = raw_rgb[0::3]
    g = raw_rgb[1::3]
    b = raw_rgb[2::3]
    hi = bytes(((rv & 0xF8) | (gv >> 5)) for rv, gv in zip(r, g))
    lo = bytes((((gv & 0x1C) << 3) | (bv >> 3)) for gv, bv in zip(g, b))
    out = bytearray(len(hi) * 2)
    out[0::2] = hi
    out[1::2] = lo
    return bytes(out)


def load_gif_frames(path):
    """读取 GIF / 图片，等比缩放并居中贴到黑色 160x128 画布，返回 RGB565 大端帧列表。
    v5.3/v5.4：静态图片最大 1MB / 1000x1000 像素面积；GIF 最大 4MB / 1000x1000 像素面积 / 最多 10 帧。"""
    try:
        from PIL import Image
    except ImportError:
        die_missing("Pillow", "Pillow", "        只有 --gif 需要 Pillow；不用 --gif 可以不装。")
    try:
        file_size = os.path.getsize(path)
    except OSError as exc:
        raise GifError(f"无法读取文件信息: {path} ({exc})")
    if file_size > GIF_MAX_FILE_BYTES:
        raise GifError(f"文件过大（{file_size / 1048576.0:.2f} MB），最大允许 4 MB: {path}")
    try:
        im = Image.open(path)
    except Exception as exc:
        raise GifError(f"打不开图片/GIF: {path} ({exc})")
    try:
        n_frames = int(getattr(im, "n_frames", 1))
    except Exception:
        n_frames = 1
    n_frames = max(1, n_frames)
    if n_frames == 1 and file_size > IMG_MAX_STATIC_BYTES:
        raise GifError(f"静态图片过大（{file_size / 1048576.0:.2f} MB），最大允许 1 MB: {path}")
    w, h = im.size
    if w > IMG_MAX_DIM or h > IMG_MAX_DIM or w * h > IMG_MAX_AREA:
        raise GifError(f"图片尺寸过大（{w}x{h}），最大 1000x1000 像素（总面积 ≤ 1,000,000）: {path}")
    if n_frames > GIF_MAX_FRAMES:
        n_frames = GIF_MAX_FRAMES
    resample = getattr(Image, "Resampling", Image).LANCZOS
    frames = []
    for i in range(n_frames):
        try:
            im.seek(i)
        except EOFError:
            break
        try:
            fr = im.convert("RGBA")
        except Exception:
            fr = im.convert("RGB").convert("RGBA")
        scale = min(GIF_W / float(fr.width), GIF_H / float(fr.height))
        nw = max(1, min(GIF_W, int(round(fr.width * scale))))
        nh = max(1, min(GIF_H, int(round(fr.height * scale))))
        if (nw, nh) != (fr.width, fr.height):
            fr = fr.resize((nw, nh), resample)
        canvas = Image.new("RGBA", (GIF_W, GIF_H), (0, 0, 0, 255))
        canvas.paste(fr, ((GIF_W - nw) // 2, (GIF_H - nh) // 2), fr)   # 透明处透出黑底
        raw = canvas.convert("RGB").tobytes()
        frames.append(rgb_to_rgb565be(raw))
    if not frames:
        raise GifError(f"图片里没有可用帧: {path}")
    return frames


# ---------------------------------------------------------------------------
# v5.3 游戏遥测桥：ETS2（共享内存） + CS2（GSI HTTP）→ 设备 UDP 20779
# ---------------------------------------------------------------------------
PCGAME_UDP_PORT = 20779
PCGAME_MAGIC0, PCGAME_MAGIC1, PCGAME_VERSION = 0x4D, 0x50, 1
PCGAME_TYPE_ETS2, PCGAME_TYPE_CS2 = 1, 2
PCGAME_ETS2_SIZE, PCGAME_CS2_SIZE = 48, 36
PCGAME_ETS2_RATE = 10.0
PCGAME_CS2_RATE = 3.0
CS2_GSI_DEFAULT_PORT = 3052
CS2_GSI_TOKEN = "MACROPAD_GSI"
CS2_GSI_CONFIG_NAME = "gamestate_integration_macropad.cfg"
CS2_GSI_EXPIRE_SEC = 8.0

_IP_LOCK = threading.Lock()
_DEVICE_IP = None
_LAST_IP_QUERY = 0.0


def _valid_ipv4(s):
    parts = (s or "").strip().split(".")
    if len(parts) != 4:
        return False
    try:
        return all(0 <= int(p) <= 255 for p in parts)
    except ValueError:
        return False


def _ip_cache_path():
    base = os.environ.get("LOCALAPPDATA") or ""
    if not base:
        return None
    return os.path.join(base, "ESP32-S3-MacroPad", "device_ip.txt")


def _load_cached_device_ip():
    p = _ip_cache_path()
    if not p:
        return None
    try:
        if os.path.isfile(p):
            ip = open(p, encoding="utf-8", errors="ignore").read().strip()
            return ip if _valid_ipv4(ip) else None
    except Exception:
        pass
    return None


def _save_cached_device_ip(ip):
    p = _ip_cache_path()
    if not p:
        return
    try:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8") as f:
            f.write(ip + "\n")
    except Exception:
        pass


# DiRT Rally 2.0 的遥测目标 IP 写死在游戏硬件配置里；设备 WiFi IP 变化（DHCP）后
# 旧 IP 会收不到数据。pc-agent 拿到设备当前 IP 后顺手同步该配置（只改 <udp ... port="20778"> 的 ip / enabled）。
_DIRT_UDP_TAG_RE = re.compile(r'<udp\b[^>]*\bport="20778"[^>]*>', re.I)


def find_dirt_cfg_files():
    env = (os.environ.get("MACROPAD_DIRT_CFG") or "").strip()
    if env:
        return [env] if os.path.isfile(env) else []
    home = os.path.expanduser("~")
    userprof = os.environ.get("USERPROFILE") or home
    cands = [
        os.path.join(userprof, "Documents", "My Games", "DiRT Rally 2.0", "hardwaresettings", "hardware_settings_config.xml"),
        os.path.join(home, "OneDrive", "Documents", "My Games", "DiRT Rally 2.0", "hardwaresettings", "hardware_settings_config.xml"),
        os.path.join(home, "OneDrive", "文档", "My Games", "DiRT Rally 2.0", "hardwaresettings", "hardware_settings_config.xml"),
    ]
    out, seen = [], set()
    for c in cands:
        c = os.path.normpath(c)
        if c.lower() not in seen and os.path.isfile(c):
            seen.add(c.lower())
            out.append(c)
    return out


def update_dirt_udp_config(ip):
    ip = (ip or "").strip()
    if not _valid_ipv4(ip) or ip.startswith("127."):
        return 0   # 回环地址仅用于本地测试，不写入真实游戏配置
    updated = 0
    for path in find_dirt_cfg_files():
        try:
            with open(path, "r", encoding="utf-8", errors="ignore") as f:
                txt = f.read()
            if not _DIRT_UDP_TAG_RE.search(txt):
                continue

            def _fix(m):
                tag = m.group(0)
                tag = re.sub(r'\bip="[^"]*"', f'ip="{ip}"', tag)
                tag = re.sub(r'\benabled="[^"]*"', 'enabled="true"', tag)
                return tag

            new_txt = _DIRT_UDP_TAG_RE.sub(_fix, txt)
            if new_txt != txt:
                with open(path, "w", encoding="utf-8", newline="") as f:
                    f.write(new_txt)
                updated += 1
                log(f"已更新 DiRT Rally 2.0 遥测配置: {path} → udp ip={ip} port=20778")
        except Exception as exc:
            warn(f"更新 DiRT Rally 2.0 遥测配置失败（{path}）: {exc}")
    return updated


def set_device_ip(ip):
    global _DEVICE_IP
    ip = (ip or "").strip()
    if not _valid_ipv4(ip):
        return None
    with _IP_LOCK:
        old = _DEVICE_IP
        _DEVICE_IP = ip
    if old != ip:
        log(f"游戏遥测目标设备 IP: {ip}（ETS2/CS2 UDP {PCGAME_UDP_PORT} · DiRT UDP 20778）")
        _save_cached_device_ip(ip)
    # 即使 IP 未变也周期性重新核对 DiRT 配置（游戏退出 / 改画面设置时可能把 XML 写回旧 IP）
    try:
        update_dirt_udp_config(ip)
    except Exception as exc:
        warn(f"同步 DiRT Rally 2.0 遥测配置失败: {exc}")
    return ip


def get_device_ip():
    with _IP_LOCK:
        return _DEVICE_IP


def refresh_device_ip_from_link(link, min_interval=15.0):
    """串口连上设备时顺手刷新设备 WiFi IP（用于向 UDP 20779 发送 ETS2 / CS2 遥测）。"""
    global _LAST_IP_QUERY
    now = time.monotonic()
    with _IP_LOCK:
        if now - _LAST_IP_QUERY < min_interval:
            return _DEVICE_IP
        _LAST_IP_QUERY = now
    try:
        resp = link.command("WIFI?", timeout=1.5)
        if resp and resp.startswith("JSON:"):
            d = json.loads(resp[5:])
            ip = d.get("ip") if isinstance(d, dict) else ""
            if ip:
                return set_device_ip(str(ip))
    except Exception:
        pass
    return None


def _finite(v, default=0.0):
    try:
        f = float(v)
        return f if math.isfinite(f) else default
    except (TypeError, ValueError):
        return default


def _clamp_num(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def pack_ets2(fields, active=True):
    """ETS2 遥测 → 48 字节 UDP 包（必须与固件 PcGameEts2Packet 布局一致）。"""
    if not active or not fields:
        return struct.pack(
            "<4BBb2B9fhH",
            PCGAME_MAGIC0, PCGAME_MAGIC1, PCGAME_VERSION, PCGAME_TYPE_ETS2,
            0, 0, 0, 0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0, 0,
        )
    flags = 1
    if fields.get("paused"):
        flags |= 2
    if fields.get("cruise_on"):
        flags |= 4
    if fields.get("engine_on"):
        flags |= 8
    gear = int(_clamp_num(int(_finite(fields.get("gear"), 0)), -128, 127))
    rest = int(_clamp_num(int(_finite(fields.get("rest_minutes"), 0)), 0, 32767))
    vals = [
        _clamp_num(_finite(fields.get("speed_kmh"), 0.0), -999.0, 999.0),
        _clamp_num(_finite(fields.get("rpm"), 0.0), 0.0, 20000.0),
        _clamp_num(_finite(fields.get("rpm_max"), 0.0), 0.0, 20000.0),
        _clamp_num(_finite(fields.get("fuel"), 0.0), 0.0, 100000.0),
        _clamp_num(_finite(fields.get("fuel_capacity"), 0.0), 0.0, 100000.0),
        _clamp_num(_finite(fields.get("nav_distance"), 0.0), 0.0, 1.0e9),
        _clamp_num(_finite(fields.get("nav_time"), 0.0), 0.0, 1.0e7),
        _clamp_num(_finite(fields.get("nav_speed_limit"), 0.0), 0.0, 999.0),
        _clamp_num(_finite(fields.get("cruise_speed"), 0.0), 0.0, 999.0),
    ]
    return struct.pack(
        "<4BBb2B9fhH",
        PCGAME_MAGIC0, PCGAME_MAGIC1, PCGAME_VERSION, PCGAME_TYPE_ETS2,
        flags, gear, 0, 0, *vals, rest, 0,
    )


class Ets2Reader:
    """读取 ETS2 遥测插件共享内存 Local\\Ets2TelemetryServer（Funbit Ets2TelemetryStructure v4）。"""
    MAP_NAME = r"Local\Ets2TelemetryServer"
    MAP_SIZE = 1012
    OFF_SPEED = 24
    OFF_GEAR = 64
    OFF_RPM = 80
    OFF_RPM_MAX = 84
    OFF_FUEL = 88
    OFF_FUEL_CAP = 92
    OFF_PAUSED = 4
    OFF_TIME_ABS = 160
    OFF_CRUISE_ON = 580
    OFF_ENGINE_ON = 585
    OFF_CRUISE_SPEED = 684
    OFF_NEXT_REST = 968
    OFF_DISPLAYED_GEAR = 996
    OFF_NAV_DIST = 1000
    OFF_NAV_TIME = 1004
    OFF_NAV_LIMIT = 1008

    def __init__(self):
        self._handle = None
        self._view = None
        self._last_proc_check = 0.0
        self._proc_running = False
        self._k32 = None
        if os.name == "nt":
            try:
                from ctypes import wintypes
                k32 = ctypes.WinDLL("kernel32", use_last_error=True)
                k32.OpenFileMappingW.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.LPCWSTR]
                k32.OpenFileMappingW.restype = wintypes.HANDLE
                k32.MapViewOfFile.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.DWORD,
                                              wintypes.DWORD, ctypes.c_size_t]
                k32.MapViewOfFile.restype = ctypes.c_void_p
                k32.UnmapViewOfFile.argtypes = [ctypes.c_void_p]
                k32.UnmapViewOfFile.restype = wintypes.BOOL
                k32.CloseHandle.argtypes = [wintypes.HANDLE]
                k32.CloseHandle.restype = wintypes.BOOL
                self._k32 = k32
            except Exception:
                self._k32 = None

    def _game_running(self):
        now = time.monotonic()
        if now - self._last_proc_check < 1.0:
            return self._proc_running
        self._last_proc_check = now
        running = False
        try:
            for p in psutil.process_iter(["name"]):
                nm = (p.info.get("name") or "").lower()
                if nm in ("eurotrucks2.exe", "eurotrucks2"):
                    running = True
                    break
        except Exception:
            running = False
        self._proc_running = running
        return running

    def close(self):
        if self._k32 is not None:
            try:
                if self._view:
                    self._k32.UnmapViewOfFile(self._view)
            except Exception:
                pass
            try:
                if self._handle:
                    self._k32.CloseHandle(self._handle)
            except Exception:
                pass
        self._view = None
        self._handle = None

    def _open(self):
        if self._view:
            return True
        if self._k32 is None:
            return False
        try:
            handle = self._k32.OpenFileMappingW(0x0004, False, self.MAP_NAME)   # FILE_MAP_READ
            if not handle:
                return False
            view = self._k32.MapViewOfFile(handle, 0x0004, 0, 0, self.MAP_SIZE)
            if not view:
                self._k32.CloseHandle(handle)
                return False
            self._handle = handle
            self._view = view
            return True
        except Exception:
            self.close()
            return False

    def poll(self):
        """返回 (active, fields)。ETS2 未运行 / 共享内存不可用时 active=False。"""
        if os.name != "nt" or self._k32 is None:
            return False, None
        if not self._game_running():
            self.close()
            return False, None
        if not self._open():
            return False, None
        try:
            raw = ctypes.string_at(self._view, self.MAP_SIZE)
        except Exception:
            self.close()
            return False, None
        return parse_ets2_raw(raw)


def parse_ets2_raw(raw):
    """解析 1012 字节 Ets2TelemetryStructure 共享内存快照，返回 (active, fields)。"""
    if raw is None or len(raw) < Ets2Reader.MAP_SIZE:
        return False, None
    try:
        rev = struct.unpack_from("<I", raw, 8)[0]
        time_abs = struct.unpack_from("<i", raw, Ets2Reader.OFF_TIME_ABS)[0]
        if rev == 0 or time_abs == 0:
            return False, None
        f32 = lambda off: struct.unpack_from("<f", raw, off)[0]
        i32 = lambda off: struct.unpack_from("<i", raw, off)[0]
        gear = i32(Ets2Reader.OFF_GEAR)
        disp_gear = i32(Ets2Reader.OFF_DISPLAYED_GEAR)
        shown_gear = disp_gear if (disp_gear != 0 or gear == 0) else gear
        next_rest = i32(Ets2Reader.OFF_NEXT_REST)
        rest_min = max(0, next_rest - time_abs)
        return True, {
            "paused": struct.unpack_from("<I", raw, Ets2Reader.OFF_PAUSED)[0] != 0,
            "cruise_on": raw[Ets2Reader.OFF_CRUISE_ON] != 0,
            "engine_on": raw[Ets2Reader.OFF_ENGINE_ON] != 0,
            "gear": shown_gear,
            "speed_kmh": f32(Ets2Reader.OFF_SPEED) * 3.6,
            "rpm": f32(Ets2Reader.OFF_RPM),
            "rpm_max": f32(Ets2Reader.OFF_RPM_MAX),
            "fuel": f32(Ets2Reader.OFF_FUEL),
            "fuel_capacity": f32(Ets2Reader.OFF_FUEL_CAP),
            "nav_distance": f32(Ets2Reader.OFF_NAV_DIST),
            "nav_time": f32(Ets2Reader.OFF_NAV_TIME),
            "nav_speed_limit": f32(Ets2Reader.OFF_NAV_LIMIT) * 3.6,
            "cruise_speed": f32(Ets2Reader.OFF_CRUISE_SPEED) * 3.6,
            "rest_minutes": rest_min,
        }
    except Exception:
        return False, None


WEAPON_DISPLAY_NAMES = {
    "ak47": "AK-47", "m4a1": "M4A4", "m4a1_silencer": "M4A1-S", "awp": "AWP",
    "deagle": "Deagle", "usp_silencer": "USP-S", "glock": "Glock", "hkp2000": "P2000",
    "p250": "P250", "fiveseven": "Five-SeveN", "tec9": "Tec-9", "cz75a": "CZ75",
    "elite": "Dual Berettas", "galilar": "Galil", "famas": "FAMAS", "sg556": "SG 553",
    "aug": "AUG", "ssg08": "SSG 08", "scar20": "SCAR-20", "g3sg1": "G3SG1",
    "mac10": "MAC-10", "mp9": "MP9", "mp7": "MP7", "mp5sd": "MP5-SD", "ump45": "UMP-45",
    "p90": "P90", "bizon": "PP-Bizon", "nova": "Nova", "xm1014": "XM1014", "mag7": "MAG-7",
    "sawedoff": "Sawed-Off", "m249": "M249", "negev": "Negev", "knife": "Knife",
    "knife_t": "Knife", "taser": "Zeus", "c4": "C4",
}


def _gsi_num(d, key, default=0.0):
    if not isinstance(d, dict):
        return float(default)
    v = d.get(key, default)
    if isinstance(v, bool):
        return 1.0 if v else 0.0
    return _finite(v, float(default))


def _gsi_truthy(v):
    if isinstance(v, bool):
        return v
    if isinstance(v, (int, float)):
        return v != 0
    if isinstance(v, str):
        return v.strip().lower() in ("1", "true", "yes", "on")
    return False


def _parse_gsi_seconds(v):
    if v is None:
        return None
    if isinstance(v, bool):
        return None
    if isinstance(v, (int, float)):
        return max(0, int(round(float(v))))
    s = str(v).strip()
    if not s:
        return None
    try:
        return max(0, int(round(float(s))))
    except ValueError:
        pass
    if ":" in s:
        try:
            total = 0.0
            for part in s.split(":"):
                total = total * 60.0 + float(part)
            return max(0, int(round(total)))
        except ValueError:
            return None
    return None


def _cs2_round_phase(raw):
    p = (raw or "").strip().lower()
    if p == "freezetime":
        return 1
    if p == "live":
        return 2
    if p in ("over", "gameover", "intermission", "ended"):
        return 3
    if p == "warmup":
        return 4
    return 0


def parse_cs2_gsi(payload):
    """解析 CS2 GSI JSON，返回字段 dict（含 active）。不在对局中时 active=False。"""
    if not isinstance(payload, dict):
        return None
    mapd = payload.get("map") if isinstance(payload.get("map"), dict) else {}
    roundd = payload.get("round") if isinstance(payload.get("round"), dict) else {}
    player = payload.get("player") if isinstance(payload.get("player"), dict) else None
    state = player.get("state") if isinstance(player, dict) and isinstance(player.get("state"), dict) else None
    stats = player.get("match_stats") if isinstance(player, dict) and isinstance(player.get("match_stats"), dict) else {}
    active = bool(player is not None and state is not None)

    team = str(player.get("team", "")).upper() if player else ""
    team_t = team in ("T", "TERRORIST", "TERRORISTS")
    health = int(_clamp_num(_gsi_num(state, "health", 0), 0, 100)) if state else 0
    armor = int(_clamp_num(_gsi_num(state, "armor", 0), 0, 100)) if state else 0
    helmet = bool(state and _gsi_truthy(state.get("helmet")))
    defuse_kit = bool(state and _gsi_truthy(state.get("defusekit")))
    money = int(_clamp_num(_gsi_num(state, "money", 0), 0, 65535)) if state else 0
    kills = int(_clamp_num(_gsi_num(stats, "kills", 0), 0, 255))
    deaths = int(_clamp_num(_gsi_num(stats, "deaths", 0), 0, 255))
    assists = int(_clamp_num(_gsi_num(stats, "assists", 0), 0, 255))

    weapons = player.get("weapons") if player and isinstance(player.get("weapons"), dict) else {}
    best = None
    best_rank = 99
    for w in weapons.values():
        if not isinstance(w, dict):
            continue
        wname = str(w.get("name", "")).strip().lower()
        wstate = str(w.get("state", "")).strip().lower()
        if wstate == "active":
            rank = 0
        elif wstate == "holstered":
            rank = 2
        else:
            rank = 1
        if wname in ("weapon_c4", "weapon_incgrenade", "weapon_molotov", "weapon_hegrenade",
                     "weapon_flashbang", "weapon_smokegrenade", "weapon_decoy"):
            if rank != 0:
                continue
        if rank < best_rank:
            best_rank = rank
            best = w
        if rank == 0:
            break
    weapon_name = ""
    ammo_clip = 0
    ammo_reserve = 0
    if best is not None:
        raw_name = str(best.get("name", "")).strip()
        short = raw_name[7:] if raw_name.lower().startswith("weapon_") else raw_name
        weapon_name = WEAPON_DISPLAY_NAMES.get(short.lower(), short.upper() if short.isascii() else short)
        ammo_clip = int(_clamp_num(_gsi_num(best, "ammo_clip", 0), 0, 255))
        ammo_reserve = int(_clamp_num(_gsi_num(best, "ammo_reserve", 0), 0, 255))
    # 武器名最多 15 个 ASCII 字符
    weapon_name = weapon_name.encode("ascii", "ignore").decode("ascii")[:15]

    team_ct = mapd.get("team_ct") if isinstance(mapd.get("team_ct"), dict) else {}
    team_t_d = mapd.get("team_t") if isinstance(mapd.get("team_t"), dict) else {}
    score_ct = int(_clamp_num(_gsi_num(team_ct, "score", 0), 0, 255))
    score_t = int(_clamp_num(_gsi_num(team_t_d, "score", 0), 0, 255))

    pc = payload.get("phase_countdowns") if isinstance(payload.get("phase_countdowns"), dict) else {}
    bomb = payload.get("bomb") if isinstance(payload.get("bomb"), dict) else {}
    bomb_state = str(bomb.get("state", "")).strip().lower()
    bomb_planted = bomb_state in ("planted", "defusing")
    bomb_defusing = bomb_state == "defusing"
    phase_raw = pc.get("phase") or roundd.get("phase") or mapd.get("phase") or ""
    phase = _cs2_round_phase(str(phase_raw))
    time_sec = _parse_gsi_seconds(pc.get("phase_ends_in"))
    if time_sec is None:
        time_sec = _parse_gsi_seconds(roundd.get("phase_ends_in"))
    if bomb_planted:
        bomb_t = _parse_gsi_seconds(bomb.get("countdown"))
        if bomb_t is not None:
            time_sec = bomb_t
    if phase == 3 and not bomb_planted:
        time_sec = 0
    if time_sec is None:
        time_sec = 0xFFFF
    time_sec = int(_clamp_num(time_sec, 0, 65535))

    flags = 0
    if active:
        flags |= 0x01
    if active and health > 0:
        flags |= 0x02
    if active and helmet:
        flags |= 0x04
    if active and defuse_kit:
        flags |= 0x08
    if active and bomb_planted:
        flags |= 0x10
    if active and bomb_defusing:
        flags |= 0x20
    if active and team_t:
        flags |= 0x40
    return {
        "active": active,
        "flags": flags,
        "health": health if active else 0,
        "armor": armor if active else 0,
        "ammo_clip": ammo_clip if active else 0,
        "ammo_reserve": ammo_reserve if active else 0,
        "kills": kills if active else 0,
        "deaths": deaths if active else 0,
        "assists": assists if active else 0,
        "score_ct": score_ct,
        "score_t": score_t,
        "round_phase": phase,
        "round_time_sec": time_sec,
        "money": money if active else 0,
        "weapon": weapon_name if active else "",
        "map": str(mapd.get("name", "")) if isinstance(mapd, dict) else "",
    }


def _pack_cs2_raw(fields):
    weapon = str((fields or {}).get("weapon", ""))[:15].encode("ascii", "ignore")
    weapon = weapon + b"\x00" * (16 - len(weapon))
    f = fields or {}
    return struct.pack(
        "<4B12BHH16s",
        PCGAME_MAGIC0, PCGAME_MAGIC1, PCGAME_VERSION, PCGAME_TYPE_CS2,
        int(f.get("flags", 0)), int(f.get("health", 0)), int(f.get("armor", 0)),
        int(f.get("ammo_clip", 0)), int(f.get("ammo_reserve", 0)),
        int(f.get("kills", 0)), int(f.get("deaths", 0)), int(f.get("assists", 0)),
        int(f.get("score_ct", 0)), int(f.get("score_t", 0)),
        int(f.get("round_phase", 0)), 0,
        int(f.get("round_time_sec", 0xFFFF)), int(f.get("money", 0)),
        weapon,
    )


def cs2_inactive_packet():
    return _pack_cs2_raw({"round_time_sec": 0xFFFF})


def pack_cs2(fields):
    """CS2 GSI 解析结果 → 36 字节 UDP 包（必须与固件 PcGameCs2Packet 布局一致）。"""
    if not fields or not fields.get("active"):
        return cs2_inactive_packet()
    return _pack_cs2_raw(fields)


def cs2_gsi_cfg_text(port):
    return (
        '"MacroPad GSI v1.0"\n'
        '{\n'
        f'\t"uri" "http://127.0.0.1:{int(port)}"\n'
        '\t"timeout" "5.0"\n'
        '\t"buffer"  "0.1"\n'
        '\t"throttle" "0.1"\n'
        '\t"heartbeat" "5.0"\n'
        '\t"auth"\n'
        '\t{\n'
        f'\t\t"token" "{CS2_GSI_TOKEN}"\n'
        '\t}\n'
        '\t"data"\n'
        '\t{\n'
        '\t\t"provider"            "1"\n'
        '\t\t"map"                 "1"\n'
        '\t\t"round"               "1"\n'
        '\t\t"player_id"           "1"\n'
        '\t\t"player_state"        "1"\n'
        '\t\t"player_weapons"      "1"\n'
        '\t\t"player_match_stats"  "1"\n'
        '\t\t"phase_countdowns"    "1"\n'
        '\t\t"bomb"                "1"\n'
        '\t}\n'
        '}\n'
    )


def _steam_library_roots():
    roots = set()
    try:
        import winreg
        for hive, sub, name in (
            (winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"),
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"),
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Valve\Steam", "InstallPath"),
        ):
            try:
                v = winreg.QueryValueEx(winreg.OpenKey(hive, sub), name)[0]
                if v:
                    roots.add(os.path.normpath(v))
            except Exception:
                pass
    except Exception:
        pass
    vdf_roots = list(roots) + [r"D:\applications\steam", r"C:\Program Files (x86)\Steam",
                               r"C:\Program Files\Steam", r"G:\Steam"]
    for sr in vdf_roots:
        vf = os.path.join(sr, "steamapps", "libraryfolders.vdf")
        if os.path.isfile(vf):
            try:
                txt = open(vf, encoding="utf-8", errors="ignore").read()
                for m in re.finditer(r'"path"\s+"([^"]+)"', txt):
                    roots.add(os.path.normpath(m.group(1).replace("\\\\", "\\")))
            except Exception:
                pass
    for drv in ("C", "D", "E", "F", "G", "H"):
        for sub in ("SteamLibrary", "Steam", r"Games\SteamLibrary"):
            p = f"{drv}:\\{sub}"
            if os.path.isdir(p):
                roots.add(p)
    return roots


def find_cs2_cfg_dirs():
    """返回所有存在的 CS2 game/csgo/cfg 目录（本机可能有多份旧/新安装，全部写入确保当前库生效）。"""
    env = (os.environ.get("MACROPAD_CS2_CFG_DIR") or "").strip()
    cands = []
    if env:
        # 显式指定目录时只写该目录（测试 / 特殊安装路径）
        if os.path.isdir(env):
            return [os.path.normpath(env)]
        cands.append(env)
    for root in sorted(_steam_library_roots()):
        cands.append(os.path.join(root, "steamapps", "common", "Counter-Strike Global Offensive", "game", "csgo", "cfg"))
        cands.append(os.path.join(root, "common", "Counter-Strike Global Offensive", "game", "csgo", "cfg"))
    try:
        for p in psutil.process_iter(["name", "exe"]):
            nm = (p.info.get("name") or "").lower()
            exe = p.info.get("exe")
            if nm in ("cs2.exe", "csgo.exe") and exe:
                game_dir = os.path.dirname(os.path.dirname(os.path.dirname(exe)))
                cands.append(os.path.join(game_dir, "csgo", "cfg"))
    except Exception:
        pass
    out = []
    seen = set()
    for c in cands:
        if not c:
            continue
        c = os.path.normpath(c)
        key = c.lower()
        if key in seen:
            continue
        seen.add(key)
        if os.path.isdir(c):
            out.append(c)
    return out


def find_cs2_cfg_dir():
    dirs = find_cs2_cfg_dirs()
    return dirs[0] if dirs else None


def install_cs2_gsi_cfg(port, quiet=False):
    dirs = find_cs2_cfg_dirs()
    if not dirs:
        if not quiet:
            warn("未找到 CS2 的 game/csgo/cfg 目录（CS2 未安装或路径特殊）；可设置 MACROPAD_CS2_CFG_DIR 环境变量")
        return None
    content = cs2_gsi_cfg_text(port)
    last_ok = None
    for cfg_dir in dirs:
        path = os.path.join(cfg_dir, CS2_GSI_CONFIG_NAME)
        try:
            old = None
            if os.path.isfile(path):
                old = open(path, encoding="utf-8", errors="ignore").read()
            if old != content:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(content)
                log(f"已写入 CS2 GSI 配置: {path}（下一次启动 CS2 生效）")
            elif not quiet:
                log(f"CS2 GSI 配置已是最新: {path}")
            last_ok = path
        except Exception as exc:
            warn(f"写入 CS2 GSI 配置失败: {path} ({exc})")
    return last_ok


# ---------------------------------------------------------------------------
# v5.4 音乐模式：Windows SMTC（正在播放的歌曲 / 进度）+ 网易云歌词 → UDP 20780
# ---------------------------------------------------------------------------
def _fit_utf8_bytes(s, limit):
    b = str(s or "").encode("utf-8", "ignore")
    if len(b) <= limit:
        return b
    b = b[:limit]
    return b.decode("utf-8", "ignore").encode("utf-8")


def pack_music(info=None):
    """音乐状态 → 330 字节 UDP 包（v5.6：308 字节基础信息 + 16 段频谱 / 电平 / 节拍 / 音频标志）。

    必须与固件 MusicPacket 布局一致；旧版 308 字节包（version 1）固件仍兼容接收。
    """
    active = bool(info and info.get("active"))
    flags = 0
    title = artist = prev = cur = nxt = ""
    progress = duration = 0
    spectrum = [0] * MUSIC_BANDS
    level = beat = 0
    audio_active = 0
    if active:
        flags |= 0x01
        if info.get("playing"):
            flags |= 0x02
        title = info.get("title") or ""
        artist = info.get("artist") or ""
        prev = info.get("lyric_prev") or ""
        cur = info.get("lyric_cur") or ""
        nxt = info.get("lyric_next") or ""
        try:
            progress = max(0, min(65535, int(info.get("progress") or 0)))
        except (TypeError, ValueError):
            progress = 0
        try:
            duration = max(0, min(65535, int(round(float(info.get("duration") or 0)))))
        except (TypeError, ValueError):
            duration = 0
        try:
            raw_spec = info.get("spectrum") or []
            for i in range(min(MUSIC_BANDS, len(raw_spec))):
                spectrum[i] = max(0, min(255, int(raw_spec[i])))
            level = max(0, min(255, int(info.get("level") or 0)))
            beat = max(0, min(255, int(info.get("beat") or 0)))
        except (TypeError, ValueError):
            spectrum = [0] * MUSIC_BANDS
            level = beat = 0
        audio_active = 1 if info.get("audio_active") else 0
    return struct.pack(
        "<4BBBHHH48s32s72s72s72s16B4B2s",
        MUSIC_MAGIC0, MUSIC_MAGIC1, MUSIC_PACKET_VERSION, 1,
        flags, 0, progress, duration, 0,
        _fit_utf8_bytes(title, 48), _fit_utf8_bytes(artist, 32),
        _fit_utf8_bytes(prev, 72), _fit_utf8_bytes(cur, 72), _fit_utf8_bytes(nxt, 72),
        *spectrum, level, beat, audio_active, 0, b"\x00\x00",
    )


_LRC_TAG_RE = re.compile(r"\[(\d{1,2}):(\d{1,2}(?:\.\d{1,3})?)\]")
_LYRICS_META_RE = re.compile(
    r"^(作词|作曲|编曲|制作人?|混音|母带|监制|出品|发行|企划|统筹|录音|吉他|贝斯|鼓|键盘|和声|弦乐|"
    r"词|曲|OP|SP|Produced|Lyrics|Composer|Arranger|Publisher)\s*[:：]", re.I)


def parse_lrc(lrc):
    entries = []
    for raw in (lrc or "").splitlines():
        line = raw.strip()
        if not line:
            continue
        tags = list(_LRC_TAG_RE.finditer(line))
        if not tags:
            continue
        text = _LRC_TAG_RE.sub("", line).strip()
        if not text or _LYRICS_META_RE.match(text):
            continue
        if text in ("纯音乐，请欣赏", "纯音乐，请欣赏。", "纯音乐"):
            continue
        for m in tags:
            try:
                t = int(m.group(1)) * 60.0 + float(m.group(2))
            except ValueError:
                continue
            if not entries or not (entries[-1][1] == text and abs(entries[-1][0] - t) < 0.05):
                entries.append((t, text))
    entries.sort(key=lambda x: x[0])
    return entries


def _norm_title(s):
    s = re.sub(r"[\(（\[【].*?[\)）\]】]", "", s or "")
    return re.sub(r"[\s\-_·.,'\"!?？!~&]", "", s).lower()


def _norm_artist(s):
    return re.sub(r"[\s\-_·.,'\"!?？!~&/、,，]", "", s or "").lower()


def fetch_lyrics(title, artist):
    """按 歌名 + 歌手 搜索网易云音乐并下载 LRC 同步歌词；失败返回 []。"""
    title = (title or "").strip()
    artist = (artist or "").strip()
    if not title:
        return []
    headers = {"User-Agent": "Mozilla/5.0", "Referer": "https://music.163.com/"}
    q = (title + " " + artist).strip()
    url = "https://music.163.com/api/search/get/web?" + urllib.parse.urlencode(
        {"s": q, "type": 1, "limit": 8, "offset": 0})
    try:
        req = urllib.request.Request(url, headers=headers)
        with urllib.request.urlopen(req, timeout=6) as r:
            data = json.loads(r.read().decode("utf-8", "replace"))
    except Exception:
        return []
    songs = (data.get("result") or {}).get("songs") or []
    nt, na = _norm_title(title), _norm_artist(artist)
    scored = []
    for s in songs[:8]:
        if not isinstance(s, dict):
            continue
        ct = str(s.get("name") or "")
        ca = " ".join(str(a.get("name") or "") for a in (s.get("artists") or []) if isinstance(a, dict))
        score = 0
        nct = _norm_title(ct)
        if nct and nct == nt:
            score += 6
        elif nt and nct and (nt in nct or nct in nt):
            score += 3
        nca = _norm_artist(ca)
        if na and nca and (na in nca or nca in na):
            score += 3
        if re.search(r"伴奏|纯音乐|消音|dj版|remix", ct, re.I):
            score -= 2
        scored.append((score, s.get("id"), ct))
    scored.sort(key=lambda x: x[0], reverse=True)
    for score, sid, ct in scored[:4]:
        if not sid:
            continue
        try:
            url2 = f"https://music.163.com/api/song/lyric?id={sid}&lv=1&kv=1&tv=-1"
            req2 = urllib.request.Request(url2, headers=headers)
            with urllib.request.urlopen(req2, timeout=6) as r2:
                lyr = json.loads(r2.read().decode("utf-8", "replace"))
            entries = parse_lrc((lyr.get("lrc") or {}).get("lyric") or "")
            if entries:
                return entries
        except Exception:
            continue
    return []


class KuGouTimelineReader:
    """酷狗音乐 20.1.x 只读进度读取（v5.5）。

    酷狗会通过 SMTC 上报歌名 / 歌手 / 播放状态，但时间轴（播放位置 / 总时长）恒为 0。
    这里参考 taskbar-lyrics-displayer 的公开方案（kugou-timeline）：按需只读打开真正的
    播放器进程（同时加载 kgplayer.dll + kugou.dll），在 kugou.dll 的 .text 段匹配播放器
    对象构造函数特征码定位虚表，再在私有可读写内存中找到以该虚表开头的播放器对象，读取
    +0x40 播放位置 / +0xF8 总时长（单位 100ns）。不修改酷狗内存、不注入、不写任何数据。
    版本不兼容或权限不足时返回 None，pc-agent 继续使用 SMTC（仅进度为 0）。
    v5.10.7：只在独立 smtc-worker 线程调用；vtable 按进程缓存；对象失效后最小重扫间隔 1 秒；
    扫描有时间 / 字节预算（1.2s / 512MB），失败指数退避（1s → 2s → 4s → 8s）。
    """

    _PROCESS_QUERY_INFORMATION = 0x0400
    _PROCESS_VM_READ = 0x0010
    _PROCESS_SYNCHRONIZE = 0x00100000
    _TH32CS_SNAPPROCESS = 0x2
    _TH32CS_SNAPMODULE = 0x8
    _TH32CS_SNAPMODULE32 = 0x10
    _MEM_COMMIT = 0x1000
    _MEM_PRIVATE = 0x20000
    _PAGE_READWRITE = 0x04
    _PAGE_GUARD = 0x100
    _INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
    _POSITION_OFFSET = 0x40
    _DURATION_OFFSET = 0xF8
    _OBJECT_READ_BYTES = 0x100
    _TICKS_PER_MS = 10000
    _MAX_TRACK_TICKS = 4 * 3600 * 1000 * _TICKS_PER_MS
    _PATTERN = [
        0x48, 0x8D, 0x05, -1, -1, -1, -1, 0x48, 0x89, 0x01,
        0x48, 0x8D, 0x05, -1, -1, -1, -1, 0x48, 0x89, 0x41, 0x08,
        0x48, 0x8D, 0x05, -1, -1, -1, -1, 0x48, 0x89, 0x41, 0x10,
        0x48, 0x8D, 0x05, -1, -1, -1, -1, 0x48, 0x89, 0x41, 0x18,
        0x44, 0x89, 0x71, 0x20, 0x4C, 0x89, 0x71, 0x28, 0x4C, 0x89, 0x71, 0x30,
        0xC7, 0x41, 0x38, 0x64, 0x00, 0x00, 0x00,
    ]
    # v5.10.7：扫描预算与缓存（切歌 / 重启酷狗时不再每次全量扫描内存；vtable 按进程缓存，不再重复扫 .text）
    # 实测酷狗播放进程私有可读写内存约 200MB，播放器对象可能在靠后区域（完整扫描约 0.4~0.5 秒），
    # 所以预算放宽到 512MB / 1.2 秒；但扫描只发生在独立 SMTC 工作线程里，且对象失效后有最小重扫间隔 + 失败退避。
    _SCAN_CHUNK_BYTES = 2 * 1024 * 1024      # 每次 ReadProcessMemory 2MB
    _SCAN_BUDGET_SEC = 1.2                   # 单次 _find_object 时间预算
    _SCAN_MAX_BYTES = 512 * 1024 * 1024      # 单次 _find_object 最多读取的字节数
    _VT_CACHE_MAX = 8                        # vtable 缓存条数上限（pid + 模块基址 → vtable）
    _RESCAN_MIN_SEC = 1.0                    # 对象失效后的最小重扫间隔（秒）

    def __init__(self):
        self._ready = False
        self._k32 = None
        self._handle = None
        self._pid = 0
        self._base = 0
        self._size = 0
        self._vtable = 0
        self._object = 0
        self._next_scan = 0.0
        self._excluded_pids = set()
        self._vt_cache = {}
        self._fail_streak = 0
        if os.name != "nt" or _wt is None:
            return
        try:
            self._setup_api()
            self._ready = True
        except Exception:
            self._ready = False

    def _setup_api(self):
        k32 = ctypes.WinDLL("kernel32", use_last_error=True)

        class PROCESSENTRY32W(ctypes.Structure):
            _fields_ = [("dwSize", _wt.DWORD), ("cntUsage", _wt.DWORD), ("th32ProcessID", _wt.DWORD),
                        ("th32DefaultHeapID", ctypes.c_void_p), ("th32ModuleID", _wt.DWORD),
                        ("cntThreads", _wt.DWORD), ("th32ParentProcessID", _wt.DWORD),
                        ("pcPriClassBase", _wt.LONG), ("dwFlags", _wt.DWORD), ("szExeFile", _wt.WCHAR * 260)]

        class MODULEENTRY32W(ctypes.Structure):
            _fields_ = [("dwSize", _wt.DWORD), ("th32ModuleID", _wt.DWORD), ("th32ProcessID", _wt.DWORD),
                        ("GlblcntUsage", _wt.DWORD), ("ProccntUsage", _wt.DWORD),
                        ("modBaseAddr", ctypes.c_void_p), ("modBaseSize", _wt.DWORD),
                        ("hModule", ctypes.c_void_p), ("szModule", _wt.WCHAR * 256), ("szExePath", _wt.WCHAR * 260)]

        class MEMORY_BASIC_INFORMATION64(ctypes.Structure):
            _fields_ = [("BaseAddress", ctypes.c_ulonglong), ("AllocationBase", ctypes.c_ulonglong),
                        ("AllocationProtect", _wt.DWORD), ("__alignment1", _wt.DWORD),
                        ("RegionSize", ctypes.c_ulonglong), ("State", _wt.DWORD),
                        ("Protect", _wt.DWORD), ("Type", _wt.DWORD), ("__alignment2", _wt.DWORD)]

        k32.OpenProcess.argtypes = [_wt.DWORD, _wt.BOOL, _wt.DWORD]
        k32.OpenProcess.restype = _wt.HANDLE
        k32.CloseHandle.argtypes = [_wt.HANDLE]
        k32.CloseHandle.restype = _wt.BOOL
        k32.CreateToolhelp32Snapshot.argtypes = [_wt.DWORD, _wt.DWORD]
        k32.CreateToolhelp32Snapshot.restype = _wt.HANDLE
        k32.Process32FirstW.argtypes = [_wt.HANDLE, ctypes.POINTER(PROCESSENTRY32W)]
        k32.Process32FirstW.restype = _wt.BOOL
        k32.Process32NextW.argtypes = [_wt.HANDLE, ctypes.POINTER(PROCESSENTRY32W)]
        k32.Process32NextW.restype = _wt.BOOL
        k32.Module32FirstW.argtypes = [_wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
        k32.Module32FirstW.restype = _wt.BOOL
        k32.Module32NextW.argtypes = [_wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
        k32.Module32NextW.restype = _wt.BOOL
        k32.ReadProcessMemory.argtypes = [_wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                          ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
        k32.ReadProcessMemory.restype = _wt.BOOL
        k32.VirtualQueryEx.argtypes = [_wt.HANDLE, ctypes.c_void_p, ctypes.POINTER(MEMORY_BASIC_INFORMATION64),
                                       ctypes.c_size_t]
        k32.VirtualQueryEx.restype = ctypes.c_size_t
        k32.WaitForSingleObject.argtypes = [_wt.HANDLE, _wt.DWORD]
        k32.WaitForSingleObject.restype = _wt.DWORD
        self._k32 = k32
        self._PE = PROCESSENTRY32W
        self._ME = MODULEENTRY32W
        self._MBI = MEMORY_BASIC_INFORMATION64

    def _read_mem(self, addr, size):
        if addr <= 0 or size <= 0 or size > 256 * 1024 * 1024:
            return None
        buf = ctypes.create_string_buffer(size)
        got = ctypes.c_size_t(0)
        ok = self._k32.ReadProcessMemory(self._handle, ctypes.c_void_p(addr), buf, size, ctypes.byref(got))
        if not ok or got.value != size:
            return None
        return buf.raw

    def _close_target(self):
        if self._handle:
            try:
                self._k32.CloseHandle(self._handle)
            except Exception:
                pass
        self._handle = None
        self._pid = 0
        self._base = 0
        self._size = 0
        self._vtable = 0
        self._object = 0

    def _find_player_process(self):
        k32 = self._k32
        snap = k32.CreateToolhelp32Snapshot(self._TH32CS_SNAPPROCESS, 0)
        if snap == self._INVALID_HANDLE_VALUE:
            return None
        pe = self._PE()
        pe.dwSize = ctypes.sizeof(pe)
        try:
            if not k32.Process32FirstW(snap, ctypes.byref(pe)):
                return None
            while True:
                if pe.szExeFile.lower() == "kugou.exe" and pe.th32ProcessID not in self._excluded_pids:
                    pid = int(pe.th32ProcessID)
                    msnap = k32.CreateToolhelp32Snapshot(self._TH32CS_SNAPMODULE | self._TH32CS_SNAPMODULE32, pid)
                    if msnap != self._INVALID_HANDLE_VALUE:
                        me = self._ME()
                        me.dwSize = ctypes.sizeof(me)
                        has_player = has_kugou = False
                        base = size = 0
                        try:
                            if k32.Module32FirstW(msnap, ctypes.byref(me)):
                                while True:
                                    name = me.szModule.lower()
                                    if name == "kgplayer.dll":
                                        has_player = True
                                    elif name == "kugou.dll":
                                        has_kugou = True
                                        base = int(me.modBaseAddr or 0)
                                        size = int(me.modBaseSize or 0)
                                    if not k32.Module32NextW(msnap, ctypes.byref(me)):
                                        break
                        finally:
                            k32.CloseHandle(msnap)
                        if has_player and has_kugou and base and size:
                            handle = k32.OpenProcess(
                                self._PROCESS_QUERY_INFORMATION | self._PROCESS_VM_READ | self._PROCESS_SYNCHRONIZE,
                                False, pid)
                            if handle:
                                return pid, handle, base, size
                            # 权限不足（例如酷狗以管理员运行）：记住该进程，避免反复尝试
                            self._excluded_pids.add(pid)
                if not k32.Process32NextW(snap, ctypes.byref(pe)):
                    break
        finally:
            k32.CloseHandle(snap)
        return None

    def _locate_vtable(self):
        hdr = self._read_mem(self._base, 0x1000)
        if not hdr:
            return None
        pe_off = struct.unpack_from("<I", hdr, 0x3C)[0]
        if pe_off > len(hdr) - 24 or hdr[pe_off:pe_off + 4] != b"PE\x00\x00":
            return None
        nsec, = struct.unpack_from("<H", hdr, pe_off + 6)
        opt_sz, = struct.unpack_from("<H", hdr, pe_off + 20)
        st = pe_off + 24 + opt_sz
        pat = self._PATTERN
        mask = [1 if b >= 0 else 0 for b in pat]
        fixed = [b if b >= 0 else 0 for b in pat]
        for i in range(nsec):
            e = st + i * 40
            if e + 40 > len(hdr):
                return None
            if hdr[e:e + 8] != b".text\x00\x00\x00":
                continue
            vsize, rva = struct.unpack_from("<II", hdr, e + 8)
            if vsize == 0 or vsize > 128 * 1024 * 1024 or rva + vsize > self._size:
                return None
            text = self._read_mem(self._base + rva, vsize)
            if not text:
                return None
            vtables = set()
            start = 0
            while True:
                i = text.find(b"\x48\x8d\x05", start)
                if i < 0 or i + len(pat) > len(text):
                    break
                start = i + 1
                seg = text[i:i + len(pat)]
                ok = True
                for k in range(len(pat)):
                    if mask[k] and seg[k] != fixed[k]:
                        ok = False
                        break
                if not ok:
                    continue
                disp, = struct.unpack_from("<i", text, i + 3)
                r = rva + i + 7 + disp
                if 0 < r and r + 8 <= self._size:
                    vtables.add(r)
            if len(vtables) != 1:
                return None
            return self._base + next(iter(vtables))
        return None

    def _read_object(self, obj):
        if obj < 0x10000:
            return None
        data = self._read_mem(obj, self._OBJECT_READ_BYTES)
        if not data or len(data) < self._DURATION_OFFSET + 8:
            return None
        if struct.unpack_from("<Q", data, 0)[0] != self._vtable:
            return None
        pos = struct.unpack_from("<q", data, self._POSITION_OFFSET)[0]
        dur = struct.unpack_from("<q", data, self._DURATION_OFFSET)[0]
        if pos < 0 or pos > self._MAX_TRACK_TICKS or dur < 0 or dur > self._MAX_TRACK_TICKS:
            return None
        return pos, dur

    def _find_object(self):
        k32 = self._k32
        mbi = self._MBI()
        addr = 0
        needle = struct.pack("<Q", self._vtable)
        fallback = 0
        deadline = time.monotonic() + self._SCAN_BUDGET_SEC
        scanned = 0
        while k32.VirtualQueryEx(self._handle, ctypes.c_void_p(addr), ctypes.byref(mbi),
                                 ctypes.sizeof(mbi)) == ctypes.sizeof(mbi):
            base = int(mbi.BaseAddress)
            nxt = base + int(mbi.RegionSize)
            if nxt <= addr:
                break
            if (mbi.State == self._MEM_COMMIT and mbi.Type == self._MEM_PRIVATE
                    and (mbi.Protect & 0xFF) == self._PAGE_READWRITE
                    and not (mbi.Protect & self._PAGE_GUARD)
                    and mbi.RegionSize <= 256 * 1024 * 1024):
                off = 0
                while off < int(mbi.RegionSize):
                    # v5.10.7：时间 / 字节预算，避免酷狗内存很大或对象迟迟找不到时长时间占用 CPU 与内核时间
                    if time.monotonic() > deadline or scanned >= self._SCAN_MAX_BYTES:
                        return fallback
                    sz = min(self._SCAN_CHUNK_BYTES, int(mbi.RegionSize) - off)
                    chunk = self._read_mem(base + off, sz)
                    scanned += sz
                    if chunk:
                        start = 0
                        while True:
                            i = chunk.find(needle, start)
                            if i < 0:
                                break
                            if i % 8 == 0:
                                obj = base + off + i
                                sample = self._read_object(obj)
                                if sample:
                                    if sample[1] > 0:
                                        return obj
                                    if not fallback:
                                        fallback = obj
                            start = i + 1
                    off += sz
            addr = nxt
        return fallback

    def _schedule_retry(self, now):
        """v5.10.7：附着失败时指数退避（1s → 2s → 4s → 8s），避免每 5 秒反复全量扫描。"""
        self._fail_streak = min(4, self._fail_streak + 1)
        self._next_scan = now + min(8.0, float(1 << (self._fail_streak - 1)))

    def _attach(self, now):
        target = self._find_player_process()
        if not target:
            self._schedule_retry(now)
            return
        self._close_target()
        self._pid, self._handle, self._base, self._size = target
        vt = self._vt_cache.get((self._pid, self._base))
        if not vt or not (self._base < vt < self._base + self._size):
            vt = self._locate_vtable()
            if vt:
                if len(self._vt_cache) >= self._VT_CACHE_MAX:
                    self._vt_cache.clear()
                self._vt_cache[(self._pid, self._base)] = vt
        if not vt:
            self._close_target()
            self._schedule_retry(now)
            return
        self._vtable = vt
        obj = self._find_object()
        if not obj:
            self._close_target()
            self._schedule_retry(now)
            return
        self._object = obj
        self._fail_streak = 0
        self._next_scan = now + 2.0

    def read(self):
        """返回 (position_sec, duration_sec)；未连接 / 版本不兼容 / 无歌曲时返回 None。"""
        if not self._ready:
            return None
        try:
            now = time.monotonic()
            if self._handle is not None:
                if self._k32.WaitForSingleObject(self._handle, 0) == 0:
                    self._close_target()
                    self._next_scan = now + 0.3
            if self._handle is None or not self._object:
                if now < self._next_scan:
                    return None
                if self._handle is None:
                    self._attach(now)
                elif not self._vtable:
                    self._close_target()
                    self._attach(now)
                else:
                    obj = self._find_object()
                    if obj:
                        self._object = obj
                        self._fail_streak = 0
                    else:
                        self._schedule_retry(now)
                if self._handle is None or not self._object:
                    return None
            sample = self._read_object(self._object)
            if not sample:
                # 对象被释放（切歌 / 重启酷狗）：延迟一小会儿再重新定位，避免连续全量扫描
                self._object = 0
                self._next_scan = time.monotonic() + self._RESCAN_MIN_SEC
                return None
            pos_ticks, dur_ticks = sample
            if dur_ticks <= 0:
                return None
            pos_s = pos_ticks / float(self._TICKS_PER_MS) / 1000.0
            dur_s = dur_ticks / float(self._TICKS_PER_MS) / 1000.0
            if pos_s < 0.0:
                pos_s = 0.0
            if pos_s > dur_s:
                pos_s = dur_s
            return pos_s, dur_s
        except Exception:
            try:
                self._close_target()
            except Exception:
                pass
            self._schedule_retry(time.monotonic())
            return None


class AudioSpectrumCapture:
    """v5.6：Windows WASAPI 系统音频回环（soundcard + numpy）→ 16 段对数频谱 / 电平 / 节拍脉冲。

    - 捕获默认扬声器的回环（WASAPI loopback），不占用麦克风、不录音落盘；
    - 16 段按 45Hz–14kHz 对数分布，FFT（1024 点 @ 48kHz）取每段峰值并映射到 0..255；
    - 攻击快 / 释放慢（模拟 VU 表），Bass 能量突增触发 beat 脉冲驱动设备端光晕；
    - 未安装 soundcard/numpy 或捕获失败时 available / audio_ok = False，设备端频谱保持静止（不使用假动画）；
    - v5.10.5：自愈。设备休眠/恢复或切换默认播放设备后，旧 WASAPI 回环流可能不报错但一直输出全 0
      （歌名 / 歌词正常、频谱全部为 0）。捕获线程每秒核对默认扬声器，播放中连续静音超过 3 秒
      或默认扬声器变化时自动重新打开回环；snapshot 超过 2.5 秒没有新数据也会把 audio_ok 置 False。
    - v5.10.7：默认扬声器变化去抖 0.7 秒再确认；两次重开回环最小间隔 3 秒（避免切换设备时反复重开 WASAPI）；
      只在连续播放中累计静音时长（暂停很久后恢复不会立刻误重开）。
    """

    BANDS = MUSIC_BANDS
    RATE = 48000
    BLOCK = 1024
    SILENCE_REOPEN_SEC = 3.0      # 播放中连续静音超过该秒数 → 重新打开回环（防止休眠/切换设备后流失效）
    STALE_DATA_SEC = 2.5          # snapshot 距上次数据超过该秒数 → audio_ok=False（捕获线程卡住）
    DEVICE_CHECK_SEC = 1.0        # 默认扬声器变化检查间隔
    DEVICE_DEBOUNCE_SEC = 0.7     # v5.10.7：发现默认扬声器变化后再等 0.7 秒确认（耳机 / 蓝牙 / 显示器音频切换瞬间会抖动）
    MIN_REOPEN_INTERVAL = 3.0     # v5.10.7：两次重开回环的最小间隔（防止设备来回切换或连续静音时反复重开 WASAPI 造成卡顿）

    def __init__(self):
        self.available = False
        self.error = ""
        self._sc = None
        self._np = None
        self._thread = None
        self._stop = threading.Event()
        self._lock = threading.Lock()
        self._bands = [0.0] * self.BANDS
        self._level = 0.0
        self._beat = 0.0
        self._audio_ok = False
        self._last_update_at = 0.0
        self._playing = False
        self._warn_at = 0.0
        self._reopen_log_at = 0.0
        try:
            import soundcard as sc
            import numpy as np
            self._sc = sc
            self._np = np
            self.available = True
        except Exception as exc:
            self.error = str(exc)

    def start(self):
        if not self.available or self._thread is not None:
            return
        self._thread = threading.Thread(target=self._run, name="audio-spectrum", daemon=True)
        self._thread.start()

    def set_playing(self, playing):
        """由 MusicBridge 在每次 SMTC 轮询时同步当前是否播放中（用于静音自愈判定）。"""
        with self._lock:
            self._playing = bool(playing)

    def snapshot(self):
        now = time.monotonic()
        with self._lock:
            bands = [max(0, min(255, int(v * 255.0 + 0.5))) for v in self._bands]
            level = max(0, min(255, int(self._level * 255.0 + 0.5)))
            beat = max(0, min(255, int(self._beat * 255.0 + 0.5)))
            ok = (bool(self._audio_ok) and self._last_update_at > 0.0
                  and (now - self._last_update_at) <= self.STALE_DATA_SEC)
        return bands, level, beat, ok

    def _log_reopen(self, reason):
        now = time.monotonic()
        if now - self._reopen_log_at >= 30.0:
            self._reopen_log_at = now
            warn(f"音频频谱回环重新连接: {reason}")

    def _run(self):
        np = self._np
        sc = self._sc
        sr = self.RATE
        block = self.BLOCK
        nb = self.BANDS
        freqs = np.fft.rfftfreq(block, 1.0 / sr)
        edges = np.geomspace(45.0, 14000.0, nb + 1)
        bin_idx = []
        for i in range(nb):
            ii = np.where((freqs >= edges[i]) & (freqs < edges[i + 1]))[0]
            if len(ii) == 0:
                ii = np.array([int(np.argmin(np.abs(freqs - (edges[i] + edges[i + 1]) * 0.5)))])
            bin_idx.append(ii)
        window = np.hanning(block)
        norm = 4.0 / float(block)
        while not self._stop.is_set():
            rec_ok = False
            reopen_reason = ""
            smooth = [0.0] * nb
            level = 0.0
            beat = 0.0
            bass_avg = 0.0
            try:
                spk = sc.default_speaker()
                if spk is None:
                    raise RuntimeError("没有默认扬声器")
                spk_id = str(getattr(spk, "id", "") or getattr(spk, "name", ""))
                mic = None
                try:
                    mic = sc.get_microphone(spk.name, include_loopback=True)
                except Exception:
                    mic = None
                if mic is None or not getattr(mic, "isloopback", False):
                    mic = None
                    spk_name = str(getattr(spk, "name", "")).lower()
                    for m in sc.all_microphones(include_loopback=True):
                        if getattr(m, "isloopback", False) and spk_name and (
                                spk_name in m.name.lower() or m.name.lower() in spk_name):
                            mic = m
                            break
                if mic is None:
                    raise RuntimeError("未找到默认扬声器的 WASAPI 回环设备")
                with mic.recorder(samplerate=sr, channels=2, blocksize=block) as rec:
                    rec_ok = True
                    opened_at = time.monotonic()
                    silent_since = opened_at
                    last_dev_check = opened_at
                    with self._lock:
                        self._audio_ok = True
                        self._last_update_at = opened_at
                    while not self._stop.is_set():
                        data = rec.record(numframes=block)
                        if data is None or len(data) == 0:
                            continue
                        mono = data.mean(axis=1).astype(np.float32)
                        rms = float(np.sqrt(np.mean(mono * mono))) if mono.size else 0.0
                        now = time.monotonic()
                        if rms > 1e-5:
                            silent_since = now
                        lvl = min(1.0, max(0.0, rms * 4.5))
                        spec = np.abs(np.fft.rfft(mono * window))
                        vals = [0.0] * nb
                        for i in range(nb):
                            amp = float(np.max(spec[bin_idx[i]])) * norm
                            db = 20.0 * math.log10(amp + 1e-6)
                            v = (db + 55.0) / 50.0
                            if v < 0.0:
                                v = 0.0
                            elif v > 1.0:
                                v = 1.0
                            vals[i] = v ** 1.15
                        if lvl > level:
                            level += (lvl - level) * 0.55
                        else:
                            level += (lvl - level) * 0.08
                        for i in range(nb):
                            t = vals[i]
                            if t > smooth[i]:
                                smooth[i] += (t - smooth[i]) * 0.60
                            else:
                                smooth[i] += (t - smooth[i]) * 0.10
                        bass = (vals[0] + vals[1] + vals[2] + vals[3]) * 0.25
                        bass_avg += (bass - bass_avg) * 0.05
                        beat *= 0.82
                        if bass > bass_avg * 1.30 + 0.06 and bass > 0.08:
                            beat = 1.0
                        with self._lock:
                            self._bands = smooth.copy()
                            self._level = level
                            self._beat = beat
                            self._audio_ok = True
                            self._last_update_at = now
                        if now - last_dev_check >= self.DEVICE_CHECK_SEC:
                            last_dev_check = now
                            cur = None
                            cur_id = ""
                            cur_name = ""
                            try:
                                cur = sc.default_speaker()
                                cur_id = str(getattr(cur, "id", "") or getattr(cur, "name", ""))
                                cur_name = str(getattr(cur, "name", "") or "")
                            except Exception:
                                cur = None
                            device_changed = bool(cur is not None and cur_id and cur_id != spk_id)
                            if device_changed:
                                # v5.10.7：去抖——0.7 秒后再确认默认扬声器仍是新设备，才重开回环（切换瞬间设备会抖动）
                                self._stop.wait(self.DEVICE_DEBOUNCE_SEC)
                                if self._stop.is_set():
                                    break
                                try:
                                    cur2 = sc.default_speaker()
                                    cur2_id = str(getattr(cur2, "id", "") or getattr(cur2, "name", "")) if cur2 is not None else ""
                                    cur2_name = str(getattr(cur2, "name", "") or "") if cur2 is not None else ""
                                except Exception:
                                    cur2 = None
                                    cur2_id = ""
                                    cur2_name = ""
                                device_changed = bool(cur2 is not None and cur2_id and cur2_id != spk_id)
                                if device_changed:
                                    cur_name = cur2_name or cur_name
                            chk_now = time.monotonic()
                            if device_changed:
                                if (chk_now - opened_at) >= self.MIN_REOPEN_INTERVAL:
                                    reopen_reason = f"默认扬声器已切换为 {cur_name or cur_id}"
                                    break
                                # 刚重开过：暂缓到下次设备检查再试（避免连续重开），并刷新静音计时避免误判
                                silent_since = chk_now
                                last_dev_check = chk_now - self.DEVICE_CHECK_SEC + 0.5
                            else:
                                with self._lock:
                                    playing = self._playing
                                if not playing:
                                    # v5.10.7：只有连续播放中才累计静音时长（暂停很久后恢复播放不会立刻被误判为回环失效）
                                    silent_since = chk_now
                                elif (chk_now - silent_since) >= self.SILENCE_REOPEN_SEC:
                                    if (chk_now - opened_at) >= self.MIN_REOPEN_INTERVAL:
                                        reopen_reason = (f"播放中连续 {int(chk_now - silent_since)} 秒无音频信号"
                                                         f"（回环流可能已失效，重新打开默认扬声器）")
                                        break
                                    silent_since = chk_now
                if reopen_reason:
                    with self._lock:
                        self._audio_ok = False
                        self._bands = [0.0] * nb
                        self._level = 0.0
                        self._beat = 0.0
                        self._last_update_at = 0.0
                    self._log_reopen(reopen_reason)
                    self._stop.wait(0.25)
            except Exception as exc:
                with self._lock:
                    self._audio_ok = False
                now = time.monotonic()
                if now - self._warn_at >= 30.0:
                    self._warn_at = now
                    warn(f"音频频谱捕获失败（律动将暂不计入）: {type(exc).__name__}: {exc}")
                self._stop.wait(2.0)
            finally:
                if not rec_ok:
                    with self._lock:
                        self._audio_ok = False


class MusicBridge:
    """读取 Windows SMTC 当前媒体会话（歌名 / 歌手 / 播放状态 / 进度），异步拉取歌词并缓存。

    v5.10.7：SMTC 轮询重构（修复切换媒体时电脑卡顿、关闭浏览器后设备一直“等待电脑数据”）：
      - 会话管理器 GlobalSystemMediaTransportControlsSessionManager 只 request_async() 一次并缓存；
        旧版每次 poll 都重新 request_async()（实测本机一次 0.2~2.5 秒，无媒体会话时直接 2.5 秒超时），
        15Hz 轮询时会把发送线程占满、反复 TimeoutError 并在后台堆积等待 LPC 的线程；
      - SMTC 查询放到独立后台线程 smtc-worker（约 3Hz），poll() 只取最新快照 + 15Hz 频谱 / 歌词，
        SMTC 慢、超时或没有会话都不会阻塞音乐 / 游戏 UDP 发送；
      - 多会话（浏览器视频 + 音乐播放器同时存在）优先选“正在播放且歌名 / 歌手非空”的会话，
        关闭浏览器后能马上切到正在播放的音乐；当前会话正在播放时直接采用，不逐个查询其它会话；
      - 连续失败退避并重建会话管理器与事件循环；工作线程意外退出时由 poll() 自动拉起。
    """

    SMTC_WORKER_INTERVAL = 0.3      # SMTC 工作线程轮询间隔（秒）
    SMTC_QUERY_TIMEOUT = 1.2        # 缓存管理器后的单次查询超时（秒）
    SMTC_PROPS_TIMEOUT = 0.5        # 单个会话 try_get_media_properties_async 超时（卡死的会话不拖住其它会话）
    SMTC_REQUEST_TIMEOUT = 4.0      # 首次 request_async() 超时（秒；本机约 0.2~2.5 秒）
    SMTC_STALE_SEC = 6.0            # 快照超过该秒数未更新即视为无媒体（设备显示等待）

    def __init__(self):
        self.available = False
        self.import_error = ""
        self._mgr_cls = None
        self._lock = threading.Lock()
        self._cache = {}
        self._pending = set()
        self._warn_at = 0.0
        self._kugou = KuGouTimelineReader()
        self._kugou_logged = False
        self._snap_lock = threading.Lock()
        self._snap = None
        self._snap_at = 0.0
        self._worker = None
        self._worker_stop = threading.Event()
        self.audio = AudioSpectrumCapture()
        self.audio.start()
        try:
            from winsdk.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Mgr
            self._mgr_cls = Mgr
            self.available = True
        except Exception as exc:
            self.import_error = str(exc)
        if self.available:
            self._start_worker()

    def _start_worker(self):
        if self._worker is not None and self._worker.is_alive():
            return
        self._worker = threading.Thread(target=self._smtc_worker, name="smtc-worker", daemon=True)
        self._worker.start()

    async def _query_async(self, mgr=None):
        """查询一次 SMTC。mgr 传入已缓存的会话管理器（正常路径）；不传时兼容旧调用（request_async 一次）。"""
        if mgr is None:
            mgr = await self._mgr_cls.request_async()

        def _src(s):
            try:
                return str(getattr(s, "source_app_user_model_id", "") or "")
            except Exception:
                return ""

        sessions_err = None
        try:
            sessions = list(mgr.get_sessions())
        except Exception as exc:
            sessions = []
            sessions_err = exc
        try:
            cur = mgr.get_current_session()
        except Exception as exc:
            cur = None
            if sessions_err is not None:
                # 缓存的会话管理器已失效（例如从休眠恢复 / 媒体服务重启）：抛给工作线程计数并重建
                raise exc
        cur_src = _src(cur) if cur is not None else ""
        if cur is not None and not any((s is cur) or (_src(s) == cur_src and cur_src) for s in sessions):
            sessions.insert(0, cur)
        async def _props(sess):
            return await asyncio.wait_for(sess.try_get_media_properties_async(), timeout=self.SMTC_PROPS_TIMEOUT)

        best = None
        for sess in sessions:
            try:
                st = int(sess.get_playback_info().playback_status)
            except Exception:
                st = 0
            playing = (st == 4)   # PlaybackStatus.PLAYING
            is_cur = (sess is cur) or (bool(cur_src) and _src(sess) == cur_src)
            # 单个会话的元数据查询限时 0.5 秒：某个播放器卡死时跳过它，继续看其它会话
            try:
                props = await _props(sess)
            except Exception:
                continue
            title = (getattr(props, "title", "") or "").strip()
            artist = (getattr(props, "artist", "") or "").strip()
            if not title and not artist:
                continue
            score = (2 if playing else 0) + (1 if is_cur else 0)
            if best is None or score > best[0]:
                best = (score, sess, title, artist, playing)
            # 当前会话就在播放：直接采用（常见路径只查 1 个会话），不再查询其它会话
            if playing and is_cur:
                break
        if best is None:
            return None
        _, sess, title, artist, playing = best
        source = _src(sess)
        progress = 0.0
        duration = 0.0
        try:
            tl = sess.get_timeline_properties()
            def _sec(v):
                try:
                    return max(0.0, float(v.total_seconds()))
                except Exception:
                    return 0.0
            start = _sec(tl.start_time)
            end = _sec(tl.end_time)
            pos = _sec(tl.position)
            duration = max(0.0, end - start)
            progress = max(0.0, pos - start)
            if duration > 0:
                progress = min(progress, duration)
        except Exception:
            pass
        return {"active": True, "playing": playing, "source": source, "title": title, "artist": artist,
                "progress": progress, "duration": duration}

    def _smtc_worker(self):
        """后台 SMTC 查询线程：慢查询 / 超时 / 无会话都不影响 poll() 的 15Hz 发送。"""
        loop = None
        mgr = None
        fail_streak = 0
        backoff = 0.0
        last_err_log = 0.0
        while not self._worker_stop.is_set():
            sleep_s = self.SMTC_WORKER_INTERVAL
            try:
                if loop is None:
                    loop = asyncio.new_event_loop()
                if mgr is None:
                    mgr = loop.run_until_complete(asyncio.wait_for(
                        self._mgr_cls.request_async(), timeout=self.SMTC_REQUEST_TIMEOUT))
                info = loop.run_until_complete(asyncio.wait_for(
                    self._query_async(mgr), timeout=self.SMTC_QUERY_TIMEOUT))
                # 酷狗音乐：SMTC 时间轴恒为 0 → 用只读内存时间轴补齐（放在本线程，扫描内存不阻塞发送线程）
                if info and "kugou" in str(info.get("source", "")).lower():
                    kg = self._kugou.read()
                    if kg:
                        pos_s, dur_s = kg
                        info["progress"] = max(0.0, min(pos_s, dur_s)) if dur_s > 0 else max(0.0, pos_s)
                        info["duration"] = max(0.0, dur_s)
                        if not self._kugou_logged:
                            self._kugou_logged = True
                            log("酷狗时间轴：已通过只读内存读取播放进度 / 总时长（SMTC 时间轴为 0）")
                with self._snap_lock:
                    self._snap = info
                    self._snap_at = time.monotonic()
                fail_streak = 0
                backoff = 0.0
            except Exception as exc:
                fail_streak += 1
                now = time.monotonic()
                if now - last_err_log >= 30.0:
                    last_err_log = now
                    warn(f"读取系统媒体信息失败（SMTC）: {type(exc).__name__}: {exc}")
                if fail_streak >= 3:
                    # 连续失败（例如从休眠恢复 / 媒体服务重启）：丢弃会话管理器与事件循环，指数退避后重建
                    fail_streak = 0
                    try:
                        if loop is not None and not loop.is_closed():
                            loop.close()
                    except Exception:
                        pass
                    loop = None
                    mgr = None
                    backoff = min(5.0, 1.0 if backoff <= 0.0 else backoff * 2.0)
                    sleep_s = backoff
                else:
                    sleep_s = 0.4
            if self._worker_stop.wait(sleep_s):
                break
        try:
            if loop is not None and not loop.is_closed():
                loop.close()
        except Exception:
            pass

    def _fetch_worker(self, key, title, artist):
        try:
            lines = fetch_lyrics(title, artist)
        except Exception:
            lines = []
        with self._lock:
            self._cache[key] = lines or []
            self._pending.discard(key)

    def _get_lyrics(self, title, artist, progress):
        key = (title.strip().lower(), artist.strip().lower())
        with self._lock:
            lines = self._cache.get(key)
            if lines is None and key not in self._pending:
                self._pending.add(key)
                threading.Thread(target=self._fetch_worker, args=(key, title, artist),
                                 name="lyrics-fetch", daemon=True).start()
        if not lines:
            return "", "", ""
        idx = -1
        for i, (t, _) in enumerate(lines):
            if t <= progress + 0.15:
                idx = i
            else:
                break
        if idx < 0:
            return "", "♪ 前奏", lines[0][1]
        prev = lines[idx - 1][1] if idx > 0 else ""
        cur = lines[idx][1]
        nxt = lines[idx + 1][1] if idx + 1 < len(lines) else ""
        return prev, cur, nxt

    def poll(self):
        """非阻塞：读取后台线程的最新 SMTC 快照 + 当前 15Hz 频谱 / 歌词（绝不在这里做 SMTC 网络 / 跨进程等待）。"""
        if not self.available:
            if self.audio is not None:
                self.audio.set_playing(False)
            return None
        try:
            if self._worker is None or not self._worker.is_alive():
                self._start_worker()
        except Exception:
            pass
        now = time.monotonic()
        with self._snap_lock:
            snap = dict(self._snap) if self._snap is not None else None
            snap_at = self._snap_at
        if snap is None or (now - snap_at) > self.SMTC_STALE_SEC:
            if self.audio is not None:
                self.audio.set_playing(False)
            return None
        info = snap
        try:
            if info.get("playing"):
                dur = float(info.get("duration") or 0.0)
                prog = float(info.get("progress") or 0.0) + max(0.0, now - snap_at)
                if dur > 0.0:
                    prog = min(prog, dur)
                info["progress"] = max(0.0, prog)
        except Exception:
            pass
        if self.audio is not None:
            try:
                self.audio.set_playing(bool(info.get("playing")))
                bands, lvl, beat, ok = self.audio.snapshot()
            except Exception:
                bands, lvl, beat, ok = [0] * MUSIC_BANDS, 0, 0, False
            info["audio_active"] = bool(ok)
            if info.get("playing") and ok:
                info["spectrum"] = bands
                info["level"] = lvl
                info["beat"] = beat
            else:
                info["spectrum"] = [0] * MUSIC_BANDS
                info["level"] = 0
                info["beat"] = 0
        try:
            prev, cur, nxt = self._get_lyrics(info["title"], info["artist"], info["progress"])
        except Exception:
            prev = cur = nxt = ""
        info["lyric_prev"] = prev
        info["lyric_cur"] = cur
        info["lyric_next"] = nxt
        return info


# ---------------------------------------------------------------------------
# v5.11.0 收音机 FM：pc-agent 侧播放器（Windows MediaPlayer WinRT → 电脑默认音响）
# ---------------------------------------------------------------------------
class SystemVolume:
    """v5.11.3：Windows 默认输出设备（扬声器 / 耳机）的系统主音量（Core Audio IAudioEndpointVolume，纯 ctypes，无第三方依赖）。

    - get() → 0..100 整数百分比（失败返回 None）；set(percent) → bool；
    - 控制的是与 Windows 任务栏音量滑块 / 键盘音量键相同的「默认播放设备主音量」——停止 / 关闭电台后其它程序的声音也受它控制；
    - 自动 CoInitializeEx；默认设备切换或调用失败时丢弃缓存、下次调用重新获取接口；
    - 非 Windows / 无音频输出设备 / COM 失败时 available=False，active=False，调用安全返回 None / False。
    """

    def __init__(self):
        self.available = False
        self.active = False
        self.error = ""
        self._lock = threading.RLock()
        self._ole32 = None
        self._ptr = None
        if os.name != "nt" or _wt is None:
            self.error = "not windows"
            return
        try:
            self._setup()
            self.available = True
        except Exception as exc:
            self.error = f"{type(exc).__name__}: {exc}"

    def _setup(self):
        ole32 = ctypes.WinDLL("ole32")
        ole32.CoInitializeEx.argtypes = [ctypes.c_void_p, _wt.DWORD]
        ole32.CoInitializeEx.restype = ctypes.c_long
        ole32.CoCreateInstance.argtypes = [ctypes.c_void_p, ctypes.c_void_p, _wt.DWORD,
                                           ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
        ole32.CoCreateInstance.restype = ctypes.c_long
        self._ole32 = ole32

        class GUID(ctypes.Structure):
            _fields_ = [("Data1", _wt.DWORD), ("Data2", _wt.WORD), ("Data3", _wt.WORD),
                        ("Data4", ctypes.c_ubyte * 8)]

        def mk_guid(text):
            import uuid
            u = uuid.UUID(text)
            g = GUID()
            g.Data1, g.Data2, g.Data3 = u.fields[0], u.fields[1], u.fields[2]
            for i, b in enumerate(u.bytes[8:]):
                g.Data4[i] = b
            return g

        self._CLSID_MMDeviceEnumerator = mk_guid("BCDE0395-E52F-467C-8E3D-C4579291692E")
        self._IID_IMMDeviceEnumerator = mk_guid("A95664D2-9614-4F35-A746-DE8DB63617E6")
        self._IID_IAudioEndpointVolume = mk_guid("5CDF2C82-841E-4546-9722-0CF74078229A")
        self._fn_release = ctypes.WINFUNCTYPE(ctypes.c_ulong, ctypes.c_void_p)
        self._fn_get_default = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, _wt.UINT, _wt.UINT,
                                                  ctypes.POINTER(ctypes.c_void_p))
        self._fn_activate = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.c_void_p, _wt.DWORD,
                                               ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p))
        self._fn_set_scalar = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.c_float, ctypes.c_void_p)
        self._fn_get_scalar = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.POINTER(ctypes.c_float))

    @staticmethod
    def _vtable(obj):
        return ctypes.cast(obj, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents

    def _release(self, obj):
        if obj:
            try:
                self._fn_release(self._vtable(obj)[2])(obj)
            except Exception:
                pass

    def _thread_init(self):
        # COINIT_MULTITHREADED；已初始化（S_FALSE）或已是其它套间（RPC_E_CHANGED_MODE）都可继续用 COM
        try:
            self._ole32.CoInitializeEx(None, 0)
        except Exception:
            pass

    def _open_locked(self):
        self._close_locked()
        self._thread_init()
        enum = ctypes.c_void_p()
        hr = self._ole32.CoCreateInstance(ctypes.byref(self._CLSID_MMDeviceEnumerator), None, 23,
                                          ctypes.byref(self._IID_IMMDeviceEnumerator), ctypes.byref(enum))
        if hr < 0 or not enum.value:
            raise OSError("CoCreateInstance MMDeviceEnumerator hr=0x%08X" % (hr & 0xFFFFFFFF))
        dev = ctypes.c_void_p()
        try:
            # GetDefaultAudioEndpoint(eRender=0, eConsole=0, &dev)：任务栏音量滑块对应的默认播放设备
            hr = self._fn_get_default(self._vtable(enum)[4])(enum, 0, 0, ctypes.byref(dev))
        finally:
            self._release(enum)
        if hr < 0 or not dev.value:
            raise OSError("GetDefaultAudioEndpoint hr=0x%08X" % (hr & 0xFFFFFFFF))
        vol = ctypes.c_void_p()
        try:
            # IMMDevice::Activate(IID_IAudioEndpointVolume, CLSCTX_ALL=23, None, &vol)
            hr = self._fn_activate(self._vtable(dev)[3])(dev, ctypes.byref(self._IID_IAudioEndpointVolume), 23,
                                                        None, ctypes.byref(vol))
        finally:
            self._release(dev)
        if hr < 0 or not vol.value:
            raise OSError("Activate IAudioEndpointVolume hr=0x%08X" % (hr & 0xFFFFFFFF))
        self._ptr = vol

    def _close_locked(self):
        if self._ptr:
            self._release(self._ptr)
            self._ptr = None

    def get(self):
        """返回默认播放设备主音量百分比 0..100（整数），失败返回 None。"""
        if not self.available:
            return None
        with self._lock:
            for _ in range(2):
                try:
                    if not self._ptr:
                        self._open_locked()
                    val = ctypes.c_float(0.0)
                    # IAudioEndpointVolume::GetMasterVolumeLevelScalar (vtable 9)
                    hr = self._fn_get_scalar(self._vtable(self._ptr)[9])(self._ptr, ctypes.byref(val))
                    if hr < 0:
                        raise OSError("GetMasterVolumeLevelScalar hr=0x%08X" % (hr & 0xFFFFFFFF))
                    self.active = True
                    return int(round(max(0.0, min(1.0, float(val.value))) * 100.0))
                except Exception as exc:
                    self.active = False
                    self._close_locked()
                    self.error = f"{type(exc).__name__}: {exc}"
            return None

    def set(self, percent):
        """设置默认播放设备主音量为 percent%（0..100），成功返回 True。"""
        if not self.available:
            return False
        pct = max(0, min(100, int(round(float(percent)))))
        with self._lock:
            for _ in range(2):
                try:
                    if not self._ptr:
                        self._open_locked()
                    # IAudioEndpointVolume::SetMasterVolumeLevelScalar (vtable 7)
                    hr = self._fn_set_scalar(self._vtable(self._ptr)[7])(self._ptr, ctypes.c_float(pct / 100.0), None)
                    if hr < 0:
                        raise OSError("SetMasterVolumeLevelScalar hr=0x%08X" % (hr & 0xFFFFFFFF))
                    self.active = True
                    return True
                except Exception as exc:
                    self.active = False
                    self._close_locked()
                    self.error = f"{type(exc).__name__}: {exc}"
            return False


SYSVOL = SystemVolume()


class RadioPlayer:
    """后台线程：按设备 RADIO? 状态用 Windows MediaPlayer 播放合法公开网络电台流。

    - 设备端保存电台开关 / 频率（87.5–108.0MHz 合法 FM 广播频段）/ 主题 / 音量；Agent 轮询 RADIO? 后调用
      update_from_device() 同步：on=True 且该频率有电台 URL → 播放，on=False 或无电台 → 停止；URL 变化自动切台；
      v5.11.3：设备端音量（radioVolume）代表 **电脑系统输出音量**：设备端调音量（收音机页编码器音量模式 / 快捷菜单 /
      配置工具）→ 立即写入 Windows 默认播放设备主音量（SystemVolume），MediaPlayer 固定 100% 输出；用鼠标 / 键盘改了
      电脑音量 → Agent 每轮询把实际系统音量用 RADIO vol= 写回设备，双向同步；系统音量接口不可用时退回旧行为
      （仅调节 MediaPlayer.volume）。播放状态（connecting / playing / error / stopped）由 Agent 回传 RADIOSTAT 给设备显示；
    - 线程内自建 asyncio 事件循环（WinRT 异步调用需要）；MediaPlayer 输出到 Windows 默认音频设备，
      AudioSpectrumCapture 的 WASAPI 回环会采集到电台音频，GameBridge 据此发送 16 段频谱（音乐页 / 收音机页律动）；
    - 未安装 winsdk 或线程异常时 available=False、状态 error，不退出主程序。
    """

    def __init__(self):
        self._lock = threading.Lock()
        self._desired = {"on": False, "url": "", "station": "", "freq_x10": 0, "volume": 80}
        self._state = "stopped"
        self._msg = ""
        self._state_at = time.monotonic()
        self._thread = None
        self._stop_event = threading.Event()
        self._wake = threading.Event()
        self.available = True
        self.import_error = ""
        self._started = False
        # v5.11.3：设备音量 ↔ 电脑系统音量双向同步
        self._dev_vol_seen = None       # 最近一次 RADIO? 上报的设备端音量（首次上报只记录，不覆盖电脑音量）
        self._expect_dev_vol = None     # Agent 主动 RADIO vol= 推送后的预期回显值（回显不算设备端调节）
        self._expect_dev_vol_at = 0.0
        self._last_vol_push = 0.0       # 最近一次向设备推送电脑音量的时间（monotonic）
        self._last_vol_pushed = None    # 最近一次向设备推送的电脑音量
        self._pc_volume_warn_at = 0.0

    def start(self):
        if self._started:
            return
        self._started = True
        self._stop_event.clear()
        self._thread = threading.Thread(target=self._run_thread, name="radio-player", daemon=True)
        self._thread.start()

    def stop(self):
        self._stop_event.set()
        self._wake.set()

    def update_from_device(self, info):
        """由 Agent 轮询 RADIO? 后调用；info 为设备返回的 JSON dict。

        v5.11.3：设备端 radioVolume 即电脑系统输出音量——设备端音量变化（收音机页编码器音量模式 / 快捷菜单 /
        配置工具）时立即写入 Windows 默认播放设备主音量；首次上报只记录（不把电脑音量改成设备保存值，
        由 push_volume_to_device 把电脑实际音量同步给设备）；Agent 主动写回设备的回显不算设备端变化。
        """
        try:
            on = bool(info.get("on"))
            url = str(info.get("url") or "").strip()
            station = str(info.get("station") or "").strip()
            try:
                freq_x10 = int(info.get("freqX10") or 0)
            except Exception:
                freq_x10 = 0
            try:
                volume = max(0, min(100, int(info.get("volume", 80))))
            except Exception:
                volume = 80
        except Exception:
            return
        changed = False
        apply_pc_vol = None
        with self._lock:
            old = self._desired
            new = {"on": on, "url": url, "station": station, "freq_x10": freq_x10, "volume": volume}
            if new != old:
                self._desired = new
                changed = True
            prev_vol = self._dev_vol_seen
            self._dev_vol_seen = volume
            if prev_vol is not None and volume != prev_vol:
                echo = (self._expect_dev_vol is not None and volume == self._expect_dev_vol
                        and (time.monotonic() - self._expect_dev_vol_at) <= 2.5)
                if echo:
                    self._expect_dev_vol = None
                else:
                    apply_pc_vol = volume
                    self._expect_dev_vol = None
        if changed:
            self._wake.set()
        if apply_pc_vol is not None and SYSVOL.available:
            if SYSVOL.set(apply_pc_vol):
                log("电脑系统音量 → %d%%（设备端调节）" % apply_pc_vol)
            elif time.monotonic() - self._pc_volume_warn_at >= 10.0:
                self._pc_volume_warn_at = time.monotonic()
                warn("设置电脑系统音量失败，暂退回仅调节电台播放器音量: %s" % SYSVOL.error)

    def note_device_volume_push(self, vol):
        """Agent 即将向设备发送 RADIO vol= 前调用：记录预期回显，避免回显被当成设备端改动再写回电脑音量。"""
        with self._lock:
            self._expect_dev_vol = int(vol)
            self._expect_dev_vol_at = time.monotonic()

    def push_volume_to_device(self, link, dev, now):
        """v5.11.3：电脑系统音量 → 设备同步。用鼠标 / 键盘 / 其它程序改了电脑音量时，把实际系统音量写回设备
        （RADIO vol=），让设备显示与 NVS radioVol 跟随电脑音量；设备端刚改过音量（等待写入电脑）时不抢写。"""
        if not (SYSVOL.available and dev):
            return
        pc = SYSVOL.get()
        if pc is None:
            return
        try:
            dev_vol = int(dev.get("volume", -1))
        except Exception:
            return
        if dev_vol < 0 or abs(pc - dev_vol) <= 1:
            return
        if now - self._last_vol_push < 0.6:
            return
        if pc == self._last_vol_pushed and now - self._last_vol_push < 3.0:
            return
        self._last_vol_push = now
        self._last_vol_pushed = pc
        self.note_device_volume_push(pc)
        try:
            resp = link.command("RADIO vol=%d" % pc, timeout=1.0)
        except Exception:
            resp = None
        if resp == "OK":
            log("电脑系统音量 %d%% → 同步设备音量显示" % pc)

    def snapshot_desired(self):
        with self._lock:
            return dict(self._desired)

    def status(self):
        with self._lock:
            return self._state, self._msg

    def _set_state(self, st, msg=""):
        with self._lock:
            if st != self._state or msg != self._msg:
                self._state = st
                self._msg = msg
                self._state_at = time.monotonic()

    def music_info(self, audio):
        """给 GameBridge 合成 MUSIC UDP 遥测：标题 = 电台名，歌手 = FM 频率，频谱取 WASAPI 回环（真实电台音频）。"""
        with self._lock:
            d = dict(self._desired)
            st = self._state
        if not (d["on"] and d["url"] and d["station"] and st in ("connecting", "playing")):
            return None
        bands, lvl, beat, ok = [0] * MUSIC_BANDS, 0, 0, False
        if audio is not None:
            try:
                bands, lvl, beat, ok = audio.snapshot()
            except Exception:
                pass
        fx = int(d.get("freq_x10") or 0)
        freq_txt = ("FM %d.%d MHz" % (fx // 10, fx % 10)) if fx > 0 else "FM RADIO"
        return {
            "active": True, "playing": True, "source": "radio",
            "title": d["station"], "artist": freq_txt,
            "progress": 0.0, "duration": 0.0,
            "lyric_prev": "", "lyric_cur": "", "lyric_next": "",
            "audio_active": bool(ok),
            "spectrum": bands if ok else [0] * MUSIC_BANDS,
            "level": lvl if ok else 0,
            "beat": beat if ok else 0,
        }

    def _run_thread(self):
        loop = None
        try:
            loop = asyncio.new_event_loop()
            asyncio.set_event_loop(loop)
            loop.run_until_complete(self._main_loop())
        except Exception as exc:
            self.available = False
            self.import_error = f"{type(exc).__name__}: {exc}"
            warn(f"收音机播放线程异常: {self.import_error}")
            self._set_state("error", "radio player crashed")
        finally:
            try:
                if loop is not None and not loop.is_closed():
                    loop.close()
            except Exception:
                pass

    async def _main_loop(self):
        try:
            from winsdk.windows.media.playback import MediaPlayer
            from winsdk.windows.media.core import MediaSource
            from winsdk.windows.foundation import Uri
        except Exception as exc:
            self.available = False
            self.import_error = str(exc)
            warn(f"收音机播放不可用（未安装 winsdk，pip install winsdk）: {exc}")
            self._set_state("error", "no winsdk")
            return
        player = None
        cur_url = ""
        cur_pvol = None
        err_flag = [0.0]  # 最近一次 media_failed 时间（monotonic，0=无）
        last_log = 0.0
        self._set_state("stopped", "")

        def _close():
            nonlocal player, cur_url, cur_pvol
            if player is not None:
                try:
                    player.pause()
                except Exception:
                    pass
                try:
                    player.close()
                except Exception:
                    pass
                player = None
            cur_url = ""
            cur_pvol = None

        def _on_failed(sender, args):
            err_flag[0] = time.monotonic()

        while not self._stop_event.is_set():
            d = self.snapshot_desired()
            want = bool(d["on"] and d["url"] and d["station"])
            if not want:
                if player is not None:
                    _close()
                    log("电台已停止")
                self._set_state("stopped", "")
                self._wake.wait(0.25)
                self._wake.clear()
                continue
            now = time.monotonic()
            # v5.11.3：电脑系统音量可用时播放器固定 100% 输出（响度由默认播放设备主音量决定，旋钮调的就是电脑音量）；
            # 系统音量接口不可用（非 Windows / 无音频输出设备）时退回旧行为：播放器音量跟随设备音量。
            want_pvol = 1.0 if (SYSVOL.available and SYSVOL.active) else max(0.0, min(1.0, d["volume"] / 100.0))
            # 切台：URL 变化 → 关闭旧播放器并重建
            if player is not None and d["url"] != cur_url:
                _close()
            if player is None:
                try:
                    player = MediaPlayer()
                    player.volume = want_pvol
                    cur_pvol = want_pvol
                    try:
                        player.add_media_failed(_on_failed)
                    except Exception:
                        pass
                    err_flag[0] = 0.0
                    player.source = MediaSource.create_from_uri(Uri(d["url"]))
                    player.play()
                    cur_url = d["url"]
                    self._set_state("connecting", "")
                    log("电台连接中：%s（%s）" % (d["station"], d["url"]))
                except Exception as exc:
                    _close()
                    self._set_state("error", (f"{type(exc).__name__}: {exc}")[:46])
                    if now - last_log >= 10.0:
                        last_log = now
                        warn(f"电台播放失败: {type(exc).__name__}: {exc}")
                    await asyncio.sleep(1.5)
                    continue
            # 音量同步（系统音量可用时固定 100%，系统音量接口失效时自动退回播放器音量跟随设备音量）
            if player is not None and want_pvol != cur_pvol:
                try:
                    player.volume = want_pvol
                    cur_pvol = want_pvol
                except Exception:
                    pass
            # 状态轮询（MediaPlaybackState: 0 none / 1 opening / 2 buffering / 3 playing / 4 paused / 5 stopped）
            if player is not None:
                state = None
                try:
                    state = int(player.current_state)
                except Exception:
                    state = None
                cur_state = self.status()[0]
                if err_flag[0] and now - err_flag[0] <= 2.0:
                    err_flag[0] = 0.0
                    _close()
                    self._set_state("error", "stream failed")
                    if now - last_log >= 5.0:
                        last_log = now
                        warn("电台播放失败：网络流无法播放（可能是网络 / 版权限制）")
                elif state == 3:
                    if cur_state != "playing":
                        self._set_state("playing", "")
                        fx = int(d.get("freq_x10") or 0)
                        log("电台播放中：%s（FM %d.%d MHz）" % (d["station"], fx // 10, fx % 10))
                elif state in (0, 5) and cur_state == "connecting":
                    if now - self._state_at > 6.0:
                        _close()
                        self._set_state("error", "open timeout")
                        if now - last_log >= 5.0:
                            last_log = now
                            warn("电台连接超时：无法打开网络流")
                elif state == 4:
                    try:
                        player.play()
                    except Exception:
                        pass
            await asyncio.sleep(0.15)
        _close()


RADIO = RadioPlayer()


class GameBridge:
    """后台线程：ETS2 共享内存 + CS2 GSI + SMTC 音乐 → UDP 20779 / 20780。"""

    def __init__(self, args):
        self.args = args
        self.port = int(getattr(args, "cs2_gsi_port", CS2_GSI_DEFAULT_PORT) or CS2_GSI_DEFAULT_PORT)
        self.ets2 = Ets2Reader()
        self.music = MusicBridge()
        self.music_reported = False
        self.radio_music_logged = False
        self.cs2_lock = threading.Lock()
        self.cs2_packet = cs2_inactive_packet()
        self.cs2_last_gsi = 0.0
        self.cs2_active = False
        self.cs2_reported = False
        self.ets2_active = False
        self.stop_event = threading.Event()
        self.thread = None
        self.server = None
        self.udp = None
        self._throttle = {}

    def _warn_every(self, key, msg, interval=30.0):
        now = time.monotonic()
        if now - self._throttle.get(key, 0.0) >= interval:
            self._throttle[key] = now
            warn(msg)

    def _make_server(self):
        bridge = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, fmt, *a):
                pass

            def do_POST(self):
                try:
                    n = int(self.headers.get("Content-Length") or 0)
                    if n < 0 or n > 512 * 1024:
                        self.send_response(413)
                        self.end_headers()
                        return
                    body = self.rfile.read(n) if n else b""
                    payload = json.loads(body.decode("utf-8", "replace"))
                    if not isinstance(payload, dict):
                        raise ValueError("bad payload")
                    auth = payload.get("auth")
                    token = auth.get("token") if isinstance(auth, dict) else None
                    if token != CS2_GSI_TOKEN:
                        self.send_response(403)
                        self.end_headers()
                        self.wfile.write(b"forbidden")
                        return
                    bridge.update_cs2(payload)
                    data = b"OK"
                    self.send_response(200)
                    self.send_header("Content-Length", str(len(data)))
                    self.end_headers()
                    self.wfile.write(data)
                except Exception:
                    try:
                        self.send_response(400)
                        self.end_headers()
                    except Exception:
                        pass

            def do_GET(self):
                data = b"MacroPad CS2 GSI bridge"
                self.send_response(200)
                self.send_header("Content-Type", "text/plain")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

        class Server(http.server.ThreadingHTTPServer):
            daemon_threads = True
            allow_reuse_address = True

        return Server(("127.0.0.1", self.port), Handler)

    def start(self):
        install_cs2_gsi_cfg(self.port)
        try:
            self.server = self._make_server()
            threading.Thread(target=self.server.serve_forever, name="cs2-gsi", daemon=True).start()
            log(f"CS2 GSI 监听: http://127.0.0.1:{self.port}（游戏内 cfg: {CS2_GSI_CONFIG_NAME}）")
        except Exception as exc:
            self.server = None
            warn(f"CS2 GSI 端口 {self.port} 启动失败（可能被占用）: {exc}；ETS2 桥仍可用")
        self.thread = threading.Thread(target=self._run, name="game-bridge", daemon=True)
        self.thread.start()
        if self.music.available:
            log(f"音乐模式：SMTC 已就绪 → UDP {MUSIC_UDP_PORT}（{MUSIC_RATE:.0f}Hz，歌词来自网易云，按歌名/歌手匹配）")
        else:
            warn(f"音乐模式不可用：未安装 winsdk（pip install winsdk）: {self.music.import_error}；仍会发送在线心跳")
        if self.music.audio.available:
            log("音乐律动：系统音频回环频谱已启动（16 段，soundcard WASAPI loopback）")
        else:
            warn(f"音乐律动不可用：未安装 soundcard / numpy（pip install soundcard numpy）: {self.music.audio.error}；频谱将保持静止")
        log(f"游戏遥测桥已启动：ETS2 共享内存 + CS2 GSI → UDP {PCGAME_UDP_PORT}（设备 WiFi）")

    def update_cs2(self, payload):
        fields = parse_cs2_gsi(payload)
        if fields is None:
            return
        pkt = pack_cs2(fields)
        with self.cs2_lock:
            self.cs2_packet = pkt
            self.cs2_last_gsi = time.monotonic()
            self.cs2_active = bool(fields.get("active"))
        if fields.get("active") and not self.cs2_reported:
            self.cs2_reported = True
            m = fields.get("map") or "?"
            log(f"CS2 GSI 已连接（地图 {m}）")

    def _send(self, pkt, port=None):
        if port is None:
            port = PCGAME_UDP_PORT
        ip = get_device_ip()
        if not ip:
            self._warn_every("noip", "等待设备 IP 以发送游戏/音乐遥测：串口连上设备后自动获取，或用 --game-udp-ip 指定", 60.0)
            return
        try:
            if self.udp is None:
                self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                self.udp.setblocking(False)
            self.udp.sendto(pkt, (ip, port))
        except OSError as exc:
            self._warn_every("udp", f"发送遥测 UDP 失败（{ip}:{port}）: {exc}", 10.0)

    def _run(self):
        next_ets2 = 0.0
        next_cs2 = 0.0
        next_music = 0.0
        next_dirt_sync = 0.0
        while not self.stop_event.is_set():
            now = time.monotonic()
            if now >= next_dirt_sync:
                next_dirt_sync = now + 20.0
                ip = get_device_ip()
                if ip:
                    try:
                        update_dirt_udp_config(ip)   # 游戏退出可能写回旧配置：每 20 秒核对一次
                    except Exception:
                        pass
            if now >= next_ets2:
                next_ets2 = now + 1.0 / PCGAME_ETS2_RATE
                active, fields = self.ets2.poll()
                self._send(pack_ets2(fields, active))
                if active != self.ets2_active:
                    self.ets2_active = active
                    if active:
                        log(f"ETS2 遥测已连接（{_finite((fields or {}).get('speed_kmh'), 0.0):.0f} km/h）")
                    else:
                        log("ETS2 遥测等待中（打开欧卡2并进入驾驶后自动显示）")
            if now >= next_cs2:
                next_cs2 = now + 1.0 / PCGAME_CS2_RATE
                with self.cs2_lock:
                    fresh = self.cs2_active and (now - self.cs2_last_gsi) <= CS2_GSI_EXPIRE_SEC
                    pkt = self.cs2_packet if fresh else cs2_inactive_packet()
                    timed_out = self.cs2_active and not fresh
                    if timed_out:
                        self.cs2_active = False
                        self.cs2_reported = False
                if timed_out:
                    log("CS2 GSI 超时（游戏退出或回到主菜单）")
                self._send(pkt)
            if now >= next_music:
                next_music = now + 1.0 / MUSIC_RATE
                # v5.11.0：收音机 FM 播放中优先发送电台音频遥测（标题 = 电台名，歌手 = FM 频率，频谱取 WASAPI 回环）
                rinfo = None
                try:
                    rinfo = RADIO.music_info(self.music.audio)
                except Exception:
                    rinfo = None
                if rinfo:
                    try:
                        if self.music.audio is not None:
                            self.music.audio.set_playing(True)
                    except Exception:
                        pass
                    self._send(pack_music(rinfo), MUSIC_UDP_PORT)
                    self.music_reported = False
                    if not self.radio_music_logged:
                        self.radio_music_logged = True
                        log(f"音乐模式已连接：{rinfo.get('title', '')}（{rinfo.get('artist', '')}）— 电台音频频谱已同步")
                else:
                    self.radio_music_logged = False
                    try:
                        minfo = self.music.poll()
                    except Exception as exc:
                        minfo = None
                        self._warn_every("musicpoll", f"音乐轮询异常: {type(exc).__name__}: {exc}", 30.0)
                    if minfo:
                        self._send(pack_music(minfo), MUSIC_UDP_PORT)
                        if not self.music_reported:
                            self.music_reported = True
                            log(f"音乐模式已连接：{minfo.get('title', '')} - {minfo.get('artist', '')}")
                    else:
                        self._send(pack_music(None), MUSIC_UDP_PORT)
                        if self.music_reported:
                            self.music_reported = False
                            log("音乐模式等待中（未检测到正在播放的媒体）")
            wake = min(next_ets2, next_cs2, next_music) - time.monotonic()
            self.stop_event.wait(max(0.005, min(0.05, wake)))

    def stop(self):
        self.stop_event.set()
        if self.server is not None:
            try:
                self.server.shutdown()
                self.server.server_close()
            except Exception:
                pass
            self.server = None
        self.ets2.close()
        try:
            if self.udp is not None:
                self.udp.close()
        except Exception:
            pass
        self.udp = None


def start_game_bridge(args):
    ip = (getattr(args, "game_udp_ip", None) or os.environ.get("MACROPAD_IP") or "").strip()
    if ip:
        set_device_ip(ip)
    else:
        cached = _load_cached_device_ip()
        if cached:
            set_device_ip(cached)
    bridge = GameBridge(args)
    bridge.start()
    return bridge


# ---------------------------------------------------------------------------
# 推送会话
# ---------------------------------------------------------------------------
def foreground_process_name():
    """v5.9.0：返回当前前台窗口的进程文件名（小写，如 code.exe），用于情景配置自动切换。仅 Windows 实现。"""
    if sys.platform != "win32":
        return ""
    try:
        user32 = ctypes.windll.user32
        k32 = ctypes.windll.kernel32
        hwnd = user32.GetForegroundWindow()
        if not hwnd:
            return ""
        pid = ctypes.wintypes.DWORD(0)
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if not pid.value:
            return ""
        h = k32.OpenProcess(0x1000, False, int(pid.value))   # PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            return ""
        try:
            buf = ctypes.create_unicode_buffer(260)
            size = ctypes.wintypes.DWORD(len(buf))
            if k32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)):
                return os.path.basename(buf.value).strip().lower()[:47]
            return ""
        finally:
            k32.CloseHandle(h)
    except Exception:
        return ""


class Agent:
    def __init__(self, args, frames):
        self.args = args
        self.frames = frames or []
        self.packets = [ANIM_SYNC_FRAME + f for f in self.frames]
        self.tel = Telemetry()
        self.weather = Weather(args) if (args.city is not None or args.lat is not None) else None
        self.frame_period = 1.0 / float(args.fps)
        self.stats_interval = args.telemetry_every if self.frames else args.interval
        self.streaming = False
        self.stream_ack = False
        self.frames_sent = 0
        self.logged_stream = False
        self.last_scene = ""
        self.last_scene_poll = 0.0
        # v5.11.0：收音机 FM 轮询 / 状态回传节流
        self.last_radio_poll = 0.0
        self.last_radio_stat = ""
        self.last_radio_msg = ""
        self.last_radio_stat_at = 0.0

    # ---- v5.9.0 情景感知：前台程序 → SCENE <exe> ----
    def poll_scene(self):
        if getattr(self.args, "no_scene_watch", False):
            return None
        now = time.monotonic()
        if now - self.last_scene_poll < getattr(self.args, "scene_interval", 0.6):
            return None
        self.last_scene_poll = now
        name = foreground_process_name()
        if not name or name == self.last_scene:
            return None
        self.last_scene = name
        return name

    def scene_supported(self, link):
        info = getattr(link, "info", None) or {}
        caps = info.get("caps") if isinstance(info.get("caps"), list) else []
        return "profiles" in caps

    def send_scene(self, link, exe_name):
        if not exe_name or not self.scene_supported(link):
            return False
        try:
            resp = link.command("SCENE " + exe_name, timeout=1.5)
            log(f"情景程序: {exe_name}（{resp}）")
            return True
        except Exception as exc:
            warn(f"发送情景程序失败: {exc}")
            return False

    # ---- v5.11.0 收音机 FM：轮询设备 RADIO? → 同步 RadioPlayer → 回传 RADIOSTAT ----
    def _send_radio_stat(self, link, st, msg=""):
        cmd = "RADIOSTAT st=" + st
        if msg:
            clean = re.sub(r"[;\r\n]+", " ", str(msg)).strip()[:40]
            if clean:
                cmd += ";msg=" + clean
        try:
            link.command(cmd, timeout=1.0)
        except Exception:
            pass
        self.last_radio_stat = st
        self.last_radio_msg = msg

    def radio_tick(self, link, now=None, force=False):
        info = getattr(link, "info", None) or {}
        caps = info.get("caps") if isinstance(info.get("caps"), list) else []
        if "radio" not in caps:
            return
        now = time.monotonic() if now is None else now
        if not force and (now - self.last_radio_poll) < 0.4:
            return
        self.last_radio_poll = now
        try:
            resp = link.command("RADIO?", timeout=1.0)
        except Exception:
            return
        if not resp or not resp.startswith("JSON:"):
            return
        try:
            dev = json.loads(resp[5:])
        except Exception:
            return
        RADIO.update_from_device(dev)
        RADIO.push_volume_to_device(link, dev, now)   # v5.11.3：电脑系统音量 → 设备 radioVol 双向同步
        st, msg = RADIO.status()
        if (not dev.get("on")) or (not dev.get("url")):
            if st != "stopped":
                self._send_radio_stat(link, "stopped", "")
            return
        if st == "stopped":
            # 设备已开启但播放线程尚未被唤醒：先回 connecting，避免把 “stopped” 写回设备造成闪跳
            st, msg = "connecting", ""
        if st != self.last_radio_stat or msg != self.last_radio_msg or (now - self.last_radio_stat_at) >= 2.5:
            self.last_radio_stat_at = now
            self._send_radio_stat(link, st, msg)

    # ---- 文本命令 ----
    def send_stats(self, link):
        d = self.tel.collect()
        link.command_ok(Telemetry.format_line(d), timeout=1.5)
        extra = f" | 动画累计 {self.frames_sent} 帧" if self.frames else ""
        log("电脑状态: " + stats_summary(d) + extra)
        return d

    def send_weather(self, link, now):
        """获取并发送天气；返回下一次允许尝试的时间（monotonic）。"""
        info = getattr(link, "info", None) or {}
        caps = info.get("caps") if isinstance(info.get("caps"), list) else []
        try:
            proto = int(info.get("protocol", 0))
        except Exception:
            proto = 0
        extended = ("aqi" in caps) or (proto >= 4)   # v4.0.0 固件不认识 wind/aqi/pm25，只发基础字段
        try:
            if extended:
                line, s = self.weather.fetch()
            else:
                line, s = self.weather.fetch(extended=False)
            link.command_ok(line, timeout=1.5)
            hum = f" 湿度 {s['hum']}%" if s["hum"] >= 0 else ""
            wind = f" 风速 {s.get('wind', -1)}km/h" if (extended and s.get("wind", -1) >= 0) else ""
            aq = ""
            if extended and s.get("aqi", -1) >= 0:
                aq = f" AQI {s['aqi']}"
                if s.get("pm25", -1) >= 0:
                    aq += f" PM2.5 {s['pm25']}"
            log(f"天气 {s['city']}: {s['temp']}C {s['desc']}{hum}{wind}{aq} 低 {s['tmin']}C 高 {s['tmax']}C")
            return now + self.args.weather_interval
        except WeatherError as exc:
            warn(f"天气更新失败: {exc}")
            return time.monotonic() + min(60.0, self.args.weather_interval)

    # ---- 二进制推帧 ----
    def enter_stream(self, link):
        info = getattr(link, "info", None) or {}
        caps = info.get("caps") if isinstance(info.get("caps"), list) else []
        ack = "anim-ack" in caps
        self.stream_ack = False
        cmd = "ANIMSTREAM ack=1" if ack else "ANIMSTREAM"
        resp = link.command(cmd, timeout=3.0)
        if resp is None:
            raise DeviceTimeout("ANIMSTREAM 超时无回复")
        if resp != "OK":
            raise DeviceError(f"ANIMSTREAM -> {resp}")
        self.stream_ack = ack
        self.streaming = True
        if not self.logged_stream:
            self.logged_stream = True
            mode = "分块+ANIMACK 流控" if ack else "分块兼容模式"
            if len(self.frames) == 1:
                log(f"已切到动画页：静态图（单帧，{mode}），每轮刷新一次")
            else:
                log(f"已切到动画页：GIF {len(self.frames)} 帧 @ {self.args.fps} fps 推流中（{mode}）")

    def leave_stream(self, link, timeout=3.0):
        if not self.streaming:
            self.stream_ack = False
            return
        link.write(ANIM_END)
        try:
            resp = link.wait_response(timeout)
        finally:
            self.streaming = False
            self.stream_ack = False
        if resp != "OK":
            raise DeviceError(f"结束动画推流失败: {resp or '超时'}")
        link.drain_input()

    def _wait_anim_ack(self, link, timeout=ANIM_ACK_TIMEOUT):
        """v5.10.11：等待设备对当前 4096B 负载块的 ANIMACK 确认；跳过事件行，ERR 立即抛出。"""
        deadline = time.monotonic() + timeout
        while True:
            remain = deadline - time.monotonic()
            if remain <= 0:
                return False
            line = link.read_line(remain)
            if line is None:
                return False
            if not line:
                continue
            if line == "ANIMACK":
                return True
            if line.startswith("ERR:"):
                # 设备已退出推流模式（如 anim timeout）
                self.streaming = False
                self.stream_ack = False
                raise DeviceError(f"设备推流错误: {line}")
            if line.startswith(EVENT_PREFIXES):
                continue
            # 其它为噪声 / 上一条命令残留，忽略继续等

    def _send_frame(self, link, idx):
        """v5.10.11：帧头 + 4096B 分块写入。ACK 模式下每收满 4096B 负载等设备 ANIMACK 再发下一块；
        旧固件每块后留 5ms 空闲。整帧（含最后一块的 ACK）完成后才返回，leave_stream / graceful_stop 可安全发 END。"""
        packet = self.packets[idx]
        payload_len = len(packet) - len(ANIM_SYNC_FRAME)   # 40960
        sent = 0
        while sent < payload_len:
            take = min(ANIM_CHUNK_BYTES, payload_len - sent)
            start = 0 if sent == 0 else (len(ANIM_SYNC_FRAME) + sent)   # 帧头与第一块合并写入
            end = len(ANIM_SYNC_FRAME) + sent + take
            link.write(packet[start:end])
            sent += take
            if self.stream_ack:
                if sent % ANIM_CHUNK_BYTES == 0:
                    if not self._wait_anim_ack(link):
                        self.streaming = False
                        self.stream_ack = False
                        raise DeviceTimeout("等待设备流控确认（ANIMACK）超时")
            elif ANIM_LEGACY_GAP > 0:
                time.sleep(ANIM_LEGACY_GAP)
        self.frames_sent += 1

    # ---- --once：推一轮文本 + 完整推一遍 GIF 后退出 ----
    def run_once(self, link):
        if not self.args.no_stats:
            self.send_stats(link)
        if self.weather is not None:
            self.send_weather(link, time.monotonic())
        if not self.frames:
            return
        n = len(self.frames)
        self.enter_stream(link)
        start = time.monotonic()
        for i in range(n):
            self._send_frame(link, i)
            if i + 1 < n:
                delay = max(0.040, (i + 1) * self.frame_period - (time.monotonic() - start))
                time.sleep(delay)
        self.leave_stream(link)
        log(f"单次推流完成：共 {n} 帧")

    # ---- 持续运行 ----
    def run_forever(self, link):
        args = self.args
        if not args.no_stats:
            self.send_stats(link)
        next_stats = time.monotonic() + self.stats_interval
        next_weather = None
        if self.weather is not None:
            next_weather = self.send_weather(link, time.monotonic())
        if not self.frames:
            msg = f"每 {self.stats_interval:.1f}s 推送一次电脑状态"
            if next_weather is not None:
                msg += f"，每 {args.weather_interval:.0f}s 更新天气"
            log(msg + "；Ctrl+C 退出")
            self._run_text_only(link, next_stats, next_weather)
        else:
            log(f"每 {self.stats_interval:.1f}s 暂停推流刷新一次电脑状态；Ctrl+C 退出")
            self._run_with_gif(link, next_stats, next_weather)

    def _run_text_only(self, link, next_stats, next_weather):
        args = self.args
        while True:
            now = time.monotonic()
            did = False
            try:
                self.radio_tick(link, now)   # v5.11.0：收音机状态轮询（内部 0.4s 节流）
            except Exception:
                pass
            if (not args.no_stats) and now >= next_stats:
                self.send_stats(link)
                next_stats = time.monotonic() + self.stats_interval
                did = True
            if next_weather is not None and time.monotonic() >= next_weather:
                next_weather = self.send_weather(link, time.monotonic())
                did = True
            sc = self.poll_scene()
            if sc:
                self.send_scene(link, sc)
                did = True
            if did:
                continue
            now = time.monotonic()
            wake = []
            if not args.no_stats:
                wake.append(next_stats)
            if next_weather is not None:
                wake.append(next_weather)
            delay = 0.2 if not wake else max(0.01, min(0.2, min(wake) - now))
            time.sleep(delay)

    def _run_with_gif(self, link, next_stats, next_weather):
        args = self.args
        n = len(self.frames)
        idx = 0
        while True:
            # 1) 先在文本模式下把已经到点的数据发完，避免刚进流就退出
            due = False
            try:
                self.radio_tick(link)   # v5.11.0：推流间隙在文本模式下同步收音机状态
            except Exception:
                pass
            if (not args.no_stats) and time.monotonic() >= next_stats:
                self.send_stats(link)
                next_stats = time.monotonic() + self.stats_interval
                due = True
            if next_weather is not None and time.monotonic() >= next_weather:
                next_weather = self.send_weather(link, time.monotonic())
                due = True
            if due:
                continue

            # 2) 进入推流模式，按帧率发帧，直到下一次文本数据到点
            self.enter_stream(link)
            next_frame = time.monotonic()
            single_sent = False
            while True:
                now = time.monotonic()
                stats_due = (not args.no_stats) and now >= next_stats
                weather_due = next_weather is not None and now >= next_weather
                if stats_due or weather_due:
                    break
                if n == 1 and single_sent:
                    wake = []
                    if not args.no_stats:
                        wake.append(next_stats)
                    if next_weather is not None:
                        wake.append(next_weather)
                    time.sleep(max(0.01, min(0.2, min(wake) - now)))
                    continue
                if now < next_frame:
                    time.sleep(min(0.02, next_frame - now))
                    continue
                self._send_frame(link, idx)
                if n == 1:
                    single_sent = True
                else:
                    idx = (idx + 1) % n
                # v5.9.2：每帧后至少留 40ms 空闲（实测 8fps 上限；背靠背连续写会让设备 USB 接收掉速成 ~1fps 卡顿）
                next_frame = max(time.monotonic() + 0.040, next_frame + self.frame_period)

            # 3) 结束推流 -> 回文本模式刷新状态 / 天气 -> 下一轮继续推流
            self.leave_stream(link)
            try:
                self.radio_tick(link, force=True)
            except Exception:
                pass
            if (not args.no_stats) and time.monotonic() >= next_stats:
                self.send_stats(link)
                next_stats = time.monotonic() + self.stats_interval
            if next_weather is not None and time.monotonic() >= next_weather:
                next_weather = self.send_weather(link, time.monotonic())


def graceful_stop(link, agent):
    """Ctrl+C / 退出时：若还在推流，先发 END 让固件回到文本协议模式并保持最后一帧。"""
    if link is None:
        return
    try:
        if agent is not None and agent.streaming:
            # v5.10.11：_send_frame 同步完成整帧（含最后一块 ANIMACK）后才返回，此处发 END 不会落在帧负载中间
            link.write(ANIM_END)
            resp = link.wait_response(1.5)
            agent.streaming = False
            agent.stream_ack = False
            if resp == "OK":
                log("已结束动画推流，屏幕停留在最后一帧")
    except Exception:
        pass
    try:
        link.close()
    except Exception:
        pass


# ---------------------------------------------------------------------------
# 命令行
# ---------------------------------------------------------------------------
def parse_args(argv=None):
    p = argparse.ArgumentParser(
        prog=("pc-agent" if getattr(sys, "frozen", False) else "pc-agent.py"),
        description="ESP32-S3 MacroPad v5.13.0 电脑端伴侣：USB 串口推送电脑状态 / 天气 / GIF，并后台桥接欧卡2/CS2 游戏遥测到 UDP 20779、系统媒体(SMTC)音乐/歌词 + 16 段音频频谱到 UDP 20780（酷狗 20.1 额外支持只读内存时间轴，v4.0.0+ 固件通用）。",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=textwrap.dedent("""\
            示例:
              python pc-agent.py                          # 自动探测串口，只推电脑状态
              python pc-agent.py --port COM5              # 指定串口
              python pc-agent.py --city Beijing           # 电脑状态 + 天气（建议英文/拼音城市名）
              python pc-agent.py --lat 39.90 --lon 116.40 --city-label Beijing
              python pc-agent.py --gif cat.gif --fps 8    # 电脑状态 + GIF 推流
              python pc-agent.py --gif cat.gif --once     # 推一轮就退出
              python pc-agent.py --yield-port             # 共享串口：每次推送后释放，配置工具可随时连接
              python pc-agent.py --yield-port --log-file "%LOCALAPPDATA%\\ESP32-S3-MacroPad\\pc-agent.log"
              python pc-agent.py --list-ports             # 列出本机 USB 串口

            环境变量:
              MACROPAD_PORT    等同于 --port（--port 优先）
              MACROPAD_IP      等同于 --game-udp-ip（设备当前 WiFi IP，可省略自动从串口获取）
              MACROPAD_CS2_CFG_DIR  CS2 的 game/csgo/cfg 目录（通常自动探测，无需设置）

            v5.8.2 游戏 / 音乐遥测桥（默认后台开启，--no-game-bridge 关闭）:
              音乐模式：Windows SMTC 读取当前媒体会话 + 网易云 LRC 同步歌词 → UDP 20780（需 pip install winsdk）；
              音乐律动：WASAPI 系统音频回环 → 16 段频谱 / 电平 / 节拍，15Hz 随包发送（需 pip install soundcard numpy）；
              酷狗音乐 20.1.x 的 SMTC 时间轴恒为 0，额外使用只读内存时间轴获取播放位置 / 总时长。
              欧卡2 (ETS2)：读取游戏目录已安装的遥测插件共享内存（Local\\Ets2TelemetryServer），
                            在游戏里进入驾驶后每 0.1s 通过 UDP 20779 发给设备；
              CS2：启动本机 HTTP 接收 GSI（默认 127.0.0.1:3052），并自动写入
                   game/csgo/cfg/gamestate_integration_macropad.cfg（重启 CS2 生效）。
              设备端“游戏模式”页：手柄模式自动进入，双击编码器在 DiRT / 欧卡2 / CS2 间切换，
              长按编码器退出游戏页回到最近普通页。

            依赖:
              pip install pyserial psutil                 # 必需
              pip install Pillow                          # 只有 --gif 需要
              pip install winsdk                          # 音乐模式（SMTC）需要；不装则其他功能照常
              pip install soundcard numpy                 # 音乐律动（WASAPI 回环频谱）需要；不装则频谱静止

            提醒:
              v5.0.0 起固件支持设备端 WiFi 在线天气 / 空气质量 / NTP 校时，
              可在配置工具网页或屏幕系统菜单中设置；本程序的 --city/--lat 天气推送仍可用，
              未运行时设备端天气会按配置的间隔自行更新。
              串口同一时间只能被一个程序打开：常规模式运行本程序时请关闭配置工具网页、Arduino 串口监视器；
              加 --yield-port 后每次推送完就释放串口，配置工具可以随时连上，配置工具占用期间本程序自动等待。
              注意 --yield-port 不能与 --gif 同时使用（推 GIF 需要持续占用串口）。
              推流或发状态不会输出任何键盘/手柄按键，也不占用 HID。
              pc-tool\\install-autostart.ps1 可一键安装 / 卸载开机自启（默认带 --yield-port 隐藏运行）。
        """),
    )
    p.add_argument("--port", "-p", help="串口名，如 COM5 或 /dev/ttyACM0；不填则自动探测（也可用环境变量 MACROPAD_PORT）")
    p.add_argument("--list-ports", action="store_true", help="列出本机 USB 串口后退出")
    p.add_argument("--interval", type=float, default=1.0, help="电脑状态推送间隔，秒（默认 1.0）")
    p.add_argument("--telemetry-every", type=float, default=3.0,
                   help="推流 GIF 时每隔多少秒暂停推流刷新一次电脑状态，秒（默认 3.0）")
    p.add_argument("--weather-interval", type=float, default=600.0, help="天气更新间隔，秒（默认 600）")
    loc = p.add_mutually_exclusive_group()
    loc.add_argument("--city", help="城市名（Open-Meteo 地理编码；建议英文/拼音，如 Beijing）")
    loc.add_argument("--lat", type=float, help="纬度（配合 --lon 使用，跳过地理编码）")
    p.add_argument("--lon", type=float, help="经度（配合 --lat 使用）")
    p.add_argument("--city-label", help="屏幕顶栏显示的地点名（ASCII，最多 23 字符；如 Shanghai）")
    p.add_argument("--gif", metavar="PATH", help="推送到「动画」页的 GIF / 图片（PNG/JPG 单帧也可以）")
    p.add_argument("--fps", type=int, default=8, help="GIF 推流帧率，1–8（默认 8；受 USB 串口实时带宽限制）")
    p.add_argument("--once", action="store_true", help="只推一轮状态/天气并完整推一遍 GIF 后退出")
    p.add_argument("--no-stats", action="store_true", help="不推送电脑状态（只推天气 / GIF）")
    p.add_argument("--yield-port", action="store_true",
                   help="共享串口模式：每次推送后关闭串口并休眠到下次推送，方便配置工具随时连接（不能与 --gif 同时使用）")
    p.add_argument("--log-file", metavar="PATH", help="把运行日志追加写入文件（开机自启 / pythonw 隐藏运行时使用）")
    p.add_argument("--no-game-bridge", action="store_true",
                   help="关闭后台游戏/音乐遥测桥（默认开启：ETS2 共享内存 + CS2 GSI → UDP 20779；SMTC 音乐/歌词 → UDP 20780）")
    p.add_argument("--game-udp-ip", metavar="IP",
                   help="设备当前 WiFi IP（默认从串口 WIFI? 自动获取；也可用环境变量 MACROPAD_IP）")
    p.add_argument("--cs2-gsi-port", type=int, default=CS2_GSI_DEFAULT_PORT,
                   help=f"CS2 GSI 本机 HTTP 监听端口（默认 {CS2_GSI_DEFAULT_PORT}；SimHub 使用 3051）")
    p.add_argument("--no-scene-watch", action="store_true",
                   help="不监听前台程序（v5.9.0 默认监听前台窗口并发送 SCENE <exe>，按设备上的情景规则自动切换 Profile）")
    p.add_argument("--scene-interval", type=float, default=0.6,
                   help="前台程序检测间隔秒数（默认 0.6）")
    p.add_argument("--version", action="version", version=f"%(prog)s {AGENT_VERSION}")

    args = p.parse_args(argv)
    if args.list_ports:
        return args
    if args.cs2_gsi_port < 1 or args.cs2_gsi_port > 65535:
        p.error("--cs2-gsi-port 必须在 1..65535 之间")
    if args.yield_port and args.gif:
        p.error("--yield-port 不能与 --gif 同时使用（GIF 推流需要持续占用串口；推 GIF 时请先关闭配置工具）")
    if args.city is not None:
        args.city = args.city.strip() or None
    if (args.lat is None) != (args.lon is None):
        p.error("--lat 和 --lon 必须同时给出")
    if args.city_label is not None:
        args.city_label = args.city_label.strip() or None
    if args.city_label and not (args.city is not None or args.lat is not None):
        p.error("--city-label 需要配合 --city 或 --lat/--lon 使用")
    if args.fps < 1:
        args.fps = 1
    if args.fps > FPS_MAX:
        warn(f"--fps {args.fps} 超过实时推流上限，已限制为 {FPS_MAX}")
        args.fps = FPS_MAX
    args.interval = max(0.2, args.interval)
    args.telemetry_every = max(0.5, args.telemetry_every)
    args.weather_interval = max(30.0, args.weather_interval)
    args.scene_interval = max(0.2, float(getattr(args, "scene_interval", 0.6) or 0.6))
    return args


def _connect_link(explicit_port):
    if explicit_port:
        return connect_explicit(explicit_port)
    return connect_auto()


def _firmware_banner(link, port, shared=False):
    info = link.info or {}
    disp = info.get("display") if isinstance(info.get("display"), dict) else {}
    disp_txt = ""
    if disp:
        disp_txt = (f" · 屏幕 {disp.get('driver', '?')} {disp.get('width', '?')}x{disp.get('height', '?')}"
                    f" ({disp.get('pages', '?')} 页)")
    tail = "（共享串口模式：推送后自动释放串口）" if shared else ""
    return (f"已连接 {port} · 固件 v{info.get('version', '?')} "
            f"(build {info.get('build', '?')}, protocol {info.get('protocol', '?')}){disp_txt}{tail}")


def run_yield_loop(agent, args, explicit_port, retry_delay):
    """--yield-port：每次推送后关闭串口并释放，直到下一次推送再重连。

    两次推送之间的休眠窗口里配置工具 / 串口监视器可以连接设备；配置工具占用期间本脚本反复尝试打开失败并等待，
    配置工具断开后会在 retry_delay 内自动恢复推送。串口忙碌的提示每 10 秒最多打印一次。
    """
    next_stats = time.monotonic() if not args.no_stats else None
    next_weather = time.monotonic() if agent.weather is not None else None
    next_radio = time.monotonic() if not args.once else None   # v5.11.0：收音机状态轮询
    first_logged = False
    last_port = None
    wait_logged_at = 0.0
    pending_scene = None

    while True:
        # 1) 等到有数据到点（首次立即到期）；顺带检测前台程序变化（情景配置）
        while True:
            now = time.monotonic()
            try:
                sc = agent.poll_scene()
                if sc:
                    pending_scene = sc
            except Exception:
                pass
            dues = [t for t in (next_stats, next_weather, next_radio) if t is not None]
            if pending_scene:
                dues.append(now)
            if not dues:
                time.sleep(0.3)
                continue
            nxt = min(dues)
            if now >= nxt:
                break
            time.sleep(min(0.2, max(0.01, nxt - now)))

        # 2) 连接（可能正被配置工具 / 串口监视器占用）
        try:
            link, port = _connect_link(explicit_port)
        except OldFirmwareError as exc:
            msg = f"[错误] {exc}"
            if sys.stderr:
                try:
                    sys.stderr.write(msg + "\n")
                    sys.stderr.write("        请用 Arduino IDE 烧录 v4.0.0 及以上固件（firmware/ESP32-S3-MacroPad/，v5.1.0 需先安装 LovyanGFX 库）。\n")
                    sys.stderr.flush()
                except Exception:
                    pass
            _file_log(msg)
            return 2
        except NoDeviceError as exc:
            now = time.monotonic()
            if now - wait_logged_at >= 10.0:
                warn(f"等待设备（串口可能正被配置工具 / 串口监视器占用）: {exc}")
                wait_logged_at = now
            time.sleep(retry_delay)
            continue
        except Exception as exc:
            # 串口正被配置工具释放 / 重新枚举的瞬间可能抛出 pyserial 底层异常；
            # 共享模式绝不能因此退出（开机自启后没有人工重启）。
            now = time.monotonic()
            if now - wait_logged_at >= 10.0:
                warn(f"串口临时异常，稍后重试: {type(exc).__name__}: {exc}")
                wait_logged_at = now
            time.sleep(retry_delay)
            continue

        try:
            refresh_device_ip_from_link(link)
        except Exception:
            pass
        if (not first_logged) or port != last_port:
            log(_firmware_banner(link, port, shared=True))
            first_logged = True
            last_port = port

        # 3) 推送本轮到点的数据，然后无论成败都释放串口
        try:
            now = time.monotonic()
            if next_stats is not None and now >= next_stats:
                agent.send_stats(link)
                next_stats = time.monotonic() + agent.stats_interval
            if next_weather is not None and time.monotonic() >= next_weather:
                next_weather = agent.send_weather(link, time.monotonic())
            if pending_scene:
                agent.send_scene(link, pending_scene)
                pending_scene = None
            if next_radio is not None and now >= next_radio:
                try:
                    agent.radio_tick(link, now, force=True)
                except Exception:
                    pass
                next_radio = time.monotonic() + 0.8
        except Exception as exc:
            warn(f"通信中断: {exc}（{retry_delay:.0f}s 后重试）")
            time.sleep(retry_delay)
        finally:
            try:
                graceful_stop(link, agent)
            except Exception:
                pass


def main(argv=None):
    configure_console()
    args = parse_args(argv)
    if args.list_ports:
        return cmd_list_ports()
    if args.log_file:
        open_log_file(args.log_file)

    # v5.3：后台游戏遥测桥（ETS2 共享内存 + CS2 GSI → 设备 UDP 20779），独立于串口会话
    bridge = None
    if not args.no_game_bridge and not args.once:
        try:
            bridge = start_game_bridge(args)
        except Exception as exc:
            warn(f"启动游戏遥测桥失败: {exc}")

    frames = None
    if args.gif:
        if not os.path.isfile(args.gif):
            die(f"找不到动画文件: {args.gif}")
        try:
            frames = load_gif_frames(args.gif)
        except GifError as exc:
            die(str(exc))
        log(f"已加载 {os.path.basename(args.gif)}: {len(frames)} 帧 · 160x128 RGB565 · {args.fps} fps")

    weather_wanted = args.city is not None or args.lat is not None
    if args.no_stats and not frames and not weather_wanted:
        die("--no-stats 时至少还需要 --gif 或天气（--city / --lat --lon）之一")

    agent = Agent(args, frames)
    # v5.11.0：收音机 FM 播放线程（与串口 / 游戏遥测桥独立；--once 单次推送模式不启动）
    if not args.once:
        try:
            RADIO.start()
            atexit.register(RADIO.stop)
            # v5.11.3：电台音量 = 电脑系统输出音量（默认播放设备主音量，设备 ↔ 电脑双向同步）
            if SYSVOL.available and SYSVOL.get() is not None:
                log("系统音量控制已就绪：电台音量 = 电脑默认播放设备主音量（当前 %d%%，与设备双向同步）" % SYSVOL.get())
            else:
                warn("系统音量控制不可用（%s），电台音量仅调节播放器音量" % (SYSVOL.error or "no audio endpoint"))
        except Exception as exc:
            warn(f"启动收音机播放器失败: {exc}")
    env_port = (os.environ.get("MACROPAD_PORT") or "").strip()
    explicit_port = args.port or env_port or None
    retry_delay = 2.0
    # v5.9.3：未捕获异常 / 线程异常写入日志；yield-port 后台循环崩溃后自动重启（开机自启没有人工重启）
    try:
        sys.excepthook = lambda et, ev, tb: _log_exception("未捕获异常", ev if isinstance(ev, BaseException) else Exception(ev))
    except Exception:
        pass
    try:
        threading.excepthook = lambda a: _log_exception("线程异常", a.exc_value if isinstance(getattr(a, "exc_value", None), BaseException) else Exception(str(a.exc_value)))
    except Exception:
        pass
    if args.yield_port and not args.once:
        while True:
            try:
                return run_yield_loop(agent, args, explicit_port, retry_delay)
            except KeyboardInterrupt:
                if sys.stdout:
                    try:
                        sys.stdout.write("\n")
                    except Exception:
                        pass
                log("已停止")
                return 0
            except SystemExit:
                raise
            except BaseException as exc:
                _log_exception(f"后台循环异常（{type(exc).__name__}: {exc}），2 秒后自动恢复", exc)
                time.sleep(2.0)
                continue
    link = None
    try:
        while True:
            try:
                if explicit_port:
                    link, port = connect_explicit(explicit_port)
                else:
                    link, port = connect_auto()
            except OldFirmwareError as exc:
                if sys.stderr:
                    sys.stderr.write(f"[错误] {exc}\n")
                    sys.stderr.write("        请用 Arduino IDE 烧录 v4.0.0 及以上固件（firmware/ESP32-S3-MacroPad/，v5.1.0 需先安装 LovyanGFX 库）。\n")
                    sys.stderr.flush()
                _file_log(f"[错误] {exc}")
                return 2
            except NoDeviceError as exc:
                warn(f"等待设备: {exc}")
                if args.once:
                    return 1
                if explicit_port:
                    warn(f"请确认设备已插好、串口未被配置工具/串口监视器占用；{retry_delay:.0f}s 后重试（Ctrl+C 退出）")
                else:
                    warn(f"自动探测将在 {retry_delay:.0f}s 后重试（Ctrl+C 退出；可用 --list-ports 查看串口）")
                time.sleep(retry_delay)
                continue

            log(_firmware_banner(link, port))
            try:
                refresh_device_ip_from_link(link, min_interval=0.0)
            except Exception:
                pass

            try:
                if args.once:
                    agent.run_once(link)
                else:
                    agent.run_forever(link)
                return 0
            except (DeviceError, serial.SerialException, OSError) as exc:
                warn(f"通信中断: {exc}")
                graceful_stop(link, agent)
                link = None
                if args.once:
                    return 1
                warn(f"{retry_delay:.0f}s 后尝试重新连接（Ctrl+C 退出）")
                time.sleep(retry_delay)
                continue
    except KeyboardInterrupt:
        if sys.stdout:
            try:
                sys.stdout.write("\n")
            except Exception:
                pass
        log("已停止")
        return 0
    finally:
        try:
            graceful_stop(link, agent)
        except BaseException:
            try:
                if link is not None:
                    link.close()
            except Exception:
                pass


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except KeyboardInterrupt:
        sys.exit(0)
    except Exception:
        # pythonw（开机自启隐藏运行）没有控制台，未捕获异常会静默丢失；至少写进 --log-file
        tb = traceback.format_exc()
        if sys.stderr:
            try:
                sys.stderr.write(tb)
            except Exception:
                pass
        _file_log(time.strftime("[%H:%M:%S] ") + "未捕获异常，进程退出:\n" + tb)
        sys.exit(1)
