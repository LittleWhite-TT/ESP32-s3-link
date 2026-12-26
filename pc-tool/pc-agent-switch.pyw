#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ESP32-S3 MacroPad 电脑端伴侣（pc-agent.py）开关  v5.10.10

随时启动 / 暂停电脑端伴侣进程：
  - 图形界面（默认）：双击本文件（.pyw 无黑框），点开关即可启动 / 暂停 pc-agent.py，
    并可勾选「开机自动启动」、打开运行日志；
  - 命令行（排查 / 脚本）：
      python  pc-agent-switch.pyw --status
      python  pc-agent-switch.pyw --start | --pause | --toggle
      python  pc-agent-switch.pyw --enable-autostart | --disable-autostart

说明：本开关只负责启动 / 结束 pc-agent.py 进程，不修改任何配置；结束后设备仍可正常当作
HID 键盘 / 手柄使用，只是电脑状态、音乐律动、ETS2 / CS2 遥测、情景自动切换会暂停，
再次打开开关（或在开机自启情况下重新登录）即可恢复。DiRT Rally 2.0 由游戏直接发给设备，
不依赖 pc-agent。
"""
import json
import os
import subprocess
import sys
import time

APP_NAME = "ESP32-S3-MacroPad"
SWITCH_VERSION = "5.10.10"
VBS_NAME = "MacroPadPC-Agent.vbs"


def install_dir():
    base = os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")
    return os.path.join(base, APP_NAME)


def agent_script():
    """优先使用已安装的 pc-agent.py；未安装时回退到同目录的 pc-agent.py（直接运行仓库文件）。"""
    cand = os.path.join(install_dir(), "pc-agent.py")
    if os.path.isfile(cand):
        return cand
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pc-agent.py")
    return here if os.path.isfile(here) else cand


def log_path():
    return os.path.join(install_dir(), "pc-agent.log")


def startup_vbs_path():
    appdata = os.environ.get("APPDATA") or os.path.expanduser("~")
    return os.path.join(appdata, "Microsoft", "Windows", "Start Menu", "Programs",
                        "Startup", VBS_NAME)


def launch_info():
    """install-autostart.ps1 写入的启动配置（pythonw 路径与启动参数，例如 -Exclusive 模式）。"""
    cfg = os.path.join(install_dir(), "pc-agent-launch.json")
    if not os.path.isfile(cfg):
        return {}
    try:
        with open(cfg, encoding="utf-8-sig") as f:
            d = json.load(f)
        return d if isinstance(d, dict) else {}
    except Exception:
        return {}


def pythonw_exe():
    info = launch_info()
    cand = str(info.get("pythonw") or "")
    if cand and os.path.isfile(cand):
        return cand
    exe = sys.executable
    if os.path.basename(exe).lower() == "pythonw.exe":
        return exe
    w = os.path.join(os.path.dirname(exe), "pythonw.exe")
    return w if os.path.isfile(w) else exe


def agent_args(script):
    defaults = [script, "--yield-port", "--interval", "1", "--log-file", log_path()]
    raw = launch_info().get("args")
    if isinstance(raw, list) and raw:
        args = []
        for a in raw:
            a = str(a).strip()
            if len(a) >= 2 and a[0] == '"' and a[-1] == '"':
                a = a[1:-1]
            args.append(a)
        if args and os.path.basename(args[0]).lower() == "pc-agent.py":
            out = [script] + args[1:]
            if "--log-file" not in out:
                out += ["--log-file", log_path()]
            return out
    return defaults


def agent_pids():
    """返回正在运行的 pc-agent.py 进程 PID 列表（不把本开关算进去）。"""
    pids = []
    try:
        import psutil
    except Exception:
        return pids
    me = os.getpid()
    for p in psutil.process_iter(["pid", "name", "cmdline"]):
        try:
            name = (p.info.get("name") or "").lower()
            if name not in ("python.exe", "pythonw.exe"):
                continue
            cmd = p.info.get("cmdline") or []
            if not cmd:
                continue
            if p.info.get("pid") == me:
                continue
            if any(os.path.basename(str(a)).lower() == "pc-agent.py" for a in cmd):
                pids.append(int(p.info["pid"]))
        except Exception:
            continue
    return pids


def autostart_enabled():
    return os.path.isfile(startup_vbs_path())


def set_autostart(on):
    vbs = startup_vbs_path()
    if on:
        script = agent_script()
        if not os.path.isfile(script):
            return False, "未找到 pc-agent.py，请先用 install-autostart.ps1 安装"
        def _q(a):
            a = str(a)
            return '"%s"' % a if (not a or any(c in a for c in ' \t"')) else a

        args = " ".join(_q(a) for a in agent_args(script))
        run_line = '"%s" %s' % (pythonw_exe(), args)
        run_line_vbs = run_line.replace('"', '""')
        content = (
            "' ESP32-S3 MacroPad pc-agent.py 开机自启（由 MacroPad 助手开关生成）\r\n"
            "Set sh = CreateObject(\"WScript.Shell\")\r\n"
            "sh.Run \"%s\", 0, False\r\n" % run_line_vbs
        )
        try:
            os.makedirs(os.path.dirname(vbs), exist_ok=True)
            with open(vbs, "w", encoding="utf-16", newline="") as f:
                f.write(content)
        except Exception as exc:
            return False, "写入开机自启失败：%s" % exc
        return True, "已开启开机自动启动"
    try:
        if os.path.isfile(vbs):
            os.remove(vbs)
    except Exception as exc:
        return False, "关闭开机自启失败：%s" % exc
    return True, "已关闭开机自动启动（当前运行中的助手不受影响）"


def start_agent():
    pids = agent_pids()
    if pids:
        return True, "pc-agent 已在运行（PID %d）" % pids[0]
    script = agent_script()
    if not os.path.isfile(script):
        return False, "未找到 pc-agent.py，请先在 pc-tool 目录运行 install-autostart.ps1 安装"
    try:
        os.makedirs(install_dir(), exist_ok=True)
    except Exception:
        pass
    cmd = [pythonw_exe()] + agent_args(script)
    flags = 0
    if os.name == "nt":
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) | getattr(subprocess, "DETACHED_PROCESS", 0)
    try:
        proc = subprocess.Popen(cmd, cwd=os.path.dirname(script),
                                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL, creationflags=flags, close_fds=True)
    except Exception as exc:
        return False, "启动失败：%s" % exc
    # pythonw 启动后立即退出通常意味着缺依赖 / 语法错误，短暂等待以便把失败原因告诉用户
    deadline = time.time() + 2.5
    while time.time() < deadline:
        if proc.poll() is not None:
            return False, "启动失败（进程已退出，退出码 %s），请打开日志查看原因" % proc.returncode
        if agent_pids():
            return True, "已启动（PID %d）" % proc.pid
        time.sleep(0.15)
    return True, "已发送启动命令"


def stop_agent():
    try:
        import psutil
    except Exception as exc:
        return False, "缺少 psutil，无法结束进程：%s" % exc
    pids = agent_pids()
    if not pids:
        return True, "pc-agent 未在运行"
    for pid in pids:
        try:
            psutil.Process(pid).terminate()
        except Exception:
            pass
    deadline = time.time() + 3.0
    while time.time() < deadline:
        if not agent_pids():
            return True, "已暂停（结束 %d 个进程）" % len(pids)
        time.sleep(0.1)
    for pid in agent_pids():
        try:
            psutil.Process(pid).kill()
        except Exception:
            pass
    time.sleep(0.25)
    if agent_pids():
        return False, "有个别进程未能结束，请稍后重试"
    return True, "已暂停（结束 %d 个进程）" % len(pids)


def status_dict():
    pids = agent_pids()
    script = agent_script()
    return {
        "version": SWITCH_VERSION,
        "running": bool(pids),
        "pids": pids,
        "autostart": autostart_enabled(),
        "script": script,
        "scriptExists": os.path.isfile(script),
        "log": log_path(),
        "logExists": os.path.isfile(log_path()),
    }


def run_cli(argv):
    if "--status" in argv:
        print(json.dumps(status_dict(), ensure_ascii=False))
        return 0
    if "--start" in argv:
        ok, msg = start_agent()
    elif "--pause" in argv or "--stop" in argv:
        ok, msg = stop_agent()
    elif "--toggle" in argv:
        ok, msg = (stop_agent() if agent_pids() else start_agent())
    elif "--enable-autostart" in argv:
        ok, msg = set_autostart(True)
    elif "--disable-autostart" in argv:
        ok, msg = set_autostart(False)
    else:
        print(__doc__)
        return 0
    try:
        sys.stdout.write(msg + "\n")
    except Exception:
        pass
    return 0 if ok else 1


# ===================== 图形界面（tkinter，Python 自带，无需额外依赖） =====================
def run_gui():
    try:
        import tkinter as tk
        from tkinter import messagebox
    except Exception as exc:
        try:
            import ctypes
            ctypes.windll.user32.MessageBoxW(0, "缺少 tkinter：%s" % exc, "MacroPad 助手开关", 0x10)
        except Exception:
            pass
        return 1
    try:
        import psutil  # noqa: F401
    except Exception:
        try:
            root = tk.Tk()
            root.withdraw()
            messagebox.showerror("MacroPad 助手开关",
                                 "缺少 psutil，无法检测助手进程。\n请先执行：python -m pip install psutil pyserial")
            root.destroy()
        except Exception:
            pass
        return 1

    BG = "#0f1522"
    CARD = "#182237"
    FG = "#eef3ff"
    SUB = "#8ea2c4"
    GREEN = "#3ddc84"
    RED = "#ff6b6b"
    GRAY = "#7384a3"
    TRACK_OFF = "#3a4760"

    root = tk.Tk()
    root.title("MacroPad 助手开关")
    root.configure(bg=BG)
    root.resizable(False, False)
    w, h = 380, 258
    try:
        sw = root.winfo_screenwidth()
        sh = root.winfo_screenheight()
        root.geometry("%dx%d+%d+%d" % (w, h, max(0, (sw - w) // 2), max(0, (sh - h) // 3)))
    except Exception:
        root.geometry("%dx%d" % (w, h))

    state = {"running": False, "pids": [], "autostart": False, "busy": False}
    msg_var = tk.StringVar(value="")

    title = tk.Label(root, text="MacroPad 桌面助手", bg=BG, fg=FG,
                     font=("Microsoft YaHei UI", 13, "bold"))
    title.pack(anchor="w", padx=18, pady=(14, 0))
    sub = tk.Label(root, text="电脑状态 · 音乐律动 · ETS2 / CS2 遥测 · 情景自动切换",
                   bg=BG, fg=SUB, font=("Microsoft YaHei UI", 8))
    sub.pack(anchor="w", padx=18, pady=(2, 10))

    card = tk.Frame(root, bg=CARD, highlightthickness=0)
    card.pack(fill="x", padx=14)

    dot = tk.Canvas(card, width=14, height=14, bg=CARD, highlightthickness=0)
    dot.pack(side="left", padx=(14, 6), pady=12)
    dot_id = dot.create_oval(2, 2, 12, 12, fill=GRAY, outline="")

    status_lbl = tk.Label(card, text="检测中…", bg=CARD, fg=FG,
                          font=("Microsoft YaHei UI", 10, "bold"))
    status_lbl.pack(side="left", pady=12)

    # 胶囊形开关
    sw_canvas = tk.Canvas(root, width=132, height=56, bg=BG, highlightthickness=0, cursor="hand2")
    sw_canvas.pack(pady=(14, 2))

    def round_rect(cv, x1, y1, x2, y2, r, **kw):
        pts = [x1 + r, y1, x2 - r, y1, x2, y1, x2, y1 + r, x2, y2 - r, x2, y2,
               x2 - r, y2, x1 + r, y2, x1, y2, x1, y2 - r, x1, y1 + r, x1, y1]
        return cv.create_polygon(pts, smooth=True, **kw)

    track = round_rect(sw_canvas, 6, 6, 126, 50, 22, fill=TRACK_OFF, outline="")
    knob = sw_canvas.create_oval(10, 10, 46, 46, fill=FG, outline="")
    track_txt = sw_canvas.create_text(92, 28, text="关", fill=SUB, font=("Microsoft YaHei UI", 10, "bold"))

    tip_lbl = tk.Label(root, text="点击开关启动 / 暂停助手", bg=BG, fg=SUB,
                       font=("Microsoft YaHei UI", 8))
    tip_lbl.pack()

    bottom = tk.Frame(root, bg=BG)
    bottom.pack(fill="x", padx=16, pady=(8, 0))
    auto_var = tk.BooleanVar(value=False)
    auto_chk = tk.Checkbutton(bottom, text="开机自动启动", variable=auto_var, bg=BG, fg=FG,
                              activebackground=BG, activeforeground=FG, selectcolor=CARD,
                              highlightthickness=0, bd=0, font=("Microsoft YaHei UI", 9))
    auto_chk.pack(side="left")

    def open_log():
        lp = log_path()
        if not os.path.isfile(lp):
            messagebox.showinfo("MacroPad 助手开关", "还没有日志文件：\n%s" % lp, parent=root)
            return
        try:
            os.startfile(lp)  # noqa: 仅 Windows
        except Exception as exc:
            messagebox.showerror("MacroPad 助手开关", "打开日志失败：%s" % exc, parent=root)

    log_btn = tk.Button(bottom, text="打开日志", command=open_log, bg=CARD, fg=FG,
                        activebackground="#24314c", activeforeground=FG, relief="flat",
                        font=("Microsoft YaHei UI", 9), padx=10, pady=3, cursor="hand2", bd=0)
    log_btn.pack(side="right")

    msg_lbl = tk.Label(root, textvariable=msg_var, bg=BG, fg=SUB, font=("Microsoft YaHei UI", 8))
    msg_lbl.pack(anchor="w", padx=18, pady=(8, 0))

    def set_msg(text, ok=True):
        msg_var.set(text)
        msg_lbl.configure(fg=SUB if ok else RED)

    def refresh():
        try:
            pids = agent_pids()
            running = bool(pids)
            state["running"] = running
            state["pids"] = pids
            auto = autostart_enabled()
            if state.get("autostart") != auto or state.get("auto_init") is None:
                state["autostart"] = auto
                auto_var.set(auto)
            state["auto_init"] = True
            if running:
                status_lbl.configure(text="运行中  ·  PID %d" % pids[0], fg=FG)
                dot.itemconfigure(dot_id, fill=GREEN)
                sw_canvas.itemconfigure(track, fill=GREEN)
                sw_canvas.coords(knob, 86, 10, 122, 46)
                sw_canvas.itemconfigure(knob, fill="#ffffff")
                sw_canvas.itemconfigure(track_txt, text="开", fill="#eafff2")
                tip_lbl.configure(text="点击开关暂停助手（不影响设备作键盘 / 手柄使用）")
            else:
                status_lbl.configure(text="已暂停", fg=SUB)
                dot.itemconfigure(dot_id, fill=GRAY)
                sw_canvas.itemconfigure(track, fill=TRACK_OFF)
                sw_canvas.coords(knob, 10, 10, 46, 46)
                sw_canvas.itemconfigure(knob, fill=SUB)
                sw_canvas.itemconfigure(track_txt, text="关", fill=SUB)
                tip_lbl.configure(text="点击开关启动助手")
        except Exception:
            pass
        root.after(700, refresh)

    def do_toggle(_event=None):
        if state.get("busy"):
            return
        state["busy"] = True
        try:
            if state["running"]:
                ok, text = stop_agent()
            else:
                ok, text = start_agent()
            set_msg(text, ok)
        finally:
            state["busy"] = False
        refresh_once()

    def refresh_once():
        try:
            pids = agent_pids()
            running = bool(pids)
            state["running"] = running
            state["pids"] = pids
            auto = autostart_enabled()
            state["autostart"] = auto
            auto_var.set(auto)
            if running:
                status_lbl.configure(text="运行中  ·  PID %d" % pids[0], fg=FG)
                dot.itemconfigure(dot_id, fill=GREEN)
                sw_canvas.itemconfigure(track, fill=GREEN)
                sw_canvas.coords(knob, 86, 10, 122, 46)
                sw_canvas.itemconfigure(knob, fill="#ffffff")
                sw_canvas.itemconfigure(track_txt, text="开", fill="#eafff2")
                tip_lbl.configure(text="点击开关暂停助手（不影响设备作键盘 / 手柄使用）")
            else:
                status_lbl.configure(text="已暂停", fg=SUB)
                dot.itemconfigure(dot_id, fill=GRAY)
                sw_canvas.itemconfigure(track, fill=TRACK_OFF)
                sw_canvas.coords(knob, 10, 10, 46, 46)
                sw_canvas.itemconfigure(knob, fill=SUB)
                sw_canvas.itemconfigure(track_txt, text="关", fill=SUB)
                tip_lbl.configure(text="点击开关启动助手")
        except Exception:
            pass

    def on_auto_toggle():
        want = bool(auto_var.get())
        if want == autostart_enabled():
            return
        ok, text = set_autostart(want)
        if not ok:
            auto_var.set(not want)
        state["autostart"] = autostart_enabled()
        set_msg(text, ok)

    sw_canvas.bind("<Button-1>", do_toggle)
    auto_chk.configure(command=on_auto_toggle)

    if not os.path.isfile(agent_script()):
        set_msg("未找到 pc-agent.py：请先在 pc-tool 目录运行 install-autostart.ps1 安装", ok=False)

    refresh()
    root.mainloop()
    return 0


def main():
    argv = sys.argv[1:]
    if argv:
        return run_cli(argv)
    return run_gui()


if __name__ == "__main__":
    sys.exit(main())
