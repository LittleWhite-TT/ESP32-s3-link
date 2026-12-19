#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32-S3 MacroPad v5.2.0 电脑端伴侣程序（pc-agent.py）

作用：
  通过 USB 串口（固件自带的 CDC 配置口，115200）向 MacroPad 的 ST7735S 屏幕推送：
    - 电脑状态：CPU / 内存 / GPU 占用、CPU / GPU 温度、网络速率、CPU 频率
    - 天气：Open-Meteo 免费接口（无需 API Key），按城市或经纬度查询；
            含风速与空气质量（欧洲 AQI + PM2.5，获取失败不影响天气主体）
    - 动画：把 GIF / 图片缩放到 160x128 后以 RGB565 二进制帧推流到「动画」页

设计：
  - 只发文本命令 PC / WEA / ANIMSTREAM，不占用 HID 键盘/手柄输出
  - 固件 v5.0.0 起设备端自带 WiFi + 在线天气/NTP（在配置工具网页或屏幕菜单里设置），
    不运行本程序也能显示在线天气 / 网络信息页；本程序仍可推送电脑状态、GIF 与电脑端天气
  - 同一时间只能有一个程序占用串口：常规模式运行本程序时请关闭配置工具网页、Arduino 串口监视器
  - v5.1.0 新增 --yield-port：每次推送后释放串口并休眠到下次推送，方便随时用配置工具改配置；
    配置工具占用串口期间本程序自动等待，配置工具断开后自动恢复推送（不能与 --gif 推流同时使用）
  - v5.1.0 新增 --log-file：把日志写入文件（配合 pythonw / 开机自启脚本隐藏运行时查看运行状态）
  - 设备固件要求 v4.0.0+（INFO? 含 display 能力位、protocol >= 3；v5.0.0 为 protocol 4，v5.1.0 为 protocol 5），旧固件会给出明确提示
  - 连接 v4.0.0 固件（无 aqi 能力位 / protocol < 4）时，WEA 命令自动只发 v4 认识的字段，
    省略 wind / aqi / pm25（v4 对未知字段返回 ERR:unknown field）

安装依赖：
  pip install pyserial psutil            # 必需
  pip install Pillow                     # 仅 --gif 需要

常用示例：
  python pc-agent.py                         # 自动探测串口，只推电脑状态
  python pc-agent.py --port COM5             # 指定串口（或设置环境变量 MACROPAD_PORT）
  python pc-agent.py --city Beijing          # 电脑状态 + 天气（建议英文/拼音城市名）
  python pc-agent.py --lat 39.90 --lon 116.40 --city-label Beijing
  python pc-agent.py --gif cat.gif --fps 10  # 电脑状态 + GIF 推流（每 3 秒刷新一次状态）
  python pc-agent.py --gif cat.gif --once    # 推一轮状态并完整推一遍 GIF 后退出
  python pc-agent.py --list-ports            # 列出本机串口

文本协议（详见 docs/usage.zh-CN.md 第 8 节）：
  PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..
  WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..]
  ANIMSTREAM  -> OK 后进入二进制推帧模式：
      [0xA5][0x5A][0x01] + 160*128*2 字节 RGB565 大端像素   = 一帧
      [0xA5][0x5A][0x00]                                   = 结束并回到文本模式，固件回 OK
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import textwrap
import time
import traceback
import unicodedata
import urllib.error
import urllib.parse
import urllib.request

AGENT_VERSION = "5.2.0"
BAUDRATE = 115200

# 推帧协议常量（必须与固件一致）
GIF_W = 160
GIF_H = 128
FRAME_BYTES = GIF_W * GIF_H * 2            # 40960
ANIM_SYNC_FRAME = b"\xA5\x5A\x01"
ANIM_END = b"\xA5\x5A\x00"
FPS_MAX = 15

# 设备主动上报的事件行（等待命令回复时要跳过）
EVENT_PREFIXES = ("BTN_ACTION", "SOUND:", "BRIGHTNESS:", "WHEEL:", "DISP:")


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
                if len(self.buf) > 4096 and b"\n" not in self.buf:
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
        resp = link.command("INFO?", timeout=1.5)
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
    """RGB888 字节流 -> RGB565 大端字节流（与固件 tft.setSwapBytes(true) 对应）。"""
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
    """读取 GIF / 图片，等比缩放并居中贴到黑色 160x128 画布，返回 RGB565 大端帧列表。"""
    try:
        from PIL import Image
    except ImportError:
        die_missing("Pillow", "Pillow", "        只有 --gif 需要 Pillow；不用 --gif 可以不装。")
    try:
        im = Image.open(path)
    except Exception as exc:
        raise GifError(f"打不开图片/GIF: {path} ({exc})")
    try:
        n_frames = int(getattr(im, "n_frames", 1))
    except Exception:
        n_frames = 1
    n_frames = max(1, n_frames)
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
# 推送会话
# ---------------------------------------------------------------------------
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
        self.frames_sent = 0
        self.logged_stream = False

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
        resp = link.command("ANIMSTREAM", timeout=3.0)
        if resp is None:
            raise DeviceTimeout("ANIMSTREAM 超时无回复")
        if resp != "OK":
            raise DeviceError(f"ANIMSTREAM -> {resp}")
        self.streaming = True
        if not self.logged_stream:
            self.logged_stream = True
            if len(self.frames) == 1:
                log("已切到动画页：静态图（单帧），每轮刷新一次")
            else:
                log(f"已切到动画页：GIF {len(self.frames)} 帧 @ {self.args.fps} fps 推流中")

    def leave_stream(self, link, timeout=3.0):
        if not self.streaming:
            return
        link.write(ANIM_END)
        try:
            resp = link.wait_response(timeout)
        finally:
            self.streaming = False
        if resp != "OK":
            raise DeviceError(f"结束动画推流失败: {resp or '超时'}")
        link.drain_input()

    def _send_frame(self, link, idx):
        link.write(self.packets[idx])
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
                delay = (i + 1) * self.frame_period - (time.monotonic() - start)
                if delay > 0:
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
            if (not args.no_stats) and now >= next_stats:
                self.send_stats(link)
                next_stats = time.monotonic() + self.stats_interval
                did = True
            if next_weather is not None and time.monotonic() >= next_weather:
                next_weather = self.send_weather(link, time.monotonic())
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
                next_frame = max(time.monotonic(), next_frame + self.frame_period)

            # 3) 结束推流 -> 回文本模式刷新状态 / 天气 -> 下一轮继续推流
            self.leave_stream(link)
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
            link.write(ANIM_END)
            resp = link.wait_response(1.5)
            agent.streaming = False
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
        prog="pc-agent.py",
        description="ESP32-S3 MacroPad v5.2.0 电脑端伴侣：通过 USB 串口向设备屏幕推送电脑状态 / 天气 / GIF 动画（v4.0.0+ 固件通用）。",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=textwrap.dedent("""\
            示例:
              python pc-agent.py                          # 自动探测串口，只推电脑状态
              python pc-agent.py --port COM5              # 指定串口
              python pc-agent.py --city Beijing           # 电脑状态 + 天气（建议英文/拼音城市名）
              python pc-agent.py --lat 39.90 --lon 116.40 --city-label Beijing
              python pc-agent.py --gif cat.gif --fps 12   # 电脑状态 + GIF 推流
              python pc-agent.py --gif cat.gif --once     # 推一轮就退出
              python pc-agent.py --yield-port             # 共享串口：每次推送后释放，配置工具可随时连接
              python pc-agent.py --yield-port --log-file "%LOCALAPPDATA%\\ESP32-S3-MacroPad\\pc-agent.log"
              python pc-agent.py --list-ports             # 列出本机 USB 串口

            环境变量:
              MACROPAD_PORT    等同于 --port（--port 优先）

            依赖:
              pip install pyserial psutil                 # 必需
              pip install Pillow                          # 只有 --gif 需要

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
    p.add_argument("--fps", type=int, default=10, help="GIF 推流帧率，1–15（默认 10）")
    p.add_argument("--once", action="store_true", help="只推一轮状态/天气并完整推一遍 GIF 后退出")
    p.add_argument("--no-stats", action="store_true", help="不推送电脑状态（只推天气 / GIF）")
    p.add_argument("--yield-port", action="store_true",
                   help="共享串口模式：每次推送后关闭串口并休眠到下次推送，方便配置工具随时连接（不能与 --gif 同时使用）")
    p.add_argument("--log-file", metavar="PATH", help="把运行日志追加写入文件（开机自启 / pythonw 隐藏运行时使用）")
    p.add_argument("--version", action="version", version=f"%(prog)s {AGENT_VERSION}")

    args = p.parse_args(argv)
    if args.list_ports:
        return args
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
        warn(f"--fps {args.fps} 超过建议上限，已限制为 {FPS_MAX}")
        args.fps = FPS_MAX
    args.interval = max(0.2, args.interval)
    args.telemetry_every = max(0.5, args.telemetry_every)
    args.weather_interval = max(30.0, args.weather_interval)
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
    first_logged = False
    last_port = None
    wait_logged_at = 0.0

    while True:
        # 1) 等到有数据到点（首次立即到期）
        while True:
            now = time.monotonic()
            dues = [t for t in (next_stats, next_weather) if t is not None]
            if not dues:
                time.sleep(0.5)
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
        except (DeviceError, serial.SerialException, OSError) as exc:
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
    env_port = (os.environ.get("MACROPAD_PORT") or "").strip()
    explicit_port = args.port or env_port or None
    retry_delay = 2.0
    if args.yield_port and not args.once:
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
