#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32-S3 MacroPad v5.13.0 终端伴侣脚本（pc-term.py）

作用：
  把电脑键盘输入的命令交给本机 PowerShell 执行，并把「命令行回显 + 命令输出 + 错误输出 + 退出码」
  逐行推送到 MacroPad 的第 10 页「终端」（8 行 × 26 列，深色终端界面，按类型着色）：
    - 交互式命令行（默认）：本地提示符 PS <当前目录>> ，支持 Tab 补全 / 上下键历史 / 左右编辑 / cd / exit；
      命令输出实时流式推送到设备屏幕（stdout 正常色、stderr 红色、非零退出码提示红色）；
    - 电脑端也同步显示完整输出（不受 26 列折行限制），设备屏幕按 26 列自动折行（中文全角占 2 列）；
    - 仅使用 Python 标准库（urllib / subprocess / msvcrt / ...），无需 pyserial，也不占用 USB 串口 COM8：
      通过设备内置 HTTP 服务（assistantWeb 端口 80）的 GET /term 接口推送，WiFi 连上即可用。

设备端接口（固件 v5.12.0+，protocol 17，INFO? caps 含 terminal）：
  GET /term?text=...&kind=0..5|cmd|err|sys|ok|warn|text&focus=1|0   追加一行 / 多行（%0A 分隔，最多 24 行/请求）
  GET /term?action=clear   清空终端缓冲；GET /term?action=bottom 回到最新；GET /term?action=state 查询状态
  （串口等价命令：TERM add <kind> <text> / TERM clear / TERM scroll ±N / TERM bottom / TERM?）
  设备端屏幕操作：编码器旋转 = 上下滚动历史；单击编码器 = 回到最新；长按 = 快捷菜单；双击 = 切页。

常用示例：
  python pc-term.py                          # 交互式终端（自动读取 device_ip.txt 里的设备 IP）
  python pc-term.py --ip 192.168.1.247       # 指定设备 IP（或环境变量 MACROPAD_IP）
  python pc-term.py run "dir /b"            # 执行一条命令并把输出流式推到设备屏幕
  python pc-term.py run ipconfig /all
  python pc-term.py send "Hello MacroPad"   # 直接发一行文本到设备终端页
  python pc-term.py send --kind warn "电量低"
  python pc-term.py clear                    # 清空设备终端
  python pc-term.py status                   # 查看设备终端状态（连接 / 行数 / 滚动 / 页面）
  python pc-term.py --version
"""

from __future__ import annotations

import argparse
import base64
import codecs
import ctypes
import glob
import json
import os
import queue
import re
import shutil
import subprocess
import sys
import threading
import time
import unicodedata
import urllib.error
import urllib.parse
import urllib.request
import xml.sax.saxutils

TERM_VERSION = "5.13.0"
DEFAULT_IP = "192.168.1.247"
DEFAULT_PORT = 80
DEFAULT_COLS = 26
HTTP_TIMEOUT = 2.0
DEVICE_ROWS = 8
DEVICE_BUFFER = 64
MAX_REQUEST_BYTES = 1400
MAX_BATCH_LINES = 12

KIND_ALIASES = {
    "text": 0, "out": 0, "output": 0, "normal": 0, "0": 0,
    "cmd": 1, "command": 1, "1": 1,
    "err": 2, "error": 2, "stderr": 2, "2": 2,
    "sys": 3, "system": 3, "3": 3,
    "ok": 4, "success": 4, "4": 4,
    "warn": 5, "warning": 5, "5": 5,
}

# ================= 本地控制台（UTF-8 / ANSI 颜色 / 终端 VT 模式） =================

COLOR = False


def enable_vt():
    if os.name != "nt":
        return
    try:
        k32 = ctypes.windll.kernel32
        handle = k32.GetStdHandle(-11)  # STD_OUTPUT_HANDLE
        mode = ctypes.c_ulong(0)
        if k32.GetConsoleMode(handle, ctypes.byref(mode)):
            k32.SetConsoleMode(handle, mode.value | 0x0004)  # ENABLE_VIRTUAL_TERMINAL_PROCESSING
    except Exception:
        pass


def c(text, code):
    if not COLOR or not code:
        return text
    return "\x1b[" + code + "m" + text + "\x1b[0m"


C_CMD = "96"      # 亮青
C_ERR = "91"      # 亮红
C_SYS = "90"      # 灰
C_OK = "92"       # 亮绿
C_WARN = "93"     # 亮黄
C_PROMPT = "92"   # 提示符绿


def pout(text=""):
    try:
        sys.stdout.write(text + "\n")
        sys.stdout.flush()
    except Exception:
        pass


def local_emit(kind, text):
    """本地控制台输出：设备类型 -> 本地配色（只影响显示）。"""
    if kind == 1:
        pout(c(text, C_CMD))
    elif kind == 2:
        pout(c(text, C_ERR))
    elif kind == 3:
        pout(c(text, C_SYS))
    elif kind == 4:
        pout(c(text, C_OK))
    elif kind == 5:
        pout(c(text, C_WARN))
    else:
        pout(text)


# ================= 设备 IP 解析（与 pc-agent 共用 device_ip.txt） =================

def valid_ipv4(s):
    parts = (s or "").strip().split(".")
    if len(parts) != 4:
        return False
    try:
        return all(0 <= int(p) <= 255 for p in parts)
    except ValueError:
        return False


def runtime_dir():
    base = os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")
    return os.path.join(base, "ESP32-S3-MacroPad")


def load_cached_ip():
    try:
        p = os.path.join(runtime_dir(), "device_ip.txt")
        if os.path.isfile(p):
            ip = open(p, encoding="utf-8", errors="ignore").read().strip()
            if valid_ipv4(ip):
                return ip
    except Exception:
        pass
    return None


def resolve_ip(arg_ip):
    if arg_ip:
        return arg_ip.strip()
    env_ip = (os.environ.get("MACROPAD_IP") or "").strip()
    if env_ip:
        return env_ip
    cached = load_cached_ip()
    if cached:
        return cached
    return DEFAULT_IP


# ================= 文本处理：ANSI 剥离 / 宽字符宽度 / 26 列折行 =================

ANSI_RE = re.compile(
    r"\x1b(?:\[[0-?]*[ -/]*[@-~]"          # CSI ... 结尾
    r"|\][^\x07\x1b]*(?:\x07|\x1b\\)"        # OSC ... BEL / ST
    r"|[PX^_][^\x1b]*\x1b\\"                 # DCS / SOS / PM / APC
    r"|[@-Z\\-_])"                           # 2 字节 ESC 序列
)


def strip_ansi(s):
    return ANSI_RE.sub("", s or "")


def char_width(ch):
    if unicodedata.combining(ch):
        return 0
    if unicodedata.east_asian_width(ch) in ("W", "F"):
        return 2
    return 1


def dwidth(s):
    return sum(char_width(ch) for ch in s)


def sanitize_line(s):
    """去掉 ANSI / 控制字符，Tab 展开为 4 列空格（按显示列对齐），去掉行尾空白。"""
    s = strip_ansi(s)
    out = []
    col = 0
    for ch in s:
        if ch == "\t":
            n = 4 - (col % 4)
            out.append(" " * n)
            col += n
        elif ch in ("\r", "\n"):
            continue
        elif ord(ch) < 0x20 or ord(ch) == 0x7F:
            continue
        else:
            out.append(ch)
            col += char_width(ch)
    return "".join(out).rstrip()


def wrap_cols(text, cols=DEFAULT_COLS):
    """按显示列折行：ASCII 半角 1 列，中文 / 全角 2 列；空行保留为空行。"""
    text = sanitize_line(text)
    if not text:
        return [""]
    if cols < 4:
        cols = 4
    lines = []
    cur = []
    w = 0
    for ch in text:
        cw = char_width(ch)
        if cw == 0:
            if cur:
                cur.append(ch)
            continue
        if w + cw > cols:
            lines.append("".join(cur).rstrip())
            cur = []
            w = 0
            if ch == " ":
                continue
        cur.append(ch)
        w += cw
    if cur or not lines:
        lines.append("".join(cur).rstrip())
    return lines if lines else [""]


def wrap_block(text, cols=DEFAULT_COLS):
    """多行文本逐行折行，返回设备行列表。"""
    out = []
    for raw in (text or "").replace("\r\n", "\n").replace("\r", "\n").split("\n"):
        out.extend(wrap_cols(raw, cols))
    return out


# ================= 设备 HTTP 终端客户端（后台发送线程 + 批量合并） =================

_STOP = object()


class DeviceError(Exception):
    pass


class Device:
    def __init__(self, ip, port=DEFAULT_PORT, cols=DEFAULT_COLS, focus=True, verbose=True, timeout=HTTP_TIMEOUT):
        self.ip = ip
        self.port = port
        self.cols = cols
        self.focus = bool(focus)
        self.verbose = verbose
        self.timeout = timeout
        self.base = "http://%s:%d" % (ip, port)
        self._q = queue.Queue()
        self._closed = False
        self._warned_at = 0.0
        self._failing = False
        self._worker = threading.Thread(target=self._worker, name="pc-term-sender", daemon=True)
        self._worker.start()

    # ---- 底层 HTTP ----
    def _get_json(self, path, params=None):
        url = self.base + path
        if params:
            qs = urllib.parse.urlencode(params, quote_via=urllib.parse.quote, safe="", encoding="utf-8")
            url += "?" + qs
        req = urllib.request.Request(url, headers={"User-Agent": "ESP32-S3-MacroPad-pc-term/" + TERM_VERSION})
        try:
            with urllib.request.urlopen(req, timeout=self.timeout) as resp:
                body = resp.read().decode("utf-8", "replace")
        except urllib.error.HTTPError as e:
            body = e.read().decode("utf-8", "replace") if hasattr(e, "read") else ""
            raise DeviceError("HTTP %s %s" % (e.code, body.strip()[:120]))
        except Exception as e:
            raise DeviceError(str(e))
        try:
            return json.loads(body)
        except Exception:
            raise DeviceError("bad json: " + body[:120])

    def _post_term(self, params):
        params = dict(params)
        if "focus" not in params and not self.focus:
            params["focus"] = "0"
        return self._get_json("/term", params)

    def _warn(self, msg):
        if not self.verbose:
            return
        now = time.time()
        if now - self._warned_at >= 3.0:
            self._warned_at = now
            pout(c("[pc-term] " + msg, C_WARN))

    # ---- 发送线程 ----
    def _send_group(self, kind, lines):
        joined = "\n".join(lines)
        try:
            r = self._post_term({"text": joined, "kind": str(int(kind))})
            if not r.get("ok"):
                raise DeviceError(str(r.get("error") or r))
            if self._failing:
                self._failing = False
                pout(c("[pc-term] 设备已恢复连接 %s" % self.base, C_OK))
            return True
        except Exception as e:
            self._failing = True
            self._warn("无法连接设备 %s/term：%s（输出仅在本地显示）" % (self.base, e))
            return False

    def _flush_pending(self, pending):
        if not pending:
            return
        group_kind = None
        group = []
        group_bytes = 0
        for kind, text in pending:
            b = len(text.encode("utf-8")) + 1
            if group and (kind != group_kind or len(group) >= MAX_BATCH_LINES or group_bytes + b > MAX_REQUEST_BYTES):
                self._send_group(group_kind, group)
                group = []
                group_bytes = 0
            group_kind = kind
            group.append(text)
            group_bytes += b
        if group:
            self._send_group(group_kind, group)

    def _worker(self):
        pending = []
        while True:
            item = self._q.get()
            if item is _STOP:
                self._flush_pending(pending)
                return
            if item[0] == "__flush__":
                self._flush_pending(pending)
                pending = []
                item[2].set()
                continue
            pending.append(item)
            flush_ev = None
            while len(pending) < MAX_BATCH_LINES:
                try:
                    nxt = self._q.get_nowait()
                except queue.Empty:
                    break
                if nxt is _STOP:
                    self._flush_pending(pending)
                    return
                if nxt[0] == "__flush__":
                    flush_ev = nxt
                    break
                pending.append(nxt)
            self._flush_pending(pending)
            pending = []
            if flush_ev is not None:
                flush_ev[2].set()

    # ---- 对外接口 ----
    def send_line(self, kind, text):
        if self._closed:
            return
        self._q.put((int(kind), text))

    def send_block(self, kind, text):
        for line in wrap_block(text, self.cols):
            self.send_line(kind, line)

    def flush(self, timeout=5.0):
        if self._closed:
            return
        ev = threading.Event()
        self._q.put(("__flush__", None, ev))
        ev.wait(timeout)

    def close(self):
        if self._closed:
            return
        self.flush()
        self._closed = True
        self._q.put(_STOP)
        self._worker.join(timeout=2.0)

    def status(self):
        return self._get_json("/term", {"action": "state"})

    def info(self):
        return self._get_json("/api/status")

    def clear(self):
        self.flush()
        return self._post_term({"action": "clear"})

    def scroll_bottom(self):
        self.flush()
        return self._post_term({"action": "bottom"})


# ================= PowerShell 命令执行（流式读取 stdout / stderr） =================

def powershell_exe():
    return shutil.which("powershell.exe") or shutil.which("powershell") or "powershell.exe"


def decode_bytes(b):
    try:
        return b.decode("utf-8")
    except UnicodeDecodeError:
        try:
            return b.decode("gbk", "replace")
        except Exception:
            return b.decode("utf-8", "replace")


def build_powershell_script(cmd):
    return (
        "$ErrorActionPreference = 'Continue'\n"
        "$ProgressPreference = 'SilentlyContinue'\n"
        "try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}\n"
        "try { $OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}\n"
        "$global:LASTEXITCODE = 0\n"
        + cmd + "\n"
        "$__macroPadOk = $?\n"
        "if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }\n"
        "if (-not $__macroPadOk) { exit 1 }\n"
        "exit 0\n"
    )


def decode_line_bytes(b):
    """逐行解码：PowerShell 自身输出 UTF-8，部分原生程序输出 GBK（代码页 936），依次尝试。"""
    for enc in ("utf-8", "gbk"):
        try:
            return b.decode(enc)
        except UnicodeDecodeError:
            pass
    return b.decode("utf-8", "replace")


def _reader_thread(stream, kind, q):
    """读取二进制流：按字节切行（\\r\\n / \\n / \\r），每行独立解码后推入队列。"""
    buf = b""
    eof = False
    try:
        fd = stream.fileno()
    except Exception:
        fd = None

    def emit(bline):
        q.put((kind, decode_line_bytes(bline)))

    try:
        while True:
            try:
                chunk = os.read(fd, 4096) if fd is not None else stream.read(4096)
            except Exception:
                chunk = b""
            if not chunk:
                eof = True
            buf += chunk
            while True:
                m = re.search(rb"\r\n|\n|\r", buf)
                if not m:
                    break
                # 末尾单独 '\r' 可能只是下一块 '\n' 的前半，等下一块再判定
                if not eof and m.group(0) == b"\r" and m.end() == len(buf):
                    break
                emit(buf[:m.start()])
                buf = buf[m.end():]
            if eof:
                break
        if buf:
            emit(buf)
    finally:
        q.put((kind, None))


_CLIXML_S = re.compile(r'<S S="Error">(.*?)</S>', re.DOTALL)
_CLIXML_ESC = re.compile(r"_x([0-9A-Fa-f]{4})_")


def decode_clixml_text(raw):
    """还原 PowerShell 重定向错误流里的 CLIXML 节点文本（_xHHHH_ 转义 + XML 实体）。"""
    txt = xml.sax.saxutils.unescape(raw)
    txt = _CLIXML_ESC.sub(lambda m: chr(int(m.group(1), 16)), txt)
    return txt


def expand_powershell_err_line(line):
    """把 stderr 的一行转换为若干普通文本行：解包 #< CLIXML 错误记录；普通 stderr 原样返回。"""
    s = line.strip()
    if not s:
        return [line]
    if s == "#< CLIXML":
        return []
    if s.startswith("<Objs"):
        out = []
        for m in _CLIXML_S.finditer(line):
            txt = decode_clixml_text(m.group(1))
            for sub in txt.replace("\r\n", "\n").replace("\r", "\n").split("\n"):
                sub = sub.rstrip()
                if sub:
                    out.append(sub)
        return out
    return [line]


def run_shell_stream(cmd, cwd, on_line):
    """在 cwd 执行 cmd（Windows 用 PowerShell UTF-8），逐行回调 on_line(kind, text)，返回退出码。
    kind 为 'err'（stderr）或 'out'（stdout）。"""
    q = queue.Queue()
    if os.name == "nt":
        ps = powershell_exe()
        enc = base64.b64encode(build_powershell_script(cmd).encode("utf-16-le")).decode("ascii")
        args = [ps, "-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-EncodedCommand", enc]
        kwargs = {}
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        if flags:
            kwargs["creationflags"] = flags
        try:
            proc = subprocess.Popen(args, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                    stderr=subprocess.PIPE, bufsize=0, **kwargs)
        except Exception as e:
            on_line("err", "无法启动 PowerShell：%s" % e)
            return 1
    else:
        shell = os.environ.get("SHELL") or "/bin/sh"
        try:
            proc = subprocess.Popen([shell, "-c", cmd], cwd=cwd, stdin=subprocess.DEVNULL,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0)
        except Exception as e:
            on_line("err", "无法启动 shell：%s" % e)
            return 1
    threads = [
        threading.Thread(target=_reader_thread, args=(proc.stdout, "out", q), daemon=True),
        threading.Thread(target=_reader_thread, args=(proc.stderr, "err", q), daemon=True),
    ]
    for t in threads:
        t.start()
    active = 2
    try:
        while active > 0:
            kind, line = q.get()
            if line is None:
                active -= 1
                continue
            if kind == "err":
                for sub in expand_powershell_err_line(line):
                    try:
                        on_line("err", sub)
                    except Exception:
                        pass
            else:
                try:
                    on_line(kind, line)
                except Exception:
                    pass
    except KeyboardInterrupt:
        try:
            proc.terminate()
        except Exception:
            pass
        raise
    try:
        rc = proc.wait(timeout=5)
    except Exception:
        rc = 1
    for t in threads:
        t.join(timeout=1.0)
    return rc


# ================= 交互式行编辑（Windows 原生 Tab 补全 / 历史 / 方向键编辑） =================

try:
    import msvcrt  # type: ignore
except Exception:  # 非 Windows
    msvcrt = None

COMMON_CMDS = [
    "cd", "cls", "clear", "copy", "del", "dir", "echo", "exit", "git", "help", "ipconfig", "ls", "mkdir",
    "more", "node", "notepad", "npm", "ping", "pip", "python", "python3", "quit", "rm", "rmdir", "sc",
    "ssh", "start", "taskkill", "tasklist", "tree", "type", "venv", "where", "winget", "curl", "code",
    "get-childitem", "get-content", "set-location", "get-process", "start-process", "stop-process",
    "get-service", "get-date", "get-command", "get-help", "select-string", "measure-object", "sort-object",
    "where-object", "foreach-object", "test-connection", "invoke-webrequest", "get-netipaddress", "nvidia-smi",
]

_cmd_cache = None


def _ps_names(args, timeout=8.0):
    try:
        kwargs = {}
        if os.name == "nt":
            flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
            if flags:
                kwargs["creationflags"] = flags
        p = subprocess.run([powershell_exe(), "-NoLogo", "-NoProfile", "-NonInteractive", "-Command", args],
                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=timeout, **kwargs)
        return decode_bytes(p.stdout or b"").splitlines()
    except Exception:
        return []


def load_command_names():
    """Tab 补全命令表：PATH 可执行文件 + 常见命令 + PowerShell Cmdlet/Alias（缓存 7 天）。"""
    global _cmd_cache
    if _cmd_cache is not None:
        return _cmd_cache
    cache_path = os.path.join(runtime_dir(), "pc-term-commands.txt")
    names = set()
    try:
        if os.path.isfile(cache_path) and time.time() - os.path.getmtime(cache_path) < 7 * 86400:
            for ln in open(cache_path, encoding="utf-8", errors="ignore"):
                ln = ln.strip()
                if ln:
                    names.add(ln)
    except Exception:
        names = set()
    if not names:
        names.update(COMMON_CMDS)
        pathext = [e.lower() for e in (os.environ.get("PATHEXT") or ".EXE;.CMD;.BAT;.COM;.PS1").split(";") if e]
        for d in (os.environ.get("PATH") or "").split(os.pathsep):
            if not d or not os.path.isdir(d):
                continue
            try:
                for ent in os.scandir(d):
                    if not ent.is_file():
                        continue
                    low = ent.name.lower()
                    for ext in pathext:
                        if low.endswith(ext):
                            names.add(ent.name[: -len(ext)])
                            break
            except Exception:
                continue
        if os.name == "nt":
            out = _ps_names("Get-Command -CommandType Cmdlet,Function,Alias,Application | ForEach-Object { $_.Name }")
            for ln in out:
                ln = ln.strip()
                if ln and not ln.startswith("-") and len(ln) <= 48:
                    names.add(ln)
        try:
            os.makedirs(runtime_dir(), exist_ok=True)
            with open(cache_path, "w", encoding="utf-8") as f:
                f.write("\n".join(sorted(names, key=str.lower)) + "\n")
        except Exception:
            pass
    _cmd_cache = sorted(names, key=str.lower)
    return _cmd_cache


def _is_command_position(text_before_cursor):
    return text_before_cursor.strip() == "" or text_before_cursor.rstrip().endswith("|")


def _quote_if_needed(s):
    if any(ch in s for ch in (" ", "\t", "(", ")", "&", "'", ";")):
        return '"' + s + '"'
    return s


def completer(text_before_cursor):
    """返回 (替换起点, 补全后的完整片段, 候选列表)；用于 Tab 补全。"""
    # 当前 token 起点（简单按空白 / 引号分割）
    i = len(text_before_cursor)
    in_quote = False
    while i > 0:
        ch = text_before_cursor[i - 1]
        if ch == '"':
            in_quote = not in_quote
        elif ch in " \t" and not in_quote:
            break
        i -= 1
    token_start = i
    token = text_before_cursor[token_start:]
    if _is_command_position(text_before_cursor[:token_start]):
        prefix = token.strip('"').lower()
        names = load_command_names()
        cands = [n for n in names if n.lower().startswith(prefix)] if prefix else names[:60]
        if not cands and prefix:
            # 文件名（相对路径可执行文件）
            cands = _path_candidates(token)
        return token_start, [c if " " not in c else '"' + c + '"' for c in cands], False
    cands = _path_candidates(token)
    return token_start, cands, True


def _path_candidates(token):
    q = token.startswith('"')
    raw = token[1:] if q else token
    # 统一分隔符；空 token 列出当前目录
    pat = raw + "*"
    found = []
    try:
        matches = glob.glob(pat)
    except Exception:
        matches = []
    if not matches and raw:
        # 允许用 / 分隔
        try:
            matches = glob.glob(raw.replace("/", os.sep) + "*")
        except Exception:
            matches = []
    for m in matches[:200]:
        is_dir = os.path.isdir(m)
        base = os.path.basename(m.rstrip("/\\"))
        if base.startswith(".") and not os.path.basename(raw).startswith("."):
            continue
        # 保留用户输入的目录前缀风格
        idx = max(m.rfind("/"), m.rfind("\\"))
        dir_part = m[: idx + 1] if idx >= 0 else ""
        if raw.startswith("./") or raw.startswith(".\\"):
            if dir_part in ("./", ".\\"):
                dir_part = raw[:2]
        elif raw.startswith("/") and not os.path.isabs(raw):
            dir_part = dir_part.replace("\\", "/")
        name = dir_part + base + (os.sep if is_dir else "")
        if q or " " in name:
            name = '"' + name + '"'
        found.append(name)
    return found


def load_history():
    items = []
    try:
        p = os.path.join(runtime_dir(), "pc-term-history.txt")
        if os.path.isfile(p):
            for ln in open(p, encoding="utf-8", errors="ignore"):
                ln = ln.rstrip("\r\n")
                if ln:
                    items.append(ln)
    except Exception:
        pass
    return items[-300:]


def save_history(items):
    try:
        os.makedirs(runtime_dir(), exist_ok=True)
        p = os.path.join(runtime_dir(), "pc-term-history.txt")
        with open(p, "w", encoding="utf-8") as f:
            f.write("\n".join(items[-300:]) + "\n")
    except Exception:
        pass


class LineReader:
    def __init__(self, history):
        self.history = history

    def _redraw(self, prompt, buf, pos, old_w):
        s = "".join(buf)
        w = dwidth(s)
        pad = max(0, old_w - w)
        tail = dwidth(s[pos:])
        out = "\r" + prompt + s + (" " * pad)
        if pad + tail > 0:
            out += "\b" * (pad + tail)
        sys.stdout.write(out)
        sys.stdout.flush()
        return w

    def read(self, prompt):
        if not (os.name == "nt" and msvcrt is not None and sys.stdin.isatty() and sys.stdout.isatty()):
            sys.stdout.write(prompt)
            sys.stdout.flush()
            line = sys.stdin.readline()
            if line == "":
                raise EOFError()
            return line.rstrip("\r\n")
        buf = []
        pos = 0
        hist_idx = len(self.history)
        saved = ""
        sys.stdout.write(prompt)
        sys.stdout.flush()
        cur_w = 0
        while True:
            ch = msvcrt.getwch()
            if ch in ("\r", "\n"):
                sys.stdout.write("\n")
                sys.stdout.flush()
                return "".join(buf)
            if ch == "\x03":  # Ctrl+C
                sys.stdout.write("^C\n")
                sys.stdout.flush()
                raise KeyboardInterrupt()
            if ch == "\x04" and not buf:  # Ctrl+D / Ctrl+Z? 作为 EOF
                sys.stdout.write("\n")
                sys.stdout.flush()
                raise EOFError()
            if ch == "\x08":  # 退格
                if pos > 0:
                    del buf[pos - 1]
                    pos -= 1
                    cur_w = self._redraw(prompt, buf, pos, cur_w)
                continue
            if ch == "\t":
                before = "".join(buf[:pos])
                try:
                    token_start, cands, is_path = completer(before)
                except Exception:
                    cands, token_start = [], pos
                if cands:
                    # 大小写不敏感公共前缀
                    import os.path as _op
                    common = _op.commonprefix([cand.lower() for c in cands])
                    if len(cands) == 1:
                        common = cands[0]
                    else:
                        # 用原始大小写构造公共前缀
                        common = cands[0][: len(common)]
                    if len(cands) == 1 and not is_path:
                        common = common
                        if not common.endswith((" ", os.sep)):
                            common += " "
                    buf[pos:] = list(common) + buf[pos:]
                    pos = token_start + len(common)
                    cur_w = self._redraw(prompt, buf, pos, cur_w)
                    if len(cands) > 1:
                        sys.stdout.write("\n")
                        cols = 4
                        width = max(dwidth(x) for x in cands) + 2
                        per_row = max(1, 78 // max(1, width))
                        for k, cand in enumerate(cands[:60]):
                            sys.stdout.write(cand + (" " * max(1, width - dwidth(cand))))
                            if (k + 1) % per_row == 0:
                                sys.stdout.write("\n")
                        if len(cands) % per_row != 0:
                            sys.stdout.write("\n")
                        sys.stdout.write(prompt + "".join(buf))
                        tail = dwidth("".join(buf[pos:]))
                        if tail:
                            sys.stdout.write("\b" * tail)
                        sys.stdout.flush()
                        cur_w = dwidth("".join(buf))
                continue
            if ch in ("\x00", "\xe0"):  # 方向键 / 功能键前缀
                code = msvcrt.getwch()
                if code == "H":  # Up
                    if self.history and hist_idx > 0:
                        if hist_idx == len(self.history):
                            saved = "".join(buf)
                        hist_idx -= 1
                        buf = list(self.history[hist_idx])
                        pos = len(buf)
                        cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "P":  # Down
                    if hist_idx < len(self.history):
                        hist_idx += 1
                        if hist_idx == len(self.history):
                            buf = list(saved)
                        else:
                            buf = list(self.history[hist_idx])
                        pos = len(buf)
                        cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "K":  # Left
                    if pos > 0:
                        pos -= 1
                        cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "M":  # Right
                    if pos < len(buf):
                        pos += 1
                        cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "G":  # Home
                    pos = 0
                    cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "O":  # End
                    pos = len(buf)
                    cur_w = self._redraw(prompt, buf, pos, cur_w)
                elif code == "S":  # Delete
                    if pos < len(buf):
                        del buf[pos]
                        cur_w = self._redraw(prompt, buf, pos, cur_w)
                continue
            if ch == "\x1b":
                # 丢弃 ESC 开头的未知序列（如 Alt 键组合）
                continue
            if ord(ch) < 0x20:
                continue
            buf.insert(pos, ch)
            pos += 1
            # 追加到中间时重画；追加到末尾直接回显（兼容宽字符）
            if pos == len(buf):
                sys.stdout.write(ch)
                sys.stdout.flush()
                cur_w += char_width(ch)
            else:
                cur_w = self._redraw(prompt, buf, pos, cur_w)


# ================= 终端会话（REPL / run / send） =================

HELP_TEXT = """可用命令（本地输入，回车后交给 PowerShell 执行，输出实时推送到设备屏幕）：
  :help / :?            显示本帮助
  :status / :device     显示设备终端状态（连接 / 行数 / 滚动 / 页面）
  :clear                清空设备终端缓冲
  :send <文本>          直接发送一行文本到设备终端页（不执行）
  :ip                   显示当前设备地址
  cls / clear           清屏（本地 + 设备）
  cd [目录]             切换当前目录（无参数显示当前目录）
  exit / quit           退出（也可按 Ctrl+C / Ctrl+D）
  ↑ / ↓                 历史命令；Tab 补全命令 / 文件路径；← / → / Home / End / Delete 编辑
说明：设备屏幕每行 26 列（中文占 2 列）自动折行，最多显示 8 行，保留 64 行历史；
      编码器旋转可上下翻历史，单击编码器回到最新；长按 = 快捷菜单；双击 = 切换页面。
"""


def prompt_str(cwd):
    return c("PS " + cwd + "> ", C_PROMPT)


def send_cmd_echo(dev, cmd, cols):
    lines = wrap_cols("> " + cmd, cols)
    for i, ln in enumerate(lines):
        dev.send_line(1, ln)


def do_cd(dev, arg, cols):
    target = arg.strip()
    # 去掉包裹引号
    if len(target) >= 2 and target[0] == target[-1] and target[0] in ('"', "'"):
        target = target[1:-1]
    if not target:
        pout(c(os.getcwd(), C_CMD))
        dev.send_line(0, wrap_cols(os.getcwd(), cols)[0])
        return
    target = os.path.expandvars(os.path.expanduser(target))
    try:
        os.chdir(target)
        pout(c(os.getcwd(), C_OK))
        send_cmd_echo(dev, "cd " + arg, cols)
        for ln in wrap_cols(os.getcwd(), cols):
            dev.send_line(0, ln)
    except Exception as e:
        msg = "cd: " + str(e)
        pout(c(msg, C_ERR))
        dev.send_block(2, msg)


def run_command(dev, cmd, cols, echo_local=True, echo_device=True):
    """执行一条命令（PowerShell），把回显与输出推送到设备，返回退出码。"""
    cmd = cmd.strip()
    if not cmd:
        return 0
    if echo_device:
        send_cmd_echo(dev, cmd, cols)
    if echo_local:
        pout(c("> " + cmd, C_CMD))

    def on_line(kind, raw):
        text = sanitize_line(raw)
        if kind == "err":
            pout(c(text, C_ERR))
            for wl in wrap_cols(text, cols):
                dev.send_line(2, wl)
        else:
            pout(text)
            for wl in wrap_cols(text, cols):
                dev.send_line(0, wl)

    rc = run_shell_stream(cmd, os.getcwd(), on_line)
    if rc != 0:
        msg = "[退出码 %d]" % rc
        pout(c(msg, C_ERR if rc != 0 else C_SYS))
        for wl in wrap_cols(msg, cols):
            dev.send_line(2, wl)
    return rc


def cmd_status(dev):
    try:
        st = dev.status()
    except Exception as e:
        pout(c("无法连接设备 %s：%s" % (dev.base, e), C_ERR))
        return False
    pout(c("设备终端 %s" % dev.base, C_OK))
    pout("  页面: %s (%s)   行数: %s/%s   可见: %s 行 × %s 列" % (
        st.get("pageName"), st.get("page"), st.get("count"), st.get("cap"), st.get("visible"), st.get("cols")))
    pout("  滚动: %s 行   状态序号: %s   累计行数: %s" % (st.get("scroll"), st.get("seq"), st.get("total")))
    try:
        info = dev.info()
        proto = info.get("protocol")
        pout("  固件: v%s%s   IP: %s" % (info.get("fw"), (" (protocol %s)" % proto) if proto is not None else "", info.get("ip")))
    except Exception:
        pass
    return True


def repl(dev, cols):
    hist = load_history()
    reader = LineReader(hist)
    pout(c("ESP32-S3 MacroPad 终端  pc-term v%s" % TERM_VERSION, C_OK))
    pout(c("设备: %s   （/term 接口，屏幕 8 行 × %d 列）" % (dev.base, cols), C_SYS))
    connected = False
    try:
        st = dev.status()
        connected = True
        fw = ""
        try:
            fw = " 固件 v" + str(dev.info().get("fw"))
        except Exception:
            pass
        pout(c("已连接设备%s，设备页面: %s" % (fw, st.get("pageName")), C_OK))
    except Exception as e:
        pout(c("警告: 暂时无法连接设备 %s：%s（命令仍在本地执行，连接恢复后继续推送）" % (dev.base, e), C_WARN))
    dev.send_block(3, "-- pc-term v%s 已连接 --" % TERM_VERSION)
    pout(c("输入命令回车执行；:help 查看帮助；exit 退出。", C_SYS))
    while True:
        try:
            line = reader.read(prompt_str(os.getcwd()))
        except KeyboardInterrupt:
            pout("")
            continue
        except EOFError:
            pout("")
            break
        line = line.strip()
        if not line:
            continue
        low = line.lower()
        if low in ("exit", "quit", ":q", ":exit", ":quit"):
            break
        if low in (":help", ":?", "?"):
            for ln in HELP_TEXT.rstrip("\n").split("\n"):
                pout(ln)
            continue
        if low in (":status", ":device"):
            cmd_status(dev)
            continue
        if low == ":ip":
            pout(dev.base)
            continue
        if low == ":clear":
            try:
                dev.clear()
                pout(c("设备终端已清空", C_OK))
            except Exception as e:
                pout(c("清空失败：%s" % e, C_ERR))
            continue
        if low.startswith(":send ") or low == ":send":
            text = line[5:].strip() if len(line) > 5 else ""
            if not text:
                continue
            dev.send_block(0, text)
            pout(c("已发送: " + text, C_SYS))
            continue
        if low in ("cls", "clear"):
            try:
                if os.name == "nt":
                    os.system("cls")
                else:
                    sys.stdout.write("\x1b[2J\x1b[H")
            except Exception:
                pass
            try:
                dev.clear()
            except Exception:
                pass
            continue
        if low == "cd" or low.startswith("cd ") or low.startswith("cd\t"):
            arg = line[2:].strip()
            do_cd(dev, arg, cols)
            hist.append(line)
            continue
        hist.append(line)
        try:
            run_command(dev, line, cols, echo_local=False, echo_device=True)
        except KeyboardInterrupt:
            pout(c("\n[已中断]", C_WARN))
            dev.send_block(5, "[已中断]")
        except Exception as e:
            pout(c("执行出错：%s" % e, C_ERR))
            dev.send_block(2, "执行出错：%s" % e)
    dev.send_block(3, "-- pc-term 会话结束 --")
    dev.flush()
    save_history(hist)
    pout(c("再见。", C_SYS))


# ================= 命令行入口 =================

def build_parser():
    p = argparse.ArgumentParser(
        prog="pc-term.py",
        description="ESP32-S3 MacroPad 终端伴侣：PC 键盘输入命令，设备屏幕实时显示命令行与输出（v%s）" % TERM_VERSION,
        epilog="不指定子命令时进入交互式命令行；也可用 run / send / clear / status 非交互调用。",
    )
    p.add_argument("--ip", help="设备 IP（默认读取 device_ip.txt / MACROPAD_IP / %s）" % DEFAULT_IP)
    p.add_argument("--port", type=int, default=DEFAULT_PORT, help="设备 HTTP 端口（默认 80）")
    p.add_argument("--cols", type=int, default=DEFAULT_COLS, help="设备每行列数（默认 26）")
    p.add_argument("--no-focus", action="store_true", help="输出时不自动切换到设备终端页")
    p.add_argument("--no-color", action="store_true", help="本地输出不使用 ANSI 颜色")
    p.add_argument("--version", action="version", version="pc-term.py " + TERM_VERSION)
    sub = p.add_subparsers(dest="command")

    pr = sub.add_parser("repl", help="交互式命令行（默认）")
    pr.set_defaults(func=None)

    prun = sub.add_parser("run", help="执行一条命令并把输出流式推到设备屏幕")
    prun.add_argument("cmd", nargs="+", help="要执行的 PowerShell 命令（多个参数会以空格拼接，含空格请加引号）")

    psend = sub.add_parser("send", help="直接发送文本行到设备终端页（不执行）")
    psend.add_argument("--kind", default="text", help="行类型: text|cmd|err|sys|ok|warn 或 0..5（默认 text）")
    psend.add_argument("text", nargs="*", help="要发送的文本（省略则从标准输入读取）")

    sub.add_parser("clear", help="清空设备终端缓冲")
    sub.add_parser("status", help="显示设备终端状态")
    return p


def make_device(args, verbose=True, focus=None):
    ip = resolve_ip(args.ip)
    cols = max(8, min(DEFAULT_COLS, int(args.cols or DEFAULT_COLS)))
    if focus is None:
        focus = not bool(args.no_focus)
    return Device(ip, port=int(args.port), cols=cols, focus=focus, verbose=verbose), cols


def main(argv=None):
    global COLOR
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    args = build_parser().parse_args(argv)
    use_color = (not args.no_color) and sys.stdout.isatty()
    COLOR = use_color
    if use_color:
        enable_vt()
    cmd = args.command or "repl"

    if cmd == "repl":
        dev, cols = make_device(args)
        try:
            repl(dev, cols)
        finally:
            dev.close()
        return 0

    if cmd == "run":
        dev, cols = make_device(args)
        try:
            line = " ".join(args.cmd)
            rc = run_command(dev, line, cols, echo_local=True, echo_device=True)
            dev.flush()
        finally:
            dev.close()
        return int(rc or 0)

    if cmd == "send":
        kind = KIND_ALIASES.get(str(args.kind).strip().lower())
        if kind is None:
            pout(c("未知类型: %s（可用 text|cmd|err|sys|ok|warn 或 0..5）" % args.kind, C_ERR))
            return 2
        text = " ".join(args.text) if args.text else ("" if sys.stdin.isatty() else sys.stdin.read())
        if not text:
            pout(c("没有要发送的文本", C_ERR))
            return 2
        dev, cols = make_device(args)
        ok = False
        try:
            dev.flush()
            for line in wrap_block(text, cols):
                r = dev._post_term({"text": line, "kind": str(kind)})
                if r.get("ok"):
                    ok = True
            pout("已发送 %d 行到 %s（current page=%s, count=%s）" % (
                len(wrap_block(text, cols)), dev.base, r.get("pageName") if text else "?", r.get("count") if text else "?"))
        except Exception as e:
            pout(c("发送失败: %s" % e, C_ERR))
        finally:
            dev.close()
        return 0 if ok else 1

    if cmd == "clear":
        dev, _ = make_device(args)
        try:
            r = dev.clear()
            pout("设备终端已清空（count=%s）" % r.get("count"))
            return 0
        except Exception as e:
            pout(c("清空失败: %s" % e, C_ERR))
            return 1
        finally:
            dev.close()

    if cmd == "status":
        dev, _ = make_device(args)
        try:
            ok = cmd_status(dev)
            return 0 if ok else 1
        finally:
            dev.close()

    return 2


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
