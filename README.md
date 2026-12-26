# ESP32-S3 MacroPad

**一台基于 ESP32-S3 的 3 模式宏键盘 / 手柄：USB HID 即插即用，可选设备端 WiFi 在线数据与 1.8 寸中文彩色屏幕，无需安装上位机。**
按键 / 手柄模式只靠 USB；改键时用 Chrome/Edge 打开一个网页即可。
原生 USB 板免驱；CH340 / CP2102 板需要先装一次 USB 转串口驱动。

**v5.10.9 更新（音乐中心新增 5 套像素风样式 18..22：STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX）**：
① **新增 5 套音乐样式**：`18 STARLIGHT` 星光唱片（紫色星域闪烁星点 + 中央大黑胶 + 彩色环形进度 + 唱臂 + 真实低 / 高频统计 + 歌词）；`19 WAVE MODE` 电磁脉冲（深蓝点阵 + 五层镜像数据声波带 + 中央竖线 + 右侧刻度 + 虚线渐变进度 + 底部栏）；`20 MUSIC MODE` 青幻点阵（黑底绿色点阵 + 16 段真实频谱块 + 白色像素音符 + 时间 / 播放 / 歌词 / 进度）；`21 RADIO MODE` 复古收音机（浅灰点阵 + 天线 / 旋钮 / 双 LCD / 扬声器网罩 + 左侧波形 + 右侧 EQ + STEREO 徽标 + 底部控制条）；`22 DJ MIX`（黑粉霓虹控制台 + 双打碟盘 + 中央推子混音台 + 时间牌 + VOL 胶囊 + 迷你频谱盒 + 歌词 / 进度）。
② **数据 / 显隐**：全部由真实音乐遥测驱动，歌名 / 歌手 / 歌词 / 进度 / 频谱 / 时间分别受 `musicVis` 显隐位控制；ASCII 使用 Font0 1x，中文使用 12px 高度标签框；`MUSIC style=18..22`（`next|prev` 在 0..22 间循环）。
③ **接线 / 版本**：`MUSIC_STYLE_COUNT` 18 → 23，`musicStyleNameCn(18..22)` 返回 `"STARLIGHT"` / `"WAVE MODE"` / `"MUSIC MODE"` / `"RADIO MODE"` / `"DJ MIX"`，`INFO?` 的 `musicStyles[]` 追加 `{id:18..22}`，配置工具兜底列表同步追加；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.9**；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。

**v5.10.8 更新（音乐中心新样式 17「RETRO MIX 复古磁带播放器」）**：
① **新增音乐样式 17「RETRO MIX」**：双卷轴反向旋转（速度随电平 / 节拍变化，暂停停转）+ 左右音频波形（仅频谱可见时显示，16 段真实频谱驱动）+ 右侧控制面板（▶ / ❚❚、`MONO`、`VOL` + 音量百分比）+ 磁带标签歌名 + `OLD SCHOOL` 标签 + 歌词滚动 / 歌手 / 进度条 / 两行时间 + 小齿轮；`MUSIC style=17`（`next|prev` 在 0..17 间循环）。
② **排版 / 可读性修正**：全部 ASCII 使用 Font0 1x（去掉 0.75 / 0.8 小数缩放，点阵字不发虚）；中文歌名 / 歌手 / 歌词按 12px 高度完整显示；修正控制面板文字溢出（`PAUSE` 改为 ❚❚ 图标）、右侧波形被面板遮挡、时间与齿轮 / 边框重叠、螺丝压到歌词条等问题。
③ **接线 / 版本**：`MUSIC_STYLE_COUNT` 17 → 18，`musicStyleNameCn(17)` 返回 `"RETRO MIX"`，`INFO?` 的 `musicStyles[]` 追加 `{id:17,name:"RETRO MIX"}`，配置工具兜底列表同步追加；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.8**；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。

**v5.10.7 更新（修复 pc-agent 音乐模式卡顿 / 设备一直等待电脑数据）**：
① **问题现象**：浏览器里播放视频后再切到音乐播放器（如酷狗）播放，电脑明显卡顿 / 卡住；关闭浏览器后设备（主机监控 / 音乐中心）长时间“等待电脑数据 / 等待电脑音乐数据”，再播放音乐也不能及时切回来。
② **根因在电脑端 pc-agent**：`MusicBridge.poll()` 以 15Hz 被调用，每次 `poll()` 都重新 `Mgr.request_async()` 申请 SMTC 会话管理器（实测单次 0.19~2.5 秒，无媒体 / 切换媒体时直接 2.5 秒超时），发送线程被占满并反复 `TimeoutError`、后台等待线程堆积（旧进程 2 小时线程 24 → 66、内存 467MB、偶发单核 60%）；切歌时酷狗内存时间轴扫描也在这个 15Hz 线程里同步执行（约 200MB / 0.45 秒）；WASAPI 回环切换设备时立刻重开、设备抖动会反复重开。
③ **pc-agent v5.10.7 修复**：SMTC 会话管理器只请求一次并缓存（正常查询约 0.9ms）；查询移到独立 `smtc-worker` 后台线程（约 3Hz、单会话 0.5s 超时、整个查询 1.2s 超时、连续失败退避并重建管理器 / 事件循环、线程退出由 `poll()` 自动拉起）；多会话优先选“正在播放且歌名非空”的会话，浏览器视频与音乐播放器同时存在 / 关闭浏览器都能及时跟随；`poll()` 非阻塞，15Hz 频谱 / 歌词 / 游戏遥测不再被拖慢；酷狗时间轴移入工作线程并按进程缓存 vtable、限制扫描预算与失败退避；WASAPI 回环切换设备去抖 0.7 秒 + 最小重开间隔 3 秒 + 只在连续播放中累计静音时长。
④ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.7**（固件仅版本号更新）；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。

**v5.10.6 更新（修复板载 RGB 灯复位后常白 + RGB 灯效 / 音乐律动）**：
① **修复板载 WS2812 RGB 灯变白后常亮不灭**：旧固件没有任何 RGB 代码，而第二块屏背光默认用 GPIO48 做 12kHz PWM 调光，高电平脉冲被 WS2812 当成连续的“1”位，24 个周期后锁存为全白；之后每个 PWM 周期低电平只有约 40µs（< 280µs 复位时间），灯珠既不复位也收不到新数据，只有断电才灭。v5.10.6 把共用引脚改挂到 LEDC 通道 7 / 1kHz / 9bit（独立定时器，主屏背光 12kHz 与蜂鸣器 tone 不受影响），并把副屏背光占空比限制在 ≤70%（低电平 ≥300µs > 280µs，每个周期都会复位灯珠）；只有主动发帧的约 35µs 内才把引脚临时切成 GPIO 做 24bit GRB 位翻转，发完拉低 320µs 锁存再切回背光 PWM；开机先发一帧黑色清灯。
② **引脚共用**：`RGB_LED_PIN` 默认 `48`（与副屏背光共用）；`38` 为与副屏 CS 共用（v1.1 板）；也可设为独立 GPIO；`-1` 或 `RGB_LED_ENABLE 0` 关闭。
③ **常态灯效**：`rgbMode` 0 熄灭 / 1 常亮 / 2 呼吸 / 3 呼吸换色（默认）/ 4 闪烁 / 5 彩虹 / 6 彩色闪烁；`rgbColor` 颜色（默认天蓝 `#00A8FF`）、`rgbBright` 亮度 0–100（默认 30%）。
④ **跟随主板音乐律动**：`rgbMusic` 默认开启——主板音乐正在播放且 `pc-agent.py` 回环音频有效（`MUSIC?` 的 `audioActive:true`）时自动接管：色相随电平加速旋转、节拍闪光跳色，亮度随电平 / 节拍 / 闪光变化；暂停 / 无音频时自动回到常态灯效。
⑤ **设置方式**：串口 `RGB?` 查询，`RGB mode=...;color=#RRGGBB|R,G,B;bright=0..100;music=0|1` 设置；屏幕系统菜单与状态页 / 音乐页快捷设置新增「RGB 灯效 / RGB 音乐律动 / RGB 亮度 / RGB 颜色」；配置工具「屏幕与动画」新增「板载 RGB 灯」卡片（灯效 / 颜色 / 亮度 / 音乐律动，支持导入导出与演示模式）；`INFO?` caps 追加 `rgb-led`，并返回 `rgbModes / rgbPin / rgbShare`。
⑥ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.6**；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，保留全部旧设置，新增 NVS 键 `rgbMode / rgbColor / rgbBright / rgbMusic`。

**v5.10.5 更新（修复音乐频谱无响应 / 所有音乐律动消失）**：
① **问题现象**：音乐中心歌名 / 歌手 / 歌词 / 进度都正常，但 16 段频谱全部为 0，播放 / 暂停 / 切歌都没有律动（所有跟随节奏的频谱动画都静止）。串口 `MUSIC?` 显示 `playing:true, audioActive:true` 却 `level:0, beat:0, spectrum:[0,...]`。
② **根因在电脑端**：Windows 从休眠 / 低功耗恢复或切换默认播放设备后，`pc-agent.py` 的 WASAPI 回环流（`soundcard`）可能不报错但一直只输出全 0；固件端频谱计算与绘制本身没有问题。
③ **自愈修复（pc-agent v5.10.5）**：新增回环看门狗——播放中连续 3 秒检测不到音频信号时自动重新打开默认扬声器的回环流；每秒核对默认扬声器，切换设备（如拔掉耳机 / 改用显示器音频）时立即重连；超过 2.5 秒没有新数据把 `audioActive` 置为 `false`；重连写入日志「音频频谱回环重新连接: …」（30 秒限频）。无需重启电脑或 pc-agent 即可恢复律动。
④ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.5**（固件仅版本号更新）；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，全部设备设置保持不变。

**v5.10.4 更新（修复副屏背光过曝）**：
① **副屏背光独立缩放**：不同批次 1.8 寸 ST7735S 模块背光亮度差异明显，导致第二块屏同亮度设置下明显过曝。v5.10.4 给副屏增加独立背光比例：主屏亮度仍按 0–100% 输出，副屏 PWM 占空比再乘以 `secondBright` 百分比（默认 **50%**，主屏 80% 时副屏实际约 40%，两块屏观感一致）。
② **可调 / 可保存**：串口 `DISP bright2=0..100`（别名 `brightness2=` / `secondbright=`）实时调节并写入 NVS `dispBright2`，`DISP?` 追加 `secondBright`，`INFO?` caps 追加 `second-bright`；配置工具「屏幕显示」新增「副屏背光比例」滑杆，状态栏显示当前比例，配置导出 / 导入与演示模式同步支持。
③ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.4**；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，向后兼容 v5.10.3 的全部设置。

**v5.10.3 更新（副屏常驻显示 + 新增主题 / 表盘样式 + 编码器双击优化）**：
① **副屏常驻显示（双屏）**：支持第二块同规格 ST7735S（共用 SPI，新增 `CS→GPIO38`、`BLK→GPIO48`，`TFT2_ENABLE 0` 可关闭）。默认仍为**跟随主屏 / 镜像**（与 v5.10.2 行为一致，含开机动画、菜单、弹窗、通知 / OTA 浮层）；菜单「副屏常驻」（完整菜单与各页面快捷菜单）或 `DISP second=...` 可让第二块屏固定显示任意页面（设备概览 / 主机监控 / 天气信息 / 动态屏保 / 网络信息 / 游戏中心 / 音乐中心 / 时钟中心），主屏切页、菜单、弹窗、通知、秒表 / 倒计时全屏都不影响副屏；编码器双击只切主屏。副屏动画页支持电脑推帧与离线 GIF 独立循环播放。`DISP?` 追加 `secondPage/secondPageName/secondMirror`，`INFO?` 追加 `display.second:true` 与 caps `second-screen`，配置工具新增「副屏常驻显示」下拉框（NVS `dispPage2`）。
② **新增主题 / 表盘（只新增，不改旧样式）**：主机监控 +5 套（共 9 套：持续加速 / 简易监控 / 绿进而生 / 赛博 / 黑客脑机）；音乐中心 +8 套（v5.10.3 共 17 套：复古卡片 / 复古磁带(新) / 宇宙星神 / 模拟声呐 / 绿野仙踪 / 调节器 / 赛博点整 / 赛博频段；v5.10.8 再 +1 套共 18 套：RETRO MIX；v5.10.9 再 +5 套共 23 套：STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX）；时钟中心 +12 套表盘（共 19 套：便利贴 / 冷色调 / 喜庆节日 / 复古电子表 / 太空人一 / 太空人二 / 巨型月亮 / 绿色竹林 / 绿色调 / 赛博朋克 / 青黄色调 / 黑白调）；倒计时 / 秒表各 +3 套宇航员表盘。
③ **编码器双击优化**：第一次松开后 520ms 内第二次按下即生效，不再因第二下按住稍久而漏判。
④ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关统一升到 **v5.10.3**；串口 **protocol 13**、`CONFIG_VERSION 5` 不变，向后兼容 v5.10.2。

**v5.10.2 更新（配置工具界面精简与布局修复）**：
① **配置工具精简**：在线配置工具移除大段解释性文案（页面简介、卡片说明、按钮下长提示、冗长状态文字等），只保留字段、按钮与必要状态；功能说明统一收录在 `README.md` 与 `docs/` 文档中。
② **界面版本下拉框只显示版本号**：`v5.10.2` / `v5.8.2` / `v4.0.0` / `v3.0.0` / `v2.0-usb`，不再拼接长描述。
③ **布局修复**：修复顶部版本选择器导致的页头溢出；桌面端 10 个标签页保持单行，窄屏自动 5 列 / 2 列网格；页面样式三卡、游戏设置、音乐参数显隐、复选框与输入框样式统一对齐，按钮和标签不再被截断。
④ **版本**：固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` 助手开关统一升到 **v5.10.2**（固件仅版本号变化，串口 **protocol 13** 与全部功能不变）。

**v5.10.1 更新（修复 v5.10.0 编译失败 + pc-agent 助手开关）**：
① **修复 v5.10.0 无法编译**：v5.10.0 在 `gameGaugeStyleNameCn()` 等位置新增了函数定义，Arduino 预处理器把自动生成的函数原型统一插到了文件前部，导致 `bool animStoreReadHeader(AnimStoreHeader& hdr);` 出现在 `struct AnimStoreHeader` 定义之前（`'AnimStoreHeader' was not declared in this scope`），GitHub Actions 构建失败、也没有生成 Release。v5.10.1 在文件前部补上 `struct AnimStoreHeader;` 前向声明，问题解决；v5.10.0 的全部功能保持不变（串口 **protocol 13**）。
② **修复 pc-agent 无法连接 v5.10.x 固件**：v5.10.0 的 `INFO?` 响应（protocol 13 新增字段）单行达到约 4173 字节，超过 pc-agent 串口读取里 4096 字节的“单行上限”，握手被清空缓冲 → 日志一直刷「INFO? 没有返回 JSON」。v5.10.1 把单行上限提高到 65536 字节、`INFO?` 等待放宽到 3 秒，并在握手失败时清空残留回复后最多重试 4 次（避免暂停 → 立即启动时受上一条连接残留回复影响），pc-agent 正常连接固件 v5.10.1。
③ **新增 `pc-tool/pc-agent-switch.pyw`「MacroPad 助手开关」**：一个桌面小开关，随时**启动 / 暂停**电脑端伴侣 `pc-agent.py`（运行中 / 已暂停状态实时显示，可勾选「开机自动启动」、一键打开日志）；`install-autostart.ps1` 现在会同时安装这个开关，并在**开始菜单**与**桌面**创建「MacroPad 助手开关」快捷方式（也可用 `--status` / `--start` / `--pause` / `--toggle` 命令行调用）。
④ **版本**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.10.1**（protocol 13 不变）；网页烧录工具同步到 v5.10.1。

**v5.10.0 更新（界面 / 动画重设计 + 多仪表板 + 离线 GIF 撕裂修复）**：
① **游戏中心**：DiRT 2.0 / 欧卡2 / CS2 各 3 套仪表样式（经典 / 大字聚焦 / 赛博条带），每个参数可单独显示 / 隐藏；游戏页内**三连击编码器**进入该游戏专属设置页（旋转选择、短按切换、长按返回仪表盘）。
② **主机监控 / 网络信息**各新增 3 套仪表板（共 4 套）；**音乐中心**新增 3 套样式（共 9 套）并支持歌名 / 歌手 / 歌词 / 进度 / 频谱 / 时间独立显隐；**时钟中心**长按打开多媒体菜单，用大卡片直接进入秒表 / 倒计时独立模块（不再混在设置列表里）。
③ **动画重做**：代码编译动画改为全屏无限滚动的语法高亮源码 + 光标（去掉徽章 / 进度条 / 日志）；极光流带重做为分层极光帘幕 + 雪山剪影 + 湖面倒影。
④ **修复离线 GIF 画面撕裂**：配置工具保存上传节奏改为 ≤8fps 且帧间 ≥40ms，固件把接收缓冲与显示帧缓冲解耦（整帧收齐再切换）。
⑤ **配置工具布局重做**：按“设备状态 / 屏幕与动画 / 网络与升级 / 情景与助手 / 备份与重置”拆分标签页，新增跨标签页快速查找与“页面样式与参数显隐”面板。
⑥ **版本 / 协议**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.10.0**，串口 **protocol 13**。

**v5.9.3 更新（HID 锁定提示 + 输入 / pc-agent 稳定性加固）**：
① **HID 锁定不再静默“失灵”**：配置工具连接设备时会自动 `LOCK 1`（防止配置时误打字），此时实体按键 / 旋钮旋转 / 摇杆脉冲都会被抑制。v5.9.3 起被锁定时屏幕会弹出“HID 已锁定，请在配置工具里解锁”提示（2.5 秒节流、不蜂鸣），不会再让人误以为旋钮或按键坏了；点配置工具顶部「解锁并开始使用」或断开设备即可恢复。
② **编码器解码加固**：正交解码表 `ENC_QUAD_TABLE` 移入 DRAM，ISR 运行期间不再访问 Flash（避免 NVS / LittleFS 擦写时取表异常）。
③ **pc-agent 崩溃自恢复**：`--yield-port` 共享串口后台循环外层加入异常捕获与自动重启（2 秒后恢复），未捕获异常与线程异常写入 `pc-agent.log`（含 traceback）；以前 pc-agent 意外退出后不会自动重启，ETS2 / CS2 遥测、音乐、情景切换、电脑状态就全部停摆（DiRT 是游戏直接 UDP 发设备，所以只有它还能用）——现在会自动恢复。
④ **版本 / 协议**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.9.3**，串口 **protocol 12** 不变，向后兼容 v5.9.2。

**v5.9.2 更新（动态屏保 GIF / 离线动画流畅度修复）**：
① **修复“保存到设备”的 GIF 离线播放卡顿**：v5.9.0 的离线播放每帧都要 LittleFS 打开 / 定位 / 读 40KB（约 25ms）再推屏（约 9ms），而且帧间隔按“当前时间 + 周期”计算，读帧耗时全部叠加进间隔（10fps 实际只有约 7fps 且忽快忽慢）。v5.9.2 在播放前把整段离线动画一次缓存到 PSRAM（最多 60 帧 ≈ 2.4MB），直接从 PSRAM 推帧，并按固定节拍调度（落后超过 2 个周期才重新对齐）；无 PSRAM 时回退逐帧读 Flash。
② **修复保存到设备时只存下一半帧**：原先每收完一帧就同步写 LittleFS（单帧阻塞 100~800ms），期间 USB 接收队列溢出导致 10 帧 GIF 经常只存下 5~6 帧。v5.9.2 改为先把帧缓存在 PSRAM（最多 60 帧），收到结束帧后一次性写入 `/anim/custom.anim`；上传期间主循环不再被 Flash 写阻塞。
③ **修复实时推流丢帧 / 卡顿**：USB CDC 默认 RX 队列只有 256 字节，推流每帧 40KB 突发到达时推屏 / 其它耗时期间瞬间溢出丢字节。v5.9.2 把 RX 缓冲扩到 24KB，`ANIMSTREAM` 负载改为 4KB 批量读取；实测 8fps 推流全程不掉帧。配置工具 / `pc-agent.py` 实时推流节奏上限改为 **8fps** 且每帧后至少留 40ms 空闲（背靠背连续写会把设备接收拖慢成约 1fps）；勾选“保存到设备”后离线播放按设定帧率（最高 15fps）不受此限制。
④ **版本 / 协议**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.9.2**，串口 **protocol 12** 不变，向后兼容 v5.9.1。

**v5.9.1 更新（桌面助手通知弹窗修复与重设计）**：
① **修复通知 / OTA 浮层频闪**：v5.9.0 在 `uiPush()` 推完页面帧后又直接往屏幕刷浮层，且 `assistantDisplayTick()` 每 120ms 再刷一次，页面帧（静态页保活、天气 / 音乐 / 时钟等 20–30fps 页面）不停把浮层擦掉再重画，形成明显频闪。v5.9.1 改为在 `uiPush()` 中先把浮层画进离屏画布 `ui`，再整帧一次 `pushSprite()` 推屏；`assistantDisplayTick()` 只负责在通知出现、滑入 / 滑出动画期间、到期以及 OTA 状态变化时请求重绘；自定义动画帧仍把浮层直接叠加到屏幕。
② **通知弹窗重新设计**：居中深蓝卡片（投影 + 顶部高光 + 双层主题色描边 + 左侧发光竖条），标题行呼吸圆点 + “通知” + 右侧 `ASSISTANT` + 分隔线，正文按宽度自动换行最多 3 行，底部剩余时间进度条带亮色进度头，卡片高度随行数自适应；滑入 220ms（ease-out）/ 滑出 180ms（ease-in）动画；OTA 进度浮层同步换新（标题 + 百分比 + 渐变进度条 + 提示）。
③ **版本 / 协议**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.9.1**，串口 **protocol 12** 不变，向后兼容 v5.9.0；v5.9.0 的自定义 8MB 分区、OTA 无线升级 / 回滚、离线动画、情景配置、HTTP 桌面助手与完整配置备份全部保留。

**v5.9.0 更新（补短板 + 桌面小助手）**：
① **8MB 分区重划 + OTA 无线升级 + 回滚**：自定义 `partitions.csv`（双 OTA 槽 `app0` / `app1` 各 2.625MB + LittleFS `spiffs` 2.625MB + coredump，适配 8MB / 16MB Flash 模组）；`OTA?` / `OTA check` / `OTA update [tag=vX.Y.Z]` 由独立任务从 Pages / raw 镜像清单下载应用固件写入备用分区，屏幕实时显示进度并自动重启；`otaPending` 待验证，连续异常重启自动回滚到另一分区，稳定运行 60 秒后确认有效；配置工具新增 OTA 卡片（检查更新 / 指定版本 / 进度）。
② **LittleFS 离线资源（自定义动画断电不丢）**：`ANIMSTREAM save=1;fps=N` 按帧写入 `/anim/custom.anim`；动画页重启 / 断电后自动从 Flash 逐帧循环播放；`FS?` / `ANIMSTORE?` / `ANIMCLEAR` 查询 / 清除；配置工具 GIF 推流卡片新增“保存到设备”开关与离线动画状态 / 清除按钮。
③ **情景配置 Profiles / Scenes**：`PROFILE save/load/del` 把当前宏按键 / 手柄 / 键盘映射 / 自定义快捷键 / 高级触发 / 编码器 / 声音快照到 `/profiles/*.bin`（最多 12 个）；`SCENE add=<包含程序名>;profile=<方案>` 规则（最多 16 条，`default` 为无匹配回退）；`pc-agent.py` v5.9.0 默认监听前台窗口并发送 `SCENE <exe>`（`--no-scene-watch` 关闭），设备自动切到对应方案；配置工具新增 Profiles / Scenes 卡片。
④ **桌面小助手（设备内置 HTTP 服务，端口 80）**：连上 WiFi 后浏览器打开 `http://设备IP/` 即可：发送中文通知（屏幕浮层弹窗 + 可选蜂鸣）、切换页面 / 亮度、番茄钟（工作 / 休息自动切换，结束通知 + 蜂鸣）、待办清单（LittleFS 持久化、可在屏幕显示未完成项）、快捷文本（`/api/type` 让设备以 USB HID 键盘输入 ASCII）；提供 `/api/status` / `/api/notify` / `/api/page` / `/api/bright` / `/api/pomodoro` / `/api/todo` / `/api/type` 接口。
⑤ **配置备份升级**：导出 / 导入 JSON 现在除按键配置外还包含开机动画风格、屏幕自动轮播 / 亮度 / 天气 / 音乐 / 时钟 / 动态屏保样式、WiFi 开关 / SSID / 城市 / 经纬度 / 刷新间隔 / 时区（出于安全不含 WiFi 密码），导入后自动应用。
⑥ **版本 / 协议**：固件 / 配置工具 / `pc-agent.py` 升级到 **v5.9.0**；串口 **protocol 12** 向后兼容，`CONFIG_VERSION` 保持 5；`INFO?` 追加 `fs / fsTotal / fsUsed / assistantPort` 与 caps `ota / littlefs / anim-store / profiles / assistant`；新增显式函数前向声明（WebServer lambda 导致 Arduino 自动原型生成被跳过）。

**v5.8.2 更新（历史 · 异步天气 / 4 种开机动画风格 / 看门狗与重启诊断 + WiFi 十六进制凭据 + USB 身份 + CI 自动构建与网页烧录）**：
① **天气请求移出主循环**：新增独立 FreeRTOS 任务（核心 0，9KB 栈），HTTP、DNS、JSON 解析不再阻塞按键扫描 / 编码器 / 动画；`weatherTick()` 只负责投递和回收结果，按配置代次丢弃过期结果（`WIFI?` 的 `wxFetching` 表示后台正在获取）；`INFO?` caps 新增 `async-weather`。
② **开机动画固定播放 + 4 种风格**：移除关闭开关（旧 `bootAnim` 失效），每次启动必定播放；NVS `bootStyle` / 菜单「开机动画」/ 配置工具下拉 / `BOOT style=0..3|next|prev` 切换（下次启动生效）：`0` 经典霓虹（约 5s 星点 + 霓虹环 + 进度条，30fps）、`1` 极简脉冲（约 3.2s 呼吸光环 + 细进度线）、`2` 终端启动（约 3.6s BIOS 启动日志逐行输出）、`3` 像素方块（约 3.2s 像素 S3 + 跳动方块 + 分段进度条）；`BOOT?` 查询当前样式，caps 新增 `boot-styles`。
③ **任务看门狗 + 重启原因诊断**：开机动画结束后初始化 15 秒 TWDT（panic 复位），`loop()` 每轮喂狗；`STATUS?` / `INFO?` 新增 `resetReason` / `bootCount` / `crashStreak` / `safeMode`（`poweron/sw/ext/panic/int_wdt/task_wdt/wdt/brownout/...`），启动时串口同步打印诊断横幅；连续 3 次异常重启自动进入**安全模式**（跳过 WiFi 保持 HID 可用，在菜单打开 WiFi、`WIFI connect` 或配置工具保存 WiFi 后解除），稳定运行 60 秒后清零 `crashStreak`。caps 新增 `reset-diag`。
④ **WiFi 凭据十六进制字段**：`WIFI` 新增 `ssid_hex` / `pass_hex` / `city_hex` / `tz_hex`（偶数长度十六进制，逐字节原样写入、不 trim，SSID / 密码 / 城市中可含 `;` `=` 和首尾空格；旧明文 `ssid/pass/city/tz` 继续兼容），NVS 加载不再裁剪 SSID / 城市首尾空格；配置工具连接 v5.8.2+ 固件自动改用十六进制字段，旧固件自动回退明文。caps 新增 `wifi-hex`。
⑤ **USB 设备身份**：TinyUSB 描述符写入厂商 `LittleWhite-TT`、产品名 `ESP32-S3 MacroPad`、固件版本和基于 MAC 的序列号 `MP-XXXXXXXXXXXX`；`INFO?` 返回 `serial / manufacturer / product`。caps 新增 `usb-identity`。
⑥ **GitHub Actions 自动编译 / Release + 网页烧录**：`.github/workflows/build.yml` 在 push / PR 时用 arduino-cli 编译并上传固件产物，推送 `v*` 标签时自动创建 GitHub Release 并附加 `.bin` 与 `SHA256SUMS.txt`，同时把固件与版本清单 `versions.json`（每个版本各自的 `manifest.json` + `latest.json`）镜像到 Pages 同源目录 `pc-tool/firmware/` 与 `firmware-dist` 分支；新增 [`pc-tool/flasher.html`](https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html)（Web Serial + esptool-js），不依赖 `api.github.com`，可**选择任意已发布版本**（默认最新）在 Chrome / Edge 中一键在线烧录。
⑦ 固件 / 配置工具 / `pc-agent.py` 升级到 **v5.8.2**；串口 **protocol 11** 向后兼容，`CONFIG_VERSION` 保持 5；新增 NVS `bootStyle` / `bootCount` / `crashStreak`，移除 `bootAnim`。

**v5.8.1 更新（历史 · 倒计时分秒 / 4 种动画 / 6 种结束报警音 + 日历农历多样式 + 移除顶栏圆形图标）**：
① **倒计时动画 4 种**：`0` 经典沙漏、`1` 霓虹光环（旋转弧段 + 轨道粒子）、`2` 翻页大字（四张翻页卡片）、`3` 心跳警报（ECG 波形 + 呼吸心形）；时钟设置「倒计时动画」或 `CLOCK cdstyle=0..3` 切换（NVS `cdStyle`）。
② **倒计时时长支持分:秒**：范围 `00:01 ~ 180:00`（NVS `cdSec`，兼容旧 `cdMin`）；菜单「倒计时时长」进入分/秒双字段编辑：旋转调当前字段、短按切换分/秒并保存；新增「清空倒计时」菜单项与 `CLOCK cd=reset|clear`。
③ **蜂鸣器重做**：倒计时每秒清脆滴答，最后 10 秒双连滴、最后 3 秒三连急滴（电影式紧迫感）；倒计时结束触发**独立结束报警**（默认开启，不受「计时蜂鸣」关闭影响），可选 6 种音效：`0` **滴嘟警报**（滴嘟~滴嘟~）、`1` **警车警报**、`2` **卡农**、`3` **致爱丽丝**、`4` **欢乐颂**、`5` **小星星**（NVS `cdAlarm` / `cdAlarmOn`）。报警持续直到手动关闭（任意按键 / 编码器中键 / `CLOCK alarm=stop`），最长 60 秒自动停止；报警中屏幕显示音效名、剩余秒数与“短按停止”。
④ **日历农历信息不再单一**：新增 5 种样式「跟随表盘 / 经典卡片 / 霓虹胶囊 / 翻页贴纸 / 极简文字」（NVS `clockInfo`，菜单「日历样式」或 `CLOCK info=0..4`）；默认“跟随表盘”会随 7 种表盘自动变换卡片样式。
⑤ **移除空白顶栏（含左上角圆形图标），内容上移铺满屏幕**：普通页面不再保留原 18px 空顶栏和圆形徽章，状态 / 主机 / 天气 / 网络 / 游戏 / 音乐 / 时钟全部页面重新排版，内容从 y=3 铺满到 y=125；系统菜单顶栏保留标题但移除圆形徽章、标题左移到 x=8。
⑥ 固件 / 配置工具 / `pc-agent.py` 升级到 **v5.8.1**；串口 **protocol 10** 向后兼容；新增 NVS `cdSec` / `cdStyle` / `cdAlarm` / `cdAlarmOn` / `clockInfo`。

**v5.8.0 更新（历史 · 天气 / 音乐 / 时钟多套动态界面 + 页面标题弹窗 + 游戏等待动画重做）**：
① **天气中心 4 套动态界面**：`0` 晴空卡片（动态天气图标 + 飘动云影 + 风线）、`1` 动态天空（全屏天空场景：太阳 / 漂浮云 / 雨雪 / 雷暴闪电 / 雾带）、`2` 气象仪表（温度弧形仪表 + 水波湿度水箱 + 旋转风车 + AQI / 今日范围卡片）、`3` 雷达回波（旋转扫描雷达 + 移动目标光点 + 脉冲环 + 右侧实况面板）；全部 25fps 实时绘制，长按天气页首项即可切换，新增 `WX style=0..3|next|prev` 与 NVS `wxStyle`。
② **音乐中心扩展到 6 种播放器样式**：`0` 流光唱片、`1` 沉浸歌词、`2` 霓虹电台、`3` **频谱舞台**（大频谱柱 + 镜像倒影 + 节拍粒子）、`4` **复古磁带**（双卷轴旋转 + L/R VU 电平表）、`5` **声波星球**（中心发光球 + 环形频谱 + 轨道粒子）。
③ **时钟中心扩展到 7 种表盘**：原 4 种 + `4` **翻页时钟**（三张翻页卡片 + 中缝扫光）、`5` **辉光管**（三只暖橙辉光管 + 阳极网格 + 灯丝闪烁）、`6` **世界时钟**（本地大时间 + 东京 / 伦敦 / 纽约）。
④ **页面标题只在切页时弹窗**：所有普通页顶栏不再常驻“音乐中心 7/8”“时钟中心”等标题和页码，改为切页时弹出约 1.5 秒滑入弹窗（页面标题 + `n/8` + 英文副标题），到期自动擦除；模式切换弹窗与切页弹窗共用一套样式。
⑤ **三款游戏等待动画全部重做**：DiRT 起步灯架 5 灯循环 + 远山 + 尘土 + 尾灯红光；ETS2 城市天际线 / 月牙 / 路灯 / 双闪 / 排烟；CS2 战术雷达扫描 + 移动目标 + 锁定框；顶栏直接显示游戏数据状态与连接指示点。
⑥ 固件 / 配置工具 / `pc-agent.py` 升级到 **v5.8.0**；串口 **protocol 10** 向后兼容，`CONFIG_VERSION` 保持 5，新增 NVS `wxStyle`。

**v5.7.0 更新（历史 · 动态屏保大升级 + 模式切换弹窗）**：
① **15 个实时生成的动态屏保**：原 6 个动画保留并升级，新增 **JS / PHP / Java / Python 编译**（连同重做的 C++ 编译共 5 种语言编译动画）以及 **极光流带 11 / 星际穿梭 12 / 赛博隧道 13 / 霓虹立方 14 / 心跳脉冲 15**。所有内置动画都由程序按 `millis()` 实时计算并逐帧重绘（30fps），不是预录视频，也不是把固定小段内容反复播放；动画选择器支持 3 页 × 6 个卡片分页（旋转翻页）。
② **编译动画重做**：原“磁盘编译 02”改为 **C++ 编译 02**，采用终端风格的真实构建流程（配置 → 逐文件编译 → 警告 → 链接 → 产物 / 体积 / 耗时汇总），每轮轮换目标 / 工具链 / 文件顺序，不再出现 3 段内容近距离重复；新增 **JS 编译 07**（Vite / tsc / esbuild 三套流程切换）、**PHP 编译 08**（Composer + `php -l` + Artisan 缓存）、**Java 编译 09**（Maven / Gradle 切换）、**Python 编译 10**（`compileall` / `py_compile` + wheel 打包）。
③ **模式名不再常驻页面**：设备概览页移除模式名，改为在切换模式时弹出约 1.6 秒的滑入弹窗（中文模式名 + 英文副标题 + 模式徽章），到期自动消失；普通页面、动态屏保（含自定义 GIF 帧）与系统菜单上均生效。
④ 固件 / 配置工具 / `pc-agent.py` 升级到 **v5.7.0**；串口 **protocol 10** 向后兼容，`CONFIG_VERSION` 保持 5，无新增 NVS 键。

**v5.6.2 修复（历史 · HID 释放加固，防止主机按键 / 修饰键卡住）**：
① **组合键 / 媒体键结束补发零报文**：`executeKeyCombo()` / `tapConsumer()` / 横向滚动 / `resetHIDStates()` 在松开时连续补发“全部松开”报文，并处理 `Consumer.release()` 失败重试，避免 USB 端点忙或主机未就绪时松开报文静默丢失。
② **空闲周期兜底**：主循环每 400ms 向主机补发键盘 / 媒体键零报文并松开鼠标按键（`hidIdleGuard()`），即使某次松开报文丢失，卡住的 Ctrl / Alt / Shift / Win 也会在 0.4s 内自动清除；`PERF?` 追加 `hidGuards` 诊断计数。
③ **`LOCK` 自动解锁防误触**：只有持续 ≥4s 的配置工具连接断开才自动解锁，`pc-agent --yield-port` 的短 DTR 脉冲不再误清锁定；版本 **v5.6.2** / 串口 **protocol 10**（向后兼容）。

**v5.6.1 更新（纯优化，功能全部保留）**：
① **离屏画布移入内部 SRAM**：160×128×16bit 画布（40KB）在内部内存充足时优先放内部 RAM，绘制与 SPI 推屏更快、不再占用 PSRAM；内存偏紧时才自动回退 PSRAM。
② **按页面内容调度重绘**：静态页面不再高频重绘——状态页 1s、网络页 1s、主机监控有数据 1s（无数据保留 500ms 等待动画）、天气信息有数据 60s（新数据到达仍立即重绘）；菜单只在变化或底部提示显示期间重绘；游戏 30fps / 音乐 25fps / 秒表 30fps / 时钟表盘 10fps 保持不变。
③ 网络页 IP 改用 `snprintf` 直接格式化，避免临时 `String` 分配；新增 `PERF?` / `PERF reset` 性能诊断命令（帧数、帧/推屏耗时、堆内存、画布位置）；版本 **v5.6.1** / 串口 **protocol 10** / caps 追加 `perf-stats`。

**v5.6.0 更新**：音乐中心重做——
① **3 种播放器样式升级**：`流光唱片`（旋转黑胶 + 环形 16 段真实频谱 + 节拍光晕）、`沉浸歌词`（顶部歌名 + 大歌词平滑滚动卡片 + 16 段频谱柱 + 峰值帽）、`霓虹电台`（动态封面色块 + ON AIR 卡片 + 平滑歌词 + 镜像频谱）。
② **歌词平滑滚动**：逐行上滑 / 下滑 + 颜色渐变（460ms smoothstep），切歌 / 大跳时淡入淡出，不再生硬瞬切。
③ **真实音频律动**：`pc-agent.py` 新增 WASAPI 系统音频回环采集（`soundcard` + `numpy`）→ 16 段对数频谱 / 电平 / 节拍脉冲，15Hz 随 UDP 20780 发送（MusicPacket v2，330 字节）；设备端 25fps 快起慢落平滑 + 峰值帽 + 节拍光晕。未安装依赖或无音频时频谱保持静止，不再播放固定假动画。
④ 新增串口命令 `BOOTLOADER`：设备直接重启进 ROM 下载模式（原生 USB 重新枚举为下载串口），后续升级无需按 BOOT 键；版本 **v5.6.0** / 串口 **protocol 9**。

**v5.5.0 更新**：交互与视觉全面升级——
① **当前模式长按进入专属快捷设置**：动态屏保页长按直接选 6 个内置动画；时钟中心长按直接选倒计时 / 秒表 / 表盘 / 蜂鸣 / 时长；音乐中心长按切换 3 种播放器样式；其余页面长按进入对应设置（并保留“全部设置”入口）。
② **正式模式命名**：设备概览 / 主机监控 / 天气信息 / 动态屏保 / 网络信息 / 游戏中心 / 音乐中心 / 时钟中心；动态屏保为纯全屏展示，**无标题、无页码**。
③ **动态屏保重做**：磁盘编译改为无进度条的无限扫描编译日志流；新增 **智能之眼 06**（眨眼 / 左右扫视）；**黑洞视界 04** 加入吸积盘、事件视界与光子环。
④ **时钟中心重做**：4 套全新表盘（流光极简 / 霓虹矩阵 / 经典腕表 / 巨幕秒数）；秒表与倒计时改为**独立全屏动画界面**（倒计时为漏斗 + 外围进度圆环；单击暂停/继续，长按退回时钟表盘）。
⑤ **音乐中心修复与样式**：pc-agent 对酷狗 20.1 增加只读内存时间轴，解决 SMTC 进度 / 总时长恒为 0 导致歌词停在第一句的问题；新增 **流光唱片 / 沉浸歌词 / 霓虹电台** 3 种播放器样式（长按切换，NVS `musicStyle`）。
⑥ 固件 / 配置工具 / pc-agent 升级到 **v5.5.0**，串口协议 **protocol 8**。

**v5.4.0 更新**：屏幕扩展到 **8 页**——新增 **音乐模式**（pc-agent 通过 Windows SMTC 读取正在播放的歌名 / 歌手 / 进度，网易云 LRC 同步歌词经 UDP 20780 推送）与 **时钟模式**（4 种时钟样式，常显日期 / 星期 / 秒级时间 / 农历 / 节假日；秒表、倒计时与可选计时蜂鸣，菜单 + `CLOCK` 命令控制）。全新 30fps 开机动画；GIF 帧数上限降为 **10 帧**并优化推帧读取消除起始卡顿；移除页面底部“双击切页 · 长按菜单”等提示；修复配置工具断开后 HID 锁定残留导致编码器单击 / 双击失灵的 bug。

**v5.3.1 修复**：修正 ST7735S 模块红蓝通道互换（`TFT_RGB_ORDER 0 → 1`），上传图片 / GIF 与界面主题色均恢复正确 RGB。

**v5.3.0 更新**：游戏模式升级为 **游戏中心（DiRT Rally 2.0 / 欧卡2 ETS2 / CS2）**：
手柄模式自动进入游戏页，**页内双击编码器切换游戏**，**长按编码器退出游戏页并回到最近普通页**；
`pc-agent.py` 新增后台游戏遥测桥（ETS2 共享内存 + CS2 GSI → 设备 UDP 20779），无需 SimHub。
内置动画扩展为 **5 个**：黑客代码雨 01、**代码编译 02**、霓虹波形 03、星际穿越 04、霓虹弹球 05（菜单 / 配置工具 / `ANIM preset=` 切换）。
修复 v5.2 图片 / GIF 颜色错乱（字节序）问题：**静态图片只发送 1 帧并直接保持显示**；新增文件限制——静态图片 ≤ 1MB 且 ≤ 1000×1000 像素，GIF ≤ 4MB 且 ≤ 1000×1000、最多 10 帧。
WiFi 账号密码经配置工具 USB 串口写入 NVS 后每次上电自动重连；不配置 WiFi 时设备仍可完全离线作为键盘 / 手柄使用。

[![MCU](https://img.shields.io/badge/MCU-ESP32--S3-blue)](https://www.espressif.com/)
[![USB](https://img.shields.io/badge/USB-HID%20%2B%20CDC-success)]()
[![Display](https://img.shields.io/badge/Display-ST7735S%20160x128-ff69b4)]()
[![WiFi](https://img.shields.io/badge/WiFi-optional%20online%20data-0aa)](docs/usage.zh-CN.md)
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)
[![Version](https://img.shields.io/badge/version-v5.10.9-blue)](CHANGELOG.md)
[![Docs](https://img.shields.io/badge/Docs-%E4%B8%AD%E6%96%87-informational)](docs/usage.zh-CN.md)
[![Build](https://github.com/LittleWhite-TT/ESP32-s3-link/actions/workflows/build.yml/badge.svg)](https://github.com/LittleWhite-TT/ESP32-s3-link/actions/workflows/build.yml)

> **当前版本 v5.10.9** · 更新记录见 [CHANGELOG.md](CHANGELOG.md) · 旧版本全部保留，见 [docs/VERSIONS.md](docs/VERSIONS.md)
>
> **下载与烧录**：不想装 Arduino IDE？到 [Releases](https://github.com/LittleWhite-TT/ESP32-s3-link/releases/latest) 下载 `ESP32-S3-MacroPad-v5.10.9-merged.bin`，用 **Chrome / Edge** 打开 [网页烧录工具 flasher.html](https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html) 选择固件（支持选择历史版本）后点击“连接并烧录”即可（基于 Web Serial + esptool-js，无需安装任何软件；同源镜像不依赖 `api.github.com`，下载后自动校验 SHA-256）；也可下载 `ESP32-S3-MacroPad-v5.10.9.bin` 用 esptool / Arduino IDE 烧录。每次推送 / PR 由 GitHub Actions 自动编译验证。
>
> 每个版本都会同时打 git tag 并归档到 `firmware/archive/`、`pc-tool/archive/`，**升级不会覆盖上一版**（v4.0.0 已归档）。
>
> v5 固件需要先安装 **LovyanGFX** 库，在 Arduino IDE 里选择 **PSRAM = OPI PSRAM**（N16R8 / N8R8 模组）、
> **Flash Size = 8MB**（16MB 模组也选 8MB，分区布局使用前 8MB）和 **Partition Scheme = Custom**（使用 `firmware/ESP32-S3-MacroPad/partitions.csv`：双 OTA 槽 + 2.625MB LittleFS；v5.9.0 固件约 1.68MB，4MB Flash 模组无法容纳双 OTA）。
> 命令行 FQBN：`esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=custom,FlashSize=8M`。
> 详见下方“环境准备”和“烧录固件”。

> 这是“增高架按键项目”的 USB 配置版本：
> 保留原来的 3 模式、10 键、旋转编码器、蜂鸣器、双击/长按和自定义宏，
> 所有配置继续走同一根 USB 串口（不再使用原 WiFi 版的 HTTP 服务器）；WiFi 只用于设备端在线天气 / 空气质量 / NTP 与游戏模式 UDP 遥测。

> **在线使用（GitHub Pages）：**
> <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
>
> 用 Chrome / Edge 打开后点“连接设备”即可，不需要下载 HTML。
>
> 只想看看界面？打开 **`?demo=1`**（[演示模式](https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html?demo=1)），不会连接设备。
>
> 烧录的是旧固件？在线工具标题下方有 **“界面版本”** 下拉框，可以在同一链接内切到对应的
> `v4.0.0`（带屏幕旧界面）、`v3.0.0`（无屏幕）或 `v2.0-usb` 界面；
> 用当前 v5.10.1 界面连接旧固件时，页面顶部也会自动提示一键切换。

---

## 目录

- [功能特性](#功能特性)
- [三种模式](#三种模式)
- [仓库结构](#仓库结构)
- [第一次使用：环境准备](#第一次使用环境准备)
  - [1. 安装 Arduino IDE](#1-安装-arduino-ide)
  - [2. 安装 ESP32 开发板包](#2-安装-esp32-开发板包)
  - [2.1 安装 LovyanGFX 图形库（v4 / v5 必需）](#21-安装-lovyangfx-图形库v4--v5-必需)
  - [3. 安装 USB 转串口驱动](#3-安装-usb-转串口驱动)
  - [4. 选择开发板和端口](#4-选择开发板和端口)
  - [5. 首次上传](#5-首次上传)
  - [6. 首次检查清单](#6-首次检查清单)
- [快速开始](#快速开始)
  - [1. 准备硬件](#1-准备硬件)
  - [2. 烧录固件（关键）](#2-烧录固件关键)
  - [3. 连接配置工具](#3-连接配置工具)
  - [4. 运行电脑端伴侣 pc-agent.py（屏幕数据推送，可选）](#4-运行电脑端伴侣-pc-agentpy屏幕数据推送可选)
- [硬件接线](#硬件接线)
- [配置工具](#配置工具)
- [串口协议](#串口协议)
- [常见问题](#常见问题)
- [文档](#文档)
- [开发说明](#开发说明)
- [许可证](#许可证)

---

## 功能特性

- **USB HID 核心完全离线**：不配置 WiFi 也能插 USB 即用，按键 / 手柄 / 宏不依赖网络。
- **可选设备端 WiFi（v5.0.0）**：SSID / 密码经配置工具 USB 串口写入 NVS，上电自动重连、断线自动重试；
  连接后在线获取 Open-Meteo 天气、空气质量（欧洲 AQI + PM2.5）与 NTP 校时，不配置时自动保持关闭。
- **USB HID**：原生 USB 键盘 + 多媒体键 + 游戏手柄。
- **10 个可编程按键**：每个按键可单独配置功能。
- **3 种工作模式**：宏按键 / 手柄 / 键盘映射，用三档开关切换。
- **旋转编码器**：支持旋转 + 按下，每个模式可独立配置。
- **双击 / 长按**：每个按键可配置额外动作，宏模式与键盘映射模式都生效。
- **自定义快捷键**：最多 20 组，可分配给任意按键（两种模式通用）；支持可视化键盘与直接按键录制。
- **手柄按键可重映射**：10 个实体按键可映射成任意 HID 手柄按钮（含 Start / Select / L3 / R3），也可设为不发送。
- **原生鼠标滚轮**：编码器可直接输出滚轮、横向滚动，不需要任何上位机程序。
- **编码器可当手柄用**：旋转编码器可输出左摇杆左右或十字键左右，适合当菜单翻页。
- **改键时自动锁定**：网页连接设备后按键不会发到电脑，可以放心按。
- **换电脑即插即用**：按键映射 / 自定义快捷键 / 宏 / 模式 / WiFi / 显示样式都保存在设备 NVS；原生 USB HID 在新电脑上免驱直接使用，改键只需 Chrome/Edge 打开配置工具；电脑状态、音乐频谱、三款游戏遥测、GIF 推流等电脑侧功能再在新电脑运行 `pc-agent.py` 即可（CS2 / DiRT 配置由 pc-agent 自动写入，ETS2 需要游戏目录已有遥测插件）。
- **布局总览**：网页里一眼看到当前模式下每个键、编码器的作用，按实体键会实时高亮。
- **预设模板**：办公 / 媒体 / 游戏三套布局一键应用，也可导出 JSON 分享给别人。
- **演示模式**：打开 `?demo=1` 就能不接设备预览整套界面（v5 演示含 WiFi / 在线天气 / 8 页屏幕状态 / 天气 4 样式 / 音乐 6 样式 / 时钟 7 表盘 / 15 个动态屏保）。
- **蜂鸣器反馈**：按键、模式切换、编码器都有提示音，可关闭。
- **1.8 寸彩色中文屏幕（v5.5 共 8 页）**：ST7735S 160×128 横屏，正式模式名称：**设备概览 / 主机监控 / 天气信息 / 动态屏保 / 网络信息 / 游戏中心（仅手柄模式）/ 音乐中心 / 时钟中心**；
  天气中心 4 套动态界面（晴空卡片 / 动态天空 / 气象仪表 / 雷达回波，25fps 实时动画）；音乐中心 6 种播放器样式（流光唱片 / 沉浸歌词 / 霓虹电台 / 频谱舞台 / 复古磁带 / 声波星球，长按切换）+ **真实 16 段音频频谱律动**（WASAPI 回环）+ 平滑滚动歌词 + 歌名 / 歌手 / 进度（`pc-agent.py` SMTC + 酷狗只读内存时间轴 + 网易云歌词，UDP 20780）；时钟中心 7 套表盘（流光极简 / 霓虹矩阵 / 经典腕表 / 巨幕秒数 / 翻页时钟 / 辉光管 / 世界时钟）+ 日期 / 星期 / 秒级时间 / 农历 / 节假日，秒表与倒计时为独立全屏动画界面（漏斗 + 环形进度，单击暂停 / 长按退回时钟表盘）；
  倒计时 4 种实时动画（经典沙漏 / 霓虹光环 / 翻页大字 / 心跳警报），支持分:秒设定（00:01–180:00）、清空倒计时；倒计时滴答在最后 10 秒 / 3 秒自动加密为双连滴 / 三连急滴，结束报警可选 6 种音效（滴嘟警报 / 警车警报 / 卡农 / 致爱丽丝 / 欢乐颂 / 小星星），任意键手动关闭、最长 60 秒；农历/节假日信息 5 种样式（跟随表盘自动变换 / 经典卡片 / 霓虹胶囊 / 翻页贴纸 / 极简文字）。
  渐变背景、圆角卡片、图标顶栏、渐变进度条；页面标题（如“音乐中心 7/8”“时钟中心”）不再常驻顶栏，改为切页时短暂弹窗显示后自动消失（模式切换同样弹窗）；12px 中文点阵字库（LovyanGFX 内置 `efontCN`），UTF-8 安全截断。
- **副屏常驻 + 新增主题（v5.10.3）**：第二块同规格 ST7735S（共用 SPI，新增 `CS→GPIO38`、`BLK→GPIO48`）默认跟随主屏镜像；菜单「副屏常驻」或 `DISP second=...` 可固定显示任意页面，主屏切页 / 菜单 / 弹窗 / 通知 / 秒表倒计时全屏不影响副屏，编码器双击只切主屏；副屏动画页支持电脑推帧与离线 GIF 独立播放。主机监控 / 音乐中心 / 时钟中心分别扩展至 9 / 17 / 19 套样式（音乐中心 v5.10.9 起 23 套），倒计时与秒表各新增 3 套宇航员表盘。
- **副屏背光独立缩放（v5.10.4）**：修复不同批次 ST7735S 模块背光效率差异导致的副屏过曝——副屏 PWM 占空比默认按主屏亮度的 **50%** 输出（NVS `dispBright2`，主屏 80% 时副屏约 40%），可用 `DISP bright2=0..100` 或配置工具「副屏背光比例」滑杆微调；`DISP?` 追加 `secondBright`，`INFO?` caps 追加 `second-bright`。
- **音乐频谱自愈（v5.10.5）**：`pc-agent.py` 的 WASAPI 系统音频回环增加看门狗：播放中连续 **3 秒**无音频信号自动重新打开默认扬声器回环流，每秒核对默认扬声器并在切换设备时立即重连；超过 2.5 秒没有新数据把 `audioActive` 置为 `false`；重连日志「音频频谱回环重新连接: …」。解决电脑休眠恢复 / 切换默认播放设备后歌名歌词正常但频谱全为 0、所有音乐律动停止的问题。
- **板载 RGB 灯（v5.10.6）**：板载 WS2812（默认 `RGB_LED_PIN 48`，与副屏背光共用；`38` 为 v1.1 板副屏 CS 共用；`-1` 关闭）复位后不再常白；常态 7 种灯效（熄灭 / 常亮 / 呼吸 / 呼吸换色 / 闪烁 / 彩虹 / 彩色闪烁）+ 颜色 + 亮度，音乐播放且 `pc-agent.py` 回环音频有效时自动跟随律动；串口 `RGB?` / `RGB mode=...;color=...;bright=...;music=...`，菜单「RGB 灯效 / RGB 音乐律动 / RGB 亮度 / RGB 颜色」，配置工具「板载 RGB 灯」卡片；NVS `rgbMode / rgbColor / rgbBright / rgbMusic`。
- **音乐中心样式 18..22（v5.10.9）**：`18 STARLIGHT` 星光唱片（紫色星域 56 颗闪烁星点 + 中央大黑胶旋转高光 + 彩色环形进度 + 唱臂 + `VOL / BASS / TREBLE` 真实频段统计 + 歌词）；`19 WAVE MODE` 电磁脉冲（深蓝点阵 + 3 层面积 / 5 层镜像声波带 + 中心竖线 + 右侧 6 行真实频段刻度 + 虚线渐变进度 + 底部曲名 / 歌手栏）；`20 MUSIC MODE` 青幻点阵（黑底绿色点阵 + 16 段真实频谱块（顶部高亮 + 峰值帽）+ 白色像素音符 + 时间 / 播放 / 歌词 / 2px 进度）；`21 RADIO MODE` 复古收音机（浅灰点阵 + 天线 / 旋钮 / 双 LCD / 扬声器网罩 + 左侧 5 根波形 + 右侧 4 列 EQ + `STEREO` 徽标 + 底部控制条）；`22 DJ MIX`（黑粉霓虹外框 + 双打碟盘旋转高光 + 中央两列推子混音台 + 时间牌 + 左右迷你频谱盒 + `VOL` 胶囊 + 歌词 + 霓虹进度）；全部只使用真实遥测并受 `musicVis` 显隐位控制（`MUSIC style=18..22`，`INFO?` 的 `musicStyles[]` 追加 `{id:18..22}`，共 23 项）。
- **音乐中心样式 17「RETRO MIX」（v5.10.8）**：复古磁带播放器——双卷轴反向旋转（速度随电平 / 节拍变化，暂停停转）+ 左右音频波形（左侧低频 0..5 + 高频 15..10，右侧中高频 6..12，仅频谱可见时显示）+ 右侧控制面板（▶ / ❚❚、`MONO`、`VOL` + 音量百分比）+ 磁带标签歌名 + `OLD SCHOOL` 标签 + 歌词滚动 / 歌手 / 进度条 / 两行时间 + 小齿轮；全部 ASCII 使用 Font0 1x、中文 12px 高度完整显示，修正了控制面板溢出、右侧波形被遮挡、时间与齿轮 / 边框重叠、螺丝压到歌词条等问题（`MUSIC style=17`，`INFO?` 的 `musicStyles[]` 追加 `{id:17,name:"RETRO MIX"}`，共 18 项）。
- **音乐模式 SMTC 轮询修复（v5.10.7）**：`pc-agent.py` 的 SMTC 会话管理器只请求一次并缓存、查询移到独立后台线程（约 3Hz、单会话 0.5s 超时、失败退避重建），多会话优先选正在播放的会话；酷狗时间轴移入工作线程并按进程缓存 vtable / 限制扫描预算；WASAPI 回环切换设备去抖 0.7s + 最小重开间隔 3s。解决“浏览器视频后再切音乐时电脑卡顿、关闭浏览器后设备一直等待电脑数据 / 切歌不及时”的问题。
- **流畅动画（v5.2）**：TFT SPI 写时钟 27→40MHz（`TFT_SPI_WRITE_HZ` 可调回 27MHz）；动画页 30fps；游戏模式 30fps。
- **15 个动态屏保（v5.7）**：动态屏保页**全屏纯展示（无标题 / 无页码）**——`0` 代码雨 01、`1` **C++ 编译 02**（真实终端构建日志）、`2` 霓虹示波 03、`3` 黑洞视界 04、`4` 霓虹弹球 05、`5` 智能之眼 06、`6` **JS 编译 07**（Vite / tsc / esbuild）、`7` **PHP 编译 08**（Composer / Artisan）、`8` **Java 编译 09**（Maven / Gradle）、`9` **Python 编译 10**（compileall / wheel）、`10` **极光流带 11**、`11` **星际穿梭 12**、`12` **赛博隧道 13**、`13` **霓虹立方 14**、`14` **心跳脉冲 15**；全部由程序按 `millis()` 实时绘制（30fps）。未收到自定义帧时播放所选屏保，屏保页**长按**打开动画选择器（15 个动画 2×3 分页，旋转翻页；或配置工具 / `ANIM preset=0..14` 切换并写入 NVS `animPreset`）。
- **在线工具直接推本地 GIF / 图片（v5.2 / v5.3 / v5.4）**：配置工具“动态屏保 · 内置动画 / 本地 GIF / 图片推流”卡片选择本地 GIF / PNG / JPG / WebP，浏览器内解码并缩放居中为 160×128 RGB565，通过 `ANIMSTREAM` 直接推送到动态屏保页，**无需运行 pc-agent.py**。
  v5.3 修复图片 / GIF 颜色错乱（RGB565 字节序 + v5.3.1 `TFT_RGB_ORDER 1` 红蓝通道修正），**单张静态图片只发送 1 帧并直接保持显示**（不再循环推流）；静态图片限制 ≤ **1 MB**、≤ **1000×1000 像素**，GIF 限制 ≤ 4 MB、≤ 1000×1000、**≤ 10 帧**（v5.4 为流畅度降低上限并优化 32KB/轮搬运消除起始卡顿），超限直接拒绝解析。
- **游戏中心（v5.1 / v5.3）**：模式开关拨到**手柄（GAMEPAD）**时屏幕自动显示第 6 页「游戏模式」，其他模式下不会出现、也无法切换。
  - **DiRT Rally 2.0**：UDP `20778` 直连或 SimHub 转发；v5.8 起步灯架 + 远山 + 尘土等待动画 + 档位 / 时速 / RPM / 刹车 / 油门仪表。
  - **欧卡2（ETS2）**：`pc-agent.py` 读取遥测插件共享内存 → UDP `20779`；v5.8 城市天际线 / 路灯 / 双闪 / 排烟等待动画；仪表显示车速、档位、定速、RPM、油量、限速、导航距离/时间、休息倒计时。
  - **CS2**：`pc-agent.py` 自动写入 GSI 配置并监听 `127.0.0.1:3052` → UDP `20779`；v5.8 战术雷达扫描 / 移动目标 / 锁定框等待动画；面板显示比分 / 回合倒计时、生命 / 护甲、武器 / 弹夹备弹、K/D/助攻、金钱、C4 / 拆弹器。
  - **页内双击编码器**在 DiRT → 欧卡2 → CS2 间切换游戏（NVS `gameSel`，上报 `GAME:SEL=n`）；**页内长按编码器**退出游戏页并回到最近一次普通页（上报 `DISP:PAGE=n`）。普通页上的双击切页 / 长按菜单保持不变。
- **开机动画固定播放（v5.8.2：4 种风格可选）**：每次启动必定播放、不可关闭（旧 `bootAnim` 失效）；`0` 经典霓虹（约 5s：星点粒子 + 旋转霓虹环 + ESP32 S3 徽标 + MacroPad 标题 + 阶段文字 + 流光进度条，18 音旋律）、`1` 极简脉冲（约 3.2s：呼吸光环 + 细进度线）、`2` 终端启动（约 3.6s：BIOS 启动日志逐行输出 + 光标 + 进度条）、`3` 像素方块（约 3.2s：像素 S3 + 跳动方块 + 分段进度条）；各风格配独立 LED 节奏与蜂鸣器旋律，用菜单「开机动画」/ 配置工具 / `BOOT style=0..3|next|prev` 切换（NVS `bootStyle`）。
- **可靠性与诊断（v5.8.2）**：15 秒任务看门狗（TWDT，panic 复位）+ 启动原因 / 启动次数 / 连续异常重启记录；连续 3 次异常重启自动进入安全模式（跳过 WiFi 保 HID 可用），稳定运行 60 秒自动清零；`STATUS?` / `INFO?` 可查 `resetReason / bootCount / crashStreak / safeMode`。
- **OTA 无线升级 + 离线资源 + 情景配置 + 桌面助手（v5.9.0）**：自定义 8MB 分区（双 OTA 槽 + 2.625MB LittleFS）支持 `OTA check` / `OTA update` 从镜像清单升级并自动回滚；自定义动画可保存到 LittleFS 断电循环播放；`PROFILE` / `SCENE` 按前台程序自动切换按键方案（pc-agent 上报）；设备内置 HTTP 助手页面（通知 / 页面 / 亮度 / 番茄钟 / 待办 / 快捷文本），配置工具新增 OTA、Profiles / Scenes、离线动画卡片与完整备份导入导出。
- **当前模式快捷设置 + 完整系统菜单（v5.5.0）**：普通页面长按编码器约 0.65 秒直接进入**当前模式的专属设置**（动态屏保 → 动画选择器；时钟中心 → 表盘 / 倒计时 / 秒表 / 时长 / 蜂鸣；音乐中心 → 播放器样式；天气 / 网络 / 主机 / 设备 → 对应设置），第一项即可操作，末项“全部设置”进入完整菜单；旋转选择 / 调值、短按确认、长按返回；
  完整菜单含 30 项：显示页面（8 页，手柄模式含游戏中心）、副屏常驻、自动轮播、背光亮度、WiFi 开关、在线天气、天气样式、立即刷新天气、开机动画（4 种风格循环切换）、按键声音、LED 指示灯、RGB 灯效、RGB 音乐律动、RGB 亮度、RGB 颜色、动态屏保、表盘样式、计时蜂鸣、倒计时时长、倒计时动画、秒表表盘、报警音效、结束报警、日历样式、播放器样式、电脑页面样式、网络页面样式、清除自定义动画、恢复出厂设置、退出。菜单打开时暂停自动轮播、编码器不输出 HID。
- **编码器日常操作（v5.1.0；v5.5 时钟工具界面扩展）**：**双击**切换下一个可用显示页面（写入 NVS 并上报 `DISP:PAGE`）；**长按 0.65 秒**打开当前模式快捷设置（游戏页仍退出）；**短按**执行原配置动作（延后约 0.3 秒等待双击判定）。时钟秒表 / 倒计时全屏界面内：**单击暂停 / 继续，长按退回时钟表盘**。
  **短按**执行原配置动作（会延后约 0.3 秒等待双击判定）。8 秒自动轮播可选；亮度 0–100 可调，所有设置写入 NVS。
- **电脑端伴侣 `pc-agent.py`（v5.9.0）**：通过 USB 串口推送 CPU / 内存 / GPU / 温度 / 网络速率、带风速 / AQI / PM2.5 的天气以及缩放居中后的 GIF 帧（实时推流 1–8 fps，最多 10 帧）；v5.9.0 默认监听前台窗口并发送 `SCENE <exe>` 驱动设备情景配置自动切换（`--no-scene-watch` 关闭、`--scene-interval` 调整间隔）；`--yield-port` 共享串口、`--log-file`、与配置工具共存重试；
  后台游戏 / 音乐桥（默认开启，`--no-game-bridge` 关闭）：ETS2 共享内存 + CS2 GSI HTTP（自动写入 `gamestate_integration_macropad.cfg`，端口 3052）→ 设备 UDP `20779`；SMTC 音乐信息 + 网易云 LRC 同步歌词 → UDP `20780`（酷狗 20.1.x 的 SMTC 时间轴恒为 0，v5.5 起额外通过只读内存时间轴读取播放位置 / 总时长，歌词随进度滚动）；WASAPI 回环频谱自 v5.10.5 起带静音 / 切换设备自愈，休眠恢复后无需重启 pc-agent 即可恢复律动。v5.5 起 pc-agent 从串口 `WIFI?` 自动读取设备当前 IP 并用于 UDP 发送，同时在 IP 变化时自动更新 DiRT Rally 2.0 `hardware_settings_config.xml` 的 `<udp ... port="20778">` 目标地址（每 20 秒复核，设备换 IP 不再需要手动改游戏配置）。
  附带 **`pc-tool/install-autostart.ps1`** 一键安装 / 卸载开机自启（默认共享串口、隐藏窗口运行），并安装 **「MacroPad 助手开关」**（`pc-tool/pc-agent-switch.pyw`，开始菜单 / 桌面快捷方式，随时启动 / 暂停 pc-agent.py）。
  游戏遥测桥是独立线程，配置工具占用串口时仍能通过 WiFi 更新游戏页；不运行 pc-agent 时 DiRT 直连、设备端 WiFi 天气与内置动画照常工作。
- **配置保存在 NVS**：断电不丢，升级固件会自动迁移，不会清空；WiFi / 在线天气 / 屏幕 / 系统开关也保存在 NVS。
- **网页配置工具**：单文件 HTML，用 Chrome / Edge 的 Web Serial 直接读写设备；v5.9.0 起新增 OTA 升级、情景配置 Profiles / Scenes、离线动画保存与清除、桌面助手入口与完整配置备份导入，并保留 v5.8.2 的开机动画样式、重启诊断、WiFi 十六进制凭据、USB 身份与异步天气状态；另有独立的网页烧录工具 `pc-tool/flasher.html`（支持选择任意已发布版本）。
- **开源**：MIT 许可证，欢迎修改和二次开发。

---

## 三种模式

| 模式 | 模式开关 | 行为 |
| --- | --- | --- |
| **MACRO** | GPIO8 接 GND | 每个按键执行预设宏 / 媒体键，编码器默认调音量 |
| **GAMEPAD** | GPIO9 接 GND | 10 个按键变成 USB HID 手柄按钮（按钮号可自定义） |
| **NEUTRAL** | 两个都不接 | 每个按键执行键盘映射，也可以直接绑内置动作 / 自定义快捷键 |
| **ERROR** | 两个都接 GND | 接线错误，两个 LED 同时亮 |

> 模式开关使用 **单刀三掷、中间断开**（`ON-OFF-ON`）开关，
> 公共端接 GND，两个档位分别接 GPIO8 / GPIO9。

---

## 仓库结构

```text
ESP32-s3-link/
├── firmware/
│   ├── ESP32-S3-MacroPad/
│   │   └── ESP32-S3-MacroPad.ino   # 当前 v5.8.2 固件（Arduino IDE 打开这个）
│   └── archive/                    # 冻结的历史大版本，原样保留，可直接打开烧录
│       ├── v2.0-usb/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
│       ├── v3.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
│       └── v4.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
├── pc-tool/
│   ├── config-tool.html            # 当前 v5.8.2 配置工具（Chrome / Edge；8 页屏幕 + 15 动态屏保 + 天气/音乐/时钟多界面 + 本地图片/GIF 推流 + 开机动画样式 + WiFi）
│   ├── flasher.html                # v5.8.2 网页烧录工具（Web Serial + esptool-js，在线烧录 Release 固件）
│   ├── vendor/esptool-js.js        # 网页烧录器使用的 esptool-js 0.5.6 单文件包（本地打包，不依赖 CDN）
│   ├── pc-agent.py                 # v5.8.2 电脑端伴侣：电脑状态 / 天气 / GIF + 游戏遥测桥 + SMTC 音乐/歌词桥 + 酷狗时间轴 + WASAPI 音频频谱（Python 3）
│   ├── install-autostart.ps1       # v5.1.0：一键安装 / 卸载 pc-agent 开机自启（默认共享串口、隐藏运行，-Remove 卸载）
│   └── archive/                    # 冻结的历史大版本配置工具
│       ├── v2.0-usb/config-tool.html
│       ├── v3.0.0/config-tool.html
│       └── v4.0.0/config-tool.html
├── docs/
│   ├── usage.zh-CN.md              # 使用说明：烧录、连接、配置、屏幕 / 菜单 / WiFi、排障
│   ├── wiring.zh-CN.md             # 硬件接线：引脚表、BOM、接线图
│   └── VERSIONS.md                 # 版本保留策略与回滚方法
├── .github/workflows/build.yml     # v5.8.2 GitHub Actions：arduino-cli 编译 + Release 发布
├── CHANGELOG.md                    # 每个版本改了什么
├── LICENSE
└── README.md
```

> Arduino IDE 要求 **文件夹名与 `.ino` 文件名一致**，
> 所以固件放在 `firmware/ESP32-S3-MacroPad/` 目录下，直接打开即可。
> 归档目录同样遵守这个规则，所以 **旧版固件也能直接打开烧录**，不需要改名。

---

## 第一次使用：环境准备

> **第一次用 Arduino IDE 连 ESP32，常见现象：**
>
> - `工具 → 开发板` 里找不到 `ESP32S3 Dev Module`
> - `工具 → 端口` 是灰的，或者只有 `COM1`
> - 设备管理器里有黄色感叹号 / “未知设备”
>
> 这不是固件问题，而是电脑还缺 **ESP32 开发板支持包** 或 **USB 转串口驱动**。
> 已经装好环境、能看到 `COMx` 的可以直接跳到 [快速开始](#快速开始)。

### 1. 安装 Arduino IDE

- 从官网下载 **Arduino IDE 2.x**：
  <https://www.arduino.cc/en/software>
- Windows 64 位可直接下载安装包：
  <https://downloads.arduino.cc/arduino-ide/arduino-ide_latest_Windows_64bit.exe>
- Windows 安装过程中如果询问是否安装驱动，选择允许。
- **不需要额外安装“串口调试助手”**：Arduino IDE 自带串口监视器，
  后面验证 `PING` 就用它。

### 2. 安装 ESP32 开发板包

1. 打开 Arduino IDE → **File → Preferences**
2. 在 **Additional boards manager URLs** 里填入：

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. 打开 **Tools → Board → Boards Manager**
4. 搜索 `esp32`，安装 **ESP32 by Espressif Systems**
5. 建议使用 **3.3.x**（本项目在 3.3.11 上构建）

安装完成后，`Tools → Board` 里才会出现 **ESP32S3 Dev Module**。

> 如果 Board 菜单里没有 ESP32S3：检查 URL 是否填对、安装是否完成，
> 必要时重启 Arduino IDE。

### 2.1 安装 LovyanGFX 图形库（v4 / v5 必需）

v4.0.0 起的 ST7735S 屏幕驱动与 v5.x 的中文字库（`efontCN_12`）都基于 **LovyanGFX**（本项目在 **v1.2.28** 上构建）；不安装会报 `LovyanGFX.hpp: No such file or directory`。

- **Arduino IDE 2.x（推荐）**：左侧 **库管理器（Library Manager）** 搜索 `LovyanGFX`，安装 **LovyanGFX by lovyan03**。
- **手动安装**：从 <https://github.com/lovyan03/LovyanGFX> 下载 ZIP，
  Arduino IDE → **Sketch → Include Library → Add .ZIP Library…** 选择该 ZIP。
- 如果之前装过别的 ST7735 库（Adafruit_ST7735 等），本固件不需要它们，但也不会冲突。
- 装好后可以在 `文件 → 示例 → LovyanGFX` 里看到示例；重新打开 `ESP32-S3-MacroPad.ino` 再编译。

### 3. 安装 USB 转串口驱动

这一步最容易被忽略。不同板子需要的驱动不同，**直接点下面的链接下载**：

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
- 设备管理器 → **端口 (COM 和 LPT)**：
  - 有 `COMx` 且名字如上 → 驱动正常
  - 显示“未知设备”“USB2.0-Serial”或带黄色感叹号 → 先装驱动
  - 只有 `COM1` → ESP32 还没有枚举出来，继续检查驱动/线/口
- 安装驱动后**拔插一次 USB**，再打开设备管理器确认。
- **不要选 `COM1`**，那是主板自带串口，不是 ESP32。

> 如果装完驱动仍然没有 `COMx`：
> 换一根确认能传数据的 USB 线 → 换一个 USB 口 → 按住 **BOOT** 点一下 **RESET**
> 再松开 **BOOT**，看是否出现下载模式端口。

### 4. 选择开发板和端口

- **Board**：`ESP32S3 Dev Module`
- **Port**：设备对应的 `COMx`

如果 Port 菜单是灰的或为空，回到第 3 步检查驱动和 USB 线。

### 5. 首次上传

1. 按 [烧录固件](#2-烧录固件关键) 里的 USB 设置选好：
   - `USB Mode = USB-OTG (TinyUSB)`
   - `USB CDC On Boot = Enabled`
2. 点击上传。
3. 第一次编译可能需要几分钟，属于正常现象。
4. 成功标志：`Hash of data verified`、`Hard resetting via RTS pin...`
5. 失败时：
   - 按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**，再上传
   - 把 **Upload Speed** 从 `921600` 降到 `115200`
   - 关闭 Arduino 串口监视器、配置工具网页等占用串口的程序

### 6. 首次检查清单

- [ ] 已安装 Arduino IDE 2.x
- [ ] 已安装 **ESP32 by Espressif Systems**（3.3.x）
- [ ] 已安装 **LovyanGFX** 库（v1.2.28 或兼容版本）
- [ ] CH340 / CP2102 板已安装对应驱动
- [ ] 使用的是 **USB 数据线**，不是纯充电线
- [ ] 设备管理器能看到 `COMx`
- [ ] Board 选的是 `ESP32S3 Dev Module`
- [ ] Port 选的是设备的 `COMx`
- [ ] `USB Mode = USB-OTG (TinyUSB)`
- [ ] `USB CDC On Boot = Enabled`
- [ ] `PSRAM = OPI PSRAM`（N16R8 / N8R8 等 8MB Octal PSRAM 模组；无 PSRAM 模组保持 Disabled）
- [ ] `Flash Size = 8MB`（16MB 模组也选 8MB，分区只用前 8MB）与 `Partition Scheme = Custom`（`partitions.csv`：双 OTA 槽 + 2.625MB LittleFS，v5.9.0 固件约 1.68MB）
- [ ] 上传成功
- [ ] 串口监视器发 `PING` 能返回 `PONG`

> 详细步骤、报错处理和驱动判断见
> **[docs/usage.zh-CN.md 第 3.0 节](docs/usage.zh-CN.md#30-第一次使用装好-arduino-ide开发板包和串口驱动)**。

---

## 快速开始

### 1. 准备硬件

- 一块 **ESP32-S3** 开发板（必须支持原生 USB，如 ESP32-S3-DevKitC-1、YD-ESP32-S3）
- 10 个轻触按键
- 1 个三档开关（`ON-OFF-ON`）
- 1 个带按键的旋转编码器（EC11 或 KY-040）
- 2 个 LED + 220–330Ω 电阻
- 1 个 3.3V 无源蜂鸣器
- 1.8 寸 **ST7735S 128×160 SPI TFT 模块（8 脚：GND/VCC/SCL/SDA/RES/DC/CS/BLK）** + 8 根杜邦线（v4/v5；不接屏幕也能烧录使用，只是屏幕不显示）
- 一根 **USB 数据线**（不是纯充电线）

完整 BOM 和接线图见 **[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**。

### 2. 烧录固件（关键）

> 第一次使用先完成上一节 **环境准备**，否则会出现“找不到开发板”或“没有 COM 口”。

用 Arduino IDE 打开：

```text
firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
```

安装 **ESP32 by Espressif Systems** 开发板包（本工程使用 3.3.x 构建）和 **LovyanGFX** 库，
然后选择开发板 **ESP32S3 Dev Module**，并务必设置：

| 选项 | 必须选择 |
| --- | --- |
| **USB Mode** | **USB-OTG (TinyUSB)** |
| **USB CDC On Boot** | **Enabled** |
| **PSRAM** | **OPI PSRAM**（N16R8 / N8R8 等 8MB Octal PSRAM 模组；无 PSRAM 模组保持 Disabled） |
| **Flash Size** | **8MB**（16MB 模组也选 8MB，分区布局使用前 8MB） |
| **Partition Scheme** | **Custom**（命令行 `PartitionScheme=custom`；v5.9.0 必需，使用 `firmware/ESP32-S3-MacroPad/partitions.csv`：app0 / app1 各 2.625MB + LittleFS 2.625MB + coredump） |

> **这是最容易踩的坑。**
>
> 固件的 HID 基于 TinyUSB。如果 `USB Mode` 选成
> `Hardware CDC and JTAG`，会出现 **键盘/手柄能用，但设备管理器里没有 COM 口**，
> 配置工具就无法连接。
>
> 只有同时满足 `USB Mode = USB-OTG (TinyUSB)` 和
> `USB CDC On Boot = Enabled`，同一个 USB 口才会同时出现 HID 和 `COMx`。
>
> **PSRAM 选项**：v4 / v5 的屏幕离屏画布（160×128 RGB565，约 40KB）优先分配到 PSRAM；
> N16R8 / N8R8（8MB Octal PSRAM）请选 **OPI PSRAM**（对应的命令行 FQBN 选项是 `PSRAM=opi`），
> 选错通常表现为不断重启或屏幕不亮。没有 PSRAM 的模组保持 `Disabled` 也能运行
> （自动回退内部 RAM 或直接绘制到屏幕）。
>
> **分区选项（v5.9.0 必需）**：自定义分区表 `firmware/ESP32-S3-MacroPad/partitions.csv`（8MB Flash 布局：`app0` / `app1` 各 2.625MB 用于 OTA 双分区、`spiffs`（LittleFS）2.625MB 存放离线动画 / Profiles / 待办、`coredump` 64KB）；
> v5.9.0 固件编译后 **1,677,391 字节（约 64% 应用槽）**，全局变量 100,308 字节（30%）；16MB Flash 模组（N16R8）也选 8MB，剩余 8MB 暂未使用；4MB Flash 模组无法容纳双 OTA。
> 从命令行编译等价于：
> `arduino-cli compile -b "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=custom,FlashSize=8M" firmware/ESP32-S3-MacroPad`

#### 方式 A：直接烧录发布固件（v5.8.2 新增 / v5.9.0 支持多版本选择，免装 Arduino IDE / 免编译）

每次推送 `v*` 标签，GitHub Actions 会用相同选项自动编译并发布：

| 文件 | 用途 |
| --- | --- |
| `ESP32-S3-MacroPad-v5.10.9.bin` | 应用固件（`arduino-cli` 编译产物，需配合 bootloader / 分区表，或烧录到 `0x10000`） |
| `ESP32-S3-MacroPad-v5.10.9-merged.bin` | 合并全量镜像（含 bootloader / 分区表 / 应用，从 `0x0` 单文件烧录，推荐） |
| `SHA256SUMS.txt` | 文件校验和 |

- **网页一键烧录（推荐）**：Chrome / Edge 打开 <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html>，USB 连接设备后选择 `-merged.bin` 点“连接并烧录”即可（使用 Web Serial + esptool-js，纯浏览器本地完成，不上传任何数据）。原生 USB 板按提示让设备进入下载模式（或使用固件内 `BOOTLOADER` 命令）即可。
- **命令行烧录**：`esptool.py --chip esp32s3 write_flash 0x0 ESP32-S3-MacroPad-v5.10.9-merged.bin`（单文件全量镜像；不要烧 `-merged.bin` 到 `0x10000`）。v5.9.0 起使用自定义 8MB 分区表（双 OTA + LittleFS），烧录后可用配置工具“OTA 无线升级”卡片继续升级。
- 也可以直接下载 Actions 每次构建上传的 artifact（`firmware-v5.8.2`），或从 [Releases](https://github.com/LittleWhite-TT/ESP32-s3-link/releases) 下载。

#### 方式 B：Arduino IDE 编译烧录

上传前关闭配置工具页面、Arduino 串口监视器等占用串口的程序。
如果上传时找不到端口：按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**，再上传。

### 3. 连接配置工具

1. 确认设备管理器 → **端口 (COM 和 LPT)** 中出现 `USB 串行设备 (COMx)`。
2. 用 **Chrome 或 Edge** 打开在线配置工具：

   ```text
   https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
   ```

   也可以本地打开 `pc-tool/config-tool.html`。
3. 点击右上角 **“连接设备”**，选择带 USB 标识的 `COMx`（不要选 `COM1`）。
4. 连接成功后即可改键、配置宏、备份/恢复、恢复出厂。
5. 如果烧录的是旧固件（如 `v4.0.0`、`v3.0.0` 或 `v2.0-usb`），在标题下方 **“界面版本”** 切到对应版本即可使用旧界面；
   用 `v5.8.2` 界面连接旧固件时，页面顶部也会显示不匹配提示和“切换到对应界面”按钮。
6. “设备 / 备份”页的 **“屏幕显示”** 卡片可设置当前页面（0–7，第 6 页为仅手柄模式可用的「游戏模式」，第 7 / 8 页为音乐中心 / 时钟中心）、背光亮度（0–100）、8 秒自动轮播与**开机动画样式（v5.8.2，4 种风格，固定播放）**，
   并显示屏幕是否初始化成功、WiFi / NTP / 天气来源（含后台获取状态）/ 菜单状态、是否已收到电脑状态 / 天气 / 自定义动画 / 游戏遥测；设备状态区显示重启原因、启动次数、连续异常次数、安全模式与 USB 序列号（v5.8.2）。
7. 同一页的 **“WiFi 与在线数据”** 卡片（v5.0.0+）可扫描/填写 SSID 与密码、城市 / 经纬度、天气刷新间隔（5–120 分钟）、时区（默认 `CST-8`），
   应用后经 USB 写入设备 NVS（v5.8.2 起对支持的固件自动改用 `ssid_hex` / `pass_hex` / `city_hex` / `tz_hex` 十六进制字段，SSID / 密码可含 `;` `=` 与首尾空格）；还可“重新连接”“立即刷新天气”“清除 WiFi 配置”，并实时查看连接 / IP / 信号 / NTP / 天气来源 / 错误。
   连接 v4 及更早固件时，“屏幕显示”的新字段不显示、“WiFi 与在线数据”卡片自动隐藏。
   游戏模式页只在设备处于手柄模式时可应用（其他模式会提示并拒绝，固件也会返回 `ERR:game only in gamepad`）。

> 首次使用 WiFi：在配置工具填写 WiFi 名称与密码（或点“扫描附近 WiFi”选择）→ 点“保存并应用 WiFi”。
> 设备会立刻连接并保存到 NVS，之后每次上电自动重连，不需要重新配置。不填 WiFi 时设备照常作为离线键盘 / 手柄工作。
> 详细步骤见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 5 节。

> 在线版和本地版是同一个文件。如果浏览器提示不支持 Web Serial，
> 换 Chrome / Edge，或本地打开；也可以在 `pc-tool` 目录执行
> `python -m http.server 8000`，访问
> `http://localhost:8000/config-tool.html`。

### 4. 运行电脑端伴侣 `pc-agent.py`（可选）

屏幕的 **电脑状态 / GIF 动画** 仍由电脑上的 Python 脚本经 USB 串口推送；**天气**在 v5.0.0+ 中可由设备端 WiFi
直接在线获取，也可以继续用 `--city/--lat/--lon` 由电脑推送（`pc-agent.py` v5.2.0 带上风速、AQI 与 PM2.5）。
不运行它时，设备端 WiFi 天气（若已配置）、设备状态页、网络信息页、游戏仪表与内置动画照常工作。

> **v5.1.0 共享串口与开机自启**：`pc-agent.py --yield-port` 在每次推送后释放串口，配置工具可**随时连接**；
> 配置工具占用期间脚本自动等待，断开后自动恢复推送。`-yield-port` 不能与 `--gif`（持续推流）同时使用。
> 运行 `powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1` 可一键安装开机自启（复制到
> `%LOCALAPPDATA%\ESP32-S3-MacroPad\`，在启动文件夹生成隐藏窗口的 `MacroPadPC-Agent.vbs`，默认带 `--yield-port --log-file`）；
> 加 `-Exclusive` 为独占串口模式，加 `-Remove` 停止并移除自启；日志在 `%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log`。
> **v5.10.1 起**：安装后会生成「MacroPad 助手开关」快捷方式（开始菜单 / 桌面），打开即可随时**启动 / 暂停** pc-agent.py，并可勾选「开机自动启动」或打开日志；命令行用法 `python pc-tool/pc-agent-switch.pyw --status | --start | --pause | --toggle`。

**依赖（Python 3.9+）：**

```bash
pip install pyserial psutil           # 必需
pip install Pillow                    # 只有推 GIF/图片（--gif）需要
pip install winsdk                    # 音乐模式（Windows SMTC）需要；不装则其他功能照常
pip install soundcard numpy            # 音乐律动（WASAPI 系统音频回环 16 段频谱）需要；不装则频谱保持静止
```

> 音乐模式只读取 Windows SMTC 会话：**酷狗音乐**需 20.1+ 桌面版并在「设置 → 常规设置 → 播放」勾选「支持系统播放控件（如锁屏界面）」；未开启时音乐页会一直显示“等待电脑音乐数据”。

**常用命令：**

```bash
# 自动探测 ESP32 串口（优先原生 USB），只推电脑状态
python pc-tool/pc-agent.py

# 指定串口，并追加天气（城市名建议英文/拼音，走 Open-Meteo 免费接口，无需 API Key）
python pc-tool/pc-agent.py --port COM5 --city Beijing

# 用经纬度 + 屏幕顶栏地点名
python pc-tool/pc-agent.py --port COM5 --lat 39.90 --lon 116.40 --city-label Beijing

# 推电脑状态 + 循环播放 GIF / 图片（160x128、实时推流 1–8 fps，默认 8）
python pc-tool/pc-agent.py --port COM5 --gif cat.gif --fps 8

# 推一轮状态/天气并完整推一遍 GIF 后退出
python pc-tool/pc-agent.py --port COM5 --gif cat.gif --once

# 列出本机 USB 串口后退出
python pc-tool/pc-agent.py --list-ports

# 共享串口：推送后释放串口，配置工具可随时连接（不能与 --gif 同用）
python pc-tool/pc-agent.py --yield-port

# 共享串口 + 写日志文件（开机自启 / 隐藏运行的用法；默认同时启动 ETS2/CS2 游戏遥测桥）
python pc-tool/pc-agent.py --yield-port --log-file "%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log"

# 只推电脑状态、不启动游戏遥测桥 / 指定设备 IP / 修改 CS2 GSI 端口
python pc-tool/pc-agent.py --no-game-bridge
python pc-tool/pc-agent.py --game-udp-ip 192.168.1.247
python pc-tool/pc-agent.py --cs2-gsi-port 3052
```

- 也可以不填 `--port`，改用环境变量 `MACROPAD_PORT=COM5`。自动探测顺序：ESP32 原生 USB（VID `303A`）→ CH340 / CP210x → FTDI → 其他 USB 串口；会自动跳过 `COM1` 与蓝牙串口。
- **串口是独占的**：常规模式下运行 `pc-agent.py` 时请关闭配置工具网页和 Arduino 串口监视器；反之亦然。
  v5.1.0 新增 **`--yield-port`**：每次推送后关闭串口休眠到下次推送，配置工具可随时连接，配置工具断开后脚本自动恢复；推 GIF（`--gif`）时不能用该选项。
- **开机自启**：`powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1`（默认 `--yield-port`、`--log-file`、隐藏窗口；`-Remove` 卸载；`-Exclusive` 独占串口）。
- **随时启动 / 暂停（v5.10.1）**：运行 `pc-tool/pc-agent-switch.pyw`（或打开开始菜单 / 桌面的「MacroPad 助手开关」），点开关即可暂停 / 启动 pc-agent.py；勾选「开机自动启动」可开关登录自启。暂停后设备仍可作键盘 / 手柄使用，只是电脑状态、音乐、ETS2 / CS2 遥测、情景切换暂停更新（DiRT 由游戏直发设备，不受影响）。
- 设备固件必须是 **v4.0.0+**（`INFO?` 含 `protocol>=3` 与 `display` 能力位；v5.0.0 为 `protocol=4`，v5.1.0 / v5.2.0 为 `protocol=5`，v5.3.0 ~ v5.6.1 依次为 `6 ~ 10`，**v5.8.2 为 `protocol=11`**）；旧固件会明确提示需要升级并退出。
  ESP32-S3 原生 USB（TinyUSB CDC）需要主机置 DTR=1 才会发送串口回复，脚本已自动处理（UART 桥保持 DTR/RTS 为低避免复位）。
- `pc-agent.py` v5.3.0 的 `WEA` 追加可选 `wind` / `aqi` / `pm25` 字段（Open-Meteo 空气质量接口失败时仅这两项为 `-1`，不影响天气主体）；连接 v4.0.0 固件时会自动省略这三个字段（v4 对未知字段返回 `ERR:unknown field`）；`--version` 显示 `pc-agent.py 5.3.0`。
- **v5.3.0 后台游戏遥测桥**：默认随 `pc-agent.py` 一起启动（`--no-game-bridge` 关闭）。
  - 欧卡2：读取 `ets2-telemetry-server.dll` 的共享内存 `Local\Ets2TelemetryServer`（需游戏目录已装遥测插件），检测到 `eurotrucks2.exe` 后每 0.1s 通过 **UDP 20779** 发给设备；设备 IP 自动从串口 `WIFI?` 获取（或用 `--game-udp-ip` / 环境变量 `MACROPAD_IP`）。
  - CS2：监听 `http://127.0.0.1:3052` 接收 GSI，并自动写入所有 Steam 库中 `Counter-Strike Global Offensive/game/csgo/cfg/gamestate_integration_macropad.cfg`（重启 CS2 生效）；3Hz 转发到设备 UDP 20779。
  - 桥线程独立于串口会话，配置工具占用 COM 时仍可更新游戏页；遇到异常只记日志重试。
- `--once` 适合脚本；常驻运行时若 USB 断开，脚本会自动重连；`Ctrl+C` 会先发结束帧并让屏幕停留在最后一帧。
- 完整参数见 `python pc-tool/pc-agent.py --help` 和 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 5 节。

> 在线版和本地版是同一个文件。如果浏览器提示不支持 Web Serial，
> 换 Chrome / Edge，或本地打开；也可以在 `pc-tool` 目录执行
> `python -m http.server 8000`，访问
> `http://localhost:8000/config-tool.html`。

---

## 硬件接线

| 功能 | GPIO | 接线 |
| --- | --- | --- |
| 按键 K1–K10 | **4, 5, 6, 7, 15, 16, 17, 18, 12, 13** | 一端 GPIO，一端 GND |
| 模式：宏按键 | **8** | 开关打到 GND |
| 模式：手柄 | **9** | 开关打到 GND |
| LED：宏按键 | **10** | GPIO → 220–330Ω → LED → GND |
| LED：手柄 | **11** | GPIO → 220–330Ω → LED → GND |
| 蜂鸣器 | **21** | 无源蜂鸣器 → GND |
| 编码器 A / CLK | **2** | 编码器 A 脚 |
| 编码器 B / DT | **3** | 编码器 B 脚 |
| 编码器公共端 | — | GND |
| 编码器按键 | **14** | 按键一脚，另一脚 GND |
| TFT VCC | 3V3 | 模块 `VCC` 接 **3.3V**（不要接 5V） |
| TFT GND | GND | 模块 `GND` 接 GND |
| TFT SCL / SCK | **39** | SPI 时钟（`TFT_SCLK_PIN`） |
| TFT SDA / MOSI | **40** | SPI 数据（`TFT_MOSI_PIN`） |
| TFT CS | **41** | 片选（`TFT_CS_PIN`） |
| TFT DC / RS | **42** | 数据 / 命令（`TFT_DC_PIN`） |
| TFT RES / RST | **47** | 复位（`TFT_RST_PIN`） |
| TFT BLK / LED | **1** | 背光 PWM 调光（`TFT_BL_PIN`；直接接 3V3 时改为 `-1` 并取消该线） |

所有按键、开关、编码器按键都使用 **内部上拉，按下为低电平**，
不需要外接上拉电阻。

TFT 为 3.3V 逻辑与供电；不同批次模块如果出现画面颠倒、颜色反相、红蓝互换或边缘错位，
改固件开头 `TFT_ROTATION` / `TFT_INVERT_COLOR` / `TFT_RGB_ORDER` / `TFT_OFFSET_X` / `TFT_OFFSET_Y` 后重新编译即可（默认 `TFT_ROTATION=1` 为横屏 160×128）。

> **不要使用 GPIO19 / GPIO20**（原生 USB D− / D+），
> **不要使用 GPIO26–GPIO32**（Flash / PSRAM），
> **N16R8 / N8R8 等 8MB Octal PSRAM 模组也不要使用 GPIO33–GPIO37**（被 Octal PSRAM 占用）。
> 本工程 TFT 使用的 GPIO39–42、47、1 已避开上述引脚。
> GPIO3 是 strapping 引脚，本工程用于编码器 B 相，上电瞬间不要按住编码器。
>
> 详细说明、接线图、BOM、装配顺序和故障速查：
> **[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**

---

## 配置工具

`pc-tool/config-tool.html` 是一个**单文件网页**，不需要安装任何软件。

**在线打开：** <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
（Chrome / Edge）

> **版本切换（同一链接）**：在线工具只有一个固定链接，标题下方的 **“界面版本”** 下拉框用于选择与已烧录固件对应的界面：
> - `v5.8.2`：当前最新固件（5.x，异步天气 + 4 种开机动画风格 + 看门狗 / 重启诊断 + WiFi 十六进制凭据 + USB 身份 + 8 页屏幕 + 15 动态屏保 + 天气 / 音乐 / 时钟多界面），默认
> - `v4.0.0`：旧固件（4.x，带屏幕、无 WiFi）的界面，iframe 载入冻结的 `pc-tool/archive/v4.0.0/config-tool.html`
> - `v3.0.0`：旧固件（3.x，无屏幕）的界面，iframe 载入冻结的 `pc-tool/archive/v3.0.0/config-tool.html`
> - `v2.0-usb`：原始固件（2.x）的界面，iframe 载入冻结的 `pc-tool/archive/v2.0-usb/config-tool.html`
>
> 切换后地址栏会出现 `?ui=...`，刷新或收藏都仍然有效；切回 `v5.8.2` 会去掉该参数；连接设备后若固件版本与当前界面不匹配，页面顶部会给出切换提示。

> **系统兼容**：Windows 10/11、macOS、Linux 上用 **Chrome / Edge** 都可以配置；macOS 的 Safari 不支持 Web Serial。
> 固件是标准 USB HID，macOS 免驱识别键盘 / 手柄 / 媒体键；macOS 下 **Win 修饰键就是 Command ⌘**、**Alt 就是 Option ⌥**，
> 工具会自动换成 Mac 文案，并可在「自定义快捷键」里一键创建 ⌘C / ⌘V / ⌘X / ⌘A / ⌘Z / ⌘S。

| 页面 | 功能 |
| --- | --- |
| 宏按键 | 给 10 个按键分配宏 / 媒体键；配置编码器旋转与按下 |
| 键盘映射 | 点“学习”后直接按电脑键盘组合键，或手动选择修饰键 + 按键 |
| 自定义快捷键 | 新建最多 20 组“名称 + 组合键”，用可视化键盘或直接按真实组合键选择最后一个键，再分配给按键；动作列表显示为 `名称 (快捷键)` |
| 高级触发 | 为每个按键配置双击、长按动作 |
| 声音 | 开关蜂鸣器、测试提示音 |
| 设备 / 备份 | 按键布局总览（可切换预览模式）、设备状态（v5.8.2：重启原因 / 启动次数 / 连续异常 / 安全模式 / USB 身份）、**屏幕显示**（**8 页**含网络 / 手柄专属游戏模式 / 音乐 / 时钟，亮度 / 自动轮播 / **开机动画样式** / 屏幕、WiFi、NTP、菜单、游戏遥测状态）、**动画页 · 本地 GIF / 图片推流**（选本地 GIF/PNG/JPG/WebP → 浏览器解析 → 直接推到动画页，无需 pc-agent.py）、**WiFi 与在线数据**（SSID / 密码 / 扫描 / 城市 / 经纬度 / 刷新间隔 / 时区 / 立即刷新 / 清除，v5.8.2 十六进制凭据 + 异步天气，旧固件自动隐藏）、导出/导入 JSON、预设模板、恢复出厂 |

> **COM 口是独占的**：使用配置工具时，请关闭 Arduino 串口监视器、
> `pc-agent.py`、串口调试助手以及其他配置工具标签页。
>
> 更新 HTML 后如果界面没变，按 **`Ctrl + F5`** 强制刷新。

---

## 串口协议

配置工具通过 USB 串口发送**一行一条**文本命令，波特率 `115200`。

常用命令：

| 命令 | 作用 |
| --- | --- |
| `PING` | 返回 `PONG`，用于测试连接 |
| `INFO?` | 读取固件版本、构建日期、协议版本、能力位 `caps`、屏幕 / 样式列表等；v5.8.2 追加 USB 身份 `serial` / `manufacturer` / `product`、诊断 `resetReason` / `bootCount` / `crashStreak` / `safeMode`、开机动画 `bootAnim:true` / `bootStyle` / `bootStyleName` / `bootStyles[]` |
| `STATUS?` | 读取当前模式、运行时间、堆内存、按键状态 / 计数、`pin8` / `pin9` 等；v5.8.2 追加 `resetReason` / `bootCount` / `crashStreak` / `safeMode` |
| `BTN?` | 读取 10 个按键的按下状态与计数 |
| `MACRO?` / `MACRO macro` | 读取 / 切换模式 |
| `MAPS?` | 读取 10 个键盘映射 |
| `GMAPS?` | 读取 10 个按键的手柄按钮映射 |
| `CUSTOMS?` | 读取自定义快捷键 |
| `ADV?` | 读取双击/长按配置 |
| `SOUND?` / `SOUND 1` / `SOUND 0` | 读取 / 开关蜂鸣器 |
| `LOCK?` / `LOCK 1` / `LOCK 0` | 读取 / 锁定 / 解锁 HID 输出（锁定期间不往电脑发任何按键；v5.6.2 起配置工具长连接断开（DTR 掉线且保持 ≥4s）会自动解锁，短 DTR 脉冲不会误清锁定） |
| `SAVE ...` | 保存宏按键 / 编码器配置 |
| `SETMAP ...` / `CLEARMAP ...` | 设置 / 清除键盘映射（支持 `action=` 直接绑内置动作或自定义快捷键） |
| `SETGMAP idx=..;btn=..` / `RESETGMAP` | 设置 / 重置手柄按键映射（`btn=-1` 表示不发送） |
| `CUSTOMSAVE ...` / `CUSTOMDEL ...` | 新建 / 删除自定义快捷键 |
| `ADVSAVE ...` | 保存双击/长按 |
| `DISP?` | 读取屏幕状态（是否初始化、当前页 0–7 / 页名 `status\|pc\|weather\|anim\|net\|game\|music\|clock`、自动轮播、亮度、画布/PSRAM、电脑/天气/动画/游戏/音乐遥测、收帧数、WiFi / 在线天气 / 菜单状态、时区与本地时间；v5.3 追加 `gameSel/gameName/gameDirt/gameEts2/gameCs2`、`animPreset/animName`；v5.4 追加 `music/musicBridge/musicTitle` 与时钟样式 / 计时字段 `clockStyle/clockStyleName/clockBeep/swRunning/swMs/cdRunning/cdRemainSec/cdSetMin`；v5.5 追加 `musicStyle/musicStyleName/clockTool`）。`pages` 为 8 |
| `PC?` / `WEA?` | 读取最近一次电脑状态（`valid/cpu/mem/gpu/cpuTemp/gpuTemp/up/down/clock/age`）/ 天气数据（`valid/city/desc/temp/tmin/tmax/hum/wind/aqi/pm25/code/source/style/styleName/age`） |
| `WIFI?` | 读取 WiFi / 在线天气 / NTP / 系统开关状态（永不回传密码）（v5.0.0+）；v5.8.2 追加 `bootAnim:true` / `bootStyle` / `bootStyleName` / `wxFetching`（后台天气任务是否正在获取） |
| `BOOT?` / `BOOT style=0..3\|next\|prev` | v5.8.2：读取 / 设置开机动画风格（0 经典霓虹 / 1 极简脉冲 / 2 终端启动 / 3 像素方块，写入 NVS `bootStyle`，下次启动生效；开机动画固定播放，不可关闭） |
| `DISP page=0..7\|status\|pc\|weather\|anim\|net\|game\|music\|clock\|next\|prev;auto=0\|1;bright=0..100[;game=dirt\|ets2\|cs2\|next\|0..2]` | 设置屏幕当前页（0–7）、8 秒自动轮播、背光亮度（写入 NVS）；`game` / `5` 仅手柄模式可用（其他模式返回 `ERR:game only in gamepad`），`next`/`prev` 自动跳过不可用页；`game=` 选择游戏中心当前游戏（NVS `gameSel`）；切到非时钟页会关闭秒表 / 倒计时全屏界面 |
| `CLOCK style=0..3\|next\|prev;beep=0\|1;sw=start\|pause\|reset;cd=start\|pause\|reset;min=1..180;tool=stopwatch\|countdown\|exit` / `CLOCK?` | v5.5：设置表盘样式 / 计时蜂鸣 / 秒表 / 倒计时 / 倒计时分钟（写入 NVS）；`tool=` 直接进入秒表 / 倒计时全屏动画界面或退出到时钟表盘；`CLOCK?` 返回样式、计时状态、当前工具、农历与节假日 |
| `MUSIC style=0..2\|next\|prev` / `MUSIC?` | 切换音乐播放器样式（0 流光唱片 / 1 沉浸歌词 / 2 霓虹电台，写入 NVS `musicStyle`）；`MUSIC?` 返回样式、当前歌曲 / 歌词 / 进度，v5.6 追加 `level` / `beat` / `audioActive` / `spectrum[16]` |
| `BOOTLOADER` | v5.6：设备回 `OK` 后重启进 ROM 下载模式（原生 USB 切换为下载串口，供免按键烧录脚本使用） |
| `PERF?` / `PERF reset` | v5.6.1：性能诊断——`PERF?` 返回 `JSON:{"frames","frameAvgUs","frameMaxUs","pushes","pushAvgUs","pushMaxUs","loopMaxUs","heap","minHeap","psramSize","psramFree","canvasPsram","hidGuards","uptime"}`（帧 / 推屏耗时、堆内存、画布是否在 PSRAM、v5.6.2 追加 `hidGuards` 空闲 HID 释放守护次数、运行秒数）；`PERF reset` 清零统计并回 `OK` |
| `PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..` | 写入电脑状态（由 `pc-agent.py` 发送） |
| `WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..]` | 写入天气（由 `pc-agent.py` 发送，`source="pc"`） |
| `WIFI on=0\|1;ssid=..[;pass=..];city=..;lat=..;lon=..;wx=0\|1;wxinterval=5..120;tz=..;refresh=1` | 保存并应用 WiFi / 在线天气 / 时区配置（写入 NVS；`pass` 语义见下）。v5.8.2 起支持十六进制字段 `ssid_hex` / `pass_hex` / `city_hex` / `tz_hex`（偶数长度十六进制字符串，逐字节原样写入，可含 `;` `=` 与首尾空格，不支持 NUL；旧明文字段继续兼容），推荐配置工具 / v5.8.2+ 固件使用 |
| `WIFI scan` / `WIFI connect` / `WIFI refresh` / `WIFI reset` | 扫描附近网络（最多 24 个）/ 强制重连已保存网络 / 立即刷新在线天气 / 清除已保存 SSID 与密码 |
| `ANIM preset=0..5\|next\|prev` | v5.5：选择动态屏保预设（0 代码雨 / 1 磁盘编译 / 2 霓虹示波 / 3 黑洞视界 / 4 霓虹弹球 / 5 智能之眼，写入 NVS `animPreset`）并清除自定义帧立即显示 |
| `ANIMSTREAM` / `ANIMCLEAR` | 进入二进制推帧模式 / 清除自定义动画帧并回到所选内置动画 |
| `FACTORY` | 恢复出厂并重启（会清空全部配置，包括 WiFi / 在线天气 / 屏幕 / 系统开关） |

返回约定：

- 成功：`OK`
- 失败：`ERR:原因`
- 数据：`JSON:{...}`（单行）
- 事件：`SOUND:...`、`BTN_ACTION ...`、`BRIGHTNESS:n`、`WHEEL:n`、`DISP:PAGE=n`（v5.0.0：在系统菜单里确认切换页面时主动上报；v5.1.0：编码器**双击**切页时也会上报，手柄模式下 `n` 可为 0–5，其他模式 0–4）

> 从 **v3.0.0** 起，`INFO?` 会返回 `caps` 能力位，配置工具据此决定显示哪些功能，新旧固件搭配不会互相报错。
>
> 从 **v4.0.0** 起，`INFO?` 的 `protocol` 为 `3`，新增 `display` 字段（`{"driver":"ST7735S","width":160,"height":128,"pages":4}`）。
>
> 从 **v5.0.0** 起，`INFO?` 的 `protocol` 升为 **`4`**，新增 `"wifi":true`，`display.pages` 改为 **`5`**，
> `caps` 追加 `wifi` / `ntp` / `aqi` / `screen-menu` / `utf8`。
>
> 从 **v5.1.0** 起，`INFO?` 的 `protocol` 升为 **`5`**，`display.pages` 改为 **`6`**，`caps` 追加 `game-mode` / `enc-dblclick`；
> `DISP?` 的 `pages` 为 `6` 并新增 `game`（当前是否收到 DiRT Rally 2.0 游戏遥测）；`DISP:PAGE` / `DISP page=` 支持 `game`（仅手柄模式）。
>
> 从 **v5.2.0** 起 `protocol` 保持 `5`；`STATUS?` 追加 `pin8` / `pin9`（模式开关两脚原始电平，`0` = 拉低激活 / `1` = 释放，用于诊断模式切换问题）。
>
> 从 **v5.3.0** 起 `INFO?` 的 `protocol` 升为 **`6`**，`caps` 追加 `game-hub` / `game-ets2` / `game-cs2` / `anim-presets`，新增 `games[]` 与 `animPresets[]`；
> `DISP?` 追加 `gameSel/gameName/gameDirt/gameEts2/gameCs2/animPreset/animName`；新增 `ANIM preset=...` 与 `DISP ...;game=...`；游戏页内双击编码器切换游戏并上报 `GAME:SEL=n`，长按退出回到最近普通页。
>
> 从 **v5.4.0 ~ v5.8.1** 起 `protocol` 依次为 `7` / `8` / `8` / `8` / `9` / `10` / `10`：依次加入音乐页与时钟页（`MUSIC?` / `CLOCK?`、`pages=8`）、8 页与动态屏保预设（`anim-presets`）、音乐频谱（`MUSIC?` 的 `level/beat/audioActive/spectrum[16]`）、`BOOTLOADER`、`PERF?`（`perf-stats`）、倒计时样式 / 报警音效 / 日历样式（`countdownStyles[]` / `alarmSounds[]` / `clockInfoStyles[]`）。
>
> 从 **v5.8.2** 起 `INFO?` 的 `protocol` 升为 **`11`**，`caps` 追加 `boot-styles` / `wifi-hex` / `usb-identity` / `reset-diag` / `async-weather`；
> `INFO?` 与 `STATUS?` 追加 `resetReason / bootCount / crashStreak / safeMode`，`INFO?` 另加 `serial / manufacturer / product / bootAnim:true / bootStyle / bootStyleName / bootStyles[]`；
> `WIFI?` 追加 `bootStyle / bootStyleName / wxFetching`；新增 `BOOT?` 与 `BOOT style=...`；`WIFI` 新增 `ssid_hex / pass_hex / city_hex / tz_hex` 十六进制字段（旧字段继续兼容）。
>
> **WiFi 密码语义**：`WIFI` 命令里只要出现 `pass` 键（即使为空 `pass=`）就更新密码，空密码 = 开放网络；
> 省略 `pass` 键则保留设备上已保存的密码。配置工具会在“已保存过其他网络且 SSID 改变、未填密码、也未勾选清除密码”时拒绝提交，避免误把空密码发给新网络。
> `WIFI?` 永远不会回传密码字段。
>
> **二进制推帧协议**：发 `ANIMSTREAM` 收到 `OK` 后进入二进制模式，每帧为
> `[0xA5 0x5A 0x01]` + `160×128×2 = 40960` 字节 RGB565 大端像素（逐行，无填充）；
> 发 `[0xA5 0x5A 0x00]` 结束推流并回到文本协议（固件回 `OK`，屏幕保持最后一帧）。
> 推流期间若超过 3 秒没有收到任何字节，固件退出推流模式并报 `ERR:anim timeout`。
> 推流期间只接收二进制帧，文本命令需在发送结束标记并收到 `OK` 后再发。

完整协议见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 8 节。

---

## 常见问题

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 开发板菜单里没有 `ESP32S3 Dev Module` | ESP32 开发板包没装 / URL 填错 | 按“环境准备”第 2 步安装 **ESP32 by Espressif Systems** |
| 端口菜单是灰的 / 只有 `COM1` | USB 转串口驱动没装、线不对、USB 口不对 | 按“环境准备”第 3 步装 CH340 / CP210x 驱动，换数据线 |
| 设备管理器有黄色感叹号 / “未知设备” | 缺少 USB 转串口驱动 | 装对应驱动后拔插 USB |
| 上传报 `Failed to connect` / `No serial data received` | 板子没进下载模式 | 按住 BOOT → 点 RESET → 松开 BOOT，再上传；速度降到 115200 |
| 上传报 `Access denied` / 端口被占用 | 串口监视器或配置工具正占用 COM | 关闭占用程序后重试 |
| 只有 HID 键盘/手柄，没有 `COMx` | `USB Mode` 选成了 `Hardware CDC and JTAG` | 改成 `USB-OTG (TinyUSB)`，`USB CDC On Boot = Enabled`，重新烧录 |
| 有 `COMx`，但提示“设备无响应” | 选错 COM 口 / 固件没跑起来 | 串口监视器发 `PING`，应返回 `PONG` |
| 提示“串口被占用” | 串口监视器 / 辅助程序 / 多个标签页 | 关闭占用程序，断开重连，必要时 F5 |
| 提示“选中的是电脑自带串口（COM1）” | ESP32 的 USB 串口还没出现 | 先解决“没有 COMx” |
| 上传时找不到端口 | 没进下载模式 | BOOT + RESET 后重试 |
| 页面还是旧功能 | 浏览器缓存 | `Ctrl + F5` |
| 某个按键乱跳 / 一直触发 | 按键接错或 GND 不良 | 万用表检查通断，确认接 GPIO 与 GND |
| 编码器方向相反 | A/B 接反 | 对调 GPIO2 / GPIO3 两根线 |
| 编译报 `LovyanGFX.hpp: No such file or directory` | 没装 LovyanGFX 库 | 按“环境准备 2.1”在库管理器安装 **LovyanGFX by lovyan03** |
| 编译报 `Sketch too big` / 固件占 105% | 分区选成了默认 1.25MB 分区（v5.3 固件约 1.39MB） | `Tools → Partition Scheme` 选 **Huge APP (3MB No OTA/1MB SPIFFS)**（`PartitionScheme=huge_app`）后重新编译 |
| 动画页怎么播放自己的 GIF / 图片？ | 之前需要运行 `pc-agent.py --gif` | v5.2.0 起直接在配置工具的“动画页 · 本地 GIF / 图片推流”卡片选择本地文件 → “开始推流到动画页”（浏览器内解析，无需 pc-agent.py）；或继续用 `python pc-tool/pc-agent.py --gif 文件.gif` |
| 动画 / 游戏页面还是感觉卡 | SPI 时钟 / 帧率 / 推流标签页被切到后台 | v5.2.0 已把 TFT 写时钟提高到 40MHz、动画与游戏页 30fps；若花屏可把 `TFT_SPI_WRITE_HZ` 改回 27000000；在线工具推 GIF 时保持标签页在前台；手柄模式停在游戏页时会跳过在线天气刷新 |
| 从键盘映射拨到手柄模式，屏幕 / LED 仍显示键盘映射 | 模式开关或接线问题（GPIO9 没被拉低），或旧固件误判 | 发 `STATUS?` 看 `pin8` / `pin9`：手柄档位应 `pin8=1,pin9=0`；若 `pin9` 恒为 `1`，检查开关公共端是否接 GND、GPIO9 是否接对、开关触点是否损坏；v5.2.0 已加 3 次多数采样加固 |
| 动态屏保有哪些 / 怎么切换 | v5.5.0 提供 6 个屏保 | 0 代码雨 01、1 磁盘编译 02、2 霓虹示波 03、3 黑洞视界 04、4 霓虹弹球 05、5 智能之眼 06；在动态屏保页**长按编码器**打开选择器，或配置工具 / `ANIM preset=0..5`；选择内置屏保会清除自定义帧并立即播放 |
| 自定义图片 / GIF 颜色错乱、像花屏 | v5.2 固件推帧字节序写反（把大端 RGB565 又 swap 了一次） | 升级到 **v5.3.0** 固件即可（`displayPushAnimFrame` 改为 `setSwapBytes(false)` 原样推送）；在线工具记得 `Ctrl+F5` 刷新到 v5.3.0 |
| 选了大图片 / GIF 解析失败 | v5.4 新增防卡死限制 | 静态图片 ≤ 1MB、≤ 1000×1000 像素面积；GIF ≤ 4MB、≤ 1000×1000、**≤ 10 帧**（超出仅取前 10 帧并提示）；缩小尺寸或压缩后再选，错误提示会显示具体原因 |
| 单张图片为什么只显示一次 | 静态图片按单帧直接显示 | v5.3 单张静态图只发 1 帧并保持显示（按钮为“显示图片到动画页”），不再循环推流；GIF 才按帧率循环 |
| 游戏页怎么换游戏 / 怎么退出 | v5.3 游戏中心手势 | 手柄模式下进入游戏页：**双击编码器**在 DiRT → 欧卡2 → CS2 之间切换；**长按编码器**退出游戏页并回到最近普通页（不打开系统菜单）；普通页长按仍是系统菜单 |
| 欧卡2 游戏页一直“等待欧卡2数据…” | 未收到 UDP 20779 遥测 | 确认设备 WiFi 已连接（NET 页有 IP）；电脑运行最新 `pc-agent.py`（默认开启游戏遥测桥，日志出现“ETS2 遥测已连接”和“游戏遥测目标设备 IP: …”）；确认 ETS2 目录 `bin\win_x64\plugins` 有遥测插件（`ets2-telemetry-server.dll` / `SHETS2Telemetry_x64.dll`）；进入驾驶后才有数据；必要时 `--game-udp-ip 设备IP` |
| CS2 游戏页一直“等待 CS2 数据…” | 未收到 GSI 或 pc-agent 桥未运行 | 运行最新 `pc-agent.py`（日志有“CS2 GSI 监听: http://127.0.0.1:3052”和写入 cfg 的路径）；重启 CS2 使 `gamestate_integration_macropad.cfg` 生效；确认 CS2 目录 `game/csgo/cfg/` 中有该文件；进入对局后才显示面板；若端口被占用用 `--cs2-gsi-port` 换端口（会同步写入 cfg） |
| 屏幕不亮 / 白屏 / 花屏 / 一直重启 | TFT 接线、供电或 PSRAM 选项不对 | 确认 VCC 接 **3.3V**、GND 共地、SCL=39 / SDA=40 / CS=41 / DC=42 / RES=47 / BLK=1；`PSRAM = OPI PSRAM` |
| 屏幕颜色反相 / 红蓝互换 / 画面颠倒或偏移 | 不同批次 ST7735S 模块的初始化差异 | 改固件开头 `TFT_INVERT_COLOR` / `TFT_RGB_ORDER` / `TFT_ROTATION` / `TFT_OFFSET_X` / `TFT_OFFSET_Y`，重新烧录 |
| 长按编码器没打开系统菜单 | 按住时间不足 0.65 秒 / 编码器按键没接 | 持续按住 ≥ 0.65 秒；检查按键接 GPIO14 与 GND；菜单里短按确认、长按返回 |
| 双击编码器没切页 / 短按动作慢半拍 | 两次短按间隔超过 0.32 秒，或单按动作在等双击判定 | 两次短按间隔在 0.32 秒内；单按配置动作会延后约 0.32 秒执行（双击切页、长按菜单优先） |
| 游戏模式页看不到 / 无法切换 | 当前模式不是手柄（GAMEPAD） | 把模式开关拨到手柄档位（GPIO9 接 GND）；进入手柄模式时自动显示游戏模式页，其他模式不会出现且 `DISP page=game` 返回 `ERR:game only in gamepad` |
| 游戏模式一直“等待游戏启动…” / 没有仪表 | 没收到 DiRT Rally 2.0 UDP 遥测（端口 20778），常见原因是 **SimHub UDP 转发的目标 IP 还是设备旧 IP**（DHCP 变了） | 确认设备 WiFi 已连接（NET 页或 `WIFI?` 的 `ip` 是当前 IP）。**不用 SimHub**：关闭游戏后把 `Documents\My Games\DiRT Rally 2.0\hardwaresettings\hardware_settings_config.xml` 的 `<udp ...>` 改为 `ip="设备当前IP" port="20778"`（`extradata="3"`），从 Steam 直接启动游戏即可；**用 SimHub**：在 DiRT Rally 2.0 设置里启用 **UDP Forward**，目标 IP 填**设备当前 IP**、端口 `20778`（游戏保持 `127.0.0.1:20777`），看日志 `Setting UDP forwarding port to <IP>:20778`。建议路由器给设备 MAC 绑定固定 IP；收到包后 `DISP?` 的 `game` 为 `true` |
| 配置工具总连不上 / 串口被 pc-agent 占用 | pc-agent 常规模式独占串口 | 使用 `pc-agent.py --yield-port`（每次推送后释放串口），或运行 `install-autostart.ps1` 安装默认共享串口的开机自启；用配置工具前不要用 `--gif` 独占推流 |
| pc-agent 开机没有自动运行 | 未安装自启 / 依赖缺失 / 日志有报错 | 运行 `powershell -ExecutionPolicy Bypass -File pc-tool\install-autostart.ps1`，查看 `%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log`；`-Remove` 可卸载 |
| 屏幕不显示 WiFi / 天气 / 时间 | 还没在配置工具填写 WiFi，或连接失败 | “设备 / 备份”页“WiFi 与在线数据”卡片填 SSID / 密码并“保存并应用 WiFi”；看 `WIFI?` 状态与 `err` 字段 |
| WiFi 保存后连接失败 | SSID / 密码错误、路由器为 5GHz-only、信号弱 | 重新扫描选择网络并核对密码；“WiFi 与在线数据”卡片显示状态/失败次数/错误；25 秒超时后每 15 秒自动重试 |
| 在线天气 / AQI 不更新 | WiFi 未连上、在线天气开关关闭、正在推 GIF 或处于安全模式 | 确认 WiFi 已连接（`WIFI?` 的 `state=connected`）且菜单“在线天气”为开；v5.8.2 天气请求在独立后台任务执行，失败约 30 秒自动重试；推动画流或停留在游戏页时暂缓发起新请求；`safeMode=true` 时先在菜单 / 配置工具打开 WiFi |
| 每次开机动画都不一样 / 想换风格或跳过 | v5.8.2 起开机动画固定播放（不可关闭），共 4 种风格 | 系统菜单「开机动画」循环切换、配置工具「开机动画样式」下拉、或 `BOOT style=0..3`（`0` 经典霓虹约 5s / `1` 极简脉冲约 3.2s / `2` 终端启动约 3.6s / `3` 像素方块约 3.2s），写入 NVS `bootStyle`，下次启动生效 |
| 设备反复重启 / 进入安全模式 | 连续 3 次异常重启（panic / 看门狗 / 掉电等）后固件会自动进入安全模式 | `STATUS?` 或配置工具查看 `resetReason` / `crashStreak`；安全模式跳过 WiFi 以保持 HID 可用，在菜单打开 WiFi、`WIFI connect` 或配置工具保存 WiFi 即可解除；稳定运行 60 秒后 `crashStreak` 自动清零。持续出现请检查供电与接线（见 `resetReason`） |
| 电脑状态 / 动画页不更新 | 没运行 `pc-agent.py`，或串口被其他程序占用 | 关闭配置工具/串口监视器后运行 `python pc-tool/pc-agent.py`（天气加 `--city`，GIF 加 `--gif`） |
| 天气页显示“电脑推送”而不是“WiFi 在线” | 最后一条 `WEA` 来自 `pc-agent.py`（覆盖了在线天气） | 让设备端再刷新一次在线天气（菜单“立即刷新天气”/ `WIFI refresh`），或停掉带 `--city` 的 `pc-agent.py` |
| `pc-agent.py` 提示固件过旧并退出 | 设备固件不是 v4.0.0+ | 烧录 v4.0.0+ 固件（当前 v5.10.9）；`INFO?` 需包含 `protocol>=3` 与 `display` |
| `pc-agent.py` 报串口占用 / `PermissionError` | 配置工具网页或 Arduino 串口监视器仍在占用 COM | 关闭占用程序后重试；也可用 `--port COMx` 指定串口；想同时用配置工具请改用 `--yield-port` |
| 浏览器视频切到音乐播放时电脑卡顿，或关闭浏览器后设备一直“等待电脑数据” / 切歌不及时 | v5.10.6 及更早的 `pc-agent.py` 每次轮询（15Hz）都重新申请 SMTC 会话管理器（单次 0.2~2.5 秒，无媒体 / 切换媒体时 2.5 秒超时），发送线程被占满、超时线程堆积，切歌时还在发送线程里全量扫描酷狗约 200MB 内存 | 升级到 **v5.10.7** 的 `pc-agent.py`（会话管理器只申请一次并缓存、SMTC 查询放独立线程约 3Hz、多会话优先选正在播放、酷狗扫描移入工作线程并限预算与退避、WASAPI 回环去抖 + 重开限频）；日志不再刷 `TimeoutError`，关闭浏览器 / 开始播放后约 1 秒内切换 |
| 板载 RGB 灯一直亮白色 / 不灭，或灯效不生效 | v5.10.5 及更早固件没有 RGB 代码，副屏背光在共用引脚 GPIO48 上用 12kHz PWM 调光，会被 WS2812 当成连续的“1”位锁存为全白 | 升级到 **v5.10.6** 固件（`RGB?` 返回 `pin:48,share:"bl"`）。板子 RGB 实际接在 GPIO38（v1.1 板）时把固件头部 `RGB_LED_PIN` 改为 `38` 重新编译；不想用灯可设为 `-1` 或 `RGB_LED_ENABLE 0`。`RGB?` 查询；`RGB mode=...;color=...#RRGGBB;bright=0..100;music=0\|1` 设置 |
| 音乐页歌名 / 歌词 / 进度正常，但频谱全为 0、律动不动 | 电脑休眠恢复或切换默认播放设备后 WASAPI 回环流持续输出全 0（v5.10.4 及更早的 pc-agent 不会自动重连） | 升级到 **v5.10.5** 的 `pc-agent.py`（自动自愈，日志出现「音频频谱回环重新连接」；也可先手动重启 pc-agent 验证）；确认已 `pip install soundcard numpy` 且 `MUSIC?` 的 `audioActive:true`；仍为 0 时播放音乐后等 3–5 秒或检查 Windows 默认播放设备 |

更多排障见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 10 节和
**[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)** 第 13 节。

---

## 文档

- **在线配置工具**：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
- **在线烧录工具**：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html>（v5.8.2，Chrome / Edge，选择 Release 的 `-merged.bin` 一键烧录）
- **固件下载**：<https://github.com/LittleWhite-TT/ESP32-s3-link/releases/latest>（`.bin` / `-merged.bin` / `SHA256SUMS.txt`）
- **[使用说明 docs/usage.zh-CN.md](docs/usage.zh-CN.md)**：Arduino IDE 环境准备、烧录、连接、配置、屏幕 / WiFi / 菜单 / 游戏模式 / 开机自启与 `pc-agent.py`、串口协议、完整 FAQ。
- **[硬件接线 docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**：引脚表、按键/模式开关/编码器/LED/蜂鸣器/TFT 屏幕接法、BOM、装配顺序、GPIO 注意事项。
- **[更新日志 CHANGELOG.md](CHANGELOG.md)** 与 **[版本策略 docs/VERSIONS.md](docs/VERSIONS.md)**：每个大版本的变化、归档位置与回滚方法。

---

## 开发说明

- 固件基于 Arduino-ESP32 3.x（3.3.11 验证），使用 `Preferences`（NVS）保存配置；全部设置共用 `"macropad"` 命名空间：
  - v4 屏幕键：`dispPage`（0–4，**游戏页不写入 NVS**：进入手柄模式时自动显示、离开后回到上次普通页）/ `dispAuto` / `dispBright`；
  - v5 网络与系统键：`wifiOn` / `wifiSsid` / `wifiPass` / `wxOn` / `wxCity` / `wxLat` / `wxLon` / `wxInterval`（5–120，默认 15）/ `tz`（默认 `CST-8`）/ `ledOn` / `bootStyle`（0–3，v5.8.2；旧 `bootAnim` 已移除，开机动画固定播放）/ `wxStyle` / `musicStyle` / `gameSel` / `animPreset` / `clockStyle` / `clockBeep` / `cdSec` / `cdStyle` / `cdAlarm` / `cdAlarmOn` / `clockInfo` / `bootCount` / `crashStreak`。
  - `CONFIG_VERSION` 保持 5，NVS 仅追加键；`FACTORY` 执行 `prefs.clear()` 清除全部键并重启。
- **编译要求**：ESP32-S3 3.3.x 开发板包（CI 固定 `esp32:esp32@3.3.11`）、LovyanGFX（CI 固定 `1.2.28`）、`USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=huge_app`；
  `huge_app` 为 3MB 程序分区，v5.8.2 固件编译大小与占比以 Actions 构建日志 / Release 说明为准。
- **GitHub Actions / 发布（v5.8.2）**：`.github/workflows/build.yml` 在 push / PR 上用 arduino-cli 编译固件并上传 artifact；推送 `v*` 标签时用 esptool 合并 bootloader + 分区表 + 应用为 `-merged.bin`，生成 `SHA256SUMS.txt` 并创建 GitHub Release，同时把产物与版本清单镜像到 `firmware-dist` 分支的 `firmware/<tag>/`（`raw.githubusercontent.com` 带 CORS 头；每个版本目录含 `manifest.json`，根目录 `versions.json` 汇总所有版本、`latest.json` 指向最新版）并提交到 `main` 的 `pc-tool/firmware/`（Pages 同源镜像，由 tag 工作流用 `GITHUB_TOKEN` 自动提交）；`docs/` 与 `pc-tool/` 通过 GitHub Pages 发布（http://littlewhite-tt.github.io/ESP32-s3-link/），`pc-tool/flasher.html` 优先读取同源 `firmware/versions.json` 并在页面下拉框中列出全部已发布版本供选择（默认最新；失败依次回退 Pages 绝对地址、`firmware-dist` 分支、旧 `latest.json`，最后才请求 `api.github.com`；下载支持多镜像回退并自动校验 SHA-256）。
- HID 使用 TinyUSB：`USBHIDKeyboard`、`USBHIDConsumerControl`、`USBHIDGamepad`，鼠标滚轮使用同库的 `USBHIDMouse`。
- 配置协议与旧 WiFi 版保持一致，仅把传输层从 HTTP 换成 USB 串口；v5.0.0 的 `INFO?` 返回 `protocol: 4`、`wifi: true`、`display.pages: 5`；v5.1.0 升为 `protocol: 5`、`display.pages: 6`，`caps` 追加 `game-mode` / `enc-dblclick`，`DISP?` 新增 `game` 字段；v5.2.0 保持 `protocol: 5`，`STATUS?` 追加 `pin8` / `pin9` 模式开关原始电平。
- **v5.2 UI / 动画 / 在线 GIF / 模式诊断**：全屏页面改为深蓝渐变 + 圆角卡片 + 图标顶栏（`drawBackdrop` / `drawCard` / `drawCardGlow` / `drawBar` / `drawHeader`）；TFT 写时钟宏 `TFT_SPI_WRITE_HZ` 默认 40MHz；内置动画 `drawBuiltinAnim()` 为 30fps “黑客代码雨 01”；配置工具新增 `gifCard`，用浏览器 WebCodecs `ImageDecoder` 解析本地 GIF（v5.4 起最多 10 帧）→ RGB565 大端 → 现有 `ANIMSTREAM` 协议推送；`readModeFromPins()` 3 次多数采样，`STATUS?` 的 `pin8`/`pin9` 便于排查模式开关接线（正常手柄档 `pin8=1,pin9=0`）。
- **WiFi / NTP / 在线数据**：非阻塞 WiFi 状态机（`wifiTick`：连接超时 25 秒、失败 15 秒后重试、掉线 2 秒后重连）；连上后 `configTzTime` 用 `ntp.aliyun.com` / `ntp.tencent.com` / `pool.ntp.org` 校时。
  v5.8.2 起 Open-Meteo 请求（明文 HTTP：`api.open-meteo.com` 天气 + `air-quality-api.open-meteo.com` 欧洲 AQI / PM2.5 + `geocoding-api.open-meteo.com` 城市解析，无需 TLS / API Key）全部在独立 FreeRTOS 任务 `weatherTask`（核心 0，9KB 栈）中执行，结果经互斥锁回传给 `weatherTick()` 按配置代次应用；主循环不再被 HTTP / DNS / JSON 阻塞（`async-weather` 能力位）。失败 30 秒后重试，动画推流或停留游戏页时暂不发起新请求。固件不启动任何 HTTP 服务器。
- **看门狗与重启诊断（v5.8.2）**：`resetDiagInit()` 在启动早期用 `esp_reset_reason()` 得出 `resetReason`，从 NVS 读取 `bootCount` 并在异常复位（panic / int_wdt / task_wdt / wdt / brownout）时递增 `crashStreak`；`crashStreak >= 3` 进入安全模式（`safeModeBoot`：跳过 WiFi 自动连接，直到用户手动开启），`watchdogInit()` 在开机动画后初始化 15 秒 TWDT（panic 复位），`loop()` 每轮 `watchdogFeed()` 喂狗；稳定运行 60 秒清零 `crashStreak`。`cmdStatus` / `cmdInfo` 与串口启动横幅输出这些字段。
- **开机动画（v5.8.2）**：`bootAnimation()` 固定播放（不可跳过 / 关闭），按 NVS `bootStyle` 分发到 4 种渲染器：`bootDrawMinimal`（1 极简脉冲 3200ms）、`bootDrawTerminal`（2 终端启动 3600ms）、`bootDrawPixel`（3 像素方块 3200ms）与默认 0 经典霓虹（5000ms）；每种风格有独立蜂鸣器旋律（`BOOT_BEEPS_*`）和 LED 节奏（`bootLedPattern`）。`BOOT?` / `BOOT style=0..3|next|prev` 读写 `bootStyle`，屏上菜单「开机动画」循环切换。
- **USB 设备身份（v5.8.2）**：setup 中通过 `USB.manufacturerName("LittleWhite-TT")` / `USB.productName("ESP32-S3 MacroPad")` / `USB.serialNumber("MP-XXXXXXXXXXXX")`（基于 eFuse MAC）/ `USB.firmwareVersion(FW_VERSION)` 写入 TinyUSB 描述符，`INFO?` 同步返回 `serial / manufacturer / product`。
- **编码器双击 / 长按 / 单按**（v5.1.0）：常态下第一下短按松开后挂起 `ENC_SW_DOUBLE_CLICK_MS = 320ms`；窗口内第二下短按 = 双击切页（`cycleDisplayPage(1, true, true)`，写 NVS 并上报 `DISP:PAGE=n`，跳过非手柄模式的游戏页）；按住 ≥650ms = 打开菜单并取消挂起的单击；窗口过期且未按第二下才执行原配置动作。菜单内短按 / 长按立即响应，不做双击判定。
- **游戏模式**（v5.1.0）：`DPAGE_GAME = 5` 仅 `MODE_GAMEPAD` 可用；`updateMode()` 切入手柄时 `displaySyncModeChange()` 自动显示游戏页（不写 NVS），离开时回到 `lastNormalPage`。`gameTick()` 在 WiFi 已连接时监听 UDP `20778`，按 DiRT Rally 2.0 遥测结构（与桌面项目相同的 38 个 float 前缀布局，包长 ≥60 字节）解析 `speed` / `gear` / `rpm` / `throttle` / `brake`；超过 2.5 秒无包回到 2.5D 公路等待动画，数据到达时 420ms 划入切换 + 换档闪烁；停在游戏页时跳过阻塞的在线天气刷新。
- **中文界面与菜单**：LovyanGFX 内置 `efontCN_12`（约 213KB Flash，ASCII ~6px、汉字 12px），UTF-8 安全截断 `fitUtf8`；状态机 `UI_NORMAL / UI_MENU / UI_PAGE_SELECT / UI_EDIT / UI_CONFIRM`，菜单打开时 `displayTick` 只画菜单、暂停自动轮播，编码器旋转 / 短按 / 长按走菜单逻辑且不产生 HID 输出。
- 屏幕驱动使用 **LovyanGFX**（`Panel_ST7735S` + `Bus_SPI` + `Light_PWM`，横屏 160×128），离屏画布 160×128 RGB565 优先放在 PSRAM；`pc-agent.py` 只通过现有 USB 串口发送文本命令与二进制 GIF 帧。
- 修改引脚后请同步更新 `docs/wiring.zh-CN.md` 和本文的引脚表；TFT 引脚集中在固件开头 `TFT_*_PIN` 宏，屏幕微调宏为 `TFT_ROTATION` / `TFT_INVERT_COLOR` / `TFT_RGB_ORDER` / `TFT_OFFSET_X` / `TFT_OFFSET_Y`。WiFi 使用模组内置天线，不占用额外 GPIO。

欢迎提交 Issue 或 PR：
<https://github.com/LittleWhite-TT/ESP32-s3-link>

---

## 许可证

本项目使用 **MIT License**，详见 [LICENSE](LICENSE)。

你可以自由使用、修改、分发，包括商业用途，但请保留版权声明。
