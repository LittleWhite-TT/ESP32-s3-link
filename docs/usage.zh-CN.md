# ESP32-S3 按键项目 · USB 配置 + WiFi 在线数据 + 中文屏幕版（v5.6.2）

本目录是“增高架按键项目”的最新版本（**v5.6.2**）：**USB HID 键盘 / 手柄即插即用，配置仍走同一根 USB 线**；
v5.6.2 是 HID 释放加固修复版（功能全部保留）：组合键 / 媒体键结束补发“全部松开”零报文，主循环每 400ms 再补发一次兜底（`hidIdleGuard()`），修复 USB 端点忙 / 主机未就绪时松开报文静默丢失导致 Ctrl / Alt / Shift / Win 卡住、桌面无法点击 / 快捷键失效的问题；`PERF?` 追加 `hidGuards`；`LOCK` 自动解锁仅在 ≥4s 的配置工具长连接断开时触发，`pc-agent --yield-port` 的短 DTR 脉冲不再误清锁定；串口协议 protocol 10（向后兼容）。
v5.6.1 是纯优化版（功能全部保留）：离屏画布优先放内部 SRAM、按页面内容调度重绘（状态 / 网络 1s，主机监控有数据 1s，天气有数据 60s，菜单按需重绘；游戏 / 音乐 / 秒表 / 表盘刷新率不变）、网络页 IP 改用 `snprintf`、新增 `PERF?` / `PERF reset` 性能诊断；串口协议 protocol 10，caps 追加 `perf-stats`。
v5.6.0 音乐中心全面重做：3 种播放器样式升级（流光唱片 / 沉浸歌词 / 霓虹电台），歌词改为平滑滚动 / 淡入淡出，新增 WASAPI 系统音频回环的真实 16 段频谱 / 电平 / 节拍律动（15Hz 发送，25fps 平滑），
新增 `BOOTLOADER` 串口命令可免按键重启进下载模式（v5.6.0 串口协议 protocol 9）。
v5.5.0 新增**当前模式长按专属快捷设置**（动态屏保直接选动画、时钟中心直接选倒计时 / 秒表 / 表盘 / 蜂鸣 / 时长、音乐中心切换 3 种播放器样式）；
动态屏保全屏纯展示（无标题 / 无页码）、6 个内置动画（无限扫描编译、智能之眼、黑洞视界等）；时钟中心 4 套全新表盘与独立的秒表 / 倒计时全屏动画界面（倒计时漏斗 + 环形进度）；
音乐中心 3 种播放器样式，pc-agent 对酷狗 20.1 增加只读内存时间轴修复歌词不滚动 / 无进度；正式模式命名与串口 protocol 8。
v5.4.0 新增第 7 页 **音乐模式**（pc-agent SMTC + 网易云歌词，UDP 20780）、第 8 页 **时钟模式**（4 样式 + 日期 / 星期 / 农历 / 节假日 + 秒表 / 倒计时 / 计时蜂鸣）、
全新 30fps 开机动画、GIF 最多 10 帧 + 推帧读取优化（32KB/轮）、移除页面底部操作提示、修复配置工具断开后 HID 锁定残留导致编码器动作失效；
在 v5.0.0（设备端 WiFi 在线数据 / NTP、中文界面、第 5 页网络信息、约 5 秒开机动画、系统菜单）、
v5.1.0（编码器双击切页、仅手柄模式可用的第 6 页 DiRT Rally 2.0 游戏仪表、`pc-agent.py --yield-port` 共享串口与开机自启）与
v5.2.0（深色霓虹卡片 UI、40MHz / 30fps 动画、代码雨内置动画、配置工具本地 GIF 推流）基础上，v5.3.0 新增：
**游戏中心（DiRT Rally 2.0 / 欧卡2 ETS2 / CS2，游戏页双击编码器切换游戏、长按退出回到最近普通页）**、
`pc-agent.py` **后台游戏遥测桥（ETS2 共享内存 + CS2 GSI → 设备 UDP 20779）**、
**5 个内置动画（含代码编译 02）**、**修复自定义图片 / GIF 色彩错乱**、**静态图片单帧直显**与 **1MB / 1000×1000 文件限制**。
不配置 WiFi 时设备仍可完全离线作为键盘 / 手柄使用。

> 开源仓库：<https://github.com/LittleWhite-TT/ESP32-s3-link>
>
> 在线配置工具：
> <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
>
> 在线工具只有一个链接；默认展示 **v5.6.2** 界面（对应 5.x 固件）。烧录了旧固件时，在页面标题下方 **“界面版本”** 里切到
> `v4.0.0`（4.x，带屏幕、无 WiFi）、`v3.0.0`（3.x，无屏幕）或 `v2.0-usb`（原始 2.x 固件）即可使用对应版本的界面。

---

## 1. 目录内容

| 文件 | 作用 |
| --- | --- |
| `firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino` | 当前最新固件 v5.6.2（USB HID + 可选设备端 WiFi 在线数据 / NTP + ST7735S 8 页中文霓虹卡片界面 + 系统菜单 + 游戏中心 DiRT/欧卡2/CS2 + 音乐中心 + 时钟中心 + 6 个内置动画 + HID 释放加固） |
| `pc-tool/config-tool.html` | 电脑端配置界面（v5.6.2），用 Chrome/Edge 打开，通过 USB 串口读写设备（含 8 页屏幕显示、6 个内置动画切换、本地图片/GIF 推流与文件限制（GIF ≤10 帧）、WiFi 配置卡片） |
| `pc-tool/pc-agent.py` | 电脑端伴侣 v5.6.2（Python 3），经 USB 串口向屏幕推送电脑状态 / 天气（含风速、AQI、PM2.5）/ GIF 动画，并后台桥接欧卡2（ETS2 共享内存）与 CS2（GSI HTTP）遥测到设备 UDP 20779、SMTC 音乐 / 歌词与 WASAPI 16 段音频频谱到 UDP 20780；支持 `--yield-port`、`--log-file`、`--no-game-bridge`、`--game-udp-ip`、`--cs2-gsi-port` |
| `pc-tool/install-autostart.ps1` | **v5.1.0 新增**：一键安装 / 卸载 `pc-agent.py` 开机自启（默认共享串口、隐藏窗口运行；`-Remove` 卸载） |
| `pc-tool/archive/`、`firmware/archive/` | 冻结的历史大版本（`v4.0.0` 带屏幕离线版、`v3.0.0` 无屏幕版、`v2.0-usb` 原始版） |
| `docs/usage.zh-CN.md` | 本文件（烧录、连接、配置、屏幕 / 菜单 / WiFi / `pc-agent.py`、协议、排障） |
| `docs/wiring.zh-CN.md` | 完整引脚表、按键/开关/编码器/LED/蜂鸣器/TFT 接法、微调宏、BOM 与故障速查 |
| `docs/VERSIONS.md` | 版本策略：归档位置、界面版本对应关系、回滚方法 |
| `CHANGELOG.md` | 每个大版本的更新记录 |

> 原来的 WiFi 版固件 `可用代码（2026-8-28）.ino` **没有改动**，仍保留在作者本地。
> 本仓库的配置始终走 USB 串口（设备端不启动 HTTP 服务器）；v5.0.0+ 的 WiFi 用于设备端在线天气 / 空气质量 / NTP 校时，
> v5.1.0 起还用于接收 DiRT Rally 2.0 游戏遥测（UDP 20778），v5.3.0 起增加接收 pc-agent 转发的欧卡2 / CS2 遥测（UDP 20779）；
> 不配置也能离线使用。

---

## 2. 这一版改了什么

### v5.6.2 变更（当前版本 · HID 释放加固）

1. **问题现象**：在电脑桌面上使用宏键盘时，系统突然无法点击任何内容、所有快捷键失效，只能强制关机重启（Windows 事件日志 Kernel-Power 41 / BugcheckCode 0，无蓝屏转储）。
2. **根因**：`executeKeyCombo()` / `tapConsumer()` 结束时只调用一次 `Keyboard.releaseAll()` / `Consumer.release()`；arduino-esp32 核心库 `USBHID::SendReport()` 在 USB HID 端点忙、主机未就绪或等待完成超时（默认 100ms）时会直接失败且不重试，`releaseAll()` 又不检查返回值。一旦“松开报文”丢失，主机侧 Ctrl / Alt / Shift / Win 修饰键会一直保持按下（例如自定义快捷键 Ctrl+Alt+Shift+A / G / M 或 Win+Tab 切换窗口），表现为鼠标点击异常、快捷键全部失效。
3. **动作结束补发零报文**：新增 `hidReleaseKeyboard()`（`releaseAll()` 间隔 2ms 连发两次）与 `hidReleaseConsumer()`（首次 `Consumer.release()` 失败时 2ms 后重试），用于 `executeKeyCombo()`、`tapConsumer()`、编码器“横向滚动”（Shift+滚轮）与 `resetHIDStates()`；`resetHIDStates()` 同步松开鼠标按键。
4. **空闲周期兜底**：主循环每 400ms 执行 `hidIdleGuard()`，向主机补发键盘 / 媒体键“全部松开”零报文并松开鼠标按键（`Mouse.release(MOUSE_ALL)`）。组合键在 `loop()` 调用栈内同步执行，空闲守护不会打断正在发送的按键；零报文在主机侧无副作用。即使某次松开报文丢失，卡住的修饰键也会在 0.4s 内自动清除。
5. **`LOCK` 自动解锁防误触**：`cdcLineStateEvent()` 记录 DTR 保持高电平的起始时间，只有连接持续 ≥4s（配置工具网页会话）后断开才触发自动解锁（在主循环中执行解锁与 HID 复位）；`pc-agent --yield-port` 约 0.3~0.8s 的短 DTR 脉冲不再清除锁定。
6. **诊断与协议**：`PERF?` 追加 `hidGuards`（空闲守护执行次数，`PERF reset` 清零）；`FW_PROTOCOL` 保持 10，`CONFIG_VERSION` 保持 5，无新增 NVS 键；全部页面 / 菜单 / 动画 / 音乐 / 时钟 / 游戏 / 配置功能不变。
7. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 **v5.6.2**（演示模式 `5.6.2-demo`，protocol 10）；编译体积约 1,426,967 字节（45%）Flash + 95,356 字节（29%）全局变量。

### v5.6.1 变更（历史 · 纯优化，功能全部保留）

1. **离屏画布优先放内部 SRAM**：`displayInit()` 在内部空闲堆 > 120KB 时用 `canvas.setPsram(false)` 把 160×128×16bit 画布（40KB）放进内部 RAM；内部堆偏紧时自动回退 PSRAM，再失败则直接画 tft。绘制与 SPI 推屏均快于 PSRAM，同时释放 PSRAM 空间（实测 `canvasPsram:false`、PSRAM 空闲 +42KB）。
2. **按页面内容调度重绘**：设备概览 100ms → 1s、网络信息 500ms → 1s、主机监控有数据 500ms → 1s、天气信息有数据 1s → 60s（数据到达 / 按键 / 模式 / 天气更新仍由 `disp.dirty` 在 35ms 内立即重绘）；动态屏保 30fps、游戏中心 30fps、音乐中心 25fps、时钟表盘 100ms、秒表 / 倒计时 30fps 全部保持不变。
3. **系统菜单按需重绘**：仅在菜单变化或底部临时提示显示的 1.8s 内重绘，不再固定 120ms 轮询。
4. **网络页 IP 改用 `snprintf` 字节格式化**：避免每帧 `WiFi.localIP().toString()` 的临时 `String` 分配 / 释放。
5. **新增性能诊断命令**：`PERF?` 返回 `frames/frameAvgUs/frameMaxUs/pushes/pushAvgUs/pushMaxUs/loopMaxUs/heap/minHeap/psramSize/psramFree/canvasPsram/uptime`；`PERF reset` 清零统计；`HELP?` 同步列出。
6. **协议升级 protocol 10（仅新增，向后兼容）**：`INFO?` caps 追加 `perf-stats`；原有命令与字段全部不变。
7. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 **v5.6.1**（演示模式 `5.6.1-demo`，protocol 10）；编译体积约 1,426,511 字节（45%）Flash + 95,340 字节（29%）全局变量。实测：推屏平均 9,255µs → 8,312µs（−10%），各页面单帧绘制 + 推屏耗时下降 15%–22%，静态页重绘频次降至 1s / 60s。

### v5.6.0 变更（历史）

1. **真实音频律动（取代固定动画）**：`pc-agent.py` 新增 `AudioSpectrumCapture`，用 `soundcard`（WASAPI 系统音频回环）+ `numpy` 采集默认扬声器正在播放的声音，FFT 1024 点 @ 48kHz → 16 段对数频段（45Hz–14kHz）→ 0..255 快起慢落平滑 + 整体电平 + 低频节拍脉冲。仅在音乐播放中发送频谱，暂停 / 无声音 / 未安装依赖时发送全 0（设备端不做假动画）。需要 `pip install soundcard numpy`（不装时其他功能照常，仅频谱保持静止）。
2. **MusicPacket v2（UDP 20780，330 字节）**：在原 308 字节后追加 `spectrum[16] / level / beat / audioActive / reserved`，发送频率 2Hz → **15Hz**；固件兼容旧版 308 字节 v1 包。
3. **设备端 25fps 视觉平滑**：音乐页重绘 40ms/帧；16 段频谱快起慢落（攻击 τ=45ms / 释放 τ=220ms）+ 峰值帽缓慢下落 + 节拍光晕（beat 驱动黑胶光晕、进度条播放头、封面描边、卡片边框）。
4. **3 种播放器样式升级**（长按音乐中心 →「播放器样式」或 `MUSIC style=` 切换）：
   - `0` **流光唱片**：旋转黑胶（转速随电平变化）+ 外圈 **16 段环形频谱** + 峰值点 + 节拍光晕 + 平滑歌词卡片 + 带播放头光点的进度条；
   - `1` **沉浸歌词**：顶部歌名-歌手行 + 歌词高亮卡片（左右霓虹竖条随节拍呼吸）+ 全宽 **16 段频谱柱**（渐变 / 峰值帽 / 底部节拍光晕）+ 进度条；
   - `2` **霓虹电台**：动态渐变封面方块 + ON AIR 卡片（节拍描边）+ 平滑歌词卡片 + **镜像频谱**（上下对称 + 峰值点）+ 进度条。
5. **歌词平滑滚动**：记录 prev/cur/next 三行状态；顺播前进一行时旧三行上滑退出、新三行从下方滑入，颜色 `黄→暗 / 暗→黄 / 旧行淡出` 连续插值（460ms smoothstep）；回退一行反向滚动；切歌 / 大跳歌词时旧三行淡出上移、新三行淡入落位；不再硬切刷新。
6. **新增 `BOOTLOADER` 串口命令**：回 `OK` 后调用 `usb_persist_restart(RESTART_BOOTLOADER)` 重启进 ROM 下载模式（原生 USB 重新枚举为下载串口，例如 COM8 → COM6 / USB JTAG/serial debug unit），配合烧录脚本可免按 BOOT 键；HELP? 同步。另外原生 USB 的 Arduino 1200bps touch（例如 `pyserial` 以 1200 波特打开 COM8 触发）也可让设备直接重启进下载模式，之后烧录工具会自动切回应用端口。
7. **协议升级 protocol 9**：`MUSIC?` 追加 `level` / `beat` / `audioActive` / `spectrum[16]`；`INFO?` caps 追加 `music-spectrum`；`DISP?` / 其他命令不变。
8. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 **v5.6.0**（演示模式 `5.6.0-demo`，protocol 9）；编译体积约 1,425,127 字节（45%）Flash + 95,292 字节（29%）全局变量。

### v5.5.0 变更（历史）

1. **当前模式长按 → 专属快捷设置**：动态屏保页长按直接打开 6 个内置动画选择器；时钟中心长按直接进入「时钟设置」（表盘样式 / 倒计时 / 秒表 / 倒计时时长 / 秒表归零 / 计时蜂鸣 / 全部设置 / 退出）；音乐中心长按进入「音乐设置」（播放器样式）；设备概览 / 主机监控 / 天气信息 / 网络信息长按进入对应设置；游戏中心长按仍退出游戏页。快捷设置最后一项「全部设置」可进入完整系统菜单（20 项）。
2. **正式模式名称**：`设备概览` / `主机监控` / `天气信息` / `动态屏保` / `网络信息` / `游戏中心` / `音乐中心` / `时钟中心`（页选择器、顶栏、配置工具同步）。
3. **动态屏保（第 4 页）**：纯全屏展示，**无标题、无页码**；内置动画共 6 个：
   - `0` 代码雨 01（全屏 20 列 0/1 字符）；
   - `1` **磁盘编译 02**：无限扫描 + 编译日志流（`[SCAN]` / `gcc` / `[ OK ]` / `warn` / `[FIX]` 永不结束），**去掉进度条与“编译成功”**；
   - `2` 霓虹示波 03（全屏双频波形）；
   - `3` **黑洞视界 04**：中心黑洞事件视界 + 光子环 + 旋转吸积盘 + 引力透镜弧，星流被加速吸入黑洞；
   - `4` 霓虹弹球 05；
   - `5` **智能之眼 06**：机器人双眼面板，随机间隔眨眼（含偶发连眨），视线每 1.9 秒平滑扫视左右。
4. **时钟中心（第 8 页）**：4 套全新表盘——`0` 流光极简（Font4 渐变大数字 + 60 格秒刻度光带）、`1` 霓虹矩阵（三张霓虹卡片 + 呼吸冒号）、`2` 经典腕表（60 刻度圆形指针腕表 + 数字时间 / 秒胶囊）、`3` 巨幕秒数（时:分 + 2 倍大字秒卡片）；所有表盘常显日期 / 星期、农历与节假日（无节假日时显示“今日无节假日”）。
   - **秒表 / 倒计时为独立全屏动画界面**，不再混在表盘底部：
     - 倒计时（从时钟设置选择「倒计时」进入）：上方剩余进度圆环 + 中央玻璃漏斗（沙子按剩余比例下降、运行时有下落沙粒）+ 底部大字剩余时间；圆环从满到空跟随时间走完；**单击暂停 / 继续，长按退回时钟表盘**；到点状态“时间到”闪烁并蜂鸣。
     - 秒表（选择「秒表」进入）：外圈 12 刻度 + 当前分钟进度环 + 大字 `MM:SS.d`（≥1 小时 `H:MM:SS`）；**单击暂停 / 继续，长按退回时钟表盘**。
   - 秒表 / 倒计时在后台继续计时，不影响离开界面后的蜂鸣；自动轮播在工具界面期间暂停。
5. **音乐中心（第 7 页）**：新增 3 种播放器样式（NVS `musicStyle`，音乐中心长按「播放器样式」或 `MUSIC style=` 切换）：`0` 流光唱片（旋转黑胶 + 三行歌词）、`1` 沉浸歌词（高亮歌词卡片 + 歌名歌手行）、`2` 霓虹电台（动态均衡器 + 歌名卡 + 三行歌词）。pc-agent 对酷狗 20.1.x 增加只读内存时间轴（参考 taskbar-lyrics 公开方案，只读不注入），解决 SMTC 时间轴恒为 0 导致的歌词停在第一句 / 无进度问题；需酷狗与 pc-agent 同为普通权限运行。
6. **协议升级 protocol 8**：`DISP?` 追加 `musicStyle/musicStyleName/clockTool`；`CLOCK` 新增 `tool=stopwatch|countdown|exit`；新增 `MUSIC style=0..2|next|prev` / `MUSIC?`；`INFO?` 追加 `musicStyles[]`、`caps` 追加 `quick-settings/music-style`；内置动画 6 个（`ANIM preset=0..5`）。`CONFIG_VERSION` 保持 5，新增 NVS `musicStyle`。
7. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 **v5.5.0**（演示模式 `5.5.0-demo`，protocol 8）；配置工具页面名称同步、GIF 仍最多 10 帧。

### v5.4.0 新增

1. **音乐模式（第 7 页）**：`pc-agent.py` 通过 Windows SMTC 读取正在播放的歌名 / 歌手 / 进度 / 播放状态，并按歌名+歌手从网易云拉取 LRC 同步歌词；2Hz 通过 UDP `20780` 发给设备，显示歌名/歌手卡片、三行歌词（当前行高亮）、进度条与时间。需 `pip install winsdk`。
2. **时钟模式（第 8 页）**：4 种样式（极简数字 / 霓虹卡片 / 模拟表盘 / 大字秒数）；常显日期、星期、秒级时间、农历（2020–2045 年表 + 干支生肖）与节假日名称；支持秒表、倒计时（1–180 分钟）与可选计时蜂鸣；系统菜单新增 6 项，串口新增 `CLOCK` / `CLOCK?`。
3. **全新开机动画**：星点粒子 + 旋转霓虹环 + ESP32 S3 徽标 + MacroPad 标题 + 阶段文字 + 流光进度条（30fps，5 秒），同步 LED 节奏与旋律。
4. **GIF 流畅度 / 帧数**：GIF 上限降为 **10 帧**（配置工具与 pc-agent）；ANIMSTREAM 解析单轮预算 4KB→32KB、块 256→768B，整帧 1–2 轮搬完，减少开始卡顿。
5. **页面提示移除**：去掉所有页面底部“双击切页 · 长按菜单”和游戏等待页“双击换游戏 · 长按退出”。
6. **编码器动作失效修复**：配置工具断开时发送 `LOCK 0`，固件在 USB CDC DTR 掉线时自动解锁 `hidLocked`；解决连过配置工具后编码器单击 / 双击“消失”。
7. **协议升级 protocol 7**：`INFO?` pages=8、caps 追加 `music-mode` / `clock-mode` / `lunar` / `clock-tools`、新增 `clockStyles[]`；`DISP?` 追加音乐/时钟字段；`pageName` 新增 `music` / `clock`；新增 `CLOCK` / `CLOCK?`。
8. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 v5.4.0（演示模式 `5.4.0-demo`），新增 NVS 键 `clockStyle` / `clockBeep` / `cdMin`；编译体积约 1,407,075 字节（44%）+ 94,636 字节全局变量（28%）。

### v5.3.1 修复（历史）

1. **红蓝通道互换**：v5.3.0 修复字节序后，实机 8 色测试图显示红→蓝、黄→青（R/B 互换），图片、GIF 与界面主题色都受影响。v5.3.1 把 `TFT_RGB_ORDER` 从 `0`（MAD_BGR）改为 `1`（MAD_RGB）后色彩恢复正常；若其他批次模块相反，可在固件开头改回 `0`。
2. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 v5.3.1（协议仍为 6，演示模式 `5.3.1-demo`）。

### v5.3.0 新增（历史）

1. **游戏中心（第 6 页，手柄模式）**：在 DiRT Rally 2.0 基础上新增 **欧卡2（ETS2）** 与 **CS2**。
   - 手柄模式自动进入游戏页；**页内双击编码器**在 `DiRT → 欧卡2 → CS2` 之间切换（写入 NVS `gameSel`，上报 `GAME:SEL=n`）；
   - **页内长按编码器**退出游戏页并自动回到最近一次普通页（上报 `DISP:PAGE=n`，不打开系统菜单）；普通页上的双击切页 / 长按菜单不变；
   - 欧卡2 仪表（车速 / 档位 / 定速 / RPM / 油量 / 限速 / 导航距离与时间 / 休息倒计时 + 货车尾部等待动画）；
   - CS2 面板（CT/T 比分 / 回合计时 / 生命 / 护甲 / 武器 / 弹夹备弹 / K/D/助攻 / 金钱 / C4 与拆弹器 + 雷达等待动画）；
   - 设备监听 WiFi UDP **20779** 接收 `pc-agent.py` 发来的 ETS2 / CS2 紧凑遥测包（magic `MP`，带 active 心跳）。
2. **`pc-agent.py` v5.3.0 后台游戏遥测桥（默认开启）**：ETS2 读共享内存 `Local\Ets2TelemetryServer`（0.1s/次），CS2 内置本机 HTTP GSI 服务（默认 `127.0.0.1:3052`，自动写入所有 Steam 库的 `game/csgo/cfg/gamestate_integration_macropad.cfg`）；设备 IP 自动从串口 `WIFI?` 获取，也支持 `--game-udp-ip` / `MACROPAD_IP`；`--no-game-bridge` 可关闭；桥线程独立于串口，配置工具占用 COM 时照常更新游戏页。
3. **内置动画扩展为 5 个**：`0` 黑客代码雨 01、`1` **代码编译 02**（终端逐行编译日志 + 进度条 + 编译成功）、`2` 霓虹波形 03、`3` 星际穿越 04、`4` 霓虹弹球 05；系统菜单新增“内置动画”、配置工具新增选择器、串口新增 `ANIM preset=0..4|next|prev`。
4. **修复自定义图片 / GIF 色彩错乱**：推帧字节序写反（`setSwapBytes(true)` 多交换一次），v5.3 改为 `swapBytes=false` 原样推送；静态图片单帧直接显示并保持（不再循环推流）。
5. **文件限制防卡死**：静态图片 ≤ **1 MB**、≤ **1000×1000 像素**（总面积 ≤ 1,000,000）；GIF ≤ **4 MB**、≤ 1000×1000、≤ 160 帧；在线工具与 `pc-agent.py --gif` 都会在解析前校验并给出明确提示。
6. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 v5.3.0；`FW_PROTOCOL` 升为 **6**；`CONFIG_VERSION` 仍为 5（新增 NVS 键 `animPreset` / `gameSel`）。编译体积约 1,391,435 字节（44%）+ 93,108 字节全局变量（28%）。

### v5.2.0 新增（历史）

1. **全屏 UI 重设计（深色霓虹卡片风）**：深蓝渐变背景 + 圆角卡片 + 主题色竖条 + 图标顶栏 + 药丸页码 / 底部提示 + 圆角渐变进度条；
   设备状态 / 电脑状态 / 天气 / 网络信息 / 启动画面 / 系统菜单 / 游戏仪表全部重新排版（详见 5.1、5.3、5.4）。
2. **更流畅的动画**：TFT SPI 写时钟 27MHz → **40MHz**（`TFT_SPI_WRITE_HZ`，可改回 27000000）；内置动画 **30fps**、游戏页 **30fps**。
3. **内置动画改为“黑客代码雨 01”**：20 列 `0/1` 字符按不同速度与拖尾亮度快速下落（详见 5.1）。
4. **在线工具直接推本地 GIF / 图片到动画页（无需 pc-agent.py）**：配置工具“动画页 · 本地 GIF / 图片推流”卡片选择本地文件，
   浏览器用 WebCodecs `ImageDecoder` 解析帧并缩放居中为 160×128 RGB565，通过现有 `ANIMSTREAM` 协议直接推送（详见 5.6）。
5. **模式开关诊断与加固**：`readModeFromPins()` 3 次多数采样；`STATUS?` 新增 `pin8` / `pin9` 原始电平（`0` = 拉低激活 / `1` = 释放），
   用于排查“键盘映射 → 手柄”不切换是接线还是固件问题（详见 10.2）。
6. **版本**：固件 / 配置工具 / `pc-agent.py` 升为 v5.2.0；`FW_PROTOCOL` 保持 5（线协议未变，仅 `STATUS?` 追加字段）。编译体积约 1,378,427 字节（43%）+ 92,796 字节全局变量（28%）。

### v5.1.0 新增（历史）

1. **编码器双击切换显示页面**
   - 正常状态下**双击**编码器中间按键（两次短按间隔 ≤ 0.32 秒）切换到下一个可用页面，写入 NVS 并上报 `DISP:PAGE=n`；双击有短促提示音。
   - **长按 ≥ 0.65 秒**仍打开屏幕系统菜单（且优先于单击 / 双击）；**单击**执行原配置动作改为在双击窗口（约 0.32 秒）结束后执行。
   - 菜单内短按 / 长按立即响应，不做双击判定；菜单内仍可用“显示页面”切换。
2. **第 6 页「游戏模式」（仅手柄模式，DiRT Rally 2.0 仪表）**
   - 模式开关拨到**手柄（GAMEPAD）**时屏幕自动显示游戏模式页；离开手柄模式回到上次普通页；其他模式下菜单 / 双击 / `DISP` 命令 / 自动轮播都跳过游戏页（`DISP page=game` 返回 `ERR:game only in gamepad`）。
   - 手柄模式下仍可用编码器双击 / 系统菜单切换到其他页面并切回。
   - 设备 WiFi 已连接时监听 **UDP 20778**（DiRT Rally 2.0 遥测，结构与桌面项目一致）：无数据时播放 2.5D 透视公路 + 车尾的「等待游戏启动…」动画；收到数据后 420ms 划入切换为仪表盘（大字档位 / 时速 km/h、RPM 条、刹车 / 油门条，换档闪烁）；超过 2.5 秒无数据回到等待动画。详见 5.4。
3. **`pc-agent.py` v5.1.0：共享串口与开机自启**
   - `--yield-port`：每次推送后释放串口，配置工具可随时连接；配置工具占用期间自动等待，断开后自动恢复推送（不能与 `--gif` 同用）。
   - `--log-file PATH`：日志追加写入文件；`pc-tool/install-autostart.ps1` 一键安装当前用户开机自启（默认 `--yield-port --log-file`、隐藏窗口；`-Remove` 卸载）。
   - 修复 ESP32-S3 原生 USB CDC 需 DTR=1 才会回传数据的问题。
4. **串口协议（protocol 5）**：`INFO?` 的 `protocol` 升为 5、`display.pages` 为 6、`caps` 追加 `game-mode` / `enc-dblclick`；`DISP?` 新增 `game` 字段、`pageName` 新增 `game`；`DISP page=0..5|...|game`（仅手柄模式）；`DISP:PAGE` 支持 0–5（双击切页也上报）。
5. **配置工具 v5.1.0**：界面版本默认 `v5.1.0`；屏幕显示卡片新增第 5 页「游戏模式」（旧固件置灰、非手柄模式拒绝应用）、状态显示游戏遥测；演示模式 `5.1.0-demo`。

### v5.0.0 新增（历史）

1. **设备端 WiFi（可选，NVS 持久化，上电自动重连）**
   - SSID / 密码由配置工具经 USB 串口写入 NVS `"macropad"` 命名空间（`wifiOn` / `wifiSsid` / `wifiPass`），
     之后每次上电自动连接，不需要重新配置；不配置时设备照常离线工作。
   - 非阻塞状态机：连接超时 25 秒，失败后每 15 秒重试，掉线 2 秒后重连；`WIFI?` 查看状态（永不回传密码）。
   - 仅使用模组内置天线（2.4GHz），不占额外 GPIO。
2. **在线天气 + 空气质量 + NTP 校时**
   - 连上 WiFi 后自动 `configTzTime()` 校时（阿里云 / 腾讯 / pool.ntp.org，默认时区 `CST-8` 北京时间）。
   - 明文 HTTP 访问 Open-Meteo（无需 TLS / API Key）：当前温度、湿度、天气代码、风速、今日最高 / 最低温，
     以及空气质量（欧洲 AQI + PM2.5）；可按城市名解析或直接填经纬度。
   - 默认每 15 分钟刷新（5–120 分钟可调）；失败 30 秒后重试；空气质量失败只显示 `--`；二进制推流期间暂停刷新。
3. **第 5 页“网络信息（NET）”**：WiFi 状态 / SSID / IP / 信号强度与质量、NTP 本地时间、天气来源、AQI / PM2.5。
4. **全中文 12px 界面 + 系统菜单**
   - 使用 LovyanGFX 内置 `efontCN_12` 中文字库，所有页面 / 启动画面 / 菜单中文化；UTF-8 安全截断不会截坏汉字。
   - 长按编码器 **≥0.65 秒**打开屏幕系统菜单（不再直接切页）：旋转选项 / 调值，短按确认，长按返回 / 取消。
     可切换显示页面（5 页）、自动轮播、背光亮度、WiFi 开关、在线天气、立即刷新天气、开机动画、按键声音、
     LED 指示灯、清除自定义动画、恢复出厂设置。菜单打开时暂停自动轮播、不输出 HID。
   - 正常状态下短按编码器仍执行原配置动作。
5. **约 5 秒开机动画**：两颗 LED 节奏 + 18 音蜂鸣器旋律 + 中文进度条同步，可在菜单关闭（`bootAnim`，默认开启）。
6. **配置工具 v5.0.0**
   - “设备 / 备份”页新增 **“WiFi 与在线数据”** 卡片（扫描 / SSID / 密码 / 城市 / 经纬度 / 刷新间隔 / 时区 / 开关 /
     立即刷新 / 清除 / 状态），**“屏幕显示”** 卡片升级为 5 页并显示 WiFi / NTP / 菜单状态。
   - **界面版本**：`v5.0.0`（默认）/ `v4.0.0`（归档 iframe）/ `v3.0.0` / `v2.0-usb`；连接 v4 固件时 WiFi 卡片自动隐藏。
   - 演示模式（`?demo=1`）升级为 v5（模拟 WiFi 扫描 / 连接 / 刷新 / 校验与 5 页屏幕）。
7. **电脑端伴侣 `pc-agent.py` v5.0.0**：天气追加风速、欧洲 AQI、PM2.5；自动识别 v4 固件并省略新字段；仍为可选工具。
8. **串口协议（protocol 4）**：新增 `WIFI?` 与 `WIFI ...` / `WIFI scan` / `WIFI connect` / `WIFI refresh` / `WIFI reset`；
   `INFO?` 新增 `"wifi":true`、`display.pages:5` 与 `wifi` / `ntp` / `aqi` / `screen-menu` / `utf8` 能力位；
   `DISP?` / `WEA?` / `DISP` / `WEA` 扩展字段；事件 `DISP:PAGE=n` 改为在系统菜单确认切页时上报（`n` 为 0–4）。详见第 8 节。
9. **编译要求**：安装 **LovyanGFX**、`PSRAM = OPI PSRAM`、**`Partition Scheme = Huge APP (3MB No OTA/1MB SPIFFS)`**
   （固件约 1.36MB / 3MB 分区的 43%，默认 1.25MB 分区会溢出）。

### v4.0.0 新增（历史）

1. **1.8 寸 ST7735S 彩色屏幕（可选，横屏 160×128）**
   - 4 个页面：**设备状态 / 电脑状态 / 天气 / 动画**；开机显示版本号与自检进度启动画面。
   - 编码器中间按键：**短按**执行原配置动作；**长按约 0.65 秒**切换下一页（写入 NVS；v5 改为打开系统菜单）；可开启每 8 秒自动轮播；背光亮度 0–100 可调。
   - 电脑状态 / 天气 / 自定义 GIF 动画由电脑端伴侣 `pc-agent.py` 经同一根 USB 串口推送；
     未收到自定义帧时动画页播放内置动画。（v4 固件离线不连 WiFi；v5 已加入可选设备端 WiFi。）
   - 需要安装 **LovyanGFX** 库（驱动）；N16R8 / N8R8 等 8MB Octal PSRAM 模组在 Arduino IDE 选 `PSRAM = OPI PSRAM`。
   - 不接屏幕也能照常当键盘 / 手柄使用（`DISP?` 返回 `present:false`）。
2. **电脑端伴侣 `pc-tool/pc-agent.py`**
   - Python 3 + `pyserial` + `psutil`；推 GIF/图片另需 `Pillow`；天气走 Open-Meteo 免费接口（可选 `--city` 或 `--lat/--lon`）；GPU 数据可选（NVIDIA + `nvidia-smi`）。
   - 自动探测 ESP32 串口（原生 USB 优先）；只支持 v4.0.0+ 固件；详见第 5 节。
3. **配置工具 v4.0.0**（v4.0.0 界面已归档到 `pc-tool/archive/v4.0.0/config-tool.html`）
   - “设备 / 备份”页新增 **“屏幕显示”** 卡片：当前页 0–3、背光亮度、8 秒自动轮播开关、屏幕与数据接收状态；连接 v3 及更早固件时自动隐藏。
   - 演示模式（`?demo=1`）同步支持屏幕状态、`DISP?`、`PC`/`WEA` 与 `ANIMCLEAR`。
   - **界面版本** 下拉框：`v4.0.0`（带屏幕）/ `v3.0.0`（归档无屏幕界面）/ `v2.0-usb`（归档原始界面）。
4. **串口协议（protocol 3）**
   - 新增 `DISP?` / `DISP ...`、`PC?` / `PC ...`、`WEA?` / `WEA ...`、`ANIMSTREAM`（二进制 RGB565 推帧）、`ANIMCLEAR` 与事件 `DISP:PAGE=n`；
     `INFO?` 新增 `display` 字段与 `display` / `pc-stats` / `weather` / `anim-stream` 能力位。详见第 8 节（v5 已升为 protocol 4）。

### v2 / v3 已有功能

1. **彻底移除 WiFi**
   - 删除 `WiFiManager`、`WebServer`、`ESPmDNS`、`DNSServer`。
   - 开机不再搜索/连接 WiFi，也不再开热点，启动更快、功耗更低。
   - 不占 2.4G 信道，不会和家里的 WiFi/蓝牙抢资源。
2. **配置改走 USB 串口**
   - 设备本来就用 USB 连接电脑，串口是现成的，不需要额外硬件。
   - 所有原来网页里的功能都保留：宏按键、键盘映射、自定义快捷键、
     双击/长按、编码器、声音、恢复出厂、状态查看。
3. **配置界面搬到电脑上**
   - `config-tool.html` 使用浏览器自带的 **Web Serial** 直接和 USB 串口通信。
   - 原生 USB 不需要装驱动；CH340 / CP2102 需要先装对应驱动（见下文）。
   - 不需要装上位机、不需要联网（v4 的 `pc-agent.py` 也是可选工具）。
4. **顺手修了两个小问题**
   - `! @ # : " ?` 等需要 Shift 的符号现在能正确输出。
   - 删除自定义快捷键时，双击/长按里对它的引用也会一起清掉，不会留下“空动作”。
5. **v3.0.0 新增**：设备锁定 `LOCK`、原生鼠标滚轮、键盘映射支持内置动作 / 自定义快捷键 / 双击长按、
   手柄按键可重映射、编码器新增 3 种动作、布局总览、预设模板、演示模式、界面版本切换、macOS 适配。

---

## 3. 烧录（最重要的一步）

这一版固件同时使用 **TinyUSB HID**（键盘/手柄）和 **USB 串口配置**，
所以 Arduino IDE 的 USB 选项必须配套，否则会出现“HID 能用，但没有 COM 口”。

### 3.0 第一次使用：装好 Arduino IDE、开发板包和串口驱动

> **第一次用 Arduino IDE 连 ESP32，常见现象：**
>
> - `工具 → 开发板` 里找不到 `ESP32S3 Dev Module`
> - `工具 → 端口` 是灰的，或者只有 `COM1`
> - 设备管理器里有黄色感叹号 / “未知设备”
>
> 这通常不是固件问题，而是电脑还缺 **ESP32 开发板支持包** 或
> **USB 转串口驱动**。已经装好环境、能看到 `COMx` 的可以跳到 3.1。

#### 3.0.1 安装 Arduino IDE

- 从官网下载并安装 **Arduino IDE 2.x**：
  <https://www.arduino.cc/en/software>
- Windows 64 位可直接下载安装包：
  <https://downloads.arduino.cc/arduino-ide/arduino-ide_latest_Windows_64bit.exe>
- Windows 安装过程中如果询问是否安装驱动，选择允许。
- **不需要额外安装“串口调试助手”**。Arduino IDE 自带串口监视器，
  后面的 `PING` 验证就用它。
- 建议使用 Arduino IDE 2.x；1.8.x 也能用，但界面和菜单名称略有不同。

#### 3.0.2 安装 ESP32 开发板支持包

1. 打开 Arduino IDE → **File → Preferences**。
2. 在 **Additional boards manager URLs** 里填入：

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. 打开 **Tools → Board → Boards Manager**。
4. 搜索 `esp32`，安装 **ESP32 by Espressif Systems**。
5. 建议使用 **3.3.x**（本项目在 3.3.11 上构建）。

安装完成后，`Tools → Board` 里才会出现 **ESP32S3 Dev Module**。

> **v4.0.0 起（含 v5.2.0）还必须安装 LovyanGFX 库：**
>
> 1. Arduino IDE 左侧 **库管理器（Library Manager）** 或菜单 **Tools → Manage Libraries…**。
> 2. 搜索 `LovyanGFX`，安装 **LovyanGFX by lovyan03**（本项目在 **v1.2.28** 上构建；不安装会报 `LovyanGFX.hpp: No such file or directory`）。
> 3. 手动安装：从 <https://github.com/lovyan03/LovyanGFX> 下载 ZIP，用 **Sketch → Include Library → Add .ZIP Library…** 导入。
> 4. 装好后重新打开 `ESP32-S3-MacroPad.ino` 再编译。

> **如果 Board 菜单里没有 ESP32S3：**
>
> - 确认 URL 拼写正确，并且已经点了 OK
> - 确认 Boards Manager 里的 ESP32 包安装完成（不是只下载了一半）
> - 重启 Arduino IDE
> - 网络不好时多试几次，或使用 Espressif 官方离线包

#### 3.0.3 安装 USB 转串口驱动（关键）

不同板子需要的驱动不同，**直接点下面的链接下载**：

| 板子类型 | 设备管理器里的名字 | 驱动下载 |
| --- | --- | --- |
| **原生 USB**（ESP32-S3 直连） | `USB 串行设备 (COMx)` | Windows 10/11 免驱，无需下载 |
| **CH340**（UART 口） | `USB-SERIAL CH340 (COMx)` | [CH341SER.EXE](https://www.wch.cn/downloads/CH341SER_EXE.html) |
| **CP2102**（UART 口） | `Silicon Labs CP210x (COMx)` | [CP210x Universal Windows Driver.zip](https://www.silabs.com/documents/public/software/CP210x_Universal_Windows_Driver.zip) |

> **原生 USB 板注意：** 烧录前可能只显示 `USB JTAG/serial debug unit`，
> 甚至没有 `COMx`；烧录本固件并启用 `USB CDC On Boot` 后，
> 才会出现 `USB 串行设备 (COMx)`。这是正常现象，不一定代表驱动有问题。

- **CH340 驱动（Windows）**：<https://www.wch.cn/downloads/CH341SER_EXE.html>
  - 打开页面点 **下载**，得到 `CH341SER.EXE`，双击安装即可（CH340 / CH341 通用）。
  - 英文站备用：<https://www.wch-ic.com/downloads/CH341SER_EXE.html>
- **CP210x 驱动（Windows）**：<https://www.silabs.com/documents/public/software/CP210x_Universal_Windows_Driver.zip>
  - 解压后运行 `CP210xVCPInstaller_x64.exe`。
  - 官方页面（含 macOS / Linux 版本）：<https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers>
- 安装驱动后**拔插一次 USB**，再打开设备管理器确认。

> **Linux / macOS 用户：**
>
> - Linux 需要把当前用户加入 `dialout` 组：
>   `sudo usermod -aG dialout $USER`，然后重新登录。
> - macOS 的 CH340 / CP210x 也需要安装对应驱动；
>   原生 USB 板通常免驱。
>   - CH340：<https://www.wch.cn/downloads/CH34XSER_MAC_ZIP.html>
>   - CP210x：同上 Silicon Labs 官方页面里的 macOS 版本。
> - 浏览器仍然使用 Chrome / Edge（或 Chromium）。

如何判断：

1. 右键“开始” → **设备管理器**。
2. 展开 **端口 (COM 和 LPT)**：
   - 有 `COMx`，名字如上 → 驱动正常
   - 显示“未知设备”“USB2.0-Serial”或带黄色感叹号 → 先装驱动
   - 只有 `COM1` → ESP32 还没有枚举出来
3. **不要选 `COM1`**，那是主板自带串口，不是 ESP32。

> **装完驱动仍然没有 `COMx`：**
>
> 1. 换一根确认能传数据的 USB 线（不是纯充电线）。
> 2. 换一个 USB 口，优先插主板后置 USB 口。
> 3. 按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**，
>    看是否出现下载模式端口。
> 4. 双口板确认插的是正确的口：原生 `USB` 口或 `UART/COM` 口，
>    具体见 3.2。

#### 3.0.4 选择开发板和端口

- **Board**：`ESP32S3 Dev Module`
- **Port**：设备对应的 `COMx`

如果 Port 菜单是灰的或为空，回到 3.0.3 检查驱动和 USB 线。

#### 3.0.5 第一次编译和上传

1. 按 3.1 检查 USB Mode 和 USB CDC On Boot。
2. 点击上传。
3. 第一次编译可能需要几分钟，属于正常现象。
4. 成功标志：`Hash of data verified`、`Hard resetting via RTS pin...`。
5. 失败时：
   - 按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**，再上传
   - 把 **Upload Speed** 从 `921600` 降到 `115200`
   - 关闭串口监视器、配置工具网页等占用串口的程序

#### 3.0.6 首次检查清单

- [ ] 已安装 Arduino IDE 2.x
- [ ] 已安装 **ESP32 by Espressif Systems**（3.3.x）
- [ ] 已安装 **LovyanGFX** 库（v4 / v5 必需；v1.2.28 验证）
- [ ] CH340 / CP2102 板已安装对应驱动
- [ ] 使用的是 **USB 数据线**，不是纯充电线
- [ ] 设备管理器能看到 `COMx`
- [ ] Board 选的是 `ESP32S3 Dev Module`
- [ ] Port 选的是设备的 `COMx`
- [ ] `USB Mode = USB-OTG (TinyUSB)`
- [ ] `USB CDC On Boot = Enabled`
- [ ] `PSRAM = OPI PSRAM`（N16R8 / N8R8 等 8MB Octal PSRAM 模组；无 PSRAM 模组保持 `Disabled`）
- [ ] `Partition Scheme = Huge APP (3MB No OTA/1MB SPIFFS)`（v5.0.0+ 必需；固件约 1.38MB，默认分区放不下）
- [ ] 上传成功
- [ ] 串口监视器发 `PING` 能返回 `PONG`（接了屏幕再发 `DISP?` 看 `present` 是否为 `true`、`pages` 是否为 6；发 `INFO?` 看 `protocol:5`；发 `WIFI?` 看 WiFi 状态）

### 3.1 必选的板子设置

Arduino IDE → **Tools** 菜单：

| 选项 | 必须选择 | 说明 |
| --- | --- | --- |
| Board | **ESP32S3 Dev Module** | 按你的实际板型选择对应的 S3 型号 |
| **USB Mode** | **USB-OTG (TinyUSB)** | 这套固件的 HID 基于 TinyUSB；选错会没有 COM 口 |
| **USB CDC On Boot** | **Enabled** | 让同一个 USB 口额外出现配置串口 |
| Upload Speed | 921600（不稳定就改 115200） | 上传失败时优先降到 115200 |
| Flash Size | 4MB（按板子实际容量） | 不要选超过实际 Flash 的容量 |
| **Partition Scheme** | **Huge APP (3MB No OTA/1MB SPIFFS)** | **v5.0.0+ 必需**：固件约 1.38MB（含 LovyanGFX、`efontCN_12` 中文字库、WiFi / HTTP / NTP / UDP 游戏遥测），默认 1.25MB 应用分区会报 `Sketch too big`；v4 固件约 502KB 也兼容 |
| **PSRAM** | **OPI PSRAM**（N16R8 / N8R8 等 8MB Octal PSRAM 模组）；无 PSRAM 模组保持 `Disabled` | v4 / v5 屏幕离屏画布约 40KB 优先放 PSRAM；选错可能反复重启或屏幕不亮 |

> **关键：必须同时满足**
>
> - `USB Mode = USB-OTG (TinyUSB)`
> - `USB CDC On Boot = Enabled`
>
> 只开 CDC、但 USB Mode 还是 `Hardware CDC and JTAG`，
> 典型现象就是：**设备管理器里有 HID 键盘/手柄，但没有 COM 口。**
>
> 反过来，**单 USB 口板子**只选 TinyUSB、CDC 设成 Disabled，
> 则只有 HID，也没有 COM 口。

> **v4.0.0 起（含 v5.2.0）额外要求**
>
> - 已安装 **LovyanGFX by lovyan03** 库（本项目在 v1.2.28 验证），否则编译报 `LovyanGFX.hpp: No such file or directory`。
>   v5 的中文字库（`efontCN_12`，约 213KB Flash）也来自 LovyanGFX。
> - N16R8 / N8R8 等 8MB Octal PSRAM 模组必须选 **`PSRAM = OPI PSRAM`**（命令行对应的 FQBN 选项是 `PSRAM=opi`）。
> - **v5.0.0+ 必须把 `Partition Scheme` 设为 `Huge APP (3MB No OTA/1MB SPIFFS)`**（命令行 `PartitionScheme=huge_app`）：
>   v5.2.0 编译结果约 **1,378,427 字节（3MB 分区的 43%）** + 92,796 字节全局变量（28%）；
>   默认分区应用区上限只有 1,310,720 字节，会报 `Sketch too big`（约 105%）。
> - 命令行编译等价于：
>   `arduino-cli compile -b "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=huge_app" ...`
> - 不接屏幕、或模组没有 PSRAM 也能运行：离屏画布会回退内部 RAM，再不行就直接绘制到屏幕。
> - WiFi 使用 ESP32-S3 模组内置天线（2.4GHz），不需要额外接线或外置天线引脚。

> **这些选项不会自动跟着固件走**：换电脑、重新选开发板、或打开另一个
> Arduino 项目后，都要重新检查一遍 USB Mode、USB CDC On Boot、PSRAM 和 Partition Scheme。
>
> 想核对上次编译到底用了什么：打开 Arduino 构建目录里的
> `build.options.json`，看 `USBMode=default`（TinyUSB）还是
> `USBMode=hwcdc`（Hardware CDC and JTAG）、`PSRAM=opi`（N16R8 / N8R8），
> 以及 `PartitionScheme=huge_app`（3MB 应用分区）。

### 3.2 单 USB 口 / 双 USB 口怎么接

- **只有一个 USB 口**（ESP32-S3 原生 USB）：
  按 3.1 设置，HID 和 COM 口会同时出现在这一个口上。
- **板子上有 `USB` 和 `UART/COM` 两个口**（带 CH340/CP2102）：
  - 想用原生 `USB` 口配置：`USB Mode = USB-OTG (TinyUSB)`，
    `USB CDC On Boot = Enabled`，插 `USB` 口。
  - 想用 `UART/COM` 口配置：`USB Mode = USB-OTG (TinyUSB)`，
    `USB CDC On Boot = Disabled`，插 `UART/COM` 口。
  - 无论哪种，**不要**把 `USB Mode` 选成 `Hardware CDC and JTAG`。

> 不确定板子有没有 CH340/CP2102：看设备管理器。
> 有 `USB-SERIAL CH340` 或 `CP210x` 就是 UART 板；只有
> `USB 串行设备` 就是原生 USB。

### 3.3 上传步骤

1. **先关闭**配置工具网页、Arduino 串口监视器、Windows 辅助程序。
   COM 口是独占的，上传时被占用会失败。
2. 用 Arduino IDE 打开 `firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino`。
3. 按 3.1 检查 Tools 设置。
4. 选择设备当前的 COM 口，点击上传。
5. 看到 `Hash of data verified`、`Hard resetting via RTS pin...` 即上传成功。
6. 拔插一次 USB，等待设备重新枚举。

> **上传时找不到端口 / 端口消失？**
>
> 1. 按住 **BOOT** 不放
> 2. 点一下 **RESET**
> 3. 松开 **BOOT**
> 4. 这时会出现一个下载模式端口，选中它上传
> 5. 上传完成后按一下 **RESET**

### 3.4 烧录成功的判断

设备管理器 → **端口 (COM 和 LPT)** 里必须出现：

- 原生 USB 板：`USB 串行设备 (COMx)`
- CH340 板：`USB-SERIAL CH340 (COMx)`
- CP2102 板：`Silicon Labs CP210x (COMx)`

同时，键盘/人体学输入设备里仍然有 HID 键盘和手柄。

**只有 HID、没有 COMx，就是 3.1 的 USB 设置不对，需要重新烧录。**

### 3.5 刷固件不会清配置

按键映射、自定义快捷键、声音设置都保存在 NVS 里，
正常烧录 `ESP32-S3-MacroPad.ino` 不会清空；只有执行“恢复出厂”才会重置。

屏幕、WiFi 与系统开关也保存在同一个 `"macropad"` 命名空间里：

- v4.0.0 屏幕键：`dispPage`（0–4）/ `dispAuto` / `dispBright`；v5.1.0 的「游戏模式」页不写入 NVS（`dispPage` 始终保存普通页 0–4，进入手柄模式自动显示游戏页、离开时恢复上次普通页）；
- v5.0.0 网络与系统键：`wifiOn` / `wifiSsid` / `wifiPass` / `wxOn` / `wxCity` / `wxLat` / `wxLon` /
  `wxInterval`（5–120，默认 15）/ `tz`（默认 `CST-8`）/ `ledOn` / `bootAnim`（v5.1.0 未新增 NVS 键）。

升级 / 重刷固件会保留；执行 `FACTORY` 恢复出厂（或系统菜单“恢复出厂设置”）会执行 `prefs.clear()` 清除全部键并重启：
WiFi 账号密码、在线天气、屏幕页面 / 亮度 / 轮播、开机动画、LED 开关都会回到默认值，WiFi 需要重新配置。
从 v3 / v2 升级到 v4 / v5 时已有按键配置自动保留；回滚到旧固件时这些新增键会被旧固件忽略（不会被清掉）。

---

## 4. 硬件接线

完整版（含 BOM、装配顺序、故障速查、GPIO 禁忌）见 **`wiring.zh-CN.md`**。
这里给出最关键的接线表，照此接线即可。

### 4.1 引脚表

| 功能 | GPIO | 接线 | 有效电平 |
| --- | --- | --- | --- |
| 按键 K1–K10 | **4, 5, 6, 7, 15, 16, 17, 18, 12, 13** | 一端接 GPIO，另一端接 GND | 低（内部上拉） |
| 模式：宏按键 | **8** | 开关打到 GND | 低 |
| 模式：手柄 | **9** | 开关打到 GND | 低 |
| LED：宏按键 | **10** | GPIO → 220–330Ω → LED → GND | 高 |
| LED：手柄 | **11** | GPIO → 220–330Ω → LED → GND | 高 |
| 蜂鸣器 | **21** | 无源蜂鸣器 → GND | — |
| 编码器 A / CLK | **2** | 编码器 A 脚 | 低 |
| 编码器 B / DT | **3** | 编码器 B 脚 | 低 |
| 编码器公共端 | — | GND | — |
| 编码器按键 | **14** | 按键一脚，另一脚接 GND | 低 |
| TFT SCL / SCK | **39** | 接模块 `SCL`/`SCK`（SPI 时钟） | — |
| TFT SDA / MOSI | **40** | 接模块 `SDA`/`MOSI`（SPI 数据） | — |
| TFT CS | **41** | 接模块 `CS`（片选） | 低 |
| TFT DC / RS | **42** | 接模块 `DC`/`RS` | — |
| TFT RES / RST | **47** | 接模块 `RES`/`RST` | 低 |
| TFT BLK / LED | **1** | 接模块 `BLK`（背光 PWM 调光）；BLK 直接接 3V3 时把 `TFT_BL_PIN` 改为 `-1` | 高 |
| TFT 电源 | 3V3 / GND | 模块 `VCC` 接 **3.3V**（不要接 5V），`GND` 接 GND | — |

> 所有按键、模式开关、编码器按键都是 **一端接 GPIO、一端接 GND**，
> 固件使用内部上拉，**不要外接上拉到 3.3V**。按下 = 低电平。
>
> TFT 屏幕（v4.0.0+ / v5.2.0，可选）的接线细节与微调宏见 4.6；不接屏幕固件照常工作。
> v5.0.0+ 的 WiFi 使用模组内置天线（2.4GHz），不需要额外接线，也不占用任何 GPIO；v5.1.0+ 的游戏模式仪表复用同一 WiFi 与 TFT，无需额外接线。

### 4.2 模式开关（三档）

用一个 **单刀三掷、中间断开** 的开关（`ON-OFF-ON`）：

```
开关公共端 → GND
档位 1     → GPIO8   （宏按键）
档位 2     → 悬空    （键盘映射 NEUTRAL）
档位 3     → GPIO9   （手柄）
```

| GPIO8 | GPIO9 | 模式 | LED10 | LED11 |
| --- | --- | --- | --- | --- |
| LOW | HIGH | 宏按键 | 亮 | 灭 |
| HIGH | LOW | 手柄 | 灭 | 亮 |
| HIGH | HIGH | 键盘映射 | 亮 | 亮 |
| LOW | LOW | **接线错误** | 亮 | 亮 |

两个都低是错误状态；正常三档开关不会出现。

### 4.3 编码器

- **裸 EC11（5 脚）**：A→GPIO2，B→GPIO3，C（公共端）→GND，
  按键两脚分别→GPIO14 和 GND。
- **KY-040 模块**：`VCC`→3V3，`GND`→GND，`CLK`→GPIO2，
  `DT`→GPIO3，`SW`→GPIO14。
- 旋转方向相反时，对调 A/B 两根线即可。
- 固件按 **4 次电平跳变 = 1 格** 计算，适用于常见 EC11 编码器。

### 4.4 LED 与蜂鸣器

- LED 高电平点亮：`GPIO10/11 → 220–330Ω → LED 正极 → 负极 → GND`。
  必须串电阻，不能直接接 GPIO。
- 蜂鸣器用 **无源** 蜂鸣器：正极→GPIO21，负极→GND。
  需要更大音量时用 NPN 三极管扩流，见 `wiring.zh-CN.md`。

### 4.5 绝对不要用的引脚

- **GPIO19 / GPIO20**：ESP32-S3 原生 USB 的 D− / D+，接外设会导致 USB 失效。
- **GPIO26–GPIO32**：多数模组用于 SPI Flash / PSRAM。
- **GPIO33–GPIO37**：N16R8 / N8R8 等 8MB Octal PSRAM 模组被 Octal PSRAM 占用，不要接外设（v4.0.0+ 的 TFT 引脚已避开）。
- **GPIO0**：BOOT 启动模式，不要接外设。
- **GPIO45 / GPIO46**：启动 strapping 引脚，不建议接外设。
- **GPIO3**：本工程用作编码器 B 相，同时是 strapping 引脚；
  正常使用没问题，但**上电/复位瞬间不要按住编码器或让 DT 持续拉低**。
- **GPIO1、GPIO39–GPIO42、GPIO47**：v4.0.0 / v5.x 用于 TFT 屏幕（BLK / SCL / MOSI / CS / DC / RST），接屏幕后不要再接其他外设。

> 接线前先拔掉 USB，接完用万用表确认 3V3 与 GND 没有短路，再上电。

### 4.6 ST7735S TFT 接线与微调宏（v4.0.0+ / v5.2.0）

1.8 寸 ST7735S SPI TFT 模块（128×160，8 脚：`GND` / `VCC` / `SCL` / `SDA` / `RES` / `DC` / `CS` / `BLK`）按 4.1 节表格接线：

```
GND → GND       VCC → 3V3（切勿接 5V）    SCL → GPIO39    SDA → GPIO40
CS  → GPIO41    DC  → GPIO42              RES → GPIO47    BLK → GPIO1
```

- 固件默认横屏 **160×128**（`TFT_ROTATION 1`），使用 SPI2 + DMA，3 线 SPI（模块没有 MISO，不需要接）。
- `BLK` 不想占用 GPIO1 时可直接接 **3V3**（背光常亮最亮），并把固件里的 `TFT_BL_PIN` 改成 **`-1`**。
- 杜邦线尽量短（≤ 15cm）；线太长可能出现花屏、颜色错乱或偶发不亮。
- 不接屏幕固件照常工作：`DISP?` 返回 `"present":false`，其余功能不受影响。
- v5.0.0+ 的 6 页中文界面（含仅手柄模式的游戏模式）、系统菜单与开机动画在相同接线、相同初始化下工作；只需额外把 `Partition Scheme` 设为 `Huge APP`（见 3.1）。

不同批次模块的方向、颜色、反相可能不同，出现以下现象时改固件开头的宏后重新编译烧录：

| 宏 | 默认值 | 现象 → 修改 |
| --- | --- | --- |
| `TFT_ROTATION` | `1` | 画面上下颠倒 / 竖屏 → 改成 `3`（或 `0` / `2`） |
| `TFT_INVERT_COLOR` | `0` | 颜色反相（黑底变白底、像底片）→ 改成 `1` |
| `TFT_RGB_ORDER` | `0` | 红色和蓝色互换 → 改成 `1` |
| `TFT_OFFSET_X` | `0` | 边缘花屏 / 水平错位 → 微调（常见 `0` 或 `2`） |
| `TFT_OFFSET_Y` | `0` | 垂直错位 → 微调（常见 `0` 或 `1`） |

详细接线图、BOM、装配顺序与 TFT 故障速查见 `wiring.zh-CN.md` 第 8、13 节。

---

## 5. 屏幕显示、系统菜单、设备端 WiFi、游戏中心与电脑端 pc-agent.py（v5.3.0）

### 5.1 屏幕 6 个页面与中文界面

| 页 | 名称 | 显示内容 | 数据来源 |
| --- | --- | --- | --- |
| 0 | 设备概览（STATUS） | 当前模式与锁定状态、运行时间、键帽实时高亮、编码器动作卡片、WiFi / 天气开关 | 固件自身（离线即可用） |
| 1 | 主机监控（PC） | CPU / 内存 / GPU 占用、CPU / GPU 温度、网络上下行、CPU 频率、数据年龄 | `pc-agent.py` 发送的 `PC ...` 命令 |
| 2 | 天气信息（WEATHER） | 城市、天气图标与描述、当前温度、最高 / 最低温、湿度、风速、AQI 等级 + PM2.5、数据来源、数据年龄 | 设备端 WiFi 在线获取（Open-Meteo）或 `pc-agent.py` 的 `WEA ...` |
| 3 | 动态屏保（ANIM） | **纯全屏展示，无标题、无页码**；6 个内置动画（代码雨 01 / 磁盘编译 02 / 霓虹示波 03 / 黑洞视界 04 / 霓虹弹球 05 / 智能之眼 06，30 fps）；收到自定义帧后全屏显示推送的 GIF / 静态图片 | 固件内置 / 配置工具“动态屏保”卡片或 `pc-agent.py --gif` 的 `ANIMSTREAM`；屏保页长按直接选动画 |
| 4 | 网络信息（NET） | WiFi 状态 / SSID / IP / 信号强度与质量、NTP 本地时间、天气来源、AQI / PM2.5 | 固件自身（WiFi / NTP / 在线天气） |
| 5 | 游戏中心（GAME） | **仅手柄（GAMEPAD）模式可用**：DiRT Rally 2.0 / 欧卡2（ETS2）/ CS2 三选一，双击切换游戏、长按退出回到最近普通页 | DiRT：UDP 20778；欧卡2 / CS2：`pc-agent.py` 桥接后发到 UDP 20779 |
| 6 | 音乐中心（MUSIC，v5.5 3 样式） | 流光唱片 / 沉浸歌词 / 霓虹电台 3 种播放器样式；歌名 / 歌手、三行歌词（当前行高亮）、进度条与已播放 / 总时长；等待界面区分在线 / 离线 / 无 WiFi | `pc-agent.py` 音乐桥（Windows SMTC + 酷狗只读内存时间轴 + 网易云 LRC）→ UDP 20780 |
| 7 | 时钟中心（CLOCK，v5.5 4 表盘） | 流光极简 / 霓虹矩阵 / 经典腕表 / 巨幕秒数；常显日期、星期、秒级时间、农历、节假日；长按进入时钟设置，秒表 / 倒计时为独立全屏动画界面（倒计时有漏斗 + 进度圆环） | 设备 NTP 本地时间 + 内置 2020–2045 农历表；秒表 / 倒计时 / 蜂鸣由固件本地运行 |

**v5.5.0 操作速查（当前模式长按）：**
- **动态屏保页长按** → 打开 6 个内置动画选择器（2×3 卡片）：旋转选择、短按播放并回到屏保、长按返回（不清自定义帧）。选择内置动画会清除自定义帧。
- **时钟中心长按** → 打开「时钟设置」：表盘样式（短按循环 4 种）、倒计时（进入全屏漏斗 + 圆环，运行中）、秒表（进入全屏计时界面）、倒计时时长（旋转 ±1 分钟 1–180，短按保存 / 长按取消）、秒表归零、计时蜂鸣、全部设置、退出。倒计时 / 秒表界面内**单击暂停 / 继续，长按退回时钟表盘**。
- **音乐中心长按** → 打开「音乐设置」：「播放器样式」短按循环 流光唱片 → 沉浸歌词 → 霓虹电台（写入 NVS `musicStyle`，立即重绘）；也可 `MUSIC style=0..2|next|prev`。
- **设备概览 / 主机监控 / 天气信息 / 网络信息长按** → 进入对应页面设置（显示页面、自动轮播、亮度、天气开关 / 立即刷新、WiFi 开关等），末项「全部设置」进入完整系统菜单。
- **游戏中心长按** → 仍为退出游戏页回到最近普通页；页内双击切换游戏。
- 完整系统菜单共 20 项（显示页面 / 自动轮播 / 背光亮度 / WiFi / 在线天气 / 立即刷新天气 / 开机动画 / 按键声音 / LED / 动态屏保 / 表盘样式 / 计时蜂鸣 / 秒表 / 秒表归零 / 倒计时 / 倒计时时长 / 播放器样式 / 清除自定义动画 / 恢复出厂设置 / 退出）。

**酷狗音乐进度 / 歌词（v5.5.0）**：酷狗 20.1.x 的 SMTC 时间轴恒为 0；`pc-agent.py` 在检测到当前 SMTC 来源为 `KuGou.exe` 时，会以只读方式打开同时加载了 `kgplayer.dll` 与 `kugou.dll` 的酷狗进程，按公开的特征码方案定位播放器对象并读取播放位置 / 总时长（+0x40 / +0xF8，100ns 单位），不写入、不注入。若酷狗或 pc-agent 以管理员身份运行导致无法读取，则自动回退到 SMTC（歌词不滚动）；可在 pc-agent 日志看到「酷狗时间轴：已通过只读内存读取播放进度 / 总时长」。

**设备 IP 自动同步（v5.5.0）**：pc-agent 通过 USB 串口 `WIFI?` 获取设备当前 IP（共享串口模式约每 15 秒刷新；IP 变化时立即更新），ETS2 / CS2 / 音乐 UDP 直接发往最新 IP；同时自动更新 DiRT Rally 2.0 的 `hardware_settings_config.xml` 中 `<udp ... port="20778">` 的 `ip` 与 `enabled`，并每 20 秒复核一次（游戏退出可能把配置写回旧 IP）。DiRT 在启动时读取配置，若游戏已在运行请重启游戏；也建议在路由器为设备 MAC 设置 DHCP 静态地址保留以彻底固定 IP。

- **全中文 12px 界面（v5.2.0 深色霓虹卡片风重设计）**：使用 LovyanGFX 内置 `efontCN_12` 中文字库（约 213KB Flash；ASCII 约 6px、汉字约 12px）；
  所有文字用 `fitUtf8()` 按列宽做 UTF-8 安全截断，不会把汉字截成半个。页码显示为 `n/6`（游戏页为 `6/6`）。
  全屏采用深蓝渐变背景（`drawBackdrop`）、圆角卡片 / 主题色竖条卡片（`drawCard` / `drawCardGlow`）、
  圆角渐变进度条（`drawBar`）、深色顶栏 + 主题色图标徽章 + 渐隐彩线 + 页码胶囊（`drawHeader`）与底部药丸提示（`drawHintCenter`）；
  设备状态 / 电脑状态 / 天气 / 网络信息 / 启动画面 / 系统菜单 / 游戏仪表均已重新排版。
- **动画流畅度（v5.2.0）**：ST7735S SPI 写时钟 27MHz → **40MHz**（固件开头宏 `TFT_SPI_WRITE_HZ`，默认 `40000000`；若模块线长花屏可改回 `27000000`）；
  动画页与游戏模式页重绘约 **30 fps**（内置动画 15→30 fps，游戏页 25→30 fps）。
- **5 个内置动画（v5.3.0）**：`0` 黑客代码雨 01（20 列 × 13 行 `0/1` 字符按各自速度与拖尾下落）；`1` **代码编译 02**（终端逐行打出 `gcc -O2 -Wall` 编译日志、`warn` 黄色警告、`[ OK ] build finished`、进度条百分比与闪烁“编译成功”，9 秒循环）；`2` 霓虹波形 03（网格 + 双频正弦波 + 扫描线）；`3` 星际穿越 04（74 颗星拖尾飞行）；`4` 霓虹弹球 05（6 球带残影弹跳）。
  未收到自定义帧时播放所选内置动画；收到自定义帧后优先显示自定义帧。可在系统菜单“内置动画”（短按循环切换，同时清除自定义帧）、配置工具“应用内置动画”或 `ANIM preset=0..4|next|prev` 切换并保存 NVS `animPreset`。
- **开机画面（v5.2.0 重设计）**：深蓝渐变背景 + 霓虹顶 / 底线 + 品牌卡片（`ESP32-S3` 徽标、`宏键盘 · 三模控制器`、`V5.2.0` 蓝色版本胶囊、`ST7735S 160X128  LovyanGFX`）+ 药丸状态栏 + 圆角渐变进度条，随后播放约 5 秒开机动画（见 5.3）；
  未接屏幕或初始化失败时其余功能不受影响。
- **不运行 `pc-agent.py` 且未配置 WiFi 时**：电脑状态页显示等待提示，天气页无数据时显示等待提示，动画页播放内置动画；
  设备状态页与网络信息页照常显示（网络信息页会提示 WiFi 未配置 / 已关闭）。WiFi 与在线天气见 5.2，游戏模式见 5.4。
- **切页方式（v5.1.0；v5.3 游戏页手势调整）**：
  - **普通页双击编码器中间按键**（两次短按间隔 ≤ 0.32 秒）：切换到下一个可用页面；写入 NVS（`dispPage` 只存普通页）并主动上报事件 `DISP:PAGE=n`。
    手柄模式下可用页面为 0–5（含游戏页），其他模式自动跳过游戏页（仅 0–4）。
  - **游戏页（手柄模式且第 6 页）双击编码器**：v5.3 改为**切换当前游戏**（`DiRT Rally 2.0 → 欧卡2 → CS2 → DiRT`，写入 NVS `gameSel` 并上报 `GAME:SEL=n`），不再翻页。
  - **普通页长按编码器 ≥ 0.65 秒**：打开屏幕**系统菜单**；在菜单里选“显示页面” → 旋转选择可用页面 → 短按确认（同样写入 NVS 并上报 `DISP:PAGE=n`）；长按返回不切换。
    手柄模式下列表有 6 项（含“游戏模式”），其他模式只有 5 项，无法选中游戏页。
  - **游戏页长按编码器 ≥ 0.65 秒**：v5.3 改为**退出游戏页**，自动回到最近一次普通页（`lastNormalPage`，上报 `DISP:PAGE=n`），不打开系统菜单；回到普通页后长按即可打开系统菜单。重新进入游戏页可在手柄模式下双击循环页面或菜单“显示页面”选择。
  - **短按编码器**：执行原来的配置动作，但会先等待约 0.32 秒双击窗口（期间没有第二下才执行）；长按会取消挂起的单击动作。
    菜单内短按立即确认 / 执行、长按立即返回 / 取消，不做双击判定；菜单内编码器不产生 HID 输出。
  - 串口命令：`DISP page=next` / `DISP page=prev`（跳过当前模式下不可用的页面），或直接 `DISP page=0..5` / `status|pc|weather|anim|net|game`
    （`DISP` 命令不上报 `DISP:PAGE` 事件，配置工具通过 `DISP?` 刷新）；`page=game` / `page=5` 仅在**手柄模式**下有效，
    其他模式返回 `ERR:game only in gamepad`。
  - 配置工具“屏幕显示”卡片可选择 0–5 页（5 游戏模式旧固件置灰、真实设备非手柄模式时拒绝应用），并监听 `DISP:PAGE` 事件同步当前页。
- **手柄模式自动显示游戏页**：模式开关拨到 GAMEPAD 时屏幕自动切到「游戏模式」（不写入 NVS）；手柄模式下仍可双击 / 菜单切到其他页面再切回；
  离开手柄模式时若正在游戏页，自动回到进入前的普通页。游戏页在宏模式 / 键盘映射模式下不会出现。
- **8 秒自动轮播**：默认关闭；可在系统菜单“自动轮播”、配置工具“屏幕显示”卡片勾选，或发 `DISP auto=1` 开启。
  开启后每 8 秒自动切到下一个可用页面（普通模式 5 页循环；手柄模式含游戏页 6 页循环，如只想看游戏仪表请关闭自动轮播）；
  **二进制推流动画期间或系统菜单打开期间暂停**；自动切页不写回 NVS（固定切页才持久化）。
- **背光亮度 0–100**：默认 80，可在系统菜单“背光亮度”编辑（旋转 ±5 实时预览，短按保存，长按取消并恢复原值），
  也可用配置工具滑杆或 `DISP bright=60` 调整；调到 0 时背光 PWM 占空比为 0，屏幕可能完全看不见。
  `BLK` 直接接 3V3 且 `TFT_BL_PIN=-1` 时不可调光。
- **设置保存**：NVS `"macropad"` 命名空间的 `dispPage`（0–4 普通页；游戏页不写入，进入手柄模式自动显示）、`dispAuto`（bool）、`dispBright`（0–100）、v5.3 `animPreset`（内置动画 0–4，默认 0）、`gameSel`（游戏中心当前游戏 0–2，默认 0=DiRT）；
  `FACTORY` / 菜单“恢复出厂设置”会清除并回到默认值（第 0 页、亮度 80、不自动轮播、代码雨、DiRT）。
- **状态查看**：串口发 `DISP?`，返回是否检测到屏幕（`present`）、当前页 / 页名（`status|pc|weather|anim|net|game`）、自动轮播、亮度、
  离屏画布与 PSRAM、是否收到电脑状态 / 天气 / 自定义动画、推流状态、收帧数与丢帧数、`game`（当前所选游戏遥测是否新鲜）、v5.3 追加 `gameSel/gameName/gameDirt/gameEts2/gameCs2/animPreset/animName`，
  以及 `wifi`（`off|noconfig|connecting|connected|failed`）、`wx`、`menu`（系统菜单是否打开）、`tz`、`time`（本地时间，未校时为空串）。完整字段见第 8 节。

### 5.2 设备端 WiFi、在线天气与 NTP 校时（v5.0.0+）

v5.0.0+ 的 WiFi **只用于设备端在线数据**（天气 / 空气质量 / NTP 校时；v5.1.0 起另用于接收 DiRT Rally 2.0 UDP 遥测），
不会启动 HTTP 服务器；配置仍走 USB 串口。不配置 WiFi 时设备照常作为离线键盘 / 手柄使用（游戏页显示“WiFi 未连接”等待画面）。
WiFi 使用模组内置天线（2.4GHz），不需要额外接线。

#### 首次配置（配置工具“设备 / 备份”页 → “WiFi 与在线数据”卡片）

1. **WiFi 名称（SSID）**：直接输入，或点 **“扫描附近 WiFi”** 从列表选择（扫描阻塞约 2–4 秒，最多列出 24 个按信号强度排序的网络；
   选择后自动填入 SSID 并把光标移到密码框）。SSID 最多 32 字节。
2. **WiFi 密码**：最多 64 字节，密码只写不读（设备 `WIFI?` 永不回传密码，页面密码框始终为空）。
   - 首次配置（或勾选 **“清除密码（开放网络 / 不再使用已保存密码）”**）：必须填写密码，或保持留空并勾选“清除密码”以连接开放网络。
   - 已保存过网络、**SSID 不变**且密码留空（未勾选清除）：保留设备上已保存的密码。
   - 已保存过网络、**SSID 改变**且密码留空（未勾选清除）：拒绝提交并提示输入密码或勾选“清除密码”，避免误把空密码发给新网络。
   - 勾选“清除密码”的同时又输入了密码：拒绝提交并提示。
3. **城市 / 纬度 / 经度**：
   - 城市用于地理编码与屏幕显示（可为中文，例如 `北京`，最多 32 字节）；不填城市且无经纬度时，天气默认显示“当前位置”。
   - 同时填写**纬度**与**经度**（严格十进制，纬度 -90..90、经度 -180..180）时直接按坐标查询，跳过地理编码；留空则按城市名解析。
   - 经纬度必须成对填写（只填一个会拒绝提交）。
4. **天气刷新间隔**：5–120 分钟的整数，默认 15。
5. **时区 TZ**：POSIX 时区规则，默认 `CST-8`（北京时间 UTC+8）；例如 `CST-8`、`JST-9`、`UTC0`、`EST5EDT`，最多 40 字节。
6. **启用设备 WiFi** / **启用在线天气与校时** 两个开关（`wifiOn` / `wxOn`，默认都开启）。
7. 点 **“保存并应用 WiFi”**：配置工具通过 USB 串口发送 `WIFI ...` 命令，固件写入 NVS 并立即应用（修改 SSID / 密码 / 开关会立即重连；
   修改城市 / 经纬度 / 天气开关 / 间隔会立即重新获取天气；修改时区且已连接时重新 NTP 校时）。
8. 其余按钮：**“重新连接”**（`WIFI connect`，强制重连已保存网络；WiFi 总开关关闭时会同时打开）、
   **“立即刷新天气”**（`WIFI refresh`）、**“清除 WiFi 配置”**（`WIFI reset`，清除已保存的 SSID 与密码并关闭射频，其它设置不变）、**“刷新”**（读取 `WIFI?`）。
9. 卡片下方实时显示 WiFi 状态 / IP / RSSI / 时间同步 / 天气来源 / 错误信息（连接设备时每 5 秒轮询一次，表单有未保存修改时暂停刷新，
   避免覆盖正在填写的内容）；SSID / 密码 / 城市 / 时区含 `;` 或回车换行时会被拒绝。

> 首次保存后，SSID 与密码保存在 NVS（`wifiOn` / `wifiSsid` / `wifiPass`），**之后每次上电自动连接，不需要重新配置**。
> 换了路由器或密码时，在配置工具里重新填写并保存即可。恢复出厂（`FACTORY` 或菜单“恢复出厂设置”）会清除 WiFi 配置。

#### NVS 键

`"macropad"` 命名空间：`wifiOn`（默认 `true`）、`wifiSsid`（默认空）、`wifiPass`（默认空）、`wxOn`（默认 `true`）、
`wxCity`、`wxLat`、`wxLon`、`wxInterval`（5–120，默认 15）、`tz`（默认 `CST-8`）。`WIFI?` 可查看 `enabled/configured/state/...`，不含密码。

#### 连接与重试行为

- 非阻塞状态机（主循环里的 `wifiTick`）：上电后若已保存 SSID 且 `wifiOn=true` 自动开始连接；无 SSID 或总开关关闭时射频关闭（`state` 为 `off` / `noconfig`）。
- 单次连接超时 **25 秒**；失败后每 **15 秒**自动重试；已连接期间掉线 **2 秒**后重连（连续失败同样按 15 秒间隔）。
- `WIFI?` 的 `state`：`off`（关闭）/ `noconfig`（未配置）/ `connecting`（连接中）/ `connected`（已连接）/ `failed`（连接失败，等待重试）；
  另返回 `connects` / `failures` / `disconnects` 计数与 `err`（最近一次天气错误）。
- 修改 SSID / 密码 / 开关后立即重连；`WIFI connect` 立即重连；`WIFI reset` 清除 SSID / 密码并断开。
- 仅支持 **2.4GHz** 普通家用路由器（WPA/WPA2/WPA3-PSK 或开放网络）；不支持 5GHz-only 网络与企业级认证（802.1X），设备需能正常获取 DHCP / DNS 并访问外网。

#### NTP 校时

- 连上 WiFi 后立即调用 `configTzTime(tz, "ntp.aliyun.com", "ntp.tencent.com", "pool.ntp.org")` 在后台 SNTP 校时（不阻塞主循环）；
  修改时区且当前已连接时会重新启动校时。
- 系统时间有效（≥ 2023-11-14）时 `WIFI?` 的 `timeSynced` 为 `true`，`time` 为按 TZ 规则格式化的本地时间 `YYYY-MM-DD HH:MM:SS`；
  未同步时 `time` 为空串，天气页 / 网络信息页的时间显示 `--`。
- `tz` 采用 POSIX 规则（`CST-8` 表示 UTC+8，不是 `UTC+8` 写法），填错会导致时间偏差。

#### 在线天气与空气质量（Open-Meteo）

- 全部使用**明文 HTTP** 访问 Open-Meteo 免费接口，无需 TLS、无需 API Key：
  - 地理编码（仅在未填经纬度时）：`http://geocoding-api.open-meteo.com/v1/search?name=<城市>&count=1&language=zh&format=json`
  - 天气：`http://api.open-meteo.com/v1/forecast?...&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1`
  - 空气质量：`http://air-quality-api.open-meteo.com/v1/air-quality?...&current=european_aqi,pm2_5&timezone=auto`
- 天气字段：当前温度、最高 / 最低温、湿度、风速（km/h，Open-Meteo 默认单位）、WMO 天气代码转中文描述（晴 / 多云 / 小雨 / 雷雨冰雹…）、
  欧洲 AQI（0–500）与 PM2.5（µg/m³，0–2000）；空气质量请求失败时只把 `aqi` / `pm25` 记为 `-1`（页面显示 `--`），不影响天气主体。
- 刷新时机：WiFi 连上后立即拉取一次；之后按 `wxInterval` 分钟周期刷新；失败 **30 秒后重试**（`err` 记录错误如 `wx connect` / `wx http 404` / `geo connect` / `city not found` / `wx parse`）；
  系统菜单“立即刷新天气”、配置工具“立即刷新天气”、`WIFI refresh` 或 `WIFI ...;refresh=1` 可强制立即刷新（需 `wifiOn`、`wxOn`、已保存 SSID 且当前已连接）。
- 天气刷新在主循环内**同步执行**：一次刷新最多依次发起 3 个 HTTP 请求（地理编码 6 秒、天气 6 秒、空气质量 5 秒超时），期间按键 / 屏幕 / 串口处理会有短暂延迟；
  二进制推流（`ANIMSTREAM`）期间跳过天气刷新，避免阻塞推流导致 3 秒超时。
- **天气来源**：设备端在线获取成功后 `source` 为 `wifi`，天气页显示绿色的“WiFi 在线”；`pc-agent.py` 推送的 `WEA` 会覆盖天气数据并把 `source` 改为 `pc`，
  天气页显示青色的“电脑推送”，直到下一次设备端 WiFi 天气刷新才恢复为 `wifi`。两者二选一即可，也可同时使用（以后写入者为准）。

### 5.3 系统菜单与开机动画（v5.0.0+，v5.1.0 手势更新）

#### 编码器手势与菜单操作

- **正常状态（v5.1.0；v5.3.0 游戏页有专用手势）**：
  - **双击**（两次短按间隔 ≤ 0.32 秒）：普通页切换下一个可用显示页面（手柄模式含游戏页；其他模式跳过游戏页），写 NVS（游戏页不写）并上报 `DISP:PAGE=n`；双击有 1900Hz / 30ms 短提示音。**游戏页（手柄模式）双击**改为切换游戏（DiRT → 欧卡2 → CS2），写 NVS `gameSel` 并上报 `GAME:SEL=n`，提示音 2100Hz。
  - **长按 ≥ 0.65 秒**：普通页打开屏幕系统菜单（取消挂起的单击双击判定）；**游戏页长按**改为退出游戏页，回到最近一次普通页（上报 `DISP:PAGE=n`，不打开系统菜单）。
  - **单击**：执行该模式下配置的编码器按下动作；因为要等待双击判定，动作会延后约 0.32 秒执行。
  - 旋转仍按该模式配置输出 HID（菜单外）。
- **菜单打开时**：屏幕切换到中文菜单界面；`DISP?` 的 `menu` 为 `true`；自动轮播暂停、普通页面暂停刷新；
  编码器的旋转 / 短按 / 长按只用于菜单操作，**不会产生任何编码器 HID 输出**（旋转每格一步、不做加速；物理按键 K1–K10 仍按原配置工作）。
- **通用操作**：旋转 = 移动光标 / 调整数值 / 切换选项；短按 = 确认 / 执行 / 进入（立即响应，无双击延迟）；长按 ≥ 0.65 秒 = 返回 / 取消 / 退出菜单。
  主菜单底栏提示 `短按确认 长按返回`，子页面底栏提示 `短按切换 长按返回`。列表一次显示 6 行，随光标滚动。
- 按键声音开启时，菜单短按 / 长按有蜂鸣提示音（长按 1500Hz 与短按区分）。

#### 菜单项（共 19 项，按顺序；v5.4 在“内置动画”后新增 6 项时钟工具）

| 序号 | 菜单项 | 操作 |
| --- | --- | --- |
| 1 | 显示页面 | 短按进入子页面：旋转在可用页面间选择——普通模式 0 设备状态 / 1 电脑状态 / 2 天气 / 3 动画 / 4 网络信息；**手柄模式额外有 5 游戏模式（共 6 项）**；短按确认（写入 NVS 普通页并上报 `DISP:PAGE=n`；游戏页不写 NVS）/ 长按返回不切换 |
| 2 | 自动轮播 | 短按切换开 / 关（写入 NVS，重置轮播计时，toast 提示） |
| 3 | 背光亮度 | 短按进入编辑：旋转每次 ±5（0–100）并**实时预览**；短按保存（写入 NVS）；长按取消并恢复进入前的亮度 |
| 4 | WiFi 开关 | 短按切换 `wifiOn`（写入 NVS）；关闭立即断开射频，开启立即按已保存配置连接；toast 提示 |
| 5 | 在线天气 | 短按切换 `wxOn`（写入 NVS）；开启后立即重新获取天气 |
| 6 | 立即刷新天气 | 短按触发一次立即刷新；若在线天气关闭 / WiFi 关闭 / 未配置 SSID / WiFi 未连接，会用 toast 提示对应原因（`在线天气已关闭` / `WiFi 已关闭` / `请先在配置工具设置WiFi` / `WiFi 未连接，无法刷新`） |
| 7 | 开机动画 | 短按切换 `bootAnim`（开 / 关，写入 NVS） |
| 8 | 按键声音 | 短按切换按键蜂鸣（与 `SOUND 0/1` 同一设置） |
| 9 | LED 指示灯 | 短按切换 `ledOn`（开 / 关，写入 NVS，立即应用到当前模式 LED） |
| 10 | 内置动画（v5.3.0） | 右侧显示当前预设简称；短按循环切换 5 个内置动画（代码雨 → 代码编译 → 霓虹波形 → 星际穿越 → 霓虹弹球），写入 NVS `animPreset`，同时清除自定义帧并立即生效；toast 显示“内置动画: 名称” |
| 11 | 时钟样式（v5.4.0） | 短按循环切换 4 种（极简数字 / 霓虹卡片 / 模拟表盘 / 大字秒数），写入 NVS `clockStyle`；时钟页立即重绘 |
| 12 | 计时蜂鸣（v5.4.0） | 短按开关 NVS `clockBeep`；秒表 / 倒计时运行时按秒蜂鸣（整分 2400Hz、最后 3 秒 2500Hz、结束 3000Hz 长鸣） |
| 13 | 秒表（v5.4.0） | 短按开始 / 暂停；右侧显示累计 `mm:ss.d`（≥1 小时 `H:MM:SS`） |
| 14 | 秒表归零（v5.4.0） | 短按停止并清零秒表 |
| 15 | 倒计时（v5.4.0） | 短按开始 / 暂停；右侧显示剩余 `mm:ss`；剩余为 0 时再次开始会按设定时长重新开始 |
| 16 | 倒计时时长（v5.4.0） | 短按进入编辑：旋转 ±1 分钟（1–180，实时预览剩余），短按保存 NVS `cdMin`，长按取消 |
| 11 | 清除自定义动画 | 显示“执行”/“--”；短按清除已收到的自定义动画帧（等同 `ANIMCLEAR`），无自定义帧时 toast 提示“没有自定义动画”；清除后播放当前所选内置动画 |
| 12 | 恢复出厂设置 | 短按进入确认框：旋转在“取消 / 确定”间切换，**默认停在“取消”**；短按执行当前选项，长按取消返回。选“确定”会执行 `prefs.clear()` 清除全部 NVS 配置（按键 / 映射 / 自定义 / 声音 / 屏幕 / WiFi / 在线天气 / 开机动画 / LED 开关 / `animPreset` / `gameSel`）并重启 |
| 13 | 退出菜单 | 短按退出菜单回到普通页面（重置自动轮播计时） |

- 退出菜单（或长按返回）后，若当前页是动画页且已有自定义帧，会重新推送整帧。
- 在确认框中选“取消”或长按返回，都会回到主菜单并停在“恢复出厂设置”项。

#### 约 5 秒开机动画

- 默认开启（`bootAnim=true`），总时长 **5000ms**；开机先显示中文启动画面，再由 `bootAnimation()` 同步驱动：
  - **LED 节奏**：两颗 LED 交替 → 同时闪 → 加快交替 → 长亮 + 快速交替 → 常亮收尾（每 20ms 更新一步）；遵守“LED 指示灯”开关（`ledOn=false` 时两颗 LED 保持熄灭）。
  - **蜂鸣器旋律**：18 个音符（200ms–4700ms 之间依次发声，频率 784–2093Hz，末音 220ms）；旋律在开机动画开启时总会播放。
  - **屏幕进度条**：0–100% 进度条 + 中文阶段文字，每 60ms 或阶段切换时刷新：`LED 指示灯自检`（0–1.2s）→ `蜂鸣器自检`（1.2–2.4s）→ `加载配置`（2.4–3.6s）→ `准备就绪`（3.6–5s）；结束时两颗 LED 短亮后熄灭。
- 在系统菜单把“开机动画”设为关（`bootAnim=false`）后，开机只显示“跳过开机动画”约 350ms 即进入正常界面；`FACTORY` / 恢复出厂会恢复默认开启。
- USB HID 在开机动画开始前就已初始化，电脑可在动画期间完成枚举；WiFi 在开机动画结束后才开始连接。

### 5.4 游戏中心（仅手柄模式：DiRT Rally 2.0 / 欧卡2 / CS2，v5.1.0 / v5.3.0）

「游戏模式」是屏幕第 6 页（页面编号 5，页名 `game`，标题栏显示 `6/6`），**只在模式开关处于手柄（GAMEPAD）档位时存在**。
v5.3.0 起该页是**游戏中心**，可在 DiRT Rally 2.0、欧卡2（Euro Truck Simulator 2）、CS2 三个游戏之间切换：

- 拨到手柄档位（GPIO9 接 GND、GPIO8 悬空）时，屏幕自动切到游戏页（显示上次选择的游戏，NVS `gameSel`，默认 DiRT）。
- **游戏页内双击编码器**：切换到下一个游戏 `DiRT Rally 2.0 → 欧卡2 → CS2 → DiRT`（写入 NVS `gameSel`，上报 `GAME:SEL=n`，n=0/1/2）。
- **游戏页内长按编码器 ≥0.65 秒**：退出游戏页，自动回到最近一次普通页（`lastNormalPage`，上报 `DISP:PAGE=n`），**不打开系统菜单**；普通页长按仍打开系统菜单。
- 手柄模式下在普通页双击仍按页切换（可循环回到游戏页），也可用系统菜单“显示页面”选择游戏页；游戏页本身不写入 NVS `dispPage`。
- 离开手柄模式（切到宏按键或键盘映射）时，若当前在游戏页，自动回到进入手柄模式前的普通页（`dispPage`）。
- 其他模式下：菜单“显示页面”只有 5 项（无游戏模式），双击切页 / 自动轮播 / `DISP page=next|prev` 均跳过游戏页；
  `DISP page=game` 或 `page=5` 返回 `ERR:game only in gamepad`。`DISP game=ets2|cs2|dirt|next|0..2` 可选择游戏预设（保存 `gameSel`）。

#### 数据来源：DiRT Rally 2.0 UDP 遥测

- 设备 WiFi 已连接时，固件在后台监听 **UDP 端口 `20778`**（`gameTick()` 非阻塞接收，与你的桌面项目「尘埃拉力显示档位和速度」使用相同的 DiRT Rally 2.0 UDP 遥测端口和结构；包长 ≥ 60 字节，取结构前 38 个 float 字段）。
- 在运行游戏的电脑上把 **UDP 遥测目标地址设为「设备 IP:20778」**，有两种方式：
  - **方式 A：完全不用 SimHub / 任何电脑端程序（推荐）**：关闭游戏后编辑
    `Documents\My Games\DiRT Rally 2.0\hardwaresettings\hardware_settings_config.xml`，把
    `<udp enabled="true" extradata="3" ip="127.0.0.1" port="20777" delay="1" />` 改为
    `<udp enabled="true" extradata="3" ip="设备当前IP" port="20778" delay="1" />`（例如 `ip="192.168.1.247"`），
    再正常从 Steam 启动游戏。游戏会直接把 264 字节遥测包发到设备的 20778 端口，不需要 SimHub、也不需要 `pc-agent.py`。
    注意不要用 SimHub 的“启动游戏”，也不要再打开 SimHub 的自动配置（它可能把 XML 改回 `127.0.0.1:20777`）；
    设备 IP 变化后同步改这里的 `ip`。
  - **方式 B：用 SimHub 转发**：游戏保持默认 `hardware_settings_config.xml`（`ip="127.0.0.1" port="20777"`）供 SimHub 读取，在 SimHub 的 DiRT Rally 2.0 游戏设置里启用 **UDP Forward（UDP 转发）**，目标 IP 填设备**当前** IP、端口 `20778`；改完可看 `SimHub\Logs\SimHub.txt` 里的 `Setting UDP forwarding port to <IP>:<port>` 确认。若直接在 `GameSettings.json` 修改，需重启 SimHub 生效。**设备 IP 因 DHCP 重新分配变化后，SimHub 里的转发目标 IP 也要同步修改**（建议在路由器给设备 MAC 绑定固定 IP），否则设备一直停在“等待游戏启动…”。判断方法：转发目标不是设备当前 IP 时，设备完全收不到包，`DISP?` 的 `game` 一直是 `false`。
  - 设备 IP 在屏幕「网络信息」页或 `WIFI?` 的 `ip` 字段里（例如 `192.168.1.247`）。
  - 电脑与设备必须在同一局域网，关闭路由器的 AP 隔离 / 客户端隔离，Windows 防火墙放行对应 UDP。
  - 设备 WiFi 未连接时游戏页显示“WiFi 未连接 / 无法接收游戏数据”，连接后即使没开游戏也会播放等待动画。
- 只需要 WiFi 连接；不需要 `pc-agent.py`，也不需要额外接线（复用模组内置天线与现有 ST7735S）。

#### 画面与切换效果

- **等待游戏启动动画**（无遥测包或超过 2.5 秒未收到新包）：
  - 顶部标题栏 `尘埃拉力 2.0`，星空背景 + 2.5D 透视公路（消失点位于地平线中央）；
  - 黄色车道虚线与红白相间护栏按深度透视向后滚动；
  - 屏幕下方固定一辆宽体赛车车尾（尾翼 / 挡风玻璃 / LED 尾灯 / 车牌 / 双排气管，带 70ms 交替的引擎轻微震动）；
  - 天空区域显示 `等待游戏启动...` 与 `UDP 20778`（WiFi 未连接时改为 `WiFi 未连接` / `无法接收游戏数据`）。
- **仪表盘**（收到遥测包且 2.5 秒内持续有数据）：
  - 顶部 `RPM` 条：`rpm * 10` 映射到 0–8000，颜色 绿（≤5500）/ 黄（>5500）/ 红（>7000）；
  - 左侧大字**档位**：`gear < 0` 显示 `R`，`0` 显示 `N`，正数直出（1–9）；
  - 右侧大字**时速**：`speed * 3.6` km/h（上限 999），下方 `km/h`；
  - 底部**刹车**（红，左）与**油门**（绿，右）条，数值取自遥测 `brake` / `throttle`（0–1，越界按 0 处理）。
- **切换与换档效果**：
  - 等待 ↔ 仪表切换时播放 **420ms 划入过渡**：黑色幕布从左到右擦除 + 青色扫描线，进入仪表盘时 RPM 条随进度从 0 扫到当前转速；
  - 档位变化时档位文字短暂变成黄色约 160ms（换档闪烁）；
  - 遥测中断超过 2.5 秒自动回到等待动画，重新收到数据再划入仪表盘；
  - 游戏页刷新间隔约 33ms（约 30 fps，v5.2 起）；停留在游戏页时跳过在线天气的阻塞 HTTP 刷新，避免游戏仪表卡顿。

#### 欧卡2（ETS2）遥测与仪表（v5.3.0）

- 设备 WiFi 已连接时，固件同时监听 **UDP 端口 20779**（`PCGAME_UDP_PORT`），接收 `pc-agent.py` 转发的小端紧凑遥测包
  （magic `'M''P'`、version 1、type 1=ETS2 / 2=CS2；ETS2 固定 48 字节，带 active 位心跳；超过 3 秒无有效包回到等待动画）。
- **数据链路**：欧卡2 游戏目录 `bin\win_x64\plugins` 里的 SCS 遥测插件（本机已有 `ets2-telemetry-server.dll` / `SHETS2Telemetry_x64.dll`）
  创建共享内存 `Local\Ets2TelemetryServer` → `pc-agent.py` v5.3.0 每 0.1 秒读取（检测 `eurotrucks2.exe` 进程）→ UDP 20779 发到设备当前 IP。
  设备 IP 由 `pc-agent.py` 通过串口 `WIFI?` 自动刷新（也可 `--game-udp-ip` / 环境变量 `MACROPAD_IP`）；无需 SimHub。
- **等待界面**（未收到 ETS2 遥测）：夜间高速透视公路 + 厢式货车尾部双闪 + 状态胶囊“等待欧卡2数据…”；胶囊下小字显示 `PC-AGENT ONLINE`（收到桥心跳）/ `PC-AGENT OFFLINE`，WiFi 未连接显示“WiFi 未连接”。
- **仪表盘**：
  - 顶部 RPM 圆角条（按 `rpm / rpmMax` 0–100%，>65% 黄、>85% 红，带 65% 刻度线）；
  - 左卡片：大字**车速**（`speed × 3.6` km/h，绝对值，上限 999）+ 左上档位胶囊（`displayedGear`，负值 `R`、0 `N`、正数直出）+ 定速开启时右上绿色 `CC`；暂停时车速变暗；
  - 右卡片：**油量**百分比 + 进度条（<15% 红、<30% 黄）、**限速**（`navigationSpeedLimit × 3.6` km/h，无则 `--`）、**定速**（巡航速度或“关”）；
  - 底部左卡片：**导航**剩余距离（≥1000m 显示 km）/ 剩余时间（分或 `h:mm`，无导航显示“无导航”）；右卡片：**休息**倒计时（`nextRestStop - timeAbsolute` 分钟，>60 绿 / ≤60 黄 / ≤20 红，无则 `--`）。
- 单位换算：共享内存 `speed` / `cruiseControlSpeed` / `navigationSpeedLimit` 为 m/s（×3.6 转 km/h）；`navigationTime` 为秒，`nextRestStop` 与 `timeAbsolute` 为游戏内分钟。
- 游戏内进入驾驶 / 载入存档后共享内存 `timeAbsolute` 非 0 才开始显示数据；`pc-agent.py` 日志会打印“ETS2 遥测已连接（xx km/h）” / “ETS2 遥测等待中…”。`DISP?` 的 `gameEts2` 表示是否新鲜收到；`gameSel=1`（`gameName:"ets2"`）时 `game` 同 `gameEts2`。

#### CS2 遥测与面板（v5.3.0）

- **数据链路**：`pc-agent.py` v5.3.0 启动本机 HTTP GSI 服务 `http://127.0.0.1:3052`（`--cs2-gsi-port` 可改），并自动向所有检测到的 Steam 库中
  `Counter-Strike Global Offensive\game\csgo\cfg\gamestate_integration_macropad.cfg` 写入 GSI 配置（token `MACROPAD_GSI`，heartbeat 5 秒，请求 `provider/map/round/player_state/player_weapons/player_match_stats/phase_countdowns/bomb` 等）；
  **重启 CS2 后生效**。也可用环境变量 `MACROPAD_CS2_CFG_DIR` 指定 cfg 目录。SimHub 已有自己的 `gamestate_integration_simhub.cfg`（端口 3051），两者可共存。
- 游戏每有状态变化 / 按 throttle 节流向 3052 推送 JSON；`pc-agent.py` 解析后 3Hz 通过 UDP 20779 发到设备（8 秒收不到 GSI 自动标记未连接）。
  **不在对局中**（主菜单 / 无 `player.state`）视为未连接，设备显示等待；进入对局才显示面板。
- **等待界面**：雷达圆盘扫描 + 准星 + 状态胶囊“等待 CS2 数据…” / `GSI -> PC-AGENT OK`（收到 GSI）/ `GSI NOT RECEIVED`；底部提示“双击换游戏 · 长按退出”。
- **面板**：
  - 顶部比分卡：`CT 分数`（青）/ `T 分数`（橙，当前阵营高亮）+ 中央回合倒计时（mm:ss，Font0 ×2）；准备阶段青色、结束 / 热身灰色、炸弹安放时红 / 橙闪烁、拆弹中绿色；
  - 左卡片：**生命**大字（>50 绿、>25 黄、其余红；阵亡时显示“已阵亡”）+ 右上**护甲** `甲 n`；
  - 右卡片：当前武器名（`weapon_ak47` → `AK-47`，常见武器映射表，其余去前缀大写）+ 右上备弹 `/ n` + 大字**弹夹**弹药；
  - 底部卡片：`击杀 n 死亡 n`、`助攻 n`、`$金钱`；有拆弹器显示“有拆弹器”，C4 已安放时闪烁“C4 已安放”/“拆弹中”。
- 字段来源：`player.state.health/armor/helmet/defusekit/money`、`player.match_stats.kills/deaths/assists`、`player.weapons`（优先 `state=="active"` 的武器，取 `ammo_clip/ammo_reserve`）、`map.team_ct/team_t.score`、`round.phase` / `phase_countdowns.phase_ends_in`、`bomb.state/countdown`。`DISP?` 的 `gameCs2` 表示 CS2 遥测是否新鲜；`gameSel=2` 时 `game` 同 `gameCs2`。

#### 游戏遥测 UDP 20779 包格式（pc-agent → 设备）

- 统一 4 字节头：`magic0='M'(0x4D)`、`magic1='P'(0x50)`、`version=1`、`type`（1=ETS2，2=CS2）；多字节字段均为**小端**。
- ETS2（48 字节，`<4BBb2B9fhH`）：`magic0,magic1,version,type, flags, gear(int8), r0,r1, speedKmh, rpm, rpmMax, fuel, fuelCapacity, navDistance, navTime, navSpeedLimit, cruiseSpeedKmh, restMinutes(int16), r2`；`flags` bit0 active / bit1 paused / bit2 cruiseOn / bit3 engineOn。
- CS2（36 字节，`<4B12BHH16s`）：`magic0,magic1,version,type, flags, health, armor, ammoClip, ammoReserve, kills, deaths, assists, scoreCT, scoreT, roundPhase, r0, roundTimeSec(uint16), money(uint16), weapon[16]`；`flags` bit0 active / bit1 alive / bit2 helmet / bit3 defuseKit / bit4 bombPlanted / bit5 bombDefusing / bit6 teamT；`roundPhase` 1=准备 2=进行 3=结束 4=热身；`roundTimeSec=0xFFFF` 表示未知。
- 仅 WiFi 已连接时监听 20778 / 20779；离开 WiFi 自动停止两个 UDP 套接字。

### 5.5 电脑端伴侣 pc-agent.py（v5.3.0）

`pc-tool/pc-agent.py`（v5.3.0）是一个 Python 3 脚本：通过**现有的 USB 串口**把电脑状态、天气与 GIF 帧推给固件，
不需要额外接线，也不会发送键盘 / 手柄按键（不占用 HID，固件仍可正常当键盘 / 手柄使用）。
v5.3.0 起还默认在后台运行**游戏遥测桥**（`--no-game-bridge` 关闭）：读取 ETS2 共享内存、接收 CS2 GSI，并通过 WiFi **UDP 20779** 直接发给设备（不占串口，配置工具占用 COM 时仍工作）；
设备 IP 通过串口 `WIFI?` 自动获取，也可 `--game-udp-ip` / 环境变量 `MACROPAD_IP` 指定。
天气数据包含**风速、欧洲 AQI 与 PM2.5**；屏幕天气也可由 v5 固件的设备端 WiFi 直接在线获取（见 5.2），
`pc-agent.py` 的 `--city/--lat/--lon` 天气是可选替代方案，不运行本脚本时电脑状态页之外的页面不受影响。

> **v5.1.0 新用法（共享串口 / 开机自启）**：见 5.5 末尾的“共享串口与开机自启”小节；`--yield-port` 让脚本在每次推送后释放串口，配置工具可以随时连接。

**安装依赖（Python 3.9+）：**

```bash
pip install pyserial psutil           # 必需
pip install Pillow                    # 只有 --gif 推 GIF / 图片时需要
```

**常用命令：**

```bash
python pc-tool/pc-agent.py --list-ports                   # 列出候选 USB 串口（ESP32 原生 USB 标“优先”）
python pc-tool/pc-agent.py                                # 自动探测串口，只推电脑状态（默认每秒一次）
python pc-tool/pc-agent.py --port COM5 --city Beijing     # 指定串口 + 天气（建议英文 / 拼音城市名）
python pc-tool/pc-agent.py --lat 39.90 --lon 116.40 --city-label Beijing   # 经纬度天气（跳过地理编码）
python pc-tool/pc-agent.py --gif cat.gif --fps 12         # 电脑状态 + 循环推 GIF（160x128，1–15 fps）
python pc-tool/pc-agent.py --gif cat.gif --once           # 推一轮状态 / 天气并完整推一遍 GIF 后退出
python pc-tool/pc-agent.py --city Beijing --no-stats      # 只推天气 / GIF，不推电脑状态
python pc-tool/pc-agent.py --yield-port                   # 共享串口：每次推送后释放串口，配置工具可随时连接（默认同时开游戏遥测桥）
python pc-tool/pc-agent.py --yield-port --log-file "%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log"  # 隐藏运行 / 开机自启用法
python pc-tool/pc-agent.py --no-game-bridge               # 不启动 ETS2/CS2 游戏遥测桥
python pc-tool/pc-agent.py --game-udp-ip 192.168.1.247    # 手动指定设备 IP（否则从串口 WIFI? 自动获取）
python pc-tool/pc-agent.py --cs2-gsi-port 3052            # CS2 GSI 本机 HTTP 端口（默认 3052；SimHub 用 3051）
```

**参数说明**（`python pc-tool/pc-agent.py --help` 查看全部）：

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `--port COMx` / `-p` | 自动探测 | 也可用环境变量 `MACROPAD_PORT=COMx`（`--port` 优先） |
| `--list-ports` | — | 列出本机候选 USB 串口后退出 |
| `--interval` | `1.0` | 电脑状态推送间隔（秒） |
| `--telemetry-every` | `3.0` | 推 GIF 时每隔多少秒暂停推流、刷新一次电脑状态 |
| `--weather-interval` | `600` | 天气更新间隔（秒） |
| `--city` | — | 城市名（Open-Meteo 地理编码，建议英文 / 拼音）；与 `--lat/--lon` 二选一 |
| `--lat` / `--lon` | — | 经纬度（必须同时给出，跳过地理编码） |
| `--city-label` | 城市名 | 屏幕顶栏显示的地点名（ASCII，最多 23 字符，需配合天气参数） |
| `--gif PATH` | — | 推送到动画页的 GIF / 图片（PNG/JPG 单帧也可以；自动缩放居中、黑边填充到 160×128） |
| `--fps` | `10` | GIF 推流帧率，1–15 |
| `--once` | — | 只推一轮状态 / 天气并完整推一遍 GIF 后退出，适合脚本 / 计划任务 |
| `--no-stats` | — | 不推送电脑状态（只推天气 / GIF；此时至少要有 `--gif` 或天气参数） |
| `--yield-port` | 关闭 | **共享串口模式（v5.1.0）**：每次推送后关闭串口并休眠到下次推送，配置工具可随时连接；配置工具占用期间自动等待，断开后自动恢复。不能与 `--gif` 同时使用 |
| `--log-file PATH` | — | **写日志文件（v5.1.0）**：日志追加写入 UTF-8 文件，启动时超过 2MB 自动轮换为 `.old`；配合 `pythonw.exe` / 开机自启隐藏运行 |
| `--no-game-bridge` | 关闭 | v5.3.0：不启动后台游戏遥测桥（默认开启：ETS2 共享内存 + CS2 GSI → 设备 UDP 20779） |
| `--game-udp-ip IP` | 自动 | v5.3.0：设备当前 WiFi IP（默认串口 `WIFI?` 自动获取；也可环境变量 `MACROPAD_IP`） |
| `--cs2-gsi-port PORT` | `3052` | v5.3.0：CS2 GSI 本机 HTTP 监听端口（会写入 `gamestate_integration_macropad.cfg`） |
| `--version` | — | 显示 `pc-agent.py 5.3.0` |

**自动探测串口顺序**：ESP32 原生 USB（VID `0x303A`，优先）→ CH340 / CP210x（`0x1A86` / `0x10C4`）→ FTDI（`0x0403`）→ 其他 USB 串口；
自动跳过 `COM1` 与蓝牙串口。也可先 `--list-ports` 看候选名称再 `--port COMx` 指定。

**握手与固件要求**：启动时先发 `PING` 等 `PONG`，再发 `INFO?`；要求 `protocol >= 3` 且 `caps` 含 `display`
（即 **v4.0.0+ 固件**；v5.0.0 固件为 `protocol 4`，v5.1.0 / v5.2.0 固件为 `protocol 5`，**v5.3.0 固件为 `protocol 6`**）。旧固件会明确提示需要升级并以**退出码 2** 退出。本脚本随 v5.3.0 提供。
脚本会自动适配固件版本：连接 v4.0.0 固件（`protocol 3`、无 `aqi` 能力位）时 `WEA` 只发 v4 认识的字段
（省略 `wind` / `aqi` / `pm25`，因为 v4 对未知字段返回 `ERR:unknown field`）；连接 v5.x 固件时才带上风速 / AQI / PM2.5。
ESP32-S3 原生 USB（TinyUSB CDC）只有在主机 **DTR=1** 时才会回传串口数据，脚本对原生 USB（VID `0x303A`）自动置 `DTR=True`；
CH340 / CP2102 等 UART 桥保持 `DTR/RTS=False`，避免触发自动复位电路。

**运行行为：**

- 常驻运行时如果 USB 断开 / 设备复位，会每隔 2 秒尝试重新连接；`Ctrl+C` 退出时若正在推流，会先发结束帧让屏幕停留在最后一帧。
- **共享串口模式（`--yield-port`）**：每轮按计划时间连接 → 握手 → 推送到点的电脑状态 / 天气 → 立即关闭串口并休眠到下次推送（默认每 1 秒一轮，两次之间约 0.7–0.9 秒串口空闲）。
  串口被配置工具 / 串口监视器占用时每 2 秒重试并安静等待（等待提示每 10 秒最多打印一次），配置工具断开后自动恢复推送；首次连接与更换串口时才打印“已连接”横幅。
- **游戏遥测桥（v5.3.0，默认开启）**：独立守护线程，不依赖串口是否空闲：
  - ETS2：检测 `eurotrucks2.exe` 并打开共享内存 `Local\Ets2TelemetryServer`（`ets2-telemetry-server.dll` 插件创建），每 0.1s 读取并发送 48 字节 UDP 包到 `设备IP:20779`；未运行游戏时 1Hz 发送 inactive 心跳（设备显示“等待欧卡2数据…”并标明 PC-AGENT 在线 / 离线）；日志在连接状态变化时打印“ETS2 遥测已连接 / 等待中”。
  - CS2：启动 `http://127.0.0.1:3052`（仅本机回环）接收 GSI；启动时自动写入所有存在的 `game\csgo\cfg\gamestate_integration_macropad.cfg`；收到 `auth.token=MACROPAD_GSI` 的 JSON 后解析并以 3Hz 重发缓存状态；8 秒无 GSI 变 inactive 并打印“CS2 GSI 超时”。
  - 设备 IP：串口每次连接后（节流 15 秒）发 `WIFI?` 获取 `ip`；也可以用 `--game-udp-ip` 或环境变量 `MACROPAD_IP` 手动指定。首次拿到 IP 时日志打印“游戏遥测目标设备 IP: x.x.x.x（UDP 20779）”。
  - 出错（端口被占用 / UDP 发送失败 / 找不到 CS2 cfg）只打印警告并按间隔节流，不退出主程序；`--no-game-bridge` 可完全关闭。
- 推 GIF 时：进入 `ANIMSTREAM` → 按 `--fps` 发帧 → 每 `--telemetry-every` 秒发结束帧、回文本模式刷新一次电脑状态 / 天气 → 再继续推流（推 GIF 必须使用独占模式，不能加 `--yield-port`）。
- 单帧图片（PNG/JPG）每轮刷新一次；多帧 GIF 按设定帧率循环；`--once` 时完整推一遍后发结束帧并退出。
- 控制台会打印连接到的固件版本、推送的状态摘要（CPU / 内存 / GPU / 网络）、天气摘要（含风速 / AQI / PM2.5，仅 v5 固件）与推流帧数。

**数据来源与限制：**

- CPU / 内存 / 网络速率 / CPU 频率来自 `psutil`；GPU 占用与温度来自 `nvidia-smi`（仅 NVIDIA 显卡，没有则显示 `--`）；
- Windows 上 `psutil` 通常拿不到 CPU 温度（屏幕对应项显示 `--`），Linux 可读取 `sensors_temperatures()`；
- 天气来自 Open-Meteo 免费接口（无需 API Key，电脑需能联网）：预报追加 `wind_speed_10m`（风速），空气质量单独请求
  `air-quality-api.open-meteo.com`（`european_aqi` / `pm2_5`），空气质量失败时这两项记为 `-1`（屏幕显示 `--`），不影响天气主体；
  天气失败时只提示警告，约 30–60 秒后重试，不影响电脑状态推送；
- `pc-agent.py` 推送的 `WEA` 会把天气页的数据来源标为“电脑推送”（`source: "pc"`）并覆盖设备端在线天气显示，
  直到下一次 WiFi 天气刷新（按间隔或菜单“立即刷新天气”/ `WIFI refresh`）才恢复“WiFi 在线”；
- **GIF 带宽**：每帧 `160×128×2 = 40960` 字节；ESP32 原生 USB 口不受 115200 波特率限制，可流畅推流；
  CH340 / CP2102 等 UART 桥接口在 115200 下实际约 11KB/s，一帧需要数秒，动画会非常慢（电脑状态 / 天气不受影响）；
- **自定义动画帧不写入 Flash**：断电或重启后动画页回到内置动画。**Phase 2（规划中）**：使用 LittleFS 分区在设备本地保存自定义动画，
  并通过配置工具网页上传后离线播放。
- 本脚本是**可选**的：不运行它时设备端 WiFi 在线天气（若已配置）、设备状态页、网络信息页与内置动画照常工作，按键 / 手柄 / 配置功能完全不受影响。

**注意事项：**

- **串口是独占的**：常规模式运行 `pc-agent.py` 时请关闭配置工具网页和 Arduino 串口监视器；用配置工具时先停掉 `pc-agent.py`。
  想边推送电脑状态边随时用配置工具，请用 **`--yield-port`** 共享模式（或直接安装开机自启，见下）。
- 报 `PermissionError` / 串口被占用：通常是配置工具、串口监视器或其他程序还占着 COM 口，关闭后重试。
- 自动探测不到时：用 `--list-ports` 确认端口名（Windows 设备管理器里应为 `USB 串行设备 (COMx)`），再用 `--port COMx` 指定。

#### 共享串口与开机自启（v5.1.0）

**方式一：手动共享串口**

```bash
python pc-tool/pc-agent.py --yield-port
```

脚本每推送一次就释放串口；打开配置工具连接设备，配置完成后点“断开设备”，脚本会自动恢复推送（无需重启脚本）。
需要推 GIF 动画时改用独占模式：先停掉共享模式的脚本（或移除自启），再运行 `python pc-tool/pc-agent.py --gif ...`。

**方式二：开机自动运行（推荐，默认就是共享串口）**

1. 先关闭正在运行的 `pc-agent.py`（脚本会自动结束旧的 `python.exe` / `pythonw.exe` 里的 pc-agent 进程）。
2. 在仓库目录打开 PowerShell（或命令行）运行：

   ```powershell
   powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1
   ```

   脚本会：
   - 把 `pc-agent.py` 复制到 `%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.py`（不依赖仓库 / 临时目录）；
   - 在“启动”文件夹生成 `MacroPadPC-Agent.vbs`，登录 Windows 后自动用 `pythonw.exe` 隐藏运行
     `pc-agent.py --yield-port --interval 1 --log-file "%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log"`；
   - 检查 `python` / `pythonw` 与 `pyserial` / `psutil` 依赖，并立即启动一次。
3. 查看运行日志 / 确认状态：

   ```powershell
   Get-Content -Encoding UTF8 "$env:LOCALAPPDATA\ESP32-S3-MacroPad\pc-agent.log" -Tail 20
   ```

4. 常用选项：
   - 独占串口模式（不用 `--yield-port`，适合只需要电脑状态 / 需要长时间推流时）：`... install-autostart.ps1 -Exclusive`
   - 卸载自启并停止进程：`... install-autostart.ps1 -Remove`
   - 修改推送间隔：`... install-autostart.ps1 -Interval 2`
   - 只安装不立即启动：`... install-autostart.ps1 -NoStart`

> 自启脚本是**当前用户级**（启动文件夹 + VBS 隐藏窗口，无需管理员权限）。如果移动 / 重装了 Python、或依赖缺失，重新运行一次脚本即可。
> 共享模式下串口大部分时间空闲，配置工具“连接设备”可直接连上；配置工具占用期间 PC 状态页暂停更新，断开后自动恢复。

---

## 6. 日常使用（不配置时）

和以前完全一样：

- 插 USB → 设备作为键盘/手柄工作。
- 三个模式由模式开关决定：宏按键 / 手柄 / 键盘映射。
- 蜂鸣器、编码器、双击/长按都照常工作。
- 接了屏幕会播放约 5 秒开机动画；之后编码器**双击**切页、**长按**（≥ 0.65 秒）打开系统菜单，可切换页面、自动轮播、背光亮度、
  WiFi / 在线天气开关、立即刷新天气、开机动画、按键声音、LED 指示灯，或清除自定义动画 / 恢复出厂设置（见 5.3）。
- 模式开关拨到**手柄档位**时屏幕自动显示「游戏模式」：没开游戏时是等待启动动画，收到 DiRT Rally 2.0 UDP 遥测后显示档位 / 时速 / RPM / 刹车 / 油门仪表（见 5.4）。

**不需要打开任何网页；不配置 WiFi 也能完全离线使用（游戏仪表需要 WiFi 接收 UDP 遥测）。**
配置过 WiFi 后，每次上电会自动连接已保存的网络并刷新在线天气 / 时间，不需要重新配置（见 5.2）。

---

## 7. 修改按键（推荐流程）

### 7.1 连接前检查清单（30 秒）

1. 设备管理器 → **端口 (COM 和 LPT)** 里能看到设备的 `COMx`。
   只有 HID 键盘/手柄、没有 `COMx`，先回到 **3.1** 检查 USB Mode 和 CDC。
2. 关闭 Windows 辅助程序、Arduino 串口监视器、串口调试助手、PuTTY。
3. 只保留一个配置工具标签页，不要同时开多个。
4. 如果刚更新过 `config-tool.html`，按 **`Ctrl + F5`** 强制刷新，避免浏览器用旧缓存。
5. 确认用的是 USB 数据线（HID 能正常工作就说明线没问题）。

> 配置工具会自动忽略主板自带的 `COM1`，只自动选择真正的 USB 串口。
> 如果弹窗里只能看到 `COM1`，说明 ESP32 的 USB 串口还没出现。

### 7.2 打开并连接

1. 用 **Chrome 或 Edge** 打开在线配置工具：

   ```text
   https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
   ```

   - 在线版和本地版是同一个文件。
   - 也可以直接双击本地 `pc-tool/config-tool.html`；如果浏览器提示
     不支持 Web Serial，可在该目录执行 `python -m http.server 8000`，
     然后访问 `http://localhost:8000/config-tool.html`。
   - **选择界面版本**：在线工具默认是 `v5.3.0` 界面（对应 5.x 固件）。
     如果设备烧录的是 `v4.0.0`（带屏幕、无 WiFi）、`v3.0.0`（无屏幕）或 `v2.0-usb` 原始固件，在标题下方的 **“界面版本”** 下拉框切到对应版本，
     页面会在同一链接内载入归档的旧版界面（地址栏出现 `?ui=v4.0.0` / `?ui=v3.0.0` / `?ui=v2.0-usb`，刷新后保持）；
     切回 `v5.3.0` 即可回到最新界面（地址栏的 `ui` 参数会被去掉）。
   - 也可以用 `v5.3.0` 界面直接连接旧固件：连接后页面顶部会提示“固件版本与当前界面不匹配”，
     点 **“切换到对应界面”** 按钮即可。连接 v5.0.0 固件（无 `game-mode` 能力位）时第 5 页「游戏模式」选项自动置灰；
     连接 v4.0.0 固件时“WiFi 与在线数据”卡片自动隐藏、屏幕卡片按 4 页显示；
     v3 及更早固件下“屏幕显示”与“WiFi 与在线数据”卡片都自动隐藏。
2. 点击右上角 **“连接设备”**。
3. 在弹窗里选择带 USB 标识的 `COMx`，**不要选 `COM1`**。
4. 连接成功后右上角会显示“已连接 USB”。

> **正在运行 `pc-agent.py`？** 常规模式会独占串口，先停掉它（`Ctrl+C`）再连配置工具；
> 也可以改用 **`pc-agent.py --yield-port`**（或运行 `install-autostart.ps1` 安装共享串口的开机自启），这样配置工具可随时连接，断开后脚本自动恢复推送（见 5.5）。

> 有些板子打开串口时会自动复位一次，等待 2 秒或再点一次连接即可。

> **macOS 用户：**
>
> - 用 **Chrome 或 Edge** 打开（Safari 不支持 Web Serial）；原生 USB 免驱，端口通常显示为 `usbmodem…`。
> - 工具会自动识别 macOS：修饰键显示为 **Command ⌘** 和 **Option ⌥**（对应固件里的 Win / Alt 修饰位），
>   自定义快捷键弹窗里可以直接按 ⌘ 组合键识别。
> - 内置的“复制 / 粘贴 / 显示桌面”等动作按 Windows 键位发送。请在「自定义快捷键」页点
>   **“创建 ⌘C / ⌘V / ⌘X / ⌘A / ⌘Z / ⌘S”** 一键生成 Command 版本，再绑定到按键。
> - ⌘T / ⌘W / ⌘Q 等系统或浏览器保留快捷键无法被网页拦截，请用弹窗里的虚拟键盘选择。

### 7.3 先用串口监视器验证（推荐）

如果配置工具提示“设备无响应”，先单独验证固件和串口：

1. 关闭配置工具页面（串口是独占的，同时停掉 `pc-agent.py`）。
2. Arduino IDE → 工具 → 串口监视器，波特率 **115200**，换行选 **Newline**。
3. 发送 `PING`，正常应返回 `PONG`；可再发 `INFO?`（v5.3.0 应有 `"version":"5.3.0"`、`"protocol":6`、`"pages":6`、`"wifi":true`、`caps` 含 `game-mode` / `enc-dblclick` / `game-hub` / `game-ets2` / `game-cs2` / `anim-presets`，以及 `games` / `animPresets`）、
   `DISP?`（接了屏幕看 `"present":true`、`"pages":6`、`"game"`、`gameSel`、`gameEts2`、`gameCs2`、`animPreset`），`DISP page=game`（宏模式下应返回 `ERR:game only in gamepad`）、`ANIM preset=1` 和 `WIFI?`（`"state":"connected"` 表示已连上）。
4. 如果返回 `PONG`，说明固件和串口正常；关闭串口监视器后再打开配置工具连接（或改跑 `pc-agent.py`）。
5. 如果没有返回，检查烧录设置（3.1）、是否烧录了 `ESP32-S3-MacroPad.ino`、按一下复位。

### 7.4 各页面功能

- **布局总览**：在“设备”页用 5×2 网格显示当前模式下每个键的作用，
  可用上方按钮在宏按键 / 手柄 / 键盘映射之间切换预览；按下实体键时对应格子实时高亮；
  下面同时显示编码器旋转 / 按下的动作。
- **预设模板**：办公 / 媒体 / 游戏三套布局，一键写入按键、键盘映射、手柄按钮和编码器。
- **演示模式**：在网址后加 `?demo=1`，不连接设备也能预览和操作整套界面（v5.3 演示模式 `5.3.0-demo` 包含 6 页屏幕状态、WiFi 状态 / 扫描 / 连接 / 刷新示例数据、
  `PC` / `WEA`（含风速 / AQI / PM2.5）、`INFO?` `protocol:6`、`games` / `animPresets`、`ANIM preset=...` 及模拟的静态图片单帧显示 / GIF 推流；在屏幕页选择「游戏模式」会模拟把模式拨到手柄档位）；页面顶部会显示“演示模式”提示条。
- **宏按键**：给 10 个实体按键分别选功能；设置编码器旋转/按下。
- **手柄**：把每个实体按键映射成任意 HID 手柄按钮（A/B/X/Y、Start、Select、L3/R3 等），
  也可以设为“不映射”；编码器可选左摇杆左右、十字键左右。
- **键盘映射**：点某个按键的“学习”，然后直接在电脑键盘上按组合键，
  例如 `Ctrl+C`、`Win+Shift+S`，立即写入设备。
  也可以用手动设置选择修饰键 + 按键。
- **自定义快捷键**：填写功能名称，点“最后一个按键”打开可视化键盘选择器：
  可以直接在真实键盘上按组合键（Ctrl / Shift / Alt / Win 会自动同步），也可以点击虚拟键盘选择；
  保存后可在任意动作下拉里选择，显示为 `名称 (快捷键)`（例如 `打开浏览器 (Ctrl+T)`）。
  重复的组合键会提示确认，已保存列表会显示它被绑定到了哪些按键。
- **高级触发**：给按键配置双击动作、长按动作。
- **声音**：开关蜂鸣器、测试。
- **设备 / 备份**：查看设备状态与按键布局总览、**屏幕显示**（v5.2.0 的 UI 在设备屏幕上为深色霓虹卡片风；配置卡片本身：当前页 0–5——含网络信息与仅手柄模式可用的游戏模式、背光亮度滑杆 0–100、8 秒自动轮播开关；
  显示屏幕是否就绪、离屏画布 / PSRAM、是否已收到电脑状态 / 天气 / 自定义动画 / 游戏遥测、已收帧数 / 丢帧数、WiFi / NTP / 菜单状态；
  在系统菜单或编码器双击切页时会通过 `DISP:PAGE` 事件自动同步当前页。游戏模式选项需 v5.1.0+ 固件（旧固件置灰），真实设备非手柄模式时点击应用会被拒绝并提示。
  连接 v3 及更早固件时该卡片自动隐藏，v4.0.0 固件按 4 页显示）、
  **WiFi 与在线数据**（v5.0.0+：SSID / 扫描 / 密码 / 清除密码 / 城市 / 经纬度 / 刷新间隔 / 时区 / 开关 / 保存并应用 / 重新连接 / 立即刷新天气 /
  清除 WiFi 配置 / 状态；连接 v4 及更早固件时该卡片自动隐藏，详见 5.2）、导出 / 导入配置 JSON、预设模板、恢复出厂。
  每 5 秒自动刷新设备状态、屏幕状态与 WiFi 状态（WiFi 表单有未保存修改时暂停刷新该卡片），也可点卡片上的“刷新”。
  提示：如果运行了 `pc-agent.py --yield-port`（或共享串口开机自启），无需停止脚本即可连接配置工具，断开后脚本自动恢复推送。
  “恢复出厂配置”发送 `FACTORY`，会清除全部配置并重启（包括屏幕与 WiFi / 在线天气 / 开机动画 / LED 开关）。

### 7.5 连接失败提示怎么处理

> - **串口被其他程序占用**：关掉辅助程序 / 串口监视器 / `pc-agent.py` / 重复的浏览器标签页。
> - **设备无响应**：串口打开了但没有回复，按 7.3 用 `PING` 验证。
> - **串口未释放**：刷新页面（F5）后重新连接。
> - **选中的是电脑自带串口（如 COM1）**：ESP32 的 USB 串口还没出现，先看 3.4。
>
> 配置工具会在连接失败后自动释放串口，并在下次连接前清理残留句柄，
> 一般不需要重启浏览器。修改配置后直接拔线即可，配置保存在 NVS 中。

---

## 8. 串口协议（给高级用户 / 辅助程序用）

如果你想把配置功能合并进自己的 Windows 辅助程序，可以直接发文本命令。
串口参数：**115200, 8N1**，每条命令以 `\n` 结尾。

> 固件 `INFO?` 返回的 `protocol` 当前为 **6**（v5.3.0；新增 `ANIM preset=`、`DISP ...;game=`、`INFO?`/`DISP?` 多游戏与内置动画字段）；v5.1.0 / v5.2.0 为 5；v5.0.0 为 4；v4.0.0 为 3；v3.0.0 及更早为 2。
> 每条文本命令回 `OK` / `ERR:原因` / `JSON:{...}` 之一；设备也可能主动上报事件行（见下文）。

### 读取命令

| 命令 | 返回 |
| --- | --- |
| `PING` | `PONG`（兼容旧辅助程序） |
| `GETMODE` | `MODE:MACRO` / `MODE:GAMEPAD` / `MODE:KEYBOARD` |
| `MODE?` | `JSON:{"mode":"macro"}` |
| `STATUS?` | 模式、运行时间、内存、按键状态/计数、版本；v5.2.0 另含 `pin8` / `pin9`（模式开关两脚原始电平：`0` = 拉低激活，`1` = 上拉释放；正常：宏 `0,1` / 键盘映射 `1,1` / 手柄 `1,0`） |
| `BTN?` | `JSON:{"pressed":[...],"counts":[...]}` |
| `MACRO?macro` | 宏按键 10 个功能 + 编码器配置 |
| `MACRO?gamepad` | 手柄模式编码器配置 + `btnMap`（10 个按键对应的按钮号） |
| `MACRO?neutral` | 键盘映射模式编码器配置 |
| `MAPS?` | 10 个键盘映射（mods/key/action/name） |
| `GMAPS?` | 10 个按键的手柄按钮映射（-1 = 不映射） |
| `CUSTOMS?` | 已启用的自定义快捷键 |
| `ADV?` | 双击/长按配置 |
| `SOUND?` | `JSON:{"enabled":true}` |
| `LOCK?` | `JSON:{"lock":true}`（v3.0.0+） |
| `INFO?` | 固件版本、构建日期、`protocol`（v4 为 3，v5.0.0 为 4，v5.1.0 / v5.2.0 为 5，**v5.3.0 为 6**）、动作数量、能力位 `caps`；v4.0.0+ 另有 `display` 对象；v5.0.0 另有 `"wifi":true`，`display.pages` 为 5；v5.1.0+ 的 `display.pages` 为 6，`caps` 另含 `game-mode` / `enc-dblclick`；v5.3.0 `caps` 追加 `game-hub` / `game-ets2` / `game-cs2` / `anim-presets`，并新增 `games[]`（`{id,key,name}`）与 `animPresets[]`（`{id,name}`） |
| `HELP?` | 一行命令帮助 |
| `DISP?` | 屏幕状态 JSON（v4.0.0+）：`present/page/pageName/auto/bright/width/height/pages/sprite/psram/pc/weather/anim/stream/frames/dropped`；v5.0.0 另含 `wifi/wx/menu/tz/time`；v5.1.0 的 `pages` 为 6 并新增 `game`，`pageName` 可为 `game`；v5.3.0 追加 `gameSel/gameName/gameDirt/gameEts2/gameCs2/animPreset/animName`，`game` 表示**当前所选游戏**遥测是否新鲜 |
| `PC?` | 最近一次电脑状态 JSON（v4.0.0+）：`valid/cpu/mem/gpu/cpuTemp/gpuTemp/up/down/clock/age` |
| `WEA?` | 最近一次天气 JSON（v4.0.0+）：`valid/city/desc/temp/tmin/tmax/hum/code/age`；v5.0.0 另含 `wind/aqi/pm25/source` |
| `WIFI?` | WiFi / 在线天气 / NTP / 系统开关状态 JSON（v5.0.0+）：`enabled/configured/state/ssid/ip/rssi/city/lat/lon/wx/wxInterval/tz/timeSynced/time/weather/source/weatherAge/err/led/bootAnim/connects/failures/disconnects/wxFetches/wxFails`（**永不回传密码**） |
| `PERF?` | v5.6.1 性能诊断 JSON：`frames/frameAvgUs/frameMaxUs/pushes/pushAvgUs/pushMaxUs/loopMaxUs/heap/minHeap/psramSize/psramFree/canvasPsram/hidGuards/uptime`（推屏帧数、整帧与纯推屏耗时、loop 最长耗时、堆与 PSRAM、画布是否在 PSRAM、v5.6.2 追加 `hidGuards` 空闲 HID 释放守护执行次数、运行秒数） |
| `PERF reset` | v5.6.1：清零性能统计（v5.6.2 起同时清零 `hidGuards`），回复 `OK` |

`DISP?` 字段说明：

| 字段 | 含义 |
| --- | --- |
| `present` | 屏幕驱动是否初始化成功（没接屏幕 / 初始化失败为 `false`，其余功能仍正常） |
| `page` / `pageName` | 当前页 0–5 / `status`、`pc`、`weather`、`anim`、`net`、`game`（v5.1.0 起 `game` 仅手柄模式会出现；v5.0.0 为 0–4；v4.0.0 为 0–3 无 `net`） |
| `auto` / `bright` | 是否开启 8 秒自动轮播 / 背光亮度 0–100 |
| `width` / `height` / `pages` | 固定为 `160` / `128` / `6`（v5.1.0；v5.0.0 为 `5`，v4.0.0 为 `4`） |
| `sprite` / `psram` | 是否成功分配离屏画布 / 是否检测到 PSRAM |
| `pc` / `weather` / `anim` | 是否已收到电脑状态 / 天气 / 自定义动画帧（`weather` 在 v5 也包含设备端在线天气） |
| `stream` | 当前是否处于二进制推帧模式 |
| `frames` / `dropped` | 已收到的自定义动画帧数 / 因处理不过来丢弃的帧数 |
| `game` | 当前所选游戏的遥测是否有效（v5.1.0 仅 DiRT：2.5 秒内收到 UDP 20778；v5.3 按 `gameSel` 对应 DiRT / ETS2 / CS2，分别有 2.5–3 秒超时；`true` = 仪表 / 面板数据有效，`false` = 等待动画） |
| `gameSel` / `gameName` | v5.3.0：游戏中心当前游戏编号 0–2 / 键名 `dirt`、`ets2`、`cs2` |
| `gameDirt` / `gameEts2` / `gameCs2` | v5.3.0：三个游戏各自是否在超时内收到有效遥测（与当前选择无关） |
| `animPreset` / `animName` | v5.3.0：当前内置动画预设 0–4 / 中文名（如 `代码编译 02`） |
| `wifi` | v5.0.0：WiFi 状态 `off`（关闭）/ `noconfig`（未配置）/ `connecting` / `connected` / `failed` |
| `wx` | v5.0.0：在线天气开关 `wxOn` 是否开启 |
| `menu` | v5.0.0：屏幕系统菜单（含子页面）当前是否打开 |
| `tz` | v5.0.0：当前 POSIX 时区规则（默认 `CST-8`） |
| `time` | v5.0.0：NTP 已校时时的本地时间 `YYYY-MM-DD HH:MM:SS`，未校时为空串 `""` |

`WIFI?` 字段说明（v5.0.0+）：

| 字段 | 含义 |
| --- | --- |
| `enabled` / `configured` | WiFi 总开关 `wifiOn` / 是否已保存 SSID |
| `state` | `off` / `noconfig` / `connecting` / `connected` / `failed`（含义同 `DISP?` 的 `wifi`） |
| `ssid` / `ip` / `rssi` | 已保存的 SSID / 连接后的 IPv4 地址（未连接为空串）/ 信号强度 dBm（未连接为 0） |
| `city` / `lat` / `lon` | 天气地点（城市名 / 经纬度字符串，可为空串） |
| `wx` / `wxInterval` | 在线天气开关 / 刷新间隔（分钟，5–120） |
| `tz` / `timeSynced` / `time` | POSIX 时区规则 / 是否已 NTP 校时 / 本地时间字符串（未同步为空串） |
| `weather` / `source` / `weatherAge` | 是否有天气数据 / 最近来源 `wifi` 或 `pc` / 距上次更新的秒数（无数据为 0） |
| `err` | 最近一次在线天气失败原因（成功或未尝试时为空串） |
| `led` / `bootAnim` | LED 指示灯开关 `ledOn` / 开机动画开关 `bootAnim` |
| `connects` / `failures` / `disconnects` | WiFi 累计连接成功 / 失败 / 掉线次数 |
| `wxFetches` / `wxFails` | 在线天气累计成功 / 连续失败次数（成功后 `wxFails` 清零） |

`PC?` / `WEA?` 的 `age` 为距上次写入的秒数（未收到数据时 `valid:false`、`age:0`）。
`WEA?` 的 `source` 为 `wifi`（设备在线获取）或 `pc`（`pc-agent.py` 或串口 `WEA` 写入）；`wind`（km/h）、`aqi`（欧洲 AQI）、`pm25`（µg/m³）未知时为 `-1`。

### 写入命令

| 命令 | 说明 |
| --- | --- |
| `SAVE mode=macro;btn0=0;btn1=1;enc=0;encSw=17` | 保存宏按键/编码器 |
| `SAVE mode=gamepad;enc=0;encSw=17` | 保存手柄模式编码器 |
| `SAVE mode=neutral;enc=0;encSw=17` | 保存键盘映射模式编码器 |
| `SETMAP idx=0;mods=1;key=99;name=复制` | 设置某个键盘映射（组合键） |
| `SETMAP idx=0;action=4;name=音量+` | 把某个键直接绑到内置动作/自定义快捷键（v3.0.0+） |
| `SETMAP idx=0;action=-1` | 从“动作”切回“组合键”（v3.0.0+） |
| `SETGMAP idx=0;btn=11` | 把按键 1 映射成 Start；`btn=-1` 表示不发送（v3.0.0+） |
| `RESETGMAP` | 手柄映射恢复为按键 1–10 → 按钮 1–10（v3.0.0+） |
| `CLEARMAP idx=0` | 清除某个映射 |
| `RESETMAPS` | 重置全部映射 |
| `RESETCOUNTS` | 按键计数清零 |
| `CUSTOMSAVE id=-1;mods=1;key=99;name=打开软件` | 新建/编辑自定义快捷键（id=-1 表示新建） |
| `CUSTOMDEL id=0` | 删除自定义快捷键 |
| `ADVSAVE i0=17,17,0;i1=0,0,3;...` | 保存双击/长按（动作,动作,flags） |
| `SOUND 1` / `SOUND 0` | 开/关蜂鸣器 |
| `SOUNDTEST` | 测试蜂鸣器 |
| `LOCK 1` / `LOCK 0` | 锁定 / 解锁 HID 输出：锁定期间不往电脑发送任何按键，但事件与蜂鸣照常（v3.0.0+）；v5.6.2 起仅当 DTR 持续 ≥4s 的配置工具连接断开 / 掉线时自动解锁，`pc-agent --yield-port` 的短 DTR 脉冲不会误清锁定 |
| `DISP page=0..5\|status\|pc\|weather\|anim\|net\|game\|next\|prev;auto=0\|1;bright=0..100[;game=dirt\|ets2\|cs2\|next\|prev\|0..2]` | 设置屏幕当前页 / 8 秒自动轮播 / 背光亮度（`bright` 也可写作 `brightness`）；可只传其中部分字段，设置写入 NVS（`dispPage` 只保存普通页 0–4，游戏页不写入）；未知字段返回 `ERR:unknown field`；非法页返回 `ERR:bad page`；v5.1.0 起支持 `game` / `5`，但**仅手柄模式可用**（其他模式返回 `ERR:game only in gamepad`），`next` / `prev` 自动跳过当前模式下不可用的页面（v4.0.0+）。v5.3.0 的 `game=` 选择游戏中心当前游戏（`dirt/ets2/cs2/next/prev/0..2`，写入 NVS `gameSel`；非法值返回 `ERR:bad game`） |
| `PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..` | 写入电脑状态并显示到 PC 页；`cpu`/`mem` 必填（0–100），`gpu` 为 -1 或 0–100，温度 -999 或 -100–200，`up`/`down` 0–1000000，`clock` 0–10000（v4.0.0+） |
| `WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..][;source=pc]` | 写入天气并显示到 WEATHER 页（来源标为 `pc`，覆盖在线天气）；`temp` 必填（-90–70），`hum` 为 -1 或 0–100，`code` 为 WMO 天气代码 0–99；v5.0.0 可选 `wind`（-1–300 km/h）、`aqi`（-1–500）、`pm25`（-1–2000），`city` 按 11 列、`desc` 按 15 列 UTF-8 截断（v4.0.0+） |
| `WIFI on=0\|1;ssid=..[;pass=..];city=..;lat=..;lon=..;wx=0\|1;wxinterval=5..120;tz=..;refresh=0\|1` | 保存并应用 WiFi / 在线天气 / 时区配置（写入 NVS；可只传部分字段；`on`/`ssid`/`pass` 变化立即重连，`city`/`lat`/`lon`/`wx`/`wxinterval` 变化立即重新获取天气，`tz` 变化且已连接时重新校时；`refresh=1` 立即刷新天气）；字段别名与错误见 8.2（v5.0.0+） |
| `WIFI scan` / `WIFI connect` / `WIFI refresh` / `WIFI reset` | 扫描附近网络（阻塞约 2–4 秒，返回 JSON，最多 24 个）/ 强制重连已保存网络（无 SSID 返回 `ERR:no ssid`）/ 立即刷新在线天气 / 清除已保存 SSID 与密码并关闭射频；均回复 `OK`（scan 为 JSON）（v5.0.0+，见 8.2） |
| `ANIM preset=0..4\|next\|prev` | v5.3.0：选择内置动画预设（0 黑客代码雨 01 / 1 代码编译 02 / 2 霓虹波形 03 / 3 星际穿越 04 / 4 霓虹弹球 05），写入 NVS `animPreset`，同时清除自定义帧让所选内置动画立即显示；未知字段返回 `ERR:unknown field`，非法预设 `ERR:bad preset` |
| `ANIMSTREAM` | 自动切到动画页并持久化；回复 `OK` 后进入二进制推帧模式（见 8.1；固件无屏幕 / 画布时返回 `ERR:no display` / `ERR:no anim buffer`）（v4.0.0+） |
| `ANIMCLEAR` | 清除已收到的自定义动画帧，动画页回到当前所选内置动画（v4.0.0+；v5.3 起为 `animPreset` 对应动画） |
| `FACTORY` | 恢复出厂并重启（执行 `prefs.clear()` 清空全部配置：按键、映射、自定义、声音、`dispPage` / `dispAuto` / `dispBright` 以及 v5 的 WiFi / 在线天气 / 时区 / `ledOn` / `bootAnim`） |

返回约定：

- 成功：`OK`
- 失败：`ERR:原因`
- 数据：`JSON:{...}`（单行）
- 事件：
  - `SOUND:...`、`BTN_ACTION ...`、`BRIGHTNESS:n`、`WHEEL:n`（旧辅助程序使用的这几类输出保持原样）
  - `DISP:PAGE=n`：v4.0.0 在长按编码器切页时上报；v5.0.0 在屏幕系统菜单“显示页面”里短按确认时上报（`n` 为 0–4）；
    **v5.1.0 起编码器双击切页也会上报**（菜单确认同样上报），普通模式 `n` 为 0–4，手柄模式可为 0–5（游戏页）；
    v5.3.0 游戏页长按退出回到最近普通页时也上报 `DISP:PAGE=n`（`DISP` 命令、自动轮播与配置工具设置页面都不上报；配置工具通过 `DISP?` 刷新）
  - `GAME:SEL=n`：v5.3.0 游戏页内双击编码器切换游戏时上报（`0`=DiRT Rally 2.0，`1`=欧卡2，`2`=CS2）

名称最长 63 字节（约 21 个汉字），名称里不要使用 `;` 和 `=`。

> **能力位 `caps`（v3.0.0+）**：`INFO?` 返回 `lock` / `mouse` / `action-map` / `neutral-advanced` /
> `gamepad-map` / `enc-extra`，表示固件支持锁定、原生鼠标滚轮、键盘映射绑动作、
> 键盘映射支持双击长按、手柄按键可重映射、编码器 7–9 号动作（鼠标横滚、左摇杆、十字键）。
> 自己写上位机时先读 `caps`，再决定发哪些命令，就不会在旧固件上报错。
>
> **v4.0.0 追加**：`protocol` 升为 `3`，`INFO?` 新增
> `"display":{"driver":"ST7735S","width":160,"height":128,"pages":4}`，
> `caps` 追加 `display` / `pc-stats` / `weather` / `anim-stream`。
> `caps` 含 `display` 并不代表屏幕一定接好（没接屏幕也会列出该能力位），以 `DISP?` 的 `present` 为准；
> 旧固件没有 `display` 能力位，配置工具与 `pc-agent.py` 据此拒绝发送屏幕命令。
>
> **v5.0.0 追加**：`protocol` 升为 `4`，`INFO?` 新增 `"wifi":true`，`display.pages` 改为 `5`，
> `caps` 追加 `wifi` / `ntp` / `aqi` / `screen-menu` / `utf8`。
> 自己写上位机时可用 `caps` 含 `wifi`（或 `protocol>=4`）判断是否支持 `WIFI` 命令与 `WEA` 的 `wind`/`aqi`/`pm25` 字段
> （`pc-agent.py` 即按 `aqi` 能力位 / `protocol` 自动裁剪 `WEA`）。
>
> **v5.1.0 追加**：`protocol` 升为 `5`，`INFO?` 的 `display.pages` 改为 `6`，`caps` 追加 `game-mode` / `enc-dblclick`；
> `DISP?` 的 `pages` 为 `6` 并新增 `game` 字段；`DISP:PAGE=n` / `DISP page=game` 支持游戏模式页（仅手柄模式）。
> 自己写上位机时用 `caps` 含 `game-mode` 判断是否支持游戏模式页，用 `enc-dblclick` 判断是否有编码器双击切页。
>
> **v5.2.0 追加**：`protocol` 保持 `5`；`STATUS?` 追加 `pin8` / `pin9`（模式开关两脚原始电平）。
>
> **v5.3.0 追加**：`protocol` 升为 **`6`**；`INFO?` 的 `caps` 追加 `game-hub` / `game-ets2` / `game-cs2` / `anim-presets`，新增 `games[]` / `animPresets[]`；
> `DISP?` 追加 `gameSel/gameName/gameDirt/gameEts2/gameCs2/animPreset/animName`；新增 `ANIM preset=...` 与 `DISP ...;game=...`；
> 游戏页双击切游戏上报 `GAME:SEL=n`，长按退出回到最近普通页。设备新增 WiFi UDP **20779**（magic `MP`，type 1=ETS2 48 字节 / type 2=CS2 36 字节，小端），由 `pc-agent.py` v5.3.0 后台桥接发送。
>
> **v5.6.1 追加**：`protocol` 升为 **`10`**，`caps` 追加 `perf-stats`；新增 `PERF?` / `PERF reset` 性能诊断命令。其余命令与字段与 v5.6.0 完全一致（`protocol 9` 新增 `MUSIC?` 的 `level/beat/audioActive/spectrum[16]` 与 `music-spectrum` 能力位保持不变）。
>
> **v5.6.2 追加**：`protocol` 保持 **`10`**，无新增命令 / 能力位；`PERF?` 追加 `hidGuards` 字段（`PERF reset` 同时清零）；`LOCK` 自动解锁改为仅对 DTR 持续 ≥4s 的连接断开生效；其余命令与字段与 v5.6.1 完全一致。

### 8.1 二进制动画推帧协议（ANIMSTREAM，v4.0.0+）

`ANIMSTREAM` 回复 `OK` 后，串口从“逐行文本”切换为“二进制帧”，直到收到结束标记：

```text
发给设备：ANIMSTREAM\n              → 设备回 OK（并切到动画页）
发一帧：  [A5] [5A] [01] + 160×128×2 = 40960 字节 RGB565 大端像素
发多帧：  重复上面的帧结构
结束：    [A5] [5A] [00]              → 设备退出推流、回到文本协议，回 OK（屏幕保持最后一帧）
```

- 像素格式：每像素 2 字节，**高字节在前（大端）RGB565**（`R5 G6 B5`），逐行从左到右、从上到下，共 160×128 像素，**无行填充**。
- 收到一帧后固件在下一次刷新时整屏推送到 ST7735S；来不及绘制的新帧会被丢弃并计入 `DISP?` 的 `dropped`。
- **超时**：推流模式下超过 **3 秒**没有收到任何字节，固件自动退出推流模式并输出 `ERR:anim timeout`；之后可直接继续发文本命令。
- 推流期间固件只接收二进制数据，**不能解析文本命令**；要发 `PC` / `WEA` 等命令，必须先发 `[A5 5A 00]` 并等到 `OK`。
- 自定义帧只保存在内存中，`ANIMCLEAR` 清除后回到内置动画；断电 / 重启后同样回到内置动画（Phase 2 计划用 LittleFS 持久化）。
- 参考实现见 `pc-tool/pc-agent.py`（`Agent.enter_stream` / `_send_frame` / `leave_stream`）。

### 8.2 设备端 WiFi / 在线天气 / NTP 命令（v5.0.0+）

#### `WIFI ...` 参数与校验

命令格式：`WIFI key=value;key=value;...`（`key=value` 以 `;` 分隔，值不能包含 `;`，首尾空白会被去掉）。
可只传需要修改的字段；没有配置字段（例如只有 `refresh=1`）时不会写 NVS。

| 字段（别名） | 取值 / 限制 | 说明 |
| --- | --- | --- |
| `on`（`enabled` / `wifi`） | `1/0`、`true/false`、`on/off` | WiFi 总开关 `wifiOn`；关闭立即断开射频，开启立即连接 |
| `ssid` | 最多 32 字节，可为空串 | 网络名称；为空时视为未配置（射频关闭，`state:"noconfig"`） |
| `pass`（`password`） | 最多 64 字节，可为空串 | **只有出现 `pass` 键（即使为空）才更新密码**；空密码 = 开放网络；省略 `pass` 保留已保存密码 |
| `city` | 最多 32 字节，可为空串 | 天气城市名（地理编码 + 显示）；为空且无经纬度时显示“当前位置” |
| `lat` / `lon` | 严格十进制，纬度 -90..90、经度 -180..180；空串表示清除 | 二者都非空时直接按坐标查询；只填一个会导致天气报错 `latlon incomplete` |
| `wx`（`weather`） | `1/0`、`true/false`、`on/off` | 在线天气开关 `wxOn` |
| `wxinterval`（`interval`） | 整数 5–120 | 在线天气刷新间隔（分钟） |
| `tz` | 1–40 字节（去掉首尾空白后） | POSIX 时区规则，默认 `CST-8`（北京时间） |
| `refresh` | `1/0`、`true/false`、`on/off` | `refresh=1` 等同 `WIFI refresh`，立即请求刷新在线天气 |

- 校验失败返回：`ERR:empty`（没有任何 `key=value`）、`ERR:bad on` / `bad wx` / `bad refresh`、`ERR:ssid too long`、`ERR:pass too long`、
  `ERR:city too long`、`ERR:bad lat` / `bad lon`、`ERR:bad interval`、`ERR:bad tz`、`ERR:unknown field`。任一字段失败整条命令不生效。
- 成功回复 `OK`，写入 NVS 并立即应用：
  - `on` / `ssid` / `pass` 变化，或 `on=0` / `ssid=` 为空：立即重连或断开射频；
  - `city` / `lat` / `lon` 变化：清空地理编码缓存并立即重新获取天气；`wx` 打开或 `wxinterval` 变化：重新计时并尽快获取；
  - `tz` 变化且当前已连接：重新启动 NTP 校时；
  - `refresh=1`：设置强制刷新标志（真正拉取需 WiFi 已连接且在线天气开启）。
- `WIFI?` 永不回传密码；`pass=` 只能由上位机显式发送。

```text
WIFI on=1;ssid=MyWiFi;pass=secret;city=北京;lat=39.90;lon=116.40;wx=1;wxinterval=15;tz=CST-8
WIFI on=1;ssid=OpenWiFi;pass=            # 开放网络（或清除已保存密码）
WIFI on=1;ssid=MyWiFi                    # OK：省略 pass → 保留已保存密码
WIFI city=上海;wx=1                       # 只改城市并打开在线天气 → 立即重新获取
WIFI refresh=1                           # 立即刷新在线天气
```

#### `WIFI scan`

阻塞扫描附近 WiFi（约 2–4 秒；期间不处理按键 / 屏幕），按信号强度从强到弱排序并去重（同名保留最强），**最多返回 24 个**，跳过隐藏网络（空 SSID）。
返回一行 JSON：

```json
JSON:{"networks":[{"ssid":"MyWiFi","rssi":-52,"enc":1},{"ssid":"Guest","rssi":-71,"enc":0}]}
```

`rssi` 为 dBm；`enc` 为 `1` 表示加密网络，`0` 表示开放网络。配置工具“扫描附近 WiFi”使用 15 秒超时等待该 JSON。

#### `WIFI connect` / `WIFI refresh` / `WIFI reset`

- `WIFI connect`：强制重新连接已保存的网络（若 WiFi 总开关为关会同时把 `wifiOn` 置为 `true` 并写 NVS），同时重置在线天气刷新计时；没有已保存 SSID 时返回 `ERR:no ssid`。
- `WIFI refresh`：请求立即刷新在线天气（等同 `WIFI ...;refresh=1`），总是回复 `OK`；实际刷新需要 `wifiOn=true`、`wxOn=true`、已保存 SSID 且 `state=connected`。
- `WIFI reset`：清除已保存的 `wifiSsid` 与 `wifiPass` 并断开射频（`state` 变为 `off`/`noconfig`）；城市、经纬度、刷新间隔、时区、开关等其它设置保持不变；回复 `OK`。

#### `WEA` 扩展字段（v5.0.0）

`WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..][;source=pc]`

- `wind`：-1 或 0–300（km/h，-1 = 未知），越界返回 `ERR:bad wind`；
- `aqi`：-1 或 0–500（欧洲 AQI，-1 = 未知），越界返回 `ERR:bad aqi`；
- `pm25`：-1 或 0–2000（µg/m³，-1 = 未知），越界返回 `ERR:bad pm25`；
- `source=pc`：把来源标为电脑推送（固件对 `WEA` 命令默认即写为 `pc`）；未知字段返回 `ERR:unknown field`。
- v4.0.0 固件不认识这些可选字段（返回 `ERR:unknown field`），v5.0.0+ 的 `pc-agent.py` 检测到 v4 固件时会自动省略它们。
- v5.1.0 的游戏模式遥测走独立 UDP 端口 20778（不是串口命令），详见 5.4。

#### 在线天气 / NTP 的行为要点

- 非阻塞 WiFi 状态机：连接超时 25 秒 → 失败后 15 秒重试；已连接掉线 2 秒后重连；无 SSID 或 `wifiOn=false` 时射频关闭。
- 连上后启动 NTP（`ntp.aliyun.com` / `ntp.tencent.com` / `pool.ntp.org`，`configTzTime(tz,...)`）并立即拉取一次在线天气。
- 在线天气拉取顺序：解析经纬度（填了经纬度直接用，否则 `geocoding-api.open-meteo.com`）→ `api.open-meteo.com` 预报 → `air-quality-api.open-meteo.com` 空气质量（失败只把 AQI / PM2.5 置 `-1`）。
- 成功后 `wxFetches++`、`wxFails=0`、下次刷新 = 当前 + `wxinterval` 分钟；失败 `wxFails++`、`err` 记录原因、30 秒后重试。
- 二进制推流（`ANIMSTREAM` 激活）期间不执行在线天气刷新，避免 HTTP 阻塞导致 3 秒推流超时。
- 在线天气成功时 `source="wifi"`；收到 `WEA` 命令后 `source="pc"` 并覆盖天气字段，直到下一次在线刷新。

---

## 9. 关于“让改键更简单”的几种方案

这次采用的是最省事、改造成本最低的一种。顺便把其他思路列出来，方便以后升级：

| 方案 | 体验 | 成本 | 说明 |
| --- | --- | --- | --- |
| **USB 串口 + 电脑网页（本方案）** | 插线 → 打开网页 → 点“学习”按键 | 低 | 不用装软件、不用 WiFi 也能改键，界面和原来网页几乎一样 |
| 合并进现有 Windows 辅助程序 | 最好（一个程序全搞定） | 中 | 你已有辅助程序，把本文第 8 节的协议接进去即可 |
| 设备上直接改（编码器 + 蜂鸣器/LED/小屏） | 不用电脑 | 中 | v5 的屏幕系统菜单可直接切换页面、轮播、亮度、WiFi / 在线天气 / 开机动画 / 声音 / LED 等开关；v5.1 编码器双击可快速切页、手柄模式自动显示游戏仪表；但**改键仍然要靠电脑网页**，没有按键编辑器 |
| 自定义动画离线存储（Phase 2 规划） | 不接电脑也能播自定义动画 | 中 | 用 LittleFS 分区存帧，配置工具网页上传，断电不丢 |
| USB 模拟 U 盘，改 `config.ini` | 像改文本文件一样 | 高 | 需要 USB MSC + 文件系统，代码量较大 |
| 自定义 HID 接口 + 网页 WebHID | 不用 COM 口，和辅助程序不冲突 | 高 | 需要自己写 HID 描述符和上位机协议 |

如果你希望“完全不用打开网页”，最实用的下一步是：
把 `config-tool.html` 里的命令接到你的 Windows 辅助程序里，做成托盘菜单，
例如“设置按键 3 → 学习按键”。协议已经准备好了。

---

## 10. 常见问题

### 10.1 先按症状定位

| 现象 | 最可能原因 | 处理 |
| --- | --- | --- |
| 开发板菜单里没有 `ESP32S3 Dev Module` | ESP32 开发板包没装 / URL 填错 | 按 **3.0.2** 安装 **ESP32 by Espressif Systems** |
| 端口菜单是灰的 / 只有 `COM1` | USB 转串口驱动没装、线不对、USB 口不对 | 按 **3.0.3** 装 CH340 / CP210x 驱动，换数据线 |
| 设备管理器有黄色感叹号 / “未知设备” | 缺少 USB 转串口驱动 | 装对应驱动后拔插 USB |
| 编译报 `LovyanGFX.hpp: No such file or directory` | 没装 LovyanGFX 库（v4 / v5 必需） | 库管理器安装 **LovyanGFX by lovyan03**（v1.2.28 验证），重新打开工程编译 |
| 编译报 `Sketch too big` / 固件占约 104% | 分区选成了默认 1.25MB 应用分区（v5 固件约 1.36MB） | `Tools → Partition Scheme` 选 **Huge APP (3MB No OTA/1MB SPIFFS)**（`PartitionScheme=huge_app`）后重新编译 |
| 上传报 `Failed to connect` / `No serial data received` | 板子没进下载模式 | BOOT + RESET 后重试，速度降到 115200 |
| 上传报 `Access denied` / 端口被占用 | 串口监视器、`pc-agent.py` 或配置工具正占用 COM | 关闭占用程序后重试 |
| 设备管理器只有 HID 键盘/手柄，没有 `COMx` | `USB Mode` 选成了 `Hardware CDC and JTAG`，或 `USB CDC On Boot` 没开 | 按 **3.1** 重设两项并重新烧录 |
| 有 `COMx`，但提示“设备无响应” | 选错 COM 口 / 烧的不是本固件 / 设备没复位 | 按 **7.3** 用串口监视器发 `PING` 验证 |
| 提示“串口被其他程序占用” | 辅助程序、串口监视器、`pc-agent.py`、重复的浏览器标签页 | 关闭后断开重连，必要时 F5 |
| 提示“选中的是电脑自带串口（如 COM1）” | ESP32 的 USB 串口还没出现 | 先解决“没有 COMx” |
| 上传时找不到端口 | 板子没进下载模式，或端口被占用 | BOOT + RESET，见 3.3 |
| 页面还是旧界面/旧按钮 | 浏览器缓存 | `Ctrl + F5` 强制刷新 |
| 连接后设备重启一下 | USB 重新枚举，正常现象 | 等 2 秒再点连接 |
| 屏幕不亮 / 白屏 / 花屏 / 一直重启 | TFT 接线、供电、PSRAM 选项不对 | 确认 `VCC` 接 **3.3V**、GND 共地、SCL=39 / SDA=40 / CS=41 / DC=42 / RES=47 / BLK=1；`PSRAM = OPI PSRAM`；发 `DISP?` 看 `present`（见 4.6、`wiring.zh-CN.md` 第 13 节） |
| 画面颠倒 / 颜色反相 / 红蓝互换 / 边缘偏移 | 模块批次差异 | 改 `TFT_ROTATION` / `TFT_INVERT_COLOR` / `TFT_RGB_ORDER` / `TFT_OFFSET_X` / `TFT_OFFSET_Y` 后重新编译（见 4.6） |
| 亮度调到 0 后屏幕全黑 | 背光 PWM 占空比为 0 | 发 `DISP bright=80` 或用配置工具滑杆恢复；不用调光时 BLK 接 3V3 并设 `TFT_BL_PIN=-1` |
| 长按编码器没打开系统菜单 | 按住时间不足 0.65 秒 / 编码器按键没接 / 菜单内手势不同 | 持续按住 ≥ 0.65 秒；检查按键接 GPIO14 与 GND；菜单里旋转选择 / 调值、短按确认、长按返回（见 5.3） |
| 双击编码器不切页 / 单击动作慢半拍 | 两次短按间隔超过 0.32 秒；或单击动作本来就会延后约 0.32 秒等双击判定 | 在 0.32 秒内完成两次短按；只按一下时等约 0.32 秒才会执行原配置动作；长按 ≥ 0.65 秒仍直接开菜单 |
| 看不到“游戏模式”页 / 无法切到游戏模式 | 当前不是手柄（GAMEPAD）模式 | 把模式开关拨到手柄档位（GPIO9 接 GND）：进入手柄模式自动显示游戏页；其他模式下列表 / 双击 / `DISP` 都会跳过游戏页并返回 `ERR:game only in gamepad` |
| 游戏模式一直显示“等待游戏启动…” / 没有仪表 | 没收到 DiRT Rally 2.0 UDP 遥测（端口 20778） | 确认 `WIFI?` 的 `state` 为 `connected`（NET 页有 IP）；在遥测发送端把目标设为「设备 IP:20778」；电脑与设备同一局域网 / 关闭 AP 隔离 / 防火墙放行；收到包后 `DISP?` 的 `game` 为 `true`（见 5.4） |
| 从键盘映射拨到手柄模式，屏幕 / LED 仍显示键盘映射 | 模式开关 / 接线问题（GPIO9 没被拉低）或旧固件偶发误判 | 发 `STATUS?` 看 `pin8` / `pin9`：手柄档应 `pin8=1,pin9=0`；若 `pin9` 恒为 `1`，检查开关公共端是否接 GND、GPIO9 接线 / 开关触点（v5.2.0 已加 3 次多数采样） |
| 动画页怎么放自己的 GIF？ | 旧方式要运行 `pc-agent.py --gif` | v5.2.0 起在配置工具“动画页 · 本地 GIF / 图片推流”卡片选择本地 GIF → “开始推流到动画页”（浏览器解析，无需 pc-agent.py，见 5.6）；或继续用 `python pc-tool/pc-agent.py --gif 文件.gif` |
| 电脑状态 / 动画页一直显示等待提示 | 没运行 `pc-agent.py`，或数据未推送 | 运行 `python pc-tool/pc-agent.py`（GIF 加 `--gif`，见 5.5）；天气页可改用设备端在线 WiFi（见下） |
| 屏幕不显示 WiFi / 天气 / 时间，NET 页提示未配置 | 还没在配置工具填写 WiFi，或连接失败 | “设备 / 备份”页“WiFi 与在线数据”卡片填 SSID / 密码并点“保存并应用 WiFi”；发 `WIFI?` 看 `state` 与 `err`（见 5.2） |
| WiFi 保存后一直连不上 | SSID / 密码错误、路由器为 5GHz-only、信号弱 | 重新扫描选择网络并核对密码；看 `WIFI?` 的 `state` / `failures` / `err`；单次超时 25 秒、失败后每 15 秒自动重试 |
| 在线天气 / AQI 不更新 | WiFi 未连上、在线天气开关关闭，或正在推 GIF | 确认 `WIFI?` 的 `state` 为 `connected` 且 `wx` 为 `true`；系统菜单“在线天气”打开；失败 30 秒后自动重试；推流期间暂停刷新 |
| 天气页显示“电脑推送”而不是“WiFi 在线” | 最后一条 `WEA` 来自 `pc-agent.py`（覆盖了在线天气） | 让设备端再刷新一次在线天气（菜单“立即刷新天气”/ `WIFI refresh` / 配置工具按钮），或停掉带 `--city/--lat/--lon` 的 `pc-agent.py` |
| 时间显示 `--` / `WIFI?` 的 `timeSynced:false` | NTP 尚未同步（刚连上 WiFi），或 `tz` 不是合法 POSIX 规则 | 等几秒后重发 `WIFI?`；确认 `tz` 为 `CST-8` 这类 POSIX 写法（不是 `UTC+8`） |
| 开机动画想跳过 / 想关掉 | 默认约 5 秒（LED + 蜂鸣器 + 进度条） | 系统菜单把“开机动画”设为关（或 `bootAnim=false`）；`FACTORY` / 恢复出厂会恢复默认开启 |
| 配置工具里看不到“WiFi 与在线数据”卡片 | 设备是 v4 及更早固件，或界面版本不匹配 | 确认 `INFO?` 的 `caps` 含 `wifi`；烧录 v5.0.0+ 固件（当前 v5.2.0）并把“界面版本”切到 `v5.2.0` |
| 配置工具总连不上 / 串口被 `pc-agent.py` 占用 | 常规模式独占串口 | 改用 `pc-agent.py --yield-port`（推送后释放串口），或运行 `install-autostart.ps1` 安装默认共享串口的开机自启（见 5.5）；GIF 推流不能共享 |
| `pc-agent.py` 开机没有自动运行 | 未安装自启 / Python 路径或依赖变化 / 启动失败 | 重新运行 `powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1`，查看 `%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log`；`-Remove` 卸载 |
| `pc-agent.py` 提示固件过旧并退出（退出码 2） | 固件不是 v4.0.0+ | 烧录 v4.0.0 及以上固件（当前 v5.2.0）；`INFO?` 需含 `protocol>=3` 与 `display` |
| `pc-agent.py` 报串口占用 / `PermissionError` | 配置工具或串口监视器占着 COM 口 | 关闭占用程序；用 `--list-ports` 确认端口，`--port COMx` 指定 |
| 电脑状态页 CPU / GPU 温度显示 `--` | Windows 上 psutil 无 CPU 温度；GPU 非 NVIDIA 或缺 `nvidia-smi` | 正常现象，其余数据不受影响 |
| 推 GIF 很慢 / 几乎不动 | 板子走 CH340/CP2102 等 UART 口，115200 带宽不足 | 改用板子的原生 USB 口（VID `0x303A`，`pc-agent.py` 自动优先） |
| 串口监视器打不开 | 配置工具或 `pc-agent.py` 正占用串口 | 先关闭占用程序 |

### 10.2 详细说明

**Q：v5.2.0 必须接屏幕 / 必须配置 WiFi 才能用吗？**

A：都不必须。不接屏幕时固件照常作为 3 模式键盘 / 手柄与 USB 串口配置工具工作，
只是 `DISP?` 返回 `"present":false`，屏幕相关页面看不到；配置工具“屏幕显示”卡片会提示未检测到屏幕。
不接屏幕但仍想少占引脚时，可把 `TFT_BL_PIN` 设为 `-1`，并把 TFT 相关引脚留空。
不配置 WiFi 时设备完全离线可用：设备状态页、动画页（内置动画）、电脑状态（`pc-agent.py`）、系统菜单与所有配置功能照常工作；
配置 WiFi 后才会启用在线天气 / 空气质量 / NTP 校时、第 5 页网络信息与第 6 页游戏模式的 UDP 遥测仪表（游戏页在无 WiFi 时显示“WiFi 未连接”等待画面）。

**Q：编译报 `LovyanGFX.hpp: No such file or directory`？**

A：v4.0.0 起的 ST7735S 驱动与 v5.0.0 的中文字库（`efontCN_12`）都使用 LovyanGFX。用 Arduino IDE 库管理器搜索安装 **LovyanGFX by lovyan03**
（本项目在 v1.2.28 验证），或从 <https://github.com/lovyan03/LovyanGFX> 下载 ZIP 用
**Sketch → Include Library → Add .ZIP Library…** 导入；装完重新打开 `ESP32-S3-MacroPad.ino` 编译。
旧版 v3 / v2 固件不需要这个库。

**Q：编译报 `Sketch too big`（固件占约 105%）？**

A：v5.2.0 固件含 LovyanGFX、中文字库、WiFi / HTTP / NTP 与游戏遥测，编译约 **1,378,427 字节**；
默认 1.25MB 应用分区上限只有 1,310,720 字节，放不下。在 Arduino IDE 把
**Tools → Partition Scheme** 改成 **`Huge APP (3MB No OTA/1MB SPIFFS)`** 后重新编译即可（约占 3MB 分区的 43%，全局变量 92,796 字节 / 28%）。
命令行编译用 `PartitionScheme=huge_app`。v4 固件约 502KB，也兼容这个分区设置。

**Q：烧录后屏幕不亮 / 白屏 / 花屏 / 设备反复重启？**

A：按顺序检查：

1. 模块 `VCC` 必须接 **3.3V**，`GND` 与开发板共地；不要接 5V。
2. 引脚：`SCL→GPIO39`、`SDA→GPIO40`、`CS→GPIO41`、`DC→GPIO42`、`RES→GPIO47`、`BLK→GPIO1`（不要接成 MISO/其他脚）。
3. N16R8 / N8R8 等 8MB Octal PSRAM 模组，Arduino IDE 的 **`PSRAM` 必须选 `OPI PSRAM`**（`PSRAM=opi`）；
   选错常见表现就是不断重启、白屏或黑屏。
4. 杜邦线尽量短（≤ 15cm），检查是否接触不良。
5. 串口发 `DISP?` 看 `present` 和 `psram` / `sprite`；也可在配置工具“屏幕显示”卡片查看状态。
6. 仍不行参考 `wiring.zh-CN.md` 第 13 节 TFT 故障速查。

**Q：屏幕颜色反相 / 红蓝互换 / 画面上下颠倒 / 边缘有花屏？**

A：不同批次 ST7735S 模块的初始化参数不同。改固件开头的宏后重新编译烧录：

- 上下颠倒：`TFT_ROTATION` 由 `1` 改为 `3`；
- 颜色反相（黑底变白底）：`TFT_INVERT_COLOR` 改为 `1`；
- 红蓝互换：`TFT_RGB_ORDER` 改为 `1`；
- 边缘花屏 / 偏移：微调 `TFT_OFFSET_X`（常见 `0` 或 `2`）、`TFT_OFFSET_Y`（常见 `0` 或 `1`）。

**Q：电脑状态 / 天气 / 动画页不更新？**

A：分两类数据来源：

- **电脑状态页与自定义 GIF 动画**由电脑运行 `pc-agent.py` 经 USB 串口推送（固件自身不采集电脑数据）：

  1. 确认固件是 v4.0.0+（发 `INFO?`，应有 `"display"`；v5.0.0 起有 `"wifi":true`；v5.1.0 应有 `"protocol":5`、`"pages":6`、`caps` 含 `game-mode`）。
  2. 关闭配置工具网页和 Arduino 串口监视器（常规模式串口独占；若用 `--yield-port` 共享模式则无需关闭配置工具，只是配置工具占用期间状态暂停更新）。
  3. 电脑状态：`python pc-tool/pc-agent.py`（自动探测串口；必要时 `--list-ports` 后再 `--port COMx`）。
  4. 动画：追加 `--gif cat.gif`（需要 `pip install Pillow`；GIF 推流必须用独占模式，不能加 `--yield-port`）；未推流时显示内置动画。
  5. 用配置工具“屏幕显示”卡片或 `DISP?` 查看 `pc` / `anim` 是否已收到。

- **天气页（v5.0.0+）**有两种来源，二选一或同时使用（以后写入者为准）：

  1. **设备端在线天气（不需要电脑常开）**：在配置工具“WiFi 与在线数据”卡片填写 SSID / 密码与城市（或经纬度）并点“保存并应用 WiFi”；
     确认 `WIFI?` 的 `state` 为 `connected`、`wx` 为 `true`、`weather` 为 `true`，失败时看 `err`；也可用系统菜单“立即刷新天气”。
  2. **电脑推送**：`python pc-tool/pc-agent.py --city Beijing`（建议英文 / 拼音）或 `--lat 39.90 --lon 116.40 --city-label Beijing`；电脑需能联网。
     此时天气来源显示“电脑推送”（`source:"pc"`），会覆盖在线天气，直到下一次设备端 WiFi 天气刷新才恢复“WiFi 在线”。

**Q：`pc-agent.py` 报错“固件过旧”或直接退出（退出码 2）？**

A：`pc-agent.py` 启动时会发 `PING` + `INFO?`，要求 `protocol >= 3` 且 `caps` 含 `display`，即 **v4.0.0+ 固件**。
请烧录 `firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino`（v5.2.0），并确认已安装 LovyanGFX 库、`PSRAM = OPI PSRAM`、`Partition Scheme = Huge APP`。
旧固件无法接收 `DISP` / `PC` / `WEA` / `ANIMSTREAM` 命令，配置工具请切到对应的旧界面版本。

**Q：`pc-agent.py` 报 `PermissionError` / 串口被占用？**

A：Windows 的 COM 口是独占的。关闭配置工具网页、Arduino 串口监视器、串口调试助手或其他 `pc-agent.py` 后重试；
用 `python pc-tool/pc-agent.py --list-ports` 看候选端口（ESP32 原生 USB 标“优先”），必要时 `--port COMx` 指定。
常驻模式下设备拔掉后脚本会每 2 秒自动重连，重新插上即可恢复。
如果希望运行着 `pc-agent.py` 时还能随时打开配置工具，请使用 **`--yield-port`** 共享串口（见下一条）。

**Q：每次开机都要手动运行 `pc-agent.py` 吗？能不能开机自动运行？配置工具连不上怎么办？**

A：v5.1.0 新增了 **共享串口模式 `--yield-port`** 和**开机自启脚本**：

- **共享串口**：`python pc-tool/pc-agent.py --yield-port`。脚本每次推送完电脑状态就关闭串口并休眠到下一次推送（默认 1 秒一次），
  配置工具可以随时「连接设备」；配置工具占用期间脚本自动等待（不会刷屏），配置工具点“断开设备”后自动恢复推送。
  共享模式不支持 `--gif` 推流（推 GIF 需要独占模式）。
- **一键开机自启**：在仓库目录运行
  `powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1`。
  脚本会把 `pc-agent.py` 复制到 `%LOCALAPPDATA%\ESP32-S3-MacroPad\`，在“启动”文件夹创建 `MacroPadPC-Agent.vbs`，
  登录 Windows 后自动用 `pythonw.exe` 隐藏运行 `pc-agent.py --yield-port --interval 1 --log-file "%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log"`，并立即启动一次。
- 常用参数：`-Exclusive`（不加 `--yield-port`，独占串口）、`-Remove`（停止进程并移除自启）、`-Interval 2`（推送间隔秒）、`-NoStart`（只安装不启动）。
- 查看日志 / 排错：`Get-Content -Encoding UTF8 "$env:LOCALAPPDATA\ESP32-S3-MacroPad\pc-agent.log" -Tail 20`；
  开机没有自动运行大多是 Python 路径变化或依赖缺失，重新运行一次安装脚本即可。
- 不再需要自启时运行 `powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1 -Remove`。

**Q：从键盘映射模式拨到手柄模式，屏幕和 LED 仍显示键盘映射，不切换怎么办？**

A：先区分固件问题还是模式开关 / 接线问题。用串口（115200，Newline）发 `STATUS?`，v5.2.0 会返回 `pin8` / `pin9` 原始电平：

- 正常值：宏模式 `pin8=0,pin9=1`；键盘映射 `pin8=1,pin9=1`；**手柄模式 `pin8=1,pin9=0`**。
- 如果拨到手柄档位时 `pin9` 仍是 `1`（没有变成 `0`）：说明 GPIO9 没有被开关拉到 GND——检查模式开关公共端是否可靠接 GND、GPIO9 杜邦线 / 焊点 / 开关触点是否导通，以及开关是否确实拨到了 GPIO9 那一侧。这种情况固件读到的确实是“键盘映射”，不是固件不切换。
- 如果 `pin9=0` 但模式 / 屏幕 / LED 没变：确认烧录的是 v5.2.0 固件（`INFO?` 的 `version` 为 5.2.0）；v5.2.0 的 `readModeFromPins()` 已改为每次连续读 3 次取多数（间隔 40µs），并对模式切换做 3 次稳定采样去抖。
- 手柄模式会触发 `SOUND:GAMEPAD` 事件并自动把屏幕切到第 6 页「游戏模式」；宏 / 键盘映射只有 `SOUND:MACRO` / `SOUND:KEYBOARD`。

**Q：游戏模式怎么用？欧卡2 / CS2 怎么切？为什么一直显示“等待…”没有仪表？**

A：游戏中心页（第 6 页）**只在手柄（GAMEPAD）模式下存在**：把模式开关拨到手柄档位（GPIO9 接 GND），屏幕会自动切到游戏页；
其他模式下菜单 / 双击 / `DISP page=game` 都无法选中或切到游戏页。
**页内双击编码器**在 `DiRT Rally 2.0 → 欧卡2 → CS2` 间切换当前游戏（写入 `gameSel`，上报 `GAME:SEL=n`）；**页内长按编码器**退出游戏页并回到最近一次普通页（上报 `DISP:PAGE=n`）；普通页上的双击翻页 / 长按系统菜单保持不变。

三个游戏的数据来源与排查：

- **欧卡2（ETS2）**：设备通过 UDP **20779** 接收 `pc-agent.py` v5.3.0 后台遥测桥转发的数据。确认电脑最新 `pc-agent.py` 正在运行（开机自启或手动运行；日志出现“游戏遥测桥已启动”“游戏遥测目标设备 IP: …”“CS2 GSI 监听…”）；确认 ETS2 目录 `bin\win_x64\plugins` 有 `ets2-telemetry-server.dll`（或 `SHETS2Telemetry_x64.dll`）；进入驾驶 / 载入存档后才有数据；`DISP?` 的 `gameEts2` 应为 `true`。若自动获取 IP 失败，用 `--game-udp-ip 设备IP`。
- **CS2**：确认 `pc-agent.py` 日志显示已写入 `…\Counter-Strike Global Offensive\game\csgo\cfg\gamestate_integration_macropad.cfg`（会写入所有检测到的 Steam 库；端口默认 3052）；**重启 CS2** 让 cfg 生效；进入对局后 `DISP?` 的 `gameCs2` 为 `true`。若 3052 被占用，用 `--cs2-gsi-port 3053`（会同步改 cfg 里的 uri）并重启 CS2。
- **DiRT Rally 2.0**：需要设备收到 UDP **20778** 遥测（直连或 SimHub 转发），见下。

1. 确认设备 WiFi 已连接：`WIFI?` 的 `state` 为 `connected`，屏幕「网络信息」页能看到设备 IP（例如 `192.168.1.247`）；按键 / 手柄 / 配置功能不依赖 WiFi。
2. 在运行《尘埃拉力 2.0》的电脑上把 **UDP 遥测目标设为「设备 IP:20778」**：
   - **不用 SimHub（最简单）**：关闭游戏后把 `Documents\My Games\DiRT Rally 2.0\hardwaresettings\hardware_settings_config.xml` 里的
     `<udp ... ip="127.0.0.1" port="20777" ... />` 改成 `ip="设备当前IP" port="20778"`（`extradata="3"` 不变），保存后重新启动游戏即可（从 Steam 直接启动，别用 SimHub 启动）；
   - **用 SimHub 时**：DiRT Rally 2.0 游戏设置 → 启用 **UDP Forward** → 目标 IP 填设备当前 IP、端口 `20778`（游戏本身保持 `127.0.0.1:20777` 给 SimHub 用）。
   **设备 IP 变了（DHCP 重新分配）就要同步改 SimHub 的转发目标 IP**——这是“一直停在等待游戏启动”最常见的原因；建议在路由器把设备 MAC 固定分配为当前 IP。
   电脑与设备必须同一局域网，关闭路由器 AP 隔离 / 客户端隔离，Windows 防火墙放行对应 UDP。
3. 没开游戏或超过 2.5 秒没收到包时显示 2.5D 透视公路 + 车尾的「等待游戏启动…」动画（WiFi 未连接时显示“WiFi 未连接 / 无法接收游戏数据”）。
   收到有效包后自动划入仪表盘：档位大字、时速 km/h、RPM 条、刹车 / 油门条；换档时档位文字短暂变黄。
4. 发 `DISP?` 看 `game` 字段：`true` 表示已收到遥测；`false` 表示等待中。仍收不到时优先检查**发送端目标 IP 是否仍是设备当前 IP**（特别是 SimHub 的 UDP Forward 目标；DHCP 重新分配会变，可看 `WIFI?` 的 `ip` 或 SimHub 日志里的 `Setting UDP forwarding port to ...`）、端口是否 20778、设备是否仍连在同一个 WiFi。
5. 游戏页刷新约 30 fps（33ms，v5.2 起）；停留在游戏页时会跳过在线天气刷新以免卡顿，切到其他页后天气照常刷新。

**Q：如何切换内置动画 / 播放自己的 GIF 或图片？为什么之前图片颜色很怪？**

A：动画页（第 4 页，`4/6`）未收到自定义帧时循环播放所选内置动画（v5.3.0 共 5 个：黑客代码雨 01、代码编译 02、霓虹波形 03、星际穿越 04、霓虹弹球 05）；系统菜单“内置动画”短按循环切换，配置工具“应用内置动画”或 `ANIM preset=0..4` 也可切换（写入 NVS `animPreset`）。

v5.2 固件推送自定义帧时误用了 `tft.setSwapBytes(true)`，把已经是 ST7735S 大端格式的 RGB565 又交换了一次字节，导致图片 / GIF 颜色错乱、花屏；**v5.3.0 已改为原样推送修复**（升级固件 + `Ctrl+F5` 刷新配置工具）。同时 v5.3 增加文件限制：静态图片 ≤ 1MB、≤ 1000×1000 像素；GIF ≤ 4MB、≤ 1000×1000、≤ 160 帧；单张静态图片只发 1 帧并直接保持显示，不再循环推流。

要播放自己的 GIF / 图片有两种方式：

**方式一（v5.2/v5.3 推荐，无需代码 / pc-agent.py）**：配置工具“设备 / 备份”页 →“动画页 · 内置动画 / 本地 GIF / 图片推流”卡片 → 选择本地 GIF / PNG / JPG / WebP →（GIF）设置帧率 1–15 → 点“显示图片到动画页”/“开始推流到动画页”。
浏览器会解析帧、缩放居中到 160×128 并直接通过 USB 推给设备；GIF 推流期间保持该标签页在前台，点“停止推流”或“断开设备”结束并保持最后一帧。详见 5.6。

**方式二（命令行 / 可长期循环播放）**：

```bash
pip install Pillow
python pc-tool/pc-agent.py --gif 你的动画.gif --fps 10        # 电脑状态 + 循环播放 GIF/图片（160×128，1–15 fps）
python pc-tool/pc-agent.py --gif 你的动画.gif --once          # 只完整推一遍后退出
python pc-tool/pc-agent.py --gif 你的图片.png --no-stats      # 只推静态图，不推电脑状态
```

- 支持 GIF、PNG、JPG、BMP 等（单帧图片每轮刷新一次）；自动等比缩放并居中、黑边填充到 160×128 RGB565。
- 推流时固件自动切到动画页并进入 `ANIMSTREAM` 二进制模式；`Ctrl+C` 退出会先发结束帧，屏幕停留在最后一帧。
- 自定义帧只保存在设备内存，断电 / 重启后回到内置动画；可用系统菜单“清除自定义动画”或 `ANIMCLEAR` 立即清除。
- 推 GIF 必须让 `pc-agent.py` 独占串口（先停止共享串口脚本或运行 `install-autostart.ps1 -Remove`），不能加 `--yield-port`。
- **v5.2.0 起也可以不用 `pc-agent.py`**：直接在配置工具“动画页 · 本地 GIF / 图片推流”卡片选择本地 GIF / 图片推流，详见 5.6。
- 想让设备离线保存多套动画（不接电脑播放）目前还未实现（Phase 2 规划：LittleFS 本地存储 + 配置工具上传）。

### 5.6 在线工具：内置动画 + 本地 GIF / 图片（v5.2.0 / v5.3.0）

配置工具“设备 / 备份”页的 **“动画页 · 内置动画 / 本地 GIF / 图片推流”** 卡片可直接切换内置动画、读取本地文件并推送到设备动画页，**不需要运行 pc-agent.py**：

1. 用 Chrome / Edge 打开配置工具并连接设备（`INFO?` 含 `display` + `anim-stream`，即 v4.0.0+ 固件）。
2. **内置动画**（v5.3.0，需固件 `anim-presets` 能力位）：在“内置动画”下拉框选择 5 个预设之一，点“应用内置动画”（发送 `ANIM preset=N`）。选择内置动画会清掉设备上的自定义帧并立即显示所选动画；该选择保存在 NVS `animPreset`，重启后仍生效。
3. **本地文件**：选择本地 **GIF / PNG / JPG / WebP**，GIF 可设置推流帧率（1–15，默认 10）。
   - **v5.3 文件限制**：静态图片（PNG / JPG / WebP / 单帧 GIF）最大 **1 MB**、尺寸最大 **1000×1000**（单边 ≤ 1000 且总面积 ≤ 1,000,000）；GIF 最大 **4 MB**、≤ 1000×1000、最多 **160 帧**。超出限制会在解析前直接提示并拒绝。
   - 浏览器用 WebCodecs `ImageDecoder` 在页面内解析帧，等比缩放居中、黑边填充到 160×128，转换为 RGB565 大端像素（每帧 40960 字节）。
4. **单张静态图片**（v5.3）：按钮文字为 **“显示图片到动画页”**；点击后只发送 **1 帧**，随后自动发送结束帧并等待设备 `OK`，屏幕直接显示并保持这张图片，**不再循环推流**（160×128 原尺寸图片 1:1 显示，不重采样）。
5. **GIF**：点击 **“开始推流到动画页”**：固件收到 `ANIMSTREAM` 自动切到动画页并进入二进制推帧模式，卡片按帧率循环发送 `[A5 5A 01] + 帧数据`；点 **“停止推流”** / **“断开设备”** 发送结束帧 `[A5 5A 00]` 并等待设备回 `OK`，屏幕保持最后一帧。
6. **色彩修复（v5.3）**：v5.2 固件在 `displayPushAnimFrame()` 里误用 `setSwapBytes(true)` 对已经是 ST7735S 大端字节序的 RGB565 再交换一次高低字节，导致图片 / GIF 颜色错乱；v5.3 固件改为 `setSwapBytes(false)` 原样推送。**升级固件后请同时 `Ctrl+F5` 刷新在线工具到 v5.3.0。**

注意：

- 推流期间串口由配置工具本页独占：其他轮询与文本命令会暂停（`send()` 会拒绝），请保持该标签页在前台，避免浏览器后台节流导致超过 3 秒无字节（设备会报 `ERR:anim timeout` 并退出推流）。
- 若启用了共享串口自启的 `pc-agent.py`，无需停止它（它会自动等待；游戏遥测桥仍通过 WiFi 继续工作）。
- 演示模式（`?demo=1`）同样可以解析本地 GIF / 图片、校验限制、切换内置动画并模拟推流用于预览。
- 自定义帧只保存在设备内存，重启后回到所选内置动画；系统菜单“内置动画”可切换预设，“清除自定义动画”会回到当前内置动画。
- `pc-agent.py --gif` 使用相同的文件限制（静态图片 ≤1MB、≤1000×1000；GIF ≤4MB、≤1000×1000、最多 160 帧）；单帧图片在 `--gif` 模式会按电脑状态刷新周期重推同一帧。

**Q：为什么 CPU 温度 / GPU 温度显示 `--`？**

A：CPU 温度：`pc-agent.py` 使用 `psutil.sensors_temperatures()`，Windows 上 psutil 通常不支持，Linux 可用；
GPU 占用与温度：仅当电脑有 NVIDIA 显卡且 `nvidia-smi` 可用时读取，其他显卡显示 `--`。
CPU / 内存占用、网络速率、CPU 频率在各平台一般都有数据。这些缺失不影响其他页面。

**Q：为什么推 GIF 很慢？**

A：一帧 160×128 RGB565 为 40960 字节，默认 10 fps 约 400KB/s。
ESP32-S3 **原生 USB 口**（VID `0x303A`）的 CDC 吞吐不受 115200 波特率限制，可正常推流；
如果板子通过 CH340 / CP2102 等 UART 桥接（115200 实际约 11KB/s），一帧需要数秒，动画会非常慢。
优先使用原生 USB 口（`pc-agent.py` 自动探测时也会优先选它）；电脑状态 / 天气推送数据量小，不受影响。

**Q：重刷固件 / 从旧版升级到 v5，原来的配置还在吗？**

A：在。NVS 里的按键、映射、自定义快捷键、声音配置会保留并自动迁移（`CONFIG_VERSION` 保持 5）；
v4 的 `dispPage` / `dispAuto` / `dispBright` 与 v5 新增的 `wifiOn` / `wifiSsid` / `wifiPass` / `wxOn` / `wxCity` / `wxLat` / `wxLon` /
`wxInterval` / `tz` / `ledOn` / `bootAnim` 都存在同一个 `"macropad"` 命名空间，只有恢复出厂（`FACTORY` / 菜单“恢复出厂设置”）才会清除。
从 v5 回滚到 v4 只需烧录 `firmware/archive/v4.0.0/...` 的 `.ino`（v4 需要 LovyanGFX + `PSRAM = OPI PSRAM`；v4 不连 WiFi、没有第 5 页与系统菜单），
回滚到 v3 / v2 则烧录 `v3.0.0/...` 或 `v2.0-usb/...`；旧固件会忽略不认识的键，再次烧回 v5 后设置仍在；详见 `docs/VERSIONS.md`。

**Q：怎么配置 WiFi？每次重启都要重新配吗？**

A：不需要重复配置。首次在配置工具“设备 / 备份”页“WiFi 与在线数据”卡片填写 SSID / 密码（或扫描选择）、城市 / 经纬度、刷新间隔、时区，
点“保存并应用 WiFi”；固件把 `wifiSsid` / `wifiPass` 等写入 NVS `"macropad"` 命名空间，之后每次上电自动连接已保存的网络（断线也会自动重试）。
`WIFI?` 可查看 `state`（`off|noconfig|connecting|connected|failed`）、`ip`、`rssi`、`err` 等，永不回传密码。
换网络或改密码时重新填写并保存即可；“清除 WiFi 配置”（`WIFI reset`）会清除已保存的 SSID 与密码并关闭射频。

**Q：在线天气 / 空气质量 / 时间不显示或不对？**

A：按顺序检查：

1. `WIFI?` 的 `state` 是否为 `connected`、`wx` 是否为 `true`、`enabled` / `configured` 是否为 `true`；不是的话看 `err` 与路由器（仅 2.4GHz）。
2. 城市 / 经纬度是否填写正确（经纬度必须成对；只填城市时设备会用 Open-Meteo 地理编码解析，中文城市名如 `北京` 可用）。
3. 在线天气只在 WiFi 已连接、在线天气开关开启时刷新；失败 30 秒后自动重试；二进制推流 GIF 期间暂停刷新。
4. 时间为空或显示 `--`：刚连上 WiFi 时 NTP 需要几秒同步，确认 `WIFI?` 的 `timeSynced:true`；`tz` 必须是 POSIX 规则（默认 `CST-8`，不是 `UTC+8`）。
5. 天气来源显示“电脑推送”：说明最后一条 `WEA` 来自 `pc-agent.py`，用系统菜单“立即刷新天气”/ `WIFI refresh` 可让设备端在线天气重新覆盖。
6. 空气质量单独请求失败时只把 AQI / PM2.5 显示为 `--`，不影响天气主体。

**Q：屏幕系统菜单怎么用？为什么长按编码器不再切页？怎么切页？**

A：v5.0.0 起长按编码器中间按键 **≥ 0.65 秒**打开系统菜单（v4 是长按直接切页）；**v5.1.0 起新增编码器双击切换页面**：
正常状态下**双击**（两次短按间隔 ≤ 0.32 秒）切到下一个可用显示页面，写入 NVS 并上报 `DISP:PAGE=n`；手柄模式下包含第 6 页游戏模式，其他模式跳过游戏页。
**单击**仍执行原配置的编码器动作，但需要等待约 0.32 秒双击判定结束后才触发；**长按 ≥ 0.65 秒**打开菜单且优先于单 / 双击。
菜单内：旋转移动 / 调值，短按确认 / 进入（立即响应），长按返回 / 取消 / 退出。可切换显示页面（普通 5 页；手柄模式额外有游戏模式）、自动轮播、
背光亮度（±5 实时预览，短按保存、长按取消）、WiFi 开关、在线天气、立即刷新天气、开机动画、按键声音、LED 指示灯、清除自定义动画、恢复出厂设置。
菜单打开时暂停自动轮播，编码器旋转 / 按下只操作菜单、不输出 HID。详见 5.3。

**Q：开机动画怎么关掉？关掉后还能恢复吗？**

A：开机动画默认开启（约 5 秒：LED 节奏 + 18 音蜂鸣器旋律 + 中文进度条）。长按编码器打开系统菜单，把“开机动画”切到关（写入 NVS `bootAnim=false`），
下次开机只显示“跳过开机动画”约 350ms；在菜单里再打开即可恢复。恢复出厂设置会把它恢复为默认开启。

**Q：自定义 GIF 动画断电后还在吗？**

A：目前不在。v4.0.0 起（含 v5.1.0）的自定义动画仍由电脑经 USB 推流并只保存在内存，断电或重启后动画页回到内置动画；
需要看自定义动画时重新运行 `python pc-tool/pc-agent.py --gif ...`（推流时不能加 `--yield-port`；推流期间在线天气刷新暂停）。
**Phase 2（规划中）**：用 LittleFS 分区在设备本地保存自定义动画，并通过配置工具网页上传后离线播放。详见上方“如何播放其他动画？”。

**Q：设备管理器里只有 HID 键盘/手柄，没有 COM 口？**

A：这是最常见的问题，说明 USB 串口没有枚举出来。必须同时满足：

- `Tools → USB Mode → USB-OTG (TinyUSB)`
- `Tools → USB CDC On Boot → Enabled`

这套固件的 HID 使用 TinyUSB。如果 `USB Mode` 选成
`Hardware CDC and JTAG`，HID 仍然可能工作，但 CDC 串口出不来，
就会出现“键盘/手柄正常，设备管理器没有 COMx”。

改完两项后重新烧录 `ESP32-S3-MacroPad.ino`。烧录后应同时看到：

- HID 键盘 / 手柄
- `USB 串行设备 (COMx)`

**Q：提示“设备无响应”，但串口能打开？**

A：说明串口没被占用，只是没收到设备回复。按 **7.3** 验证：

1. 关闭配置工具页面。
2. Arduino IDE 串口监视器，`115200`，换行 `Newline`。
3. 发送 `PING`，应返回 `PONG`。
4. 返回 `PONG` 说明固件正常，关闭监视器后再用配置工具连接。
5. 不返回 `PONG`：检查是否烧录了 `ESP32-S3-MacroPad.ino`、USB 设置是否正确、
   按一下复位键。

**Q：一直提示“串口被占用” / 打开串口失败？**

A：Windows 的 COM 口是独占的，同一时间只能有一个程序使用。按顺序检查：

1. 关闭 Windows 辅助程序、`pc-agent.py`、Arduino 串口监视器、串口调试助手、PuTTY 等。
2. 关闭其他打开着 `config-tool.html` 的浏览器标签页（只保留一个）。
3. 在配置工具里点一次“断开”；如果提示释放失败，直接刷新页面（F5）。
4. 拔插一次 USB 数据线，等设备管理器里重新出现 COM 口。
5. 再点“连接设备”。

新版配置工具会在连接失败后自动释放串口，并在下次连接前清理残留句柄；
如果仍然反复提示占用，刷新页面后再试即可。

**Q：提示“选中的是电脑自带串口（如 COM1）”？**

A：配置工具会自动忽略主板自带的 `COM1`，只自动选择真正的 USB 串口。
出现这个提示，说明当前没有识别到 ESP32 的 USB 串口。请先按 3.1
检查 USB 设置并重新烧录，确认设备管理器出现 `COMx` 后再连接。

**Q：设备管理器里完全没有 COM 口？**

A：分情况：

- 原生 USB 板：检查 `USB Mode = USB-OTG (TinyUSB)` 和
  `USB CDC On Boot = Enabled`，重新烧录。
- CH340 板：先安装 CH340 驱动，并插板子上标着 `UART`/`COM` 的口。
- CP2102 板：安装 CP210x 驱动，并插 `UART`/`COM` 口。
- 双口板用原生 USB 口配置时，`USB CDC On Boot` 必须为 Enabled；
  用 UART 口配置时，`USB CDC On Boot` 改为 Disabled。
- 换一根确认能传数据的 USB 线（HID 能用一般说明线没问题）。

**Q：上传时找不到端口 / 上传失败？**

A：

1. 先关闭配置工具、串口监视器和辅助程序。
2. 按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**。
3. 选择新出现的下载端口，再上传。
4. 上传速度从 `921600` 降到 `115200` 再试。
5. 上传完成后按一下 **RESET**。

**Q：浏览器里没有“连接设备”或提示不支持？**

A：Web Serial 只有 Chrome / Edge 支持。请用这两个浏览器；
不要用无痕模式。必要时在该目录执行 `python -m http.server 8000`，
从 `http://localhost:8000/config-tool.html` 打开。

**Q：更新了 HTML，但页面还是旧功能？**

A：浏览器缓存了旧页面。关闭标签页后重新打开，或按 **`Ctrl + F5`** 强制刷新。

**Q：配置工具、`pc-agent.py` 和 Arduino 串口监视器能同时开吗？**

A：COM 口同一时间只能被一个程序独占打开。常规模式运行 `pc-agent.py` 时，用配置工具前先关闭串口监视器并停掉 `pc-agent.py`；
反之亦然。**v5.1.0 的 `--yield-port` 共享模式例外**：`pc-agent.py --yield-port` 每次推送后立即释放串口，
配置工具可以随时「连接设备」，此时脚本会自动等待，配置工具点“断开设备”后脚本自动恢复推送；`install-autostart.ps1` 安装的开机自启默认就是共享模式。
推 GIF（`--gif`）仍需独占串口，不能与 `--yield-port` 同时使用；Arduino 串口监视器也不能与任何其他程序同时打开 COM 口。

**Q：改完配置需要重启吗？**

A：不需要，保存后立即生效；配置在 NVS 中，断电不丢。

**Q：刷固件会清掉原来的按键配置吗？**

A：正常烧录 `ESP32-S3-MacroPad.ino` 不会清空 NVS 里的配置；
只有执行“恢复出厂”或整片擦除 Flash 才会重置。

**Q：原来 WiFi 版的网页还能用吗？**

A：不能。本固件不启动 HTTP 服务器，也不开热点；配置仍然只能用 USB 串口 + `config-tool.html`。
不过 v5.0.0+ 重新加入了**设备端 WiFi**——只用于在线天气 / 空气质量 / NTP 校时（v5.1.0 起还用于接收 DiRT Rally 2.0 UDP 状态遥测），账号密码由配置工具经 USB 写入 NVS，不会开放任何网络服务。
原版 WiFi 固件仍保留在作者本地，需要时可以刷回去；本仓库的历史版本归档见 `docs/VERSIONS.md`。

**Q：恢复出厂后连不上 WiFi / 屏幕设置变了？**

A：设备会重启并重新枚举 USB，等 2 秒后再点“连接设备”即可。
恢复出厂（`FACTORY` / 配置工具“恢复出厂配置” / 系统菜单“恢复出厂设置”）执行 `prefs.clear()`，
按键配置、映射、自定义快捷键、声音设置、屏幕设置（当前页 / 亮度 / 自动轮播）、WiFi 账号密码、在线天气、时区、开机动画与 LED 开关都会回到默认值；
WiFi 需要在配置工具里重新填写并保存。
