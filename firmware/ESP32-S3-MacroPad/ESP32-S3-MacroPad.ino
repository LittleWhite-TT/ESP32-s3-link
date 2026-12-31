/*
 * ESP32-S3 MacroPad / 3-Mode HID Controller
 * USB 配置 + WiFi 在线数据 + 中文屏幕菜单版
 *
 * 模式：
 *   1. MACRO    - 预定义键盘/媒体宏 + 旋转编码器
 *   2. GAMEPAD  - USB HID 有线手柄
 *   3. NEUTRAL  - 可配置键盘映射
 *
 * 所有按键 / 映射 / 开机动画开关等设置都通过 USB 串口（插着的那根 USB 线）完成：
 * PC 端用 Chrome/Edge 打开“pc-tool/config-tool.html”即可，无需装软件。
 * WiFi 账号密码也由配置工具经 USB 写入 NVS，之后每次上电自动重连，不需要重新配置。
 *
 * 串口协议：每行一条命令，详见 docs/usage.zh-CN.md
 *
 * v3.0.0 变更要点（详见 CHANGELOG.md）：
 *   - 新增 USBHIDMouse：编码器“鼠标滚轮”改为原生 HID，不再依赖辅助程序
 *   - 新增 LOCK 命令：配置期间锁定 HID 输出，测试按键不会真的打到电脑
 *   - 键盘映射模式（NEUTRAL）也支持内置动作 / 自定义快捷键 / 双击 / 长按
 *   - 按下与释放之间 250us -> 5ms，修复偶发漏键与按键粘住
 *   - 手柄 10 键可重映射到 0-31 号 HID 按钮；编码器新增横滚 / 左摇杆 / 十字键
 *   - 配置版本迁移：升级固件不再清空已有配置
 *
 * v4.0.0 变更要点：
 *   - 新增 ST7735S 1.8 寸 128x160 SPI TFT（LovyanGFX，横屏 160x128）显示状态 / 电脑 / 天气 / 动画 4 页
 *   - 串口新增 PC / WEA / DISP / ANIMSTREAM / ANIMCLEAR 命令，固件保持离线（电脑端 pc-agent.py 走 USB 串口推送）
 *   - 编码器中间按键：短按执行原配置动作，长按 650ms 切换屏幕页面
 *   - 动画页：未收到自定义帧时播放内置动画；收到后全屏显示电脑推送的 GIF 帧，可 ANIMCLEAR 清除
 *   - 开机动画期间屏幕显示启动画面（版本号与自检进度条）
 *
 * v5.0.0 变更要点：
 *   - 设备端 WiFi：配置工具经 USB 写入 SSID / 密码并保存到 NVS，上电自动重连，断线自动重试
 *   - 在线数据：Open-Meteo 天气（温度 / 湿度 / 风速 / 最高最低 / WMO 中文描述）+ 空气质量 AQI / PM2.5 + NTP 时间
 *   - 中文界面：使用 LovyanGFX 内置 efontCN 12px 中文字库，所有页面 / 菜单 / 启动画面改为中文
 *   - 新增第 5 页“网络信息”：WiFi 状态 / SSID / IP / 信号 / NTP 时间 / 天气来源
 *   - 屏幕系统菜单：长按编码器按键进入，旋转选择 / 调值，短按确认，长按返回 / 取消；
 *     可切换显示页面、自动轮播、背光亮度、WiFi、在线天气、立即刷新天气、开机动画、按键声音、LED 指示灯，
 *     以及清除自定义动画、恢复出厂设置；菜单打开时暂停自动轮播，不产生 HID 输出
 *   - 开机动画加长到约 5 秒，两颗 LED、蜂鸣器旋律与屏幕进度条同步；可在系统菜单关闭
 *   - 串口协议升级到 protocol 4：新增 WIFI? / WIFI / WIFI scan / WIFI connect / WIFI reset / WIFI refresh
 *
 * v5.1.0 变更要点：
 *   - 编码器双击（常态）：切换下一个可用显示页面（写入 NVS 并上报 DISP:PAGE）；长按 ≥650ms 仍打开系统菜单；单按动作延后一个双击窗口执行
 *   - 新增第 6 页“游戏模式”（DPAGE_GAME，页名 game）：仅手柄（GAMEPAD）模式可用，切入手柄模式时自动显示；其他模式不可选/不可切到
 *   - 游戏模式监听 DiRT Rally 2.0 UDP 遥测（端口 20778，结构与桌面项目一致）：无数据时播放 2.5D 等待游戏启动动画，
 *     收到数据时显示档位 / 时速 / RPM / 刹车 / 油门仪表，带划入切换与换档闪烁效果；不需要游戏数据时照常可用其他页面
 *   - 串口协议升级到 protocol 5：INFO? display.pages=6、caps 追加 game-mode / enc-dblclick；DISP? pages=6、新增 game 字段；DISP page=game
 *
 * v5.2.0 变更要点：
 *   - 全部屏幕页面 UI 重设计：深蓝渐变背景 + 圆角卡片 + 主题色图标顶栏 + 药丸页码 / 底部提示 + 圆角渐变进度条
 *   - 动画流畅度：TFT SPI 写时钟 27MHz -> 40MHz（可改 TFT_SPI_WRITE_HZ）；内置动画 30fps；游戏页 30fps
 *   - 内置动画改为“黑客代码雨 01”：20 列 0/1 字符按各自速度 + 拖尾亮度快速滚动
 *   - 配置工具 v5.2.0 新增“动画页 · 本地 GIF/图片推流”：浏览器内解析本地 GIF 并直接通过现有 ANIMSTREAM 协议推送到设备（无需 pc-agent.py）
 *   - 模式开关采样改为 3 次多数表决；STATUS? 新增 pin8/pin9 原始电平诊断字段（0=拉低激活，1=释放）
 *
 * v5.3.0 变更要点：
 *   - 游戏模式升级为“游戏中心”：DiRT Rally 2.0 / 欧卡2（ETS2）/ CS2 三选一，编码器双击切换游戏，长按退出游戏页回到最近普通页
 *   - 新增 UDP 20779 接收 pc-agent 转发的 ETS2 / CS2 紧凑遥测包；对应欧卡仪表 / CS2 对战面板与等待动画
 *   - 修复动画推帧字节序：自定义图片 / GIF 按大端 RGB565 原样写入屏幕，不再偏色 / 花屏
 *   - 内置动画扩展为 5 个：黑客代码雨 01 / 代码编译 02 / 霓虹波形 03 / 星际穿越 04 / 霓虹弹球 05（菜单与 ANIM preset= 切换）
 *   - 串口协议升级到 protocol 6：新增 ANIM preset=...、DISP game=...，INFO? / DISP? 增加多游戏与内置动画信息
 *
 * v5.3.1 修复：
 *   - TFT_RGB_ORDER 0 -> 1：修正 ST7735S 模块红蓝通道互换（上传图片 / GIF 与界面主题色均恢复正确 RGB）
 *
 * v5.4.0 变更要点：
 *   - 新增第 7 页“音乐模式”：UDP 20780 接收 pc-agent 的 SMTC 音乐信息（歌名 / 歌手 / 歌词三行 / 进度条）
 *   - 新增第 8 页“时钟模式”：4 种时钟样式（极简 / 霓虹卡片 / 模拟表盘 / 大字秒数）、日期 / 星期 / 秒级时间 / 农历 / 节假日常显，
 *     秒表、倒计时与可选计时蜂鸣（NVS clockStyle / clockBeep / cdMin）
 *   - 全新开机动画：星点 / 旋转霓虹环 / 徽标 / 进度条 / 阶段文字（30fps）+ LED + 旋律同步
 *   - 移除页面底部“双击切页 · 长按菜单”等提示；优化 ANIMSTREAM 读取（整帧快速搬运），GIF 帧数上限降为 10（配置工具 / pc-agent）
 *   - 修复串口配置工具断开后 HID 锁定残留（LOCK 自动释放：断开时发 LOCK 0 + DTR 掉线自动解锁）
 *   - 串口协议升级到 protocol 7：pages=8、新增 CLOCK / CLOCK?、DISP? 追加 music/clock 字段、caps 追加 music-mode/clock-mode/lunar/clock-tools
 *
 * v5.5.0 变更要点：
 *   - 当前模式长按进入专属快捷设置（动画选择器 / 时钟设置 / 音乐设置 / 天气 / 网络 / 主机 / 设备设置；游戏页长按仍退出）；
 *     快捷设置可进入“全部设置”完整菜单
 *   - 各模式正式命名：设备概览 / 主机监控 / 天气信息 / 动态屏保 / 网络信息 / 游戏中心 / 音乐中心 / 时钟中心
 *   - 动态屏保（动画页）纯全屏展示：无标题、无页码；磁盘编译（无限扫描编译）去掉进度条；新增 06 智能之眼（眨眼 / 左右看）；
 *     黑洞视界 04 加入吸积盘、事件视界与光子环；内置动画扩展为 6 个
 *   - 时钟中心：4 套全新表盘（流光极简 / 霓虹矩阵 / 经典腕表 / 巨幕秒数）；秒表与倒计时改为独立全屏动画界面
 *     （倒计时：漏斗 + 外围进度圆环，单击暂停/继续、长按退回时钟表盘；秒表：刻度环 + 大数字）
 *   - 音乐中心：修复歌词进度（pc-agent 读取酷狗内存时间轴）；新增 3 种播放器样式（流光唱片 / 沉浸歌词 / 霓虹电台，长按切换，NVS musicStyle）
 *   - 串口协议升级到 protocol 8：DISP? 新增 musicStyle / clockTool 字段，新增 MUSIC style=... 与 MUSIC?，INFO? 新增 musicStyles
 *
 * v5.6.0 变更要点：
 *   - 音乐中心全面重做：3 种播放器样式升级（流光唱片：旋转黑胶 + 环形真实频谱；沉浸歌词：大歌词滚动 + 16 段频谱；
 *     霓虹电台：霓虹卡片 + 封面 + 镜像频谱）；歌词平滑上/下滚动与淡入淡出（非瞬切）
 *   - 真实音频律动：pc-agent 通过 WASAPI 系统音频回环（soundcard + numpy）采集系统声音，计算 16 段频谱 / 电平 / 节拍，
 *     以 15Hz 随 UDP 20780 新 MusicPacket（version 2，330 字节）发送；设备端 25fps 快起慢落平滑 + 峰值帽 + 节拍光晕
 *   - 串口协议升级到 protocol 9：MUSIC? 追加 level / beat / audioActive / spectrum[16]，INFO? caps 追加 music-spectrum
 *
 * v5.6.1 变更要点（纯优化，功能全部保留）：
 *   - 离屏画布优先放内部 SRAM（40KB），内部内存充足时不再占用 PSRAM；绘制与 SPI 推屏显著加快
 *   - 按页面内容调度重绘：状态页 1s / 网络页 1s / 电脑页有数据 1s / 天气页有数据 60s（数据到达仍立即重绘）；
 *     菜单只在变化或底部提示显示期间重绘；游戏 / 音乐 / 秒表 / 表盘刷新率保持不变
 *   - 网络页 IP 地址改用 snprintf 字节格式化，避免临时 String 分配
 *   - 串口协议升级到 protocol 10：新增 PERF? / PERF reset 性能诊断（帧数、帧/推屏耗时、堆内存、画布位置），
 *     INFO? caps 追加 perf-stats
 *
 * v5.6.2 修复要点（HID 释放加固，防止主机按键/修饰键卡住）：
 *   - 组合键 / 媒体键结束时补发“全部松开”零报文（executeKeyCombo / tapConsumer / 横向滚动 / resetHIDStates），
 *     主循环每 400ms 再补发一次零报文兜底（hidIdleGuard），修复 USB 端点忙或主机未就绪时
 *     releaseAll()/release() 静默失败导致 Ctrl/Alt/Shift/Win 卡住、桌面无法点击 / 快捷键失效的问题
 *   - 周期守护同时松开鼠标按键；PERF? 追加 hidGuards（守护执行次数，便于诊断）
 *   - LOCK 自动解锁仅在“长时间（≥4s）保持 DTR=1 的配置工具连接”断开时触发，
 *     pc-agent --yield-port 的短 DTR 脉冲不再误清锁定
 *
 * v5.7.0 变更要点：
 *   - 动态屏保扩展到 15 个，全部按 millis() 实时计算并 30fps 逐帧重绘（不是固定视频 / 短循环）：
 *     0 代码雨 01、1 C++ 编译 02（重做真实构建日志）、2 霓虹示波 03、3 黑洞视界 04、4 霓虹弹球 05、
 *     5 智能之眼 06、6 JS 编译 07、7 PHP 编译 08、8 Java 编译 09、9 Python 编译 10、
 *     10 极光流带 11、11 星际穿梭 12、12 赛博隧道 13、13 霓虹立方 14、14 心跳脉冲 15
 *   - C++ 编译改为 38 步真实构建流程（配置 / 逐文件编译 / 警告 / 链接 / 产物 / 耗时），
 *     每轮轮换目标与文件顺序；JS（Vite / tsc / esbuild）、PHP（Composer / Artisan）、
 *     Java（Maven / Gradle）、Python（compileall / wheel）各自独立的真实日志流
 *   - 模式名不再常驻设备概览页；切换模式时弹出约 1.6s 滑入卡片（普通页 / 动画页 / 菜单 / GIF 帧均生效），
 *     到期自动重绘擦除；开机首次上电不弹窗
 *   - 动态屏保选择器改为 2×3 分页（3 页），旋转到页边缘自动翻页
 *   - 串口协议保持 protocol 10；INFO? animPresets[] 返回 15 项；ANIM preset=0..14|next|prev
 *
 * v5.8.0 变更要点：
 *   - 天气中心 4 套动态界面：0 晴空卡片 / 1 动态天空 / 2 气象仪表 / 3 雷达回波（25fps 实时动画：
 *     动态天气图标、云层 / 雨雪 / 雷暴 / 雾、温度仪表、水波湿度、旋转风车、雷达扫描与目标光点）
 *   - 音乐中心扩展到 6 种播放器样式：原 0 流光唱片 / 1 沉浸歌词 / 2 霓虹电台 + 3 频谱舞台 /
 *     4 复古磁带 / 5 声波星球；时钟中心扩展到 7 种表盘：原 4 种 + 4 翻页时钟 / 5 辉光管 / 6 世界时钟
 *   - 页面标题（“音乐中心 7/8”“时钟中心”等）不再常驻页面顶栏，改为切页时弹出约 1.5s 滑入弹窗
 *     （页面标题 + 页码 + 英文副标题），到期自动擦除；模式切换弹窗保留
 *   - 三款游戏等待动画全部重做：DiRT 起步灯架 + 尾灯红光 + 尘土；ETS2 城市天际线 + 路灯 + 双闪 + 排烟；
 *     CS2 战术雷达扫描 + 移动目标 + 锁定框
 *   - 新增 WX / WX? 命令与 wxStyle NVS 键；INFO? 追加 weatherStyles[]；DISP? / WEA? 追加 wxStyle 等字段；
 *     FW_PROTOCOL 保持 10，CONFIG_VERSION 保持 5
 *
 * v5.8.1 变更要点：
 *   - 倒计时 4 种动画（0 经典沙漏 / 1 霓虹光环 / 2 翻页大字 / 3 心跳警报），NVS cdStyle / CLOCK cdstyle=
 *   - 倒计时总时长改为分:秒（cdSetSec 1..10800 秒，NVS cdSec，兼容旧 cdMin）；菜单双字段编辑（旋转调分/秒、
 *     短按切到秒并保存、长按取消）；新增菜单「清空倒计时」与 CLOCK cd=reset|clear、sec= / mmss= 命令
 *   - 蜂鸣器：每秒清脆短滴，最后 10 秒双连滴、最后 3 秒三连急滴；结束报警独立开关（cdAlarmEnabled，默认开），
 *     6 种报警音（滴嘟警报 / 警车警报 / 卡农 / 致爱丽丝 / 欢乐颂 / 小星星，NVS cdAlarm），任意键 / 编码器 /
 *     CLOCK alarm=stop 手动关闭，最长 60 秒自动停止；CD 界面显示报警音效与剩余秒数
 *   - 日历农历信息 5 种样式（跟随表盘 / 经典卡片 / 霓虹胶囊 / 翻页贴纸 / 极简文字，NVS clockInfo / CLOCK info=）
 *   - 移除所有页面与系统菜单顶栏左上角圆形图标；数据标签左移到 x=8
 *   - FW_PROTOCOL 保持 10，CONFIG_VERSION 保持 5；INFO? 追加 countdownStyles / alarmSounds / clockInfoStyles
 *
 * v5.8.2 变更要点（产品化增强）：
 *   - 天气 / 空气质量 HTTP 改为独立 FreeRTOS 任务（core 0）异步获取，主循环只投递请求并应用结果，
 *     网络抖动或超时不再冻结按键 / 编码器 / 屏幕 / HID；天气页与手柄页刷新期间 HID 始终响应
 *   - 开机动画固定保留（不可关闭），新增 4 种可设置样式（经典霓虹 / 极简脉冲 / 终端启动 / 像素方块，NVS bootStyle，
 *     菜单「开机动画」、BOOT 命令、配置工具均可切换），不同样式有各自的时长、画面、LED 与蜂鸣器节奏
 *   - 启用任务看门狗（默认 15 秒，主循环持续喂狗）；记录重启原因（esp_reset_reason）、启动次数与连续异常次数，
 *     通过 INFO? 暴露；连续 3 次异常重启时本次进入安全启动（跳过 WiFi 初始化），稳定运行 60 秒后自动清零
 *   - WiFi 凭据支持十六进制字段（ssid_hex / pass_hex / city_hex / tz_hex），密码 / SSID 中的分号、等号、首尾空格
 *     不再被协议分隔符或 trim 破坏；旧明文字段保持兼容
 *   - USB 设置正式厂商 / 产品名（LittleWhite-TT / ESP32-S3 MacroPad）与基于 MAC 的唯一序列号，INFO? 可查询
 *   - FW_PROTOCOL 升级到 11，CONFIG_VERSION 保持 5；INFO? 追加 bootStyles / resetReason / bootCount / crashStreak 等诊断字段
 *
 * v5.9.0 变更要点（补短板 + 桌面小助手，protocol 12）：
 *   - 10MB 级存储分区（8MB Flash 兼容）：双 OTA 应用槽 app0/app1（各 2.625MB）+ LittleFS storage（2.625MB）+ coredump
 *   - OTA 无线升级：设备从 Pages / raw 镜像清单读取 app 镜像并写入备用 OTA 分区，进度显示在屏幕，完成后自动重启；
 *     NVS otaPending 标记待验证，连续异常重启时自动回滚到另一分区，稳定运行 60 秒后清除标记
 *   - LittleFS 离线资源：自定义动画帧可保存到设备（ANIMSTREAM save=1;fps=N），断电后自动循环播放；FS? / ANIMSTORE? 查询 / 清除
 *   - 情景配置 Profiles + Scenes（LittleFS /profiles）：PROFILE 保存 / 加载 / 删除当前按键配置，SCENE 规则按前台程序自动切换方案（pc-agent 上报 SCENE <exe>）
 *   - 桌面助手 Assistant：设备内置 HTTP 服务（端口 80）：手机 / 电脑网页遥控页面 / 亮度、发送中文通知（屏幕弹窗 + 蜂鸣）、
 *     番茄钟、待办清单（LittleFS 持久化）、快捷文本（USB HID 键盘输入 ASCII）
 *   - INFO? 追加 fs / ota / profiles / assistant 相关字段与能力位：ota / littlefs / anim-store / profiles / assistant
 *
 * v5.9.1 变更要点（桌面助手通知弹窗修复与重设计，protocol 12 不变）：
 *   - 修复通知 / OTA 浮层频闪：浮层改为在 uiPush() 里先合成进离屏画布 ui，再整帧一次 pushSprite 推屏，
 *     不再在推帧之后直接刷 tft 被下一帧擦掉；自定义动画帧（displayPushAnimFrame 直接 pushImage）仍叠加到 tft
 *   - assistantDisplayTick() 只负责在通知出现 / 滑入滑出动画期间 / 到期、OTA 状态或进度变化时请求重绘
 *   - 通知弹窗重新设计：居中深蓝卡片（投影 / 顶部高光 / 双层主题色描边 / 左侧发光竖条），
 *     呼吸圆点 + “通知” + ASSISTANT 标题行、分隔线、最多 3 行自动换行正文、底部剩余时间进度条；
 *     滑入 220ms ease-out / 滑出 180ms ease-in 动画，卡片高度随行数自适应
 *   - OTA 进度浮层同步换新外观（标题 + 百分比 + 渐变进度条 + 提示），完成 / 失败状态共用同一套卡片样式
 *
 * v5.9.2 变更要点（动态屏保 GIF / 离线动画流畅度修复，protocol 12 不变）：
 *   - 修复离线动画（保存到设备的 GIF）卡顿：整段动画一次缓存到 PSRAM 后直接推帧，不再每帧 LittleFS open/seek/read 40KB；
 *     按固定节拍调度（上一帧目标时间 + 周期），不再把读帧 / 推帧耗时叠加进帧间隔；无 PSRAM 时回退逐帧读 Flash 同样固定节拍
 *   - 修复保存到设备时只存下一半帧：保存模式先把收到的帧缓存在 PSRAM（最多 60 帧），END 时一次性写入 LittleFS 并回写文件头，
 *     上传期间主循环不再被 Flash 写入阻塞；没有 PSRAM 时回退旧的逐帧写 Flash 流程
 *   - 修复实时推流丢帧 / 卡顿：USB CDC RX 缓冲从默认 256B 扩到 24KB，ANIMSTREAM 负载改为 4KB 批量读取（Serial.read(buf,n)），
 *     实测 5~8fps 推流全程不掉帧（更高帧率受 USB 串口实时带宽限制；配置工具 / pc-agent 已把实时推流节奏限制为 ≤8fps 并保证帧间空闲）
 *   - 通知 / OTA 浮层在离线动画播放期间同样按 ~30fps 补推滑入滑出动画；v5.9.1 的通知弹窗合成进离屏画布修复保持不变
 *
 * v5.9.3 变更要点（HID 锁定提示 + 输入稳定性加固，protocol 12 不变）：
 *   - HID 锁定（配置工具连接后自动 LOCK 1）期间按实体按键 / 旋钮 / 摇杆脉冲被抑制时，屏幕弹窗提示“HID 已锁定，请在配置工具里解锁”
 *     （2.5 秒节流，不蜂鸣），不再静默无反应让人误以为旋钮 / 按键失灵
 *   - 编码器正交解码表 ENC_QUAD_TABLE 放入 DRAM（ISR 运行期间不再访问 Flash，避免 Flash 擦写时取表异常）
 *
 * v5.12.0 新增（第 10 页「终端」：PC 键盘输入 + 设备屏幕输出终端，protocol 16→17 / CONFIG_VERSION 5）：
 *   - 新增第 10 页「终端」（DPAGE_TERM=9，DISP page=term，pages 9 -> 10）：设备屏幕作为 PC 终端输出窗口——
 *     8 行 × 26 列（12px 中文字体，ASCII 半角 1 列 ≈ 6px / 中文全角 2 列 ≈ 12px），深色终端底 + 顶栏「终端」/ LIVE / 行数；
 *     按行类型着色：0 普通输出（白）/ 1 命令回显（青）/ 2 错误（红）/ 3 系统提示（灰）/ 4 成功（绿）/ 5 警告（黄）；
 *   - 输出缓冲：RAM 环形缓冲 64 行（不写 Flash），PC 端逐行推送；空屏显示引导提示（运行 pc-term.py / 编码器滚动历史 / 单击回最新）；
 *   - 交互：PC 键盘输入命令 → 设备屏幕实时显示命令行与输出。设备端 HTTP 接口（复用 assistantWeb 端口 80，无需串口，不与 COM8 抢占）：
 *     GET /term?text=...&kind=0..5|cmd|err|sys|ok|warn|text&focus=1|0 （支持 %0A 一次推多行，最多 24 行/请求；focus 默认 1 自动切到终端页并清除切页弹窗）；
 *     GET /term?action=clear 清空；GET /term?action=bottom 回到最新；GET /term?action=state 查询状态 JSON；
 *     新增电脑端脚本 pc-tool/pc-term.py（仅 Python 标准库）：交互式 PowerShell 命令行（Tab 补全 / 上下历史 / cd / exit），
 *     命令与输出自动按 26 列折行、ANSI 转义剥离、错误输出标红、退出码提示，支持直通模式 run <命令>、send <文本>、clear、status、--ip；
 *   - 串口新增 TERM? 查询；TERM add <kind> <text> 追加一行（自动切到终端页）；TERM clear 清空；TERM scroll ±N 滚动历史；TERM bottom 回到最新；
 *   - 编码器：终端页旋转 = 上下滚动历史（每格 1 行，新输出到达时保持当前查看内容不跳动），单击 = 回到最新（不执行编码器按键动作）；
 *     长按仍打开快捷菜单、双击仍切页；离开终端页自动恢复跟随最新；
 *   - DISP? 追加 pages=10 / pageName=term；INFO? 追加 display.pages=10 / caps 追加 terminal / terminal{buffer,visible,cols,kinds,http}；
 *     内置网页新增「终端」按钮与终端输出卡片（发送一行 / 清空）；配置工具新增第 10 页选项、终端卡片、demo 协议 17 与终端命令仿真；
 *   - 既有 9 页 / 全部设置 / 收音机 / 协议字段全部保持兼容，无新增 NVS 键（dispPage 允许 9 = 终端页）。
 *
 *   - 电台音量 = 电脑音量：radioVolume（0..100）语义改为「电脑音量」——Windows 默认播放设备的系统主音量（与任务栏音量滑块 /
 *     键盘音量键相同），不再是仅调节电台 MediaPlayer 的音量：在收音机页切到音量模式旋转编码器（每格 ±2%）、收音机快捷菜单
 *     「电脑音量」、配置工具「电脑音量」滑杆调整后，pc-agent 立即把新值写入电脑默认播放设备的系统音量，MediaPlayer 固定 100% 输出；
 *   - 反向同步：用鼠标 / 键盘 / 其它程序修改电脑系统音量后，pc-agent 轮询时用 RADIO vol=0..100 把实际系统音量写回设备
 *     （radioVolume / NVS radioVol / 收音机页与菜单显示 / RADIO? 的 volume 跟随电脑音量）；pc-agent 启动时不覆盖电脑当前音量，
 *     首次同步把电脑实际音量写给设备；pc-agent 写回的回显不会被当成设备端调节；无音频输出设备时自动退回仅调节播放器音量；
 *   - 全国电台地区目录：电台表由 14 个北京电台扩展为 32 个地区（地区 0 = 北京，保持原有 14 个电台 / 频率与用户设置不变；
 *     地区 1 = 全国（央广 / 国广 8 台）；地区 2..31 = 天津 / 河北 / 山西 / 内蒙古 / 辽宁 / 吉林 / 黑龙江 / 上海 / 江苏 / 浙江 /
 *     安徽 / 福建 / 江西 / 山东 / 河南 / 湖北 / 湖南 / 广东 / 广西 / 海南 / 重庆 / 四川 / 贵州 / 云南 / 西藏 / 陕西 /
 *     甘肃 / 青海 / 宁夏 / 新疆），每个地区 1..16 个经严格校验的公开直播流（总表共约 300 台）；
 *   - 固件端：`radioRegion`（新 NVS 键 radioRegion，默认 0 = 北京，旧版本升级后保持原北京电台设置）；`RADIO region=0..31|next|prev`
 *     （可与 on / freq / style / vol 同条组合，先切地区再按地区内电台表处理 freq=next|prev|up|down 或绝对频率；非法地区 ERR:bad region；
 *     on=1 且最终频率在该地区无电台时 ERR:no station 整条不生效）；`RADIO?` 追加 region / regionName / regionCount，
 *     stationIdx / stationCount 改为当前地区内的序号与数量；`INFO?` 追加 radioRegion / radioRegionName 与
 *     radioRegions:[{id,name,count}]，radioStations 仅返回当前地区的电台；`HELP?` 更新；菜单新增「电台地区」（短按循环切换
 *     地区并自动调到该地区最接近当前频率的电台），收音机页快捷菜单与完整设置菜单均包含；收音机页调谐刻度点只显示当前地区电台；
 *   - 配置工具「收音机 FM」卡片新增「电台地区」下拉选择（以及内嵌的 32 地区电台目录），切换后刷新当前地区电台名 / 频率；
 *     pc-agent 无需改动电台协议（仍按设备 RADIO? 的 freq / url 播放）。
 *
 * v5.11.2 变更（本地时钟：联网 NTP 只做校准，时间保存在本地 NVS，断网 / 重启后继续走时；protocol 15 / CONFIG_VERSION 5）：
 *   - 根因：此前时钟完全依赖 SNTP 设置系统时间，重启后若未连上 WiFi / NTP（或根本不想连 WiFi）`time(nullptr)` 小于
 *     2023-11-15，时钟页一直显示「等待校时...」，断网无法看时间；
 *   - 本地走时：启动时先应用 NVS 时区（tz），并把 NVS 保存的最近时间 `timeEpoch` 写入系统时钟（软重启保留更晚时间、
 *     不回拨）；系统时钟由 ESP32 内部定时器推进，之后 WiFi 断开 / 关闭 / 不联网都继续实时走时；
 *   - 联网只校准：WiFi 连上后仍由 SNTP（ntp.aliyun.com / ntp.tencent.com / pool.ntp.org）自动校准，「校时完成」立即把
 *     校准后的 epoch 写回 NVS；运行期间每 60 秒把当前时间写回 NVS（timeEpoch），OTA / BOOTLOADER 重启前也保存，
 *     掉电 / 重启后从最近保存的时间继续走时（最多回退 60 秒；无外部 RTC 电池时无法知道断电期间流逝的时间）；
 *   - 串口新增 `TIME?`（valid / epoch / local / utc / tz / source:none|local|ntp|manual / ntpSynced / savedEpoch /
 *     saveAgeSec / saveIntervalSec）与 `TIME epoch=1700000000..2500000000`（别名 set=，手动校准时间并保存，source=manual；
 *     非法值 ERR:bad epoch / ERR:empty / ERR:missing epoch / ERR:unknown field）；`WIFI?` 追加 `timeCalibrated` /
 *     `timeSource` / `timeSavedEpoch`（`timeSynced` 改为「当前时间有效」）；`INFO?` caps 追加 `local-time`；`HELP?` 更新；
 *   - 时区修改（`WIFI tz=...`）立即应用到本地时钟；时钟页仅在从未校时且无本地保存时间时显示「等待校时...」；
 *   - 修复编码器双击切页偶发失效（时钟页停留时双击编码器按钮不切页 / 误触发单击动作）：`scanEncoderSwitch()` 松开时
 *     在判断前先清空了 `encSwSecondClick`，导致「第二下在 520ms 窗口内按下但松开稍晚」时漏判双击、被当成两次单击；
 *     现改为松开时先保存 `secondClickInWindow` 再判断（第二下在窗口内按下即算双击，不再受第二下按住时长影响）；
 *   - NVS 新增追加键 `timeEpoch`（uint32 Unix 秒；FACTORY 清除）。
 *
 * v5.11.1 变更（收音机页编码器单击切换「调频段 ↔ 调音量」，protocol 14 / CONFIG_VERSION 5 不变，无新增 NVS 键）：
 *   - 主屏停在收音机页（正常界面）时：默认旋转编码器 = 调频段（每格 ±0.1MHz，87.5–108.0MHz 钳制，与 v5.11.0 相同）；
 *     单击编码器按钮 → 切换为「调音量」模式（旋转每格 ±2%，0..100 钳制，写入 NVS radioVol，pc-agent 自动同步电脑端
 *     音量；v5.11.3 起同步的是电脑默认播放设备系统主音量，不再只是 MediaPlayer 音量）；再单击编码器按钮 → 切回调频段模式；
 *     不执行编码器按键动作（长按仍打开收音机快捷菜单，双击仍切页）；
 *   - 4 套收音机主题界面都显示当前旋转模式徽标：调频 / 音量（调频时胶囊显示「调频」，音量模式显示「音量」并高亮 VOL 区 /
 *     音量条）；切换模式上报事件 RADIO:ENC=freq|vol；离开收音机页自动恢复默认调频段模式（不持久化，重启默认调频）；
 *   - 播放 / 暂停仍由按键动作 38..42（配置工具「🎛 收音机 播放/暂停」等）或收音机快捷菜单「电台开关」控制。
 *
 * v5.11.0 新增（收音机 FM 模式：新增第 9 页 + 4 套主题界面 + 手动调频 / 后台播放 / 音乐页频谱联动，protocol 14 / CONFIG_VERSION 5）：
 *   - ESP32-S3 无射频硬件：收音机模式为 WiFi 网络电台——设备端提供 FM 频率刻度（严格限制在合法 FM 广播频段 87.5–108.0MHz，
 *     步进 0.1MHz）与 14 个北京地区真实 FM 频率映射的公开网络电台表，pc-agent 通过 Windows MediaPlayer 播放到电脑默认音响；
 *   - 新增第 9 页「收音机 FM」（DPAGE_RADIO=8，DISP page=radio，pages 8 -> 9）：4 套主题界面
 *     （0 经典调频 VFD 刻度盘 / 1 复古收音机 / 2 霓虹电台 / 3 极简大字），收音机页旋转编码器直接调频（0.1MHz/格）；
 *   - 后台播放：radioOn / radioFreq / radioStyle / radioVol 保存到 NVS，切页 / 菜单 / 双屏常驻时状态保持，pc-agent 持续播放；
 *   - 音乐页频谱联动：pc-agent 用 WASAPI 回环采集电台音频的 16 段频谱 / 电平 / 节拍，按原 MUSIC UDP 20780 包发送，
 *     音乐中心 23 套样式与收音机主题、RGB 音乐律动都跟随真实电台音频律动（标题显示电台名，歌手显示 FM 频率）；
 *   - 串口：RADIO? 查询、RADIO on=0|1;freq=87.5..108.0|next|prev|up|down;style=0..3|next|prev;vol=0..100，
 *     pc-agent 回传 RADIOSTAT st=connecting|playing|error|stopped[;msg=..]；DISP? 追加 radioOn / radioFreq / radioStation /
 *     radioStyle / radioStyleName / radioVolume / radioPcState；INFO? 追加 radioStations / radioStyles / display.pages=9，caps 追加 radio；
 *   - 收音机控制按键动作（追加在自定义动作 18..37 之后，既有动作编号 0..37 不变）：38 收音机 播放/暂停（开 ↔ 停）、
 *     39 收音机 播放、40 收音机 暂停、41 收音机 上一台、42 收音机 下一台；可在配置工具把任意按键 / 编码器按键动作设为
 *     「收音机：播放/暂停」等（不产生 HID 输出，不受 HID 锁定影响，任意页面 / 模式下按到即生效，radioOn 持久化 +
 *     pc-agent 自动播放 / 停止）；INFO? 追加 radioKeyActions[{id:38..42,name:..}]；
 *     （v5.11.1 起收音机页编码器单击改为切换「调频段 ↔ 调音量」旋转模式，详见上方 v5.11.1 说明）
 *   - 配置工具新增「收音机 FM」卡片（播放 / 停止、调频滑杆与电台列表、上一台 / 下一台、主题、音量、状态），按键动作下拉新增
 *     收音机 5 个动作，配置导出 / 导入同步；
 *   - NVS 新增 radioOn / radioFreq / radioStyle / radioVol（均为追加键）。
 *
 * v5.10.12 新增（副屏颜色校准：RGB 增益 + 红蓝互换 + 反色，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 两块 ST7735S 来自不同批次时面板色温 / 白平衡 / 红蓝顺序可能不同，同一帧像素观感颜色不一致；
 *   - 副屏（tft2）独立校准：RGB 三通道增益 50..150%（默认 100/100/100，查表作用于推给副屏的整帧像素），
 *     红蓝互换 swap2（MADCTL RGB/BGR）、反色 inv2（INVON/INVOFF）；主屏显示不变；
 *   - 串口 DISP toneR2=50..150;toneG2=50..150;toneB2=50..150;swap2=0|1;inv2=0|1 实时生效并保存；
 *     DISP? 追加 secondToneR / secondToneG / secondToneB / secondSwap / secondInvert；INFO? caps 追加 second-tone；
 *   - NVS 新增 dispTone（R | G<<8 | B<<16，默认 0x646464）、dispRgb2（0/1）、dispInv2（0/1）；
 *   - 配置工具「屏幕与动画」新增「副屏颜色校准」卡片（三条增益滑杆 + 红蓝互换 / 反色开关，调整即实时应用）。
 *
 * v5.10.11 修复（动态屏保：离线动图与 15 个内置动画并存切换 + GIF 彩色斑点，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 离线动图与内置动画来源互相独立：切换内置动画（选择器 / ANIM preset=0..14|next|prev / ANIM source=builtin）只清除实时帧，
 *     不再停止离线播放，也不再删除 /anim/custom.anim 或要求先执行 ANIMCLEAR；随时可切回离线动图（选择器第 16 张卡片
 *     「离线动图」/ ANIM preset=offline / ANIM source=offline）；
 *   - 新增 NVS animSrc（1=优先使用离线动图 / 0=使用内置动画；旧版本无此键时默认 1，保持原有「有离线动画就自动播放」的行为）；
 *     保存离线动画（ANIMSTREAM save=1 的 END 提交）成功后自动切到离线动图；ANIMCLEAR 仍是唯一的离线文件删除入口；
 *   - 选择器 / 主菜单「动态屏保」按实际来源显示；DISP? 追加 animSource / animSourcePref；ANIMSTORE? 追加 selected / source；
 *     FS? 追加 animSelected / animSource；INFO? caps 追加 anim-source / anim-ack；
 *   - 修复 GIF 播放彩色斑点 / 帧内容错位：USB CDC 接收队列在 40KB 突发写入时溢出丢字节（实测第 2 帧 0x3FFF 后丢失 323 字节，
 *     下一帧帧头被当作本帧尾部），存到设备的帧与源 GIF 不一致；ANIMSTREAM 新增 ack=1 应用层流控（每 4096 字节负载设备回
 *     ANIMACK，主机收到后再发下一块），配置工具 / pc-agent.py 检测到 anim-ack 能力位时自动启用，旧固件回退 4096B 分块 + 间隔。
 *
 * v5.10.10 新增（时钟中心新表盘 19「任务时钟 MISSION CLOCK」，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 橙色标题条 MISSION CLOCK + 琥珀 LCD 7 段大数字 HH:MM:SS（16x28 自绘 7 段数码管）+ 顶部农历 / 中文星期 + 底部日期 / HOLD 状态；
 *   - 左侧黄色波形（随 millis 推进的锯齿波）+ 金属齿轮面板（两个齿轮持续旋转：左顺时针 / 右逆时针，约 2.4 秒一圈）；
 *   - 中央宇航员随机动作：每 4.2 秒一个时隙，由哈希 + 时隙序号从 7 种动作中选取且相邻不重复——待机呼吸 /
 *     时不时转头张望（面罩左右滑动）/ 挥右手 / 左手指向齿轮 / 敬礼 / 举双手欢呼 / 双臂伸展；
 *   - 右侧 3D 自转星球（球面逐像素光照 + 条带 / 风暴斑随经度移动 + 土星环后半圈 / 球体 / 前半圈三层遮挡）
 *     + 星座虚线闪烁 + 小火箭持续喷焰（长度 / 摆动 / 火星逐帧变化）；底部月面穹顶 + 环形山 + 宇航员脚下阴影；
 *   - 所有动画只由 millis 确定，日期 / 农历 / 星期来自设备真实时间；
 *   - 表盘数量 19 -> 20（CLOCK style=0..19），INFO? clockStyles 追加 {id:19,name:"任务时钟"}；
 *   - 固件功能仅新增表盘 19，其余表盘 / 协议 / NVS 全部不变。
 *
 * v5.10.9 新增（音乐中心 5 套新样式 18..22：STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 18 STARLIGHT 星光唱片：紫色星域闪烁星点 + 中央大黑胶（旋转高光）+ 彩色环形进度 + 唱臂 + 真实低 / 高频统计 + 歌词；
 *   - 19 WAVE MODE 电磁脉冲：深蓝点阵底 + 五层镜像数据声波带 + 中央竖线 + 右侧刻度 + 虚线渐变进度 + 底部栏；
 *   - 20 MUSIC MODE 青幻点阵：黑底绿色点阵 + 16 段真实频谱块（顶部高亮 + 峰值帽）+ 白色像素音符 + 时间 / 歌词 / 进度；
 *   - 21 RADIO MODE 复古收音机：浅灰点阵 + 天线 / 旋钮 / 双 LCD / 扬声器网罩 + 左侧波形 + 右侧 EQ + STEREO 徽标 + 控制条；
 *   - 22 DJ MIX：黑粉霓虹控制台 + 双打碟盘（旋转高光）+ 中央推子（跟真实低 / 高频）+ 时间牌 + VOL 胶囊 + 迷你频谱 + 歌词；
 *   - 音乐样式数量 18 -> 23（MUSIC style=0..22），INFO? musicStyles 追加 {id:18..22}；
 *   - ASCII 全部使用 Font0 1x，中文歌名 / 歌手 / 歌词按 12px 高度显示，全部文字受 musicVis 显隐位控制；
 *   - 固件功能仅新增样式 18..22，其余样式 / 协议 / NVS 全部不变。
 *
 * v5.10.8 新增（音乐中心新样式 17「RETRO MIX 复古磁带播放器」，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 新增 drawMusicStyle17：双卷轴反向旋转（速度随电平 / 节拍变化）+ 左右音频波形（仅频谱可见时显示）
 *     + 右侧播放 / MONO / 音量控制面板 + 磁带标签歌名 + 歌词滚动 + 歌手 + 进度条 + 时间 + 小齿轮；
 *   - 音乐样式数量 17 -> 18（MUSIC style=0..17），INFO? musicStyles 追加 {id:17,name:"RETRO MIX"}；
 *   - ASCII 全部使用 Font0 1x（不再使用 0.75 / 0.8 小数缩放），中文歌名 / 歌手 / 歌词按 12px 高度完整显示；
 *   - 修正控制面板文字溢出、右侧波形被面板遮挡、时间与齿轮 / 边框重叠、螺丝压到歌词条等问题；
 *   - 固件功能仅新增样式 17，其余样式 / 协议 / NVS 全部不变。
 *
 * v5.10.7 修复（电脑端 pc-agent.py 音乐模式卡顿 / 设备一直等待；protocol 13 / CONFIG_VERSION 5 不变，固件仅版本号更新）：
 *   - 根因：pc-agent 的 MusicBridge 每次 poll（15Hz）都重新调用 SMTC request_async()（本机 0.2~2.5 秒/次，
 *     无媒体会话时直接 2.5 秒超时），发送线程被占满、反复 TimeoutError、后台等待线程堆积；切换浏览器视频 /
 *     音乐播放器时电脑卡顿，关闭浏览器后设备长时间“等待电脑数据”；
 *   - pc-agent v5.10.7：SMTC 会话管理器只请求一次并缓存，查询移到独立 smtc-worker 线程（约 3Hz、单会话 0.5s 超时、
 *     连续失败退避重建），多会话优先选正在播放的会话；WASAPI 回环切换设备去抖 0.7s + 最小重开间隔 3s；
 *     酷狗内存时间轴移入工作线程并按进程缓存 vtable、限制单次扫描预算与失败退避；
 *   - 固件侧无功能改动（版本号 5.10.7），MUSIC 包格式 / 协议 / NVS 全部不变。
 *
 * v5.10.6 新增（板载 WS2812 RGB 灯：修复复位后常白 + 灯效 + 音乐律动，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 修复板载 RGB 灯按复位键后常白不灭：旧固件没有 RGB 代码，而副屏背光默认用 GPIO48 的 12kHz PWM 调光，
 *     12kHz 高电平脉冲被 WS2812 当成连续“1”位，24 个周期后锁存成白色且不再复位；v5.10.6 把共用引脚改挂
 *     LEDC 通道 7 / 1kHz / 9bit（独立定时器）并限制副屏背光占空比 ≤70%（低电平 ≥300µs > WS2812 复位 280µs），
 *     开机发黑帧清灯；只有发帧的 ~35µs 内临时切到 GPIO 精确位翻转（24bit GRB），发完拉低 320µs 锁存再切回背光 PWM
 *   - 支持 GPIO48（默认，与副屏背光共用）/ GPIO38（与副屏 CS 共用，v1.1 板）/ 独立 GPIO 或 -1 关闭（宏 RGB_LED_PIN）
 *   - 常态灯效（NVS rgbMode，默认 3 呼吸换色）：0 熄灭 / 1 常亮 / 2 呼吸 / 3 呼吸换色 / 4 闪烁 / 5 彩虹 / 6 彩色闪烁；
 *     颜色 0xRRGGBB（NVS rgbColor，默认 0x00A8FF）、亮度 0..100（NVS rgbBright，默认 30）
 *   - 音乐律动（NVS rgbMusic，默认开）：主板音乐播放且 pc-agent 回环音频有效（MUSIC? audioActive=true）时自动接管，
 *     色相随电平加速旋转、节拍闪光跳色，亮度随电平 / 节拍 / 闪光变化；暂停 / 无音频时自动回到常态灯效
 *   - 串口：新增 RGB? 与 RGB mode=0..6|off|solid|breath|breathcolor|blink|rainbow|colorblink|next|prev;color=RRGGBB|R,G,B;
 *     bright=0..100;music=0|1；INFO? caps 追加 rgb-led，并返回 rgbModes / rgbPin / rgbShare
 *   - 屏幕菜单：完整菜单与状态页 / 音乐页快捷设置新增「RGB 灯效 / RGB 音乐律动 / RGB 亮度（编辑模式）/ RGB 颜色（预设循环）」
 *   - 配置工具：屏幕卡片新增 RGB 灯设置（灯效 / 颜色 / 亮度 / 音乐律动），支持导入导出；pc-agent 版本号 5.10.6
 *
 * v5.10.5 修复（音乐频谱无响应，protocol 13 / CONFIG_VERSION 5 不变；固件仅版本号更新）：
 *   - 根因在电脑端 pc-agent.py：系统休眠恢复 / 切换默认播放设备后旧 WASAPI 回环流可能不报错但一直输出全 0，
 *     歌名 / 歌词正常而频谱全部为 0；pc-agent v5.10.5 新增静音自愈（播放中连续 3 秒无信号自动重开回环）、
 *     默认扬声器切换检测与数据超时检测（>2.5 秒无新数据 audioActive=False），无需重启即可恢复律动。
 *
 * v5.10.4 修复（副屏过曝，protocol 13 / CONFIG_VERSION 5 不变）：
 *   - 副屏背光独立缩放：不同批次 ST7735S 模块背光亮度差异明显，新增 NVS 键 dispBright2（默认 50%，主屏亮度 × 百分比），
 *     串口 DISP bright2=0..100 实时调节并保存；DISP? 追加 secondBright，INFO? caps 追加 second-bright；配置工具新增「副屏背光比例」滑杆
 *   - displayApplyBrightness 同时支持 TFT_BL_PIN / TFT2_BL_PIN 独立配置（TFT_BL_PIN=-1 时副屏仍可调光；共用同一 PWM 引脚时不重复写）
 */

#include <Preferences.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <time.h>
#include <sys/time.h>
#include <esp_sntp.h>   // v5.11.2：sntp_get_sync_status() 检测 NTP 联网校准完成
#include "USB.h"
#include "esp32-hal-tinyusb.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "USBHIDGamepad.h"
#include "USBHIDMouse.h"
#include <driver/gpio.h>
#include <esp_cpu.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>
#include <soc/gpio_struct.h>
#include <stdarg.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_idf_version.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <LovyanGFX.hpp>

#define FW_VERSION "5.13.0"
#define FW_BUILD   "2026-12-31"
#define FW_PROTOCOL 18

// 显式前向声明（v5.9.0 起草图包含 WebServer lambda / 原始 HTML 字符串，Arduino 自动原型生成会跳过）
struct AnimStoreHeader;   // v5.10.1/v5.10.12：离线动画文件头前向声明，确保自动生成的函数原型出现在结构体定义之前也能编译
void displayApplyBrightness();
void displaySaveSettings();
static void assistantOverlayPush(lgfx::LovyanGFX* g);
void showAssistantNotice(const String& textIn, bool beep, uint32_t durationMs);
static const char* gameSelKeyName(int sel);
static const char* gameSelTitle(int sel);
void cmdDispQuery();
void rgbInit();
void rgbTick(uint32_t now);
void cmdRgbQuery();
void cmdRgb(const String& args);
static void musicAnimateVisuals(uint32_t now);
void cmdPcQuery();
void cmdWeatherQuery();
void cmdWifiQuery();
void cmdPerfQuery();
static void perfReset();
void cmdPcStats(const String& args);
void cmdWeather(const String& args);
void cmdDisp(const String& args);
void cmdAnimStream(const String& args);
void cmdRadioQuery();
void cmdRadio(const String& args);
void cmdRadioStat(const String& args);
static void drawRadioPage(uint32_t now);
// v5.12.0：终端页（第 10 页）与串口 / HTTP 终端接口显式前置声明
static void drawTermPage(uint32_t now);
void cmdTermQuery();
void cmdTerm(const String& args);
void termAppendLine(const char* text, uint8_t kind);
void termClearLines();
void termScrollBy(int delta);
void termFollowBottom();
void termFocusPage();
String termStatusJson();
const char* pageKeyName(int page);
// v5.11.3：Arduino 自动原型会提前引用结构体类型，这里显式前置声明（定义在 RadioStation 结构体之后）
struct RadioStation;
static const RadioStation* radioStationAt(int idx);
void cmdTimeQuery();
void cmdTime(const String& args);
void timeApplyTz();
void timeLocalInit();
void timeKeepTick(uint32_t now);
void timeSaveNow(bool force);
void cmdAnimClear();
void cmdAnimStoreQuery();
void cmdFsQuery();
void cmdOtaQuery();
void cmdOtaCheck();
void cmdOtaUpdate(const String& args);
void cmdOtaUpload(const String& args);
void cmdProfileQuery();
void cmdProfile(const String& args);
void cmdScene(const String& args);
void cmdBootQuery();
void cmdBoot(const String& args);
void cmdWifiScan();
void cmdWifiConnect();
void cmdWifiReset();
void cmdWifiRefresh();
void cmdWifi(const String& args);
void clockResetCountdown();

// ================= 引脚定义 =================
const int MODE_MACRO_PIN   = 8;
const int MODE_GAMEPAD_PIN = 9;
const int LED_MACRO        = 10;
const int LED_GAMEPAD      = 11;
const int BTN_PINS[10]     = {4, 5, 6, 7, 15, 16, 17, 18, 12, 13};
const int BUZZER_PIN       = 21;

// 旋转编码器（5脚：一边3脚=编码器，一边2脚=按键）
const int ENC_CLK_PIN      = 2;   // 编码器 A 相 (CLK)
const int ENC_DT_PIN       = 3;   // 编码器 B 相 (DT)
const int ENC_SW_PIN       = 14;  // 编码器中间按键

// ================= ST7735S TFT（1.8 寸 128x160，8 脚 SPI 模块） =================
// 接线：GND->GND  VCC->3V3  SCL->GPIO39  SDA->GPIO40  RES->GPIO47  DC->GPIO42  CS->GPIO41  BLK->GPIO1
// 以上引脚避开了 GPIO26-37（Flash / Octal PSRAM，N16R8/N8R8 被占用）、GPIO19/20（USB）、
// GPIO0/3/45/46（Strapping）、GPIO43/44（UART0）。
// BLK 直接接 3V3（不需要 PWM 调光）时把 TFT_BL_PIN 改成 -1。
// 不同批次模块的方向/颜色/偏移可能不同，可用下面 5 个宏微调后重新编译。
const int TFT_SCLK_PIN = 39;
const int TFT_MOSI_PIN = 40;
const int TFT_CS_PIN   = 41;
const int TFT_DC_PIN   = 42;
const int TFT_RST_PIN  = 47;
const int TFT_BL_PIN   = 1;    // -1 = 背光不占用 GPIO
#define TFT_ROTATION     1    // 1 = 横屏 160x128；若画面上下颠倒改成 3
#define TFT_INVERT_COLOR 0    // 颜色反相（黑底变白底）时改为 1
#define TFT_RGB_ORDER    1    // 1 = MADCTL RGB（本批 ST7735S 模块需要 1；红蓝互换时在 0/1 间切换）
#define TFT_OFFSET_X     0    // 边缘有花屏/错位时微调（常见 0 或 2）
#define TFT_OFFSET_Y     0    // 常见 0 或 1
const int TFT_WIDTH  = 160;    // 横屏分辨率
const int TFT_HEIGHT = 128;
// v5.2：SPI 写时钟 27MHz -> 40MHz，整屏 40KB 推送从约 12ms 降到约 8ms，动画更流畅。
// 若个别模块杜邦线过长出现花屏，可改回 27000000。
#define TFT_SPI_WRITE_HZ 40000000

// ================= 第二块 ST7735S（同规格 160x128，镜像显示） =================
// 两块屏共用 SPI 总线与大部分控制线，第二块屏新增片选 CS2 与背光 BL2 两个引脚：
//   第二块屏：GND->GND  VCC->3V3  SCL->GPIO39  SDA->GPIO40  RES->GPIO47  DC->GPIO42  CS->GPIO38  BLK->GPIO48
// 说明：
//   - SCLK(39) / MOSI(40) / DC(42) / RST(47) 与屏幕 1 并联；背光默认用独立 GPIO48 做 PWM，和屏幕 1 同步调光。
//     不想调光可把第二块屏 BLK 接 3V3 并把 TFT2_BL_PIN 改成 -1；想和屏幕 1 共用 GPIO1 调光则把 TFT2_BL_PIN 改成 TFT_BL_PIN。
//     v5.10.4：副屏背光默认按主屏亮度的 50% 缩放（NVS dispBright2 / DISP bright2=），避免不同批次副屏过曝。
//   - 第二块屏初始化用 init_without_reset()：ST7735S 初始化指令自带 SWRESET，所以共用 RST 不会复位屏幕 1。
//   - 默认（跟随主屏 / 镜像）：显示内容与屏幕 1 完全一致：开机动画、各页面、菜单、通知 / OTA 浮层、自定义动画帧与离线 GIF 全部镜像。
//   - v5.10.3 副屏常驻：菜单「副屏常驻」或 DISP second=... 可让第二块屏固定显示某一页面（0..7），
//     主屏切页、菜单、通知 / OTA 浮层、秒表 / 倒计时全屏都不影响第二块屏；开机动画期间仍双屏镜像。
//   - 新增引脚 GPIO38 / GPIO48，避开 PSRAM(26-37)、USB(19/20)、UART0(43/44)、Strapping(0/3/45/46)。
//     多数开发板板载 WS2812 RGB 灯接在 GPIO48（部分 v1.1 板接 GPIO38），v5.10.6 起由下方 RGB_LED_* 复用为灯效输出，
//     不再出现复位后常白（见“板载 WS2812 RGB 灯”一节）；板子没有灯或不想用可把 RGB_LED_ENABLE 设为 0 / RGB_LED_PIN 设为 -1。
//   - 设为 0 可恢复单屏行为（v5.10.2 原版）。
#define TFT2_ENABLE       1
const int TFT2_CS_PIN = 38;
const int TFT2_BL_PIN = 48;   // -1 = 第二块屏背光不单独控制（接 3V3 或与屏幕 1 共用 GPIO1）

// ================= 全局对象 =================
USBHIDKeyboard Keyboard;
USBHIDConsumerControl Consumer;
USBHIDGamepad Gamepad;
USBHIDMouse Mouse;
Preferences prefs;

// ================= 屏幕驱动（LovyanGFX） =================
// 两块屏共用同一条 SPI2 总线：只在第一块屏初始化时真正执行 Bus_SPI::init()；
// 第二块屏初始化时跳过，避免再次 SPI.end()/SPI.begin() 影响已初始化的屏幕 1。
class MacroPadSharedBus : public lgfx::Bus_SPI {
  bool _begun = false;
public:
  bool init(void) override {
    if (_begun) return true;
    _begun = true;
    return lgfx::Bus_SPI::init();
  }
};

// 8 脚 ST7735S 模块按 4 线 SPI 接法：SCLK/MOSI/DC/RST/背光由两块屏共用，SPI2_HOST 经 GPIO 矩阵驱动。
// 每块屏各自持有 Panel（独立 CS），但共用同一个 Bus_SPI；LovyanGFX 的 use_lock 会串行化总线访问。
class MacroPadDisplay : public lgfx::LGFX_Device {
  lgfx::Panel_ST7735S _panel;
  lgfx::Light_PWM     _light;
public:
  // bus：两块屏共用的 SPI 总线
  // pin_cs：本屏片选；pin_rst：本屏复位（可与屏幕 1 共用，第二块屏用 init_without_reset 初始化）
  // pin_bl：本屏背光 PWM 引脚；-1 表示不单独控制背光（背光直接接 3V3 或与另一块屏共用同一 GPIO）
  MacroPadDisplay(lgfx::Bus_SPI& bus, int pin_cs, int pin_rst, int pin_bl) {
    {
      auto cfg = bus.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = TFT_SPI_WRITE_HZ;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = TFT_SCLK_PIN;
      cfg.pin_mosi    = TFT_MOSI_PIN;
      cfg.pin_miso    = -1;
      cfg.pin_dc      = TFT_DC_PIN;
      bus.config(cfg);
      _panel.setBus(&bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs          = pin_cs;
      cfg.pin_rst         = pin_rst;
      cfg.pin_busy        = -1;
      cfg.panel_width     = 128;
      cfg.panel_height    = 160;
      cfg.memory_width    = 128;
      cfg.memory_height   = 160;
      cfg.offset_x        = TFT_OFFSET_X;
      cfg.offset_y        = TFT_OFFSET_Y;
      cfg.offset_rotation = 0;
      cfg.readable        = false;
      cfg.invert          = TFT_INVERT_COLOR ? true : false;
      cfg.rgb_order       = TFT_RGB_ORDER ? true : false;
      cfg.dlen_16bit      = false;
      cfg.bus_shared      = false;
      _panel.config(cfg);
    }
    if (pin_bl >= 0) {
      auto cfg = _light.config();
      cfg.pin_bl      = pin_bl;
      cfg.invert      = false;
      cfg.freq        = 12000;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
    setPanel(&_panel);
  }
  // v5.10.12：运行时调整面板级选项（副屏颜色校准用）——invertFlag 为相对默认的反色选择（true = INVON），
  // rgbOrder 为 MADCTL 的 RGB/BGR 顺序；随后重新下发 COLMOD + MADCTL。仅在屏幕初始化完成后调用。
  void applyPanelOptions(bool invertFlag, bool rgbOrder) {
    auto cfg = _panel.config();
    cfg.rgb_order = rgbOrder;
    _panel.config(cfg);
    invertDisplay(invertFlag);
    _panel.setRotation(TFT_ROTATION);
  }
};

MacroPadSharedBus tftBus;   // 屏幕 1 / 屏幕 2 共用同一条 SPI2 总线（只初始化一次）
MacroPadDisplay tft(tftBus, TFT_CS_PIN, TFT_RST_PIN, TFT_BL_PIN);
#if TFT2_ENABLE
MacroPadDisplay tft2(tftBus, TFT2_CS_PIN, TFT_RST_PIN, TFT2_BL_PIN);
#endif
LGFX_Sprite canvas(&tft);
#if TFT2_ENABLE
LGFX_Sprite canvas2(&tft);   // v5.10.3：副屏常驻独立离屏画布（不占主屏画布）
#endif

// ================= 设备锁定 =================
// 网页在连接设备后会自动发送 LOCK 1。
// 锁定期间：按键事件照常上报（网页能显示“哪个键被按下”），
// 但不产生任何 HID 输出，避免测试按键时真的往电脑里打字。
// 锁定状态不写入 NVS，重启后自动解锁。
bool hidLocked = false;


// ================= 数据结构 =================
struct KeyMap {
  uint8_t mods;   // bit0=Ctrl bit1=Shift bit2=Alt bit3=GUI
  uint8_t key;
  char name[64];
};

const uint8_t BUILTIN_ACTION_COUNT = 18;
const uint8_t CUSTOM_MACRO_MAX = 20;
const uint8_t CUSTOM_ACTION_BASE = BUILTIN_ACTION_COUNT;
// v5.11.0：收音机控制动作（播放/暂停 / 播放 / 暂停 / 上一台 / 下一台）。追加在自定义动作（18..37）之后，
// 既有动作编号 0..37 完全不变，旧 NVS 配置里保存的动作值无需迁移即可继续使用。
const uint8_t RADIO_ACTION_BASE = CUSTOM_ACTION_BASE + CUSTOM_MACRO_MAX;   // 38
const uint8_t RADIO_ACTION_COUNT = 5;                                      // 38..42
const uint8_t ACTION_TOTAL_COUNT = RADIO_ACTION_BASE + RADIO_ACTION_COUNT; // 43

struct CustomMacro {
  uint8_t mods;
  uint8_t key;
  bool enabled;
  char name[64];
};

// 串口命令 key=value 对
struct KvPair {
  String key;
  String value;
};

enum Mode {
  MODE_NONE,
  MODE_MACRO,
  MODE_GAMEPAD,
  MODE_NEUTRAL,
  MODE_ERROR
};

Mode currentMode = MODE_NONE;
// v5.7：模式切换弹窗（仅切换时短暂显示，页面内不再常驻模式名）
Mode modeToastMode = MODE_NONE;
uint32_t modeToastUntil = 0;
// v5.8：切页弹窗（页面标题 / 页码只在切换页面时短暂显示，页面内不再常驻标题）
int8_t pageToastPage = -1;
uint32_t pageToastUntil = 0;

int btnAction[10];
KeyMap neutralMap[10];

// NEUTRAL 模式每个按键可以绑定“内置动作 / 自定义快捷键”（与宏模式同一套动作 id）。
// 值为 NEUTRAL_USE_COMBO 时，回落到 neutralMap[].mods/.key 的普通组合键。
const int16_t NEUTRAL_USE_COMBO = -1;
int16_t neutralAction[10];

// 手柄模式：每个实体按键映射到哪个手柄按钮（0..31，-1 = 不映射）
// 默认 0..9，与 v2.0 行为完全一致（K1 -> 按钮 1）。
int16_t gamepadBtnMap[10];

// 编码器当作摇杆/十字键时，只能“点一下”再回中。
// 这里记录一个待复位的轴向脉冲，由 loop 里的定时处理复位，不用 delay。
enum AxisKind : uint8_t { AX_NONE = 0, AX_LEFT_X, AX_RIGHT_X, AX_HAT };
struct AxisPulse {
  AxisKind kind;
  int8_t value;
  uint32_t until;
};
AxisPulse axisPulse = {AX_NONE, 0, 0};

CustomMacro customMacros[CUSTOM_MACRO_MAX];

// 每个模式独立的编码器配置
// 下标: 0=MACRO, 1=GAMEPAD, 2=NEUTRAL
int encActionMode[3]   = {0, 0, 0};      // 0~6
int encSwActionMode[3] = {17, 17, 17};   // 0~17 与宏按键选项相同

unsigned long lastEncChange = 0;

// 编码器硬件状态
volatile int16_t encTransitionAccum = 0;
volatile uint8_t encPrevAB = 0;
const int8_t ENC_TRANSITIONS_PER_DETENT = 4;

uint32_t btnClickCounts[10] = {0};

struct ButtonState {
  bool rawState;
  bool candidateState;
  bool debouncedState;
  bool armedForPress;
  uint8_t stableSamples;
  uint32_t candidateSince;
  uint32_t lastEventTime;
  uint32_t pressGeneration;
  uint32_t dispatchedGeneration;
};

ButtonState btnStates[10];
ButtonState encSwState;

bool lastGamepadState[10] = {false};
// 记录“上一次真正按下的手柄按钮号”。映射可以在按住时被改掉，
// 松开时必须按旧的按钮号发 release，否则会留下卡住的按钮。
int16_t lastGamepadButton[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

// Product-grade button filter.
const uint32_t DEBOUNCE_DELAY = 28;
const uint32_t RELEASE_REARM_MS = 70;
const uint8_t STABLE_SAMPLE_COUNT = 3;
const unsigned long MODE_POLL_INTERVAL = 30;

unsigned long lastModePoll = 0;
Mode pendingMode = MODE_NONE;
uint8_t pendingModeStableReads = 0;
const uint8_t MODE_STABLE_READS_REQUIRED = 2;

// ================= 声音反馈 =================
bool keySoundEnabled = true;
const uint16_t BUZZER_FREQ = 2200;

// ================= 产品级输入引擎 =================
enum AdvancedFlags : uint8_t {
  ADV_DOUBLE = 0x01,
  ADV_LONG   = 0x02
};
const uint32_t DOUBLE_CLICK_WINDOW_MS = 450;
const uint32_t LONG_PRESS_MS = 520;
const uint32_t INPUT_REPEAT_GUARD_MS = 18;

// 按下与释放之间的保持时间。
// 原来是 250us，短于 USB 1ms 帧间隔，两个报文在某些主机上会被合并或丢弃，
// 表现为“偶尔按了没反应”或“按键粘住”。5ms 足够稳，人感觉不到延迟。
const uint32_t HID_HOLD_MS = 5;

int btnDoubleAction[10];
int btnLongAction[10];
uint8_t btnAdvancedFlags[10];

struct AdvancedButtonState {
  bool pressed;
  uint32_t pressTime;
  uint32_t lastReleaseTime;
  uint8_t clickCount;
  bool longTriggered;
  bool waitingDouble;
};
AdvancedButtonState advBtnStates[10];

uint32_t lastActionTime = 0;
uint32_t bootTime = 0;
uint32_t modeChangeCount = 0;
uint32_t lastNvsSaveTime = 0;
bool configDirty = false;

// 前向声明：Arduino IDE 会在第一个函数之前自动插入函数原型，
// 必须先让编译器知道 CoreState，否则 coreStateDefaults/coreStateApply 的原型会报错。
struct CoreState;
struct LunarDateInfo;

// ================= v4.0 屏幕显示状态（v5.0 新增网络页；v5.1 新增游戏模式页） =================
enum DisplayPage : uint8_t {
  DPAGE_STATUS  = 0,   // 设备状态：模式 / 10 键 / 编码器 / 运行时间
  DPAGE_PC      = 1,   // 电脑状态：CPU / 内存 / GPU / 温度 / 网络
  DPAGE_WEATHER = 2,   // 天气：温度 / 中文描述 / 湿度 / 风速 / 最高最低 / 空气质量
  DPAGE_ANIM    = 3,   // 动画：电脑推流 GIF；没有自定义帧时播放内置动画
  DPAGE_NET     = 4,   // 网络信息：WiFi 状态 / SSID / IP / 信号 / NTP 时间 / 天气来源
  DPAGE_GAME    = 5,   // 游戏中心（仅 MODE_GAMEPAD）：DiRT / 欧卡2 / CS2
  DPAGE_MUSIC   = 6,   // v5.4 音乐模式：歌名 / 歌手 / 歌词 / 进度（pc-agent UDP 20780）
  DPAGE_CLOCK   = 7,   // v5.4 时钟模式：4 种样式 + 日期 / 星期 / 农历 / 节假日 / 秒表 / 倒计时
  DPAGE_RADIO   = 8,   // v5.11.0 收音机 FM：WiFi 网络电台 + FM 频率刻度（87.5–108.0MHz）+ 4 套主题 + 后台播放
  DPAGE_TERM    = 9,   // v5.12.0 终端：PC 键盘输入 + 设备屏幕输出（8 行 × 26 列，64 行 RAM 环形缓冲）
  DPAGE_COUNT   = 10
};

struct PcStats {
  bool valid;
  int8_t cpu;          // 0..100，-1 = 未知
  int8_t mem;          // 0..100，-1 = 未知
  int8_t gpu;          // 0..100，-1 = 未知（无独显或未安装 nvidia-smi）
  int16_t cpuTemp;     // 摄氏度，-999 = 未知
  int16_t gpuTemp;     // 摄氏度，-999 = 未知
  uint32_t netUp;      // 上行 KB/s
  uint32_t netDown;    // 下行 KB/s
  uint16_t cpuClock;   // MHz，0 = 未知
  uint32_t lastUpdate; // millis()
};
PcStats pcStats = {false, -1, -1, -1, -999, -999, 0, 0, 0, 0};

struct WeatherInfo {
  bool valid;
  char city[24];       // 显示用城市名（UTF-8）
  char desc[32];       // 中文天气描述（UTF-8，最长约 10 个汉字）
  int16_t temp;
  int16_t tmin;
  int16_t tmax;
  int8_t humidity;     // 0..100，-1 = 未知
  int16_t wind;        // km/h，-1 = 未知
  int16_t aqi;         // 欧洲 AQI，-1 = 未知
  int16_t pm25;        // PM2.5 µg/m³，-1 = 未知
  uint16_t code;       // WMO 天气代码
  char source[6];      // "wifi"（设备在线获取）/ "pc"（pc-agent.py 推送）
  uint32_t lastUpdate; // millis()
};
WeatherInfo weatherInfo = {false, "", "", 0, 0, 0, -1, -1, -1, -1, 0, "", 0};

struct DisplayState {
  DisplayPage page;
  bool autoRotate;
  uint8_t brightness;   // 0..100
  bool dirty;           // 需要尽快重绘当前页
  bool present;         // 屏幕驱动初始化完成
  bool canvasReady;     // 离屏画布分配成功（否则直接画到屏幕）
  bool canvasPsram;     // v5.6.1：离屏画布位于 PSRAM（false = 内部 SRAM，更快）
  uint32_t lastSwitch;  // 上次切页时间（自动轮播用）
  uint32_t lastDraw;    // 上次推屏时间
  DisplayPage lastNormalPage;   // v5.1：上次普通页（0..4）；游戏页只读显示，不写入 NVS dispPage
};
DisplayState disp = {DPAGE_STATUS, false, 80, true, false, false, false, 0, 0, DPAGE_STATUS};

// 有离屏画布时画到 canvas 再一次性推屏，避免闪烁；分配失败则直接画到 tft
lgfx::LovyanGFX* ui = &tft;

// ================= v5.10.3 副屏常驻显示 =================
// secondPage = -1：旧行为，第二块屏镜像主屏（含开机动画 / 菜单 / 弹窗 / 通知）；
// secondPage = 0..7：开机动画结束后第二块屏常驻显示指定页面，不受主屏切页 / 菜单 / 通知 / 秒表倒计时全屏影响。
int8_t   secondPage = -1;              // NVS: dispPage2
const uint8_t TFT2_BRIGHT_DEFAULT = 50; // 副屏背光缩放默认百分比（不同批次 ST7735S 背光亮度差异很大，副屏普遍更亮；实测 50% 与主屏观感一致）
uint8_t  secondBrightPct = TFT2_BRIGHT_DEFAULT; // NVS: dispBright2，0..100：副屏背光 = 主屏 PWM 占空比 × 该百分比
bool     displaySecondActive = false;  // 开机动画结束后才启用常驻模式，开机动画期间仍双屏镜像
bool     secondDirty = true;           // 副屏需要立即重绘（切页 / 切模式 / 刚启动）
uint32_t secondLastDraw = 0;           // 副屏上次重绘时间
uint16_t secondAnimIdx = 0;            // 副屏常驻动画页：离线 GIF 当前帧（主屏不在动画页时由副屏独立播放）
uint32_t secondAnimNextAt = 0;         // 副屏常驻动画页：下一帧目标时间
#if TFT2_ENABLE
bool     canvas2Ready = false;         // 副屏离屏画布分配成功
#endif

// ================= v5.10.12 副屏颜色校准（RGB 增益 + 红蓝互换 + 反色） =================
// 两块 ST7735S 面板来自不同批次时，面板色温 / 白平衡 / 红蓝顺序可能不同，同一帧像素观感颜色不一致。
// 这里只校准副屏（tft2），主屏保持不变：
//   secondToneR/G/B：RGB 三通道增益 50..150%（默认 100 = 关闭），通过查表逐像素作用于推给副屏的整帧；
//   secondSwap：红蓝互换（MADCTL RGB <-> BGR，面板红蓝反了时打开）；
//   secondInvert：反色（INVON/INVOFF，黑白颠倒时打开）。
// NVS: dispTone（R | G<<8 | B<<16，默认 0x646464）、dispRgb2、dispInv2。
uint8_t secondToneR = 100;
uint8_t secondToneG = 100;
uint8_t secondToneB = 100;
bool    secondSwap = false;
bool    secondInvert = false;
#if TFT2_ENABLE
static uint8_t secondToneLutR[32];
static uint8_t secondToneLutG[64];
static uint8_t secondToneLutB[32];
static bool    secondToneLutReady = false;
static uint8_t* secondToneBuf = nullptr;   // 40KB：校准后的副屏整帧（优先 PSRAM，displayInit 分配）
static uint16_t* secondToneMap = nullptr;  // 128KB：16 位整像素校准查表（PSRAM；无 PSRAM 时退回逐像素计算）

static inline bool secondToneActive() {
  return secondToneR != 100 || secondToneG != 100 || secondToneB != 100;
}

static void secondToneBuildLut() {
  for (int i = 0; i < 32; i++) {
    int v = (i * (int)secondToneR + 50) / 100;
    if (v > 31) v = 31;
    secondToneLutR[i] = (uint8_t)v;
  }
  for (int i = 0; i < 64; i++) {
    int v = (i * (int)secondToneG + 50) / 100;
    if (v > 63) v = 63;
    secondToneLutG[i] = (uint8_t)v;
  }
  for (int i = 0; i < 32; i++) {
    int v = (i * (int)secondToneB + 50) / 100;
    if (v > 31) v = 31;
    secondToneLutB[i] = (uint8_t)v;
  }
  if (secondToneMap) {
    // 16 位整像素查表（下标 = 内存中按小端读出的 uint16：hi | lo<<8，与画布 / 动画帧字节序一致）；
    // 仅在校准参数变化时重建一次，推帧热路径只剩「读像素 → 查表 → 写像素」，避免逐像素位移 / 三次查表拖慢动画。
    for (uint32_t v = 0; v < 65536UL; v++) {
      const uint8_t hi = (uint8_t)(v & 0xFF);
      const uint8_t lo = (uint8_t)(v >> 8);
      const uint8_t gr = secondToneLutG[((hi & 7) << 3) | (lo >> 5)];
      const uint8_t nhi = (uint8_t)((secondToneLutR[(hi >> 3) & 0x1F] << 3) | (gr >> 3));
      const uint8_t nlo = (uint8_t)(((gr & 7) << 5) | secondToneLutB[lo & 0x1F]);
      secondToneMap[v] = (uint16_t)(nhi | (nlo << 8));
    }
  }
  secondToneLutReady = true;
}

// src / dst 均为 ST7735S 大端 RGB565 字节流（每像素 [高字节, 低字节]）：
// LGFX 16 位离屏画布（swap565_t 缓冲区）与动画帧（animFrameBuf / animStoreCache）都是该格式。
static void secondToneApply(const void* src, void* dst, size_t pixels) {
  const uint16_t* s = reinterpret_cast<const uint16_t*>(src);
  uint16_t* d = reinterpret_cast<uint16_t*>(dst);
  if (secondToneMap) {
    const uint16_t* map = secondToneMap;
    size_t i = 0;
    for (; i + 3 < pixels; i += 4) {
      d[i]     = map[s[i]];
      d[i + 1] = map[s[i + 1]];
      d[i + 2] = map[s[i + 2]];
      d[i + 3] = map[s[i + 3]];
    }
    for (; i < pixels; i++) d[i] = map[s[i]];
    return;
  }
  const uint8_t* lr = secondToneLutR;
  const uint8_t* lg = secondToneLutG;
  const uint8_t* lb = secondToneLutB;
  for (size_t i = 0; i < pixels; i++) {
    const uint16_t v = s[i];
    const uint8_t hi = (uint8_t)(v & 0xFF);
    const uint8_t lo = (uint8_t)(v >> 8);
    const uint8_t r = (hi >> 3) & 0x1F;
    const uint8_t g = (uint8_t)(((hi & 7) << 3) | (lo >> 5));
    const uint8_t b = lo & 0x1F;
    const uint8_t gr = lg[g];
    const uint8_t nhi = (uint8_t)((lr[r] << 3) | (gr >> 3));
    const uint8_t nlo = (uint8_t)(((gr & 7) << 5) | lb[b]);
    d[i] = (uint16_t)(nhi | (nlo << 8));
  }
}

// 把整帧（画布缓冲区 / 动画帧，大端 RGB565）按副屏校准推给 tft2；未启用校准或缓冲分配失败时原样推送。
static void secondTonePush(const void* src) {
  if (!src) return;
  if (!secondToneActive() || !secondToneBuf) {
    tft2.setSwapBytes(false);
    tft2.pushImage(0, 0, TFT_WIDTH, TFT_HEIGHT, reinterpret_cast<const uint16_t*>(src));
    return;
  }
  if (!secondToneLutReady) secondToneBuildLut();
  secondToneApply(src, secondToneBuf, (size_t)TFT_WIDTH * TFT_HEIGHT);
  tft2.setSwapBytes(false);
  tft2.pushImage(0, 0, TFT_WIDTH, TFT_HEIGHT, reinterpret_cast<const uint16_t*>(secondToneBuf));
}
#endif

// ================= v5.0 网络 / 系统设置（NVS: macropad 命名空间） =================
// 以下键由 USB 配置工具（WIFI 命令）或屏幕系统菜单写入，上电自动恢复：
//   wifiOn / wifiSsid / wifiPass / wxOn / wxCity / wxLat / wxLon / wxInterval / tz / ledOn / bootStyle
bool     wifiOn          = true;      // WiFi 总开关
String   wifiSsid        = "";        // 已保存的 SSID（空 = 尚未配置）
String   wifiPass        = "";        // 已保存的密码（不会通过串口回传）
bool     wxOn            = true;      // 在线天气开关（WiFi 连接后自动获取）
String   wxCity          = "";        // 城市名（显示用；未填经纬度时用于地理编码）
String   wxLat           = "";        // 纬度（可选，填了就不再地理编码）
String   wxLon           = "";        // 经度（可选）
int      wxInterval      = 15;        // 天气刷新间隔（分钟，5..120）
String   tzRule          = "CST-8";   // POSIX TZ 规则，默认 UTC+8
bool     ledEnabled      = true;      // 两颗模式 LED 指示灯
// v5.8.2：开机动画固定保留；bootStyle 选择画面风格（旧 NVS 键 bootAnim 不再使用）
struct BootBeep { uint16_t at, freq, dur; };
const uint8_t BOOT_STYLE_COUNT = 4;
uint8_t  bootStyle       = 0;         // NVS bootStyle：0 经典霓虹 / 1 极简脉冲 / 2 终端启动 / 3 像素方块
const char* bootStyleNameCn(int style);
const char* bootStyleShortCn(int style);
char     usbSerial[24]   = "MP-000000000000";

// v5.8.2 看门狗 / 重启诊断 / 安全启动
const uint32_t LOOP_WDT_TIMEOUT_MS = 15000;   // 主循环看门狗超时（毫秒）
const uint32_t CRASH_STREAK_SAFE_MODE = 3;    // 连续异常重启达到该次数 → 本次安全启动（跳过 WiFi）
const uint32_t STABLE_RESET_MS = 60000;       // 稳定运行 60 秒后清零连续异常计数
const char* resetReasonStr = "unknown";
uint32_t bootCount     = 0;           // NVS bootCount：累计启动次数
uint32_t crashStreak   = 0;           // NVS crashStreak：连续异常重启次数
bool     safeModeBoot  = false;       // 本次为安全启动（不初始化 WiFi，保证 HID 可用）
bool     bootStableMarked = false;    // 是否已在本次启动稳定运行后清零异常计数

enum WifiState : uint8_t { WS_OFF = 0, WS_CONNECTING, WS_CONNECTED, WS_FAILED };
WifiState wifiState = WS_OFF;
bool     wifiEverConnected = false; // 本次上电是否成功连上过（用于区分“未配置”与“连接中”）
uint32_t wifiStateSince    = 0;     // 进入当前状态的时间
uint32_t wifiRetryAt       = 0;     // 下次尝试连接的时间
uint32_t wifiAttemptAt     = 0;     // WiFi.begin() 时间（连接超时判定）
uint32_t wifiConnects      = 0;     // 成功连接次数（诊断用）
uint32_t wifiFailures      = 0;
uint32_t wifiDisconnects   = 0;
bool     wifiReconnectReq  = false; // 配置变更后下一次 wifiTick 立即重连

// 在线天气（Open-Meteo，设备端直接请求，无需 API Key）
uint32_t wxNextDueAt       = 0;     // 下次自动刷新时间
bool     wxForceRefresh    = false; // 手动刷新请求（菜单“立即刷新天气”/ WIFI refresh）
uint32_t wxLastAttemptAt   = 0;     // 上次请求时间
uint32_t wxLastOkAt        = 0;     // 上次成功时间
uint32_t wxFetchCount      = 0;
uint32_t wxFailCount       = 0;
int      wxLastHttpCode    = 0;
char     wxLastError[32]   = "";
uint32_t wxConfigGeneration = 1;    // 位置 / 凭据变化时递增，用于丢弃过期的异步结果
// v5.8.2：天气 HTTP 在独立 FreeRTOS 任务中执行；主循环仅投递请求并应用结果（wxMutex 保护共享区）
struct WxRequest {
  String city;
  String lat;
  String lon;
};
struct WxGeoCache {
  uint32_t generation;
  bool resolved;
  float lat;
  float lon;
};
struct WxFetchResult {
  bool ok;
  int httpCode;
  char err[32];
  char city[24];
  char desc[32];
  int16_t temp;
  int16_t tmin;
  int16_t tmax;
  int8_t humidity;
  int16_t wind;
  int16_t aqi;
  int16_t pm25;
  uint16_t code;
};
TaskHandle_t wxTaskHandle = nullptr;
SemaphoreHandle_t wxMutex = nullptr;
WxRequest wxReqSnapshot;
uint32_t wxReqGeneration = 0;
WxFetchResult wxResult;
uint32_t wxResultGeneration = 0;
bool wxPendingReady = false;
bool wxBusy = false;
uint32_t wxTaskCreateFailedAt = 0;
int      wxLastHttpCodeWorker = 0;  // 仅天气任务写；主循环在应用结果时读取
// v5.4/v5.8：天气页面样式（0 晴空卡片 / 1 动态天空 / 2 气象仪表 / 3 雷达回波）
const uint8_t WEATHER_STYLE_COUNT = 4;
uint8_t  weatherStyle      = 0;       // NVS wxStyle
const char* weatherStyleNameCn(int style);
// v5.10.0：电脑状态页面样式（0 经典三卡 / 1 环形仪表 / 2 极简大字 / 3 赛博条带）与网络信息页面样式（0 经典卡片 / 1 信号仪表 / 2 数据面板 / 3 极简条带）
const uint8_t PC_STYLE_COUNT = 9;   // 0..3 旧样式 + 4 持续加速 / 5 简易监控 / 6 绿进而生 / 7 赛博 / 8 黑客脑机
const uint8_t NET_STYLE_COUNT = 4;
uint8_t  pcStyle = 0;                 // NVS pcStyle
uint8_t  netStyle = 0;                // NVS netStyle
const char* pcStyleNameCn(int style);
const char* netStyleNameCn(int style);
// 屏幕系统菜单状态机：常态 / 主菜单(含页面快捷设置) / 子页面选择 / 数值编辑 / 确认框 / v5.5 动态屏保选择器 /
// v5.10.0 时钟多媒体中心 / 游戏专属设置
enum UiMode : uint8_t { UI_NORMAL = 0, UI_MENU, UI_PAGE_SELECT, UI_EDIT, UI_CONFIRM, UI_ANIM_PICK, UI_CLOCK_HUB, UI_GAME_SETTINGS, UI_SECOND_SELECT };
UiMode   uiMode = UI_NORMAL;
int8_t   menuIndex = 0;        // 主菜单当前选中项（快捷模式下为 quickItems 的下标）
int8_t   menuTop = 0;          // 主菜单列表顶部项（滚动窗口）
int8_t   clockHubIdx = 0;      // v5.10.0：时钟多媒体中心游标（0 秒表 / 1 倒计时 / 2 时钟设置 / 3 全部设置）
int8_t   gameSetIdx = 0;       // v5.10.0：游戏设置游标（0=仪表样式，1..=参数显隐）
int8_t   gameSetTop = 0;       // v5.10.0：游戏设置滚动窗口顶部
int8_t   menuPageIdx = 0;      // 子页面选择游标（页面编号 0..7）
int8_t   menuPageReturn = 0;   // 从子页面返回时恢复的主菜单游标
int8_t   menuSecondIdx = 0;    // v5.10.3：副屏常驻选择游标（0=跟随主屏，1..8=页面 0..7）
int8_t   menuSecondReturn = 0; // v5.10.3：从副屏常驻选择返回时恢复的主菜单游标
int8_t   confirmIdx = 1;       // 恢复出厂确认框：0=确认 1=取消（默认取消）
int      editOldValue = 0;     // 进入编辑前的值（长按取消时恢复）
char     menuToast[32] = "";   // 菜单底部临时提示
uint32_t menuToastUntil = 0;
bool     menuNeedsRedraw = true;
// v5.5：页面专属快捷设置（长按当前模式直接进入）与动态屏保选择器
bool     quickMenuMode = false; // UI_MENU 时 true=页面快捷设置，false=完整系统菜单
uint8_t  quickPage = 0;         // 快捷设置所属页面
uint8_t  quickItems[20];        // 快捷设置的菜单项 ID（MenuItem 或 MI_MORE）
int8_t   quickCount = 0;
int8_t   animPickIdx = 0;       // 动态屏保选择器游标 0..14
bool     animPickReturnMenu = false; // 选择器返回目标：true=完整菜单，false=回到屏保页面
int8_t   animPickReturnIdx = 0; // 从完整菜单进入时记住返回项

void menuOpen();
void quickOpen(int page);
void clockHubOpen();
void gameSettingsOpen();
void animPickerOpen(bool fromMenu);
void menuRotate(int dir);
void menuShortPress();
void menuLongPress();
void wifiSetState(WifiState st, uint32_t now);
void weatherRequestRefresh();
void weatherTick(uint32_t now);
void weatherTaskStart();
void wifiTick(uint32_t now);
void applyModeLeds();
void loadSystemSettings();
void saveNetSettings();
void watchdogInit();
void watchdogFeed();
void resetDiagInit();
// v5.1：页面可用性（游戏页仅手柄模式）、切页与编码器双击 / 游戏 UDP
bool pageAllowedForCurrentMode(int page);
int  nextAllowedPage(int page, int delta);
void displaySetPage(int page, bool persist, bool announce);
void displaySetSecondPage(int page, bool persist, bool announce);
void displaySyncModeChange(Mode oldMode, Mode newMode);
void cycleDisplayPage(int delta, bool persist, bool announce);
void gameUdpStart();
void gameUdpStop();
void gameTick(uint32_t now);
void processEncoderSwitchPending(uint32_t now);
bool gameSelTelemetryFresh(uint8_t sel, uint32_t now);
void gameSelectSet(int sel, bool persist, bool announce);
void gameCycleSel(int delta);
void gameExitToNormalPage();
void cmdAnim(const String& args);
void cmdClock(const String& args);
void cmdClockQuery();
void cmdMusic(const String& args);
void cmdMusicQuery();
void cmdWeatherStyle(const String& args);
void showModeToast(Mode m);
void showPageToast(int page);
void clockToolsTick(uint32_t now);
void musicTick(uint32_t now);
const char* clockStyleShortCn(int style);
void clockToggleStopwatch();
void clockResetStopwatch();
void clockToggleCountdown();
void clockSetCountdownMinutes(int minutes);
void clockSetCountdownSeconds(uint16_t seconds);
void clockAlarmStart(uint32_t now, bool force);
void clockAlarmStop();
const char* clockStyleNameCn(int style);
static void formatMMSS(uint32_t sec, char* out, size_t n, bool withTenths);
static void drawThickArc(int cx, int cy, int rOuter, int rInner, float aStart, float aEnd, uint16_t col);

// 二进制动画推帧协议：文本命令 ANIMSTREAM 收到 OK 后进入二进制模式，电脑发送
//   [0xA5][0x5A][0x01][160*128*2 字节 RGB565 大端像素，逐行]   一帧
//   [0xA5][0x5A][0x00]                                         结束并回到文本协议
const uint8_t  ANIM_SYNC0 = 0xA5;
const uint8_t  ANIM_SYNC1 = 0x5A;
const uint8_t  ANIM_OP_FRAME = 0x01;
const uint8_t  ANIM_OP_END   = 0x00;
const size_t   ANIM_FRAME_BYTES = (size_t)TFT_WIDTH * TFT_HEIGHT * 2;   // 40960
const uint32_t ANIM_STREAM_TIMEOUT_MS = 3000;   // 超过 3 秒没有新字节就退出推流模式
const uint32_t ANIM_STREAM_ACK_CHUNK  = 4096;   // v5.10.11：ack=1 流控下每收到 4096 字节负载回一行 ANIMACK
const uint32_t DISPLAY_AUTO_ROTATE_MS = 8000;   // 自动轮播间隔
const uint8_t  DISPLAY_ANIM_FPS = 30;           // 内置动画帧率（30 fps，每帧由程序实时计算重绘）
const uint32_t MODE_TOAST_MS = 1600;            // v5.7：模式切换弹窗显示时长
const uint32_t PAGE_TOAST_MS = 1500;            // v5.8：切页弹窗显示时长
const uint32_t ENC_SW_LONG_PRESS_MS = 650;      // 编码器按键长按阈值：常态打开系统菜单，菜单内返回/取消
const uint32_t ENC_SW_DOUBLE_CLICK_MS = 520;    // v5.1：常态下两次短按的间隔窗口（窗口内第二下 = 双击切页；单按动作延后窗口执行）

// ================= v5.1 游戏模式：DiRT Rally 2.0 UDP 遥测 + 等待启动动画 =================
const uint16_t GAME_UDP_PORT = 20778;               // DiRT Rally 2.0 UDP 遥测端口（与桌面项目一致）
const uint32_t GAME_TELEMETRY_TIMEOUT_MS = 2500;    // 超过该时间没有遥测包就回到“等待游戏启动”动画
const uint32_t GAME_TRANSITION_MS = 420;            // 等待动画 / 仪表盘之间的划入切换时长

// 与 DiRT Rally 2.0 UDP 遥测包前缀布局一致（同桌面项目「尘埃拉力显示档位和速度」的 DiRTRally2UDP 结构）
struct DiRTRally2UDP {
  float total_time;
  float lap_time;
  float lap_distance;
  float total_distance;
  float x, y, z;
  float speed;
  float xv, yv, zv;
  float xr, yr, zr;
  float roll, pitch, yaw;
  float suspension_position[4];
  float suspension_velocity[4];
  float wheel_patch_speed[4];
  float throttle;
  float steer;
  float brake;
  float clutch;
  float gear;
  float gforce_lateral;
  float gforce_longitudinal;
  float current_lap;
  float rpm;
};
WiFiUDP gameUdp;
bool gameUdpRunning = false;
DiRTRally2UDP gameTelemetry = {};
byte gamePacketBuf[512];
bool gameHasTelemetry = false;
uint32_t gameLastPacketAt = 0;
float gameRoadOffset = 16.0f;   // 等待动画的道路滚动偏移（0..20）

// ================= v5.3 游戏中心：DiRT Rally 2.0 / 欧卡2 (ETS2) / CS2 =================
// 游戏页（DPAGE_GAME）可由编码器双击在三个游戏间切换（保存在 NVS gameSel）；
// 长按编码器退出游戏页，回到最近一次普通页（disp.lastNormalPage）。
enum GameSel : uint8_t {
  GAME_SEL_DIRT = 0,
  GAME_SEL_ETS2 = 1,
  GAME_SEL_CS2  = 2,
  GAME_SEL_COUNT = 3
};
const uint16_t PCGAME_UDP_PORT = 20779;       // pc-agent 转发的 ETS2 / CS2 遥测（UDP，WiFi）
const uint8_t  PCGAME_MAGIC0 = 0x4D;          // 'M'
const uint8_t  PCGAME_MAGIC1 = 0x50;          // 'P'
const uint8_t  PCGAME_VERSION = 1;
const uint8_t  PCGAME_TYPE_ETS2 = 1;
const uint8_t  PCGAME_TYPE_CS2  = 2;
const uint32_t GAME_ETS2_TIMEOUT_MS = 3000;   // 超过该时间没有有效 ETS2 遥测就回到等待动画
const uint32_t GAME_CS2_TIMEOUT_MS  = 3000;
const uint32_t GAME_BRIDGE_TIMEOUT_MS = 3000; // pc-agent 心跳（含 inactive 包）超时
// pc-agent 发来的 ETS2 遥测（固定 48 字节，小端）
struct __attribute__((packed)) PcGameEts2Packet {
  uint8_t magic0, magic1, version, type;
  uint8_t flags;          // bit0 active, bit1 paused, bit2 cruiseOn, bit3 engineOn
  int8_t  gear;           // displayed gear（负值倒档，0 空档）
  uint8_t reserved0, reserved1;
  float speedKmh;
  float rpm;
  float rpmMax;
  float fuel;
  float fuelCapacity;
  float navDistance;      // 剩余距离（米）
  float navTime;          // 剩余时间（秒）
  float navSpeedLimit;    // 限速（km/h）
  float cruiseSpeedKmh;
  int16_t restMinutes;    // 距离需要休息的分钟数（<=0 表示未知 / 不需要）
  uint16_t reserved2;
};
// pc-agent 发来的 CS2 GSI 遥测（固定 36 字节，小端）
struct __attribute__((packed)) PcGameCs2Packet {
  uint8_t magic0, magic1, version, type;
  uint8_t flags;          // bit0 active, bit1 alive, bit2 helmet, bit3 defuseKit, bit4 bombPlanted, bit5 bombDefusing, bit6 teamT
  uint8_t health, armor, ammoClip, ammoReserve;
  uint8_t kills, deaths, assists, scoreCT, scoreT, roundPhase, reserved0;   // roundPhase: 1=freeze 2=live 3=over 4=warmup
  uint16_t roundTimeSec;  // 剩余秒数（0xFFFF = 未知）
  uint16_t money;
  char weapon[16];        // ASCII，0 结尾
};
WiFiUDP pcGameUdp;
bool pcGameUdpRunning = false;
uint8_t gameSel = GAME_SEL_DIRT;
PcGameEts2Packet ets2Telemetry = {};
bool ets2HasTelemetry = false;
uint32_t ets2LastPacketAt = 0;
uint32_t ets2BridgeAt = 0;
PcGameCs2Packet cs2Telemetry = {};
bool cs2HasTelemetry = false;
uint32_t cs2LastPacketAt = 0;
uint32_t cs2BridgeAt = 0;

const uint8_t GAME_GAUGE_STYLE_COUNT = 3;   // v5.10.0：每个游戏 3 套仪表样式
const uint8_t GAME_PARAM_MAX = 7;           // v5.10.0：每个游戏最多 7 个可显隐参数
uint8_t gameStyle[3] = {0, 0, 0};        // NVS gStyle0..2
uint8_t gameVis[3] = {0x0F, 0x7F, 0x7F}; // NVS gVis0..2：bit=1 显示
const char* gameGaugeStyleNameCn(int style) {
  switch (style) {
    case 1: return "大字聚焦";
    case 2: return "赛博条带";
    default: return "经典仪表";
  }
}
static uint8_t gameParamCount(uint8_t g) { return (g == 0) ? 4 : 7; }
static const char* gameParamLabelCn(uint8_t g, uint8_t bit) {
  if (g == 0) {
    static const char* L[4] = {"车速", "档位", "转速", "刹车/油门"};
    return (bit < 4) ? L[bit] : "";
  }
  if (g == 1) {
    static const char* L[7] = {"车速", "档位", "转速", "油量", "限速/定速", "导航", "休息"};
    return (bit < 7) ? L[bit] : "";
  }
  static const char* L[7] = {"生命/护甲", "弹药", "武器", "击杀统计", "金钱", "回合/比分", "C4 状态"};
  return (bit < 7) ? L[bit] : "";
}
static bool gameShow(uint8_t g, uint8_t bit) {
  if (g >= 3) g = 0;
  return (gameVis[g] & (uint8_t)(1u << bit)) != 0;
}

// ================= v5.3/v5.5/v5.7 内置动画预设（15 个） =================
const uint8_t ANIM_BUILTIN_COUNT = 15;
uint8_t animPreset = 0;   // NVS: animPreset（0..14）
const char* animPresetNameCn(int p);
const char* animPresetShortCn(int p);
static uint16_t animPresetAccent(int p);

// ================= v5.4 音乐模式（pc-agent → UDP 20780） =================
const uint16_t MUSIC_UDP_PORT = 20780;
const uint8_t  MUSIC_MAGIC0 = 0x4D;   // 'M'
const uint8_t  MUSIC_MAGIC1 = 0x55;   // 'U'
const uint8_t  MUSIC_PACKET_VERSION = 2;   // v5.6：追加 16 段音频频谱 / 电平 / 节拍 / 音频标志
const uint8_t  MUSIC_BAND_COUNT = 16;
const uint32_t MUSIC_TIMEOUT_MS = 3500;
const uint32_t MUSIC_BRIDGE_TIMEOUT_MS = 3500;
struct __attribute__((packed)) MusicPacket {
  uint8_t magic0, magic1, version, type;
  uint8_t flags;          // bit0 active, bit1 playing
  uint8_t reserved0;
  uint16_t progressSec;
  uint16_t durationSec;
  uint16_t reserved1;
  char title[48];
  char artist[32];
  char lyricPrev[72];
  char lyricCur[72];
  char lyricNext[72];
  // v5.6 追加（version 2；旧版 version 1 包读取时这些字段为 0）
  uint8_t spectrum[MUSIC_BAND_COUNT];   // 16 段对数频谱 0..255（45Hz..14kHz）
  uint8_t level;          // 整体电平 0..255
  uint8_t beat;           // 低频节拍脉冲 0..255
  uint8_t audioActive;    // 1 = pc-agent 已启用 WASAPI 系统音频回环捕获
  uint8_t audioReserved;
  uint8_t reserved2[2];
};
WiFiUDP musicUdp;
bool musicUdpRunning = false;
MusicPacket musicTelemetry = {};
bool musicHasTelemetry = false;
uint32_t musicLastPacketAt = 0;
uint32_t musicBridgeAt = 0;
uint16_t musicProgressSecAt = 0;
bool musicBridgeWarned = false;
bool musicAudioActive = false;
// v5.6：设备端 25fps 频谱平滑（快起慢落）与峰值帽
float musicSpecSmooth[MUSIC_BAND_COUNT] = {};
float musicSpecPeak[MUSIC_BAND_COUNT] = {};
float musicLevelSmooth = 0.0f;
float musicBeatSmooth = 0.0f;
uint32_t musicVisualLastAt = 0;
// v5.5/v5.8/v5.10：音乐播放器样式（0 流光唱片 / 1 沉浸歌词 / 2 霓虹电台 / 3 频谱舞台 / 4 复古磁带 / 5 声波星球 / 6 极光律动 / 7 黑胶特写 / 8 歌词卡片）
const uint8_t MUSIC_STYLE_COUNT = 23;   // 0..8 旧样式 + 9 复古卡片 / 10 复古磁带(新) / 11 宇宙星神 / 12 模拟声呐 / 13 绿野仙踪 / 14 调节器 / 15 赛博点整 / 16 赛博频段 / 17 RETRO MIX / 18 STARLIGHT / 19 WAVE MODE / 20 MUSIC MODE / 21 RADIO MODE / 22 DJ MIX
uint8_t musicStyle = 0;   // NVS musicStyle
uint8_t musicVis = 0x3F;  // NVS musicVis：bit0 歌名 / bit1 歌手 / bit2 歌词 / bit3 进度 / bit4 频谱 / bit5 时间
const char* musicStyleNameCn(int style);
enum MusicVisBit : uint8_t { MV_TITLE = 0, MV_ARTIST, MV_LYRICS, MV_PROGRESS, MV_SPECTRUM, MV_TIMES };
static bool musicShow(uint8_t bit) { return (musicVis & (uint8_t)(1u << bit)) != 0; }

// ================= v5.10.6 板载 WS2812 RGB 灯 =================
// 复位后常白的根因：旧固件没有任何 RGB 代码，而第二块屏背光默认用 GPIO48 的 12kHz PWM 调光
//   （LovyanGFX Light_PWM → ledcAttach(pin, 12000, 9) 自动通道）。12kHz 的高电平脉冲（约 33~42µs）
//   会被 WS2812 当成连续的数据“1”位，24 个周期（2ms）后锁存为全白；之后每个 PWM 周期低电平只有
//   ~40µs（< 280µs 复位时间），灯珠既不复位也收不到新的 24bit 帧 → 一直白亮，只有断电才灭（随后又白）。
// 修复：把共用引脚改挂到 LEDC 通道 7 / 1kHz / 9bit（独立定时器，主屏背光 12kHz 与蜂鸣器 tone 不受影响），
//   并把副屏背光占空比限制在 ≤70%（低电平 ≥300µs > WS2812 复位 280µs）：平时 1kHz PWM 每个周期都会把灯珠
//   复位，永远不会累积出白色帧；只有主动发帧的 ~35µs 内才把引脚临时切到 GPIO 位翻转（24bit GRB，1.3µs/bit），
//   发完拉低 320µs 锁存再切回 LEDC 背光。与副屏 CS（GPIO38）共用的板子：发帧前拉低 320µs、发完拉低 320µs
//   再恢复 CS 空闲高；独立 GPIO 直接推挽输出。开机先发一帧黑，清掉复位瞬间可能锁存的白色。
// 灯效：常态按 rgbMode 显示（熄灭 / 常亮 / 呼吸 / 呼吸换色 / 闪烁 / 彩虹 / 彩色闪烁）；
//   当 rgbMusic 开启且主板音乐正在播放、pc-agent 回环音频有效（MUSIC? audioActive=true）时自动切换为
//   音乐律动：色相随电平加速旋转 + 节拍跳色，亮度随电平 / 节拍 / 节拍闪光变化；暂停 / 无音频恢复常态灯效。
// NVS 键：rgbMode / rgbColor / rgbBright / rgbMusic；串口 RGB? / RGB ...；菜单「RGB 灯效 / RGB 音乐律动 / RGB 亮度 / RGB 颜色」。
#define RGB_LED_ENABLE 1
#define RGB_LED_PIN    48    // 48=与副屏背光 TFT2_BL_PIN 共用（默认）；38=与副屏 CS TFT2_CS_PIN 共用（v1.1 板）；-1=关闭
enum RgbMode : uint8_t {
  RGB_OFF = 0,          // 熄灭（含音乐律动）
  RGB_SOLID,            // 常亮（rgbColor）
  RGB_BREATH,           // 呼吸（rgbColor 明暗渐变）
  RGB_BREATH_COLOR,     // 呼吸换色（呼吸同时色相循环，从 rgbColor 起）
  RGB_BLINK,            // 闪烁（rgbColor 0.8s 周期）
  RGB_RAINBOW,          // 彩虹（色相循环）
  RGB_COLOR_BLINK       // 彩色闪烁（每次闪烁换色）
};
const uint8_t RGB_MODE_COUNT = 7;
const uint32_t RGB_DEFAULT_COLOR = 0x00A8FFUL;   // 默认天蓝 #00A8FF
const uint8_t  RGB_DEFAULT_BRIGHT = 30;          // 默认亮度 30%（不刺眼）
const uint8_t  RGB_BL_MAX_LEVEL = 178;           // 背光共用时副屏背光最大 8bit 亮度：占空比 357/512 ≈ 70%，低电平 303µs
uint8_t  rgbMode = RGB_BREATH_COLOR;    // NVS rgbMode
uint32_t rgbColor = RGB_DEFAULT_COLOR;  // NVS rgbColor：0xRRGGBB
uint8_t  rgbBright = RGB_DEFAULT_BRIGHT; // NVS rgbBright：0..100
bool     rgbMusic = true;               // NVS rgbMusic：音乐播放时跟随律动
uint32_t rgbLastOut = 0;                // 最近一次发出的 0xRRGGBB
bool     rgbLastOutValid = false;
uint32_t rgbNextSendAt = 0;             // 帧间隔节流（最高约 33fps）
uint32_t rgbEffectAt = 0;               // 常态灯效起始时刻（切换灯效 / 颜色时重置）
float    rgbHuePhase = 0.0f;            // 音乐律动色相累计（度）
float    rgbFlash = 0.0f;               // 节拍闪光 0..1（快速衰减）
float    rgbBeatPrev = 0.0f;
uint32_t rgbLastTickAt = 0;
const uint32_t RGB_FRAME_INTERVAL_MS = 30;   // 每帧会让副屏背光低 ~0.65ms，33fps 兼顾流畅与亮度

const char* rgbModeNameCn(int mode) {
  switch (mode) {
    case RGB_OFF:          return "熄灭";
    case RGB_SOLID:        return "常亮";
    case RGB_BREATH:       return "呼吸";
    case RGB_BREATH_COLOR: return "呼吸换色";
    case RGB_BLINK:        return "闪烁";
    case RGB_RAINBOW:      return "彩虹";
    case RGB_COLOR_BLINK:  return "彩色闪烁";
    default:               return "熄灭";
  }
}

static uint32_t rgbHsvToRgb(float h, float s, float v) {
  h = fmodf(h, 360.0f);
  if (h < 0.0f) h += 360.0f;
  if (s < 0.0f) s = 0.0f;
  if (s > 1.0f) s = 1.0f;
  if (v < 0.0f) v = 0.0f;
  if (v > 1.0f) v = 1.0f;
  const float c = v * s;
  const float hp = h / 60.0f;
  const float x = c * (1.0f - fabsf(hp - 2.0f * floorf(hp * 0.5f) - 1.0f));
  float r = 0.0f, g = 0.0f, b = 0.0f;
  switch ((int)hp) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
  }
  const float m = v - c;
  uint32_t R = (uint32_t)((r + m) * 255.0f + 0.5f);
  uint32_t G = (uint32_t)((g + m) * 255.0f + 0.5f);
  uint32_t B = (uint32_t)((b + m) * 255.0f + 0.5f);
  if (R > 255) R = 255;
  if (G > 255) G = 255;
  if (B > 255) B = 255;
  return (R << 16) | (G << 8) | B;
}

// 取 0xRRGGBB 的色相（0..360）；白色 / 灰色无饱和色相时按冷色 200° 处理
static float rgbColorHue(uint32_t rgb) {
  const float r = (float)((rgb >> 16) & 0xFF) / 255.0f;
  const float g = (float)((rgb >> 8) & 0xFF) / 255.0f;
  const float b = (float)(rgb & 0xFF) / 255.0f;
  const float mx = fmaxf(r, fmaxf(g, b));
  const float mn = fminf(r, fminf(g, b));
  const float d = mx - mn;
  if (d < 1e-5f) return 200.0f;
  float h;
  if (mx == r) h = 60.0f * fmodf((g - b) / d, 6.0f);
  else if (mx == g) h = 60.0f * ((b - r) / d + 2.0f);
  else h = 60.0f * ((r - g) / d + 4.0f);
  if (h < 0.0f) h += 360.0f;
  return h;
}

// 菜单「RGB 颜色」循环的预设色：天蓝 → 蓝 → 紫 → 品红 → 玫红 → 红 → 橙红 → 橙 → 琥珀 → 黄 → 青绿 → 青 → 白
static const uint32_t RGB_PRESET_COLORS[] = {
  0x00A8FFUL, 0x0044FFUL, 0x7A00FFUL, 0xC800FFUL, 0xFF00AAUL, 0xFF0044UL,
  0xFF2200UL, 0xFF6600UL, 0xFFA500UL, 0xFFE000UL, 0x00E676UL, 0x00FFD5UL, 0xFFFFFFUL
};
static uint32_t rgbNextPresetColor(uint32_t cur) {
  const int n = (int)(sizeof(RGB_PRESET_COLORS) / sizeof(RGB_PRESET_COLORS[0]));
  for (int i = 0; i < n; i++) {
    if (RGB_PRESET_COLORS[i] == cur) return RGB_PRESET_COLORS[(i + 1) % n];
  }
  return RGB_PRESET_COLORS[0];
}

// 保存 RGB 设置到 NVS；resetEffect=true 时重置灯效相位（切换灯效 / 颜色），并强制下一帧立即重发
static void rgbApplySettings(bool resetEffect) {
  prefs.putUChar("rgbMode", rgbMode);
  prefs.putUInt("rgbColor", rgbColor);
  prefs.putUChar("rgbBright", rgbBright);
  prefs.putBool("rgbMusic", rgbMusic);
  if (resetEffect) {
    rgbEffectAt = millis();
    rgbHuePhase = 0.0f;
    rgbFlash = 0.0f;
    rgbBeatPrev = 0.0f;
  }
  rgbLastOutValid = false;
  rgbNextSendAt = 0;
}

#if RGB_LED_ENABLE && (RGB_LED_PIN >= 0)
static portMUX_TYPE rgbMux = portMUX_INITIALIZER_UNLOCKED;
// WS2812B / WS2812B-V5 兼容位时序（CPU 240MHz）：0 码 400ns 高 + 900ns 低，1 码 700ns 高 + 600ns 低，周期 1.3µs
const uint32_t RGB_CYC_T0H = 96;
const uint32_t RGB_CYC_T0L = 216;
const uint32_t RGB_CYC_T1H = 168;
const uint32_t RGB_CYC_T1L = 144;

static inline bool rgbShareTft2Bl() {
#if TFT2_ENABLE
  return (TFT2_BL_PIN >= 0) && (RGB_LED_PIN == TFT2_BL_PIN);
#else
  return false;
#endif
}
static inline bool rgbShareTft2Cs() {
#if TFT2_ENABLE
  return (TFT2_CS_PIN >= 0) && (RGB_LED_PIN == TFT2_CS_PIN);
#else
  return false;
#endif
}

static inline void rgbPinWrite(bool high) {
#if RGB_LED_PIN < 32
  if (high) GPIO.out_w1ts = (1UL << RGB_LED_PIN);
  else      GPIO.out_w1tc = (1UL << RGB_LED_PIN);
#else
  if (high) GPIO.out1_w1ts.val = (1UL << (RGB_LED_PIN - 32));
  else      GPIO.out1_w1tc.val = (1UL << (RGB_LED_PIN - 32));
#endif
}

// 发送 1bit：t0 为位起始周期计数（同一帧内按周期累加，避免逐位累积误差）
static inline void rgbSendBit(uint32_t& t0, bool one) {
  const uint32_t th = one ? RGB_CYC_T1H : RGB_CYC_T0H;
  rgbPinWrite(true);
  while ((uint32_t)(esp_cpu_get_cycle_count() - t0) < th) {}
  rgbPinWrite(false);
  t0 += th + (one ? RGB_CYC_T1L : RGB_CYC_T0L);
  while ((int32_t)(esp_cpu_get_cycle_count() - t0) < 0) {}
}

static void rgbSendFrame(uint8_t r, uint8_t g, uint8_t b) {
  const bool blMode = rgbShareTft2Bl();
  const bool csMode = rgbShareTft2Cs();
  rgbPinWrite(false);   // 先把 GPIO 输出锁存写低，复用时切过去不会出现高毛刺
  if (blMode) {
    // 背光共用：把引脚从 LEDC 通道 7 切到普通 GPIO 输出（输出使能保持）
    esp_rom_gpio_connect_out_signal(RGB_LED_PIN, SIG_GPIO_OUT_IDX, false, false);
  }
  // 起始复位：拉低 ≥ 320µs（复位灯珠，同时清掉背光 PWM / CS 上可能残留的半帧）
  delayMicroseconds(320);
  portENTER_CRITICAL(&rgbMux);
  uint32_t t0 = (uint32_t)esp_cpu_get_cycle_count();
  const uint8_t grb[3] = {g, r, b};   // WS2812 顺序：G → R → B，高位在前
  for (int i = 0; i < 3; i++) {
    const uint8_t v = grb[i];
    for (int k = 7; k >= 0; k--) rgbSendBit(t0, (v >> k) & 1);
  }
  rgbPinWrite(false);
  portEXIT_CRITICAL(&rgbMux);
  // 帧结束保持低 ≥ 320µs：WS2812 在下降沿后 280µs 内锁存数据
  delayMicroseconds(320);
  if (blMode) {
    // 切回 LEDC 通道 7（S3 低电平通道 7 的输出信号 = LEDC_LS_SIG_OUT0_IDX + 7），背光 PWM 继续
    esp_rom_gpio_connect_out_signal(RGB_LED_PIN, LEDC_LS_SIG_OUT0_IDX + 7, false, false);
  } else if (csMode) {
    rgbPinWrite(true);   // 副屏 CS 空闲高
  }
  rgbLastOut = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
  rgbLastOutValid = true;
}

// 在 displayInit() 末尾调用：接管 / 复用引脚、开机黑帧清掉白色
void rgbInit() {
  rgbLastOutValid = false;
  rgbNextSendAt = 0;
  rgbEffectAt = millis();
  rgbLastTickAt = 0;
  rgbHuePhase = 0.0f;
  rgbFlash = 0.0f;
  rgbBeatPrev = 0.0f;
  if (rgbShareTft2Bl()) {
    // 关键修复：副屏背光从 12kHz 自动通道改到通道 7 / 1kHz（独立定时器 1）；
    // 主屏背光（GPIO1）仍在原通道 / 定时器 0，蜂鸣器 tone 用自动通道 1 / 定时器 2，互不干扰。
    ledcDetach(RGB_LED_PIN);
    pinMode(RGB_LED_PIN, OUTPUT);
    digitalWrite(RGB_LED_PIN, LOW);
    if (!ledcAttachChannel(RGB_LED_PIN, 1000, 9, 7)) {
      Serial.println("[RGB] LEDC channel 7 attach failed, fallback to plain GPIO");
    }
  } else if (rgbShareTft2Cs()) {
    pinMode(RGB_LED_PIN, OUTPUT);
    digitalWrite(RGB_LED_PIN, HIGH);   // 副屏 CS 空闲高
  } else {
    pinMode(RGB_LED_PIN, OUTPUT);
    digitalWrite(RGB_LED_PIN, LOW);
  }
  // 开机黑帧：清掉复位瞬间灯珠可能锁存的白色（随后 loop 里的 rgbTick 开始跑灯效）
  rgbSendFrame(0, 0, 0);
  Serial.printf("[RGB] WS2812 GPIO%d (%s), mode=%u (%s), bright=%u, music=%d\n",
                (int)RGB_LED_PIN,
                rgbShareTft2Bl() ? "shared with TFT2 backlight, 1kHz LEDC ch7" : (rgbShareTft2Cs() ? "shared with TFT2 CS" : "dedicated GPIO"),
                (unsigned)rgbMode, rgbModeNameCn(rgbMode), (unsigned)rgbBright, rgbMusic ? 1 : 0);
}

// 主循环调用（musicTick 之后）：更新灯效 → 颜色有变化才发帧（≤ 约 33fps）
void rgbTick(uint32_t now) {
  // 与音乐页共用同一组平滑值；放在这里保证不在音乐页时 RGB 也能跟上电平 / 节拍
  musicAnimateVisuals(now);
  uint32_t dms = rgbLastTickAt ? (uint32_t)(now - rgbLastTickAt) : 16U;
  rgbLastTickAt = now;
  if (dms > 100U) dms = 100U;
  const float dt = (float)dms * 0.001f;

  const bool fresh = musicHasTelemetry && (uint32_t)(now - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  const bool musicPlaying = fresh && (musicTelemetry.flags & 0x02) && musicAudioActive;
  const bool enabled = (rgbMode != RGB_OFF) && (rgbBright > 0);
  const bool musicNow = enabled && rgbMusic && musicPlaying;

  // 节拍闪光：beat 平滑值上升沿触发，约 90ms 衰减
  const float beat = musicBeatSmooth / 255.0f;
  if (beat > 0.35f && beat > rgbBeatPrev + 0.05f) rgbFlash = 1.0f;
  rgbBeatPrev = beat;
  rgbFlash *= expf(-dt / 0.09f);
  if (rgbFlash < 0.01f) rgbFlash = 0.0f;

  uint32_t color = 0;
  float v = 0.0f;
  const float base = (float)rgbBright / 100.0f;
  if (!enabled) {
    color = 0; v = 0.0f;
  } else if (musicNow) {
    const float level = musicLevelSmooth / 255.0f;
    // 色相以用户设定颜色为基准：电平越高转得越快，节拍闪光时跳 +120° 形成明显切色
    rgbHuePhase += dt * (35.0f + 300.0f * level);
    const float hue = rgbColorHue(rgbColor) + rgbHuePhase + ((rgbFlash > 0.55f) ? 120.0f : 0.0f);
    color = rgbHsvToRgb(hue, 1.0f, 1.0f);
    v = base * (0.55f + 0.50f * level + 0.35f * beat + 0.40f * rgbFlash);
    if (v > 1.0f) v = 1.0f;
  } else {
    const float t = (float)(uint32_t)(now - rgbEffectAt) * 0.001f;
    const float breathe = 0.5f - 0.5f * cosf(t * (6.2831853f / 3.2f));   // 3.2s 一次呼吸（0→1→0）
    switch (rgbMode) {
      case RGB_SOLID:
        color = rgbColor; v = base;
        break;
      case RGB_BREATH:
        color = rgbColor; v = base * (0.06f + 0.94f * breathe);
        break;
      case RGB_BREATH_COLOR:
        // 呼吸的同时色相缓慢走一圈（12s / 圈），从当前设定颜色起
        color = rgbHsvToRgb(rgbColorHue(rgbColor) + t * 30.0f, 1.0f, 1.0f);
        v = base * (0.06f + 0.94f * breathe);
        break;
      case RGB_BLINK:
        // 0.8s 周期：亮 0.4s / 灭 0.4s
        color = rgbColor;
        v = base * (fmodf(t, 0.8f) < 0.4f ? 1.0f : 0.0f);
        break;
      case RGB_RAINBOW:
        // 6s 转一圈彩虹
        color = rgbHsvToRgb(t * 60.0f, 1.0f, 1.0f);
        v = base;
        break;
      case RGB_COLOR_BLINK: {
        // 0.8s 周期：亮 0.4s / 暗 0.4s，每次闪烁换下一个色相（+40°）
        const uint32_t step = (uint32_t)(t / 0.8f);
        color = rgbHsvToRgb(rgbColorHue(rgbColor) + (float)(step % 9U) * 40.0f, 1.0f, 1.0f);
        v = base * ((t - (float)step * 0.8f) < 0.4f ? 1.0f : 0.04f);
        break;
      }
      default:
        color = 0; v = 0.0f;
        break;
    }
  }

  uint8_t r = 0, g = 0, b = 0;
  if (enabled) {
    r = (uint8_t)(((color >> 16) & 0xFF) * v + 0.5f);
    g = (uint8_t)(((color >> 8) & 0xFF) * v + 0.5f);
    b = (uint8_t)((color & 0xFF) * v + 0.5f);
  }

  if ((int32_t)(now - rgbNextSendAt) < 0) return;
  if (rgbLastOutValid) {
    const int dr = abs((int)r - (int)((rgbLastOut >> 16) & 0xFF));
    const int dg = abs((int)g - (int)((rgbLastOut >> 8) & 0xFF));
    const int db = abs((int)b - (int)(rgbLastOut & 0xFF));
    if (dr <= 1 && dg <= 1 && db <= 1) return;   // 与上一帧几乎一样：跳过，少打断副屏背光
  }
  rgbSendFrame(r, g, b);
  rgbNextSendAt = now + RGB_FRAME_INTERVAL_MS;
}
#else
void rgbInit() {}
void rgbTick(uint32_t now) { (void)now; }
#endif

// ================= v5.4/v5.8/v5.8.1 时钟模式（样式 / 日历样式 / 秒表 / 倒计时 / 报警 / 农历） =================
const uint8_t CLOCK_STYLE_COUNT = 20;  // 0..6 旧表盘 + 7 便利贴 / 8 冷色调 / 9 喜庆节日 / 10 复古电子表 / 11 太空人一 / 12 太空人二 / 13 巨型月亮 / 14 绿色竹林 / 15 绿色调 / 16 赛博朋克 / 17 青黄色调 / 18 黑白调 / 19 任务时钟
uint8_t clockStyle = 0;        // NVS clockStyle 0..19
bool clockBeep = true;         // NVS clockBeep：计时蜂鸣（秒表滴答 + 倒计时滴答）
// v5.8.1：倒计时支持分秒设定（1 秒..3 小时，默认 5 分钟）、4 种动画、6 种结束报警音
const uint8_t COUNTDOWN_STYLE_COUNT = 7;   // 0..3 旧动画 + 4 宇航员一 / 5 宇航员二 / 6 宇航员三
const uint8_t STOPWATCH_STYLE_COUNT = 4;   // 0 经典秒表 + 1 宇航员一 / 2 宇航员二 / 3 宇航员三
const uint8_t ALARM_SOUND_COUNT = 6;
const uint8_t CLOCK_INFO_STYLE_COUNT = 5;
struct CdAlarmNote { uint16_t freq; uint16_t dur; uint16_t gap; };
const uint32_t CD_ALARM_MAX_MS = 60000UL;   // 报警最长持续 1 分钟（可随时手动关闭）
uint16_t cdSetSec = 300;       // NVS cdSec：倒计时设定总秒数（1..10800）
uint8_t countdownStyle = 0;    // NVS cdStyle：0 沙漏 / 1 霓虹光环 / 2 翻页大字 / 3 心跳警报 / 4..6 宇航员一/二/三
uint8_t stopwatchStyle = 0;    // NVS swStyle：0 经典秒表 / 1..3 宇航员一/二/三
uint8_t alarmSound = 0;        // NVS cdAlarm：0 滴嘟警报 / 1 警车警报 / 2 卡农 / 3 致爱丽丝 / 4 欢乐颂 / 5 小星星
bool cdAlarmEnabled = true;    // NVS cdAlarmOn：倒计时结束报警开关（独立于计时蜂鸣）
uint8_t clockInfoStyle = 0;    // NVS clockInfo：0 跟随表盘 / 1 经典卡片 / 2 霓虹胶囊 / 3 翻页贴纸 / 4 极简文字
const char* countdownStyleNameCn(int style);
const char* stopwatchStyleNameCn(int style);
const char* alarmSoundNameCn(int sound);
const char* clockInfoStyleNameCn(int style);
bool swRunning = false;
uint32_t swAccumMs = 0;        // 秒表累计毫秒
bool cdRunning = false;
uint32_t cdRemainMs = 300UL * 1000UL;   // 倒计时剩余毫秒
uint32_t clockLastTickMs = 0;
uint32_t swLastBeepSec = 0xFFFFFFFFUL;
uint32_t cdLastBeepSec = 0xFFFFFFFFUL;
uint32_t cdFinishedAt = 0;
// 倒计时结束报警（非阻塞音序器，最多 60s，手动关闭或超时自动关闭）
bool cdAlarmActive = false;
uint32_t cdAlarmStartedAt = 0;
uint32_t cdAlarmNextAt = 0;
uint16_t cdAlarmNoteIdx = 0;
uint32_t cdAlarmNotesPlayed = 0;
// 倒计时滴答脉冲（最后 10 秒双/三连滴）
uint8_t cdTickPulsesLeft = 0;
uint32_t cdTickNextAt = 0;
uint16_t cdTickFreq = 2400;
uint16_t cdTickDur = 45;
uint16_t cdTickGap = 90;
// 菜单编辑状态：倒计时分/秒双字段
uint8_t editField = 0;
uint16_t editMinPart = 0;
uint16_t editSecPart = 0;
uint32_t editOldRemainMs = 0;
// v5.5：时钟页独立工具界面（0=时钟表盘，1=秒表，2=倒计时），单击暂停/继续，长按退回时钟表盘
uint8_t clockToolView = 0;
const char* clockStyleNameCn(int style);
static void drawMusicPage(uint32_t now);
static void drawClockPage(uint32_t now);
static void drawClockStopwatchScreen(uint32_t now);
static void drawClockCountdownScreen(uint32_t now);
void clockEnterTool(int view);
void clockExitTool();
void clockToolShortPress();
void handleNormalLongPress();

enum AnimParseState : uint8_t {
  ANIM_WAIT_SYNC0 = 0,
  ANIM_WAIT_SYNC1 = 1,
  ANIM_WAIT_OP    = 2,
  ANIM_PAYLOAD    = 3
};
uint8_t* animFrameBuf = nullptr;
uint8_t* animRxBuf = nullptr;       // v5.10.0：独立接收缓冲，收满整帧后再切换为显示帧
bool animHasFrame = false;          // 缓冲里有完整的自定义帧（ANIMCLEAR 清除）
bool animFrameDirty = false;        // 刚收到新帧，等待推到屏幕
bool animStreamAck = false;         // v5.10.11：ANIMSTREAM ack=1 应用层流控（每 4096B 负载回 ANIMACK）
bool animStreamActive = false;      // 当前处于二进制推帧模式
AnimParseState animParseState = ANIM_WAIT_SYNC0;
uint32_t animPayloadRead = 0;
uint32_t animLastByteAt = 0;
uint32_t animFramesReceived = 0;
uint32_t animFramesDropped = 0;

// ================= v5.9.0 存储 / OTA / 情景配置 / 桌面助手 =================
// ---- LittleFS 离线动画存储 ----
bool fsReady = false;
const char* FS_ANIM_PATH    = "/anim/custom.anim";
const char* FS_ANIM_TMP     = "/anim/tmp.anim";
const char* FS_PROFILE_DIR  = "/profiles";
const char* FS_SCENE_PATH   = "/profiles/scenes.txt";
const char* FS_TODO_PATH    = "/assistant/todo.txt";
const uint32_t ANIM_STORE_MAGIC = 0x3141504DUL;   // 字节序 'M''P''A''1'
struct AnimStoreHeader {
  uint32_t magic;
  uint16_t fps;
  uint16_t frames;
  uint32_t frameBytes;
  uint32_t reserved;
};
const uint16_t ANIM_STORE_MAX_FRAMES = 60;        // 60 × 40976 ≈ 2.4MB < 2.625MB
bool animStoredActive = false;
uint16_t animStoredFrames = 0;
uint16_t animStoredFps = 10;
uint16_t animStorePlayIdx = 0;
uint32_t animStoreNextAt = 0;
// v5.10.11：动画来源偏好（NVS animSrc：1=优先使用离线动图，0=使用内置动画；旧版本无此键时默认 1）
bool animUseStored = true;
bool animSaveMode = false;
File animSaveFile;
uint16_t animSaveFrames = 0;
uint16_t animSaveFps = 10;
bool animStoredMetaValid = false;
// v5.9.2：离线动画整段缓存到 PSRAM（最多 60 帧 × 40960B ≈ 2.4MB），播放时直接推帧，
// 不再每帧 LittleFS open + seek + read 40KB（实测每帧读 Flash 约 25ms，叠加帧间隔后拖慢并抖动）
uint8_t* animStoreCache = nullptr;
uint16_t animStoreCacheFrames = 0;
bool animStoreCacheTried = false;
// v5.9.2：保存到设备时先把收到的帧缓存在 PSRAM（最多 2.4MB），END 时一次写入 LittleFS，
// 上传期间主循环不再被 Flash 写入阻塞（之前逐帧写 Flash 阻塞 100~800ms，接收队列溢出 → 只存下一半帧）
uint8_t* animSaveBuf = nullptr;
uint16_t animSaveBufFrames = 0;

// ---- OTA 无线升级 ----
enum OtaState : uint8_t { OTA_IDLE = 0, OTA_CHECKING, OTA_DOWNLOADING, OTA_DONE, OTA_ERROR };
volatile OtaState otaState = OTA_IDLE;
volatile int otaProgress = 0;
char otaMsg[96] = "";
char otaTargetTag[24] = "";
TaskHandle_t otaTaskHandle = nullptr;
uint32_t otaDoneAt = 0;
uint32_t otaErrorAt = 0;
// v5.13.0：串口本地上传 OTA（不需要 WiFi：配置工具把应用 .bin 分块经 USB 串口发给设备）
bool otaUpActive = false;
size_t otaUpTotal = 0;
size_t otaUpWritten = 0;
uint32_t otaUpLastAt = 0;
const uint32_t OTA_UP_TIMEOUT_MS = 30000;
const size_t OTA_UP_CHUNK_MAX = 128;   // 单条 OTA upload data 最多 128 字节（256 hex 字符）
const char* OTA_BASE_PAGES = "https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/firmware/";
const char* OTA_BASE_RAW   = "https://raw.githubusercontent.com/LittleWhite-TT/ESP32-s3-link/firmware-dist/firmware/";

// ---- 情景配置 Profiles / Scenes ----
const uint8_t PROFILE_NAME_MAX = 20;
const uint8_t PROFILE_MAX = 12;
const uint8_t SCENE_MAX = 16;
const uint32_t PROFILE_MAGIC = 0x3146504DUL;      // 'M''P''F''1'
char activeProfile[24] = "";
char sceneCurrent[48] = "";
struct SceneRule { char match[32]; char profile[24]; };
SceneRule sceneRules[SCENE_MAX];
uint8_t sceneRuleCount = 0;
bool sceneEnabled = true;

// ---- 桌面助手（HTTP 服务 + 通知 / 番茄钟 / 待办） ----
WebServer assistantWeb(80);
bool assistantStarted = false;
bool assistantRoutesRegistered = false;
bool assistantWifiPrev = false;
char assistantNotice[160] = "";
uint32_t assistantNoticeUntil = 0;
uint32_t assistantNoticeStart = 0;
uint32_t assistantNoticeDurMs = 4000;
uint32_t assistantNoticeLastDraw = 0;
const uint32_t ASSISTANT_SLIDE_IN_MS = 220;
const uint32_t ASSISTANT_SLIDE_OUT_MS = 180;
bool assistantPomoRunning = false;
bool assistantPomoPaused = false;
uint8_t assistantPomoPhase = 0;                   // 0 专注 / 1 休息
uint32_t assistantPomoRemainMs = 0;
uint32_t assistantPomoLastTick = 0;
uint16_t assistantPomoWorkMin = 25;
uint16_t assistantPomoBreakMin = 5;
char assistantPomoLabel[40] = "专注";
const uint8_t ASSISTANT_TODO_MAX = 20;
const uint8_t ASSISTANT_TODO_LEN = 96;
char assistantTodoText[ASSISTANT_TODO_MAX][ASSISTANT_TODO_LEN];
bool assistantTodoDone[ASSISTANT_TODO_MAX];
uint8_t assistantTodoCount = 0;
uint32_t assistantLastOverlayDraw = 0;
uint32_t assistantLastOtaDraw = 0;

// 编码器中间按键：短按执行配置动作 / 确认；长按进入屏幕系统菜单 / 菜单内返回取消；v5.1 双击切换显示页面
bool encSwHeld = false;
bool encSwLongFired = false;
uint32_t encSwPressAt = 0;
bool encSwSecondClick = false;       // 本次按下是双击的第二下
bool encSwAlarmSilenced = false;     // v5.8.1：本次编码器按键仅用于关闭倒计时报警
bool encSwSinglePending = false;     // 第一下短按已松开，等待连击窗口结束再执行原配置动作
uint32_t encSwSingleAt = 0;          // 最近一次短按松开的时刻
int8_t encSwSingleMode = -1;         // 第一下按下时所在的模式（执行动作时用）
uint8_t encSwClickCount = 0;         // v5.10.0：连续短按次数（1/2/3 连击）

const int ACTION_NONE = 17;   // 无动作：固定为 17（不随新增收音机动作改变，旧配置中 17 = 关闭）

void initAdvancedStates() {
  for (int i = 0; i < 10; i++) {
    btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = ACTION_NONE;
    btnAdvancedFlags[i] = 0;
    neutralAction[i] = NEUTRAL_USE_COMBO;
    advBtnStates[i] = {false, 0, 0, 0, false, false};
  }
}

// Forward declarations
int modeIndex(Mode mode);
const char* modeName(Mode mode);
void updateMode(bool force = false);
void saveCoreConfigNVS();
void saveNeutralConfigNVS();
void saveCustomConfigNVS();

// ================= 串口发送队列 =================
// 不直接 Serial.print，避免大段 JSON 阻塞按键扫描，
// 同时保证事件日志和配置响应不会互相插行。
static const size_t TX_CAP = 10240;   // v5.11.0：INFO? 追加 radioStations / radioStyles 后 JSON 约 5.8KB，从 6144 扩到 10240
static char txBuf[TX_CAP];
static size_t txHead = 0;
static size_t txTail = 0;

static size_t txUsed() { return (txHead + TX_CAP - txTail) % TX_CAP; }
static size_t txFree() { return TX_CAP - 1 - txUsed(); }

static void txPush(char c) {
  txBuf[txHead] = c;
  txHead = (txHead + 1) % TX_CAP;
}

// 配置响应：尽可能保证送达
static void txLine(const String& s) {
  if (s.length() + 1 > txFree()) return;
  for (size_t i = 0; i < s.length(); i++) txPush(s.charAt(i));
  txPush('\n');
}

// 事件日志（按键/模式提示）：低优先级，给配置响应留出空间
static void txEvent(const String& s) {
  if (s.length() + 1 + 3200 > txFree()) return;
  txLine(s);
}

static void txEventf(const char* fmt, ...) {
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  txEvent(String(buf));
}

static void txJson(const String& json) { txLine(String("JSON:") + json); }
static void txOk() { txLine("OK"); }
static void txErr(const char* msg) { txLine(String("ERR:") + msg); }

// ================= v5.11.0 收音机 FM（WiFi 网络电台 + FM 频率刻度；仅合法 FM 广播频段 87.5–108.0MHz） =================
// ESP32-S3 无射频硬件：收音机模式由 pc-agent 拉取合法公开网络电台流并通过电脑默认音响播放（WinRT MediaPlayer）；
// 设备端提供 FM 调谐刻度（87.5–108.0MHz，步进 0.1MHz，严格限制在合法 FM 广播频段内）、14 个北京地区真实 FM 频率映射的
// 公开网络电台表、4 套主题界面与后台播放状态；电台音频的 16 段频谱 / 电平 / 节拍由 pc-agent WASAPI 回环采集后经
// UDP 20780 原音乐遥测包回传，驱动收音机主题、音乐中心 23 套样式与 RGB 音乐律动。
const uint8_t  RADIO_STYLE_COUNT = 4;      // 0 经典调频 / 1 复古收音机 / 2 霓虹电台 / 3 极简大字
const uint16_t RADIO_FREQ_MIN_X10 = 875;   // 87.5 MHz（合法 FM 广播频段下限）
const uint16_t RADIO_FREQ_MAX_X10 = 1080;  // 108.0 MHz（合法 FM 广播频段上限）
const uint16_t RADIO_FREQ_DEFAULT_X10 = 1061;
const uint8_t  RADIO_VOL_DEFAULT = 80;
struct RadioStation {
  uint16_t freqX10;        // 频率 ×10（876 = 87.6MHz）
  const char* name;        // 中文台名（UTF-8）
  const char* url;         // 公开网络电台流地址（pc-agent 用 Windows MediaPlayer 播放）
};
// v5.11.3：全国 32 个地区电台总表（RADIO_REGIONS 按地区顺序记录起始下标与数量；各地区内按频率升序；地区 0 北京 14 台保持不变）
// 地区顺序：0 北京、1 全国（央广 / 国广）、2..31 天津 / 河北 / 山西 / 内蒙古 / 辽宁 / 吉林 / 黑龙江 / 上海 / 江苏 / 浙江 /
// 安徽 / 福建 / 江西 / 山东 / 河南 / 湖北 / 湖南 / 广东 / 广西 / 海南 / 重庆 / 四川 / 贵州 / 云南 / 西藏 / 陕西 / 甘肃 / 青海 / 宁夏 / 新疆
static const RadioStation RADIO_STATIONS[] = {
  // ---- 0 北京 (14) ----
  {  876, "北京文艺广播", "https://brtv-radiolive.rbc.cn/alive/fm876.m3u8" },
  {  900, "音乐之声", "https://ngcdn001.cnr.cn/live/yyzs/index.m3u8" },
  {  905, "环球资讯广播", "http://sk.cri.cn/905.m3u8" },
  {  945, "北京新闻广播", "https://brtv-radiolive.rbc.cn/alive/fm945.m3u8" },
  {  966, "经济之声", "https://ngcdn001.cnr.cn/live/jjzs/index.m3u8" },
  {  974, "北京音乐广播", "https://brtv-radiolive.rbc.cn/alive/fm974.m3u8" },
  {  996, "中国交通广播", "https://ngcdn001.cnr.cn/live/gsgljtgb/index.m3u8" },
  { 1006, "京津冀之声", "https://brtv-radiolive.rbc.cn/alive/fm1006.m3u8" },
  { 1018, "经典音乐广播", "https://ngcdn001.cnr.cn/live/dszs/index.m3u8" },
  { 1039, "北京交通广播", "https://brtv-radiolive.rbc.cn/alive/fm1039.m3u8" },
  { 1044, "老年之声", "https://ngcdn001.cnr.cn/live/lnzs/index.m3u8" },
  { 1061, "中国之声", "https://ngcdn001.cnr.cn/live/zgzs/index.m3u8" },
  { 1066, "文艺之声", "https://ngcdn001.cnr.cn/live/wyzs/index.m3u8" },
  { 1073, "北京城市广播", "https://brtv-radiolive.rbc.cn/alive/fm1073.m3u8" },
  // ---- 1 全国 (8) ----
  {  900, "音乐之声", "https://ngcdn001.cnr.cn/live/yyzs/index.m3u8" },
  {  905, "环球资讯广播", "https://sk.cri.cn/905.m3u8" },
  {  966, "经济之声", "https://ngcdn001.cnr.cn/live/jjzs/index.m3u8" },
  {  996, "中国交通广播", "https://ngcdn001.cnr.cn/live/gsgljtgb/index.m3u8" },
  { 1018, "经典音乐广播", "https://ngcdn001.cnr.cn/live/dszs/index.m3u8" },
  { 1044, "老年之声", "https://ngcdn001.cnr.cn/live/lnzs/index.m3u8" },
  { 1061, "中国之声", "https://ngcdn001.cnr.cn/live/zgzs/index.m3u8" },
  { 1066, "文艺之声", "https://ngcdn001.cnr.cn/live/wyzs/index.m3u8" },
  // ---- 2 天津 (5) ----
  {  972, "天津新闻广播", "https://lhttp.qingting.fm/live/5022134/64k.mp3" },
  { 1001, "滨海综合广播", "https://traffic.jbh.tjbh.com/live/FM100.1/playlist.m3u8" },
  { 1005, "滨海音乐广播", "https://traffic.jbh.tjbh.com/live/FM100.5/playlist.m3u8" },
  { 1014, "天津经济广播", "https://lhttp.qtfm.cn/live/15318227/64k.mp3" },
  { 1017, "滨海文艺广播", "https://traffic.jbh.tjbh.com/live/FM101.7/playlist.m3u8" },
  // ---- 3 河北 (16) ----
  {  882, "石家庄新闻广播", "https://live.xmcdn.com/live/502/64.m3u8" },
  {  888, "河北生活广播", "https://radio.pull.hebtv.com/live/hebshzx.m3u8" },
  {  891, "秦皇岛综合广播", "https://live.xmcdn.com/live/1114/64.m3u8" },
  {  907, "河北文艺广播", "https://radio.pull.hebtv.com/live/hebwy.m3u8" },
  {  937, "保定新闻广播", "https://live.xmcdn.com/live/516/64.m3u8" },
  {  946, "石家庄交通广播", "https://live.xmcdn.com/live/505/64.m3u8" },
  {  961, "衡水文艺广播", "https://ls-hw.qtfm.cn/live/5021857/64k.m3u8" },
  {  964, "保定经典964", "https://ls.qingting.fm/live/2227017.m3u8" },
  {  973, "秦皇岛体育音乐广播", "https://live.xmcdn.com/live/522/64.m3u8" },
  {  981, "河北农民广播", "https://radio.pull.hebtv.com/live/hebnczx.m3u8" },
  {  986, "张家口986音乐广播", "https://ls-hw.qtfm.cn/live/5021801/64k.m3u8" },
  {  992, "河北交通广播", "https://ls.qingting.fm/live/1646.m3u8" },
  { 1003, "河北旅游文化广播", "https://radio.pull.hebtv.com/live/hebly.m3u8" },
  { 1024, "河北音乐广播", "https://live.xmcdn.com/live/494/64.m3u8" },
  { 1029, "河北汽车音乐台", "https://radio.pull.hebtv.com/live/hebqcyy.m3u8" },
  { 1067, "石家庄音乐广播", "https://live.xmcdn.com/live/504/64.m3u8" },
  // ---- 4 山西 (14) ----
  {  880, "山西交通频道", "https://live.xmcdn.com/live/885/64.m3u8" },
  {  886, "山西故事广播", "https://live.xmcdn.com/live/1669/64.m3u8" },
  {  898, "晋城新闻综合广播", "https://ls.qingting.fm/live/1188.m3u8" },
  {  904, "山西综合广播", "https://live.xmcdn.com/live/893/64.m3u8" },
  {  912, "太原新闻广播", "https://live.xmcdn.com/live/888/64.m3u8" },
  {  932, "运城新闻综合广播", "https://live.xmcdn.com/live/1252/64.m3u8" },
  {  935, "晋城交通音乐广播", "https://live.xmcdn.com/live/897/64.m3u8" },
  {  940, "山西音乐广播", "https://live.xmcdn.com/live/886/64.m3u8" },
  {  949, "长治交通文艺广播", "https://live.xmcdn.com/live/1445/64.m3u8" },
  {  958, "山西经济广播", "https://live.xmcdn.com/live/891/64.m3u8" },
  { 1015, "山西文艺广播", "https://live.xmcdn.com/live/887/64.m3u8" },
  { 1019, "运城交通文艺广播", "https://live.xmcdn.com/live/1251/64.m3u8" },
  { 1026, "太原音乐广播", "https://ls.qingting.fm/live/1185.m3u8" },
  { 1044, "太原私家车Radio", "https://ls.qingting.fm/live/4018.m3u8" },
  // ---- 5 内蒙古 (11) ----
  {  892, "包头交通广播", "https://ls-hw.qtfm.cn/live/1890.m3u8" },
  {  929, "呼和浩特新闻综合广播", "https://ls.qingting.fm/live/2218711.m3u8" },
  {  949, "包头新闻综合广播", "https://ls-hw.qtfm.cn/live/1889.m3u8" },
  {  950, "内蒙古新闻广播", "https://lhttp.qtfm.cn/live/1883/64k.mp3" },
  {  963, "内蒙古音乐之声", "http://lhttp.qingting.fm/live/1886/64k.mp3" },
  { 1001, "包头汽车音乐广播", "https://lhttp.qtfm.cn/live/1892/64k.mp3" },
  { 1008, "鄂尔多斯文体交通广播", "https://live.xmcdn.com/live/1089/64.m3u8" },
  { 1050, "内蒙古草原之声", "https://lhttp.qingting.fm/live/20973/64k.mp3" },
  { 1056, "内蒙古交通之声", "https://lhttp-hw.qtfm.cn/live/1884/64k.mp3" },
  { 1059, "包头蒙语广播", "https://ls-hw.qtfm.cn/live/1891.m3u8" },
  { 1074, "呼和浩特交通广播", "https://ls.qingting.fm/live/2218715.m3u8" },
  // ---- 6 辽宁 (16) ----
  {  888, "辽宁经济广播", "https://rscdn.ajmide.com/r_1117/nglive_1117.m3u8" },
  {  917, "大连长海之声", "https://live.ximalaya.com/radio-first-page-app/live/2882/64.m3u8?transcode=ts" },
  {  921, "沈阳都市广播", "https://ls.qingting.fm/live/1099.m3u8" },
  {  927, "锦州新闻广播", "https://srs.beijihainews.com.cn/video/FM927/index.m3u8" },
  {  961, "朝阳新闻综合广播", "https://live.xmcdn.com/live/353/64.m3u8" },
  {  966, "锦州经济广播", "https://srs.beijihainews.com.cn/video/jjgb/index.m3u8" },
  {  969, "辽宁乡村广播", "https://ls.qingting.fm/live/23799.m3u8" },
  {  975, "辽宁交通广播", "https://rscdn.ajmide.com/r_1116/nglive_1116.m3u8" },
  {  986, "沈阳音乐广播 路上好朋友", "https://live.xmcdn.com/live/329/64.m3u8" },
  { 1003, "锦州交通广播", "https://srs.beijihainews.com.cn/video/jtgb/index.m3u8" },
  { 1006, "抚顺音乐广播", "https://rscdn.ajmide.com/r_1801/nglive_1801.m3u8" },
  { 1008, "大连交通广播", "https://ls-hw.qtfm.cn/live/3997.m3u8" },
  { 1034, "沈阳生活广播", "https://live.xmcdn.com/live/331/64.m3u8" },
  { 1045, "沈阳新闻广播", "https://live.xmcdn.com/live/328/64.m3u8" },
  { 1056, "乐动 Heart", "https://live.xmcdn.com/live/325/64.m3u8" },
  { 1057, "大连体育广播", "https://ls.qingting.fm/live/1085.m3u8" },
  // ---- 7 吉林 (16) ----
  {  880, "长春经济广播", "https://lhttp.qtfm.cn/live/4850/64k.mp3" },
  {  889, "长春新闻广播", "https://ls.qingting.fm/live/5013.m3u8" },
  {  913, "吉林市音乐广播", "https://lhttp.qingting.fm/live/20211679/64k.mp3" },
  {  916, "吉林新闻综合广播", "https://live-jlr.jlntv.cn/live/am738.m3u8" },
  {  927, "吉林音乐广播", "https://live-jlr.jlntv.cn/live/fm927.m3u8" },
  {  939, "吉林市交通广播", "http://lhttp.qingting.fm/live/1819/64k.mp3" },
  {  953, "吉林经济广播", "https://live-jlr.jlntv.cn/live/fm953.m3u8" },
  {  963, "吉林教育广播", "http://stream10.jlntv.cn/fm963/playlist.m3u8" },
  {  968, "长春交通之声", "https://ls.qingting.fm/live/4967.m3u8" },
  {  976, "吉林乡村广播", "https://live-jlr.jlntv.cn/live/fm976.m3u8" },
  {  983, "延边汉语新闻综合广播", "https://lhttp-hw.qtfm.cn/live/5022488/64k.mp3" },
  { 1001, "吉林资讯广播", "https://live-jlr.jlntv.cn/live/fm1001.m3u8" },
  { 1019, "吉林健康娱乐广播", "https://live-jlr.jlntv.cn/live/fm1019.m3u8" },
  { 1033, "吉林旅游广播", "https://live-jlr.jlntv.cn/live/fm1033.m3u8" },
  { 1038, "吉林交通广播", "https://live-jlr.jlntv.cn/live/fm1038.m3u8" },
  { 1063, "长春少儿与老年生活广播", "https://ls.qingting.fm/live/4984.m3u8" },
  // ---- 8 黑龙江 (10) ----
  {  909, "大庆音乐广播", "https://ls-hw.qtfm.cn/live/20500212/64k.m3u8?format=aac" },
  {  946, "黑龙江新闻广播", "https://lhttp-hw.qtfm.cn/live/4974/64k.mp3" },
  {  950, "大庆交通广播", "http://lhttp.qingting.fm/live/20500061/64k.mp3" },
  {  958, "黑龙江音乐广播", "https://ls.qingting.fm/live/4969.m3u8" },
  {  970, "黑龙江爱家频道", "https://live.xmcdn.com/live/380/64.m3u8" },
  {  975, "大庆综合广播", "https://lhttp-hw.qtfm.cn/live/20500060/64k.mp3" },
  {  993, "黑龙江高校广播", "https://lhttp-hw.qtfm.cn/live/4976/64k.mp3" },
  {  998, "黑龙江交通广播", "https://lhttp.qtfm.cn/live/4973/64k.mp3" },
  { 1021, "黑龙江都市女性广播", "https://live.xmcdn.com/live/378/64.m3u8" },
  { 1045, "黑龙江生活广播", "https://lhttp-hw.qtfm.cn/live/4970/64k.mp3" },
  // ---- 9 上海 (13) ----
  {  899, "上海长三角之声广播", "https://ls-hw.qtfm.cn/live/275.m3u8" },
  {  909, "上海第一财经广播", "https://ls-hw.qtfm.cn/live/276.m3u8" },
  {  934, "上海新闻广播", "https://live.xmcdn.com/live/58/64.m3u8" },
  {  947, "上海经典947", "https://live.xmcdn.com/live/54/64.m3u8" },
  {  972, "上海戏剧曲艺广播", "https://lhttp-hw.qtfm.cn/live/269/64k.mp3" },
  {  977, "第一财经广播", "https://live.xmcdn.com/live/56/64.m3u8" },
  { 1001, "上海城市沸点 MixFM", "https://live.xmcdn.com/live/1236/64.m3u8" },
  { 1017, "上海流行音乐广播 动感101", "https://ls-hw.qtfm.cn/live/274/64k.m3u8?format=aac" },
  { 1027, "闵行综合广播", "https://rscdn.ajmide.com/r_1614/nglive_1614.m3u8" },
  { 1037, "上海经典金曲广播", "https://ls-hw.qtfm.cn/live/273.m3u8" },
  { 1051, "金山综合广播", "https://live.xmcdn.com/live/2044/64.m3u8" },
  { 1057, "上海交通广播", "https://live.xmcdn.com/live/59/64.m3u8" },
  { 1065, "上海浦东", "http://lhttp.qingting.fm/live/21355/64k.mp3" },
  // ---- 10 江苏 (16) ----
  {  897, "江苏音乐广播", "https://lzlive.vojs.cn/jAmO6Ng/92/live.m3u8" },
  {  900, "常州交通广播", "https://ls.qingting.fm/live/2796.m3u8" },
  {  911, "苏州新闻广播", "https://live.xmcdn.com/live/63/64.m3u8" },
  {  914, "无锡音乐广播", "https://ls.qingting.fm/live/2779.m3u8" },
  {  918, "南通音乐广播", "https://live.xmcdn.com/live/742/64.m3u8" },
  {  926, "无锡梁溪之声广播", "https://ls.qingting.fm/live/2782.m3u8" },
  {  929, "南通交通广播", "https://live.xmcdn.com/live/741/64.m3u8" },
  {  935, "常州音乐广播", "https://ls.qingting.fm/live/2799.m3u8" },
  {  937, "江苏新闻广播", "https://lzlive.vojs.cn/5Fo8mMX/92/live.m3u8" },
  {  949, "淮安交通文艺", "https://ls-hw.qtfm.cn/live/4586/64k.m3u8?format=aac" },
  {  952, "江苏财经广播", "https://lzlive.vojs.cn/caijing/92/live.m3u8" },
  {  965, "苏州生活广播", "https://live.xmcdn.com/live/573/64.m3u8" },
  {  975, "江苏经典流行音乐", "https://lzlive.vojs.cn/2wtSfrS/92/live.m3u8" },
  {  997, "江苏金陵之声", "https://lzlive.vojs.cn/Hd2hIgM/92/live.m3u8" },
  { 1011, "江苏交通广播", "https://lzlive.vojs.cn/4TaHTeL/92/live.m3u8" },
  { 1053, "江苏文艺广播", "https://lzlive.vojs.cn/pL6NkZo/92/live.m3u8" },
  // ---- 11 浙江 (16) ----
  {  880, "浙江之声", "https://live.xmcdn.com/live/633/64.m3u8" },
  {  882, "嘉兴对农广播", "https://ls-hw.qtfm.cn/live/1136.m3u8" },
  {  888, "温州经济生活广播", "https://live.xmcdn.com/live/659/64.m3u8" },
  {  890, "杭州新闻广播", "https://live.xmcdn.com/live/646/64.m3u8" },
  {  907, "杭州综合广播", "https://live.xmcdn.com/live/1845/64.m3u8" },
  {  918, "杭州交通广播", "https://live.xmcdn.com/live/632/64.m3u8" },
  {  922, "嘉兴交通经济广播", "https://ls-hw.qtfm.cn/live/1135.m3u8" },
  {  930, "浙江交通之声", "https://live.xmcdn.com/live/634/64.m3u8" },
  {  938, "温州绿色之声", "https://live.xmcdn.com/live/663/64.m3u8" },
  {  939, "宁波交通广播", "https://ls-hw.qtfm.cn/live/1140.m3u8" },
  {  950, "浙江经济广播", "https://ls.qingting.fm/live/4519.m3u8" },
  {  968, "浙江动听968", "https://live.xmcdn.com/live/637/64.m3u8" },
  {  988, "浙江新闻广播", "https://ali-m-l.cztv.com/channels/lantian/fm988/128k.m3u8" },
  {  996, "浙江民生", "https://ls.qingting.fm/live/4521.m3u8" },
  { 1045, "浙江女主播电台", "https://live.xmcdn.com/live/636/64.m3u8" },
  { 1054, "杭州西湖之声", "https://live.xmcdn.com/live/635/64.m3u8" },
  // ---- 12 安徽 (14) ----
  {  876, "合肥文艺广播", "https://ls-hw.qtfm.cn/live/1975.m3u8" },
  {  908, "安徽交通广播", "https://satellitepull.cnr.cn/live/wxahjtgb/playlist.m3u8" },
  {  915, "合肥新闻综合广播", "https://live.ximalaya.com/radio-first-page-app/live/148/64.m3u8" },
  {  951, "安徽音乐广播", "https://lhttp.qingting.fm/live/1947/64k.mp3" },
  {  963, "芜湖交通经济广播", "https://ls-hw.qtfm.cn/live/5027.m3u8" },
  {  971, "安徽经济广播", "https://lhttp.qtfm.cn/live/4916/64k.mp3" },
  {  982, "芜湖音乐故事广播", "https://lhttp.qtfm.cn/live/5028/64k.mp3" },
  {  983, "滁州南谯之声 经典983电台", "https://lhttp-hw.qtfm.cn/live/20211575/64k.mp3" },
  {  984, "蚌埠交通文艺广播", "https://ls-hw.qtfm.cn/live/4577.m3u8" },
  {  988, "合肥故事广播", "https://lhttp.qingting.fm/live/1961/64k.mp3" },
  { 1004, "芜湖综合广播", "https://lhttp.qingting.fm/live/5029/64k.mp3" },
  { 1026, "合肥交通广播", "https://lhttp-hw.qtfm.cn/live/1960/64k.mp3" },
  { 1036, "安徽综合广播", "https://lhttp.qtfm.cn/live/4919/64k.mp3" },
  { 1079, "蚌埠综合广播", "http://lhttp-hw.qtfm.cn/live/20154/64k.mp3" },
  // ---- 13 福建 (7) ----
  {  876, "福州交通之声", "https://live.zohi.tv/audio/s10001-FM876/index.m3u8" },
  {  901, "福州左海之声", "https://live.zohi.tv/audio/s10001-FM901/index.m3u8" },
  {  944, "福州新闻调频", "https://live.zohi.tv/audio/s10001-FM944/index.m3u8" },
  {  961, "福建经济广播", "https://live.xmcdn.com/live/789/64.m3u8" },
  {  987, "福建都市广播", "https://live.xmcdn.com/live/793/64.m3u8" },
  { 1007, "福建交通广播", "https://live.xmcdn.com/live/790/64.m3u8" },
  { 1036, "福建新闻广播", "https://live.xmcdn.com/live/792/64.m3u8" },
  // ---- 14 江西 (10) ----
  {  879, "宜春交通音乐广播", "https://liveds-yc.newsyc.com/fmb/sd/live.m3u8" },
  {  884, "九江交通广播", "https://ls.qingting.fm/live/2785094.m3u8" },
  {  900, "九江新闻广播", "https://ls.qingting.fm/live/4474799.m3u8" },
  {  910, "九江柴桑之声910", "https://ls.qingting.fm/live/2785094.m3u8" },
  {  937, "赣州新闻广播", "https://ls.qingting.fm/live/60286.m3u8" },
  {  951, "南昌交通广播", "https://ls.qingting.fm/live/1804.m3u8" },
  {  974, "江西旅游广播", "https://live.ximalaya.com/radio-first-page-app/live/1303/64.m3u8" },
  {  992, "江西故事广播", "https://live.ximalaya.com/radio-first-page-app/live/613/64.m3u8" },
  { 1011, "宜春新闻综合广播", "https://liveds-yc.newsyc.com/fmmf/sd/live.m3u8" },
  { 1017, "九江文化旅游广播", "https://ls-hw.qtfm.cn/live/20212210/64k.m3u8?format=aac" },
  // ---- 15 山东 (16) ----
  {  878, "滨州音乐广播", "https://ls.qingting.fm/live/1790837.m3u8" },
  {  887, "济南音乐广播", "https://ls-hw.qtfm.cn/live/1671/64k.m3u8?format=aac" },
  {  890, "淄博综合广播", "https://ls-hw.qtfm.cn/live/1678.m3u8" },
  {  899, "临沂交通广播", "https://m3u8-channel.lytv.tv/nmip-media/audiolive/audio120987/playlist.m3u8" },
  {  908, "潍坊音乐优生活", "https://ls.qingting.fm/live/4865.m3u8" },
  {  909, "济南经济广播", "https://live.xmcdn.com/live/800/64.m3u8" },
  {  915, "青岛音乐体育广播", "https://video11.qtv.com.cn/zhiboytgb-sd/manifest.m3u8" },
  {  933, "潍坊私家车广播", "https://live.xmcdn.com/live/841/64.m3u8" },
  {  936, "济南私家车广播", "https://ls.qingting.fm/live/1670.m3u8" },
  {  950, "山东综合广播", "https://ls-hw.qtfm.cn/live/20234/64k.m3u8" },
  {  975, "山东文艺广播", "https://ls-hw.qtfm.cn/live/20238/64k.m3u8?format=aac" },
  {  986, "山东经济广播", "https://ls-hw.qtfm.cn/live/20236/64k.m3u8" },
  {  991, "山东音乐广播", "https://audiolive302.iqilu.com/sdradioYinyue/sdradio07/playlist.m3u8" },
  { 1011, "山东交通广播", "https://audiolive302.iqilu.com/sdradioJiaotong/sdradio05/playlist.m3u8" },
  { 1031, "济南交通广播", "https://ls-hw.qtfm.cn/live/1669.m3u8" },
  { 1043, "济南故事广播", "https://ls-hw.qtfm.cn/live/1672/64k.m3u8?format=aac" },
  // ---- 16 河南 (16) ----
  {  881, "河南音乐广播", "https://stream.hndt.com/live/yinyue/playlist.m3u8" },
  {  890, "安阳交通广播", "https://ls.qingting.fm/live/2138.m3u8" },
  {  900, "河南影视广播", "https://stream.hndt.com/live/yingshi/playlist.m3u8" },
  {  912, "郑州交通广播", "https://live.xmcdn.com/live/474/64.m3u8" },
  {  918, "郑州文化娱乐广播", "https://ls.qingting.fm/live/1222.m3u8" },
  {  926, "许昌交通广播", "https://ls.qingting.fm/live/3126629.m3u8" },
  {  942, "安阳新闻综合广播", "https://ls.qingting.fm/live/4689560.m3u8" },
  {  944, "郑州音乐广播", "https://ls.qingting.fm/live/4921.m3u8" },
  {  954, "河南新闻广播", "https://stream.hndt.com/live/xinwen/playlist.m3u8" },
  {  988, "郑州新闻广播", "https://live.xmcdn.com/live/470/64.m3u8" },
  {  991, "新乡交通广播", "https://ls.qingting.fm/live/1229.m3u8" },
  { 1008, "安阳汽车音乐台", "https://ls.qingting.fm/live/2123.m3u8" },
  { 1032, "河南经济广播", "https://stream.hndt.com/live/jingji/playlist.m3u8" },
  { 1038, "清丰融媒广播 濮阳经典调频1038", "http://lhttp.qingting.fm/live/5021461/64k.mp3" },
  { 1041, "河南交通广播", "https://stream.hndt.com/live/jiaotong/playlist.m3u8" },
  { 1079, "郑州经典广播", "https://ls.qingting.fm/live/1223.m3u8" },
  // ---- 17 湖北 (8) ----
  {  890, "襄阳交通广播", "https://ls.qingting.fm/live/1308.m3u8" },
  {  897, "荆门之声", "https://stream.jmtv.com.cn/aac_xwzhpl/sd/live.m3u8" },
  {  927, "楚天交通广播", "https://lhttp.qtfm.cn/live/1291/64k.mp3" },
  {  993, "荆门交通音乐广播", "https://stream.jmtv.com.cn/aac_jtyypl/sd/live.m3u8" },
  {  998, "湖北经济广播", "https://ls-hw.qtfm.cn/live/1295.m3u8" },
  { 1026, "公安县广播电台", "https://ls.qingting.fm/live/5063.m3u8" },
  { 1038, "湖北经典音乐广播", "https://ls-hw.qtfm.cn/live/1296.m3u8" },
  { 1046, "湖北之声", "https://ls-hw.qtfm.cn/live/1303.m3u8" },
  // ---- 18 湖南 (12) ----
  {  881, "益阳交通广播", "https://lhttp-hw.qtfm.cn/live/15318153/64k.mp3" },
  {  882, "湘潭新闻综合广播 私家车音乐广播", "https://lhttp.qingting.fm/live/15318549/64k.mp3" },
  {  925, "望城综合广播 长沙925电台", "http://lhttp-hw.qtfm.cn/live/5022076/64k.mp3" },
  {  955, "湖南金鹰955", "https://rscdn.ajmide.com/r_1700/nglive_1700.m3u8" },
  {  989, "衡阳新闻广播", "https://live.xmcdn.com/live/1185/64.m3u8" },
  {  992, "郴州综合广播", "https://ls.qingting.fm/live/76765.m3u8" },
  { 1017, "长沙城市之声", "https://ls.qingting.fm/live/4237.m3u8" },
  { 1018, "衡阳交通广播", "https://live.xmcdn.com/live/1181/64.m3u8" },
  { 1028, "郴州音乐交通广播", "https://ls.qingting.fm/live/86747.m3u8" },
  { 1050, "长沙新闻广播", "https://ls.qingting.fm/live/4877.m3u8" },
  { 1056, "衡阳县综合广播", "https://live.ximalaya.com/radio-first-page-app/live/1182/64.m3u8?transcode=ts" },
  { 1061, "长沙交通音乐广播", "https://ls.qingting.fm/live/3967.m3u8" },
  // ---- 19 广东 (16) ----
  {  888, "中山电台快乐888", "https://live.xmcdn.com/live/1191/64.m3u8" },
  {  904, "五邑旅游频道", "https://ls.qingting.fm/live/3047974.m3u8" },
  {  907, "惠州音乐广播", "https://ls.qingting.fm/live/2212959.m3u8" },
  {  914, "广东新闻频道", "https://live.xmcdn.com/live/245/64.m3u8" },
  {  933, "江门旅游音乐台", "https://ls.qingting.fm/live/1283.m3u8" },
  {  936, "广东南方生活广播", "https://live.xmcdn.com/live/249/64.m3u8" },
  {  953, "广东股市广播", "https://ls.qingting.fm/live/4847.m3u8" },
  {  962, "广州新闻资讯广播台", "https://lhttp.qingting.fm/live/4848/64k.mp3" },
  {  974, "广东珠江经济台", "https://live.xmcdn.com/live/252/64.m3u8" },
  {  993, "广东音乐之声", "https://live.xmcdn.com/live/74/64.m3u8" },
  { 1005, "广州花都广播", "https://ls.qingting.fm/live/1263.m3u8" },
  { 1027, "广州汽车音乐电台金曲音乐广播", "https://lhttp.qingting.fm/live/20192/64k.mp3" },
  { 1036, "广东城市之声", "https://ls-hw.qtfm.cn/live/469/64k.m3u8" },
  { 1052, "广东羊城交通广播", "https://live.xmcdn.com/live/248/64.m3u8" },
  { 1057, "广东优悦广播(南粤)", "https://live.xmcdn.com/live/255/64.m3u8" },
  { 1077, "广东文体广播", "https://live.xmcdn.com/live/967/64.m3u8" },
  // ---- 20 广西 (14) ----
  {  876, "百色音乐广播", "https://vod.bsyjrb.cn/live/82c95bdd98f2.m3u8" },
  {  883, "桂林旅游音乐广播", "https://ls-hw.qtfm.cn/live/1760.m3u8" },
  {  910, "广西新闻910", "http://media.bbrtv.com:1935/live/_definst_/910/playlist.m3u8" },
  {  930, "广西私家车930", "http://media.bbrtv.com:1935/live/_definst_/930/playlist.m3u8" },
  {  935, "北海新闻广播", "https://ls.qingting.fm/live/85653.m3u8" },
  {  950, "广西音乐台", "http://media.bbrtv.com:1935/live/_definst_/950/playlist.m3u8" },
  {  964, "广西北部湾之声(广西对外广播)", "http://media.bbrtv.com:1935/live/_definst_/bbr/playlist.m3u8" },
  {  970, "广西女主播电台", "http://media.bbrtv.com:1935/live/_definst_/970/playlist.m3u8" },
  {  977, "桂林新闻综合广播 真爱调频", "https://ls.qingting.fm/live/1759.m3u8" },
  {  991, "北海交通音乐广播 BTR", "https://ls-hw.qtfm.cn/live/20211621/64k.m3u8?format=aac" },
  { 1003, "广西交通台", "http://media.bbrtv.com:1935/live/_definst_/1003/playlist.m3u8" },
  { 1019, "贵港综合广播 金曲1019", "https://play-a2.quklive.com/live/1763082752100268.m3u8" },
  { 1052, "百色综合广播", "https://vod.bsyjrb.cn/live/9cb859019bb6.m3u8" },
  { 1074, "南宁交通音乐广播", "https://ls-hw.qtfm.cn/live/20767/64k.m3u8" },
  // ---- 21 海南 (7) ----
  {  886, "海南新闻广播", "https://ls.qingting.fm/live/1861.m3u8" },
  {  945, "海南音乐广播", "https://ls.qingting.fm/live/4878.m3u8" },
  { 1006, "海南交通广播", "https://lhttp.qingting.fm/live/4911/64k.mp3" },
  { 1018, "海口综合广播", "https://live2.hkbtv.cn/live/fm1018.m3u8" },
  { 1038, "海南国际旅游之声", "https://ls.qingting.fm/live/1862.m3u8" },
  { 1044, "海口生活广播", "https://live2.hkbtv.cn/live/fm1044.m3u8" },
  { 1046, "三亚天涯之声", "https://ls.qingting.fm/live/68236.m3u8" },
  // ---- 22 重庆 (7) ----
  {  881, "重庆音乐广播", "https://live.xmcdn.com/live/131/64.m3u8" },
  {  887, "北碚综合广播·重庆嘉陵之声", "https://lhttp-hw.qtfm.cn/live/20211692/64k.mp3" },
  {  890, "开州之声", "http://183.64.174.171:10124/tlgb.m3u8" },
  {  938, "重庆都市广播", "https://live.xmcdn.com/live/132/64.m3u8" },
  {  955, "重庆交通广播", "https://live.xmcdn.com/live/130/64.m3u8" },
  {  968, "重庆新闻广播", "https://live.xmcdn.com/live/128/64.m3u8" },
  { 1070, "南川人民广播电台", "https://ls.qingting.fm/live/5116983.m3u8" },
  // ---- 23 四川 (16) ----
  {  882, "成都故事广播", "https://livecdn.pull.cdbs.com.cn/live/fm882/playlist.m3u8" },
  {  908, "自贡文化旅游广播", "https://ls-hw.qtfm.cn/live/20529/64k.m3u8" },
  {  914, "成都交通文艺广播", "https://livecdn.pull.cdbs.com.cn/live/fm914/playlist.m3u8" },
  {  946, "成都文化休闲广播", "https://livecdn.pull.cdbs.com.cn/live/fm946/playlist.m3u8" },
  {  954, "四川民族广播", "https://ls-hw.qtfm.cn/live/1115/64k.m3u8?format=aac" },
  {  977, "自贡综合广播", "https://ls-hw.qtfm.cn/live/20207784/64k.m3u8" },
  {  980, "安岳柠都之声", "https://ls.qingting.fm/live/3644391.m3u8" },
  {  981, "四川综合广播", "https://ls-hw.qtfm.cn/live/4906.m3u8" },
  {  998, "成都新闻广播", "https://livecdn.pull.cdbs.com.cn/live/fm998/playlist.m3u8" },
  { 1005, "乐山音乐交通广播", "https://ls-hw.qtfm.cn/live/4864/64k.m3u8?format=aac" },
  { 1017, "四川交通广播", "https://live.xmcdn.com/live/752/64.m3u8" },
  { 1022, "达州综合广播", "https://ls-hw.qtfm.cn/live/5022394/64k.m3u8" },
  { 1026, "四川城市之音", "https://live.xmcdn.com/live/755/64.m3u8" },
  { 1027, "广元新闻综合广播", "http://3g.dzsm.com/streamer/audio1.m3u8" },
  { 1038, "泸州音乐广播", "https://live.cms.luzhoubs.com/audio/s10001-fm1038/index.m3u8" },
  { 1056, "成都经济广播", "https://livecdn.pull.cdbs.com.cn/live/fm1056/playlist.m3u8" },
  // ---- 24 贵州 (7) ----
  {  883, "黔西南交通旅游广播", "https://ls.qingting.fm/live/5046.m3u8" },
  {  889, "贵阳新闻广播", "https://live.xmcdn.com/live/365/64.m3u8" },
  {  916, "贵州音乐广播", "https://ls.qingting.fm/live/23937.m3u8" },
  {  946, "贵州综合广播", "https://satellitepull.cnr.cn/live/wx32gzwxwzhgb/playlist.m3u8" },
  {  952, "贵州交通广播", "https://ls.qingting.fm/live/23927.m3u8" },
  {  989, "贵州经济广播", "https://ls.qingting.fm/live/23935.m3u8" },
  { 1079, "黔西南金州之声", "https://ls.qingting.fm/live/5045.m3u8" },
  // ---- 25 云南 (7) ----
  {  887, "云南经济广播", "https://gbw.ynradio.cn/radio/jjgb.stream/playlist.m3u8" },
  {  918, "云南交通广播", "https://gbw.ynradio.cn/radio/jtgb.stream/playlist.m3u8" },
  {  954, "昆明汽车广播", "https://live.xmcdn.com/live/906/64.m3u8" },
  {  970, "云南音乐广播", "https://gbw.ynradio.cn/radio/yygb.stream/playlist.m3u8" },
  {  987, "保山综合广播", "https://ls.qingting.fm/live/3702178.m3u8" },
  { 1008, "昆明阳光频率", "https://live.xmcdn.com/live/910/64.m3u8" },
  { 1058, "云南新闻广播", "https://gbw.ynradio.cn/radio/xwgb.stream/playlist.m3u8" },
  // ---- 26 西藏 (4) ----
  {  914, "拉萨人民广播电台", "https://ls.qingting.fm/live/3244137.m3u8" },
  {  933, "西藏汉语广播", "https://satellitepull.cnr.cn/live/wxxzhygb/playlist.m3u8?wsSession=d8b4488aebb72eb396f72a83-174700937926481&wsIPSercert=5bb043949891952939522be8c9bd5410" },
  { 1016, "西藏藏语广播", "https://satellitepull.cnr.cn/live/wxxzzygb/playlist.m3u8?wsSession=51c2a224185caba966715acd-174700996678387&wsIPSercert=5bb043949891952939522be8c9bd5410" },
  { 1030, "西藏康巴话广播", "https://satellitepull.cnr.cn/live/wxxzzykbfy/playlist.m3u8?wsSession=6136affdc49091afe49e248f-174701006672980&wsIPSercert=5bb043949891952939522be8c9bd5410" },
  // ---- 27 陕西 (11) ----
  {  896, "陕西汽车调频", "https://ls.qingting.fm/live/1603.m3u8" },
  {  900, "陕西农村广播", "https://ls.qingting.fm/live/1602.m3u8" },
  {  916, "陕西交通广播", "https://ls.qingting.fm/live/1601.m3u8" },
  {  931, "西安音乐广播", "https://stream3.xiancity.cn/4/sd/live.m3u8" },
  {  950, "西安新闻广播", "https://stream3.xiancity.cn/1/sd/live.m3u8" },
  {  988, "陕西音乐广播", "https://ls.qingting.fm/live/4873.m3u8" },
  { 1007, "咸阳城市之声", "https://ls.qingting.fm/live/3559664.m3u8" },
  { 1024, "西安综艺广播", "https://stream3.xiancity.cn/3/sd/live.m3u8" },
  { 1043, "西安交通广播", "https://stream3.xiancity.cn/5/sd/live.m3u8" },
  { 1055, "陕西青少广播", "https://live.xmcdn.com/live/870/64.m3u8" },
  { 1066, "陕西新闻广播", "https://ls.qingting.fm/live/1600.m3u8" },
  // ---- 28 甘肃 (8) ----
  {  899, "武威新闻综合广播", "https://play.kankanlive.com/live/1664439917433940.m3u8" },
  {  922, "甘肃农村广播", "https://rscdn.ajmide.com/r_1246/nglive_1246.m3u8" },
  {  952, "庆阳新闻综合广播", "https://play.kankanlive.com/live/1712564707088949.m3u8" },
  {  961, "甘肃新闻综合广播", "https://rscdn.ajmide.com/r_1249/nglive_1249.m3u8" },
  {  995, "兰州交通音乐广播", "https://liveplus.lzr.com.cn/aac_jtyy/HD/live.m3u8" },
  { 1008, "兰州生活文艺广播", "https://liveplus.lzr.com.cn/aac_shwy/HD/live.m3u8" },
  { 1015, "酒泉综合广播", "https://play.kankanlive.com/live/1743389402991299.m3u8" },
  { 1035, "甘肃交通广播", "https://rscdn.ajmide.com/r_1224/nglive_1224.m3u8" },
  // ---- 29 青海 (5) ----
  {  903, "青海经济生活广播", "https://lhttp.qtfm.cn/live/5008/64k.mp3" },
  {  956, "西宁新闻综合广播", "http://lhttp.qingting.fm/live/5022282/64k.mp3" },
  {  972, "青海交通音乐广播", "https://ls.qingting.fm/live/5009.m3u8" },
  {  989, "青海新闻综合广播", "https://lhttp-hw.qtfm.cn/live/20063/64k.mp3" },
  { 1043, "西宁交通文艺广播", "https://lhttp.qtfm.cn/live/5022283/64k.mp3" },
  // ---- 30 宁夏 (4) ----
  {  950, "银川都市经济广播", "https://rscdn.ajmide.com/r_1284/nglive_1284.m3u8" },
  {  984, "宁夏交通广播", "https://lhttp-hw.qtfm.cn/live/1840/64k.mp3" },
  { 1047, "宁夏音乐广播", "https://live.xmcdn.com/live/1878/64.m3u8" },
  { 1061, "宁夏新闻广播", "https://satellitepull.cnr.cn/live/wxnxxwgb/playlist.m3u8?wsSession=d8b4488aebb72eb396f72a83-174701144043039&wsIPSercert=5bb043949891952939522be8c9bd5410" },
  // ---- 31 新疆 (9) ----
  {  907, "克拉玛依维吾尔语综合广播", "https://live-news.kelamayi.com.cn/hls/k907/index.m3u8" },
  {  924, "新疆民生广播", "https://lhttp.qtfm.cn/live/1919/64k.mp3" },
  {  926, "克拉玛依汉语综合广播", "https://live-news.kelamayi.com.cn/hls/k926/index.m3u8" },
  {  929, "新疆私家车广播", "https://ls.qingting.fm/live/1909.m3u8" },
  {  949, "新疆交通广播", "https://live.xmcdn.com/live/987/64.m3u8" },
  {  971, "克拉玛依音乐广播", "https://live-news.kelamayi.com.cn/hls/k971/index.m3u8" },
  { 1028, "新疆故事广播", "https://lhttp.qingting.fm/live/20639/64k.mp3" },
  { 1039, "新疆音乐广播", "https://live.ximalaya.com/radio-first-page-app/live/1364/64.m3u8?transcode=ts" },
  { 1053, "VOK 库尔勒梨城之声", "https://lhttp-hw.qtfm.cn/live/20212425/64k.mp3" },
};
struct RadioRegion {
  const char* name;   // 地区名（UTF-8）
  uint16_t first;     // RADIO_STATIONS 起始下标
  uint16_t count;     // 该地区电台数量
};
static const RadioRegion RADIO_REGIONS[] = {
  { "北京", 0, 14 },
  { "全国", 14, 8 },
  { "天津", 22, 5 },
  { "河北", 27, 16 },
  { "山西", 43, 14 },
  { "内蒙古", 57, 11 },
  { "辽宁", 68, 16 },
  { "吉林", 84, 16 },
  { "黑龙江", 100, 10 },
  { "上海", 110, 13 },
  { "江苏", 123, 16 },
  { "浙江", 139, 16 },
  { "安徽", 155, 14 },
  { "福建", 169, 7 },
  { "江西", 176, 10 },
  { "山东", 186, 16 },
  { "河南", 202, 16 },
  { "湖北", 218, 8 },
  { "湖南", 226, 12 },
  { "广东", 238, 16 },
  { "广西", 254, 14 },
  { "海南", 268, 7 },
  { "重庆", 275, 7 },
  { "四川", 282, 16 },
  { "贵州", 298, 7 },
  { "云南", 305, 7 },
  { "西藏", 312, 4 },
  { "陕西", 316, 11 },
  { "甘肃", 327, 8 },
  { "青海", 335, 5 },
  { "宁夏", 340, 4 },
  { "新疆", 344, 9 },
};
// v5.11.3：总台数可能超过 255，改为 uint16_t；单地区台数 / 序号仍为小整数（uint8_t 范围内的 stationCount）
const uint16_t RADIO_STATION_COUNT = (uint16_t)(sizeof(RADIO_STATIONS) / sizeof(RADIO_STATIONS[0]));
const uint8_t RADIO_REGION_COUNT = (uint8_t)(sizeof(RADIO_REGIONS) / sizeof(RADIO_REGIONS[0]));

bool     radioOn = false;                        // NVS radioOn：电台播放总开关（后台保持，切页 / 菜单不停止）
uint8_t  radioRegion = 0;                        // v5.11.3：NVS radioRegion：当前电台地区 0..RADIO_REGION_COUNT-1（默认 0 = 北京）
uint16_t radioFreqX10 = RADIO_FREQ_DEFAULT_X10;  // NVS radioFreq：当前频率 ×10（875..1080）
uint8_t  radioStyle = 0;                         // NVS radioStyle：主题界面 0..RADIO_STYLE_COUNT-1
uint8_t  radioVolume = RADIO_VOL_DEFAULT;        // NVS radioVol：电脑音量 = Windows 默认播放设备系统主音量 0..100（pc-agent 双向同步）
uint8_t  radioPcState = 0;                       // pc-agent 回传：0 空闲/已停止 1 连接中 2 播放中 3 出错
uint32_t radioPcStateAt = 0;                     // 最近一次状态变化 / 回传时间（millis）
char     radioPcMsg[48] = "";                    // pc-agent 回传的错误 / 状态说明
bool     radioEncVolMode = false;                // v5.11.1：收音机页编码器旋转模式（false = 调频段，默认；true = 调音量；单击编码器切换，不持久化）

const char* radioStyleNameCn(int style) {
  switch (style) {
    case 1: return "复古收音机";
    case 2: return "霓虹电台";
    case 3: return "极简大字";
    default: return "经典调频";
  }
}
// v5.11.0：收音机控制动作名称（动作编号 38..42 = RADIO_ACTION_BASE + 0..4）
const char* radioKeyActionNameCn(int code) {
  switch (code) {
    case 0: return "收音机 播放/暂停";
    case 1: return "收音机 播放";
    case 2: return "收音机 暂停";
    case 3: return "收音机 上一台";
    case 4: return "收音机 下一台";
    default: return "";
  }
}
// v5.11.3：地区电台目录辅助函数（radioStationIdx 返回当前地区内的局部序号；自动选台 / 频率匹配均限定在当前地区）
static int radioRegionCount(uint8_t region) {
  return (region < RADIO_REGION_COUNT) ? (int)RADIO_REGIONS[region].count : 0;
}
static const RadioStation* radioStationAt(int idx) {
  if (idx < 0 || idx >= radioRegionCount(radioRegion)) return nullptr;
  return &RADIO_STATIONS[RADIO_REGIONS[radioRegion].first + idx];
}
static int radioStationIdx() {
  const int cnt = radioRegionCount(radioRegion);
  const int first = (int)RADIO_REGIONS[radioRegion].first;
  for (int i = 0; i < cnt; i++) {
    if (RADIO_STATIONS[first + i].freqX10 == radioFreqX10) return i;
  }
  return -1;
}
static bool radioFreqHasStationIn(uint8_t region, uint16_t f) {
  if (region >= RADIO_REGION_COUNT) return false;
  const int first = (int)RADIO_REGIONS[region].first;
  const int cnt = (int)RADIO_REGIONS[region].count;
  for (int i = 0; i < cnt; i++) {
    if (RADIO_STATIONS[first + i].freqX10 == f) return true;
  }
  return false;
}
static const char* radioStationName() {
  const RadioStation* s = radioStationAt(radioStationIdx());
  return s ? s->name : "无电台";
}
static const char* radioPcStateName(uint8_t st) {
  switch (st) {
    case 1: return "connecting";
    case 2: return "playing";
    case 3: return "error";
    default: return "stopped";
  }
}
static const char* radioStateShortCn() {
  if (!radioOn) return "已停止";
  if (radioStationIdx() < 0) return "无电台";
  if (radioPcState == 2) return "播放中";
  if (radioPcState == 3) return "播放失败";
  if (radioPcState == 1) return ((uint32_t)(millis() - radioPcStateAt) > 8000UL) ? "等待电脑端" : "连接中...";
  return "等待电脑端";
}
static void radioFormatFreq(char* out, size_t n) {
  snprintf(out, n, "%u.%u", (unsigned)(radioFreqX10 / 10), (unsigned)(radioFreqX10 % 10));
}
static void radioMarkDirty() {
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
}
void radioApplyFreq(uint16_t f) {
  if (f < RADIO_FREQ_MIN_X10) f = RADIO_FREQ_MIN_X10;
  if (f > RADIO_FREQ_MAX_X10) f = RADIO_FREQ_MAX_X10;
  if (f == radioFreqX10) return;
  radioFreqX10 = f;
  prefs.putUShort("radioFreq", radioFreqX10);
  radioPcState = (radioOn && radioStationIdx() >= 0) ? 1 : 0;
  radioPcStateAt = millis();
  radioPcMsg[0] = '\0';
  radioMarkDirty();
  char fb[10];
  radioFormatFreq(fb, sizeof(fb));
  txEventf("RADIO:FREQ=%s", fb);
}
// v5.11.3：切换电台地区（持久化 NVS radioRegion；autoSeek=true 时自动调到新地区里最接近当前频率的电台）
static uint16_t radioRegionNearestFreq(uint8_t region, uint16_t f);
void radioSetRegion(uint8_t region, bool autoSeek) {
  if (region >= RADIO_REGION_COUNT) region = 0;
  const bool regionChanged = (region != radioRegion);
  const uint16_t newF = autoSeek ? radioRegionNearestFreq(region, radioFreqX10) : radioFreqX10;
  if (!regionChanged && newF == radioFreqX10) return;
  radioRegion = region;
  prefs.putUChar("radioRegion", radioRegion);
  txEventf("RADIO:REGION=%u", (unsigned)radioRegion);
  if (newF != radioFreqX10) {
    radioApplyFreq(newF);
  } else {
    radioPcState = (radioOn && radioStationIdx() >= 0) ? 1 : 0;
    radioPcStateAt = millis();
    radioPcMsg[0] = '\0';
    radioMarkDirty();
  }
}
// v5.11.3：在指定地区内找下一台 / 上一台（严格大于 / 小于 from，越界回绕到首 / 尾台）
static uint16_t radioSeekTargetIn(uint8_t region, uint16_t from, int dir) {
  if (region >= RADIO_REGION_COUNT) return from;
  const int first = (int)RADIO_REGIONS[region].first;
  const int n = (int)RADIO_REGIONS[region].count;
  if (n <= 0) return from;
  int target = -1;
  if (dir >= 0) {
    for (int i = 0; i < n; i++) { if (RADIO_STATIONS[first + i].freqX10 > from) { target = i; break; } }
    if (target < 0) target = 0;
  } else {
    for (int i = n - 1; i >= 0; i--) { if (RADIO_STATIONS[first + i].freqX10 < from) { target = i; break; } }
    if (target < 0) target = n - 1;
  }
  return RADIO_STATIONS[first + target].freqX10;
}
static uint16_t radioSeekTarget(int dir) {
  return radioSeekTargetIn(radioRegion, radioFreqX10, dir);
}
// v5.11.3：切地区时选台——新地区有当前频率则保持；否则取第一个 ≥ 当前频率的电台；都不满足则回绕到该地区第一个电台
static uint16_t radioRegionNearestFreq(uint8_t region, uint16_t f) {
  if (region >= RADIO_REGION_COUNT) return f;
  const int first = (int)RADIO_REGIONS[region].first;
  const int n = (int)RADIO_REGIONS[region].count;
  if (n <= 0) return f;
  for (int i = 0; i < n; i++) {
    if (RADIO_STATIONS[first + i].freqX10 >= f) return RADIO_STATIONS[first + i].freqX10;
  }
  return RADIO_STATIONS[first].freqX10;
}
void radioSeekStation(int dir) {
  radioApplyFreq(radioSeekTarget(dir));
}
void radioSetOn(bool on) {
  if (radioOn == on) return;
  radioOn = on;
  prefs.putBool("radioOn", radioOn);
  radioPcState = (radioOn && radioStationIdx() >= 0) ? 1 : 0;
  radioPcStateAt = millis();
  radioPcMsg[0] = '\0';
  radioMarkDirty();
  txEvent(radioOn ? "RADIO:ON=1" : "RADIO:ON=0");
}
void radioSetStyle(int style) {
  style %= (int)RADIO_STYLE_COUNT;
  if (style < 0) style += (int)RADIO_STYLE_COUNT;
  if (style == (int)radioStyle) return;
  radioStyle = (uint8_t)style;
  prefs.putUChar("radioStyle", radioStyle);
  radioMarkDirty();
}
void radioSetVolume(int vol) {
  if (vol < 0) vol = 0;
  if (vol > 100) vol = 100;
  if (vol == (int)radioVolume) return;
  radioVolume = (uint8_t)vol;
  prefs.putUChar("radioVol", radioVolume);
  radioMarkDirty();
}
// v5.11.0：收音机控制动作（按键 / 编码器按键动作 38..42；不产生 HID 输出）
//   code 0 播放/暂停（开 ↔ 停）| 1 播放（恢复）| 2 暂停（停止）| 3 上一电台 | 4 下一电台
// 电台为直播流：「暂停」= 停止并释放电脑端 MediaPlayer，「播放」= 重新连接当前电台；
// 当前频率没有电台时自动跳到下一电台再播放（与电台表循环一致）。
void radioKeyAction(int code) {
  switch (code) {
    case 0:
      if (radioOn) radioSetOn(false);
      else {
        if (radioStationIdx() < 0) radioSeekStation(1);
        radioSetOn(true);
      }
      break;
    case 1:
      if (radioStationIdx() < 0) radioSeekStation(1);
      radioSetOn(true);
      break;
    case 2:
      radioSetOn(false);
      break;
    case 3:
      radioSeekStation(-1);
      break;
    case 4:
      radioSeekStation(1);
      break;
    default:
      break;
  }
  radioMarkDirty();
  txEventf("RADIO:KEY=%d;ON=%d", code, radioOn ? 1 : 0);
}

// v5.11.1：收音机页编码器单击切换旋转模式——默认「调频段」（旋转 ±0.1MHz），按下切到「调音量」（旋转 ±2%），
// 再按一次切回调频段。仅主屏停留在收音机页（正常界面、非菜单 / 非时钟工具）时生效；长按仍打开收音机快捷菜单，
// 双击仍切换页面；离开收音机页自动回到默认调频段模式（不写 NVS）。
void radioSetEncVolMode(bool vol) {
  if (radioEncVolMode == vol) return;
  radioEncVolMode = vol;
  radioMarkDirty();
  txEventf("RADIO:ENC=%s", radioEncVolMode ? "vol" : "freq");
}
void radioToggleEncVolMode() {
  radioSetEncVolMode(!radioEncVolMode);
}

void serialPump() {
  if (txHead == txTail) return;
  int space = Serial.availableForWrite();
  if (space <= 0) return;
  if (space > 128) space = 128;
  while (space-- > 0 && txHead != txTail) {
    Serial.write((uint8_t)txBuf[txTail]);
    txTail = (txTail + 1) % TX_CAP;
  }
}

void serialDrain(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (txHead != txTail && (uint32_t)(millis() - start) < timeoutMs) {
    serialPump();
    delay(1);
  }
  Serial.flush();
}

bool advancedDoubleEnabled(int i) {
  return i >= 0 && i < 10 && (btnAdvancedFlags[i] & ADV_DOUBLE);
}
bool advancedLongEnabled(int i) {
  return i >= 0 && i < 10 && (btnAdvancedFlags[i] & ADV_LONG);
}

const uint16_t BUZZER_MS = 28;

#if defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
// v5.4：配置工具页面异常关闭/刷新时 DTR 掉线，自动解除 HID 锁定，避免编码器单击动作失效直到重启。
// v5.6.2：只有“长时间保持 DTR=1 的连接”（配置工具网页）断开才触发自动解锁。
// pc-agent --yield-port 每次推送只打开串口约 0.3~0.8s（DTR 短脉冲），不再误清 LOCK。
const uint32_t HID_UNLOCK_MIN_DTR_HIGH_MS = 4000;
volatile bool cdcDtrHigh = false;
volatile uint32_t cdcDtrHighSince = 0;
volatile bool cdcAutoUnlockPending = false;

static void cdcLineStateEvent(void* arg, esp_event_base_t base, int32_t id, void* data) {
  if (id == ARDUINO_USB_CDC_LINE_STATE_EVENT && data) {
    auto* ev = (arduino_usb_cdc_event_data_t*)data;
    const uint32_t nowMs = millis();
    if (ev->line_state.dtr) {
      if (!cdcDtrHigh) {
        cdcDtrHigh = true;
        cdcDtrHighSince = nowMs;
      }
    } else if (cdcDtrHigh) {
      cdcDtrHigh = false;
      if ((uint32_t)(nowMs - cdcDtrHighSince) >= HID_UNLOCK_MIN_DTR_HIGH_MS) {
        cdcAutoUnlockPending = true;
      }
    }
  }
}
#endif

void beepKey() {
  if (!keySoundEnabled) return;
  tone(BUZZER_PIN, BUZZER_FREQ, BUZZER_MS);
}

void announceMode(Mode mode) {
  switch (mode) {
    case MODE_MACRO:    txEvent("SOUND:MACRO"); break;
    case MODE_GAMEPAD:  txEvent("SOUND:GAMEPAD"); break;
    case MODE_NEUTRAL:  txEvent("SOUND:KEYBOARD"); break;
    default: break;
  }
}

// ================= 工具函数 =================
// ===== v5.6.2: HID 释放加固 =====
// 旧版动作结束时只调用一次 Keyboard.releaseAll()/Consumer.release()，而核心库 USBHID::SendReport
// 在端点忙 / 主机未就绪 / 等待完成超时（默认 100ms）时会静默失败且不重试。
// 一旦“全部松开”报文丢失，主机侧 Ctrl/Alt/Shift/Win 会一直保持按下，
// 表现为桌面无法点击、快捷键全部失效（只能重启电脑）。
// 现在：动作结束补发零报文，主循环再周期补发零报文兜底（零报文在主机侧无副作用）。
const uint32_t HID_IDLE_GUARD_MS = 400;
uint32_t hidLastGuardAt = 0;
uint32_t hidGuardCount = 0;   // 空闲守护执行次数（PERF? 中可查看，用于确认守护在运行）

void hidReleaseKeyboard() {
  Keyboard.releaseAll();
  delay(2);
  Keyboard.releaseAll();   // 补发一次，覆盖第一帧偶发丢弃/端点忙
}

void hidReleaseConsumer() {
  if (Consumer.release() == 0) {
    delay(2);
    Consumer.release();
  }
}

// 周期兜底：空闲时反复向主机补发“无按键”报文，即使某次松开报文丢失也会在 0.4s 内被清除。
// 组合键动作在 loop() 调用栈内同步执行，执行期间空闲守护不会插入，因此不会打断正在发送的按键。
void hidIdleGuard() {
  hidGuardCount++;
  Keyboard.releaseAll();
  Consumer.release();
  Mouse.release(MOUSE_ALL);
}

void resetHIDStates() {
  hidReleaseKeyboard();
  hidReleaseConsumer();
  Mouse.release(MOUSE_ALL);

  for (int i = 0; i < 32; i++) Gamepad.releaseButton((uint8_t)i);
  for (int i = 0; i < 10; i++) {
    lastGamepadState[i] = false;
    lastGamepadButton[i] = -1;
  }
  // 摇杆/十字键回中，避免切模式后摇杆卡在偏转状态
  Gamepad.leftStick(0, 0);
  Gamepad.rightStick(0, 0);
  Gamepad.hat(HAT_CENTER);
  axisPulse.kind = AX_NONE;
}

String jsonEscape(const char* s) {
  String out;
  out.reserve(strlen(s) + 8);

  for (size_t i = 0; s[i]; i++) {
    switch (s[i]) {
      case '\"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default: out += s[i]; break;
    }
  }
  return out;
}

bool validAction(int value) {
  // 0..17 内置动作（17 = 无动作）| 18..37 自定义快捷动作 | 38..42 v5.11.0 收音机控制动作
  return value >= 0 && value < (int)ACTION_TOTAL_COUNT;
}

bool validEncAction(int value) {
  return value >= 0 && value <= 9;
}

bool validMap(int mods, int key) {
  return mods >= 0 && mods <= 15 && key >= 0 && key <= 255;
}

// 手柄按钮位：0..31 为手柄按钮；-1 表示“这个键在手柄模式下不映射”；
// v5.13.0：<= -2 表示“执行宏动作”（播放/暂停、切歌、系统菜单等），编码为 GAMEPAD_ACTION_BASE - action
const int16_t GAMEPAD_ACTION_BASE = -2;
bool validGamepadButton(int value) {
  if (value >= -1 && value <= 31) return true;
  return value <= GAMEPAD_ACTION_BASE &&
         value >= GAMEPAD_ACTION_BASE - (int16_t)(ACTION_TOTAL_COUNT - 1);
}

// ================= 动作执行 =================
// 把常见 ASCII 字符转换成 HID 用法码。
// 需要 Shift 的符号会自动补上 Shift，避免“! @ # 冒号”等设置后打不出来。
static uint8_t asciiToHid(uint8_t key, uint8_t& extraMods) {
  if (key >= 'A' && key <= 'Z') {
    extraMods |= 0x02;
    return (uint8_t)(key - 'A' + 'a');
  }
  switch (key) {
    case '!': extraMods |= 0x02; return '1';
    case '@': extraMods |= 0x02; return '2';
    case '#': extraMods |= 0x02; return '3';
    case '$': extraMods |= 0x02; return '4';
    case '%': extraMods |= 0x02; return '5';
    case '^': extraMods |= 0x02; return '6';
    case '&': extraMods |= 0x02; return '7';
    case '*': extraMods |= 0x02; return '8';
    case '(': extraMods |= 0x02; return '9';
    case ')': extraMods |= 0x02; return '0';
    case '_': extraMods |= 0x02; return '-';
    case '+': extraMods |= 0x02; return '=';
    case '{': extraMods |= 0x02; return '[';
    case '}': extraMods |= 0x02; return ']';
    case '|': extraMods |= 0x02; return '\\';
    case ':': extraMods |= 0x02; return ';';
    case '"': extraMods |= 0x02; return '\'';
    case '<': extraMods |= 0x02; return ',';
    case '>': extraMods |= 0x02; return '.';
    case '?': extraMods |= 0x02; return '/';
    case '~': extraMods |= 0x02; return '`';
    default: return key;
  }
}

// v5.9.3：HID 锁定时（配置工具连接后自动 LOCK 1）按键 / 旋钮动作会被抑制，这是为了避免配置时误打字；
// 以前完全静默，容易误以为“旋钮 / 按键失灵”。这里在屏幕上弹出提示（2.5 秒节流，不蜂鸣）。
uint32_t hidLockedHintAt = 0;
void hidLockedHint() {
  const uint32_t now = millis();
  if ((uint32_t)(now - hidLockedHintAt) < 2500UL) return;
  hidLockedHintAt = now;
  showAssistantNotice("HID 已锁定，请在配置工具里解锁", false, 1800);
}

void executeKeyCombo(uint8_t mods, uint8_t key) {
  if (hidLocked) { hidLockedHint(); return; }
  if (key != 0) {
    uint8_t extra = 0;
    key = asciiToHid(key, extra);
    mods |= extra;
  }
  if (mods & 0x01) Keyboard.press(KEY_LEFT_CTRL);
  if (mods & 0x02) Keyboard.press(KEY_LEFT_SHIFT);
  if (mods & 0x04) Keyboard.press(KEY_LEFT_ALT);
  if (mods & 0x08) Keyboard.press(KEY_LEFT_GUI);
  if (key != 0) Keyboard.press(key);
  delay(HID_HOLD_MS);
  hidReleaseKeyboard();
}

// 多媒体键：按下后同样保持 HID_HOLD_MS，避免 press/release 两个报文被合并。
void tapConsumer(uint16_t code) {
  if (hidLocked) { hidLockedHint(); return; }
  Consumer.press(code);
  delay(HID_HOLD_MS);
  hidReleaseConsumer();
}

void executeCustomMacro(int index) {
  if (index < 0 || index >= CUSTOM_MACRO_MAX) return;
  if (!customMacros[index].enabled || customMacros[index].key == 0) return;
  executeKeyCombo(customMacros[index].mods, customMacros[index].key);
}

void executeAction(int action) {
  // v5.11.0：收音机控制动作（38..42）——不产生 HID 输出，不受 HID 锁定影响，任意模式下按到即生效
  if (action >= RADIO_ACTION_BASE && action < ACTION_TOTAL_COUNT) {
    radioKeyAction(action - RADIO_ACTION_BASE);
    return;
  }
  if (hidLocked) { hidLockedHint(); return; }
  if (action >= CUSTOM_ACTION_BASE && action < CUSTOM_ACTION_BASE + CUSTOM_MACRO_MAX) {
    executeCustomMacro(action - CUSTOM_ACTION_BASE);
    return;
  }
  if (action < 0 || action >= BUILTIN_ACTION_COUNT) return;

  switch (action) {
    case 0:  executeKeyCombo(0x01, 'c'); break;
    case 1:  executeKeyCombo(0x01, 'v'); break;
    case 2:  executeKeyCombo(0x01, 'x'); break;
    case 3:  executeKeyCombo(0x01, 'a'); break;
    case 4:  tapConsumer(CONSUMER_CONTROL_VOLUME_INCREMENT); break;
    case 5:  tapConsumer(CONSUMER_CONTROL_VOLUME_DECREMENT); break;
    case 6:  tapConsumer(CONSUMER_CONTROL_MUTE); break;
    case 7:  tapConsumer(CONSUMER_CONTROL_PLAY_PAUSE); break;
    case 8:  tapConsumer(CONSUMER_CONTROL_SCAN_NEXT); break;
    case 9:  tapConsumer(CONSUMER_CONTROL_SCAN_PREVIOUS); break;
    case 10: executeKeyCombo(0x08, 'd'); break;
    case 11: executeKeyCombo(0x08, KEY_TAB); break;
    case 12: executeKeyCombo(0x04, KEY_TAB); break;
    case 13: executeKeyCombo(0x04, KEY_LEFT_ARROW); break;
    case 14: executeKeyCombo(0x04, KEY_RIGHT_ARROW); break;
    case 15: executeKeyCombo(0x01, 'z'); break;
    case 16: executeKeyCombo(0x01, 's'); break;
    default: break;
  }
}

// ================= NVS 配置读写 =================
// 使用少量二进制 Blob 保存配置，避免一次保存产生大量 NVS 写操作。
// 保留旧键读取逻辑，首次启动时自动迁移，不破坏已有配置。
// 迁移用的中间结构：任何版本的配置都先读进这里，
// 统一校验后再一次性写进全局变量，避免迁移分支各写一套赋值。
struct CoreState {
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  int16_t gamepadBtnMap[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
};

// ---------------- v5：当前版本 ----------------
struct CoreConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  int16_t gamepadBtnMap[10];      // v5 新增：按键 -> 手柄按钮
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

// ---------------- v4（旧版）：有 neutralAction，没有 gamepadBtnMap ----------------
struct CoreConfigBlobV4 {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

// ---------------- v3（v2.0-usb）原始布局 ----------------
// 字段顺序必须与 v2.0-usb 完全一致，否则迁移会读到错位数据。
struct CoreConfigBlobV3 {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

struct NeutralConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  KeyMap maps[10];
  uint32_t crc32;
};

struct CustomConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  CustomMacro macros[CUSTOM_MACRO_MAX];
  uint32_t crc32;
};

const uint32_t NVS_CORE_MAGIC = 0x44564332UL;
const uint32_t NVS_NEUTRAL_MAGIC = 0x44564E32UL;
const uint32_t NVS_CUSTOM_MAGIC = 0x44564D32UL;

// 三个配置块各自独立版本号：改其中一个时，另外两个不会因为版本不匹配被清掉。
const uint16_t CONFIG_VERSION = 5;          // core
const uint16_t CONFIG_VERSION_NEUTRAL = 3;
const uint16_t CONFIG_VERSION_CUSTOM = 3;

uint32_t crc32Calc(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFUL;
  while (len--) {
    crc ^= *data++;
    for (uint8_t i = 0; i < 8; i++) {
      crc = (crc >> 1) ^ (0xEDB88320UL & (-(int32_t)(crc & 1)));
    }
  }
  return ~crc;
}

template<typename T>
uint32_t blobCrc(T blob) {
  blob.crc32 = 0;
  return crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob));
}

// 校验一个已读出的 Blob：魔数、版本、长度、CRC 全对才算有效。
template<typename T>
bool blobValid(T& blob, uint32_t magic, uint16_t version) {
  if (blob.magic != magic || blob.version != version || blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  blob.crc32 = saved;
  return true;
}

void saveCoreConfigNVS() {
  CoreConfigBlob blob{};
  blob.magic = NVS_CORE_MAGIC;
  blob.version = CONFIG_VERSION;
  blob.length = sizeof(blob);
  for (int i = 0; i < 10; i++) {
    blob.btnAction[i] = (int16_t)btnAction[i];
    blob.btnDoubleAction[i] = (int16_t)btnDoubleAction[i];
    blob.btnLongAction[i] = (int16_t)btnLongAction[i];
    blob.neutralAction[i] = (int16_t)neutralAction[i];
    blob.gamepadBtnMap[i] = (int16_t)gamepadBtnMap[i];
    blob.btnAdvancedFlags[i] = btnAdvancedFlags[i];
  }
  for (int i = 0; i < 3; i++) {
    blob.encActionMode[i] = (int16_t)encActionMode[i];
    blob.encSwActionMode[i] = (int16_t)encSwActionMode[i];
  }
  blob.keySoundEnabled = keySoundEnabled ? 1 : 0;
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("coreCfg", &blob, sizeof(blob));
  lastNvsSaveTime = millis();
  configDirty = false;
}

void saveNeutralConfigNVS() {
  NeutralConfigBlob blob{};
  blob.magic = NVS_NEUTRAL_MAGIC;
  blob.version = CONFIG_VERSION_NEUTRAL;
  blob.length = sizeof(blob);
  memcpy(blob.maps, neutralMap, sizeof(neutralMap));
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("neutralCfg", &blob, sizeof(blob));
}

void saveCustomConfigNVS() {
  CustomConfigBlob blob{};
  blob.magic = NVS_CUSTOM_MAGIC;
  blob.version = CONFIG_VERSION_CUSTOM;
  blob.length = sizeof(blob);
  memcpy(blob.macros, customMacros, sizeof(customMacros));
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("customCfg", &blob, sizeof(blob));
}

bool loadCustomConfigBlob() {
  CustomConfigBlob blob{};
  if (prefs.getBytesLength("customCfg") != sizeof(blob)) return false;
  if (prefs.getBytes("customCfg", &blob, sizeof(blob)) != sizeof(blob)) return false;
  if (blob.magic != NVS_CUSTOM_MAGIC || blob.version != CONFIG_VERSION_CUSTOM ||
      blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  memcpy(customMacros, blob.macros, sizeof(customMacros));
  return true;
}

void loadCustomMacros() {
  bool customLoaded = loadCustomConfigBlob();
  if (!customLoaded) {
    char keyBuf[16];
    for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_m", i);
      customMacros[i].mods = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_k", i);
      customMacros[i].key = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_e", i);
      customMacros[i].enabled = prefs.getBool(keyBuf, false);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_n", i);
      String n = prefs.getString(keyBuf, "");
      strlcpy(customMacros[i].name, n.c_str(), sizeof(customMacros[i].name));
    }
  }
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    if (!validMap(customMacros[i].mods, customMacros[i].key) ||
        !customMacros[i].enabled || customMacros[i].key == 0 ||
        customMacros[i].name[0] == '\0') {
      customMacros[i].mods = 0;
      customMacros[i].key = 0;
      customMacros[i].enabled = false;
      customMacros[i].name[0] = '\0';
    }
  }
  if (!customLoaded) saveCustomConfigNVS();
}

// 默认值：与“恢复出厂设置”保持一致
static void coreStateDefaults(CoreState& s) {
  for (int i = 0; i < 10; i++) {
    s.btnAction[i] = (int16_t)(i % BUILTIN_ACTION_COUNT);
    s.btnDoubleAction[i] = (int16_t)ACTION_NONE;
    s.btnLongAction[i] = (int16_t)ACTION_NONE;
    s.neutralAction[i] = (int16_t)NEUTRAL_USE_COMBO;
    s.gamepadBtnMap[i] = (int16_t)i;      // 与 v2.0 一致：K1 -> 按钮 1
    s.btnAdvancedFlags[i] = 0;
  }
  for (int i = 0; i < 3; i++) {
    s.encActionMode[i] = 0;
    s.encSwActionMode[i] = (int16_t)ACTION_NONE;
  }
  s.keySoundEnabled = 1;
}

// 校验并写入全局变量
static void coreStateApply(const CoreState& s) {
  for (int i = 0; i < 10; i++) {
    btnAction[i] = s.btnAction[i];
    if (!validAction(btnAction[i])) btnAction[i] = ACTION_NONE;
    btnDoubleAction[i] = s.btnDoubleAction[i];
    if (!validAction(btnDoubleAction[i])) btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = s.btnLongAction[i];
    if (!validAction(btnLongAction[i])) btnLongAction[i] = ACTION_NONE;
    neutralAction[i] = s.neutralAction[i];
    if (neutralAction[i] != NEUTRAL_USE_COMBO && !validAction(neutralAction[i]))
      neutralAction[i] = NEUTRAL_USE_COMBO;
    gamepadBtnMap[i] = s.gamepadBtnMap[i];
    if (!validGamepadButton(gamepadBtnMap[i])) gamepadBtnMap[i] = (int16_t)i;
    btnAdvancedFlags[i] = s.btnAdvancedFlags[i] & (ADV_DOUBLE | ADV_LONG);
  }
  for (int i = 0; i < 3; i++) {
    encActionMode[i] = s.encActionMode[i];
    if (!validEncAction(encActionMode[i])) encActionMode[i] = 0;
    encSwActionMode[i] = s.encSwActionMode[i];
    if (!validAction(encSwActionMode[i])) encSwActionMode[i] = ACTION_NONE;
  }
  keySoundEnabled = s.keySoundEnabled != 0;
}

bool loadCoreConfigBlob() {
  CoreState st;
  coreStateDefaults(st);
  int foundVersion = 0;

  // ---------- v5：当前版本 ----------
  if (prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlob)) {
    CoreConfigBlob b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, CONFIG_VERSION)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.neutralAction[i] = b.neutralAction[i];
        st.gamepadBtnMap[i] = b.gamepadBtnMap[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 5;
    }
  }

  // ---------- v4（旧版）：没有手柄映射，沿用默认 1:1 ----------
  if (!foundVersion && prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlobV4)) {
    CoreConfigBlobV4 b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, 4)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.neutralAction[i] = b.neutralAction[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 4;
    }
  }

  // ---------- v3（v2.0-usb）：没有 neutralAction / gamepadBtnMap ----------
  if (!foundVersion && prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlobV3)) {
    CoreConfigBlobV3 b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, 3)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 3;
    }
  }

  if (!foundVersion) return false;

  coreStateApply(st);
  if (foundVersion < CONFIG_VERSION) saveCoreConfigNVS();   // 就地升级，下次启动走新分支
  return true;
}

bool loadNeutralConfigBlob() {
  NeutralConfigBlob blob{};
  if (prefs.getBytesLength("neutralCfg") != sizeof(blob)) return false;
  if (prefs.getBytes("neutralCfg", &blob, sizeof(blob)) != sizeof(blob)) return false;
  if (blob.magic != NVS_NEUTRAL_MAGIC || blob.version != CONFIG_VERSION_NEUTRAL ||
      blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  memcpy(neutralMap, blob.maps, sizeof(neutralMap));
  return true;
}

void validateNeutralMaps() {
  for (int i = 0; i < 10; i++) {
    if (!validMap(neutralMap[i].mods, neutralMap[i].key)) {
      neutralMap[i].mods = 0;
      neutralMap[i].key = 0;
      strlcpy(neutralMap[i].name, "未映射", sizeof(neutralMap[i].name));
    }
  }
}

void loadConfig() {
  initAdvancedStates();
  // 旧配置没有手柄映射时，默认保持 K1->按钮1 的一一对应
  for (int i = 0; i < 10; i++) gamepadBtnMap[i] = (int16_t)i;
  bool coreLoaded = loadCoreConfigBlob();
  bool neutralLoaded = loadNeutralConfigBlob();

  if (!coreLoaded) {
    keySoundEnabled = prefs.getBool("keySound", true);
    char keyBuf[12];
    for (int i = 0; i < 10; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "btn%d", i);
      btnAction[i] = prefs.getInt(keyBuf, i % BUILTIN_ACTION_COUNT);
      if (!validAction(btnAction[i])) btnAction[i] = ACTION_NONE;
      btnDoubleAction[i] = ACTION_NONE;
      btnLongAction[i] = ACTION_NONE;
      btnAdvancedFlags[i] = 0;
    }
    int oldEnc = prefs.getInt("encAction", 0);
    int oldEncSw = prefs.getInt("encSwAction", ACTION_NONE);
    const char* encKeys[] = {"encM", "encG", "encN"};
    const char* encSwKeys[] = {"encSwM", "encSwG", "encSwN"};
    for (int i = 0; i < 3; i++) {
      encActionMode[i] = prefs.getInt(encKeys[i], i == 0 ? oldEnc : 0);
      if (!validEncAction(encActionMode[i])) encActionMode[i] = 0;
      encSwActionMode[i] = prefs.getInt(encSwKeys[i], i == 0 ? oldEncSw : ACTION_NONE);
      if (!validAction(encSwActionMode[i])) encSwActionMode[i] = ACTION_NONE;
    }
  }

  if (!neutralLoaded) {
    char keyBuf[12];
    for (int i = 0; i < 10; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "nm%d", i);
      neutralMap[i].mods = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "nk%d", i);
      neutralMap[i].key = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "nn%d", i);
      String n = prefs.getString(keyBuf, "未映射");
      strlcpy(neutralMap[i].name, n.c_str(), sizeof(neutralMap[i].name));
    }
  }

  validateNeutralMaps();
  loadCustomMacros();

  if (!coreLoaded) saveCoreConfigNVS();
  if (!neutralLoaded) saveNeutralConfigNVS();
  if (prefs.getBytesLength("customCfg") != sizeof(CustomConfigBlob)) saveCustomConfigNVS();
}

// ================= v5.9.0 LittleFS 存储 / 离线动画 / 情景配置 =================
struct ProfileFile {
  uint32_t magic;
  uint16_t version;
  uint16_t reserved;
  CoreConfigBlob core;
  NeutralConfigBlob neutral;
  CustomConfigBlob custom;
  uint32_t crc32;
};

bool storageInit() {
  if (fsReady) return true;
  fsReady = LittleFS.begin(true, "/littlefs", 10, "spiffs");
  if (!fsReady) {
    Serial.println("[FS] LittleFS mount failed");
    return false;
  }
  LittleFS.mkdir("/anim");
  LittleFS.mkdir("/profiles");
  LittleFS.mkdir("/assistant");
  Serial.printf("[FS] LittleFS ready: total=%lu used=%lu\n", (unsigned long)LittleFS.totalBytes(), (unsigned long)LittleFS.usedBytes());
  return true;
}

// ---------- 离线动画文件 ----------
bool animStoreReadHeader(AnimStoreHeader& hdr) {
  if (!fsReady) return false;
  File f = LittleFS.open(FS_ANIM_PATH, "r");
  if (!f) return false;
  bool ok = (f.read((uint8_t*)&hdr, sizeof(hdr)) == (int)sizeof(hdr));
  f.close();
  if (!ok) return false;
  return hdr.magic == ANIM_STORE_MAGIC && hdr.frameBytes == ANIM_FRAME_BYTES &&
         hdr.frames > 0 && hdr.frames <= ANIM_STORE_MAX_FRAMES && hdr.fps >= 1 && hdr.fps <= 30;
}

// v5.10.11：离线动画与内置动画并存——离线文件是否存在 / 当前是否选中离线动图
bool animOfflineAvailable() {
  return animStoredActive && animStoredFrames > 0;
}

bool animOfflineSelected() {
  return animUseStored && animStoredActive && animStoredFrames > 0;
}

void animStoreCacheFree() {
  if (animStoreCache) { heap_caps_free(animStoreCache); animStoreCache = nullptr; }
  animStoreCacheFrames = 0;
  animStoreCacheTried = false;
}

// 把整段离线动画一次读入 PSRAM；PSRAM 不足 / 没有 PSRAM 时返回 false（回退逐帧读 Flash）
bool animStoreCacheLoad() {
  animStoreCacheFree();
  animStoreCacheTried = true;
  if (!fsReady || !psramFound() || animStoredFrames == 0 || animStoredFrames > ANIM_STORE_MAX_FRAMES) return false;
  const size_t total = (size_t)animStoredFrames * ANIM_FRAME_BYTES;
  if (ESP.getFreePsram() < total + 262144UL) return false;
  File f = LittleFS.open(FS_ANIM_PATH, "r");
  if (!f) return false;
  uint8_t* buf = reinterpret_cast<uint8_t*>(heap_caps_malloc(total, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buf) { f.close(); return false; }
  bool ok = f.seek((uint32_t)sizeof(AnimStoreHeader)) && (f.read(buf, total) == (int)total);
  f.close();
  if (!ok) { heap_caps_free(buf); return false; }
  animStoreCache = buf;
  animStoreCacheFrames = animStoredFrames;
  return true;
}

void animStoreLoadMeta() {
  animStoredActive = false;
  animStoredFrames = 0;
  animStoredFps = 10;
  animStoredMetaValid = false;
  animStoreCacheFree();
  AnimStoreHeader hdr{};
  if (!animStoreReadHeader(hdr)) return;
  animStoredFrames = hdr.frames;
  animStoredFps = hdr.fps;
  animStoredMetaValid = true;
  animStoredActive = true;
  animStorePlayIdx = 0;
  animStoreNextAt = 0;
}

bool animStoreLoadFrame(uint16_t idx) {
  if (!fsReady || !animFrameBuf || idx >= animStoredFrames) return false;
  File f = LittleFS.open(FS_ANIM_PATH, "r");
  if (!f) return false;
  uint32_t off = (uint32_t)sizeof(AnimStoreHeader) + (uint32_t)idx * (uint32_t)ANIM_FRAME_BYTES;
  bool ok = f.seek(off) && (f.read(animFrameBuf, ANIM_FRAME_BYTES) == (int)ANIM_FRAME_BYTES);
  f.close();
  return ok;
}

void animStoreDelete() {
  if (fsReady) { LittleFS.remove(FS_ANIM_PATH); LittleFS.remove(FS_ANIM_TMP); }
  animStoredActive = false;
  animStoredFrames = 0;
  animStoredMetaValid = false;
  animStorePlayIdx = 0;
  animStoreNextAt = 0;
  secondAnimIdx = 0;
  secondAnimNextAt = 0;
  animStoreCacheFree();
}

void animStoreAbortSave() {
  if (animSaveFile) animSaveFile.close();
  if (animSaveBuf) { heap_caps_free(animSaveBuf); animSaveBuf = nullptr; }
  animSaveBufFrames = 0;
  if (fsReady) LittleFS.remove(FS_ANIM_TMP);
  animSaveMode = false;
  animSaveFrames = 0;
}

// ---------- 情景配置 Profiles / Scenes ----------
bool validProfileName(const String& n) {
  if (n.length() < 1 || n.length() > PROFILE_NAME_MAX) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}
String profileFilePath(const String& name) { return String(FS_PROFILE_DIR) + "/" + name + ".bin"; }
bool profileExists(const String& name) {
  if (!fsReady || !validProfileName(name)) return false;
  return LittleFS.exists(profileFilePath(name));
}
bool profileSave(const String& name) {
  if (!fsReady || !validProfileName(name)) return false;
  LittleFS.mkdir(FS_PROFILE_DIR);
  saveCoreConfigNVS();
  saveNeutralConfigNVS();
  saveCustomConfigNVS();
  ProfileFile pf{};
  pf.magic = PROFILE_MAGIC;
  pf.version = 1;
  if (prefs.getBytes("coreCfg", &pf.core, sizeof(pf.core)) != sizeof(pf.core)) return false;
  if (prefs.getBytes("neutralCfg", &pf.neutral, sizeof(pf.neutral)) != sizeof(pf.neutral)) return false;
  if (prefs.getBytes("customCfg", &pf.custom, sizeof(pf.custom)) != sizeof(pf.custom)) return false;
  pf.crc32 = 0;
  pf.crc32 = crc32Calc((const uint8_t*)&pf, sizeof(pf));
  File f = LittleFS.open(profileFilePath(name), "w");
  if (!f) return false;
  bool ok = (f.write((const uint8_t*)&pf, sizeof(pf)) == sizeof(pf));
  f.close();
  if (!ok) { LittleFS.remove(profileFilePath(name)); return false; }
  strlcpy(activeProfile, name.c_str(), sizeof(activeProfile));
  prefs.putString("activeProfile", activeProfile);
  return true;
}
bool profileLoad(const String& name) {
  if (!fsReady || !validProfileName(name)) return false;
  File f = LittleFS.open(profileFilePath(name), "r");
  if (!f) return false;
  ProfileFile pf{};
  bool ok = (f.read((uint8_t*)&pf, sizeof(pf)) == (int)sizeof(pf));
  f.close();
  if (!ok || pf.magic != PROFILE_MAGIC || pf.version != 1) return false;
  uint32_t savedCrc = pf.crc32;
  pf.crc32 = 0;
  if (crc32Calc((const uint8_t*)&pf, sizeof(pf)) != savedCrc) return false;
  CoreConfigBlob cb = pf.core;
  NeutralConfigBlob nb = pf.neutral;
  CustomConfigBlob ub = pf.custom;
  if (!blobValid(cb, NVS_CORE_MAGIC, CONFIG_VERSION)) return false;
  if (!blobValid(nb, NVS_NEUTRAL_MAGIC, CONFIG_VERSION_NEUTRAL)) return false;
  if (!blobValid(ub, NVS_CUSTOM_MAGIC, CONFIG_VERSION_CUSTOM)) return false;
  prefs.putBytes("coreCfg", &pf.core, sizeof(pf.core));
  prefs.putBytes("neutralCfg", &pf.neutral, sizeof(pf.neutral));
  prefs.putBytes("customCfg", &pf.custom, sizeof(pf.custom));
  loadCoreConfigBlob();
  loadNeutralConfigBlob();
  loadCustomMacros();
  validateNeutralMaps();
  initAdvancedStates();
  configDirty = false;
  strlcpy(activeProfile, name.c_str(), sizeof(activeProfile));
  prefs.putString("activeProfile", activeProfile);
  disp.dirty = true;
  return true;
}
bool profileDelete(const String& name) {
  if (!fsReady || !validProfileName(name)) return false;
  if (!LittleFS.exists(profileFilePath(name))) return false;
  LittleFS.remove(profileFilePath(name));
  if (strcmp(activeProfile, name.c_str()) == 0) { activeProfile[0] = '\0'; prefs.putString("activeProfile", ""); }
  return true;
}
void sceneLoadRules() {
  sceneRuleCount = 0;
  sceneEnabled = prefs.getBool("sceneOn", true);
  if (!fsReady) return;
  File f = LittleFS.open(FS_SCENE_PATH, "r");
  if (!f) return;
  while (f.available() && sceneRuleCount < SCENE_MAX) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (!line.length() || line.startsWith("#")) continue;
    int eq = line.indexOf('=');
    if (eq <= 0) continue;
    String m = line.substring(0, eq); m.trim(); m.toLowerCase();
    String p = line.substring(eq + 1); p.trim();
    if (!m.length() || !validProfileName(p)) continue;
    strlcpy(sceneRules[sceneRuleCount].match, m.c_str(), sizeof(sceneRules[sceneRuleCount].match));
    strlcpy(sceneRules[sceneRuleCount].profile, p.c_str(), sizeof(sceneRules[sceneRuleCount].profile));
    sceneRuleCount++;
  }
  f.close();
}
bool sceneSaveRules() {
  if (!fsReady) return false;
  LittleFS.mkdir(FS_PROFILE_DIR);
  File f = LittleFS.open(FS_SCENE_PATH, "w");
  if (!f) return false;
  f.println("# match=profile (match 为前台程序名的一部分，不区分大小写)");
  for (uint8_t i = 0; i < sceneRuleCount; i++) {
    f.print(sceneRules[i].match); f.print("="); f.println(sceneRules[i].profile);
  }
  f.close();
  prefs.putBool("sceneOn", sceneEnabled);
  return true;
}
String sceneBaseNameLower(const String& raw) {
  String s = raw;
  s.trim();
  int slash = s.lastIndexOf('/');
  if (slash >= 0) s = s.substring(slash + 1);
  slash = s.lastIndexOf('\\');
  if (slash >= 0) s = s.substring(slash + 1);
  s.toLowerCase();
  if (s.length() > 47) s = s.substring(0, 47);
  return s;
}
bool sceneApplyForExe(const String& exeRaw) {
  String exe = sceneBaseNameLower(exeRaw);
  if (!exe.length()) return false;
  strlcpy(sceneCurrent, exe.c_str(), sizeof(sceneCurrent));
  if (!sceneEnabled || !fsReady) return false;
  String target = "";
  for (uint8_t i = 0; i < sceneRuleCount; i++) {
    if (exe.indexOf(sceneRules[i].match) >= 0) { target = sceneRules[i].profile; break; }
  }
  if (!target.length()) target = "default";
  if (!target.length() || target == activeProfile || !profileExists(target)) return false;
  bool ok = profileLoad(target);
  if (ok) txEventf("[SCENE] %s -> profile %s", exe.c_str(), target.c_str());
  return ok;
}

// ================= v5.9.0 OTA 无线升级（Pages / raw 镜像 + 回滚保护） =================
bool otaJsonGetString(const String& js, const char* key, String& out) {
  String pat = String("\"") + key + "\":\"";
  int i = js.indexOf(pat);
  if (i < 0) return false;
  i += pat.length();
  int e = js.indexOf('"', i);
  if (e < 0) return false;
  out = js.substring(i, e);
  return true;
}
bool otaJsonGetLong(const String& js, const char* key, long& out) {
  String pat = String("\"") + key + "\":";
  int i = js.indexOf(pat);
  if (i < 0) return false;
  i += pat.length();
  while (i < (int)js.length() && (js[i] == ' ' || js[i] == '\t')) i++;
  long v = 0;
  bool any = false;
  while (i < (int)js.length() && js[i] >= '0' && js[i] <= '9') { v = v * 10 + (js[i] - '0'); any = true; i++; }
  if (!any) return false;
  out = v;
  return true;
}
String otaFetchText(const char* url, uint16_t timeoutMs) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return "";
  int code = http.GET();
  String body = "";
  if (code == HTTP_CODE_OK) body = http.getString();
  http.end();
  return body;
}
bool otaFetchLatestTag(String& tag, String& err) {
  String js = otaFetchText((String(OTA_BASE_PAGES) + "latest.json").c_str(), 6000);
  if (!js.length()) js = otaFetchText((String(OTA_BASE_RAW) + "latest.json").c_str(), 6000);
  if (!js.length()) { err = "manifest unavailable"; return false; }
  String t;
  if (!otaJsonGetString(js, "tag", t) || !t.length()) { err = "bad manifest"; return false; }
  tag = t;
  return true;
}
const char* otaStateKey() {
  switch (otaState) {
    case OTA_CHECKING: return "checking";
    case OTA_DOWNLOADING: return "downloading";
    case OTA_DONE: return "done";
    case OTA_ERROR: return "error";
    default: return "idle";
  }
}
void otaTaskMain(void* pv) {
  (void)pv;
  String tag = String(otaTargetTag);
  otaMsg[0] = '\0';
  otaProgress = 2;
  String mf = otaFetchText((String(OTA_BASE_PAGES) + tag + "/manifest.json").c_str(), 8000);
  if (!mf.length()) mf = otaFetchText((String(OTA_BASE_RAW) + tag + "/manifest.json").c_str(), 8000);
  if (!mf.length()) {
    snprintf(otaMsg, sizeof(otaMsg), "manifest unavailable");
    otaState = OTA_ERROR; otaErrorAt = millis(); otaTaskHandle = nullptr; vTaskDelete(NULL); return;
  }
  int appPos = mf.indexOf("\"app\"");
  String appObj = (appPos >= 0) ? mf.substring(appPos) : mf;
  String appPath = "";
  long appSize = 0;
  if (!otaJsonGetString(appObj, "path", appPath) || !appPath.length()) {
    snprintf(otaMsg, sizeof(otaMsg), "manifest missing app.path");
    otaState = OTA_ERROR; otaErrorAt = millis(); otaTaskHandle = nullptr; vTaskDelete(NULL); return;
  }
  otaJsonGetLong(appObj, "size", appSize);
  otaProgress = 5;
  String urls[2] = { String(OTA_BASE_PAGES) + appPath, String(OTA_BASE_RAW) + appPath };
  bool ok = false;
  for (int u = 0; u < 2 && !ok; u++) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(15000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, urls[u])) continue;
    int code = http.GET();
    if (code != HTTP_CODE_OK) { http.end(); continue; }
    int len = http.getSize();
    if (len <= 0 && appSize > 0) len = (int)appSize;
    if (!Update.begin(len > 0 ? (size_t)len : UPDATE_SIZE_UNKNOWN)) {
      snprintf(otaMsg, sizeof(otaMsg), "begin: %s", Update.errorString());
      http.end();
      break;
    }
    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[4096];
    long written = 0;
    uint32_t lastData = millis();
    while (http.connected() || (stream && stream->available())) {
      size_t avail = stream ? stream->available() : 0;
      if (!avail) {
        delay(2);
        if ((uint32_t)(millis() - lastData) > 15000) break;
        continue;
      }
      int n = stream->readBytes(buf, avail > sizeof(buf) ? sizeof(buf) : avail);
      if (n <= 0) continue;
      lastData = millis();
      if (Update.write(buf, (size_t)n) != (size_t)n) {
        snprintf(otaMsg, sizeof(otaMsg), "write: %s", Update.errorString());
        break;
      }
      written += n;
      if (len > 0) {
        int p = 5 + (int)(written * 90 / len);
        if (p > 95) p = 95;
        otaProgress = p;
      }
    }
    http.end();
    if (written > 0 && (len <= 0 || written == len) && Update.end(true)) {
      ok = true;
    } else {
      if (!otaMsg[0]) snprintf(otaMsg, sizeof(otaMsg), "update: %s", Update.errorString());
      Update.abort();
    }
  }
  if (ok) {
    otaProgress = 100;
    otaState = OTA_DONE;
    otaDoneAt = millis();
    snprintf(otaMsg, sizeof(otaMsg), "updated %s", tag.c_str());
    prefs.putString("otaPending", tag);
    Serial.printf("[OTA] update OK: %s\n", tag.c_str());
  } else {
    if (!otaMsg[0]) snprintf(otaMsg, sizeof(otaMsg), "download failed");
    otaState = OTA_ERROR;
    otaErrorAt = millis();
    Serial.printf("[OTA] update failed: %s\n", otaMsg);
  }
  otaTaskHandle = nullptr;
  vTaskDelete(NULL);
}
// 启动早期调用（resetDiagInit 之后）：OTA 后连续异常重启 → 自动回滚到另一 OTA 分区
void otaRollbackCheck() {
  if (crashStreak < 2) return;
  String pending = prefs.getString("otaPending", "");
  if (!pending.length()) return;
  const esp_partition_t* other = esp_ota_get_next_update_partition(NULL);
  if (!other) return;
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(other, &st) != ESP_OK) return;
  Serial.printf("[OTA] crashStreak=%lu after OTA %s -> rollback to %s\n",
                (unsigned long)crashStreak, pending.c_str(), other->label);
  prefs.putString("otaPending", "");
  prefs.putUInt("crashStreak", 0);
  if (esp_ota_set_boot_partition(other) == ESP_OK) {
    delay(120);
    ESP.restart();
  }
}

// ================= v5.9.0 桌面助手（HTTP 服务 + 通知 / 番茄钟 / 待办 / 快捷文本） =================
void showAssistantNotice(const String& textIn, bool beep, uint32_t durationMs) {
  String t = textIn;
  t.trim();
  while (t.length() > 150) {
    int cut = 150;
    while (cut > 0 && (((uint8_t)t[cut]) & 0xC0) == 0x80) cut--;
    t = t.substring(0, cut);
  }
  strlcpy(assistantNotice, t.c_str(), sizeof(assistantNotice));
  assistantNoticeStart = millis();
  assistantNoticeDurMs = durationMs ? durationMs : 4000UL;
  assistantNoticeUntil = assistantNoticeStart + assistantNoticeDurMs;
  assistantNoticeLastDraw = 0;
  if (beep) tone(BUZZER_PIN, 2200, 130);
  disp.dirty = true;
}

void assistantTodoLoad() {
  assistantTodoCount = 0;
  if (!fsReady) return;
  File f = LittleFS.open(FS_TODO_PATH, "r");
  if (!f) return;
  while (f.available() && assistantTodoCount < ASSISTANT_TODO_MAX) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (!line.length()) continue;
    bool done = false;
    int bar = line.indexOf('|');
    if (bar == 1 && (line[0] == '0' || line[0] == '1')) {
      done = (line[0] == '1');
      line = line.substring(2);
    }
    line.trim();
    if (!line.length()) continue;
    strlcpy(assistantTodoText[assistantTodoCount], line.c_str(), ASSISTANT_TODO_LEN);
    assistantTodoDone[assistantTodoCount] = done;
    assistantTodoCount++;
  }
  f.close();
}
bool assistantTodoSave() {
  if (!fsReady) return false;
  LittleFS.mkdir("/assistant");
  File f = LittleFS.open(FS_TODO_PATH, "w");
  if (!f) return false;
  for (uint8_t i = 0; i < assistantTodoCount; i++) {
    f.print(assistantTodoDone[i] ? '1' : '0');
    f.print('|');
    f.println(assistantTodoText[i]);
  }
  f.close();
  return true;
}

String assistantPomodoroJson() {
  uint32_t sec = (assistantPomoRemainMs + 999UL) / 1000UL;
  String j = "{\"running\":";
  j += assistantPomoRunning ? "true" : "false";
  j += ",\"paused\":";
  j += assistantPomoPaused ? "true" : "false";
  j += ",\"phase\":";
  j += String((int)assistantPomoPhase);
  j += ",\"remain\":";
  j += String((unsigned long)sec);
  j += ",\"work\":";
  j += String((int)assistantPomoWorkMin);
  j += ",\"break\":";
  j += String((int)assistantPomoBreakMin);
  j += ",\"label\":\"";
  j += jsonEscape(assistantPomoLabel);
  j += "\"}";
  return j;
}
void assistantSendTodo() {
  String j = "{\"ok\":true,\"items\":[";
  for (uint8_t i = 0; i < assistantTodoCount; i++) {
    if (i) j += ",";
    j += "{\"i\":";
    j += String((int)i);
    j += ",\"text\":\"";
    j += jsonEscape(assistantTodoText[i]);
    j += "\",\"done\":";
    j += assistantTodoDone[i] ? "true" : "false";
    j += "}";
  }
  j += "]}";
  assistantWeb.send(200, "application/json; charset=utf-8", j);
}
void assistantHandleNotify() {
  String t = assistantWeb.hasArg("text") ? assistantWeb.arg("text") : "";
  if (!t.length()) { assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"missing text\"}"); return; }
  bool beep = assistantWeb.hasArg("beep") && assistantWeb.arg("beep") != "0";
  long sec = assistantWeb.hasArg("duration") ? assistantWeb.arg("duration").toInt() : 4;
  if (sec < 1) sec = 1;
  if (sec > 60) sec = 60;
  showAssistantNotice(t, beep, (uint32_t)sec * 1000UL);
  assistantWeb.send(200, "application/json", "{\"ok\":true}");
}
void assistantHandleType() {
  String t = assistantWeb.hasArg("text") ? assistantWeb.arg("text") : "";
  if (!t.length()) { assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"missing text\"}"); return; }
  if (hidLocked) { assistantWeb.send(409, "application/json", "{\"ok\":false,\"error\":\"hid locked\"}"); return; }
  // 只支持 ASCII 可打印字符 + 换行 / Tab（HID 键盘按键映射）
  String out = "";
  for (size_t i = 0; i < t.length() && out.length() < 200; i++) {
    char c = t[i];
    if (c == '\r') continue;
    if (c == '\n') c = '\n';
    if ((uint8_t)c < 0x20 && c != '\n' && c != '\t') continue;
    if ((uint8_t)c > 0x7E) continue;
    out += c;
  }
  if (!out.length()) { assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"no ascii text\"}"); return; }
  for (size_t i = 0; i < out.length(); i++) {
    Keyboard.write((uint8_t)out[i]);
    delay(8);
  }
  Keyboard.releaseAll();
  String j = "{\"ok\":true,\"typed\":" + String((unsigned long)out.length()) + "}";
  assistantWeb.send(200, "application/json", j);
}

// ================= v5.12.0 终端页（第 10 页）：PC 键盘输入 + 设备屏幕输出 =================
// PC 端 pc-term.py 通过 /term HTTP 接口（或串口 TERM 命令）把命令行与输出逐行写入 RAM 环形缓冲；
// 设备屏幕第 10 页显示最近 8 行（每行 26 列，12px 中文字体），编码器旋转滚动历史、单击回最新。
const uint8_t  TERM_CAP = 64;            // 环形缓冲行数（仅 RAM，不写 Flash）
const uint8_t  TERM_VISIBLE = 8;         // 屏幕可见行数
const uint8_t  TERM_COLS = 26;           // 每行列数（ASCII 半角 1 列 ≈ 6px，中文 2 列 ≈ 12px，26 列 ≈ 156px）
const uint8_t  TERM_LINE_LEN = 128;      // 单行 UTF-8 字节上限（26 列全 4 字节 emoji ≈ 104B）
const uint8_t  TERM_KIND_COUNT = 6;      // 0 普通 / 1 命令 / 2 错误 / 3 系统 / 4 成功 / 5 警告
char    termLines[TERM_CAP][TERM_LINE_LEN];
uint8_t termKinds[TERM_CAP];
uint8_t termHead = 0;                    // 下一条写入位置
uint8_t termCount = 0;                   // 当前有效行数（<= TERM_CAP）
uint8_t termScroll = 0;                  // 向上滚动的行数（0 = 跟随最新行）
uint32_t termSeq = 0;                    // 每次追加 / 清空递增（状态查询 / 验证用）
uint32_t termTotal = 0;                  // 生命周期内累计追加行数
uint32_t termLastAt = 0;                 // 最近一次追加时间

// 页面英文键名（DISP? / api/status / 终端状态 / INFO 等共用）
const char* pageKeyName(int page) {
  switch (page) {
    case DPAGE_PC:      return "pc";
    case DPAGE_WEATHER: return "weather";
    case DPAGE_ANIM:    return "anim";
    case DPAGE_NET:     return "net";
    case DPAGE_GAME:    return "game";
    case DPAGE_MUSIC:   return "music";
    case DPAGE_CLOCK:   return "clock";
    case DPAGE_RADIO:   return "radio";
    case DPAGE_TERM:    return "term";
    case DPAGE_STATUS:
    default:            return "status";
  }
}

// 追加一行到环形缓冲：UTF-8 安全复制（不切断多字节序列、控制字符替空格、超长截断）
void termAppendLine(const char* text, uint8_t kind) {
  const uint8_t idx = termHead;
  char* dst = termLines[idx];
  size_t j = 0;
  const uint8_t* p = (const uint8_t*)(text ? text : "");
  while (*p && j + 1 < TERM_LINE_LEN) {
    const uint8_t c = *p;
    size_t n = 1;
    if (c >= 0xF0 && c < 0xF8) n = 4;
    else if (c >= 0xE0) n = 3;
    else if (c >= 0xC0) n = 2;
    if ((c & 0xC0) == 0x80) { p++; continue; }   // 孤立续字节：跳过
    bool ok = true;
    for (size_t k = 1; k < n; k++) {
      if ((p[k] & 0xC0) != 0x80) { ok = false; break; }
    }
    if (!ok) { p++; continue; }
    if (j + n >= TERM_LINE_LEN) break;
    if (n == 1 && (c < 0x20 || c == 0x7F)) { dst[j++] = ' '; p++; continue; }
    memcpy(dst + j, p, n);
    j += n;
    p += n;
  }
  dst[j] = '\0';
  termKinds[idx] = (kind < TERM_KIND_COUNT) ? kind : 0;
  termHead = (uint8_t)((termHead + 1) % TERM_CAP);
  if (termCount < TERM_CAP) termCount++;
  // 滚动位置：新行到达时保持当前查看的历史内容不跳动（相对底部偏移 +1），再钳制到最旧一页
  if (termScroll > 0) termScroll++;
  const uint8_t maxScroll = (termCount > TERM_VISIBLE) ? (uint8_t)(termCount - TERM_VISIBLE) : 0;
  if (termScroll > maxScroll) termScroll = maxScroll;
  termSeq++;
  termTotal++;
  termLastAt = millis();
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
  secondLastDraw = 0;
}

void termClearLines() {
  termHead = 0;
  termCount = 0;
  termScroll = 0;
  termSeq++;
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
  secondLastDraw = 0;
}

void termScrollBy(int delta) {
  const int maxScroll = (termCount > TERM_VISIBLE) ? (int)(termCount - TERM_VISIBLE) : 0;
  int ns = (int)termScroll + delta;
  if (ns < 0) ns = 0;
  if (ns > maxScroll) ns = maxScroll;
  if (ns == (int)termScroll) return;
  termScroll = (uint8_t)ns;
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
  secondLastDraw = 0;
}

void termFollowBottom() {
  if (termScroll == 0) return;
  termScroll = 0;
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
  secondLastDraw = 0;
}

// 自动切到终端页并立即显示内容（清掉切页弹窗，避免遮挡首批输出）
void termFocusPage() {
  if (disp.page == DPAGE_TERM) return;
  displaySetPage(DPAGE_TERM, true, true);
  pageToastPage = -1;
  pageToastUntil = 0;
  modeToastMode = MODE_NONE;
  modeToastUntil = 0;
  disp.dirty = true;
  disp.lastDraw = 0;
  secondDirty = true;
  secondLastDraw = 0;
}

String termStatusJson() {
  String j;
  j.reserve(200);
  j = "{\"ok\":true,\"count\":";
  j += String((int)termCount);
  j += ",\"cap\":";
  j += String((int)TERM_CAP);
  j += ",\"visible\":";
  j += String((int)TERM_VISIBLE);
  j += ",\"cols\":";
  j += String((int)TERM_COLS);
  j += ",\"scroll\":";
  j += String((int)termScroll);
  j += ",\"seq\":";
  j += String((unsigned long)termSeq);
  j += ",\"total\":";
  j += String((unsigned long)termTotal);
  j += ",\"page\":";
  j += String((int)disp.page);
  j += ",\"pageName\":\"";
  j += pageKeyName((int)disp.page);
  j += "\"}";
  return j;
}

// HTTP GET /term：text=... &kind=... 追加（支持 %0A 多行，focus=1 自动切页）；action=clear|bottom|state
void assistantHandleTerm() {
  String action = assistantWeb.hasArg("action") ? assistantWeb.arg("action") : "add";
  action.toLowerCase();
  if (action == "clear") {
    termClearLines();
    assistantWeb.send(200, "application/json; charset=utf-8", termStatusJson());
    return;
  }
  if (action == "bottom" || action == "follow") {
    termFollowBottom();
    assistantWeb.send(200, "application/json; charset=utf-8", termStatusJson());
    return;
  }
  if (action == "state" || action == "status" || action == "query") {
    assistantWeb.send(200, "application/json; charset=utf-8", termStatusJson());
    return;
  }
  if (action != "add") {
    assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"bad action\"}");
    return;
  }
  String text = assistantWeb.hasArg("text") ? assistantWeb.arg("text") : "";
  if (!text.length()) {
    assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"missing text\"}");
    return;
  }
  uint8_t kind = 0;
  if (assistantWeb.hasArg("kind")) {
    String k = assistantWeb.arg("kind");
    k.toLowerCase();
    if (k == "cmd" || k == "1") kind = 1;
    else if (k == "err" || k == "error" || k == "stderr" || k == "2") kind = 2;
    else if (k == "sys" || k == "system" || k == "3") kind = 3;
    else if (k == "ok" || k == "success" || k == "4") kind = 4;
    else if (k == "warn" || k == "warning" || k == "5") kind = 5;
    else kind = 0;
  }
  const bool focus = !(assistantWeb.hasArg("focus") && assistantWeb.arg("focus") == "0");
  if (focus) termFocusPage();
  int added = 0;
  const int total = (int)text.length();
  int start = 0;
  while (start < total && added < 24) {
    int nl = text.indexOf('\n', start);
    String ln = (nl < 0) ? text.substring(start) : text.substring(start, nl);
    ln.replace("\r", "");
    termAppendLine(ln.c_str(), kind);
    added++;
    if (nl < 0) break;
    start = nl + 1;
  }
  String j;
  j.reserve(160);
  j = "{\"ok\":true,\"added\":";
  j += String(added);
  j += ",\"count\":";
  j += String((int)termCount);
  j += ",\"seq\":";
  j += String((unsigned long)termSeq);
  j += ",\"page\":";
  j += String((int)disp.page);
  j += ",\"pageName\":\"";
  j += pageKeyName((int)disp.page);
  j += "\"}";
  assistantWeb.send(200, "application/json; charset=utf-8", j);
}

void cmdTermQuery() {
  txJson(termStatusJson());
}

// 串口：TERM add <kind 0..5> <text>（省略 kind 时默认 0）；TERM clear；TERM scroll ±N；TERM bottom
void cmdTerm(const String& args) {
  String a = args;
  a.trim();
  if (!a.length()) { txErr("empty"); return; }
  if (a == "clear") {
    termClearLines();
    txOk();
    return;
  }
  if (a == "bottom" || a == "follow") {
    termFollowBottom();
    txOk();
    return;
  }
  if (a.startsWith("scroll ")) {
    int d = a.substring(7).toInt();
    if (d == 0) { txErr("bad scroll"); return; }
    termScrollBy(d);
    txOk();
    return;
  }
  if (a.startsWith("add")) {
    String rest = a.substring(3);
    if (rest.length() && rest[0] == ' ') rest = rest.substring(1);
    uint8_t kind = 0;
    String text = rest;
    if (rest.length() >= 2 && rest[0] >= '0' && rest[0] <= '5' && rest[1] == ' ') {
      kind = (uint8_t)(rest[0] - '0');
      text = rest.substring(2);
    } else if (rest.length() == 1 && rest[0] >= '0' && rest[0] <= '5') {
      kind = (uint8_t)(rest[0] - '0');
      text = "";
    }
    termFocusPage();
    termAppendLine(text.c_str(), kind);
    txOk();
    return;
  }
  txErr("unknown field");
}

const char ASSISTANT_HTML[] PROGMEM = R"rawliteral(<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>ESP32-S3 MacroPad 助手</title><style>
*{box-sizing:border-box}body{margin:0;font-family:system-ui,"Segoe UI","Microsoft YaHei",sans-serif;background:#0a1020;color:#e8f0ff;padding:14px}
h1{font-size:17px;margin:4px 0 10px;color:#7dd3fc}.card{background:#121a2f;border:1px solid #263452;border-radius:12px;padding:12px;margin-bottom:12px}
h2{font-size:14px;margin:0 0 8px;color:#c4b5fd}button{background:#2563eb;color:#fff;border:0;border-radius:8px;padding:8px 12px;font-size:13px;margin:2px;cursor:pointer}
button.g{background:#334155}button.r{background:#b91c1c}input,textarea{background:#0b1222;color:#e8f0ff;border:1px solid #334155;border-radius:8px;padding:8px;font-size:13px;width:100%}
.row{display:flex;gap:6px;flex-wrap:wrap;align-items:center}.row input{flex:1;min-width:120px;width:auto}.muted{color:#8ea3c8;font-size:12px}.big{font-size:30px;font-weight:700;color:#22d3ee;font-variant-numeric:tabular-nums}
ul{list-style:none;padding:0;margin:6px 0}li{display:flex;gap:8px;align-items:center;padding:5px 0;border-bottom:1px solid #1f2a44;font-size:13px}li span{flex:1}li.done span{text-decoration:line-through;color:#64748b}
.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}.grid button{width:100%}.snips button{background:#0f766e}.status{font-size:12px;color:#8ea3c8;margin-top:6px}
</style></head><body><h1>ESP32-S3 MacroPad 桌面助手</h1>
<div class="card"><h2>通知与页面</h2><div class="row"><input id="nt" placeholder="输入要显示在屏幕上的通知…" maxlength="80"><button onclick="notify()">发送通知</button></div>
<div class="row" style="margin-top:6px"><label class="muted"><input type="checkbox" id="beep" checked style="width:auto"> 蜂鸣提示</label></div>
<h2 style="margin-top:12px">切换页面</h2><div class="grid"><button class="g" onclick="setPage('status')">状态</button><button class="g" onclick="setPage('pc')">电脑</button><button class="g" onclick="setPage('weather')">天气</button><button class="g" onclick="setPage('anim')">动画</button><button class="g" onclick="setPage('net')">网络</button><button class="g" onclick="setPage('game')">游戏</button><button class="g" onclick="setPage('music')">音乐</button><button class="g" onclick="setPage('clock')">时钟</button><button class="g" onclick="setPage('term')">终端</button></div>
<div class="row" style="margin-top:8px"><span class="muted">亮度</span><input type="range" id="br" min="0" max="100" value="80" onchange="setBright(this.value)" style="flex:1"></div></div>
<div class="card"><h2>终端输出</h2><div class="row"><input id="tm" placeholder="发送一行到设备终端页…" maxlength="80"><button onclick="termSend()">发送</button><button class="g" onclick="termClear()">清空</button></div><div class="muted" style="margin-top:6px">交互式命令行请在电脑运行 pc-term.py（Tab 补全 / 上下历史 / 命令与输出回显）。</div></div>
<div class="card"><h2>番茄钟</h2><div class="big" id="pomo">未开始</div>
<div class="row" style="margin-top:8px"><label class="muted">专注(分)</label><input type="number" id="pw" value="25" min="1" max="180" style="width:70px"><label class="muted">休息(分)</label><input type="number" id="pb" value="5" min="1" max="60" style="width:70px"></div>
<div class="row" style="margin-top:6px"><button onclick="pomo('start')">开始</button><button class="g" onclick="pomo('pause')">暂停</button><button class="g" onclick="pomo('resume')">继续</button><button class="r" onclick="pomo('stop')">停止</button></div></div>
<div class="card"><h2>待办清单</h2><div class="row"><input id="td" placeholder="添加待办…" maxlength="40"><button onclick="addTodo()">添加</button></div><ul id="todos"></ul><button class="g" onclick="showTodos()">在屏幕显示未完成待办</button></div>
<div class="card"><h2>快捷文本（USB 键盘输入 ASCII）</h2><div class="snips" id="snips"></div><div class="row" style="margin-top:6px"><input id="tx" placeholder="自定义要打出的文本…" maxlength="100"><button onclick="typeText(document.getElementById('tx').value)">输入</button></div><div class="muted" style="margin-top:6px">设备会像键盘一样逐字打出（仅 ASCII）；请先切到目标窗口的输入框。</div></div>
<div class="status" id="st">连接设备中…</div>
<script>
const $=id=>document.getElementById(id);const SNIPS=['Hello from MacroPad!','https://github.com/LittleWhite-TT/ESP32-s3-link','user@example.com','谢谢！','best regards,'];let lastPomo='';
$('snips').innerHTML=SNIPS.map(s=>'<button onclick="typeText(this.dataset.t)" data-t="'+s.replace(/"/g,'&quot;')+'">'+s+'</button>').join('');
async function api(u){try{const r=await fetch(u);return await r.json()}catch(e){return null}}
async function notify(){const t=$('nt').value.trim();if(!t)return;const r=await api('/api/notify?text='+encodeURIComponent(t)+'&beep='+($('beep').checked?1:0));$('nt').value='';toast(r&&r.ok?'已发送':'发送失败')}
async function setPage(n){const r=await api('/api/page?n='+encodeURIComponent(n));toast(r&&r.ok?'已切换':'切换失败')}
async function setBright(v){await api('/api/bright?p='+v)}
async function pomo(a){let u='/api/pomodoro?action='+a;if(a==='start'){u+='&work='+$('pw').value+'&break='+$('pb').value}const r=await api(u);refresh()}
async function typeText(t){if(!t)return;const r=await api('/api/type?text='+encodeURIComponent(t));toast(r&&r.ok?'已输入':'输入失败（需解锁且仅 ASCII）')}
async function termSend(){const t=$('tm').value;if(!t.length())return;const r=await api('/term?text='+encodeURIComponent(t));$('tm').value='';toast(r&&r.ok?'已发送':'发送失败')}
async function termClear(){const r=await api('/term?action=clear');toast(r&&r.ok?'已清空':'清空失败')}
async function loadTodos(){const r=await api('/api/todo?action=list');if(!r||!r.items)return;$('todos').innerHTML=r.items.map(it=>'<li class="'+(it.done?'done':'')+'"><input type="checkbox" style="width:auto" '+(it.done?'checked':'')+' onchange="todoAct(\'toggle\','+it.i+')"><span>'+esc(it.text)+'</span><button class="g" onclick="todoAct(\'del\','+it.i+')">删</button></li>').join('')||'<li class="muted">暂无待办</li>'}
function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
async function addTodo(){const t=$('td').value.trim();if(!t)return;await api('/api/todo?action=add&text='+encodeURIComponent(t));$('td').value='';loadTodos()}
async function todoAct(a,i){await api('/api/todo?action='+a+'&idx='+i);loadTodos()}async function showTodos(){await api('/api/todo?action=show');toast('已显示')}
function toast(m){$('st').textContent=m;clearTimeout(window._tt);window._tt=setTimeout(refresh,2000)}
async function refresh(){const s=await api('/api/status');if(!s){$('st').textContent='设备离线或正在重连…';return}
$('br').value=s.bright;const label=s.pomodoro&&s.pomodoro.label?s.pomodoro.label:'专注';if(s.pomodoro&&s.pomodoro.running){const r=s.pomodoro.remain;const mm=String(Math.floor(r/60)).padStart(2,'0'),ss=String(r%60).padStart(2,'0');const ph=s.pomodoro.phase===0?label:'休息';$('pomo').textContent=(s.pomodoro.paused?'已暂停 · ':'')+ph+' '+mm+':'+ss}else{$('pomo').textContent='未开始'}
$('st').textContent='已连接 · 固件 '+s.fw+' · IP '+s.ip+' · 页面 '+s.page}
setInterval(refresh,1000);loadTodos();refresh();
</script></body></html>)rawliteral";

void assistantStart() {
  if (assistantStarted) return;
  if (!assistantRoutesRegistered) {
  assistantWeb.on("/", HTTP_GET, []() { assistantWeb.send_P(200, "text/html; charset=utf-8", ASSISTANT_HTML); });
  assistantWeb.on("/api/status", HTTP_GET, []() {
    String j = "{\"fw\":\"" FW_VERSION "\",\"ip\":\"";
    j += WiFi.localIP().toString();
    j += "\",\"page\":";
    j += String((int)disp.page);
    j += ",\"pageName\":\"";
    j += pageKeyName((int)disp.page);
    j += "\",\"bright\":";
    j += String((int)disp.brightness);
    j += ",\"pomodoro\":";
    j += assistantPomodoroJson();
    j += ",\"todo\":";
    j += String((int)assistantTodoCount);
    j += "}";
    assistantWeb.send(200, "application/json; charset=utf-8", j);
  });
  assistantWeb.on("/api/notify", HTTP_GET, []() { assistantHandleNotify(); });
  assistantWeb.on("/api/page", HTTP_GET, []() {
    String v = assistantWeb.hasArg("n") ? assistantWeb.arg("n") : "";
    int page = -1;
    if (v == "next" || v == "prev") {
      int cur = (int)disp.page;
      const int pcnt = (int)DPAGE_COUNT;
      for (int k = 1; k <= pcnt; k++) {
        int c = (cur + (v == "next" ? k : pcnt - k)) % pcnt;
        if (c == DPAGE_GAME && currentMode != MODE_GAMEPAD) continue;
        page = c; break;
      }
    } else if (v == "status") page = DPAGE_STATUS;
    else if (v == "pc") page = DPAGE_PC;
    else if (v == "weather") page = DPAGE_WEATHER;
    else if (v == "anim") page = DPAGE_ANIM;
    else if (v == "net") page = DPAGE_NET;
    else if (v == "game") page = DPAGE_GAME;
    else if (v == "music") page = DPAGE_MUSIC;
    else if (v == "clock") page = DPAGE_CLOCK;
    else if (v == "radio") page = DPAGE_RADIO;
    else if (v == "term") page = DPAGE_TERM;
    else page = v.toInt();
    if (page < 0 || page >= (int)DPAGE_COUNT || (page == DPAGE_GAME && currentMode != MODE_GAMEPAD)) {
      assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"bad page\"}");
      return;
    }
    displaySetPage(page, true, true);
    assistantWeb.send(200, "application/json", "{\"ok\":true}");
  });
  assistantWeb.on("/api/bright", HTTP_GET, []() {
    int p = assistantWeb.hasArg("p") ? assistantWeb.arg("p").toInt() : -1;
    if (p < 0 || p > 100) { assistantWeb.send(400, "application/json", "{\"ok\":false,\"error\":\"bad brightness\"}"); return; }
    disp.brightness = (uint8_t)p;
    displayApplyBrightness();
    displaySaveSettings();
    assistantWeb.send(200, "application/json", "{\"ok\":true}");
  });
  assistantWeb.on("/api/pomodoro", HTTP_GET, []() {
    String action = assistantWeb.hasArg("action") ? assistantWeb.arg("action") : "state";
    uint32_t now = millis();
    if (action == "start") {
      int w = assistantWeb.hasArg("work") ? assistantWeb.arg("work").toInt() : 25;
      int b = assistantWeb.hasArg("break") ? assistantWeb.arg("break").toInt() : 5;
      if (w < 1) w = 1; if (w > 180) w = 180;
      if (b < 1) b = 1; if (b > 60) b = 60;
      assistantPomoWorkMin = (uint16_t)w;
      assistantPomoBreakMin = (uint16_t)b;
      if (assistantWeb.hasArg("label")) {
        String lb = assistantWeb.arg("label"); lb.trim();
        if (lb.length()) strlcpy(assistantPomoLabel, lb.c_str(), sizeof(assistantPomoLabel));
      }
      assistantPomoRunning = true; assistantPomoPaused = false; assistantPomoPhase = 0;
      assistantPomoRemainMs = (uint32_t)assistantPomoWorkMin * 60000UL;
      assistantPomoLastTick = now;
      String msg = String(assistantPomoLabel) + "开始：" + String(assistantPomoWorkMin) + " 分钟";
      showAssistantNotice(msg, true, 3000);
    } else if (action == "pause") {
      if (assistantPomoRunning) assistantPomoPaused = true;
    } else if (action == "resume") {
      if (assistantPomoRunning && assistantPomoPaused) { assistantPomoPaused = false; assistantPomoLastTick = now; }
    } else if (action == "stop") {
      assistantPomoRunning = false; assistantPomoPaused = false; assistantPomoRemainMs = 0; assistantPomoPhase = 0;
    }
    String j = "{\"ok\":true,\"pomodoro\":" + assistantPomodoroJson() + "}";
    assistantWeb.send(200, "application/json; charset=utf-8", j);
  });
  assistantWeb.on("/api/todo", HTTP_GET, []() {
    String action = assistantWeb.hasArg("action") ? assistantWeb.arg("action") : "list";
    if (action == "add") {
      String t = assistantWeb.hasArg("text") ? assistantWeb.arg("text") : "";
      t.trim();
      if (t.length() && assistantTodoCount < ASSISTANT_TODO_MAX) {
        while (t.length() > 90) {
          int cut = 90;
          while (cut > 0 && (((uint8_t)t[cut]) & 0xC0) == 0x80) cut--;
          t = t.substring(0, cut);
        }
        strlcpy(assistantTodoText[assistantTodoCount], t.c_str(), ASSISTANT_TODO_LEN);
        assistantTodoDone[assistantTodoCount] = false;
        assistantTodoCount++;
        assistantTodoSave();
      }
    } else if (action == "toggle" || action == "del") {
      int idx = assistantWeb.hasArg("idx") ? assistantWeb.arg("idx").toInt() : -1;
      if (idx >= 0 && idx < assistantTodoCount) {
        if (action == "toggle") {
          assistantTodoDone[idx] = !assistantTodoDone[idx];
        } else {
          for (int i = idx; i < assistantTodoCount - 1; i++) {
            strlcpy(assistantTodoText[i], assistantTodoText[i + 1], ASSISTANT_TODO_LEN);
            assistantTodoDone[i] = assistantTodoDone[i + 1];
          }
          assistantTodoCount--;
        }
        assistantTodoSave();
      }
    } else if (action == "clear") {
      assistantTodoCount = 0;
      assistantTodoSave();
    } else if (action == "show") {
      String s = "";
      for (uint8_t i = 0; i < assistantTodoCount; i++) {
        if (assistantTodoDone[i]) continue;
        if (s.length()) s += " / ";
        s += assistantTodoText[i];
        if (s.length() > 130) break;
      }
      if (!s.length()) s = "没有未完成的待办";
      showAssistantNotice(s, true, 5000);
    }
    assistantSendTodo();
  });
  assistantWeb.on("/api/type", HTTP_GET, []() { assistantHandleType(); });
  assistantWeb.on("/term", HTTP_GET, []() { assistantHandleTerm(); });
  assistantWeb.onNotFound([]() { assistantWeb.send(404, "application/json", "{\"ok\":false,\"error\":\"not found\"}"); });
  assistantRoutesRegistered = true;
  }
  assistantWeb.begin();
  assistantStarted = true;
  txEventf("[ASSIST] HTTP server started: http://%s/", WiFi.localIP().toString().c_str());   // v5.11.0：走发送队列，避免插进正在发送的 JSON 响应
}
void assistantStop() {
  if (!assistantStarted) return;
  assistantWeb.stop();
  assistantStarted = false;
}
void assistantTick(uint32_t now) {
  // WiFi 连接状态变化时重启 HTTP 服务
  bool connected = (wifiState == WS_CONNECTED && wifiOn);
  if (connected && !assistantWifiPrev) {
    assistantStop();
    assistantStart();
  } else if (!connected && assistantWifiPrev) {
    assistantStop();
  }
  assistantWifiPrev = connected;
  if (connected && assistantStarted) assistantWeb.handleClient();
  // 番茄钟计时
  if (assistantPomoRunning && !assistantPomoPaused) {
    uint32_t delta = now - assistantPomoLastTick;
    assistantPomoLastTick = now;
    if (delta > 5000) delta = 5000;
    if (delta > 0) {
      if (assistantPomoRemainMs > delta) {
        assistantPomoRemainMs -= delta;
      } else {
        assistantPomoRemainMs = 0;
        if (assistantPomoPhase == 0) {
          assistantPomoPhase = 1;
          assistantPomoRemainMs = (uint32_t)assistantPomoBreakMin * 60000UL;
          String msg = String(assistantPomoLabel) + "结束，休息 " + String(assistantPomoBreakMin) + " 分钟";
          showAssistantNotice(msg, true, 6000);
          tone(BUZZER_PIN, 1568, 180);
        } else {
          assistantPomoPhase = 0;
          assistantPomoRemainMs = (uint32_t)assistantPomoWorkMin * 60000UL;
          String msg = String("休息结束，继续") + String(assistantPomoLabel);
          showAssistantNotice(msg, true, 6000);
          tone(BUZZER_PIN, 2093, 200);
        }
      }
    }
  }
}
static inline bool assistantNoticeActive(uint32_t now) {
  return assistantNotice[0] && (int32_t)(assistantNoticeUntil - now) > 0;
}
static inline bool assistantOverlaySliding(uint32_t now) {
  if (!assistantNoticeActive(now)) return false;
  const uint32_t elapsed = now - assistantNoticeStart;
  const uint32_t remain = (uint32_t)(assistantNoticeUntil - now);
  return elapsed < ASSISTANT_SLIDE_IN_MS || remain < ASSISTANT_SLIDE_OUT_MS;
}
static inline bool assistantOverlayAnimating(uint32_t now) {
  if (assistantOverlaySliding(now)) return true;
  if (otaState == OTA_DOWNLOADING) return true;
  if (otaState == OTA_ERROR && (uint32_t)(now - otaErrorAt) < 5000) return true;
  if (otaState == OTA_DONE && (uint32_t)(now - otaDoneAt) < 1500) return true;
  return false;
}

// v5.9.1：浮层已改为合成进离屏画布（随页面整帧一次推送），这里只负责请求重绘：
// 通知出现 / 滑入滑出动画期间 / 到期时标记 dirty，页面重绘时自动带上浮层，不再直接刷 tft 造成频闪。
void assistantDisplayTick(uint32_t now) {
  if (!disp.present) return;
  static bool noticeShown = false;
  static bool otaOverlayShown = false;
  static int otaOverlayProgress = -1;
  static OtaState otaOverlayState = OTA_IDLE;
  const bool noticeAlive = assistantNoticeActive(now);
  if (noticeAlive) {
    const uint32_t elapsed = now - assistantNoticeStart;
    const uint32_t remain = (uint32_t)(assistantNoticeUntil - now);
    const bool animating = elapsed < ASSISTANT_SLIDE_IN_MS || remain < ASSISTANT_SLIDE_OUT_MS;
    bool wantRedraw = false;
    if (!noticeShown) {
      noticeShown = true;
      wantRedraw = true;
    } else if (animating && (uint32_t)(now - assistantNoticeLastDraw) >= 33UL) {
      wantRedraw = true;
    }
    if (wantRedraw) {
      assistantNoticeLastDraw = now;
      disp.dirty = true;
      disp.lastDraw = 0;
      menuNeedsRedraw = true;
      if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
    }
  } else if (noticeShown || assistantNotice[0]) {
    noticeShown = false;
    if (assistantNotice[0]) assistantNotice[0] = '\0';
    assistantNoticeLastDraw = 0;
    disp.dirty = true;
    disp.lastDraw = 0;
    menuNeedsRedraw = true;
    if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  }
  const bool otaShow = (otaState == OTA_DOWNLOADING) ||
                       (otaState == OTA_ERROR && (uint32_t)(now - otaErrorAt) < 5000) ||
                       (otaState == OTA_DONE && (uint32_t)(now - otaDoneAt) < 1500);
  if (otaShow) {
    const int prog = (otaState == OTA_DOWNLOADING) ? otaProgress : -1;
    if (!otaOverlayShown || otaOverlayProgress != prog || otaOverlayState != otaState) {
      otaOverlayShown = true;
      otaOverlayProgress = prog;
      otaOverlayState = otaState;
      disp.dirty = true;
      disp.lastDraw = 0;
      menuNeedsRedraw = true;
      if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
    }
  } else if (otaOverlayShown) {
    otaOverlayShown = false;
    otaOverlayProgress = -1;
    otaOverlayState = OTA_IDLE;
    disp.dirty = true;
    disp.lastDraw = 0;
    menuNeedsRedraw = true;
    if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  }
}

// ================= 旋转编码器硬件层 =================
static const int8_t ENC_QUAD_TABLE[16] DRAM_ATTR = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

static inline uint8_t IRAM_ATTR readEncoderABISR() {
  uint8_t a = gpio_get_level((gpio_num_t)ENC_CLK_PIN) ? 1 : 0;
  uint8_t b = gpio_get_level((gpio_num_t)ENC_DT_PIN) ? 1 : 0;
  return (uint8_t)((a << 1) | b);
}

void IRAM_ATTR encoderISR() {
  uint8_t currAB = readEncoderABISR();
  uint8_t index = (uint8_t)((encPrevAB << 2) | currAB);
  int8_t step = ENC_QUAD_TABLE[index & 0x0F];
  encPrevAB = currAB;

  if (step != 0) {
    encTransitionAccum += step;
    if (encTransitionAccum > 64) encTransitionAccum = 64;
    if (encTransitionAccum < -64) encTransitionAccum = -64;
  }
}

uint8_t readEncoderAB() {
  uint8_t a = digitalRead(ENC_CLK_PIN) ? 1 : 0;
  uint8_t b = digitalRead(ENC_DT_PIN) ? 1 : 0;
  return (uint8_t)((a << 1) | b);
}

void syncEncoderState() {
  noInterrupts();
  encTransitionAccum = 0;
  encPrevAB = readEncoderAB();
  interrupts();
}

void setupEncoderInterrupts() {
  syncEncoderState();
  attachInterrupt(digitalPinToInterrupt(ENC_CLK_PIN), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT_PIN), encoderISR, CHANGE);
}

// ---------- 摇杆 / 十字键脉冲 ----------
// 编码器只有“转一下”，而摇杆是绝对量：推一下再回中，靠定时复位实现，不阻塞主循环。
void applyAxis(AxisKind kind, int8_t value) {
  switch (kind) {
    case AX_LEFT_X:  Gamepad.leftStick(value, 0); break;
    case AX_RIGHT_X: Gamepad.rightStick(value, 0); break;
    case AX_HAT:     Gamepad.hat((uint8_t)value); break;
    default: break;
  }
}

void gamepadAxisPulse(AxisKind kind, int8_t value, uint32_t holdMs) {
  if (hidLocked) { hidLockedHint(); return; }
  applyAxis(kind, value);
  axisPulse.kind = kind;
  axisPulse.value = value;
  axisPulse.until = millis() + holdMs;
}

void processAxisPulse(uint32_t now) {
  if (axisPulse.kind == AX_NONE) return;
  if ((int32_t)(now - axisPulse.until) < 0) return;
  applyAxis(axisPulse.kind, (int8_t)HAT_CENTER);
  axisPulse.kind = AX_NONE;
}

void executeNeutral(int idx) {
  if (idx < 0 || idx >= 10) return;
  // 绑定了动作（内置动作 / 自定义快捷键）时优先走动作通道，
  // 这样键盘映射模式也能用媒体键、也能被双击/长按复用。
  if (neutralAction[idx] != NEUTRAL_USE_COMBO) {
    executeAction(neutralAction[idx]);
    return;
  }
  if (neutralMap[idx].key == 0) return;
  executeKeyCombo(neutralMap[idx].mods, neutralMap[idx].key);
}

void executeEncAction(int action, int direction) {
  if (direction == 0) return;

  // 亮度是唯一需要系统级支持的一项：标准 HID 无法调节外部显示器亮度。
  // 保留事件输出，便于将来由上位机接管；网页端已禁用该选项。
  if (action == 1) {
    txEventf("BRIGHTNESS:%d", direction);
    return;
  }

  if (hidLocked) { hidLockedHint(); return; }

  switch (action) {
    case 0:
      tapConsumer(direction > 0 ? CONSUMER_CONTROL_VOLUME_INCREMENT
                                : CONSUMER_CONTROL_VOLUME_DECREMENT);
      break;
    case 2:
      // 原生鼠标滚轮（v2.1 起不再依赖辅助程序）
      Mouse.move(0, 0, (int8_t)(direction > 0 ? 1 : -1));
      break;
    case 3:
      executeKeyCombo(0x01, direction > 0 ? '+' : '-');
      break;
    case 4:
      executeKeyCombo(0x09, direction > 0 ? KEY_RIGHT_ARROW : KEY_LEFT_ARROW);
      break;
    case 5:
      executeKeyCombo(direction > 0 ? 0x01 : 0x03, KEY_TAB);
      break;
    case 7:
      // 横向滚动：按住 Shift 再滚轮（浏览器 / 编辑器通用），
      // 不用 pan 参数，兼容 arduino-esp32 2.x 的 USBHIDMouse API。
      Keyboard.press(KEY_LEFT_SHIFT);
      delay(HID_HOLD_MS);
      Mouse.move(0, 0, (int8_t)(direction > 0 ? 1 : -1));
      delay(HID_HOLD_MS);
      hidReleaseKeyboard();
      break;
    case 8:
      // 手柄左摇杆 X：点一下再回中
      gamepadAxisPulse(AX_LEFT_X, (int8_t)(direction > 0 ? 100 : -100), 90);
      break;
    case 9:
      // 手柄十字键左右
      gamepadAxisPulse(AX_HAT, (int8_t)(direction > 0 ? HAT_RIGHT : HAT_LEFT), 90);
      break;
    default:
      break;
  }
}

void processEncoderRotation(uint32_t now) {
  const int mIdx = modeIndex(currentMode);
  // v5.5：时钟工具全屏界面（秒表/倒计时）内旋转不产生 HID、不做菜单导航
  const bool inClockTool = (uiMode == UI_NORMAL && clockToolView != 0);
  const bool menuNav = (uiMode != UI_NORMAL);
  // v5.11.0：收音机页旋转编码器 = 手动调频（87.5–108.0MHz，0.1MHz/格），不产生 HID 输出
  const bool radioPageTune = (uiMode == UI_NORMAL && clockToolView == 0 && disp.page == DPAGE_RADIO);
  // v5.12.0：终端页旋转编码器 = 滚动历史输出（每格 1 行），不产生 HID 输出
  const bool termPageScroll = (uiMode == UI_NORMAL && clockToolView == 0 && disp.page == DPAGE_TERM);
  if (mIdx < 0 && !menuNav && !inClockTool && !radioPageTune && !termPageScroll) {
    noInterrupts();
    encTransitionAccum = 0;
    interrupts();
    return;
  }

  int16_t detents = 0;
  noInterrupts();
  while (encTransitionAccum >= ENC_TRANSITIONS_PER_DETENT && detents < 8) {
    encTransitionAccum -= ENC_TRANSITIONS_PER_DETENT;
    detents++;
  }
  while (encTransitionAccum <= -ENC_TRANSITIONS_PER_DETENT && detents > -8) {
    encTransitionAccum += ENC_TRANSITIONS_PER_DETENT;
    detents--;
  }
  interrupts();

  if (!detents) return;

  // 时钟工具全屏界面：吞掉旋转，不做任何动作
  if (inClockTool) return;

  // v5.12.0：终端页编码器旋转——正转（顺时针）向上翻历史行，反转回到较新行；单击编码器直接回到最新
  if (termPageScroll) {
    termScrollBy(detents);
    return;
  }

  // v5.11.0 / v5.11.1：收音机页编码器旋转——默认调频段（每格 ±0.1MHz，87.5 / 108.0 钳制，调谐后 pc-agent 自动切台）；
  // 单击编码器切到「调音量」模式后旋转改为调音量（每格 ±2%，0..100 钳制，写 NVS radioVol，pc-agent 写入电脑默认播放设备系统主音量），
  // 再单击编码器切回调频段。
  if (radioPageTune) {
    int steps = detents;
    if (steps > 8) steps = 8;
    if (steps < -8) steps = -8;
    if (radioEncVolMode) {
      int nv = (int)radioVolume + steps * 2;
      if (nv < 0) nv = 0;
      if (nv > 100) nv = 100;
      radioSetVolume(nv);
    } else {
      int nf = (int)radioFreqX10 + steps;
      if (nf < (int)RADIO_FREQ_MIN_X10) nf = (int)RADIO_FREQ_MIN_X10;
      if (nf > (int)RADIO_FREQ_MAX_X10) nf = (int)RADIO_FREQ_MAX_X10;
      radioApplyFreq((uint16_t)nf);
    }
    return;
  }

  // 屏幕系统菜单打开时：旋转只用于菜单选择 / 调值，不产生任何 HID 输出。
  // 菜单里按“每格一步”处理，不做加速倍率，方便精确选择。
  if (menuNav) {
    menuRotate(detents > 0 ? 1 : -1);
    return;
  }

  static uint32_t lastDetentAt = 0;
  uint32_t interval = lastDetentAt ? now - lastDetentAt : 999;
  lastDetentAt = now;

  int multiplier = 1;
  if (interval < 35) multiplier = 4;
  else if (interval < 75) multiplier = 2;

  int sign = detents > 0 ? 1 : -1;
  int count = abs(detents) * multiplier;
  if (count > 12) count = 12;

  for (int i = 0; i < count; i++) {
    executeEncAction(encActionMode[mIdx], sign);
  }
  lastEncChange = now;
}

// ================= 模式管理 =================
const char* modeName(Mode mode) {
  switch (mode) {
    case MODE_MACRO: return "macro";
    case MODE_GAMEPAD: return "gamepad";
    case MODE_NEUTRAL: return "neutral";
    case MODE_ERROR: return "error";
    case MODE_NONE:
    default: return "none";
  }
}

int modeIndex(Mode mode) {
  switch (mode) {
    case MODE_MACRO:   return 0;
    case MODE_GAMEPAD: return 1;
    case MODE_NEUTRAL: return 2;
    default: return -1;
  }
}

Mode readModeFromPins() {
  // v5.2：每次采样多读 3 次取多数，降低模式开关触点抖动 / 长线干扰导致的偶发误判
  int m = 0, g = 0;
  for (int i = 0; i < 3; i++) {
    if (digitalRead(MODE_MACRO_PIN) == LOW) m++;
    if (digitalRead(MODE_GAMEPAD_PIN) == LOW) g++;
    delayMicroseconds(40);
  }
  const bool macroOn = (m >= 2);
  const bool gamepadOn = (g >= 2);

  if (macroOn && !gamepadOn) return MODE_MACRO;
  if (gamepadOn && !macroOn) return MODE_GAMEPAD;
  if (!macroOn && !gamepadOn) return MODE_NEUTRAL;
  return MODE_ERROR;
}

void updateMode(bool force) {
  Mode sampledMode = readModeFromPins();

  if (!force) {
    if (sampledMode != pendingMode) {
      pendingMode = sampledMode;
      pendingModeStableReads = 1;
      return;
    }
    if (pendingModeStableReads < MODE_STABLE_READS_REQUIRED + 1) {
      pendingModeStableReads++;
      return;
    }
    if (sampledMode == currentMode) return;
  }

  pendingMode = sampledMode;
  pendingModeStableReads = MODE_STABLE_READS_REQUIRED + 1;

  Mode newMode = sampledMode;
  Mode oldMode = currentMode;

  if (oldMode == MODE_GAMEPAD || newMode != oldMode) resetHIDStates();

  currentMode = newMode;
  syncEncoderState();
  modeChangeCount++;
  disp.dirty = true;   // 状态页顶栏 / 键位提示随模式变化立即重绘
  displaySyncModeChange(oldMode, newMode);   // v5.1：进入手柄自动显示游戏页；离开手柄离开游戏页

  for (int i = 0; i < 10; i++) {
    bool held = btnStates[i].debouncedState;
    advBtnStates[i] = {held, millis(), 0, 0, false, false};
    btnStates[i].armedForPress = !held;
    btnStates[i].candidateState = held;
    btnStates[i].rawState = held;
    btnStates[i].stableSamples = STABLE_SAMPLE_COUNT;
    btnStates[i].candidateSince = millis();
    btnStates[i].pressGeneration = 0;
    btnStates[i].dispatchedGeneration = 0;
  }

  // LED 指示灯：受菜单“LED 指示灯”开关（ledEnabled）控制
  applyModeLeds();

  if (oldMode != newMode) {
    if (oldMode != MODE_NONE) {
      // 开机首次上电不弹窗；只有真正切档时才弹出短暂提示（约 1.6s 后自动消失）
      showModeToast(newMode);
      disp.lastDraw = 0;
      disp.dirty = true;
      menuNeedsRedraw = true;
      if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
    }
    if (modeIndex(currentMode) >= 0) announceMode(currentMode);
  }
}

// ================= 串口配置协议 =================
int parsePairs(const String& body, KvPair* out, int maxPairs) {
  int n = 0;
  int start = 0;
  while (start <= (int)body.length() && n < maxPairs) {
    int semi = body.indexOf(';', start);
    String token = (semi < 0) ? body.substring(start) : body.substring(start, semi);
    token.trim();
    if (token.length()) {
      int eq = token.indexOf('=');
      if (eq > 0) {
        out[n].key = token.substring(0, eq);
        out[n].key.trim();
        out[n].value = token.substring(eq + 1);
        out[n].value.trim();
        n++;
      }
    }
    if (semi < 0) break;
    start = semi + 1;
  }
  return n;
}

// v5.8.2：十六进制自由文本解码（用于 SSID / 密码 / 城市 / 时区，避免 ; = 空格被键值协议破坏）
static int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool decodeHexString(const String& hex, String& out, size_t maxBytes) {
  if (hex.length() % 2 != 0) return false;
  const size_t n = hex.length() / 2;
  if (n > maxBytes) return false;
  out = "";
  out.reserve(n);
  for (size_t i = 0; i < n; i++) {
    const int hi = hexNibble(hex[(int)(i * 2)]);
    const int lo = hexNibble(hex[(int)(i * 2 + 1)]);
    if (hi < 0 || lo < 0) return false;
    const uint8_t b = (uint8_t)((hi << 4) | lo);
    if (b == 0) return false;
    out += (char)b;
  }
  return true;
}

const String* pairValue(const KvPair* kv, int n, const char* key) {
  for (int i = 0; i < n; i++) {
    if (kv[i].key == key) return &kv[i].value;
  }
  return nullptr;
}

// 严格整数解析：整段必须是十进制整数（可带正负号），不接受 "12abc" 之类
bool parseIntStrict(const String& s, int& out) {
  int len = (int)s.length();
  if (len <= 0) return false;
  int i = 0;
  bool neg = false;
  if (s[0] == '-' || s[0] == '+') { neg = (s[0] == '-'); i = 1; }
  if (i >= len) return false;
  long v = 0;
  for (; i < len; i++) {
    char c = s[i];
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
    if (v > 100000000L) return false;
  }
  out = (int)(neg ? -v : v);
  return true;
}

int parseIntArg(const String& args, const char* key) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* v = pairValue(kv, n, key);
  if (v) return v->toInt();
  String t = args;
  t.trim();
  return t.toInt();
}

int modeIndexFromString(const String& s) {
  if (s == "macro" || s == "0") return 0;
  if (s == "gamepad" || s == "1") return 1;
  if (s == "neutral" || s == "2") return 2;
  return -1;
}

void cmdMode() {
  txJson(String("{\"mode\":\"") + modeName(currentMode) + "\"}");
}

void cmdStatus() {
  String j;
  j.reserve(420);
  j = "{\"mode\":\"";
  j += modeName(currentMode);
  j += "\",\"uptime\":";
  j += String((unsigned long)(millis() / 1000UL));
  j += ",\"heap\":";
  j += String((unsigned long)ESP.getFreeHeap());
  j += ",\"minHeap\":";
  j += String((unsigned long)ESP.getMinFreeHeap());
  j += ",\"modeChanges\":";
  j += String((unsigned long)modeChangeCount);
  // v5.2 诊断：模式开关两脚原始电平（0 = 被开关拉到 GND / 对应档位激活，1 = 上拉释放）
  j += ",\"pin8\":"; j += (digitalRead(MODE_MACRO_PIN) == LOW) ? "0" : "1";
  j += ",\"pin9\":"; j += (digitalRead(MODE_GAMEPAD_PIN) == LOW) ? "0" : "1";
  j += ",\"sound\":";
  j += keySoundEnabled ? "true" : "false";
  j += ",\"pressed\":[";
  for (int i = 0; i < 10; i++) {
    j += btnStates[i].debouncedState ? "1" : "0";
    if (i < 9) j += ",";
  }
  j += "],\"counts\":[";
  for (int i = 0; i < 10; i++) {
    j += String((unsigned long)btnClickCounts[i]);
    if (i < 9) j += ",";
  }
  j += "],\"link\":\"usb\",\"lock\":";
  j += hidLocked ? "true" : "false";
  j += ",\"resetReason\":\"";
  j += resetReasonStr;
  j += "\",\"bootCount\":"; j += String((unsigned long)bootCount);
  j += ",\"crashStreak\":"; j += String((unsigned long)crashStreak);
  j += ",\"safeMode\":"; j += safeModeBoot ? "true" : "false";
  j += ",\"version\":\"";
  j += FW_VERSION;
  j += "\"}";
  txJson(j);
}

void cmdButtons() {
  String j;
  j.reserve(260);
  j = "{\"pressed\":[";
  for (int i = 0; i < 10; i++) {
    j += btnStates[i].debouncedState ? "1" : "0";
    if (i < 9) j += ",";
  }
  j += "],\"counts\":[";
  for (int i = 0; i < 10; i++) {
    j += String((unsigned long)btnClickCounts[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdMacro(const String& modeArg) {
  int idx = modeIndexFromString(modeArg);
  if (idx < 0) { txErr("bad mode"); return; }
  static const char* names[3] = {"macro", "gamepad", "neutral"};

  String j;
  j.reserve(300);
  if (idx == 0) {
    j = "{\"btn\":[";
    for (int i = 0; i < 10; i++) {
      j += String(btnAction[i]);
      if (i < 9) j += ",";
    }
    j += "],";
  } else {
    j = "{";
    if (idx == 1) {
      // 手柄模式下顺便带出按键映射，网页不用多发一条命令
      j += "\"btnMap\":[";
      for (int i = 0; i < 10; i++) {
        j += String((int)gamepadBtnMap[i]);
        if (i < 9) j += ",";
      }
      j += "],";
    }
  }
  j += "\"enc\":";
  j += String(encActionMode[idx]);
  j += ",\"encSw\":";
  j += String(encSwActionMode[idx]);
  j += ",\"mode\":\"";
  j += names[idx];
  j += "\"}";
  txJson(j);
}

void cmdAdvanced() {
  String j;
  j.reserve(520);
  j = "{\"flags\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnAdvancedFlags[i]);
    if (i < 9) j += ",";
  }
  j += "],\"double\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnDoubleAction[i]);
    if (i < 9) j += ",";
  }
  j += "],\"long\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnLongAction[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdMaps() {
  String j;
  j.reserve(1000);
  j = "[";
  for (int i = 0; i < 10; i++) {
    j += "{\"idx\":";
    j += String(i);
    j += ",\"mods\":";
    j += String(neutralMap[i].mods);
    j += ",\"key\":";
    j += String(neutralMap[i].key);
    j += ",\"action\":";
    j += String((int)neutralAction[i]);
    j += ",\"name\":\"";
    j += jsonEscape(neutralMap[i].name);
    j += "\"}";
    if (i < 9) j += ",";
  }
  j += "]";
  txJson(j);
}

// 手柄模式：读取 / 设置“实体按键 -> HID 手柄按钮号”
void cmdGameMaps() {
  String j;
  j.reserve(140);
  j = "{\"btn\":[";
  for (int i = 0; i < 10; i++) {
    j += String((int)gamepadBtnMap[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdSetGamepadMap(const String& args) {
  KvPair kv[4];
  int n = parsePairs(args, kv, 4);
  const String* pIdx = pairValue(kv, n, "idx");
  const String* pBtn = pairValue(kv, n, "btn");
  if (!pIdx || !pBtn) { txErr("missing idx/btn"); return; }

  int idx = pIdx->toInt();
  int btn = pBtn->toInt();
  if (idx < 0 || idx > 9 || !validGamepadButton(btn)) { txErr("invalid"); return; }

  gamepadBtnMap[idx] = (int16_t)btn;
  saveCoreConfigNVS();
  txOk();
}

void cmdResetGamepadMap() {
  for (int i = 0; i < 10; i++) gamepadBtnMap[i] = (int16_t)i;
  saveCoreConfigNVS();
  txOk();
}

void cmdCustoms() {
  String j;
  j.reserve(2800);
  j = "[";
  bool first = true;
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    if (!customMacros[i].enabled) continue;
    if (!first) j += ",";
    first = false;
    j += "{\"id\":";
    j += String(i);
    j += ",\"action\":";
    j += String(CUSTOM_ACTION_BASE + i);
    j += ",\"mods\":";
    j += String(customMacros[i].mods);
    j += ",\"key\":";
    j += String(customMacros[i].key);
    j += ",\"name\":\"";
    j += jsonEscape(customMacros[i].name);
    j += "\"}";
  }
  j += "]";
  txJson(j);
}

void cmdSound() {
  txJson(String("{\"enabled\":") + (keySoundEnabled ? "true}" : "false}"));
}

void cmdInfo() {
  String j;
  j.reserve(4200);
  j = "{\"version\":\"";
  j += FW_VERSION;
  j += "\",\"build\":\"";
  j += FW_BUILD;
  j += "\",\"protocol\":";
  j += String(FW_PROTOCOL);
  j += ",\"builtinActions\":";
  j += String(BUILTIN_ACTION_COUNT);
  j += ",\"customMax\":";
  j += String(CUSTOM_MACRO_MAX);
  j += ",\"buttons\":10,\"transport\":\"usb-serial\",\"wifi\":true";
  j += ",\"serial\":\""; j += usbSerial;
  j += "\",\"manufacturer\":\"LittleWhite-TT\",\"product\":\"ESP32-S3 MacroPad\"";
  j += ",\"resetReason\":\""; j += resetReasonStr; j += "\"";
  j += ",\"bootCount\":"; j += String((unsigned long)bootCount);
  j += ",\"crashStreak\":"; j += String((unsigned long)crashStreak);
  j += ",\"safeMode\":"; j += safeModeBoot ? "true" : "false";
  j += ",\"fs\":"; j += fsReady ? "true" : "false";
  j += ",\"fsTotal\":"; j += String((unsigned long)(fsReady ? LittleFS.totalBytes() : 0));
  j += ",\"fsUsed\":"; j += String((unsigned long)(fsReady ? LittleFS.usedBytes() : 0));
  j += ",\"assistantPort\":80";
  j += ",\"bootAnim\":true,\"bootStyle\":"; j += String((int)bootStyle);
  j += ",\"bootStyleName\":\""; j += bootStyleNameCn(bootStyle); j += "\"";
  // 屏幕能力：网页 / 电脑端脚本据此判断是否支持显示相关命令
  j += ",\"display\":{\"driver\":\"ST7735S\",\"width\":160,\"height\":128,\"pages\":10,\"second\":true}";
  // 能力位：网页据此隐藏固件不支持的功能，避免新旧搭配时刷 ERR。
  j += ",\"caps\":[\"lock\",\"mouse\",\"action-map\",\"neutral-advanced\",\"gamepad-map\",\"enc-extra\",\"display\",\"pc-stats\",\"weather\",\"anim-stream\",\"wifi\",\"ntp\",\"aqi\",\"screen-menu\",\"utf8\",\"game-mode\",\"enc-dblclick\",\"game-hub\",\"game-ets2\",\"game-cs2\",\"anim-presets\",\"music-mode\",\"clock-mode\",\"lunar\",\"clock-tools\",\"quick-settings\",\"music-style\",\"music-spectrum\",\"perf-stats\",\"boot-styles\",\"wifi-hex\",\"usb-identity\",\"reset-diag\",\"async-weather\",\"ota\",\"littlefs\",\"anim-store\",\"profiles\",\"assistant\",\"game-gauge-styles\",\"game-param-vis\",\"game-triple-click\",\"pc-styles\",\"net-styles\",\"music-vis\",\"music-styles-9\",\"clock-hub\",\"second-screen\",\"second-bright\",\"second-tone\",\"radio\",\"radio-region\",\"local-time\",\"rgb-led\",\"anim-source\",\"anim-ack\",\"terminal\",\"gamepad-action\",\"ota-upload\"]";
  // v5.3：游戏中心预设与内置动画预设列表
  j += ",\"games\":[";
  for (int i = 0; i < (int)GAME_SEL_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"key\":\""; j += gameSelKeyName(i); j += "\",\"name\":\""; j += gameSelTitle(i); j += "\"}";
  }
  j += "],\"animPresets\":[";
  for (int i = 0; i < (int)ANIM_BUILTIN_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += animPresetNameCn(i); j += "\"}";
  }
  j += "],\"weatherStyles\":[";
  for (int i = 0; i < (int)WEATHER_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += weatherStyleNameCn(i); j += "\"}";
  }
  j += "],\"clockStyles\":[";
  for (int i = 0; i < (int)CLOCK_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += clockStyleNameCn(i); j += "\"}";
  }
  j += "],\"musicStyles\":[";
  for (int i = 0; i < (int)MUSIC_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += musicStyleNameCn(i); j += "\"}";
  }
  j += "],\"countdownStyles\":[";
  for (int i = 0; i < (int)COUNTDOWN_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += countdownStyleNameCn(i); j += "\"}";
  }
  j += "],\"stopwatchStyles\":[";
  for (int i = 0; i < (int)STOPWATCH_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += stopwatchStyleNameCn(i); j += "\"}";
  }
  j += "],\"alarmSounds\":[";
  for (int i = 0; i < (int)ALARM_SOUND_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += alarmSoundNameCn(i); j += "\"}";
  }
  j += "],\"clockInfoStyles\":[";
  for (int i = 0; i < (int)CLOCK_INFO_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += clockInfoStyleNameCn(i); j += "\"}";
  }
  j += "],\"bootStyles\":[";
  for (int i = 0; i < (int)BOOT_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += bootStyleNameCn(i); j += "\"}";
  }
  j += "],\"pcStyles\":[";
  for (int i = 0; i < (int)PC_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += pcStyleNameCn(i); j += "\"}";
  }
  j += "],\"netStyles\":[";
  for (int i = 0; i < (int)NET_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += netStyleNameCn(i); j += "\"}";
  }
  j += "],\"gameGaugeStyles\":[";
  for (int i = 0; i < (int)GAME_GAUGE_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += gameGaugeStyleNameCn(i); j += "\"}";
  }
  j += "],\"gameSettings\":[";
  for (int g = 0; g < 3; g++) {
    if (g) j += ",";
    j += "{\"id\":"; j += String(g); j += ",\"key\":\""; j += gameSelKeyName(g); j += "\",\"style\":"; j += String((int)gameStyle[g]);
    j += ",\"vis\":"; j += String((int)gameVis[g]);
    j += ",\"params\":[";
    const uint8_t pc = gameParamCount((uint8_t)g);
    for (uint8_t b = 0; b < pc; b++) {
      if (b) j += ",";
      j += "{\"bit\":"; j += String((int)b); j += ",\"name\":\""; j += gameParamLabelCn((uint8_t)g, b); j += "\"}";
    }
    j += "]}";
  }
  j += "],\"musicVis\":"; j += String((int)musicVis);
  j += ",\"pcStyle\":"; j += String((int)pcStyle);
  j += ",\"netStyle\":"; j += String((int)netStyle);
  // v5.10.6：板载 WS2812 RGB 灯（灯效列表 / 引脚 / 复用方式）
  j += ",\"rgbModes\":[";
  for (int i = 0; i < (int)RGB_MODE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += rgbModeNameCn(i); j += "\"}";
  }
  j += "],\"rgbPin\":"; j += String((int)RGB_LED_PIN);
  {
    const char* share = "off";
#if RGB_LED_ENABLE && (RGB_LED_PIN >= 0)
    share = rgbShareTft2Bl() ? "bl" : (rgbShareTft2Cs() ? "cs" : "gpio");
#endif
    j += ",\"rgbShare\":\""; j += share; j += "\"";
  }
  // v5.11.0：收音机 FM（主题列表 / 电台表：频率严格位于 87.5–108.0MHz 合法广播频段）
  // v5.11.3：全国 32 个电台地区——radioRegions 返回全部地区 {id,name,count}，radioStations 仅返回当前地区电台（id 为地区内序号）
  j += ",\"radioStyles\":[";
  for (int i = 0; i < (int)RADIO_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += radioStyleNameCn(i); j += "\"}";
  }
  j += "],\"radioRegion\":"; j += String((int)radioRegion);
  j += ",\"radioRegionName\":\""; j += RADIO_REGIONS[radioRegion].name; j += "\"";
  j += ",\"radioRegions\":[";
  for (int i = 0; i < (int)RADIO_REGION_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += RADIO_REGIONS[i].name; j += "\",\"count\":"; j += String((int)RADIO_REGIONS[i].count); j += "}";
  }
  j += "],\"radioStations\":[";
  for (int i = 0; i < radioRegionCount(radioRegion); i++) {
    if (i) j += ",";
    const RadioStation* st = radioStationAt(i);
    if (!st) continue;
    const uint16_t f = st->freqX10;
    j += "{\"id\":"; j += String(i); j += ",\"freq\":"; j += String((int)(f / 10)); j += "."; j += String((int)(f % 10));
    j += ",\"freqX10\":"; j += String((int)f); j += ",\"name\":\""; j += st->name; j += "\"}";
  }
  j += "],\"radioBand\":[87.5,108.0],\"radioStep\":0.1";
  // v5.11.0：收音机控制动作（按键动作编号 38..42；保持 builtinActions=18 / 自定义动作 18..37 不变）
  j += ",\"radioKeyActions\":[";
  for (int i = 0; i < (int)RADIO_ACTION_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String((int)(RADIO_ACTION_BASE + i)); j += ",\"name\":\""; j += radioKeyActionNameCn(i); j += "\"}";
  }
  j += "]";
  // v5.12.0：终端页（第 10 页）能力描述
  j += ",\"terminal\":{\"buffer\":64,\"visible\":8,\"cols\":26,\"kinds\":6,\"http\":\"/term\"}";
  j += ",\"encActions\":10}";
  txJson(j);
}

void cmdLock() {
  txJson(String("{\"lock\":") + (hidLocked ? "true}" : "false}"));
}

void cmdSave(const String& args) {
  KvPair kv[16];
  int n = parsePairs(args, kv, 16);
  if (!n) { txErr("empty"); return; }

  String mode = "macro";
  if (const String* v = pairValue(kv, n, "mode")) mode = *v;
  int idx = modeIndexFromString(mode);
  if (idx < 0) { txErr("bad mode"); return; }

  int newEnc = encActionMode[idx];
  int newEncSw = encSwActionMode[idx];
  int newBtn[10];
  for (int i = 0; i < 10; i++) newBtn[i] = btnAction[i];

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    if (k == "mode") {
      continue;
    } else if (k == "enc") {
      int v = kv[i].value.toInt();
      if (!validEncAction(v)) { txErr("bad enc"); return; }
      newEnc = v;
    } else if (k == "encSw") {
      int v = kv[i].value.toInt();
      if (!validAction(v)) { txErr("bad encSw"); return; }
      newEncSw = v;
    } else if (k.startsWith("btn")) {
      int bi = k.substring(3).toInt();
      int v = kv[i].value.toInt();
      if (bi < 0 || bi > 9 || !validAction(v)) { txErr("bad btn"); return; }
      if (idx != 0) { txErr("btn only in macro mode"); return; }
      newBtn[bi] = v;
    } else {
      txErr("unknown field");
      return;
    }
  }

  encActionMode[idx] = newEnc;
  encSwActionMode[idx] = newEncSw;
  if (idx == 0) {
    for (int i = 0; i < 10; i++) btnAction[i] = newBtn[i];
  }
  saveCoreConfigNVS();
  txOk();
}

void cmdAdvSave(const String& args) {
  KvPair kv[12];
  int n = parsePairs(args, kv, 12);
  if (n <= 0) { txErr("empty"); return; }

  int d[10], l[10], f[10];
  for (int i = 0; i < 10; i++) {
    d[i] = btnDoubleAction[i];
    l[i] = btnLongAction[i];
    f[i] = btnAdvancedFlags[i];
  }

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    if (k.length() != 2 || k[0] != 'i') { txErr("bad key"); return; }
    int bidx = k[1] - '0';
    if (bidx < 0 || bidx > 9) { txErr("bad idx"); return; }
    int p1 = kv[i].value.indexOf(',');
    int p2 = (p1 >= 0) ? kv[i].value.indexOf(',', p1 + 1) : -1;
    if (p1 < 0 || p2 < 0) { txErr("bad value"); return; }
    int nd = kv[i].value.substring(0, p1).toInt();
    int nl = kv[i].value.substring(p1 + 1, p2).toInt();
    int nf = kv[i].value.substring(p2 + 1).toInt();
    if (!validAction(nd) || !validAction(nl) || nf < 0 || nf > 3) {
      txErr("bad action");
      return;
    }
    d[bidx] = nd;
    l[bidx] = nl;
    f[bidx] = nf;
  }

  for (int i = 0; i < 10; i++) {
    btnDoubleAction[i] = d[i];
    btnLongAction[i] = l[i];
    btnAdvancedFlags[i] = (uint8_t)f[i];
  }
  saveCoreConfigNVS();
  txOk();
}

void cmdSetMap(const String& args) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* pIdx = pairValue(kv, n, "idx");
  if (!pIdx) { txErr("missing idx"); return; }

  int idx = pIdx->toInt();
  if (idx < 0 || idx > 9) { txErr("bad idx"); return; }

  const String* pAction = pairValue(kv, n, "action");
  const String* pMods = pairValue(kv, n, "mods");
  const String* pKey = pairValue(kv, n, "key");
  const String* pName = pairValue(kv, n, "name");

  int newAction = neutralAction[idx];
  int newMods = neutralMap[idx].mods;
  int newKey = neutralMap[idx].key;

  if (pAction) {
    // 方式一：绑定动作（内置动作 / 自定义快捷键），与宏模式同一套 id
    int action = pAction->toInt();
    if (action != NEUTRAL_USE_COMBO && !validAction(action)) { txErr("bad action"); return; }
    newAction = action;
    if (action != NEUTRAL_USE_COMBO) { newMods = 0; newKey = 0; }
  } else {
    // 方式二：普通组合键
    if (!pMods || !pKey) { txErr("missing mods/key"); return; }
    int mods = pMods->toInt();
    int key = pKey->toInt();
    if (!validMap(mods, key)) { txErr("invalid"); return; }
    newMods = mods;
    newKey = key;
    newAction = NEUTRAL_USE_COMBO;
  }

  neutralAction[idx] = (int16_t)newAction;
  neutralMap[idx].mods = (uint8_t)newMods;
  neutralMap[idx].key = (uint8_t)newKey;

  bool empty = (newAction == NEUTRAL_USE_COMBO && newKey == 0);
  if (empty) {
    strlcpy(neutralMap[idx].name, "未映射", sizeof(neutralMap[idx].name));
  } else if (pName && pName->length()) {
    strlcpy(neutralMap[idx].name, pName->c_str(), sizeof(neutralMap[idx].name));
  } else if (neutralMap[idx].name[0] == '\0') {
    strlcpy(neutralMap[idx].name, "自定义", sizeof(neutralMap[idx].name));
  }

  saveNeutralConfigNVS();
  saveCoreConfigNVS();   // neutralAction 保存在 core 块
  txOk();
}

void cmdClearMap(const String& args) {
  int idx = parseIntArg(args, "idx");
  if (idx < 0 || idx > 9) { txErr("invalid"); return; }
  neutralMap[idx] = {0, 0, "未映射"};
  neutralAction[idx] = NEUTRAL_USE_COMBO;
  saveNeutralConfigNVS();
  saveCoreConfigNVS();
  txOk();
}

void cmdResetMaps() {
  for (int i = 0; i < 10; i++) {
    neutralMap[i] = {0, 0, "未映射"};
    neutralAction[i] = NEUTRAL_USE_COMBO;
  }
  saveNeutralConfigNVS();
  saveCoreConfigNVS();
  txOk();
}

void cmdResetCounts() {
  for (int i = 0; i < 10; i++) btnClickCounts[i] = 0;
  txOk();
}

void cmdCustomSave(const String& args) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* pMods = pairValue(kv, n, "mods");
  const String* pKey = pairValue(kv, n, "key");
  const String* pName = pairValue(kv, n, "name");
  if (!pMods || !pKey || !pName) { txErr("missing"); return; }

  int mods = pMods->toInt();
  int key = pKey->toInt();
  String name = *pName;
  name.trim();

  if (!validMap(mods, key) || key == 0 || name.length() == 0 || name.length() >= 64) {
    txErr("invalid");
    return;
  }

  int idx = -1;
  if (const String* pId = pairValue(kv, n, "id")) idx = pId->toInt();
  if (idx < 0 || idx >= CUSTOM_MACRO_MAX) {
    idx = -1;
    for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
      if (!customMacros[i].enabled) { idx = i; break; }
    }
  }
  if (idx < 0) { txErr("full"); return; }

  customMacros[idx].mods = (uint8_t)mods;
  customMacros[idx].key = (uint8_t)key;
  customMacros[idx].enabled = true;
  strlcpy(customMacros[idx].name, name.c_str(), sizeof(customMacros[idx].name));
  saveCustomConfigNVS();
  txOk();
}

void cmdCustomDel(const String& args) {
  int idx = parseIntArg(args, "id");
  if (idx < 0 || idx >= CUSTOM_MACRO_MAX) { txErr("invalid"); return; }

  int action = CUSTOM_ACTION_BASE + idx;
  bool coreChanged = false;

  for (int i = 0; i < 10; i++) {
    if (btnAction[i] == action) { btnAction[i] = ACTION_NONE; coreChanged = true; }
    if (btnDoubleAction[i] == action) { btnDoubleAction[i] = ACTION_NONE; coreChanged = true; }
    if (btnLongAction[i] == action) { btnLongAction[i] = ACTION_NONE; coreChanged = true; }
    if (neutralAction[i] == action) { neutralAction[i] = NEUTRAL_USE_COMBO; coreChanged = true; }
  }
  for (int i = 0; i < 3; i++) {
    if (encSwActionMode[i] == action) { encSwActionMode[i] = ACTION_NONE; coreChanged = true; }
  }
  if (coreChanged) saveCoreConfigNVS();

  customMacros[idx].mods = 0;
  customMacros[idx].key = 0;
  customMacros[idx].enabled = false;
  customMacros[idx].name[0] = '\0';
  saveCustomConfigNVS();
  txOk();
}

void cmdSetSound(const String& args) {
  String v = args;
  v.trim();
  if (v.startsWith("enabled=")) v = v.substring(8);
  v.toLowerCase();

  bool on;
  if (v == "1" || v == "true" || v == "on") on = true;
  else if (v == "0" || v == "false" || v == "off") on = false;
  else { txErr("bad value"); return; }

  keySoundEnabled = on;
  saveCoreConfigNVS();
  txOk();
}

// LOCK 1 / LOCK 0 / LOCK?
// 锁定期间不产生任何 HID 输出（键盘、媒体键、手柄、鼠标全部静默），
// 但按键事件与蜂鸣照常，网页依然能显示“哪个键被按下”。
void cmdSetLock(const String& args) {
  String v = args;
  v.trim();
  if (v.startsWith("lock=")) v = v.substring(5);
  if (v.startsWith("enabled=")) v = v.substring(8);
  v.toLowerCase();

  bool on;
  if (v == "1" || v == "true" || v == "on") on = true;
  else if (v == "0" || v == "false" || v == "off") on = false;
  else { txErr("bad value"); return; }

  // 无论加锁还是解锁，先把手里的按键全部松掉，避免残留按下状态。
  resetHIDStates();
  hidLocked = on;
  cmdLock();
}

void cmdFactory() {
  prefs.clear();
  if (wifiState != WS_OFF) {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
  }

  for (int i = 0; i < 10; i++) {
    btnAction[i] = i % BUILTIN_ACTION_COUNT;
    btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = ACTION_NONE;
    btnAdvancedFlags[i] = 0;
    neutralAction[i] = NEUTRAL_USE_COMBO;
    gamepadBtnMap[i] = (int16_t)i;
    neutralMap[i] = {0, 0, "未映射"};
    btnClickCounts[i] = 0;
  }
  for (int i = 0; i < 3; i++) {
    encActionMode[i] = 0;
    encSwActionMode[i] = ACTION_NONE;
  }
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    customMacros[i] = {0, 0, false, ""};
  }
  keySoundEnabled = true;

  // v5.0 系统 / 网络设置恢复默认（NVS 已清空，下次启动自动用默认值）
  wifiOn = true;
  wifiSsid = "";
  wifiPass = "";
  wxOn = true;
  wxCity = "";
  wxLat = "";
  wxLon = "";
  wxInterval = 15;
  tzRule = "CST-8";
  ledEnabled = true;
  bootStyle = 0;
  // v5.10.6：RGB 灯效恢复默认（呼吸换色 / 天蓝 / 亮度 30 / 音乐律动开）
  rgbMode = RGB_BREATH_COLOR;
  rgbColor = RGB_DEFAULT_COLOR;
  rgbBright = RGB_DEFAULT_BRIGHT;
  rgbMusic = true;
  uiMode = UI_NORMAL;

  saveCoreConfigNVS();
  saveNeutralConfigNVS();
  saveCustomConfigNVS();

  txOk();
  serialDrain(400);
  delay(80);
  ESP.restart();
}

void handleCommand(const String& raw) {
  String line = raw;
  line.trim();
  if (!line.length()) return;

  // ---------- 兼容原有 Windows 辅助程序 ----------
  if (line == "PING") { txLine("PONG"); return; }
  if (line == "GETMODE") {
    String m;
    switch (currentMode) {
      case MODE_MACRO: m = "MACRO"; break;
      case MODE_GAMEPAD: m = "GAMEPAD"; break;
      case MODE_NEUTRAL: m = "KEYBOARD"; break;
      case MODE_ERROR: m = "ERROR"; break;
      default: m = "NONE"; break;
    }
    txLine(String("MODE:") + m);
    return;
  }

  // ---------- 读取 ----------
  if (line == "MODE?") { cmdMode(); return; }
  if (line == "STATUS?") { cmdStatus(); return; }
  if (line == "BTN?") { cmdButtons(); return; }
  if (line == "ADV?") { cmdAdvanced(); return; }
  if (line == "MAPS?") { cmdMaps(); return; }
  if (line == "GMAPS?") { cmdGameMaps(); return; }
  if (line == "CUSTOMS?") { cmdCustoms(); return; }
  if (line == "SOUND?") { cmdSound(); return; }
  if (line == "INFO?") { cmdInfo(); return; }
  if (line == "LOCK?") { cmdLock(); return; }
  if (line == "DISP?") { cmdDispQuery(); return; }
  if (line == "TERM?") { cmdTermQuery(); return; }
  if (line == "CLOCK?") { cmdClockQuery(); return; }
  if (line == "MUSIC?") { cmdMusicQuery(); return; }
  if (line == "RGB?") { cmdRgbQuery(); return; }
  if (line == "RADIO?") { cmdRadioQuery(); return; }
  if (line == "TIME?") { cmdTimeQuery(); return; }
  if (line == "PC?") { cmdPcQuery(); return; }
  if (line == "WEA?") { cmdWeatherQuery(); return; }
  if (line == "WX?") { cmdWeatherQuery(); return; }
  if (line == "WIFI?") { cmdWifiQuery(); return; }
  if (line == "PERF?") { cmdPerfQuery(); return; }
  if (line == "PERF reset") { perfReset(); txOk(); return; }
  if (line == "HELP?") {
    txLine("CMD: MODE? STATUS? BTN? MACRO?<macro|gamepad|neutral> ADV? MAPS? GMAPS? CUSTOMS? SOUND? LOCK? INFO? DISP? TERM? CLOCK? MUSIC? RGB? RADIO? WX? PC? WEA? WIFI? BOOT? | LOCK 1|0 | SAVE ... | SETMAP idx=..;action=.. | SETMAP idx=..;mods=..;key=.. | CLEARMAP idx=.. | RESETMAPS | SETGMAP idx=..;btn=.. | RESETGMAP | RESETCOUNTS | ADVSAVE ... | CUSTOMSAVE ... | CUSTOMDEL ... | SOUND 1|0 | SOUNDTEST | FACTORY | PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=.. | WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..[;wind=..;aqi=..;pm25=..] | DISP page=0..9|status|pc|weather|anim|net|game|music|clock|radio|term|next|prev;auto=0|1;bright=0..100[;bright2=0..100][;toneR2=50..150;toneG2=50..150;toneB2=50..150;swap2=0|1;inv2=0|1][;second=follow|mirror|main|status|pc|weather|anim|net|game|music|clock|radio|term|-1..9|page2=..][;game=dirt|ets2|cs2|next|0..2][;pcstyle=0..8|next|prev;netstyle=0..3|next|prev;gsel=dirt|ets2|cs2|0..2;gstyle=0..2;gvis=0..127] | WIFI on=0|1;ssid=..[;pass=..];city=..;lat=..;lon=..;wx=0|1;wxinterval=5..120;tz=..;refresh=1 (or ssid_hex/pass_hex/city_hex/tz_hex=HEX) | WIFI scan | WIFI connect | WIFI reset | WIFI refresh | BOOT? | BOOT style=0..3|next|prev | WX style=0..3|next|prev | ANIM preset=0..14|next|prev|offline[;source=offline|builtin] | ANIM source=offline|builtin | CLOCK style=0..19|next|prev;beep=0|1;sw=start|pause|reset;cd=start|pause|reset;min=1..180;sec=..;mmss=MM:SS;cdstyle=0..6|next|prev;swstyle=0..3|next|prev;alarm=0..5|next|prev|stop|test;alarm_en=0|1;info=0..4|next|prev;tool=stopwatch|countdown|exit | CLOCK? | MUSIC style=0..22|next|prev[;vis=0..63] | MUSIC? | RGB mode=0..6|off|solid|breath|breathcolor|blink|rainbow|colorblink|next|prev;color=RRGGBB|R,G,B;bright=0..100;music=0|1 | RGB? | RADIO on=0|1;region=0..31|next|prev;freq=87.5..108.0|next|prev|up|down;style=0..3|next|prev;vol=0..100 | RADIO? | TERM add 0..5 text | TERM clear | TERM scroll +-N | TERM bottom | TIME? | TIME epoch=1700000000..2500000000 | ANIMSTREAM [save=1;fps=N;ack=1] | ANIMCLEAR | BOOTLOADER | PERF? | PERF reset");
    return;
  }
  if (line.startsWith("MACRO?")) {
    String m = line.substring(6);
    m.trim();
    cmdMacro(m);
    return;
  }

  // ---------- 写入 ----------
  if (line.startsWith("SAVE ")) { cmdSave(line.substring(5)); return; }
  if (line.startsWith("ADVSAVE ")) { cmdAdvSave(line.substring(8)); return; }
  if (line.startsWith("SETMAP ")) { cmdSetMap(line.substring(7)); return; }
  if (line.startsWith("SETGMAP ")) { cmdSetGamepadMap(line.substring(8)); return; }
  if (line == "RESETGMAP") { cmdResetGamepadMap(); return; }
  if (line.startsWith("CLEARMAP ")) { cmdClearMap(line.substring(9)); return; }
  if (line == "RESETMAPS") { cmdResetMaps(); return; }
  if (line == "RESETCOUNTS") { cmdResetCounts(); return; }
  if (line.startsWith("CUSTOMSAVE ")) { cmdCustomSave(line.substring(11)); return; }
  if (line.startsWith("CUSTOMDEL ")) { cmdCustomDel(line.substring(10)); return; }
  if (line.startsWith("SOUND ")) { cmdSetSound(line.substring(6)); return; }
  if (line.startsWith("LOCK ")) { cmdSetLock(line.substring(5)); return; }
  if (line == "SOUNDTEST") {
    beepKey();
    txEvent("SOUND:TEST");
    txOk();
    return;
  }
  if (line == "FACTORY") { cmdFactory(); return; }

  // ---------- v4.0 屏幕 / 电脑信息 / 天气 / 动画推流 ----------
  if (line.startsWith("PC ")) { cmdPcStats(line.substring(3)); return; }
  if (line.startsWith("WEA ")) { cmdWeather(line.substring(4)); return; }
  if (line.startsWith("DISP ")) { cmdDisp(line.substring(5)); return; }
  if (line.startsWith("TERM ")) { cmdTerm(line.substring(5)); return; }
  if (line.startsWith("CLOCK ")) { cmdClock(line.substring(6)); return; }
  if (line.startsWith("MUSIC ")) { cmdMusic(line.substring(6)); return; }
  if (line.startsWith("RGB ")) { cmdRgb(line.substring(4)); return; }
  if (line.startsWith("RADIO ")) { cmdRadio(line.substring(6)); return; }
  if (line.startsWith("RADIOSTAT ")) { cmdRadioStat(line.substring(10)); return; }
  if (line.startsWith("TIME ")) { cmdTime(line.substring(5)); return; }
  if (line.startsWith("WX ")) { cmdWeatherStyle(line.substring(3)); return; }
  if (line.startsWith("ANIM ")) { cmdAnim(line.substring(5)); return; }
  if (line == "ANIMSTREAM" || line.startsWith("ANIMSTREAM ")) { cmdAnimStream(line.length() > 11 ? line.substring(11) : ""); return; }
  if (line == "ANIMCLEAR") { cmdAnimClear(); return; }
  if (line == "ANIMSTORE?") { cmdAnimStoreQuery(); return; }
  if (line == "FS?") { cmdFsQuery(); return; }
  if (line == "OTA?") { cmdOtaQuery(); return; }
  if (line == "OTA check") { cmdOtaCheck(); return; }
  if (line == "OTA update" || line.startsWith("OTA update ")) { cmdOtaUpdate(line.length() > 10 ? line.substring(11) : ""); return; }
  if (line == "OTA upload" || line.startsWith("OTA upload ")) { cmdOtaUpload(line.length() > 10 ? line.substring(11) : ""); return; }
  if (line == "PROFILE?" || line == "PROFILE list") { cmdProfileQuery(); return; }
  if (line.startsWith("PROFILE ")) { cmdProfile(line.substring(8)); return; }
  if (line == "SCENE?" || line == "SCENE list") { cmdScene(""); return; }
  if (line.startsWith("SCENE ")) { cmdScene(line.substring(6)); return; }
  if (line == "BOOTLOADER") {
    // v5.6：无需按 BOOT 键，直接从串口命令重启进 ROM 下载模式（原生 USB 会重新枚举为下载串口）
    timeSaveNow(true);   // v5.11.2：重启 / 烧录前保存当前本地时间
    txOk();
    serialDrain(200);
    delay(60);
#if defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
    usb_persist_restart(RESTART_BOOTLOADER);
#else
    ESP.restart();
#endif
    return;
  }

  // ---------- v5.0 WiFi / 在线天气 ----------
  if (line == "BOOT?") { cmdBootQuery(); return; }
  if (line.startsWith("BOOT ")) { cmdBoot(line.substring(5)); return; }
  if (line == "WIFI scan") { cmdWifiScan(); return; }
  if (line == "WIFI connect") { cmdWifiConnect(); return; }
  if (line == "WIFI reset") { cmdWifiReset(); return; }
  if (line == "WIFI refresh") { cmdWifiRefresh(); return; }
  if (line.startsWith("WIFI ")) { cmdWifi(line.substring(5)); return; }

  txErr("unknown command");
}

// 逐行读取 USB 串口命令，不阻塞主循环
void handleSerialInput() {
  static char rbuf[512];
  static uint16_t rlen = 0;

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      rbuf[rlen] = '\0';
      rlen = 0;
      if (rbuf[0] != '\0') {
        handleCommand(String(rbuf));
        // ANIMSTREAM 之后串口进入二进制推帧模式，缓冲里剩下的字节不能再当文本行解析
        if (animStreamActive) break;
      }
      continue;
    }
    if (rlen < sizeof(rbuf) - 1) {
      rbuf[rlen++] = c;
    } else {
      rlen = 0;
      txErr("line too long");
    }
  }
}

// ================= 输入扫描 =================
// 高级触发（双击 / 长按）只在“宏”和“键盘映射”两种模式生效。
bool advancedSupportedMode() {
  return currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL;
}

// 当前模式下按一下键的“主要动作”：
// 宏模式 -> btnAction；键盘映射模式 -> neutralAction（无则回落到组合键）。
void triggerPrimary(int idx) {
  if (idx < 0 || idx >= 10) return;
  if (currentMode == MODE_NEUTRAL) executeNeutral(idx);
  else executeAction(btnAction[idx]);
}

void handleAdvancedButtonPress(int idx, uint32_t now) {
  AdvancedButtonState& s = advBtnStates[idx];
  s.pressed = true;
  s.pressTime = now;
  s.longTriggered = false;

  // 未启用双击/长按时，完全保持原始即时响应（按下立即执行）。
  if (!advancedDoubleEnabled(idx) && !advancedLongEnabled(idx)) {
    triggerPrimary(idx);
    return;
  }
}

void handleAdvancedButtonRelease(int idx, uint32_t now) {
  AdvancedButtonState& s = advBtnStates[idx];
  if (!s.pressed) return;
  s.pressed = false;

  if (!advancedDoubleEnabled(idx) && !advancedLongEnabled(idx)) {
    return;
  }

  if (s.longTriggered) {
    s.clickCount = 0;
    s.waitingDouble = false;
    return;
  }

  if (advancedDoubleEnabled(idx)) {
    if (s.clickCount == 1 && (uint32_t)(now - s.lastReleaseTime) <= DOUBLE_CLICK_WINDOW_MS) {
      executeAction(btnDoubleAction[idx]);
      s.clickCount = 0;
      s.waitingDouble = false;
    } else {
      s.clickCount = 1;
      s.lastReleaseTime = now;
      s.waitingDouble = true;
    }
  } else if (advancedLongEnabled(idx)) {
    triggerPrimary(idx);
  }
}

void processAdvancedButtonTimers(uint32_t now) {
  // 不在支持的模式时，必须把状态清干净。
  // 否则“宏模式按住 -> 切到别的档 -> 松开”会让长按动作在错误的模式里补发一次。
  if (!advancedSupportedMode()) {
    for (int i = 0; i < 10; i++) {
      advBtnStates[i].pressed = false;
      advBtnStates[i].waitingDouble = false;
      advBtnStates[i].clickCount = 0;
      advBtnStates[i].longTriggered = false;
    }
    return;
  }

  for (int i = 0; i < 10; i++) {
    AdvancedButtonState& s = advBtnStates[i];

    if (s.pressed && advancedLongEnabled(i) && !s.longTriggered &&
        (uint32_t)(now - s.pressTime) >= LONG_PRESS_MS) {
      executeAction(btnLongAction[i]);
      s.longTriggered = true;
      s.clickCount = 0;
      s.waitingDouble = false;
      // 长按不再额外蜂鸣：按下时已经响过一次，连响两声会让人以为触发了两次。
    }

    if (!s.pressed && s.waitingDouble &&
        (uint32_t)(now - s.lastReleaseTime) > DOUBLE_CLICK_WINDOW_MS) {
      triggerPrimary(i);
      s.clickCount = 0;
      s.waitingDouble = false;
    }
  }
}

void dispatchButtonActionOnce(int idx, uint32_t now) {
  if (idx < 0 || idx >= 10) return;

  ButtonState& state = btnStates[idx];

  // 一次“按下”只派发一次。之前还有一条 90ms 的时间守卫，
  // 但它比 70ms 的重武装窗口更长，快速连点时会白白吞掉一次按键，已移除。
  if (state.dispatchedGeneration == state.pressGeneration) return;

  state.dispatchedGeneration = state.pressGeneration;
  state.lastEventTime = now;
  btnClickCounts[idx]++;
  beepKey();
  if (disp.page == DPAGE_STATUS) disp.dirty = true;   // 立即高亮刚按下的键

  if (currentMode == MODE_GAMEPAD) return;

  // 两种模式统一走高级触发引擎，键盘映射模式也支持双击 / 长按。
  if (currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL) {
    handleAdvancedButtonPress(idx, now);
  }

  txEventf("BTN_ACTION K%d GEN=%lu MODE=%d%s",
           idx + 1,
           (unsigned long)state.pressGeneration,
           (int)currentMode,
           hidLocked ? " LOCK=1" : "");
}

void scanButton(int idx, uint32_t now) {
  if (idx < 0 || idx >= 10) return;

  ButtonState& state = btnStates[idx];
  const bool raw = (digitalRead(BTN_PINS[idx]) == LOW);

  if (raw != state.candidateState) {
    state.candidateState = raw;
    state.candidateSince = now;
    state.stableSamples = 1;
    return;
  }

  if (state.stableSamples < STABLE_SAMPLE_COUNT) {
    state.stableSamples++;
  }

  if (state.candidateState == state.debouncedState) {
    if (!raw && !state.armedForPress &&
        (uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    return;
  }

  if ((uint32_t)(now - state.candidateSince) < DEBOUNCE_DELAY) return;
  if (state.stableSamples < STABLE_SAMPLE_COUNT) return;

  state.debouncedState = state.candidateState;

  if (!state.debouncedState) {
    if ((uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }

    if (currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL) {
      handleAdvancedButtonRelease(idx, now);
    }
    if (disp.page == DPAGE_STATUS) disp.dirty = true;   // 松开后取消高亮
    return;
  }

  if (!state.armedForPress) return;

  state.armedForPress = false;
  state.pressGeneration++;
  if (cdAlarmActive) clockAlarmStop();   // v5.8.1：倒计时报警期间按任意按键手动关闭报警

  dispatchButtonActionOnce(idx, now);
}

void scanEncoderSwitch(int mIdx, uint32_t now) {
  ButtonState& state = encSwState;
  const bool raw = (digitalRead(ENC_SW_PIN) == LOW);

  if (raw != state.candidateState) {
    state.candidateState = raw;
    state.candidateSince = now;
    state.stableSamples = 1;
    return;
  }

  if (state.stableSamples < STABLE_SAMPLE_COUNT) {
    state.stableSamples++;
  }

  if (state.candidateState == state.debouncedState) {
    if (!raw && !state.armedForPress &&
        (uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    return;
  }

  if ((uint32_t)(now - state.candidateSince) < DEBOUNCE_DELAY) return;
  if (state.stableSamples < STABLE_SAMPLE_COUNT) return;

  state.debouncedState = state.candidateState;

  if (!state.debouncedState) {
    if ((uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    // 松开：
    //   菜单内 → 立即“确认 / 执行”；
    //   常态短按 → 先挂起，等待连击窗口结束（窗口内没有后续按键才执行原配置动作）；
    //   常态双击（非游戏页）→ 立即切换下一个可用显示页面；
    //   游戏页：双击（窗口结束后）= 切换游戏，三连击 = 打开当前游戏的专属设置页；
    //   长按已在按住期间处理过，松开时不再执行任何动作。
    if (encSwHeld) {
      const bool longFired = encSwLongFired;
      const bool alarmSilenced = encSwAlarmSilenced;
      // v5.11.2 修复：先保存“第二下在双击窗口内按下”的标记再清空——原代码先清空 encSwSecondClick，
      // 导致第二下按住稍久（松开时距第一下松开 >520ms，例如时钟页 20fps 重绘时）被漏判为双击：
      // 结果不切页，反而把两下当成两次单击（执行编码器按键动作，如静音）。
      const bool secondClickInWindow = encSwSecondClick;
      encSwHeld = false;
      encSwLongFired = false;
      encSwSecondClick = false;
      encSwAlarmSilenced = false;
      if (alarmSilenced) return;   // 本次按键只负责关闭倒计时报警，不再触发其他动作
      if (!longFired) {
        if (uiMode != UI_NORMAL) {
          encSwSinglePending = false;
          encSwClickCount = 0;
          menuShortPress();
        } else if (clockToolView != 0) {
          // v5.5：倒计时 / 秒表全屏界面短按 = 暂停 / 继续（不做双击 / 三击）
          encSwSinglePending = false;
          encSwClickCount = 0;
          encSwSecondClick = false;
          clockToolShortPress();
        } else {
          // 连续短按计数：只有与上一次短按间隔不超过窗口才累加
          // v5.10.3 修复：第二次按下时已在窗口内标记 encSwSecondClick，
          // 松开时直接按连击处理（避免按住时间稍长就超出窗口导致双击失效）
          if (encSwSinglePending && (secondClickInWindow || (uint32_t)(now - encSwSingleAt) <= ENC_SW_DOUBLE_CLICK_MS)) {
            if (encSwClickCount < 3) encSwClickCount++;
          } else {
            encSwClickCount = 1;
            encSwSingleMode = (mIdx >= 0 && mIdx < 3) ? (int8_t)mIdx : -1;
          }
          encSwSingleAt = now;
          encSwSinglePending = true;
          const bool onGamePage = (currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME);
          if (!onGamePage) {
            if (encSwClickCount >= 2) {
              encSwSinglePending = false;
              encSwClickCount = 0;
              cycleDisplayPage(1, true, true);   // 双击：下一页（非手柄模式跳过游戏页）
              if (keySoundEnabled) tone(BUZZER_PIN, 1900, 30);
            }
            // 单击：等待连击窗口结束由 processEncoderSwitchPending 执行原动作
          } else {
            if (encSwClickCount >= 3) {
              encSwSinglePending = false;
              encSwClickCount = 0;
              gameSettingsOpen();                // 三连击：进入当前游戏设置（样式 + 参数显隐）
              if (keySoundEnabled) tone(BUZZER_PIN, 2300, 35);
            }
            // 游戏页 1 / 2 连击：等窗口结束后决定执行动作 / 切换游戏
          }
        }
      }
    }
    return;
  }

  if (!state.armedForPress) return;
  state.armedForPress = false;
  state.lastEventTime = now;

  encSwAlarmSilenced = false;
  if (cdAlarmActive) {
    clockAlarmStop();          // 报警期间按编码器：只关闭报警
    encSwAlarmSilenced = true;
  } else {
    beepKey();
  }
  encSwHeld = true;
  encSwLongFired = false;
  encSwPressAt = now;
  // 常态下：若上一短按仍在双击窗口内按下第二下，标记为双击（菜单 / 时钟工具界面内不做双击）
  encSwSecondClick = (uiMode == UI_NORMAL && clockToolView == 0 && encSwSinglePending &&
                      (uint32_t)(now - encSwSingleAt) <= ENC_SW_DOUBLE_CLICK_MS);
}

// 常态第一下短按的延迟执行：等待双击窗口结束（期间若第二下按下则先不执行，等松开判定双击 / 长按）
void processEncoderSwitchPending(uint32_t now) {
  if (!encSwSinglePending) return;
  if (uiMode != UI_NORMAL || clockToolView != 0) { encSwSinglePending = false; encSwClickCount = 0; return; }
  if (encSwHeld) return;   // 后续按键正按住：等松开（连击）或长按（长按会取消挂起的短按）
  if ((uint32_t)(now - encSwSingleAt) < ENC_SW_DOUBLE_CLICK_MS) return;
  const uint8_t clicks = encSwClickCount;
  encSwSinglePending = false;
  encSwClickCount = 0;
  const bool onGamePage = (currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME);
  if (onGamePage && clicks >= 2) {
    gameCycleSel(1);                 // v5.3：游戏页双击 = 切换游戏（DiRT -> 欧卡2 -> CS2）
    if (keySoundEnabled) tone(BUZZER_PIN, 2100, 30);
    return;
  }
  const int8_t mIdx = encSwSingleMode;
  encSwSingleMode = -1;
  if (mIdx >= 0 && mIdx < 3) {
    // v5.11.1：收音机页编码器单击 = 切换旋转模式「调频段 ↔ 调音量」（默认调频段；不执行编码器按键动作，长按仍开快捷菜单、双击仍切页）
    // v5.12.0：终端页编码器单击 = 回到最新输出（取消历史滚动）；同样不执行编码器按键动作
    if (disp.page == DPAGE_TERM && clockToolView == 0) termFollowBottom();
    else if (disp.page == DPAGE_RADIO && clockToolView == 0) radioToggleEncVolMode();
    else executeAction(encSwActionMode[mIdx]);
  }
}

// 长按编码器中间按键（≥650ms，且物理按键仍按下）：
//   常态 → 打开屏幕系统菜单（画面切换到菜单，自动轮播暂停，旋转不再产生 HID）
//   菜单 → 返回 / 取消：主菜单退出、子页面返回上一级、编辑取消并恢复旧值、确认框取消
void processEncoderSwitchLong(uint32_t now) {
  if (!encSwHeld || encSwLongFired || encSwAlarmSilenced) return;
  if ((uint32_t)(now - encSwPressAt) < ENC_SW_LONG_PRESS_MS) return;
  if (digitalRead(ENC_SW_PIN) != LOW) return;

  encSwLongFired = true;
  encSwSecondClick = false;
  encSwSinglePending = false;   // 长按优先：取消挂起的单击 / 连击动作
  encSwClickCount = 0;
  if (uiMode == UI_NORMAL) {
    if (clockToolView != 0) {
      clockExitTool();          // v5.5：倒计时 / 秒表长按退出，回到时钟表盘
    } else if (currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME) {
      gameExitToNormalPage();   // v5.3：游戏页长按 = 退出游戏页，回到最近普通页（不打开菜单）
    } else {
      handleNormalLongPress();  // v5.5：按当前模式打开专属快捷设置 / 动画选择器
    }
  } else {
    menuLongPress();
  }
  if (keySoundEnabled) tone(BUZZER_PIN, 1500, 40);   // 与短按提示音区分
}
// ================= v5.0 屏幕显示实现（LovyanGFX 内置 efontCN 12px 中文界面） =================
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (uint16_t)(b >> 3));
}

// v5.2 现代深色霓虹主题（深蓝渐变背景 + 圆角卡片 + 高饱和点缀色）
static const uint16_t C_BG      = rgb565(9, 12, 26);
static const uint16_t C_BG_TOP  = rgb565(19, 26, 54);
static const uint16_t C_BG_BOT  = rgb565(7, 9, 20);
static const uint16_t C_HEADER  = rgb565(16, 22, 44);
static const uint16_t C_CARD    = rgb565(20, 27, 50);
static const uint16_t C_CARD_HI = rgb565(30, 40, 74);
static const uint16_t C_PANEL2  = rgb565(28, 38, 70);
static const uint16_t C_LINE    = rgb565(48, 62, 102);
static const uint16_t C_STROKE  = rgb565(66, 88, 140);
static const uint16_t C_TEXT    = rgb565(238, 244, 255);
static const uint16_t C_DIM     = rgb565(150, 166, 202);
static const uint16_t C_HINT    = rgb565(100, 116, 154);
static const uint16_t C_GREEN   = rgb565(64, 228, 152);
static const uint16_t C_YELLOW  = rgb565(255, 206, 84);
static const uint16_t C_ORANGE  = rgb565(255, 150, 70);
static const uint16_t C_RED     = rgb565(255, 96, 112);
static const uint16_t C_CYAN    = rgb565(72, 214, 255);
static const uint16_t C_BLUE    = rgb565(88, 156, 255);
static const uint16_t C_PURPLE  = rgb565(170, 112, 255);
static const uint16_t C_SKY     = rgb565(24, 110, 184);
static const uint16_t C_NAVY    = rgb565(30, 74, 156);
static const uint16_t C_TEAL    = rgb565(0, 140, 128);
static const uint16_t C_SUN     = rgb565(255, 200, 60);
static const uint16_t C_CLOUD   = rgb565(214, 226, 246);
static const uint16_t C_CLOUD_D = rgb565(140, 160, 194);
static const uint16_t C_RAIN    = rgb565(96, 178, 255);
static const uint16_t C_MENUBAR = rgb565(96, 66, 190);
static const uint16_t C_MENUSEL = rgb565(38, 84, 172);
static const uint16_t C_DANGER  = rgb565(170, 48, 60);

// 菜单状态相关（编辑值 / 确认框游标）
static int editValue = 80;        // UI_EDIT：正在调节的值（背光 0..100 / 倒计时分钟 1..180）
static int8_t editTarget = 0;     // 0 = 背光亮度，1 = 倒计时时长（分钟）
static int8_t editReturnItem = 2; // 保存 / 取消后返回的主菜单项（避免在枚举定义前引用）

// ---------- 中文字体与 UTF-8 文本工具 ----------
// LovyanGFX 内置 12px 中文点阵字库（efontCN，约 213KB Flash），覆盖常用简体 / 繁体 / 日文汉字。
// 12px 字库：ASCII 半角约 6px 宽，中文 / 全角约 12px 宽（按 1 列 / 2 列估算排版）。
static inline const lgfx::IFont* cnFont() { return &lgfx::fonts::efontCN_12; }

// 返回 UTF-8 首字节对应的序列长度（非法首字节返回 0）
static size_t utf8SeqLen(uint8_t c) {
  if (c < 0x80) return 1;
  if ((c & 0xE0) == 0xC0) return 2;
  if ((c & 0xF0) == 0xE0) return 3;
  if ((c & 0xF8) == 0xF0) return 4;
  return 0;
}

// 解码一个 UTF-8 码点，返回占用字节数；非法字节返回 1 并把码点设为 '?'
static size_t utf8Next(const char* s, uint32_t& cp) {
  uint8_t c = (uint8_t)s[0];
  if (c < 0x80) { cp = c; return 1; }
  size_t n = utf8SeqLen(c);
  if (n < 2) { cp = '?'; return 1; }
  uint32_t v = c & (0xFF >> (n + 1));
  for (size_t i = 1; i < n; i++) {
    uint8_t cc = (uint8_t)s[i];
    if ((cc & 0xC0) != 0x80) { cp = '?'; return 1; }
    v = (v << 6) | (cc & 0x3F);
  }
  cp = v;
  return n;
}

// 估算字符串占用列数（ASCII 半角 = 1 列，非 ASCII 全角 = 2 列）
static int utf8Cols(const char* s) {
  int cols = 0;
  const char* p = s ? s : "";
  while (*p) {
    uint32_t cp = 0;
    size_t n = utf8Next(p, cp);
    cols += (cp < 0x80) ? 1 : 2;
    p += n;
  }
  return cols;
}

// UTF-8 安全截断：保留合法 UTF-8 序列（不会从汉字中间切断），控制字符 / 非法字节替换为 '?'；
// 按“列”限制宽度（半角 1 列 ≈ 6px，全角 2 列 ≈ 12px）。ellipsis=true 且被截断时末尾补 ".."。
static void fitUtf8(char* dst, size_t dstSize, const char* src, int maxCols, bool ellipsis = false) {
  if (!dstSize) return;
  dst[0] = '\0';
  if (!src) return;
  const int total = utf8Cols(src);
  const bool cut = ellipsis && (total > maxCols);
  const int limit = cut ? (maxCols > 2 ? maxCols - 2 : 0) : maxCols;
  size_t j = 0;
  const char* p = src;
  int cols = 0;
  while (*p) {
    uint32_t cp = 0;
    size_t n = utf8Next(p, cp);
    const int w = (cp < 0x80) ? 1 : 2;
    if (cols + w > limit) break;
    if (cp < 0x20 || cp == 0x7F) cp = '?';
    if (cp < 0x80) {
      if (j + 1 >= dstSize) break;
      dst[j++] = (char)cp;
    } else if (cp < 0x800) {
      if (j + 2 >= dstSize) break;
      dst[j++] = (char)(0xC0 | (cp >> 6));
      dst[j++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
      if (j + 3 >= dstSize) break;
      dst[j++] = (char)(0xE0 | (cp >> 12));
      dst[j++] = (char)(0x80 | ((cp >> 6) & 0x3F));
      dst[j++] = (char)(0x80 | (cp & 0x3F));
    } else {
      if (j + 4 >= dstSize) break;
      dst[j++] = (char)(0xF0 | (cp >> 18));
      dst[j++] = (char)(0x80 | ((cp >> 12) & 0x3F));
      dst[j++] = (char)(0x80 | ((cp >> 6) & 0x3F));
      dst[j++] = (char)(0x80 | (cp & 0x3F));
    }
    cols += w;
    p += n;
  }
  if (cut && maxCols >= 2 && j + 2 < dstSize) {
    dst[j++] = '.';
    dst[j++] = '.';
  }
  dst[j] = '\0';
}

static void copyUtf8(char* dst, size_t dstSize, const char* src) {
  fitUtf8(dst, dstSize, src, 400, false);
}

// ---------- 通用绘制辅助 ----------
// ================= v5.6.1 性能统计（串口 PERF? / PERF reset，诊断用，不影响界面） =================
uint32_t perfFrames = 0;          // 已推屏帧数
uint64_t perfFrameUsSum = 0;      // displayTick 绘制 + 推屏耗时累计（us）
uint32_t perfFrameUsMax = 0;
uint64_t perfPushUsSum = 0;       // 仅 SPI 推屏耗时累计（us）
uint32_t perfPushUsMax = 0;
uint32_t perfPushCount = 0;
uint32_t perfLoopUsMax = 0;       // loop() 单次迭代最长耗时（us）
bool     perfTickDrew = false;    // 本轮 displayTick 是否发生了绘制 / 推屏

static inline void perfNotePush(uint32_t us) {
  perfPushUsSum += us;
  perfPushCount++;
  if (us > perfPushUsMax) perfPushUsMax = us;
  perfTickDrew = true;
}

static void perfReset() {
  perfFrames = 0; perfFrameUsSum = 0; perfFrameUsMax = 0;
  perfPushUsSum = 0; perfPushUsMax = 0; perfPushCount = 0; perfLoopUsMax = 0;
  hidGuardCount = 0;
}

void cmdPerfQuery() {
  char buf[360];
  const unsigned long frames = (unsigned long)perfFrames;
  const unsigned long avgFrame = frames ? (unsigned long)(perfFrameUsSum / frames) : 0UL;
  const unsigned long avgPush = perfPushCount ? (unsigned long)(perfPushUsSum / perfPushCount) : 0UL;
  snprintf(buf, sizeof(buf),
           "{\"frames\":%lu,\"frameAvgUs\":%lu,\"frameMaxUs\":%lu,\"pushes\":%lu,\"pushAvgUs\":%lu,"
           "\"pushMaxUs\":%lu,\"loopMaxUs\":%lu,\"heap\":%lu,\"minHeap\":%lu,\"psramSize\":%lu,"
           "\"psramFree\":%lu,\"canvasPsram\":%s,\"hidGuards\":%lu,\"uptime\":%lu}",
           frames, avgFrame, (unsigned long)perfFrameUsMax,
           (unsigned long)perfPushCount, avgPush, (unsigned long)perfPushUsMax,
           (unsigned long)perfLoopUsMax,
           (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(),
           (unsigned long)ESP.getPsramSize(), (unsigned long)ESP.getFreePsram(),
           disp.canvasPsram ? "true" : "false",
           (unsigned long)hidGuardCount,
           (unsigned long)(millis() / 1000UL));
  txJson(String(buf));
}

static void uiPush() {
  if (!disp.canvasReady) return;
  // v5.9.1：通知 / OTA 浮层先画进离屏画布，再整帧一次推屏——不再“推帧→直接刷 tft→下一帧又擦掉”造成频闪
  assistantOverlayPush(ui);
  const uint32_t t0 = micros();
  canvas.pushSprite(0, 0);
#if TFT2_ENABLE
  // v5.10.3：副屏常驻模式下主屏画布不再推给副屏（副屏由 secondScreenTick 独立绘制）；
  // 跟随主屏模式 / 开机动画期间继续镜像同一帧离屏画布（与屏幕 1 内容、浮层完全一致）。
  if (!displaySecondActive || secondPage < 0) {
    // v5.10.12：副屏颜色校准启用时，先把画布像素逐通道查表校准再推 tft2（画布缓冲与动画帧同为 ST7735S 大端 RGB565）
    if (secondToneActive() && secondToneBuf && canvas.getBuffer()) {
      secondTonePush(canvas.getBuffer());
    } else {
      canvas.pushSprite(&tft2, 0, 0);
    }
  }
#endif
  perfNotePush((uint32_t)(micros() - t0));
}

// v5.2 主题辅助：RGB565 插值（t=0 -> a，t=255 -> b）
static inline uint16_t blend565(uint16_t a, uint16_t b, uint8_t t) {
  const int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
  const int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
  const int r = ar + ((br - ar) * (int)t) / 255;
  const int g = ag + ((bg - ag) * (int)t) / 255;
  const int bl = ab + ((bb - ab) * (int)t) / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

static inline uint16_t backdropColorAt(int y) {
  if (y < 0) y = 0;
  if (y >= TFT_HEIGHT) y = TFT_HEIGHT - 1;
  return blend565(C_BG_TOP, C_BG_BOT, (uint8_t)((y * 255) / (TFT_HEIGHT - 1)));
}

// 全屏深蓝渐变背景（16 条 8px 色带，代价很低）
static void drawBackdrop() {
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, backdropColorAt(y + 4));
  }
}

// 用当前 y 处的背景渐变填充一块矩形（用于擦除局部文字而不破坏渐变）
static void fillBackdropRect(int x, int y, int w, int h) {
  for (int yy = y; yy < y + h; yy += 4) {
    const int hh = ((yy + 4) <= (y + h)) ? 4 : (y + h - yy);
    if (hh > 0) ui->fillRect(x, yy, w, hh, backdropColorAt(yy + 1));
  }
}

static void drawCard(int x, int y, int w, int h, uint16_t fill = C_CARD, uint16_t border = C_LINE, int r = 5) {
  ui->fillRoundRect(x, y, w, h, r, fill);
  ui->drawRoundRect(x, y, w, h, r, border);
}

// 带左侧主题色竖条的卡片（用于重点信息 / 选中项）
static void drawCardGlow(int x, int y, int w, int h, uint16_t accent, uint16_t fill = C_CARD, int r = 5) {
  ui->fillRoundRect(x, y, w, h, r, fill);
  ui->drawRoundRect(x, y, w, h, r, blend565(accent, C_LINE, 130));
  ui->fillRoundRect(x + 1, y + 2, 2, h - 4, 1, accent);
}

// 圆角进度条：底槽 + 渐变填充 + 顶部高光
static void drawBar(int x, int y, int w, int h, int pct, uint16_t col, uint16_t track = C_PANEL2) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  const int r = (h >= 6) ? 3 : 2;
  ui->fillRoundRect(x, y, w, h, r, track);
  int fw = (int)((int32_t)w * pct / 100);
  if (fw > 0) {
    if (fw < h) fw = h;
    if (fw > w) fw = w;
    ui->fillRoundRect(x, y, fw, h, r, col);
    if (fw > 6 && h >= 5) {
      ui->fillRoundRect(x + 2, y + 1, fw - 4, 1, 1, blend565(col, C_TEXT, 90));
    }
  }
}

// 用 12px 中文字体绘制一行文字
static void drawCn(int x, int y, const char* text, uint16_t fg, uint16_t bg = C_BG,
                   lgfx::textdatum_t datum = lgfx::textdatum_t::top_left) {
  ui->setFont(cnFont());
  // v5.4：中文字体固定 1 倍字号，避免调用方先前 setTextSize(2.0/3.0) 后 drawCn 沿用放大字号（如开机动画阶段文字溢出）
  ui->setTextSize(1.0f);
  ui->setTextDatum(datum);
  ui->setTextColor(fg, bg);
  ui->drawString(text, x, y);
}

// ================= v5.10.3 新增：像素 UI 通用绘制辅助（只供新增样式使用，不影响旧样式） =================
// Font0（5x7 像素字）绘制 ASCII 文字
static void drawPxF(int x, int y, const char* s, uint16_t fg, uint16_t bg, float scale = 1.0f,
                    lgfx::textdatum_t datum = lgfx::textdatum_t::top_left) {
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(scale);
  ui->setTextDatum(datum);
  ui->setTextColor(fg, bg);
  ui->drawString(s, x, y);
}

// 温度字符串（Font0 的 0xF8 为度符号）：48°C
static void fmtTempC(int temp, char* out, size_t n) {
  if (temp <= -100) strlcpy(out, "--", n);
  else snprintf(out, n, "%d\xF8" "C", temp);
}

static void fmtPctInt(int v, char* out, size_t n) {
  if (v < 0) strlcpy(out, "--", n);
  else snprintf(out, n, "%d%%", v);
}

// 分段条：底槽分格 + 按百分比点亮（用于新 PC / 音乐样式）
static void drawSegBar(int x, int y, int w, int h, int pct, uint16_t fill, uint16_t track,
                       int segW = 3, int gap = 1) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  const int step = segW + gap;
  for (int sx = 0; sx < w; sx += step) {
    const int sw = (sx + segW <= w) ? segW : (w - sx);
    if (sw <= 0) break;
    ui->fillRect(x + sx, y, sw, h, track);
    const int center = sx + sw / 2;
    if (center * 100 <= pct * w) {
      ui->fillRect(x + sx, y, sw, h, fill);
      if (h >= 4) ui->fillRect(x + sx, y, sw, 1, blend565(fill, C_TEXT, 110));
    }
  }
}

// 通用小圆盘（星球 / 月亮 / 太阳 / 头像等），crater 列表用确定性哈希生成环形山
static void drawPixelDisc(int cx, int cy, int r, uint16_t base, uint16_t shade, uint16_t crater, uint16_t seed, bool ring) {
  ui->fillCircle(cx, cy, r, base);
  // 底部阴影弧
  for (int a = 20; a <= 160; a += 4) {
    const float ar = (float)a * 0.0174533f;
    const int x0 = cx + (int)(cosf(ar) * (float)r * 0.92f);
    const int y0 = cy + (int)(sinf(ar) * (float)r * 0.92f);
    ui->fillCircle(x0, y0, (r >= 11) ? 2 : 1, shade);
  }
  if (r >= 5) {
    const int n = (r >= 14) ? 9 : ((r >= 8) ? 5 : 3);
    for (int i = 0; i < n; i++) {
      const uint32_t h = (seed + (uint32_t)i * 2654435761u) ^ ((uint32_t)i << 7);
      const float ang = (float)(h & 255u) * 0.0245437f;
      const float rr = (float)r * (0.18f + (float)((h >> 8) & 63u) / 150.0f);
      const int px = cx + (int)(cosf(ang) * rr);
      const int py = cy + (int)(sinf(ang) * rr);
      const int cr = (r >= 14) ? (2 + (int)((h >> 16) % 4u)) : 1;
      ui->fillCircle(px, py, cr, crater);
      if (r >= 12) ui->fillCircle(px - 1, py - 1, cr > 1 ? cr - 1 : 1, blend565(crater, base, 90));
    }
  }
  if (ring) {
    for (int k = 0; k < 2; k++) {
      for (int a = 0; a < 360; a += 3) {
        const float ar = (float)a * 0.0174533f;
        const int rx = (int)((float)(r + 8 + k * 2) * cosf(ar));
        const int ry = (int)((float)(r * 0.28f + k) * sinf(ar));
        ui->drawPixel(cx + rx, cy + ry + 2, k == 0 ? crater : blend565(crater, shade, 120));
      }
    }
  }
}

// ================= v5.10.3 新增：电脑状态 5 套新样式 =================
// v5.10.3：PC 新样式文字/柱状图辅助（整数像素字号，不缩放不变形）
static void pcDrawPctBig(int cx, int y, int pct, uint16_t col, uint16_t bg) {
  char num[8];
  if (pct < 0) strlcpy(num, "--", sizeof(num));
  else snprintf(num, sizeof(num), "%d", pct > 999 ? 999 : pct);
  const bool hasSign = (pct >= 0);
  const int nw = (int)strlen(num) * 12;
  const int total = nw + (hasSign ? 6 : 0);
  const int x = cx - total / 2;
  drawPxF(x, y, num, col, bg, 2.0f, lgfx::textdatum_t::top_left);
  if (hasSign) drawPxF(x + nw, y + 8, "%", col, bg, 1.0f, lgfx::textdatum_t::top_left);
}
static void pcDrawPctRight(int xRight, int y, int pct, uint16_t col, uint16_t bg) {
  char num[8];
  if (pct < 0) strlcpy(num, "--", sizeof(num));
  else snprintf(num, sizeof(num), "%d", pct > 999 ? 999 : pct);
  const bool hasSign = (pct >= 0);
  const int nw = (int)strlen(num) * 12;
  const int total = nw + (hasSign ? 6 : 0);
  const int x = xRight - total;
  drawPxF(x, y, num, col, bg, 2.0f, lgfx::textdatum_t::top_left);
  if (hasSign) drawPxF(x + nw, y + 8, "%", col, bg, 1.0f, lgfx::textdatum_t::top_left);
}
static void fmtTempShort(int temp, char* out, size_t n) {
  if (temp <= -100) strlcpy(out, "--", n);
  else snprintf(out, n, "%d\xF8", temp);
}
static int pcDataBarHeight(int i, int count, int a, int b, int c, int maxH) {
  const float fa = (float)(a < 0 ? 20 : a) / 100.0f;
  const float fb = (float)(b < 0 ? 20 : b) / 100.0f;
  const float fc = (float)(c < 0 ? 20 : c) / 100.0f;
  const float x = (float)i * 0.55f;
  float mix = fa * (0.55f + 0.45f * sinf(x))
            + fb * 0.45f * (0.50f + 0.50f * sinf(x * 0.57f + 1.3f))
            + fc * 0.35f * (0.50f + 0.50f * sinf(x * 1.13f + 2.1f));
  mix /= 0.95f;
  if (mix < 0.05f) mix = 0.05f;
  if (mix > 1.0f) mix = 1.0f;
  int h = 2 + (int)(mix * (float)(maxH - 2) + 0.5f);
  if (h < 2) h = 2;
  if (h > maxH) h = maxH;
  (void)count;
  return h;
}

// 样式 4：持续加速（SYSTEM MONITOR：双环仪表 + GU/GM + CPU/GPU/MEM 读数 + 底部柱状波形）
static void drawPcStyle4(uint32_t now) {
  const uint16_t bg = rgb565(9, 18, 32);
  const uint16_t bg2 = rgb565(12, 24, 42);
  const uint16_t cyan = rgb565(74, 224, 236);
  const uint16_t purple = rgb565(162, 96, 244);
  const uint16_t pale = rgb565(178, 234, 244);
  const uint16_t dimc = rgb565(82, 146, 168);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 角落 HUD 斜线
  auto corner = [&](int x, int y, int sx, int sy) {
    ui->drawLine(x, y, x + 14 * sx, y, cyan);
    ui->drawLine(x, y, x, y + 10 * sy, cyan);
    ui->drawLine(x + 3 * sx, y + 3 * sy, x + 12 * sx, y + 3 * sy, blend565(cyan, bg, 110));
    ui->drawLine(x + 3 * sx, y + 3 * sy, x + 3 * sx, y + 9 * sy, blend565(cyan, bg, 110));
    ui->fillTriangle(x, y, x + 2 * sx, y + 5 * sy, x + 5 * sx, y + 2 * sy, cyan);
  };
  corner(1, 1, 1, 1);
  corner(158, 1, -1, 1);
  corner(1, 126, 1, -1);
  corner(158, 126, -1, -1);
  // 顶部雷达弧
  for (int k = 0; k < 2; k++) {
    for (int a = 200; a <= 340; a += 4) {
      const float ar = (float)a * 0.0174533f;
      ui->drawPixel(80 + (int)(cosf(ar) * (float)(22 + k * 10)), 31 + (int)(sinf(ar) * (float)(18 + k * 8)),
                    blend565(dimc, bg, 110));
    }
  }
  ui->fillRect(28, 17, 104, 1, blend565(dimc, bg, 90));
  drawPxF(80, 4, "SYSTEM MONITOR", cyan, bg, 1.0f, lgfx::textdatum_t::top_center);

  // 左侧大环：外环 + 内环 + 刻度
  const int cx = 44, cy = 69;
  for (int i = 0; i < 46; i++) {
    const float a0 = 1.98f + (float)i * (5.42f / 46.0f);
    const uint16_t col = blend565(cyan, purple, (uint8_t)((i * 255) / 45));
    drawThickArc(cx, cy, 38, 35, a0, a0 + 0.105f, col);
  }
  for (int i = 0; i < 34; i++) {
    const float a0 = 1.78f + (float)i * (5.84f / 34.0f);
    const uint16_t col = blend565(purple, cyan, (uint8_t)((i * 255) / 33));
    drawThickArc(cx, cy, 27, 22, a0, a0 + 0.155f, col);
  }
  // 刻度点
  for (int i = 0; i < 18; i++) {
    const float a = 1.25f + (float)i * 0.34f;
    if (a > 1.5f && a < 1.8f) continue;
    const int r0 = 30, r1 = 33;
    const uint16_t tc = blend565(pale, bg, (i % 3 == 0) ? 30 : 120);
    ui->drawLine(cx + (int)(cosf(a) * r0), cy + (int)(sinf(a) * r0),
                 cx + (int)(cosf(a) * r1), cy + (int)(sinf(a) * r1), tc);
  }
  drawPxF(cx, cy - 4, "GU", pale, bg, 1.0f, lgfx::textdatum_t::top_center);
  // 小环 GM
  const int gx = 42, gy = 102;
  for (int i = 0; i < 20; i++) {
    const float a0 = (float)i * (6.2831853f / 20.0f);
    drawThickArc(gx, gy, 13, 10, a0, a0 + 0.29f, blend565(purple, cyan, (uint8_t)((i * 255) / 19)));
  }
  ui->fillCircle(gx, gy, 8, bg2);
  drawPxF(gx, gy - 4, "GM", pale, bg2, 1.0f, lgfx::textdatum_t::top_center);
  // 环外小刻度
  for (int i = 0; i < 10; i++) {
    const float a = 0.55f + (float)i * 0.25f;
    ui->fillRect(44 + (int)(cosf(a) * 42.0f), 69 + (int)(sinf(a) * 42.0f), 2, 1, blend565(cyan, bg, 120));
  }
  ui->fillRect(72, 68, 2, 2, cyan);
  ui->fillRect(76, 67, 4, 1, purple);

  // 右侧读数：CPU / GPU / MEM 三行分区，大号百分比 2x + 温度 1x，互不重叠
  const int cpu = (int)pcStats.cpu, gpu = (int)pcStats.gpu, mem = (int)pcStats.mem;
  char ts[12];
  auto row = [&](int y, const char* label, int pct, int temp, bool hasTemp, uint16_t accent) {
    drawPxF(90, y + 2, label, accent, bg, 1.0f);
    pcDrawPctRight(155, y, pct, pale, bg);
    if (hasTemp) {
      fmtTempC(temp, ts, sizeof(ts));
      drawPxF(90, y + 11, ts, pale, bg, 1.0f);
    }
    ui->fillRect(90, y + 21, 65, 1, blend565(accent, bg, 130));
  };
  row(24, "CPU", cpu, (int)pcStats.cpuTemp, true, cyan);
  row(52, "GPU", gpu, (int)pcStats.gpuTemp, true, purple);
  row(80, "MEM", mem, 0, false, rgb565(104, 176, 250));

  // 底部柱状分布（由 CPU / GPU / 内存当前值驱动）
  const int bx = 82, by = 124;
  for (int i = 0; i < 24; i++) {
    int h = pcDataBarHeight(i, 24, cpu, gpu, mem, 15);
    if (h < 1) h = 1;
    if (h > 15) h = 15;
    const uint16_t col = (i % 3 == 0) ? cyan : ((i % 3 == 1) ? purple : blend565(cyan, purple, 120));
    ui->fillRect(bx + i * 3, by - h + 1, 2, h, col);
  }
  ui->fillRect(82, 125, 73, 1, blend565(dimc, bg, 80));
}

// 样式 5：简易监控（复古掌机 STATUS：奶油屏 + 三条分段进度条 + 小怪物/电池）
static void drawPcStyle5(uint32_t now) {
  (void)now;
  const uint16_t casing = rgb565(34, 50, 42);
  const uint16_t casingHi = rgb565(58, 80, 64);
  const uint16_t dark = rgb565(16, 32, 26);
  const uint16_t cream = rgb565(238, 228, 190);
  const uint16_t creamHi = rgb565(246, 238, 204);
  const uint16_t creamLo = rgb565(208, 192, 146);
  const uint16_t ink = rgb565(24, 48, 38);
  const uint16_t gold = rgb565(228, 208, 118);
  const uint16_t olive = rgb565(126, 146, 72);
  const uint16_t track = rgb565(146, 140, 118);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, casing);
  ui->drawRoundRect(1, 1, 158, 126, 6, casingHi);
  ui->drawRoundRect(2, 2, 156, 124, 5, rgb565(10, 20, 16));
  // 四角螺丝
  auto screw = [&](int x, int y) {
    ui->fillRect(x, y, 5, 5, casingHi);
    ui->drawRect(x, y, 5, 5, rgb565(10, 20, 16));
    ui->fillRect(x + 2, y + 1, 1, 3, dark);
  };
  screw(4, 4); screw(151, 4); screw(4, 119); screw(151, 119);
  // 顶部状态栏
  ui->fillRoundRect(7, 4, 147, 13, 3, dark);
  ui->fillRect(10, 7, 2, 2, gold);
  ui->fillRect(12, 6, 2, 4, gold);
  drawPxF(16, 7, "STATUS", gold, dark, 1.0f);
  // 右上小图标
  for (int i = 0; i < 3; i++) {
    ui->fillRect(126 + i * 7, 8, 2, 2, gold);
    ui->fillRect(126 + i * 7, 11, 2, 2, blend565(gold, dark, 110));
  }
  ui->fillRect(143, 8, 2, 5, gold);
  // 奶油屏
  ui->fillRoundRect(9, 19, 143, 94, 5, cream);
  ui->drawRoundRect(9, 19, 143, 94, 5, dark);
  ui->fillRect(10, 20, 141, 1, creamHi);
  // 屏内标题栏
  ui->fillRoundRect(14, 23, 92, 13, 4, ink);
  drawPxF(19, 26, "STATUS", cream, ink, 1.0f);
  ui->fillRect(97, 28, 3, 3, cream);
  ui->fillRect(98, 29, 1, 1, ink);
  // 小怪物
  const int mx = 117, my = 28;
  ui->fillCircle(mx, my + 2, 4, rgb565(168, 136, 230));
  ui->fillTriangle(mx - 4, my - 1, mx - 2, my - 5, mx - 1, my - 1, rgb565(168, 136, 230));
  ui->fillTriangle(mx + 1, my - 1, mx + 3, my - 5, mx + 4, my - 1, rgb565(168, 136, 230));
  ui->fillCircle(mx - 2, my + 1, 1, ink);
  ui->fillCircle(mx + 2, my + 1, 1, ink);
  ui->fillRect(mx - 1, my + 4, 3, 1, ink);
  ui->fillRect(mx - 5, my + 2, 2, 2, rgb565(120, 180, 220));
  // 电池
  ui->drawRoundRect(126, 22, 23, 12, 2, ink);
  ui->fillRect(149, 25, 2, 6, ink);
  for (int i = 0; i < 4; i++) {
    const int m = (pcStats.mem < 0) ? 50 : (int)pcStats.mem;
    const bool on = (m >= (i + 1) * 20);
    ui->fillRect(128 + i * 5, 24, 4, 8, on ? ((i < 2) ? olive : gold) : blend565(cream, ink, 70));
  }
  // 三条数据行（Font0 x2）
  const int cpu = (int)pcStats.cpu, gpu = (int)pcStats.gpu, mem = (int)pcStats.mem;
  char ts[12], ps[8];
  fmtTempC((int)pcStats.cpuTemp, ts, sizeof(ts));
  fmtPctInt(cpu, ps, sizeof(ps));
  drawPxF(18, 42, "CPU", ink, cream, 1.0f);
  drawPxF(46, 38, ts, ink, cream, 2.0f);
  pcDrawPctRight(143, 38, cpu, ink, cream);
  drawSegBar(19, 53, 123, 3, cpu, (cpu >= 75) ? gold : olive, track, 3, 1);
  fmtTempC((int)pcStats.gpuTemp, ts, sizeof(ts));
  fmtPctInt(gpu, ps, sizeof(ps));
  drawPxF(18, 64, "GPU", ink, cream, 1.0f);
  drawPxF(46, 60, ts, ink, cream, 2.0f);
  pcDrawPctRight(143, 60, gpu, ink, cream);
  drawSegBar(19, 75, 123, 3, gpu, (gpu >= 75) ? gold : olive, track, 3, 1);
  fmtPctInt(mem, ps, sizeof(ps));
  drawPxF(18, 86, "MEM", ink, cream, 1.0f);
  pcDrawPctRight(143, 82, mem, ink, cream);
  drawSegBar(19, 97, 123, 3, mem, (mem >= 75) ? gold : olive, track, 3, 1);
  // 底部装饰条 + A/B 按钮
  ui->fillRoundRect(15, 103, 131, 8, 2, creamLo);
  for (int i = 0; i < 20; i++) {
    const uint32_t h = (uint32_t)(i + 5) * 2654435761u;
    const int x = 17 + (int)((h >> 10) % 110u);
    ui->drawPixel(x, 104 + (int)((h >> 4) % 6u), blend565(creamLo, ink, 100));
    if (i % 3 == 0) ui->drawPixel(x + 1, 104 + (int)((h >> 8) % 6u), blend565(creamLo, ink, 70));
  }
  ui->fillRect(129, 104, 6, 6, cream); ui->drawRect(129, 104, 6, 6, ink);
  ui->fillRect(137, 104, 6, 6, cream); ui->drawRect(137, 104, 6, 6, ink);
}

// 样式 6：绿进而生（PC MONITOR：三行荧光绿进度卡 + 右侧 RUN/TEMP/LOAD + 底部波形）
static void drawPcStyle6(uint32_t now) {
  const uint16_t bg = rgb565(5, 12, 6);
  const uint16_t lime = rgb565(150, 240, 54);
  const uint16_t limeDim = rgb565(38, 98, 28);
  const uint16_t limeMid = rgb565(72, 150, 38);
  const uint16_t track = rgb565(14, 36, 16);
  const uint16_t pale = rgb565(196, 242, 128);
  const uint16_t amber = rgb565(246, 176, 56);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 低对比网格
  for (int y = 4; y < 128; y += 8) ui->fillRect(0, y, 160, 1, rgb565(9, 22, 10));
  for (int x = 4; x < 160; x += 8) ui->fillRect(x, 0, 1, 128, rgb565(8, 20, 9));
  // 顶部标题
  drawPxF(80, 5, "PC MONITOR", lime, bg, 1.0f, lgfx::textdatum_t::top_center);
  ui->fillRect(45, 8, 8, 1, limeMid);
  ui->fillRect(107, 8, 8, 1, limeMid);
  // 左上像素小图标 + 右上括号
  for (int i = 0; i < 4; i++) {
    ui->fillRect(8 + (i % 2) * 3, 4 + (i / 2) * 3, 2, 2, (i & 1) ? amber : lime);
  }
  ui->fillRect(150, 4, 3, 1, lime); ui->fillRect(152, 5, 1, 5, lime);
  ui->fillRect(12, 14, 136, 1, limeMid);
  // 主面板
  ui->fillRoundRect(5, 18, 118, 85, 5, rgb565(7, 18, 8));
  ui->drawRoundRect(5, 18, 118, 85, 5, rgb565(36, 96, 28));
  // 右侧栏
  ui->fillRoundRect(127, 18, 27, 85, 5, rgb565(7, 17, 8));
  ui->drawRoundRect(127, 18, 27, 85, 5, rgb565(34, 88, 26));
  drawPxF(132, 29, "RUN", pale, rgb565(7, 17, 8), 1.0f);
  ui->fillRect(129, 32, 2, 2, lime);
  drawPxF(132, 48, "TEMP", amber, rgb565(7, 17, 8), 1.0f);
  ui->fillRect(129, 51, 2, 2, amber);
  drawPxF(132, 82, "LOAD", pale, rgb565(7, 17, 8), 1.0f);
  ui->fillRect(129, 85, 2, 2, lime);

  const int cpu = (int)pcStats.cpu, gpu = (int)pcStats.gpu, mem = (int)pcStats.mem;
  char ts[12], ps[8];
  auto iconBox = [&](int x, int y, int kind) {
    ui->fillRoundRect(x, y, 10, 16, 3, limeMid);
    ui->drawRoundRect(x, y, 10, 16, 3, lime);
    const uint16_t c = rgb565(8, 22, 10);
    if (kind == 0) { // 电源
      ui->drawCircle(x + 5, y + 8, 3, c);
      ui->fillRect(x + 4, y + 4, 2, 5, limeMid);
    } else if (kind == 1) { // 火焰
      ui->fillTriangle(x + 5, y + 5, x + 2, y + 11, x + 8, y + 11, c);
      ui->fillRect(x + 3, y + 10, 5, 2, c);
      ui->fillRect(x + 4, y + 9, 2, 2, limeMid);
    } else { // 内存芯片
      ui->drawRect(x + 3, y + 6, 5, 5, c);
      ui->fillRect(x + 4, y + 7, 3, 3, c);
    }
  };
  // CPU 卡片
  ui->fillRoundRect(8, 21, 112, 22, 4, rgb565(8, 22, 10));
  ui->drawRoundRect(8, 21, 112, 22, 4, rgb565(34, 92, 28));
  iconBox(13, 24, 0);
  fmtTempC((int)pcStats.cpuTemp, ts, sizeof(ts));
  fmtPctInt(cpu, ps, sizeof(ps));
  drawPxF(24, 25, "CPU", pale, rgb565(8, 22, 10), 1.0f);
  drawPxF(48, 25, ts, pale, rgb565(8, 22, 10), 1.0f);
  drawPxF(115, 25, ps, pale, rgb565(8, 22, 10), 1.0f, lgfx::textdatum_t::top_right);
  drawSegBar(25, 36, 89, 4, cpu, lime, track, 4, 1);
  ui->fillRect(25, 42, 89, 1, limeMid);
  // GPU 卡片（略靠右）
  ui->fillRoundRect(36, 46, 84, 22, 4, rgb565(8, 22, 10));
  ui->drawRoundRect(36, 46, 84, 22, 4, rgb565(34, 92, 28));
  iconBox(39, 49, 1);
  fmtTempC((int)pcStats.gpuTemp, ts, sizeof(ts));
  fmtPctInt(gpu, ps, sizeof(ps));
  drawPxF(52, 49, "GPU", pale, rgb565(8, 22, 10), 1.0f);
  drawPxF(73, 49, ts, pale, rgb565(8, 22, 10), 1.0f);
  drawPxF(119, 49, ps, pale, rgb565(8, 22, 10), 1.0f, lgfx::textdatum_t::top_right);
  drawSegBar(52, 60, 65, 4, gpu, lime, track, 4, 1);
  ui->fillRect(52, 66, 65, 1, limeMid);
  // MEM 卡片
  ui->fillRoundRect(8, 71, 112, 24, 4, rgb565(8, 22, 10));
  ui->drawRoundRect(8, 71, 112, 24, 4, rgb565(34, 92, 28));
  iconBox(13, 76, 2);
  fmtPctInt(mem, ps, sizeof(ps));
  drawPxF(24, 75, "MEM", pale, rgb565(8, 22, 10), 1.0f);
  drawPxF(53, 75, ps, pale, rgb565(8, 22, 10), 1.0f);
  drawSegBar(25, 87, 89, 4, mem, lime, track, 4, 1);
  ui->fillRect(25, 93, 89, 1, limeMid);

  // 底部活动条（由当前 CPU / GPU / 内存数据驱动）
  ui->fillRoundRect(10, 105, 144, 15, 3, rgb565(7, 16, 8));
  ui->drawRoundRect(10, 105, 144, 15, 3, rgb565(34, 88, 26));
  for (int i = 0; i < 54; i++) {
    const int h = pcDataBarHeight(i, 54, cpu, gpu, mem, 12);
    const int x = 14 + i * 2;
    if (x < 118) ui->fillRect(x, 112 - h / 2 - 1, 1, h, (i % 7 == 0) ? amber : lime);
  }
  char tbuf[12];
  const time_t nowT = time(nullptr);
  if (nowT > 1700000000) {
    struct tm lt; localtime_r(&nowT, &lt);
    snprintf(tbuf, sizeof(tbuf), "%02d:%02d", lt.tm_hour, lt.tm_min);
  } else strlcpy(tbuf, "00:00", sizeof(tbuf));
  drawPxF(126, 108, ">", lime, rgb565(7, 16, 8), 1.0f);
  drawPxF(151, 108, tbuf, pale, rgb565(7, 16, 8), 1.0f, lgfx::textdatum_t::top_right);
}

// 样式 7：赛博（三张霓虹卡片 CPU/GPU/MEM + 底部彩色频谱 + 侧边装饰）
static void drawPcStyle7(uint32_t now) {
  const uint16_t bg = rgb565(22, 15, 42);
  const uint16_t bg2 = rgb565(30, 21, 56);
  const uint16_t magenta = rgb565(244, 70, 204);
  const uint16_t blue = rgb565(68, 172, 252);
  const uint16_t green = rgb565(90, 232, 100);
  const uint16_t yellow = rgb565(250, 232, 92);
  const uint16_t cyan = rgb565(76, 222, 238);
  const uint16_t orange = rgb565(250, 142, 40);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 斜纹背景
  const uint16_t stripe = rgb565(38, 25, 68);
  for (int x = -64; x < 160; x += 6) {
    for (int y = 16; y < 122; y += 2) {
      const int sx = x + (y - 16);
      if (sx >= 8 && sx < 152) ui->fillRect(sx, y, 1, 1, stripe);
    }
  }
  // 左右侧边栏
  for (int side = 0; side < 2; side++) {
    const int x = side ? 151 : 5;
    ui->fillRect(x, 16, 4, 108, rgb565(15, 10, 30));
    ui->drawRect(x, 16, 4, 108, blend565(magenta, bg, 140));
    for (int i = 0; i < 10; i++) {
      ui->fillRect(x, 42 + i * 4, 4, 2, (i % 2) ? blend565(cyan, bg, 110) : blend565(magenta, bg, 120));
      ui->fillRect(x, 88 + i * 2, 4, 1, blend565(blue, bg, 90));
    }
    const int ax = side ? 150 : 10;
    ui->fillTriangle(ax, 24, ax + (side ? -4 : 4), 27, ax, 30, side ? magenta : yellow);
    ui->fillTriangle(ax, 114, ax + (side ? -4 : 4), 111, ax, 108, side ? magenta : yellow);
  }
  // 顶部标题
  // 小芯片图标
  ui->fillRoundRect(10, 5, 10, 8, 2, cyan);
  ui->drawRoundRect(11, 6, 8, 6, 1, bg2);
  for (int i = 0; i < 4; i++) {
    ui->fillRect(11 + i * 2, 3, 1, 2, cyan);
    ui->fillRect(11 + i * 2, 13, 1, 2, cyan);
  }
  drawPxF(23, 5, "CPU/GPU/MEM", magenta, bg, 1.0f);
  ui->fillRect(10, 16, 140, 1, blend565(magenta, bg, 180));
  for (int x = 108; x < 148; x += 2) ui->fillRect(x, 13, 2, 1, blend565(yellow, green, (uint8_t)((x - 108) * 255 / 40)));
  // 三张卡片（宽度微调到 44px 以容纳 2x 整数像素数字；保留原霓虹卡片设计）
  const int cx0[3] = {14, 60, 106};
  const int cw[3] = {44, 44, 44};
  const uint16_t border[3] = {magenta, blue, green};
  const int cpu = (int)pcStats.cpu, gpu = (int)pcStats.gpu, mem = (int)pcStats.mem;
  char ts[12];
  for (int i = 0; i < 3; i++) {
    const int x = cx0[i], w = cw[i], y = 31, h = 67;
    ui->fillRoundRect(x, y, w, h, 4, bg2);
    ui->drawRoundRect(x, y, w, h, 4, border[i]);
    ui->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 3, blend565(border[i], bg2, 150));
    ui->fillRect(x + 2, y + 2, w - 4, 2, blend565(border[i], bg2, 110));
    const int cxm = x + w / 2;
    if (i < 2) {
      drawPxF(cxm, y + 5, i == 0 ? "CPU" : "GPU", yellow, bg2, 1.0f, lgfx::textdatum_t::top_center);
      fmtTempShort((int)(i == 0 ? pcStats.cpuTemp : pcStats.gpuTemp), ts, sizeof(ts));
      drawPxF(cxm, y + 16, ts, (i == 0) ? yellow : cyan, bg2, 2.0f, lgfx::textdatum_t::top_center);
      ui->fillRect(x + 5, y + 36, w - 10, 1, blend565(border[i], bg2, 130));
      pcDrawPctBig(cxm, y + 42, (i == 0) ? cpu : gpu, (i == 0) ? orange : cyan, bg2);
      drawSegBar(x + 4, y + 59, w - 8, 5, (i == 0) ? cpu : gpu, (i == 0) ? orange : blue,
                 (i == 0) ? rgb565(64, 36, 34) : rgb565(24, 44, 82), 3, 1);
    } else {
      drawPxF(cxm, y + 5, "MEM", yellow, bg2, 1.0f, lgfx::textdatum_t::top_center);
      pcDrawPctBig(cxm, y + 20, mem, green, bg2);
      drawSegBar(x + 4, y + 42, w - 8, 5, mem, green, rgb565(20, 56, 32), 3, 1);
      drawPxF(cxm, y + 53, "USED", blend565(green, bg2, 90), bg2, 1.0f, lgfx::textdatum_t::top_center);
    }
  }
  // 底部彩色频谱（由 CPU / GPU / 内存当前值驱动）
  const int baseY = 123;
  for (int i = 0; i < 38; i++) {
    int h = pcDataBarHeight(i, 38, cpu, gpu, mem, 14);
    if (h < 1) h = 1;
    if (h > 14) h = 14;
    uint16_t col;
    if (i < 12) col = blend565(magenta, orange, (uint8_t)(i * 20));
    else if (i < 24) col = blend565(cyan, blue, (uint8_t)((i - 12) * 21));
    else col = blend565(blue, magenta, (uint8_t)((i - 24) * 18));
    ui->fillRect(21 + i * 3, baseY - h + 1, 2, h, col);
  }
  ui->fillRect(21, baseY + 1, 114, 1, blend565(magenta, blue, 120));
  // 角落点阵
  for (int r = 0; r < 3; r++) for (int c = 0; c < 5; c++) {
    ui->fillRect(13 + c * 3, 117 + r * 3, 2, 2, ((r + c) & 1) ? yellow : ((c & 1) ? green : cyan));
    ui->fillRect(135 + c * 3, 117 + r * 3, 2, 2, ((r + c) & 1) ? green : yellow);
  }
}

// 样式 8：黑客脑机（COMPUTER STATUS：橙色温度卡 + 电路大脑 + 百分比 + 心电波形）
static void drawPcStyle8(uint32_t now) {
  const uint16_t bg = rgb565(7, 15, 17);
  const uint16_t teal = rgb565(42, 196, 158);
  const uint16_t tealDim = rgb565(18, 82, 68);
  const uint16_t orange = rgb565(244, 150, 38);
  const uint16_t pale = rgb565(196, 232, 222);
  const uint16_t white = rgb565(228, 244, 238);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 细微网格
  for (int y = 20; y < 128; y += 6) ui->fillRect(0, y, 160, 1, rgb565(9, 20, 22));
  for (int x = 0; x < 160; x += 8) ui->fillRect(x, 0, 1, 128, rgb565(8, 18, 20));
  // 顶部卫星小图标
  const uint16_t skyblue = rgb565(76, 172, 224);
  ui->fillRect(10, 7, 5, 5, pale);
  ui->fillRect(5, 6, 4, 3, skyblue);
  ui->fillRect(16, 10, 4, 3, skyblue);
  ui->fillTriangle(10, 12, 5, 17, 13, 14, blend565(pale, bg, 110));
  drawPxF(80, 5, "COMPUTER STATUS", teal, bg, 1.0f, lgfx::textdatum_t::top_center);
  // 标题下方细分隔线（不再穿过标题文字）
  ui->fillRect(26, 16, 108, 1, blend565(teal, bg, 140));
  // 主总线（y=22..27）
  ui->fillRoundRect(12, 21, 140, 7, 2, rgb565(10, 24, 24));
  for (int x = 14; x < 148; x += 14) {
    const bool even = ((x / 14) & 1) == 0;
    ui->fillRect(x, 23, 8, 3, even ? orange : tealDim);
    if (even) ui->fillTriangle(x + 8, 22, x + 12, 24, x + 8, 27, orange);
    else ui->fillRect(x + 8, 24, 3, 1, teal);
  }
  ui->fillRect(10, 22, 4, 5, teal);
  ui->fillRect(148, 22, 4, 5, orange);
  // 主外框
  const uint16_t outer = rgb565(40, 120, 100);
  ui->drawRoundRect(8, 30, 144, 92, 5, blend565(orange, bg, 170));
  ui->drawRoundRect(9, 31, 142, 90, 4, blend565(teal, bg, 170));
  // 左侧 CPU/GPU 卡片（切角框）
  auto cutCard = [&](int x, int y, int w, int h) {
    ui->fillRoundRect(x, y, w, h, 3, rgb565(9, 20, 20));
    ui->drawRoundRect(x, y, w, h, 3, teal);
    ui->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 2, tealDim);
    ui->fillRect(x + 3, y + 3, 4, 2, blend565(teal, bg, 130));
  };
  cutCard(11, 33, 42, 31);
  cutCard(11, 70, 42, 31);
  char ts[12];
  const uint16_t cardC = rgb565(9, 20, 20);
  drawPxF(16, 35, "CPU", pale, cardC, 1.0f);
  drawPxF(48, 35, "\xF8" "C", teal, cardC, 1.0f, lgfx::textdatum_t::top_right);
  fmtTempShort((int)pcStats.cpuTemp, ts, sizeof(ts));
  drawPxF(32, 43, ts, orange, cardC, 2.0f, lgfx::textdatum_t::top_center);
  drawPxF(16, 72, "GPU", pale, cardC, 1.0f);
  drawPxF(48, 72, "\xF8" "C", teal, cardC, 1.0f, lgfx::textdatum_t::top_right);
  fmtTempShort((int)pcStats.gpuTemp, ts, sizeof(ts));
  drawPxF(32, 80, ts, orange, cardC, 2.0f, lgfx::textdatum_t::top_center);

  // 中央电路大脑（缩小到 42px 直径，和左右栏目留出空隙）
  const int mx = 80, cy = 61, mr = 21;
  ui->drawCircle(mx, cy, mr, blend565(teal, bg, 170));
  ui->drawCircle(mx, cy, mr - 1, rgb565(13, 42, 38));
  for (int sd = -1; sd <= 1; sd += 2) {
    ui->drawLine(mx + sd * 3, cy - 13, mx + sd * 3, cy + 13, blend565(teal, bg, 40));
    for (int k = 0; k < 4; k++) {
      const int y0 = cy - 13 + k * 8;
      const int len = (k == 1 || k == 2) ? 11 : 8;
      ui->drawLine(mx + sd * 3, y0, mx + sd * (3 + len), y0, blend565(teal, bg, 40));
      ui->fillCircle(mx + sd * (3 + len), y0, 2, blend565(teal, bg, 30));
      ui->fillCircle(mx + sd * (3 + len), y0, 1, bg);
      if (k < 3) {
        ui->drawLine(mx + sd * 3, y0, mx + sd * 8, y0 + 4, tealDim);
        ui->drawLine(mx + sd * 8, y0 + 4, mx + sd * 12, y0 + 4, blend565(teal, bg, 60));
        ui->fillCircle(mx + sd * 12, y0 + 4, 1, teal);
      }
    }
    ui->drawLine(mx + sd * 2, cy - 11, mx + sd * 8, cy - 16, tealDim);
    ui->fillCircle(mx + sd * 8, cy - 16, 2, teal);
    ui->drawLine(mx + sd * 2, cy + 11, mx + sd * 7, cy + 16, tealDim);
    ui->fillCircle(mx + sd * 7, cy + 16, 2, teal);
  }
  ui->fillCircle(mx, cy, 4, bg);
  ui->drawCircle(mx, cy, 4, teal);
  const int pulseY = cy - 12 + (int)((now / 55UL) % 25UL);
  ui->fillCircle(mx, pulseY, 2, pale);
  ui->fillCircle(mx - 3, pulseY + 3, 1, orange);
  // 顶部/底部小刻度（留在脑图上方与下方）
  for (int i = 0; i < 10; i++) {
    const int x = 65 + i * 3;
    ui->fillRect(x, 34, 1, 2, (i % 3 == 1) ? orange : tealDim);
    ui->fillRect(x, 88, 1, 2, (i % 4 == 2) ? orange : tealDim);
  }

  // 右侧三组百分比（标签 + 2x 数字，账号靠右不侵入中央脑图）
  const int cpu = (int)pcStats.cpu, gpu = (int)pcStats.gpu, mem = (int)pcStats.mem;
  drawPxF(151, 30, "CPU", teal, bg, 1.0f, lgfx::textdatum_t::top_right);
  pcDrawPctRight(151, 38, cpu, white, bg);
  drawPxF(151, 54, "GPU", teal, bg, 1.0f, lgfx::textdatum_t::top_right);
  pcDrawPctRight(151, 62, gpu, white, bg);
  drawPxF(151, 78, "MEM", teal, bg, 1.0f, lgfx::textdatum_t::top_right);
  pcDrawPctRight(151, 86, mem, white, bg);

  // 底部分隔 + LIVE 徽标 + 心电波形（各自占用独立区域）
  ui->fillRect(12, 103, 110, 1, tealDim);
  ui->fillRect(12, 103, 24, 1, teal);
  ui->fillRoundRect(127, 100, 24, 12, 3, rgb565(160, 174, 154));
  ui->drawRoundRect(127, 100, 24, 12, 3, pale);
  drawPxF(139, 102, "LIVE", rgb565(20, 36, 32), rgb565(160, 174, 154), 1.0f, lgfx::textdatum_t::top_center);
  const int ey = 117;
  ui->fillRect(14, ey, 108, 1, blend565(tealDim, bg, 80));
  const int load = cpu < 0 ? 30 : cpu;
  const int peak = 4 + load / 16;
  const int shift = (int)((now / 28UL) % 40UL);
  int prevY = ey;
  for (int x = 14; x <= 121; x++) {
    float amp = 0.0f;
    const int px = (x - 14 + shift) % 40;
    if (px == 8) amp = -0.15f;
    else if (px == 9) amp = -0.55f;
    else if (px == 10) amp = 1.0f;
    else if (px == 11) amp = -0.45f;
    else if (px == 12) amp = 0.25f;
    else if (px >= 16 && px <= 19) amp = 0.18f;
    const int y = ey - (int)(amp * (float)peak);
    if (x == 14) ui->drawPixel(x, y, pale);
    else ui->drawLine(x - 1, prevY, x, y, (amp > 0.5f) ? pale : teal);
    if (amp > 0.8f) ui->fillRect(x, y - 1, 2, 2, pale);
    prevY = y;
  }
  for (int x = 12; x < 122; x += 4) ui->fillRect(x, 124, 2, 1, blend565(orange, bg, 140));
  ui->fillTriangle(12, 114, 8, 116, 12, 118, teal);
}


// 普通页面顶栏（v5.8.1）：彻底移除空白顶栏（原 18px 空行不再占用屏幕），页面内容直接从 y=3 开始铺满；
// 标题（如“音乐中心 7/8”）仍只在切页时由 drawOverlayToast() 短暂弹窗显示。
static void drawHeader(const char* title, uint16_t accent) {
  (void)title;
  (void)accent;
}

// 系统菜单 / 子页面顶栏：深色顶栏 + 右侧信息胶囊（v5.8.1 移除左上角圆形图标）
static void drawMenuHeader(const char* title, const char* rightAscii, uint16_t accent) {
  ui->fillRect(0, 0, TFT_WIDTH, 18, C_HEADER);
  for (int x = 0; x < TFT_WIDTH; x += 8) {
    const int w = (x + 8 <= TFT_WIDTH) ? 8 : TFT_WIDTH - x;
    ui->fillRect(x, 16, w, 2, blend565(accent, C_HEADER, (uint8_t)(x * 235 / (TFT_WIDTH - 1))));
  }
  char tbuf[40];
  fitUtf8(tbuf, sizeof(tbuf), title, 18, true);
  ui->setFont(cnFont());
  ui->setTextDatum(lgfx::textdatum_t::middle_left);
  ui->setTextColor(C_TEXT, C_HEADER);
  ui->drawString(tbuf, 8, 9);
  if (rightAscii && rightAscii[0]) {
    const int tw = (int)strlen(rightAscii) * 6;
    const int rw = tw + 12;
    const int rx = TFT_WIDTH - rw - 4;
    ui->fillRoundRect(rx, 3, rw, 11, 5, C_CARD_HI);
    ui->drawRoundRect(rx, 3, rw, 11, 5, blend565(accent, C_LINE, 110));
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextDatum(lgfx::textdatum_t::middle_center);
    ui->setTextColor(C_TEXT, C_CARD_HI);
    ui->drawString(rightAscii, rx + rw / 2, 9);
  }
}

// 页面底部提示（左下角，12px 中文，透明背景）
static void drawHint(const char* text, uint16_t fg = C_HINT, uint16_t bg = C_BG) {
  char b[48];
  fitUtf8(b, sizeof(b), text, 24, false);
  ui->setFont(cnFont());
  ui->setTextDatum(lgfx::textdatum_t::bottom_left);
  ui->setTextColor(fg, bg);
  ui->drawString(b, 5, 127);
}

// 居中底部药丸提示（普通页面底部 / 菜单底部 / 确认框使用）：115..128 区域
static void drawHintCenter(const char* text, uint16_t fg = C_DIM, uint16_t bg = C_HEADER) {
  char b[48];
  fitUtf8(b, sizeof(b), text, 22, false);
  const int cols = utf8Cols(b);
  int w = cols * 6 + 18;
  if (w < 44) w = 44;
  if (w > 138) w = 138;
  const int x = (TFT_WIDTH - w) / 2;
  ui->fillRoundRect(x, 115, w, 13, 6, bg);
  ui->drawRoundRect(x, 115, w, 13, 6, C_LINE);
  ui->setFont(cnFont());
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(fg, bg);
  ui->drawString(b, TFT_WIDTH / 2, 122);
}

static uint16_t levelColor(int pct) {
  if (pct < 0) return C_LINE;
  if (pct < 50) return C_GREEN;
  if (pct < 80) return C_YELLOW;
  return C_RED;
}

static void formatRate(uint32_t kb, char* out, size_t n) {
  if (kb < 1000UL) {
    snprintf(out, n, "%luK", (unsigned long)kb);
  } else if (kb < 102400UL) {
    snprintf(out, n, "%lu.%luM", (unsigned long)(kb / 1024UL), (unsigned long)(((kb % 1024UL) * 10UL) / 1024UL));
  } else {
    snprintf(out, n, "%luM", (unsigned long)(kb / 1024UL));
  }
}

static void formatAge(uint32_t ageMs, char* out, size_t n) {
  uint32_t s = ageMs / 1000UL;
  if (s < 60UL) snprintf(out, n, "%lus", (unsigned long)s);
  else if (s < 3600UL) snprintf(out, n, "%lum", (unsigned long)(s / 60UL));
  else if (s < 86400UL) snprintf(out, n, "%luh", (unsigned long)(s / 3600UL));
  else snprintf(out, n, "%lud", (unsigned long)(s / 86400UL));
}

// 本地时间格式化（NTP 未同步时返回 false）
static bool formatLocalTime(const char* fmt, char* out, size_t n) {
  time_t t = time(nullptr);
  if (t < 1700000000) { if (n) out[0] = '\0'; return false; }
  struct tm tmv;
  localtime_r(&t, &tmv);
  return strftime(out, n, fmt, &tmv) > 0;
}

static int clampInt(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// 编码器旋转动作中文简称
static const char* encActionShortName(int action) {
  switch (action) {
    case 0: return "音量";
    case 1: return "亮度";
    case 2: return "滚轮";
    case 3: return "缩放";
    case 4: return "翻页";
    case 5: return "切换窗口";
    case 7: return "横向滚动";
    case 8: return "左摇杆";
    case 9: return "十字键";
    default: return "关闭";
  }
}

// 内置动作中文简称
static const char* actionShortName(int action) {
  if (action >= RADIO_ACTION_BASE && action < ACTION_TOTAL_COUNT) {
    static const char* radioShort[5] = { "电台播停", "电台播放", "电台暂停", "上一电台", "下一电台" };
    return radioShort[action - RADIO_ACTION_BASE];
  }
  if (action >= CUSTOM_ACTION_BASE) return "自定义";
  if (action < 0 || action >= BUILTIN_ACTION_COUNT) return "关闭";
  static const char* names[18] = {
    "复制", "粘贴", "剪切", "全选", "音量+", "音量-", "静音", "播放",
    "下一曲", "上一曲", "显示桌面", "切换窗口", "切换标签", "上一窗口", "下一窗口", "撤销", "保存", "关闭"
  };
  return names[action];
}

// v5.5：正式模式名称
static const char* pageTitleCn(int page) {
  switch (page) {
    case DPAGE_STATUS:  return "设备概览";
    case DPAGE_PC:      return "主机监控";
    case DPAGE_WEATHER: return "天气信息";
    case DPAGE_ANIM:    return "动态屏保";
    case DPAGE_NET:     return "网络信息";
    case DPAGE_GAME:    return "游戏中心";
    case DPAGE_MUSIC:   return "音乐中心";
    case DPAGE_CLOCK:   return "时钟中心";
    case DPAGE_RADIO:   return "收音机 FM";
    case DPAGE_TERM:    return "终端";
    default:            return "设备概览";
  }
}

// 页面专属快捷设置的标题与主题色
static const char* pageQuickTitleCn(int page) {
  switch (page) {
    case DPAGE_STATUS:  return "设备设置";
    case DPAGE_PC:      return "主机设置";
    case DPAGE_WEATHER: return "天气设置";
    case DPAGE_ANIM:    return "动态屏保";
    case DPAGE_NET:     return "网络设置";
    case DPAGE_GAME:    return "游戏中心";
    case DPAGE_MUSIC:   return "音乐设置";
    case DPAGE_CLOCK:   return "时钟设置";
    case DPAGE_RADIO:   return "收音机设置";
    case DPAGE_TERM:    return "终端设置";
    default:            return "页面设置";
  }
}

static uint16_t pageAccentColor(int page) {
  switch (page) {
    case DPAGE_STATUS:  return C_BLUE;
    case DPAGE_PC:      return C_CYAN;
    case DPAGE_WEATHER: return C_SKY;
    case DPAGE_ANIM:    return C_GREEN;
    case DPAGE_NET:     return C_TEAL;
    case DPAGE_GAME:    return C_ORANGE;
    case DPAGE_MUSIC:   return rgb565(255, 96, 170);
    case DPAGE_CLOCK:   return C_YELLOW;
    case DPAGE_RADIO:   return C_ORANGE;
    case DPAGE_TERM:    return C_GREEN;
    default:            return C_PURPLE;
  }
}

// v5.5/v5.10：音乐播放器样式名称
const char* musicStyleNameCn(int style) {
  switch (style) {
    case 1: return "沉浸歌词";
    case 2: return "霓虹电台";
    case 3: return "频谱舞台";
    case 4: return "复古磁带";
    case 5: return "声波星球";
    case 6: return "极光律动";
    case 7: return "黑胶特写";
    case 8: return "歌词卡片";
    case 9: return "复古卡片";
    case 10: return "复古磁带";
    case 11: return "宇宙星神";
    case 12: return "模拟声呐";
    case 13: return "绿野仙踪";
    case 14: return "调节器";
    case 15: return "赛博点整";
    case 16: return "赛博频段";
    case 17: return "RETRO MIX";
    case 18: return "STARLIGHT";
    case 19: return "WAVE MODE";
    case 20: return "MUSIC MODE";
    case 21: return "RADIO MODE";
    case 22: return "DJ MIX";
    default: return "流光唱片";
  }
}

// v5.10.0：电脑状态 / 网络信息页面样式名称
const char* pcStyleNameCn(int style) {
  switch (style) {
    case 1: return "环形仪表";
    case 2: return "极简大字";
    case 3: return "赛博条带";
    case 4: return "持续加速";
    case 5: return "简易监控";
    case 6: return "绿进而生";
    case 7: return "赛博";
    case 8: return "黑客脑机";
    default: return "经典三卡";
  }
}
const char* netStyleNameCn(int style) {
  switch (style) {
    case 1: return "信号仪表";
    case 2: return "数据面板";
    case 3: return "极简条带";
    default: return "经典卡片";
  }
}

static const char* modeTitleCn(Mode m) {
  switch (m) {
    case MODE_MACRO:   return "宏模式";
    case MODE_GAMEPAD: return "手柄模式";
    case MODE_NEUTRAL: return "键盘映射";
    case MODE_ERROR:   return "模式错误";
    default:           return "无模式";
  }
}

static uint16_t modeAccentColor(Mode m) {
  switch (m) {
    case MODE_MACRO:   return C_BLUE;
    case MODE_GAMEPAD: return C_PURPLE;
    case MODE_NEUTRAL: return C_GREEN;
    case MODE_ERROR:   return C_RED;
    default:           return C_DIM;
  }
}

static const char* modeSubTitleEn(Mode m) {
  switch (m) {
    case MODE_MACRO:   return "MACRO MODE";
    case MODE_GAMEPAD: return "GAMEPAD MODE";
    case MODE_NEUTRAL: return "KEYBOARD MODE";
    case MODE_ERROR:   return "MODE ERROR";
    default:           return "NO MODE";
  }
}

static const char* modeGlyph(Mode m) {
  switch (m) {
    case MODE_MACRO:   return "M";
    case MODE_GAMEPAD: return "G";
    case MODE_NEUTRAL: return "K";
    case MODE_ERROR:   return "!";
    default:           return "-";
  }
}

static const char* pageSubTitleEn(int page) {
  switch (page) {
    case DPAGE_STATUS:  return "DEVICE STATUS";
    case DPAGE_PC:      return "HOST MONITOR";
    case DPAGE_WEATHER: return "WEATHER INFO";
    case DPAGE_ANIM:    return "SCREENSAVER";
    case DPAGE_NET:     return "NETWORK INFO";
    case DPAGE_GAME:    return "GAME CENTER";
    case DPAGE_MUSIC:   return "MUSIC CENTER";
    case DPAGE_CLOCK:   return "CLOCK CENTER";
    case DPAGE_RADIO:   return "FM RADIO";
    default:            return "PAGE";
  }
}

static inline bool modeToastActive(uint32_t now) {
  return modeToastMode != MODE_NONE && (int32_t)(modeToastUntil - now) > 0;
}
static inline bool pageToastActive(uint32_t now) {
  return pageToastPage >= 0 && (int32_t)(pageToastUntil - now) > 0;
}
static inline bool overlayToastActive(uint32_t now) {
  return modeToastActive(now) || pageToastActive(now);
}

// 弹窗触发入口：模式切换 / 页面切换各自调用，后触发者覆盖前一个
void showModeToast(Mode m) {
  modeToastMode = m;
  modeToastUntil = millis() + MODE_TOAST_MS;
  pageToastPage = -1;
  pageToastUntil = 0;
}

void showPageToast(int page) {
  if (page < 0 || page >= (int)DPAGE_COUNT) return;
  if (uiMode != UI_NORMAL) return;   // 菜单内切页沿用菜单自身的“已切换到”提示
  pageToastPage = (int8_t)page;
  pageToastUntil = millis() + PAGE_TOAST_MS;
  modeToastMode = MODE_NONE;
  modeToastUntil = 0;
}

// v5.7/v5.8：通用滑入弹窗（画在页面内容之上，短暫显示后自动消失）
static void drawToastCard(lgfx::LovyanGFX* g, uint32_t now, uint32_t until, uint32_t dur,
                          uint16_t accent, const char* glyph, const char* title, const char* subtitle) {
  const uint32_t remain = (uint32_t)(until - now);
  if (remain == 0 || remain > dur + 50UL) return;
  const uint32_t age = (remain < dur) ? (dur - remain) : 0;
  int oy = 0;
  if (age < 220UL) {
    const float u = (float)age / 220.0f;
    const float inv = 1.0f - u;
    oy = (int)(-inv * inv * inv * 58.0f);
  }
  const int x = 18, y = 44 + oy, w = 124, h = 40;
  if (y + h < 0) return;
  const uint16_t body = rgb565(15, 23, 46);
  const uint16_t bodyHi = rgb565(26, 40, 76);
  const uint16_t shadow = rgb565(3, 5, 13);
  const uint16_t badgeBg = blend565(accent, body, 160);
  g->fillRoundRect(x + 2, y + 3, w, h, 9, shadow);
  g->fillRoundRect(x, y, w, h, 9, body);
  g->fillRoundRect(x + 2, y + 1, w - 4, 2, 1, bodyHi);
  g->drawRoundRect(x, y, w, h, 9, accent);
  g->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 8, blend565(accent, body, 130));
  // 左侧徽章（模式字母 / 页码）
  g->fillRoundRect(x + 7, y + 8, 26, 24, 7, badgeBg);
  g->drawRoundRect(x + 7, y + 8, 26, 24, 7, accent);
  g->setFont(&lgfx::fonts::Font2);
  g->setTextSize(1.0f);
  g->setTextDatum(lgfx::textdatum_t::middle_center);
  g->setTextColor(accent, badgeBg);
  g->drawString(glyph, x + 20, y + 20);
  // 中文标题 + 英文副标题
  g->setFont(cnFont());
  g->setTextSize(1.0f);
  g->setTextDatum(lgfx::textdatum_t::top_left);
  g->setTextColor(C_TEXT, body);
  g->drawString(title, x + 40, y + 6);
  g->setFont(&lgfx::fonts::Font0);
  g->setTextSize(1.0f);
  g->setTextDatum(lgfx::textdatum_t::top_left);
  g->setTextColor(blend565(accent, C_TEXT, 120), body);
  g->drawString(subtitle, x + 40, y + 24);
  g->fillCircle(x + w - 11, y + 10, 2, accent);
}

static void drawOverlayToastOn(lgfx::LovyanGFX* g, uint32_t now) {
  if (modeToastActive(now)) {
    drawToastCard(g, now, modeToastUntil, MODE_TOAST_MS, modeAccentColor(modeToastMode),
                  modeGlyph(modeToastMode), modeTitleCn(modeToastMode), modeSubTitleEn(modeToastMode));
  } else if (pageToastActive(now)) {
    const int pg = (int)pageToastPage;
    char title[40], glyph[4];
    snprintf(title, sizeof(title), "%s %d/%d", pageTitleCn(pg), pg + 1, (int)DPAGE_COUNT);
    snprintf(glyph, sizeof(glyph), "%d", pg + 1);
    drawToastCard(g, now, pageToastUntil, PAGE_TOAST_MS, pageAccentColor(pg),
                  glyph, title, pageSubTitleEn(pg));
  }
}

static void drawOverlayToast(uint32_t now) {
  drawOverlayToastOn(ui, now);
}

// ================= v5.9.0 助手通知 / OTA 进度浮层（v5.9.1：画进离屏画布，随整帧推送，无频闪） =================
static void overlayWrapText(lgfx::LovyanGFX* g, const char* text, int maxW, char lines[][64], int& lineCount, int maxLines) {
  lineCount = 0;
  char cur[64] = "";
  size_t curLen = 0;
  bool truncated = false;
  const char* p = text;
  while (*p && !truncated) {
    unsigned char c = (unsigned char)*p;
    int n = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : ((c & 0xF0) == 0xE0 ? 3 : 4));
    char cp[5] = {0};
    for (int i = 0; i < n && p[i]; i++) cp[i] = p[i];
    char trial[64];
    if (curLen + (size_t)n < sizeof(trial)) {
      memcpy(trial, cur, curLen);
      memcpy(trial + curLen, cp, (size_t)n);
      trial[curLen + (size_t)n] = '\0';
    } else {
      trial[0] = '\0';
    }
    if (trial[0] && g->textWidth(trial) <= maxW) {
      memcpy(cur, trial, curLen + (size_t)n + 1);
      curLen += (size_t)n;
      p += n;
    } else {
      if (curLen == 0) {
        memcpy(cur, cp, (size_t)n + 1);
        curLen = (size_t)n;
        p += n;
      }
      if (lineCount + 1 >= maxLines) { truncated = true; break; }
      strlcpy(lines[lineCount], cur, 64);
      lineCount++;
      cur[0] = '\0';
      curLen = 0;
    }
  }
  if (curLen > 0) {
    if (lineCount < maxLines) { strlcpy(lines[lineCount], cur, 64); lineCount++; }
    else truncated = true;
  }
  if (truncated && lineCount > 0) {
    char last[64];
    strlcpy(last, lines[lineCount - 1], sizeof(last));
    size_t l = strlen(last);
    if (l > 50) l = 50;
    strlcpy(last + l, "…", sizeof(last) - l);
    strlcpy(lines[lineCount - 1], last, 64);
  }
  if (lineCount == 0) { strlcpy(lines[0], "", 64); lineCount = 1; }
}

// 浮层卡片通用底：投影 + 深蓝主体 + 顶部高光 + 主题色双层描边 + 左侧发光竖条
static void overlayDrawCard(lgfx::LovyanGFX* g, int x, int y, int w, int h, uint16_t accent, uint16_t body, uint16_t bodyHi, uint16_t shadow) {
  g->fillRoundRect(x + 2, y + 3, w, h, 11, shadow);
  g->fillRoundRect(x, y, w, h, 11, body);
  g->fillRoundRect(x + 3, y + 1, w - 6, 2, 1, bodyHi);
  g->drawRoundRect(x, y, w, h, 11, blend565(accent, body, 110));
  g->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 10, blend565(accent, body, 55));
  g->fillRoundRect(x + 4, y + 10, 3, h - 20, 1, accent);
  g->fillRoundRect(x + 4, y + 10, 1, h - 20, 1, blend565(accent, C_TEXT, 110));
}

// 画到指定目标：uiPush() 里传入画布 ui（随整帧推送，无频闪）；自定义动画帧直接推 tft 时传入 &tft
static void assistantOverlayPush(lgfx::LovyanGFX* g) {
  if (!g) return;
  const uint32_t now = millis();
  const uint16_t body = rgb565(13, 21, 44);
  const uint16_t bodyHi = rgb565(30, 48, 88);
  const uint16_t shadow = rgb565(2, 4, 10);
  const uint16_t lineCol = rgb565(30, 44, 78);

  // OTA 进度 / 结果浮层优先
  const bool otaShow = (otaState == OTA_DOWNLOADING) ||
                       (otaState == OTA_ERROR && (uint32_t)(now - otaErrorAt) < 5000) ||
                       (otaState == OTA_DONE && (uint32_t)(now - otaDoneAt) < 1500);
  if (otaShow) {
    const uint16_t accent = (otaState == OTA_ERROR) ? rgb565(255, 110, 120) : C_CYAN;
    const int w = 146, h = 66, x = (TFT_WIDTH - w) / 2, y = (TFT_HEIGHT - h) / 2;
    overlayDrawCard(g, x, y, w, h, accent, body, bodyHi, shadow);
    g->setFont(cnFont());
    g->setTextSize(1.0f);
    g->setTextDatum(lgfx::textdatum_t::top_left);
    if (otaState == OTA_DOWNLOADING) {
      g->setTextColor(accent, body);
      char lb[48];
      snprintf(lb, sizeof(lb), "OTA 升级 %s", otaTargetTag[0] ? otaTargetTag : "");
      g->drawString(lb, x + 13, y + 8);
      int p = otaProgress < 0 ? 0 : (otaProgress > 100 ? 100 : otaProgress);
      char pb[12];
      snprintf(pb, sizeof(pb), "%d%%", p);
      g->setTextDatum(lgfx::textdatum_t::top_right);
      g->setTextColor(C_TEXT, body);
      g->drawString(pb, x + w - 10, y + 8);
      g->setTextDatum(lgfx::textdatum_t::top_left);
      const int bx = x + 13, bw = w - 25, by = y + 31, bh = 8;
      g->fillRoundRect(bx, by, bw, bh, 4, rgb565(26, 38, 70));
      int fw = (bw * p) / 100;
      if (fw > 0) {
        if (fw < bh) fw = bh;
        g->fillRoundRect(bx, by, fw, bh, 4, accent);
        g->fillRoundRect(bx + 2, by + 1, fw - 4, 2, 1, blend565(accent, C_TEXT, 120));
      }
      g->setFont(&lgfx::fonts::Font0);
      g->setTextColor(C_DIM, body);
      g->drawString("DOWNLOADING - DO NOT POWER OFF", bx, y + 46);
    } else if (otaState == OTA_DONE) {
      g->setTextColor(C_GREEN, body);
      g->drawString("OTA 完成", x + 13, y + 10);
      g->setTextColor(C_DIM, body);
      g->drawString("校验通过，正在重启...", x + 13, y + 34);
    } else {
      g->setTextColor(accent, body);
      g->drawString("OTA 失败", x + 13, y + 8);
      char eb[64];
      fitUtf8(eb, sizeof(eb), otaMsg[0] ? otaMsg : "unknown", 20, true);
      g->setTextColor(C_TEXT, body);
      g->drawString(eb, x + 13, y + 26);
      g->setTextColor(C_DIM, body);
      g->drawString("详见 OTA? 或串口日志", x + 13, y + 44);
    }
    return;
  }
  if (!assistantNotice[0]) return;
  const int32_t remainS = (int32_t)(assistantNoticeUntil - now);
  if (remainS <= 0) return;
  const uint32_t dur = assistantNoticeDurMs ? assistantNoticeDurMs : 4000UL;
  const uint32_t remain = (uint32_t)remainS;
  const uint32_t elapsed = (remain < dur) ? (dur - remain) : 0UL;
  const uint16_t accent = C_CYAN;
  const uint16_t accent2 = rgb565(150, 228, 255);

  char lines[3][64];
  int nLines = 0;
  g->setFont(cnFont());
  g->setTextSize(1.0f);
  const int w = 148, x = (TFT_WIDTH - w) / 2;
  const int tx = x + 13, maxW = w - 24;
  overlayWrapText(g, assistantNotice, maxW, lines, nLines, 3);
  const int h = 42 + nLines * 16;
  // 滑入（ease-out cubic，从上方落入）/ 滑出（ease-in，向上收起）
  int oy = 0;
  if (elapsed < ASSISTANT_SLIDE_IN_MS) {
    const float u = (float)elapsed / (float)ASSISTANT_SLIDE_IN_MS;
    const float inv = 1.0f - u;
    oy -= (int)(inv * inv * inv * (float)(h + 12));
  }
  if (remain < ASSISTANT_SLIDE_OUT_MS) {
    const float u = 1.0f - (float)remain / (float)ASSISTANT_SLIDE_OUT_MS;
    oy -= (int)(u * u * (float)(h + 12));
  }
  const int y = (TFT_HEIGHT - h) / 2 + oy;
  if (y + h < 0 || y > TFT_HEIGHT) return;
  overlayDrawCard(g, x, y, w, h, accent, body, bodyHi, shadow);
  // 标题行：呼吸圆点 + “通知” + 右侧 ASSISTANT
  const bool pulse = ((now / 240UL) & 1U) != 0;
  if (pulse) g->drawCircle(tx + 2, y + 13, 4, blend565(accent, body, 130));
  g->fillCircle(tx + 2, y + 13, pulse ? 3 : 2, accent);
  g->setTextDatum(lgfx::textdatum_t::top_left);
  g->setTextColor(accent, body);
  g->drawString("通知", tx + 9, y + 7);
  g->setFont(&lgfx::fonts::Font0);
  g->setTextSize(1.0f);
  g->setTextDatum(lgfx::textdatum_t::top_right);
  g->setTextColor(blend565(accent, body, 160), body);
  g->drawString("ASSISTANT", x + w - 10, y + 9);
  // 分隔线
  g->fillRect(tx, y + 24, w - 23, 1, lineCol);
  // 正文（最多 3 行）
  g->setFont(cnFont());
  g->setTextSize(1.0f);
  g->setTextDatum(lgfx::textdatum_t::top_left);
  g->setTextColor(C_TEXT, body);
  for (int i = 0; i < nLines; i++) {
    g->drawString(lines[i], tx, y + 29 + i * 16);
  }
  // 底部剩余时间进度条
  const int bx = tx, bw = w - 24, by = y + h - 9;
  g->fillRoundRect(bx, by, bw, 3, 1, rgb565(26, 38, 70));
  int fw = (int)((long)bw * (long)(remain > dur ? dur : remain) / (long)dur);
  if (fw > 0) {
    if (fw < 3) fw = 3;
    g->fillRoundRect(bx, by, fw, 3, 1, accent);
    g->fillRect(bx + fw - 1, by, 1, 3, accent2);
  }
}

// ---------- WiFi 状态描述（页面 / 菜单 / 串口共用） ----------
static const char* wifiStateKey() {
  if (!wifiOn) return "off";
  if (wifiSsid.length() == 0) return "noconfig";
  switch (wifiState) {
    case WS_CONNECTING: return "connecting";
    case WS_CONNECTED:  return "connected";
    case WS_FAILED:     return "failed";
    default:              return "off";
  }
}

static const char* wifiStateCn() {
  if (!wifiOn) return "已关闭";
  if (wifiSsid.length() == 0) return "未配置";
  switch (wifiState) {
    case WS_CONNECTING: return "连接中...";
    case WS_CONNECTED:  return "已连接";
    case WS_FAILED:     return "连接失败";
    default:              return "等待连接";
  }
}

static uint16_t wifiStateColor() {
  if (!wifiOn) return C_DIM;
  if (wifiSsid.length() == 0) return C_ORANGE;
  switch (wifiState) {
    case WS_CONNECTING: return C_YELLOW;
    case WS_CONNECTED:  return C_GREEN;
    case WS_FAILED:     return C_RED;
    default:              return C_DIM;
  }
}

// ---------- 第 1 页：设备状态（v5.2 卡片式重设计） ----------
void drawStatusPage(uint32_t now) {
  uint16_t modeCol = C_BLUE;
  switch (currentMode) {
    case MODE_MACRO:   modeCol = C_BLUE;   break;
    case MODE_GAMEPAD: modeCol = C_PURPLE; break;
    case MODE_NEUTRAL: modeCol = C_GREEN;  break;
    case MODE_ERROR:   modeCol = C_RED;    break;
    default: break;
  }

  drawBackdrop();
  // v5.8.1：去掉空顶栏，内容从 y=3 开始并重新铺满 128px 屏幕

  // 5×2 立体键帽网格：按下时点亮并加高光
  const int gridX = 6, gridY = 3, cellW = 28, cellH = 18, gap = 3;
  for (int i = 0; i < 10; i++) {
    const int col = i % 5;
    const int row = i / 5;
    const int x = gridX + col * (cellW + gap);
    const int y = gridY + row * (cellH + gap);
    const bool pressed = btnStates[i].debouncedState;
    char kb[4];
    snprintf(kb, sizeof(kb), "K%d", i + 1);
    if (pressed) {
      ui->fillRoundRect(x, y, cellW, cellH, 4, C_YELLOW);
      ui->fillRoundRect(x + 2, y + 1, cellW - 4, 3, 2, blend565(C_YELLOW, C_TEXT, 130));
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(rgb565(26, 22, 10), C_YELLOW);
      ui->drawString(kb, x + cellW / 2, y + cellH / 2 + 1);
    } else {
      ui->fillRoundRect(x, y, cellW, cellH, 4, C_CARD_HI);
      ui->drawRoundRect(x, y, cellW, cellH, 4, C_STROKE);
      ui->fillRoundRect(x + 2, y + 1, cellW - 4, 2, 1, blend565(C_CARD_HI, C_TEXT, 45));
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(C_DIM, C_CARD_HI);
      ui->drawString(kb, x + cellW / 2, y + cellH / 2 + 1);
    }
  }

  const int mIdx = modeIndex(currentMode);
  char buf[56];

  // 编码器动作卡片（左侧主题色竖条）
  drawCardGlow(5, 45, 150, 19, modeCol);
  drawCn(12, 48, "旋", C_HINT, C_CARD);
  fitUtf8(buf, sizeof(buf), mIdx >= 0 ? encActionShortName(encActionMode[mIdx]) : "--", 9, false);
  drawCn(24, 48, buf, C_TEXT, C_CARD);
  ui->fillRect(82, 50, 1, 10, C_LINE);
  drawCn(89, 48, "按", C_HINT, C_CARD);
  fitUtf8(buf, sizeof(buf), mIdx >= 0 ? actionShortName(encSwActionMode[mIdx]) : "--", 8, false);
  drawCn(101, 48, buf, C_TEXT, C_CARD);

  // 运行信息卡片：3 行（12px 字体，18px 行距，铺满到底部）
  drawCard(5, 67, 150, 58);
  const uint32_t up = now / 1000UL;
  snprintf(buf, sizeof(buf), "运行 %02lu:%02lu:%02lu",
           (unsigned long)(up / 3600UL),
           (unsigned long)((up % 3600UL) / 60UL),
           (unsigned long)(up % 60UL));
  drawCn(11, 70, buf, C_TEXT, C_CARD);
  ui->fillRect(11, 83, 138, 1, rgb565(30, 42, 74));

  char tbuf[24];
  if (formatLocalTime("%m-%d %H:%M:%S", tbuf, sizeof(tbuf))) {
    drawCn(11, 88, tbuf, C_TEXT, C_CARD);
  } else {
    drawCn(11, 88, "时间未同步", C_HINT, C_CARD);
  }
  drawCn(150, 88, hidLocked ? "锁定:开" : "锁定:关", hidLocked ? C_ORANGE : C_DIM, C_CARD, lgfx::textdatum_t::top_right);
  ui->fillRect(11, 101, 138, 1, rgb565(30, 42, 74));

  // 第三行：WiFi 状态 + 在线天气开关
  ui->fillCircle(14, 112, 2, wifiStateColor());
  snprintf(buf, sizeof(buf), "WiFi %s", wifiStateCn());
  drawCn(20, 106, buf, wifiStateColor(), C_CARD);
  drawCn(150, 106, wxOn ? "在线天气 开" : "在线天气 关", wxOn ? C_HINT : C_HINT, C_CARD, lgfx::textdatum_t::top_right);

}

// ---------- 第 2 页：电脑状态（v5.2 三卡片 + 信息卡） ----------
void drawPcPage(uint32_t now) {
  drawBackdrop();
  // v5.8.1：去掉空顶栏，内容从 y=3 开始并重新铺满屏幕

  if (!pcStats.valid) {
    drawCard(14, 8, 132, 114);
    // 显示器图标（带呼吸感点缀）
    const bool blink = ((now / 600UL) & 1U) != 0;
    ui->drawRoundRect(55, 20, 50, 32, 4, C_STROKE);
    ui->fillRoundRect(58, 23, 44, 26, 3, blink ? C_NAVY : C_CARD_HI);
    ui->fillRoundRect(74, 52, 12, 4, 1, C_STROKE);
    ui->fillRoundRect(64, 56, 32, 3, 1, C_STROKE);
    ui->fillCircle(80, 36, 4, blink ? C_CYAN : C_BLUE);
    ui->fillCircle(80, 36, 1, C_TEXT);
    drawCn(80, 74, "等待电脑数据", C_TEXT, C_CARD, lgfx::textdatum_t::middle_center);
    drawCn(80, 92, "运行 pc-agent.py", C_DIM, C_CARD, lgfx::textdatum_t::middle_center);
    drawCn(80, 108, "并保持 USB 连接", C_HINT, C_CARD, lgfx::textdatum_t::middle_center);
    return;
  }

  // v5.10.0：电脑状态也支持多套样式（经典三卡 / 环形仪表 / 极简大字 / 赛博条带）
  const char* labels[3] = {"CPU", "内存", "显卡"};
  const int vals[3] = {(int)pcStats.cpu, (int)pcStats.mem, (int)pcStats.gpu};
  const uint16_t cols[3] = {
    (vals[0] < 0) ? C_HINT : levelColor(vals[0]),
    (vals[1] < 0) ? C_HINT : levelColor(vals[1]),
    (vals[2] < 0) ? C_HINT : levelColor(vals[2])
  };
  auto fmtPct = [&](int v, char* out, size_t n) {
    if (v < 0) strlcpy(out, "--", n);
    else snprintf(out, n, "%d%%", v);
  };
  char t1[10], t2[10], line[64];
  if (pcStats.cpuTemp > -100) snprintf(t1, sizeof(t1), "%dC", (int)pcStats.cpuTemp);
  else strlcpy(t1, "--", sizeof(t1));
  if (pcStats.gpuTemp > -100) snprintf(t2, sizeof(t2), "%dC", (int)pcStats.gpuTemp);
  else strlcpy(t2, "--", sizeof(t2));
  char up[10], dn[10];
  formatRate(pcStats.netUp, up, sizeof(up));
  formatRate(pcStats.netDown, dn, sizeof(dn));
  char freq[16];
  if (pcStats.cpuClock > 0) {
    snprintf(freq, sizeof(freq), "%lu.%02luG",
             (unsigned long)(pcStats.cpuClock / 1000U),
             (unsigned long)((pcStats.cpuClock % 1000U) / 10U));
  } else {
    strlcpy(freq, "--", sizeof(freq));
  }
  const uint32_t ageMs = (uint32_t)(now - pcStats.lastUpdate);
  char age[10];
  formatAge(ageMs, age, sizeof(age));
  uint16_t ageCol = C_DIM;
  if (ageMs > 60000UL) ageCol = C_RED;
  else if (ageMs > 10000UL) ageCol = C_ORANGE;

  if (pcStyle == 1) {
    // ===== 样式 1：环形仪表（三环 + 底部信息卡） =====
    const int cyG = 40;
    const int xs[3] = {30, 80, 130};
    for (int i = 0; i < 3; i++) {
      const int cx = xs[i];
      char pb[8];
      fmtPct(vals[i], pb, sizeof(pb));
      drawCn(cx, 4, labels[i], cols[i], backdropColorAt(8), lgfx::textdatum_t::top_center);
      const float kPi = 3.14159265f;
      drawThickArc(cx, cyG, 20, 15, -kPi * 0.5f, -kPi * 0.5f + 2.0f * kPi, rgb565(20, 30, 56));
      const int v = vals[i] < 0 ? 0 : (vals[i] > 100 ? 100 : vals[i]);
      if (v > 0) {
        const float end = -kPi * 0.5f + (float)v * 0.01f * 2.0f * kPi;
        drawThickArc(cx, cyG, 20, 15, -kPi * 0.5f, end, cols[i]);
      }
      ui->setFont(&lgfx::fonts::Font2);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(cols[i], backdropColorAt(cyG));
      ui->drawString(pb, cx, cyG + 1);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(1.0f);
    }
    drawCard(5, 66, 150, 59);
    drawCn(11, 71, "温度", C_HINT, C_CARD);
    snprintf(line, sizeof(line), "CPU %s", t1);
    drawCn(44, 71, line, C_ORANGE, C_CARD);
    snprintf(line, sizeof(line), "GPU %s", t2);
    drawCn(104, 71, line, C_ORANGE, C_CARD);
    ui->fillRect(11, 86, 138, 1, rgb565(30, 42, 74));
    drawCn(11, 90, "网速", C_HINT, C_CARD);
    snprintf(line, sizeof(line), "上 %s/s  下 %s/s", up, dn);
    drawCn(44, 90, line, C_CYAN, C_CARD);
    ui->fillRect(11, 104, 138, 1, rgb565(30, 42, 74));
    drawCn(11, 108, "频率", C_HINT, C_CARD);
    drawCn(44, 108, freq, C_TEXT, C_CARD);
    snprintf(line, sizeof(line), "更新 %s", age);
    drawCn(150, 108, line, ageCol, C_CARD, lgfx::textdatum_t::top_right);
    return;
  }
  if (pcStyle == 2) {
    // ===== 样式 2：极简大字（CPU 巨幅数字 + 内存/显卡 + 底部三行摘要） =====
    const uint16_t c0 = cols[0];
    drawCn(12, 6, "CPU 使用率", C_HINT, backdropColorAt(10));
    char pb[8];
    fmtPct(vals[0], pb, sizeof(pb));
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(c0, backdropColorAt(26));
    ui->drawString(pb, 80, 18);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    char pb1[8], pb2[8], l2[28], l3[28];
    fmtPct(vals[1], pb1, sizeof(pb1));
    fmtPct(vals[2], pb2, sizeof(pb2));
    snprintf(l2, sizeof(l2), "内存 %s", pb1);
    snprintf(l3, sizeof(l3), "显卡 %s", pb2);
    drawCn(12, 58, l2, cols[1], backdropColorAt(62));
    drawCn(148, 58, l3, cols[2], backdropColorAt(62), lgfx::textdatum_t::top_right);
    drawBar(12, 74, 136, 5, vals[0] < 0 ? 0 : vals[0], c0, C_PANEL2);
    drawCn(12, 84, "温度", C_HINT, backdropColorAt(88));
    snprintf(line, sizeof(line), "CPU %s  GPU %s", t1, t2);
    drawCn(46, 84, line, C_ORANGE, backdropColorAt(88));
    drawCn(12, 99, "网速", C_HINT, backdropColorAt(103));
    snprintf(line, sizeof(line), "上 %s/s  下 %s/s", up, dn);
    drawCn(46, 99, line, C_CYAN, backdropColorAt(103));
    drawCn(12, 113, "频率", C_HINT, backdropColorAt(117));
    drawCn(46, 113, freq, C_TEXT, backdropColorAt(117));
    snprintf(line, sizeof(line), "更新 %s", age);
    drawCn(150, 113, line, ageCol, backdropColorAt(117), lgfx::textdatum_t::top_right);
    return;
  }
  if (pcStyle == 4) { drawPcStyle4(now); return; }
  if (pcStyle == 5) { drawPcStyle5(now); return; }
  if (pcStyle == 6) { drawPcStyle6(now); return; }
  if (pcStyle == 7) { drawPcStyle7(now); return; }
  if (pcStyle == 8) { drawPcStyle8(now); return; }
  if (pcStyle == 3) {
    // ===== 样式 3：赛博条带（三列竖向能量条 + 底部数据带） =====
    for (int i = 0; i < 3; i++) {
      const int x = 5 + i * 51;
      drawCard(x, 3, 48, 76, C_CARD, blend565(cols[i], C_LINE, 150), 6);
      drawCn(x + 24, 6, labels[i], cols[i], C_CARD, lgfx::textdatum_t::top_center);
      char pb[8];
      fmtPct(vals[i], pb, sizeof(pb));
      drawCn(x + 24, 21, pb, cols[i], C_CARD, lgfx::textdatum_t::top_center);
      // 竖向能量条
      const int bx = x + 16, by = 38, bw = 16, bh = 36;
      ui->fillRoundRect(bx, by, bw, bh, 4, rgb565(12, 18, 38));
      const int v = vals[i] < 0 ? 0 : (vals[i] > 100 ? 100 : vals[i]);
      const int fh = (bh * v) / 100;
      if (fh > 0) {
        ui->fillRoundRect(bx, by + bh - fh, bw, fh, 3, cols[i]);
        ui->fillRect(bx + 2, by + bh - fh + 1, bw - 4, 1, blend565(cols[i], C_TEXT, 130));
      }
      for (int k = 1; k < 4; k++) ui->fillRect(bx, by + (bh * k) / 4, bw, 1, rgb565(8, 12, 26));
    }
    drawCard(5, 83, 150, 43, C_CARD, C_LINE, 6);
    drawCn(11, 86, "网速", C_HINT, C_CARD);
    snprintf(line, sizeof(line), "上 %s/s  下 %s/s", up, dn);
    drawCn(44, 86, line, C_CYAN, C_CARD);
    drawCn(11, 98, "温度", C_HINT, C_CARD);
    snprintf(line, sizeof(line), "CPU %s  GPU %s", t1, t2);
    drawCn(44, 98, line, C_ORANGE, C_CARD);
    drawCn(11, 110, "频率", C_HINT, C_CARD);
    drawCn(44, 110, freq, C_TEXT, C_CARD);
    snprintf(line, sizeof(line), "更新 %s", age);
    drawCn(150, 110, line, ageCol, C_CARD, lgfx::textdatum_t::top_right);
    return;
  }

  // ===== 样式 0（默认）：经典三卡 + 信息卡 =====
  for (int i = 0; i < 3; i++) {
    const int x = 5 + i * 51;
    const int v = vals[i];
    const uint16_t col = cols[i];
    char pct[8];
    fmtPct(v, pct, sizeof(pct));

    drawCard(x, 3, 48, 55, C_CARD, blend565(col, C_LINE, 150));
    drawCn(x + 6, 6, labels[i], C_DIM, C_CARD);
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_right);
    ui->setTextColor(col, C_CARD);
    ui->drawString(pct, x + 48 - 5, 31);
    drawBar(x + 5, 45, 38, 7, v < 0 ? 0 : v, col);
  }

  // 信息卡片：温度 / 网速 / 频率与更新时间（3 行铺满到底部）
  drawCard(5, 62, 150, 63);
  drawCn(11, 68, "温度", C_HINT, C_CARD);
  snprintf(line, sizeof(line), "CPU %s", t1);
  drawCn(50, 68, line, C_ORANGE, C_CARD);
  snprintf(line, sizeof(line), "GPU %s", t2);
  drawCn(110, 68, line, C_ORANGE, C_CARD);
  ui->fillRect(11, 85, 138, 1, rgb565(30, 42, 74));

  drawCn(11, 89, "网速", C_HINT, C_CARD);
  snprintf(line, sizeof(line), "上 %s/s  下 %s/s", up, dn);
  drawCn(50, 89, line, C_CYAN, C_CARD);
  ui->fillRect(11, 104, 138, 1, rgb565(30, 42, 74));

  drawCn(11, 108, "频率", C_HINT, C_CARD);
  drawCn(50, 108, freq, C_TEXT, C_CARD);
  snprintf(line, sizeof(line), "更新 %s", age);
  drawCn(150, 108, line, ageCol, C_CARD, lgfx::textdatum_t::top_right);

}

static void drawThickArc(int cx, int cy, int rOuter, int rInner, float aStart, float aEnd, uint16_t col);

// ---------- 第 3 页：天气（v5.8：4 套动态样式 + 实时动画） ----------
const char* weatherStyleNameCn(int style) {
  switch (style) {
    case 1: return "动态天空";
    case 2: return "气象仪表";
    case 3: return "雷达回波";
    default: return "晴空卡片";
  }
}
const char* weatherStyleShortCn(int style) { return weatherStyleNameCn(style); }

static uint16_t weatherStyleAccent(int style) {
  switch (style) {
    case 1: return C_SKY;
    case 2: return C_CYAN;
    case 3: return rgb565(80, 240, 170);
    default: return C_BLUE;
  }
}

static bool wxCodeRain(int code) { return (code >= 51 && code <= 67) || (code >= 80 && code <= 82); }
static bool wxCodeSnow(int code) { return (code >= 71 && code <= 77) || code == 85 || code == 86; }
static bool wxCodeThunder(int code) { return code >= 95; }
static bool wxCodeFog(int code) { return code == 45 || code == 48; }
static bool wxCodeClear(int code) { return code == 0 || code == 1; }

static void drawSunIcon(int cx, int cy) {
  ui->fillCircle(cx, cy, 11, C_SUN);
  for (int i = 0; i < 8; i++) {
    const float a = (float)i * 0.785398f;
    const int x1 = cx + (int)(15.0f * cosf(a));
    const int y1 = cy + (int)(15.0f * sinf(a));
    const int x2 = cx + (int)(20.0f * cosf(a));
    const int y2 = cy + (int)(20.0f * sinf(a));
    ui->drawLine(x1, y1, x2, y2, C_SUN);
  }
}

static void drawCloudShape(int cx, int cy, uint16_t col) {
  ui->fillCircle(cx - 10, cy + 2, 8, col);
  ui->fillCircle(cx + 8, cy + 2, 9, col);
  ui->fillCircle(cx, cy - 5, 10, col);
  ui->fillRoundRect(cx - 18, cy + 2, 38, 12, 6, col);
}

static void drawCloudScaled(int cx, int cy, uint16_t col, float sc) {
  int r1 = (int)(8.0f * sc); if (r1 < 2) r1 = 2;
  int r2 = (int)(9.0f * sc); if (r2 < 2) r2 = 2;
  int r3 = (int)(10.0f * sc); if (r3 < 2) r3 = 2;
  int h = (int)(12.0f * sc); if (h < 4) h = 4;
  ui->fillCircle(cx - (int)(10.0f * sc), cy + (int)(2.0f * sc), r1, col);
  ui->fillCircle(cx + (int)(8.0f * sc), cy + (int)(2.0f * sc), r2, col);
  ui->fillCircle(cx, cy - (int)(5.0f * sc), r3, col);
  ui->fillRoundRect(cx - (int)(18.0f * sc), cy + (int)(2.0f * sc), (int)(38.0f * sc), h, h / 2, col);
}

void drawWeatherIcon(int cx, int cy, int code) {
  if (code == 0 || code == 1) {
    drawSunIcon(cx, cy);
  } else if (code == 2) {
    drawSunIcon(cx + 10, cy - 8);
    drawCloudShape(cx - 4, cy + 6, C_CLOUD);
  } else if (code == 45 || code == 48) {
    drawCloudShape(cx, cy - 10, C_CLOUD_D);
    ui->drawLine(cx - 20, cy + 12, cx + 20, cy + 12, C_CLOUD);
    ui->drawLine(cx - 14, cy + 18, cx + 14, cy + 18, C_CLOUD);
    ui->drawLine(cx - 20, cy + 24, cx + 20, cy + 24, C_CLOUD);
  } else if (wxCodeRain(code)) {
    drawCloudShape(cx, cy - 6, C_CLOUD);
    for (int i = 0; i < 3; i++) {
      const int rx = cx - 12 + i * 12;
      ui->drawLine(rx, cy + 11, rx - 3, cy + 21, C_RAIN);
      ui->drawLine(rx + 1, cy + 11, rx - 2, cy + 21, C_RAIN);
    }
  } else if (wxCodeSnow(code)) {
    drawCloudShape(cx, cy - 6, C_CLOUD);
    for (int i = 0; i < 3; i++) {
      const int sx = cx - 12 + i * 12;
      ui->fillCircle(sx, cy + 15, 2, C_TEXT);
      ui->fillCircle(sx + 6, cy + 22, 2, C_TEXT);
    }
  } else if (wxCodeThunder(code)) {
    drawCloudShape(cx, cy - 8, C_CLOUD);
    ui->fillTriangle(cx + 4, cy + 4, cx - 6, cy + 18, cx + 3, cy + 18, C_SUN);
    ui->fillTriangle(cx + 1, cy + 13, cx + 9, cy + 13, cx - 3, cy + 26, C_SUN);
  } else {
    drawCloudShape(cx, cy, C_CLOUD);
  }
}

// 动态天气图标（用于卡片 / 仪表等小尺寸场景）
static void drawSunAnim(int cx, int cy, uint32_t now, uint16_t bg, float sc) {
  const float t = (float)now * 0.001f;
  const int r = (int)(11.0f * sc);
  const int pulse = (int)(sinf(t * 2.4f) * 1.5f * sc);
  ui->fillCircle(cx, cy, r + 4 + pulse, blend565(bg, C_SUN, 70));
  ui->fillCircle(cx, cy, r + pulse / 2, C_SUN);
  for (int i = 0; i < 8; i++) {
    const float a = (float)i * 0.785398f + t * 0.65f;
    const int x1 = cx + (int)(cosf(a) * (float)(r + 4));
    const int y1 = cy + (int)(sinf(a) * (float)(r + 4));
    const int x2 = cx + (int)(cosf(a) * (float)(r + 9));
    const int y2 = cy + (int)(sinf(a) * (float)(r + 9));
    ui->drawLine(x1, y1, x2, y2, C_YELLOW);
  }
}

static void drawWeatherIconAnim(int cx, int cy, int code, uint32_t now, uint16_t bg) {
  const float t = (float)now * 0.001f;
  if (code == 0 || code == 1) {
    drawSunAnim(cx, cy, now, bg, 1.0f);
  } else if (code == 2) {
    drawSunAnim(cx + 9, cy - 8, now, bg, 0.72f);
    const int dx = (int)(sinf(t * 1.3f) * 2.0f);
    drawCloudScaled(cx - 4 + dx, cy + 6, C_CLOUD, 0.95f);
  } else if (wxCodeFog(code)) {
    const int dx = (int)(sinf(t * 0.9f) * 2.0f);
    drawCloudScaled(cx + dx, cy - 8, C_CLOUD_D, 0.95f);
    for (int i = 0; i < 3; i++) {
      const int off = (int)(sinf(t * 1.1f + (float)i * 1.4f) * 4.0f);
      ui->fillRoundRect(cx - 20 + off, cy + 10 + i * 6, 40, 2, 1, C_CLOUD);
    }
  } else if (wxCodeRain(code)) {
    const int dx = (int)(sinf(t * 1.2f) * 1.5f);
    drawCloudScaled(cx + dx, cy - 7, C_CLOUD, 0.95f);
    for (int i = 0; i < 6; i++) {
      const uint32_t h = (uint32_t)(i + 3) * 2654435761u;
      const float ph = fmodf(t * 1.6f + (float)((h >> 9) & 0xFFu) / 255.0f, 1.0f);
      const int rx = cx - 14 + i * 6 + (int)((h >> 17) % 3u);
      const int y = cy + 5 + (int)(ph * 16.0f);
      ui->drawLine(rx, y, rx - 2, y + 5, blend565(bg, C_RAIN, (uint8_t)(255 - ph * 120.0f)));
    }
  } else if (wxCodeSnow(code)) {
    const int dx = (int)(sinf(t * 1.0f) * 1.5f);
    drawCloudScaled(cx + dx, cy - 7, C_CLOUD, 0.95f);
    for (int i = 0; i < 6; i++) {
      const uint32_t h = (uint32_t)(i + 5) * 40503u + 7u;
      const float ph = fmodf(t * 0.8f + (float)((h >> 7) & 0xFFu) / 255.0f, 1.0f);
      const int sx = cx - 14 + i * 6 + (int)(sinf(t * 1.8f + (float)i) * 2.0f);
      const int sy = cy + 5 + (int)(ph * 16.0f);
      if (sy < cy + 22) ui->fillCircle(sx, sy, (i & 1) ? 1 : 2, C_TEXT);
    }
  } else if (wxCodeThunder(code)) {
    const bool flash = fmodf(t, 2.4f) < 0.16f;
    drawCloudScaled(cx, cy - 7, flash ? C_TEXT : C_CLOUD, 0.95f);
    const uint16_t bolt = flash ? C_TEXT : C_YELLOW;
    ui->fillTriangle(cx + 4, cy + 4, cx - 6, cy + 16, cx + 3, cy + 16, bolt);
    ui->fillTriangle(cx + 1, cy + 12, cx + 9, cy + 12, cx - 3, cy + 24, bolt);
    for (int i = 0; i < 3; i++) {
      const float ph = fmodf(t * 2.0f + (float)i * 0.33f, 1.0f);
      const int rx = cx - 13 + i * 11;
      ui->drawLine(rx, cy + 7 + (int)(ph * 8.0f), rx - 2, cy + 12 + (int)(ph * 8.0f), C_RAIN);
    }
  } else {
    drawCloudScaled(cx, cy, C_CLOUD, 0.95f);
  }
}

// 欧洲 AQI 等级（中文）
static const char* aqiGradeCn(int aqi, uint16_t& col) {
  if (aqi < 0) { col = C_DIM; return "--"; }
  if (aqi <= 20) { col = C_GREEN; return "优"; }
  if (aqi <= 40) { col = C_GREEN; return "良"; }
  if (aqi <= 60) { col = C_YELLOW; return "中等"; }
  if (aqi <= 80) { col = C_ORANGE; return "差"; }
  if (aqi <= 100) { col = C_RED; return "很差"; }
  col = C_RED; return "极差";
}

static void drawWeatherInvalid(uint32_t now) {
  drawBackdrop();
  drawCard(14, 8, 132, 114);
  const bool blink = ((now / 600UL) & 1U) != 0;
  const int drift = (int)(sinf((float)now * 0.004f) * 4.0f);
  drawCloudScaled(TFT_WIDTH / 2 + drift, 36, blink ? C_CLOUD : C_CLOUD_D, 1.0f);
  drawCn(TFT_WIDTH / 2, 68, "暂无天气数据", C_TEXT, C_CARD, lgfx::textdatum_t::middle_center);
  const char* l2 = "等待 WiFi 连接";
  uint16_t l2col = C_DIM;
  if (!wifiOn) { l2 = "WiFi 已关闭"; l2col = C_DIM; }
  else if (wifiSsid.length() == 0) { l2 = "未配置 WiFi"; l2col = C_ORANGE; }
  else if (wifiState == WS_CONNECTING) { l2 = "正在连接 WiFi..."; l2col = C_YELLOW; }
  else if (wifiState == WS_FAILED) { l2 = "WiFi 连接失败"; l2col = C_RED; }
  else if (wifiState == WS_CONNECTED && !wxOn) { l2 = "在线天气已关闭"; l2col = C_DIM; }
  else if (wifiState == WS_CONNECTED) { l2 = "正在获取天气..."; l2col = C_CYAN; }
  drawCn(TFT_WIDTH / 2, 88, l2, l2col, C_CARD, lgfx::textdatum_t::middle_center);
  drawCn(TFT_WIDTH / 2, 106, "请在配置工具设置 WiFi", C_HINT, C_CARD, lgfx::textdatum_t::middle_center);
}

// 样式 0：晴空卡片（保留原布局，增加动态天空图标与风线动画）
static void drawWeatherStyleCard(uint32_t now) {
  drawBackdrop();
  // v5.8.1：去掉空顶栏，城市 / 来源压到顶部数据行
  char cityb[28];
  fitUtf8(cityb, sizeof(cityb), weatherInfo.city[0] ? weatherInfo.city : "天气", 10, true);
  const uint16_t topBg = backdropColorAt(9);
  drawCn(6, 3, cityb, C_TEXT, topBg);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_DIM, topBg);
  ui->drawString(weatherInfo.source[0] == 'p' ? "PC SYNC" : "WIFI LIVE", 154, 5);

  // 主卡片：天空蓝圆角卡片 + 大号温度 + 动态天气图标 + AQI 胶囊
  const uint16_t heroBg = rgb565(22, 56, 108);
  const uint16_t heroHi = rgb565(34, 82, 148);
  ui->fillRoundRect(5, 17, 150, 63, 6, heroBg);
  ui->fillRoundRect(6, 18, 148, 2, 1, heroHi);
  ui->drawRoundRect(5, 17, 150, 63, 6, blend565(C_SKY, C_TEXT, 90));
  // 卡片内缓慢飘动的云影
  {
    const float t = (float)now * 0.001f;
    const int cx1 = 20 + (int)(fmodf(t * 5.0f + 15.0f, 170.0f));
    if (cx1 < 100) {
      ui->fillCircle(cx1, 25, 5, blend565(heroBg, C_CLOUD, 35));
      ui->fillCircle(cx1 + 7, 24, 6, blend565(heroBg, C_CLOUD, 35));
      ui->fillRoundRect(cx1 - 4, 25, 22, 5, 2, blend565(heroBg, C_CLOUD, 35));
    }
  }

  char big[8];
  snprintf(big, sizeof(big), "%d", (int)weatherInfo.temp);
  const int tlen = (int)strlen(big);
  if (tlen >= 3) {
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(C_TEXT, heroBg);
    ui->drawString(big, 11, 46);
    const int tw = ui->textWidth(big);
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(C_CYAN, heroBg);
    ui->drawString("C", 11 + tw + 3, 34);
  } else {
    ui->setFont(&lgfx::fonts::Font6);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(C_TEXT, heroBg);
    ui->drawString(big, 11, 45);
    const int tw = ui->textWidth(big);
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(C_CYAN, heroBg);
    ui->drawString("C", 11 + tw + 3, 32);
  }

  // 右侧动态天气图标（带深色圆形衬底）
  const uint16_t iconBg = rgb565(16, 38, 78);
  ui->fillCircle(124, 43, 21, iconBg);
  ui->drawCircle(124, 43, 21, blend565(C_SKY, C_TEXT, 100));
  drawWeatherIconAnim(124, 43, (int)weatherInfo.code, now, iconBg);

  // AQI 胶囊（右下）
  char aqibuf[24];
  if (weatherInfo.aqi >= 0) {
    uint16_t gcol = C_DIM;
    const char* grade = aqiGradeCn((int)weatherInfo.aqi, gcol);
    snprintf(aqibuf, sizeof(aqibuf), "AQI %d %s", (int)weatherInfo.aqi, grade);
    const int aw = (int)utf8Cols(aqibuf) * 6 + 12;
    const int ax = 153 - aw;
    const uint16_t abg = blend565(gcol, C_BG, 110);
    ui->fillRoundRect(ax, 62, aw, 14, 7, abg);
    ui->drawRoundRect(ax, 62, aw, 14, 7, gcol);
    drawCn(ax + aw / 2, 69, aqibuf, C_TEXT, abg, lgfx::textdatum_t::middle_center);
  } else {
    drawCn(153, 69, "空气 --", C_DIM, heroBg, lgfx::textdatum_t::middle_right);
  }

  // 描述胶囊 + 湿度胶囊
  char desc[40];
  fitUtf8(desc, sizeof(desc), weatherInfo.desc[0] ? weatherInfo.desc : "--", 11, true);
  drawCardGlow(5, 84, 86, 17, C_CYAN);
  drawCn(13, 87, desc, C_TEXT, C_CARD);

  char hum[24];
  if (weatherInfo.humidity >= 0) snprintf(hum, sizeof(hum), "湿 %d%%", (int)weatherInfo.humidity);
  else strlcpy(hum, "湿 --", sizeof(hum));
  drawCard(95, 84, 60, 17);
  drawCn(101, 87, hum, C_BLUE, C_CARD);

  // 今日温度范围 + 风速
  char line[56];
  char wind[16];
  if (weatherInfo.wind >= 0) snprintf(wind, sizeof(wind), "%dkm/h", (int)weatherInfo.wind);
  else strlcpy(wind, "--", sizeof(wind));
  snprintf(line, sizeof(line), "今日 %d~%dC  风 %s", (int)weatherInfo.tmin, (int)weatherInfo.tmax, wind);
  drawCard(5, 105, 150, 18, C_CARD, C_LINE, 5);
  drawCn(12, 108, line, C_DIM, C_CARD);
  // 卡片右侧动态风线
  for (int i = 0; i < 3; i++) {
    const int off = (int)(fmodf((float)now * 0.035f + (float)i * 9.0f, 18.0f));
    const int x0 = 148 - 18 + off;
    ui->fillRect(x0, 110 + i * 3, 5, 1, blend565(C_CARD, C_CYAN, (uint8_t)(90 + i * 45)));
  }
}

// 样式 1：动态天空（全屏天气场景：太阳 / 漂浮云 / 雨雪 / 雷暴 / 雾）
static void drawWeatherStyleSky(uint32_t now) {
  const int code = (int)weatherInfo.code;
  const bool th = wxCodeThunder(code);
  const float t = (float)now * 0.001f;
  const float thCyc = th ? fmodf(t, 3.0f) : 9.0f;
  const bool flash = th && thCyc < 0.14f;
  uint16_t top, bot;
  if (flash) { top = rgb565(70, 80, 130); bot = rgb565(120, 140, 190); }
  else if (th) { top = rgb565(8, 6, 24); bot = rgb565(42, 28, 72); }
  else if (wxCodeRain(code)) { top = rgb565(10, 18, 38); bot = rgb565(34, 58, 90); }
  else if (wxCodeSnow(code)) { top = rgb565(20, 32, 58); bot = rgb565(86, 112, 150); }
  else if (wxCodeFog(code)) { top = rgb565(28, 36, 54); bot = rgb565(84, 94, 112); }
  else if (wxCodeClear(code)) { top = rgb565(12, 48, 110); bot = rgb565(70, 150, 220); }
  else { top = rgb565(16, 40, 92); bot = rgb565(60, 110, 170); }
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(top, bot, (uint8_t)((y * 255) / 124)));
  }

  // 太阳 / 月亮
  if (!th && !wxCodeRain(code) && !wxCodeSnow(code)) {
    drawSunAnim(126, 34, now, top, 1.25f);
  }
  // 漂浮云层
  const int cloudCount = wxCodeClear(code) ? 2 : (code == 2 ? 3 : 5);
  const uint16_t cloudCol = (wxCodeRain(code) || th) ? rgb565(128, 146, 172) :
                            (wxCodeSnow(code) || wxCodeFog(code) ? rgb565(190, 202, 220) : rgb565(224, 236, 252));
  for (int i = 0; i < cloudCount; i++) {
    const float speed = 3.0f + (float)i * 1.4f;
    const float x = fmodf((float)(i * 53 + 18) + t * speed, 230.0f) - 35.0f;
    const float y = 22.0f + (float)(i % 3) * 13.0f + sinf(t * 0.7f + (float)i) * 2.0f;
    drawCloudScaled((int)x, (int)y, cloudCol, 0.72f + (float)(i % 2) * 0.18f);
  }

  // 雾带
  if (wxCodeFog(code)) {
    for (int i = 0; i < 4; i++) {
      const int off = (int)(sinf(t * 0.4f + (float)i * 1.3f) * 28.0f);
      ui->fillRoundRect(-20 + off + i * 15, 78 + i * 8, 140, 4, 2, blend565(bot, C_CLOUD, 110));
    }
  }
  // 雨
  if (wxCodeRain(code) || th) {
    for (int i = 0; i < 30; i++) {
      const uint32_t h = (uint32_t)(i + 1) * 2654435761u;
      const float sp = 0.9f + (float)((h >> 8) % 100u) * 0.012f;
      const float ph = fmodf(t * sp + (float)((h >> 16) % 200u) / 200.0f, 1.0f);
      const int x = (int)((h >> 4) % 190u) - 14 + (int)(ph * 12.0f);
      const int y = (int)(ph * 148.0f) - 12;
      const int len = 5 + (int)((h >> 12) % 4u);
      ui->drawLine(x, y, x - 3, y + len, blend565(bot, C_RAIN, 210));
    }
  }
  // 雪
  if (wxCodeSnow(code)) {
    for (int i = 0; i < 30; i++) {
      const uint32_t h = (uint32_t)(i + 4) * 40503u + 17u;
      const float sp = 0.16f + (float)((h >> 8) % 60u) * 0.004f;
      const float ph = fmodf(t * sp + (float)((h >> 16) % 200u) / 200.0f, 1.0f);
      const int x = (int)((h >> 4) % 180u) + (int)(sinf(t * 1.4f + (float)i) * 9.0f);
      const int y = (int)(ph * 148.0f) - 8;
      ui->fillCircle(x, y, ((i % 3) == 0) ? 2 : 1, C_TEXT);
    }
  }
  // 闪电
  if (flash) {
    const int bx = 116, by = 30;
    const int pts[][2] = {{bx, by}, {bx - 10, by + 22}, {bx - 1, by + 22}, {bx - 13, by + 48},
                          {bx - 3, by + 48}, {bx - 18, by + 76}};
    for (int i = 0; i < 5; i++) {
      ui->drawLine(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], C_TEXT);
      ui->drawLine(pts[i][0] + 1, pts[i][1], pts[i + 1][0] + 1, pts[i + 1][1], C_YELLOW);
    }
  }

  // 顶部城市胶囊 + 右上 AQI 胶囊
  char cityb[28];
  fitUtf8(cityb, sizeof(cityb), weatherInfo.city[0] ? weatherInfo.city : "天气", 9, true);
  const int cw = (int)utf8Cols(cityb) * 6 + 14;
  ui->fillRoundRect(5, 5, cw, 15, 7, rgb565(8, 14, 30));
  ui->drawRoundRect(5, 5, cw, 15, 7, blend565(C_SKY, C_LINE, 130));
  drawCn(12, 7, cityb, C_TEXT, rgb565(8, 14, 30));
  if (weatherInfo.aqi >= 0) {
    uint16_t gcol = C_DIM;
    const char* grade = aqiGradeCn((int)weatherInfo.aqi, gcol);
    char ab[24];
    snprintf(ab, sizeof(ab), "AQI %d %s", (int)weatherInfo.aqi, grade);
    const int aw = (int)utf8Cols(ab) * 6 + 14;
    const int ax = 155 - aw;
    const uint16_t abg = blend565(gcol, rgb565(8, 14, 30), 120);
    ui->fillRoundRect(ax, 5, aw, 15, 7, abg);
    ui->drawRoundRect(ax, 5, aw, 15, 7, gcol);
    drawCn(ax + 7, 7, ab, C_TEXT, abg);
  }

  // 大号温度
  char big[8];
  snprintf(big, sizeof(big), "%d", (int)weatherInfo.temp);
  const uint16_t skyAtTemp = blend565(top, bot, (uint8_t)((66 * 255) / 124));
  ui->setFont(&lgfx::fonts::Font6);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_left);
  ui->setTextColor(C_TEXT, skyAtTemp);
  ui->drawString(big, 12, 66);
  const int tw = ui->textWidth(big);
  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_YELLOW, skyAtTemp);
  ui->drawString("C", 12 + tw + 3, 48);

  // 底部信息卡（深色半透明感卡片，保证可读性）
  const uint16_t cardBg = rgb565(8, 14, 30);
  drawCard(4, 90, 152, 35, cardBg, blend565(C_SKY, C_LINE, 150), 6);
  char desc[40];
  fitUtf8(desc, sizeof(desc), weatherInfo.desc[0] ? weatherInfo.desc : "--", 7, true);
  drawCn(10, 92, desc, C_TEXT, cardBg);
  char range[24];
  snprintf(range, sizeof(range), "今日 %d~%dC", (int)weatherInfo.tmin, (int)weatherInfo.tmax);
  drawCn(152, 92, range, C_CYAN, cardBg, lgfx::textdatum_t::top_right);
  char met[48];
  char hum[12], wind[16];
  if (weatherInfo.humidity >= 0) snprintf(hum, sizeof(hum), "%d%%", (int)weatherInfo.humidity);
  else strlcpy(hum, "--", sizeof(hum));
  if (weatherInfo.wind >= 0) snprintf(wind, sizeof(wind), "%dkm/h", (int)weatherInfo.wind);
  else strlcpy(wind, "--", sizeof(wind));
  snprintf(met, sizeof(met), "湿 %s   风 %s", hum, wind);
  drawCn(10, 106, met, C_DIM, cardBg);
  // 底部小进度/呼吸点：表示数据实时
  const uint8_t pulse = (uint8_t)((now / 45U) & 0x3FU);
  ui->fillCircle(147, 111, 2, blend565(cardBg, C_GREEN, (uint8_t)(120 + pulse)));
}

// 样式 2：气象仪表（温度弧形仪表 + 湿度水波 + 风车 + AQI / 温度范围卡片）
static void drawWeatherStyleGauge(uint32_t now) {
  drawBackdrop();
  const uint16_t topBg = backdropColorAt(9);
  char cityb[28];
  fitUtf8(cityb, sizeof(cityb), weatherInfo.city[0] ? weatherInfo.city : "天气", 10, true);
  drawCn(6, 3, cityb, C_TEXT, topBg);
  char desch[32];
  fitUtf8(desch, sizeof(desch), weatherInfo.desc[0] ? weatherInfo.desc : "--", 9, true);
  drawCn(154, 3, desch, C_SKY, topBg, lgfx::textdatum_t::top_right);
  const uint16_t cardBg = C_CARD;
  const uint16_t accent = C_CYAN;

  // 左侧温度仪表（铺满左上 17..92）
  drawCard(4, 17, 76, 75, cardBg, blend565(accent, C_LINE, 150), 7);
  const int cx = 42, cy = 51, rOut = 31, rIn = 27;
  const float a0 = 2.35619f, a1 = 7.06858f;
  drawThickArc(cx, cy, rOut, rIn, a0, a1, rgb565(22, 36, 66));
  int tv = clampInt((int)weatherInfo.temp, -15, 45);
  const float p = (float)(tv + 15) / 60.0f;
  const float wob = sinf((float)now * 0.0022f) * 0.012f;
  const float ang = a0 + p * (a1 - a0) + wob;
  uint16_t gcol;
  if (p < 0.33f) gcol = blend565(C_BLUE, C_GREEN, (uint8_t)(p / 0.33f * 255.0f));
  else if (p < 0.66f) gcol = blend565(C_GREEN, C_YELLOW, (uint8_t)((p - 0.33f) / 0.33f * 255.0f));
  else gcol = blend565(C_YELLOW, C_RED, (uint8_t)((p - 0.66f) / 0.34f * 255.0f));
  drawThickArc(cx, cy, rOut, rIn, a0, ang, gcol);
  for (int i = 0; i <= 6; i++) {
    const float ta = a0 + ((float)i / 6.0f) * (a1 - a0);
    ui->drawLine(cx + (int)(cosf(ta) * (float)(rOut + 1)), cy + (int)(sinf(ta) * (float)(rOut + 1)),
                 cx + (int)(cosf(ta) * (float)(rOut + 3)), cy + (int)(sinf(ta) * (float)(rOut + 3)),
                 rgb565(80, 110, 160));
  }
  const int nx = cx + (int)(cosf(ang) * (float)(rIn - 5));
  const int ny = cy + (int)(sinf(ang) * (float)(rIn - 5));
  ui->drawLine(cx, cy, nx, ny, C_TEXT);
  ui->drawLine(cx + 1, cy, nx + 1, ny, blend565(gcol, C_TEXT, 120));
  const int gx = cx + (int)(cosf(ang) * (float)((rOut + rIn) / 2));
  const int gy = cy + (int)(sinf(ang) * (float)((rOut + rIn) / 2));
  ui->fillCircle(gx, gy, 3, C_TEXT);
  ui->fillCircle(gx, gy, 2, gcol);
  ui->fillCircle(cx, cy, 4, C_CARD_HI);
  ui->fillCircle(cx, cy, 2, C_TEXT);
  char big[8];
  snprintf(big, sizeof(big), "%d", (int)weatherInfo.temp);
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_TEXT, cardBg);
  ui->drawString(big, cx, cy - 2);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(accent, cardBg);
  ui->drawString("TEMP C", cx, 80);

  // 右上：湿度卡（水波水箱）
  drawCard(84, 17, 72, 35, cardBg, blend565(C_BLUE, C_LINE, 160), 6);
  drawCn(88, 20, "湿度", C_HINT, cardBg);
  char vb[16];
  if (weatherInfo.humidity >= 0) snprintf(vb, sizeof(vb), "%d%%", (int)weatherInfo.humidity);
  else strlcpy(vb, "--", sizeof(vb));
  drawCn(88, 35, vb, C_BLUE, cardBg);
  const int tx = 128, ty = 20, tw = 23, th = 28;
  ui->fillRoundRect(tx, ty, tw, th, 4, rgb565(10, 22, 44));
  ui->drawRoundRect(tx, ty, tw, th, 4, blend565(C_BLUE, C_LINE, 120));
  const int hum = (weatherInfo.humidity < 0) ? 0 : clampInt((int)weatherInfo.humidity, 0, 100);
  const int waterH = (hum * (th - 2)) / 100;
  for (int x = 0; x < tw - 2; x++) {
    const int wave = (int)(sinf((float)x * 0.42f + (float)now * 0.0045f) * 1.6f + 0.5f);
    const int yTop = ty + th - 1 - waterH + wave;
    if (yTop < ty + th - 1) {
      const int yy = (yTop < ty + 1) ? ty + 1 : yTop;
      ui->fillRect(tx + 1 + x, yy, 1, ty + th - 1 - yy, blend565(C_BLUE, C_CYAN, 60));
    }
  }

  // 右中：风速卡（旋转风车）
  drawCard(84, 55, 72, 37, cardBg, blend565(C_GREEN, C_LINE, 160), 6);
  drawCn(88, 58, "风速", C_HINT, cardBg);
  char wb[20];
  if (weatherInfo.wind >= 0) snprintf(wb, sizeof(wb), "%dkm/h", (int)weatherInfo.wind);
  else strlcpy(wb, "--", sizeof(wb));
  drawCn(88, 74, wb, C_GREEN, cardBg);
  const int rcx = 138, rcy = 73, rr = 10;
  ui->drawCircle(rcx, rcy, rr, rgb565(30, 52, 76));
  ui->fillCircle(rcx, rcy, 2, C_TEXT);
  const float wsp = 1.2f + (weatherInfo.wind > 0 ? (float)weatherInfo.wind * 0.025f : 0.3f);
  for (int i = 0; i < 3; i++) {
    const float a = (float)now * 0.001f * wsp + (float)i * 2.094395f;
    ui->drawLine(rcx, rcy, rcx + (int)(cosf(a) * (float)rr), rcy + (int)(sinf(a) * (float)rr), accent);
    ui->drawLine(rcx, rcy, rcx + (int)(cosf(a + 0.35f) * (float)(rr - 2)), rcy + (int)(sinf(a + 0.35f) * (float)(rr - 2)),
                 blend565(cardBg, accent, 120));
  }

  // 底部左：AQI 卡
  drawCard(4, 95, 74, 30, cardBg, blend565(C_GREEN, C_LINE, 170), 6);
  char ab[28];
  uint16_t acol = C_DIM;
  if (weatherInfo.aqi >= 0) {
    const char* grade = aqiGradeCn((int)weatherInfo.aqi, acol);
    snprintf(ab, sizeof(ab), "AQI %d %s", (int)weatherInfo.aqi, grade);
  } else {
    strlcpy(ab, "AQI --", sizeof(ab));
  }
  drawCn(9, 97, ab, acol, cardBg);
  drawBar(9, 110, 64, 5, clampInt((int)weatherInfo.aqi, 0, 150) * 100 / 150, acol, rgb565(20, 32, 58));
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_HINT, cardBg);
  char pm[20];
  if (weatherInfo.pm25 >= 0) snprintf(pm, sizeof(pm), "PM2.5 %d", (int)weatherInfo.pm25);
  else strlcpy(pm, "PM2.5 --", sizeof(pm));
  ui->drawString(pm, 9, 116);

  // 底部右：今日温度范围卡
  drawCard(82, 95, 74, 30, cardBg, blend565(C_YELLOW, C_LINE, 170), 6);
  char rb[24];
  snprintf(rb, sizeof(rb), "%d~%dC", (int)weatherInfo.tmin, (int)weatherInfo.tmax);
  drawCn(87, 97, "今日", C_HINT, cardBg);
  drawCn(151, 97, rb, C_YELLOW, cardBg, lgfx::textdatum_t::top_right);
  int lo = (int)weatherInfo.tmin, hi = (int)weatherInfo.tmax;
  if (hi < lo) { int tmp = lo; lo = hi; hi = tmp; }
  const float span = (float)(hi - lo);
  float mp = (span > 0.01f) ? ((float)weatherInfo.temp - (float)lo) / span : 0.5f;
  if (mp < 0.0f) mp = 0.0f;
  if (mp > 1.0f) mp = 1.0f;
  const int bx = 88, bw = 62, by = 113;
  ui->fillRoundRect(bx, by, bw, 5, 2, rgb565(24, 38, 68));
  const uint16_t mc = blend565(C_CYAN, C_ORANGE, (uint8_t)(mp * 255.0f));
  const int mx = bx + 2 + (int)(mp * (float)(bw - 5));
  const int mpulse = ((now / 260UL) & 1U) ? 1 : 0;
  ui->fillCircle(mx, by + 2, 3 + mpulse, mc);
  ui->fillCircle(mx, by + 2, 1, C_TEXT);
}

// 样式 3：雷达回波（旋转扫描雷达 + 目标光点 + 右侧实况面板）
static void drawWeatherStyleRadar(uint32_t now) {
  const uint16_t bg = rgb565(2, 10, 16);
  ui->fillScreen(bg);
  const float t = (float)now * 0.001f;
  const int cx = 47, cy = 64, rad = 45;
  const uint16_t grid = rgb565(16, 66, 66);
  const uint16_t gridHi = rgb565(32, 120, 104);
  ui->fillCircle(cx, cy, rad, rgb565(4, 20, 26));
  ui->drawCircle(cx, cy, rad, gridHi);
  ui->drawCircle(cx, cy, rad * 2 / 3, grid);
  ui->drawCircle(cx, cy, rad / 3, grid);
  ui->drawFastHLine(cx - rad, cy, rad * 2, grid);
  ui->drawFastVLine(cx, cy - rad, rad * 2, grid);
  for (int i = 0; i < 12; i++) {
    const float a = (float)i * 0.523599f;
    ui->drawLine(cx + (int)(cosf(a) * (float)(rad - 3)), cy + (int)(sinf(a) * (float)(rad - 3)),
                 cx + (int)(cosf(a) * (float)rad), cy + (int)(sinf(a) * (float)rad), gridHi);
  }
  const float sp = fmodf(t * 0.35f, 1.0f);
  const int spr = (int)(sp * (float)rad);
  if (spr > 2) ui->drawCircle(cx, cy, spr, blend565(bg, rgb565(64, 230, 190), (uint8_t)(130 - sp * 110.0f)));
  const float sa = t * 1.55f;
  for (int k = 9; k >= 0; k--) {
    const float a = sa - (float)k * 0.075f;
    const int ex = cx + (int)(cosf(a) * (float)rad);
    const int ey = cy + (int)(sinf(a) * (float)rad);
    ui->drawLine(cx, cy, ex, ey, blend565(bg, rgb565(72, 255, 200), (uint8_t)(150 - k * 15)));
  }
  ui->drawLine(cx, cy, cx + (int)(cosf(sa) * (float)rad), cy + (int)(sinf(sa) * (float)rad), C_TEXT);
  for (int i = 0; i < 6; i++) {
    const float ba = (float)((i * 97 + 20) % 360) * 0.0174533f + t * ((i & 1) ? 0.05f : -0.04f);
    const int br = 12 + (i * 13) % 26;
    const int bx = cx + (int)(cosf(ba) * (float)br * 1.08f);
    const int by = cy + (int)(sinf(ba) * (float)br * 0.9f);
    const uint16_t bc = (i % 3 == 0) ? rgb565(255, 96, 110) : (i % 3 == 1 ? C_YELLOW : rgb565(92, 255, 170));
    const float pu = fmodf(t * (0.45f + (float)i * 0.07f) + (float)i * 0.27f, 1.0f);
    ui->fillCircle(bx, by, 2, bc);
    if (pu < 0.72f) {
      const int pr = 3 + (int)(pu * 9.0f);
      ui->drawCircle(bx, by, pr, blend565(bg, bc, (uint8_t)(200 - pu * 170.0f)));
    }
  }
  ui->fillCircle(cx, cy, 2, C_TEXT);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(rgb565(76, 150, 140), bg);
  ui->drawString("RADAR 2.5km", 6, 115);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(rgb565(58, 118, 110), bg);
  ui->drawString("SWEEP", 90, 115);

  // 右侧实况面板（铺满 4..125）
  const int px = 97, py = 4, pw = 59, ph = 121;
  drawCard(px, py, pw, ph, rgb565(9, 18, 28), blend565(rgb565(80, 240, 170), C_LINE, 130), 7);
  char cityb[28];
  fitUtf8(cityb, sizeof(cityb), weatherInfo.city[0] ? weatherInfo.city : "天气", 7, true);
  drawCn(px + 5, py + 2, cityb, C_TEXT, rgb565(9, 18, 28));
  char big[8];
  snprintf(big, sizeof(big), "%d", (int)weatherInfo.temp);
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_TEXT, rgb565(9, 18, 28));
  ui->drawString(big, px + 4, py + 15);
  const int tw = ui->textWidth(big);
  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextColor(rgb565(80, 240, 170), rgb565(9, 18, 28));
  ui->drawString("C", px + 7 + tw, py + 16);
  char desc[32];
  fitUtf8(desc, sizeof(desc), weatherInfo.desc[0] ? weatherInfo.desc : "--", 7, true);
  drawCn(px + 5, py + 43, desc, C_SKY, rgb565(9, 18, 28));
  ui->fillRect(px + 5, py + 58, pw - 10, 1, rgb565(24, 46, 54));
  char vb[24];
  if (weatherInfo.humidity >= 0) snprintf(vb, sizeof(vb), "湿 %d%%", (int)weatherInfo.humidity);
  else strlcpy(vb, "湿 --", sizeof(vb));
  drawCn(px + 5, py + 61, vb, C_BLUE, rgb565(9, 18, 28));
  if (weatherInfo.wind >= 0) snprintf(vb, sizeof(vb), "风 %dkm/h", (int)weatherInfo.wind);
  else strlcpy(vb, "风 --", sizeof(vb));
  drawCn(px + 5, py + 74, vb, C_GREEN, rgb565(9, 18, 28));
  uint16_t gcol = C_DIM;
  if (weatherInfo.aqi >= 0) {
    const char* grade = aqiGradeCn((int)weatherInfo.aqi, gcol);
    (void)grade;
    snprintf(vb, sizeof(vb), "AQI %d", (int)weatherInfo.aqi);
  } else {
    strlcpy(vb, "AQI --", sizeof(vb));
  }
  drawCn(px + 5, py + 87, vb, gcol, rgb565(9, 18, 28));
  snprintf(vb, sizeof(vb), "%d~%dC", (int)weatherInfo.tmin, (int)weatherInfo.tmax);
  drawCn(px + 5, py + 100, vb, C_YELLOW, rgb565(9, 18, 28));
}

void drawWeatherPage(uint32_t now) {
  if (!weatherInfo.valid) {
    drawWeatherInvalid(now);
    return;
  }
  switch (weatherStyle) {
    case 1: drawWeatherStyleSky(now); break;
    case 2: drawWeatherStyleGauge(now); break;
    case 3: drawWeatherStyleRadar(now); break;
    default: drawWeatherStyleCard(now); break;
  }
}

// ---------- 第 4 页：动态屏保（v5.7 纯全屏展示，无标题 / 无页码；15 个内置动画预设） ----------
// 所有内置动画均由程序按 millis() 实时计算并逐帧重绘（30fps），不是预录视频或固定循环帧。
const char* animPresetNameCn(int p) {
  switch (p) {
    case 1: return "C++ 编译 02";
    case 2: return "霓虹示波 03";
    case 3: return "黑洞视界 04";
    case 4: return "霓虹弹球 05";
    case 5: return "智能之眼 06";
    case 6: return "JS 编译 07";
    case 7: return "PHP 编译 08";
    case 8: return "Java 编译 09";
    case 9: return "Python 编译 10";
    case 10: return "极光流带 11";
    case 11: return "星际穿梭 12";
    case 12: return "赛博隧道 13";
    case 13: return "霓虹立方 14";
    case 14: return "心跳脉冲 15";
    default: return "代码雨 01";
  }
}

const char* animPresetShortCn(int p) {
  switch (p) {
    case 1: return "C++编译";
    case 2: return "霓虹示波";
    case 3: return "黑洞视界";
    case 4: return "霓虹弹球";
    case 5: return "智能之眼";
    case 6: return "JS编译";
    case 7: return "PHP编译";
    case 8: return "Java编译";
    case 9: return "Py编译";
    case 10: return "极光流带";
    case 11: return "星际穿梭";
    case 12: return "赛博隧道";
    case 13: return "霓虹立方";
    case 14: return "心跳脉冲";
    default: return "代码雨";
  }
}

static uint16_t animPresetAccent(int p) {
  switch (p) {
    case 1: return C_CYAN;
    case 2: return C_PURPLE;
    case 3: return C_ORANGE;
    case 4: return rgb565(255, 96, 170);
    case 5: return C_CYAN;
    case 6: return rgb565(255, 220, 80);
    case 7: return rgb565(190, 140, 255);
    case 8: return C_ORANGE;
    case 9: return C_SKY;
    case 10: return rgb565(72, 255, 156);
    case 11: return rgb565(120, 200, 255);
    case 12: return rgb565(200, 100, 255);
    case 13: return C_CYAN;
    case 14: return rgb565(80, 240, 150);
    default: return C_GREEN;
  }
}

// 01 代码雨：全屏 20 列 0/1 字符按各自速度 + 拖尾滚动（无标题 / 无页码）
static void drawAnimRain(uint32_t now) {
  const uint16_t bg = rgb565(2, 7, 8);
  ui->fillScreen(bg);
  const int rows = 16;      // 128 / 8
  const int topY = 0;
  const float t = (float)now * 0.001f;
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  for (int c = 0; c < 20; c++) {
    const uint32_t h1 = ((uint32_t)c * 2654435761u) >> 20;
    const uint32_t h2 = (uint32_t)c * 40503u + 17u;
    const float speed = 9.0f + (float)(h1 % 15U);
    const int trail = 5 + (int)((h1 >> 4) % 8U);
    const int period = rows + trail + 2;
    float pos = fmodf(t * speed + (float)(h2 % (uint32_t)period), (float)period);
    if (pos < 0.0f) pos += (float)period;
    const int headRow = (int)pos - 1;
    const int x = c * 8 + 1;
    for (int d = 0; d < trail; d++) {
      const int r = headRow - d;
      if (r < 0 || r >= rows) continue;
      uint16_t col;
      if (d == 0) col = rgb565(228, 255, 236);
      else if (d == 1) col = rgb565(136, 255, 184);
      else {
        const int fade = 255 - (d * 200) / trail;
        const int g = 70 + (fade * 150) / 255;
        col = rgb565(16, g, 62 + (fade * 26) / 255);
      }
      const bool one = (((c * 7 + r * 13 + (int)(t * 2.5f + (float)c * 0.7f)) & 1) != 0);
      const int y = topY + r * 8;
      if (y + 8 <= TFT_HEIGHT) {
        ui->setTextColor(col, bg);
        ui->drawChar(one ? '1' : '0', x, y);
      }
    }
  }
}

// 02 / 07 / 08 / 09 / 10 代码编译：终端风格的真实构建日志流
// 每个语言都有独立的命令、文件列表、阶段输出和完成汇总；每轮构建会轮换目标 / 工具链 / 文件顺序，
// 最新一行逐字打出，进度条按当前步骤推进，一轮结束后自动开始下一轮（不循环同一小段内容）。
static const uint8_t BUILD_LANG_CPP = 0;
static const uint8_t BUILD_LANG_JS  = 1;
static const uint8_t BUILD_LANG_PHP = 2;
static const uint8_t BUILD_LANG_JAVA = 3;
static const uint8_t BUILD_LANG_PY  = 4;
static const uint8_t BUILD_STEPS = 38;
static const uint8_t BUILD_LOG_LINES = 10;

static const char* const BUILD_FILES_CPP[18] = {
  "main.cpp", "ui.cpp", "gfx.cpp", "hid.cpp", "keys.cpp", "wifi.cpp",
  "http.cpp", "json.cpp", "anim.cpp", "audio.cpp", "cfg.cpp", "game.cpp",
  "music.cpp", "clock.cpp", "net.cpp", "store.cpp", "proto.cpp", "irq.cpp"
};
static const char* const BUILD_FILES_JS[18] = {
  "main.ts", "app.tsx", "api.ts", "store.ts", "router.ts", "auth.ts",
  "utils.ts", "theme.ts", "chart.ts", "modal.ts", "toast.ts", "i18n.ts",
  "http.ts", "ws.ts", "cache.ts", "icons.ts", "layout.ts", "forms.ts"
};
static const char* const BUILD_FILES_PHP[18] = {
  "Kernel.php", "Router.php", "Request.php", "Response.php", "Controller.php", "Model.php",
  "View.php", "Cache.php", "Auth.php", "Mailer.php", "Queue.php", "Logger.php",
  "Config.php", "Database.php", "Session.php", "Helper.php", "Event.php", "Cli.php"
};
static const char* const BUILD_FILES_JAVA[18] = {
  "App.java", "Main.java", "Router.java", "Service.java", "Repo.java", "Model.java",
  "Cache.java", "Auth.java", "Task.java", "Queue.java", "Client.java", "Codec.java",
  "Config.java", "Logger.java", "Util.java", "Event.java", "View.java", "Api.java"
};
static const char* const BUILD_FILES_PY[18] = {
  "main.py", "app.py", "api.py", "core.py", "model.py", "view.py",
  "auth.py", "db.py", "cache.py", "queue.py", "tasks.py", "utils.py",
  "config.py", "router.py", "forms.py", "cli.py", "log.py", "i18n.py"
};

static uint16_t buildAccent(uint8_t lang) {
  switch (lang) {
    case BUILD_LANG_JS:   return rgb565(255, 220, 80);
    case BUILD_LANG_PHP:  return rgb565(190, 140, 255);
    case BUILD_LANG_JAVA: return C_ORANGE;
    case BUILD_LANG_PY:   return C_SKY;
    default:              return C_CYAN;
  }
}

static const char* buildBadge(uint8_t lang) {
  switch (lang) {
    case BUILD_LANG_JS:   return "JS";
    case BUILD_LANG_PHP:  return "PHP";
    case BUILD_LANG_JAVA: return "JAVA";
    case BUILD_LANG_PY:   return "PY";
    default:              return "C++";
  }
}

static uint16_t buildStepMs(uint8_t lang) {
  switch (lang) {
    case BUILD_LANG_JS:   return 480;
    case BUILD_LANG_PHP:  return 520;
    case BUILD_LANG_JAVA: return 600;
    case BUILD_LANG_PY:   return 450;
    default:              return 620;
  }
}

static const char* buildStatusVerb(uint8_t lang) {
  switch (lang) {
    case BUILD_LANG_JS:   return "bundling";
    case BUILD_LANG_PHP:  return "linting";
    case BUILD_LANG_JAVA: return "javac";
    case BUILD_LANG_PY:   return "bytecode";
    default:              return "compiling";
  }
}

static void buildTitle(uint8_t lang, uint32_t cycle, char* out, size_t n) {
  switch (lang) {
    case BUILD_LANG_CPP: {
      static const char* T[3] = {"idf.py Release", "idf.py Debug", "idf.py Size"};
      snprintf(out, n, "%s", T[cycle % 3u]);
      break;
    }
    case BUILD_LANG_JS: {
      static const char* T[3] = {"vite build", "tsc typecheck", "esbuild bundle"};
      snprintf(out, n, "%s", T[cycle % 3u]);
      break;
    }
    case BUILD_LANG_PHP:  snprintf(out, n, "php build"); break;
    case BUILD_LANG_JAVA: snprintf(out, n, "%s", (cycle & 1u) ? "gradle build" : "maven build"); break;
    case BUILD_LANG_PY:   snprintf(out, n, "%s", (cycle & 1u) ? "wheel build" : "python build"); break;
    default:              snprintf(out, n, "build"); break;
  }
}

static const char* buildFileAt(uint8_t lang, uint32_t idx) {
  idx %= 18u;
  switch (lang) {
    case BUILD_LANG_JS:   return BUILD_FILES_JS[idx];
    case BUILD_LANG_PHP:  return BUILD_FILES_PHP[idx];
    case BUILD_LANG_JAVA: return BUILD_FILES_JAVA[idx];
    case BUILD_LANG_PY:   return BUILD_FILES_PY[idx];
    default:              return BUILD_FILES_CPP[idx];
  }
}

static void buildLogLine(uint8_t lang, uint32_t cycle, uint8_t step, char* out, size_t n, uint8_t& kind) {
  const uint32_t seed = cycle * 2654435761u + (uint32_t)lang * 40503u + 0x9E3779B9u;
  const uint32_t off = (seed >> 8) % 18u;
  const uint32_t pct = ((uint32_t)(step + 1u) * 100u) / (uint32_t)BUILD_STEPS;
  const uint32_t warnStep = 8u + (seed % 12u);   // 落在 3..27 的文件编译阶段内
  const char* f = buildFileAt(lang, off + (step >= 3u ? (uint32_t)(step - 3u) : 0u));

  if (lang == BUILD_LANG_CPP) {
    if (step == 0) { kind = 1; snprintf(out, n, "$ idf.py build"); }
    else if (step == 1) { kind = 3; snprintf(out, n, "-- Configuring done"); }
    else if (step == 2) { kind = 3; snprintf(out, n, "-- Generating done"); }
    else if (step <= 27) {
      if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu warn: unused", f, (unsigned long)(101u + seed % 90u)); }
      else { kind = 0; snprintf(out, n, "[%3lu%%] Building %s", (unsigned long)pct, f); }
    } else {
      switch (step) {
        case 28: kind = 3; snprintf(out, n, "Linking app.elf"); break;
        case 29: kind = 3; snprintf(out, n, "Generating app.bin"); break;
        case 30: kind = 3; snprintf(out, n, "Checking size..."); break;
        case 31: kind = 2; snprintf(out, n, "app.bin %luB (%lu%%)", (unsigned long)(1400000u + (seed % 50000u)), (unsigned long)(44u + seed % 3u)); break;
        case 32: kind = 2; snprintf(out, n, "[OK] Built target app"); break;
        case 33: kind = 3; snprintf(out, n, "-- Build files written"); break;
        case 34: kind = 2; snprintf(out, n, "[OK] Flash 45%%  RAM 29%%"); break;
        case 35: kind = 5; snprintf(out, n, "Linking complete"); break;
        case 36: kind = 2; snprintf(out, n, "Build finished in %lu.%02lus", (unsigned long)(7u + (seed % 4u)), (unsigned long)(seed % 100u)); break;
        default: kind = 2; snprintf(out, n, "[OK] 0 errors, 1 warning"); break;
      }
    }
  } else if (lang == BUILD_LANG_JS) {
    const uint32_t variant = cycle % 3u;
    const uint32_t mods = 36u + (seed % 21u);
    if (variant == 0u) {
      if (step == 0) { kind = 1; snprintf(out, n, "$ npm run build"); }
      else if (step == 1) { kind = 3; snprintf(out, n, "> app@2.4.0 build"); }
      else if (step == 2) { kind = 3; snprintf(out, n, "> vite build --mode prod"); }
      else if (step <= 27) {
        if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu unused import", f, (unsigned long)(12u + seed % 180u)); }
        else { kind = 0; snprintf(out, n, "[%3lu%%] transform %s", (unsigned long)pct, f); }
      } else {
        switch (step) {
          case 28: kind = 2; snprintf(out, n, "[OK] %lu modules bundled", (unsigned long)mods); break;
          case 29: kind = 3; snprintf(out, n, "dist/index-%04lx.js %lukB", (unsigned long)(seed & 0xFFFFu), (unsigned long)(118u + seed % 70u)); break;
          case 30: kind = 3; snprintf(out, n, "dist/style-%04lx.css %lukB", (unsigned long)((seed >> 4) & 0xFFFFu), (unsigned long)(14u + seed % 12u)); break;
          case 31: kind = 3; snprintf(out, n, "gzip %lu.%lukB / %lu.%lukB", (unsigned long)(38u + seed % 14u), (unsigned long)(seed % 10u), (unsigned long)(3u + seed % 4u), (unsigned long)(seed % 10u)); break;
          case 32: kind = 2; snprintf(out, n, "[OK] sourcemaps emitted"); break;
          case 33: kind = 5; snprintf(out, n, "vite v5.4 build done"); break;
          case 34: kind = 2; snprintf(out, n, "built in %lu.%02lus", (unsigned long)(2u + seed % 4u), (unsigned long)(seed % 100u)); break;
          case 35: kind = 2; snprintf(out, n, "[OK] 0 errors, 0 warnings"); break;
          case 36: kind = 3; snprintf(out, n, "dist %lukB gzip %lukB", (unsigned long)(160u + seed % 40u), (unsigned long)(46u + seed % 10u)); break;
          default: kind = 5; snprintf(out, n, "[DONE] build succeeded"); break;
        }
      }
    } else if (variant == 1u) {
      if (step == 0) { kind = 1; snprintf(out, n, "$ npm run typecheck"); }
      else if (step == 1) { kind = 3; snprintf(out, n, "> tsc --noEmit"); }
      else if (step == 2) { kind = 3; snprintf(out, n, "tsconfig.json strict=true"); }
      else if (step <= 27) {
        if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu implicit any", f, (unsigned long)(21u + seed % 140u)); }
        else { kind = 0; snprintf(out, n, "[%3lu%%] check %s", (unsigned long)pct, f); }
      } else {
        switch (step) {
          case 28: kind = 2; snprintf(out, n, "[OK] 0 type errors"); break;
          case 29: kind = 2; snprintf(out, n, "[OK] 18 files checked"); break;
          case 30: kind = 3; snprintf(out, n, "strict:true target:es2020"); break;
          case 31: kind = 3; snprintf(out, n, "noUnusedLocals enabled"); break;
          case 32: kind = 2; snprintf(out, n, "[OK] declaration emit ok"); break;
          case 33: kind = 5; snprintf(out, n, "tsc v5.4 typecheck done"); break;
          case 34: kind = 2; snprintf(out, n, "checked in %lu.%02lus", (unsigned long)(1u + seed % 3u), (unsigned long)(seed % 100u)); break;
          case 35: kind = 2; snprintf(out, n, "[OK] 0 errors, 0 warnings"); break;
          case 36: kind = 3; snprintf(out, n, "tsconfig strict mode"); break;
          default: kind = 5; snprintf(out, n, "[DONE] typecheck passed"); break;
        }
      }
    } else {
      if (step == 0) { kind = 1; snprintf(out, n, "$ npm run build:esb"); }
      else if (step == 1) { kind = 3; snprintf(out, n, "> esbuild src/main.ts"); }
      else if (step == 2) { kind = 3; snprintf(out, n, "es2020 browser minify"); }
      else if (step <= 27) {
        if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu unused import", f, (unsigned long)(17u + seed % 160u)); }
        else { kind = 0; snprintf(out, n, "[%3lu%%] bundle %s", (unsigned long)pct, f); }
      } else {
        switch (step) {
          case 28: kind = 2; snprintf(out, n, "[OK] %lu modules bundled", (unsigned long)mods); break;
          case 29: kind = 3; snprintf(out, n, "dist/bundle.min.js %lukB", (unsigned long)(88u + seed % 40u)); break;
          case 30: kind = 3; snprintf(out, n, "gzip %lu.%lukB", (unsigned long)(27u + seed % 12u), (unsigned long)(seed % 10u)); break;
          case 31: kind = 2; snprintf(out, n, "[OK] tree shaking done"); break;
          case 32: kind = 2; snprintf(out, n, "[OK] sourcemap inline"); break;
          case 33: kind = 5; snprintf(out, n, "esbuild v0.21 done"); break;
          case 34: kind = 2; snprintf(out, n, "built in %lu.%02lus", (unsigned long)(0u + seed % 2u), (unsigned long)(18u + seed % 80u)); break;
          case 35: kind = 2; snprintf(out, n, "[OK] 0 errors, 0 warnings"); break;
          case 36: kind = 3; snprintf(out, n, "dist %lukB gzip %lukB", (unsigned long)(88u + seed % 40u), (unsigned long)(27u + seed % 12u)); break;
          default: kind = 5; snprintf(out, n, "[DONE] build succeeded"); break;
        }
      }
    }
  } else if (lang == BUILD_LANG_PHP) {
    if (step == 0) { kind = 1; snprintf(out, n, "$ composer install -o"); }
    else if (step == 1) { kind = 3; snprintf(out, n, "Loading composer packages"); }
    else if (step == 2) { kind = 3; snprintf(out, n, "> php -l src/Kernel.php"); }
    else if (step <= 27) {
      if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu deprecated", f, (unsigned long)(31u + seed % 150u)); }
      else { kind = 0; snprintf(out, n, "[%3lu%%] lint %s", (unsigned long)pct, f); }
    } else {
      switch (step) {
        case 28: kind = 3; snprintf(out, n, "Generating autoload files"); break;
        case 29: kind = 2; snprintf(out, n, "[OK] autoload optimized"); break;
        case 30: kind = 1; snprintf(out, n, "$ php artisan config:cache"); break;
        case 31: kind = 2; snprintf(out, n, "[OK] config cached"); break;
        case 32: kind = 1; snprintf(out, n, "$ php artisan route:cache"); break;
        case 33: kind = 2; snprintf(out, n, "[OK] routes cached (%lu)", (unsigned long)(18u + seed % 16u)); break;
        case 34: kind = 1; snprintf(out, n, "$ php artisan view:cache"); break;
        case 35: kind = 2; snprintf(out, n, "[OK] views compiled (%lu)", (unsigned long)(24u + seed % 22u)); break;
        case 36: kind = 2; snprintf(out, n, "[OK] opcache %lu scripts", (unsigned long)(18u + seed % 30u)); break;
        default: kind = 5; snprintf(out, n, "Done in %lu.%02lus", (unsigned long)(1u + seed % 2u), (unsigned long)(seed % 100u)); break;
      }
    }
  } else if (lang == BUILD_LANG_JAVA) {
    const uint32_t variant = cycle & 1u;
    const uint32_t classes = 38u + (seed % 18u);
    if (variant == 0u) {
      if (step == 0) { kind = 1; snprintf(out, n, "$ mvn -DskipTests package"); }
      else if (step == 1) { kind = 3; snprintf(out, n, "Scanning for projects..."); }
      else if (step == 2) { kind = 3; snprintf(out, n, "Building app-2.4.1.jar"); }
      else if (step <= 27) {
        if (step == warnStep) { kind = 4; snprintf(out, n, "[WARN] unchecked cast in Cache"); }
        else { kind = 0; snprintf(out, n, "[%3lu%%] Compiling %s", (unsigned long)pct, f); }
      } else {
        switch (step) {
          case 28: kind = 3; snprintf(out, n, "[INFO] Copying 6 resources"); break;
          case 29: kind = 3; snprintf(out, n, "[INFO] %lu sources compiled", (unsigned long)(classes + 4u)); break;
          case 30: kind = 3; snprintf(out, n, "Building target/app.jar"); break;
          case 31: kind = 2; snprintf(out, n, "[INFO] BUILD SUCCESS"); break;
          case 32: kind = 3; snprintf(out, n, "Total time: %lu.%02lu s", (unsigned long)(2u + seed % 4u), (unsigned long)(seed % 100u)); break;
          case 33: kind = 3; snprintf(out, n, "Finished: 2026-12-20"); break;
          case 34: kind = 2; snprintf(out, n, "[OK] %lu classes packaged", (unsigned long)classes); break;
          case 35: kind = 3; snprintf(out, n, "jar %lu.%lukB -> target/", (unsigned long)(170u + seed % 40u), (unsigned long)(seed % 10u)); break;
          case 36: kind = 2; snprintf(out, n, "[OK] 0 errors, 1 warning"); break;
          default: kind = 5; snprintf(out, n, "Maven build complete"); break;
        }
      }
    } else {
      if (step == 0) { kind = 1; snprintf(out, n, "$ gradle build -x test"); }
      else if (step == 1) { kind = 3; snprintf(out, n, "> Configure project :app"); }
      else if (step == 2) { kind = 3; snprintf(out, n, "> Task :compileJava"); }
      else if (step <= 27) {
        if (step == warnStep) { kind = 4; snprintf(out, n, "[WARN] deprecation in Router"); }
        else { kind = 0; snprintf(out, n, "[%3lu%%] javac %s", (unsigned long)pct, f); }
      } else {
        switch (step) {
          case 28: kind = 3; snprintf(out, n, "> Task :processResources"); break;
          case 29: kind = 3; snprintf(out, n, "> Task :classes"); break;
          case 30: kind = 3; snprintf(out, n, "> Task :jar"); break;
          case 31: kind = 3; snprintf(out, n, "> Task :bootJar"); break;
          case 32: kind = 2; snprintf(out, n, "BUILD SUCCESSFUL in 4s"); break;
          case 33: kind = 3; snprintf(out, n, "%lu actionable tasks: done", (unsigned long)(3u + seed % 3u)); break;
          case 34: kind = 2; snprintf(out, n, "[OK] %lu classes packaged", (unsigned long)classes); break;
          case 35: kind = 3; snprintf(out, n, "build/libs/app-2.4.1.jar"); break;
          case 36: kind = 2; snprintf(out, n, "[OK] 0 errors, 1 warning"); break;
          default: kind = 5; snprintf(out, n, "Gradle build complete"); break;
        }
      }
    }
  } else {
    const uint32_t variant = cycle & 1u;
    if (step == 0) { kind = 1; snprintf(out, n, variant ? "$ python -m compileall ." : "$ python -m compileall src"); }
    else if (step == 1) { kind = 3; snprintf(out, n, variant ? "Compiling all .py files" : "Listing 'src'..."); }
    else if (step == 2) { kind = 3; snprintf(out, n, variant ? "$ py_compile src/app.py" : "$ py_compile src/main.py"); }
    else if (step <= 27) {
      if (step == warnStep) { kind = 4; snprintf(out, n, "%s:%lu invalid escape", f, (unsigned long)(9u + seed % 120u)); }
      else { kind = 0; snprintf(out, n, variant ? "[%3lu%%] bytecode %s" : "[%3lu%%] compile %s", (unsigned long)pct, f); }
    } else {
      switch (step) {
        case 28: kind = 2; snprintf(out, n, variant ? "[OK] %lu modules compiled" : "[OK] %lu .pyc files written", (unsigned long)(16u + seed % 8u)); break;
        case 29: kind = 1; snprintf(out, n, variant ? "$ pip wheel . -w dist" : "$ python -m build --wheel"); break;
        case 30: kind = 3; snprintf(out, n, "Building wheel app-2.4.1"); break;
        case 31: kind = 3; snprintf(out, n, variant ? "deps already satisfied" : "reading pyproject.toml"); break;
        case 32: kind = 3; snprintf(out, n, "running bdist_wheel"); break;
        case 33: kind = 2; snprintf(out, n, "[OK] wheel built"); break;
        case 34: kind = 3; snprintf(out, n, "dist/app-2.4.1.whl %lukB", (unsigned long)(78u + seed % 20u)); break;
        case 35: kind = 2; snprintf(out, n, variant ? "[OK] 0 errors, 0 warnings" : "[OK] 0 errors, 1 warning"); break;
        case 36: kind = 2; snprintf(out, n, "Build finished in %lu.%02lus", (unsigned long)(seed % 2u), (unsigned long)(40u + seed % 60u)); break;
        default: kind = 5; snprintf(out, n, "[DONE] Python build ok"); break;
      }
    }
  }

  // 屏幕日志区约 26 个半角字符宽：硬限制长度，避免任何一行溢出屏幕
  if (n > 0) out[n - 1] = '\0';
  if (n > 27 && strlen(out) > 26) out[26] = '\0';
}

static void drawCompileAnimLegacy(uint32_t now, uint8_t lang) {
  const uint16_t bg = rgb565(4, 8, 15);
  const uint16_t headerBg = rgb565(9, 15, 27);
  const uint16_t accent = buildAccent(lang);
  ui->fillScreen(bg);
  // 细扫描线背景，模拟终端屏幕
  for (int y = 1; y < TFT_HEIGHT; y += 4) ui->fillRect(0, y, TFT_WIDTH, 1, rgb565(6, 11, 19));

  const uint16_t stepMs = buildStepMs(lang);
  const float lt = (float)now / (float)stepMs;
  const uint32_t head = (uint32_t)lt;
  const float frac = lt - (float)head;
  const uint32_t cycle = head / (uint32_t)BUILD_STEPS;
  const uint8_t step = (uint8_t)(head % (uint32_t)BUILD_STEPS);

  // 顶栏：语言徽章 + 当前构建目标 + 百分比
  ui->fillRect(0, 0, TFT_WIDTH, 14, headerBg);
  ui->fillRect(0, 13, TFT_WIDTH, 1, blend565(accent, bg, 95));
  const char* badge = buildBadge(lang);
  const int bw = (int)strlen(badge) * 6 + 8;
  ui->fillRoundRect(3, 2, bw, 10, 3, accent);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(rgb565(4, 8, 15), accent);
  ui->drawString(badge, 3 + bw / 2, 7);
  char title[24];
  buildTitle(lang, cycle, title, sizeof(title));
  ui->setTextDatum(lgfx::textdatum_t::middle_left);
  ui->setTextColor(rgb565(150, 176, 200), headerBg);
  ui->drawString(title, 3 + bw + 5, 7);
  int pct = (int)(((float)step + frac) * 100.0f / (float)(BUILD_STEPS - 1));
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  char pb[8];
  snprintf(pb, sizeof(pb), "%d%%", pct);
  ui->setTextDatum(lgfx::textdatum_t::middle_right);
  ui->setTextColor(accent, headerBg);
  ui->drawString(pb, TFT_WIDTH - 4, 7);

  // 日志区：10 行向上滚动，最新一行逐字打出并带光标
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  for (int age = (int)BUILD_LOG_LINES - 1; age >= 0; age--) {
    if ((int)head - age < 0) continue;
    const uint32_t k = head - (uint32_t)age;
    const uint32_t c = k / (uint32_t)BUILD_STEPS;
    const uint8_t st = (uint8_t)(k % (uint32_t)BUILD_STEPS);
    char line[40];
    uint8_t kind = 0;
    buildLogLine(lang, c, st, line, sizeof(line), kind);
    const int len = (int)strlen(line);
    char buf[40];
    int ch = len;
    if (age == 0) {
      ch = (int)(frac * 1.9f * (float)len) + 1;
      if (ch > len) ch = len;
    }
    if (ch > 38) ch = 38;
    memcpy(buf, line, (size_t)ch);
    buf[ch] = '\0';
    const int y = 16 + ((int)BUILD_LOG_LINES - 1 - age) * 9;
    uint16_t col;
    switch (kind) {
      case 1: col = C_CYAN; break;
      case 2: col = C_GREEN; break;
      case 3: col = rgb565(126, 166, 206); break;
      case 4: col = C_YELLOW; break;
      case 5: col = accent; break;
      default: col = rgb565(168, 188, 206); break;
    }
    if (age == 0) col = blend565(col, C_TEXT, 90);
    ui->setTextColor(col, bg);
    ui->drawString(buf, 3, y);
    if (age == 0 && ch < len && ((now / 90U) & 1U) == 0U) {
      ui->fillRect(3 + ch * 6, y + 1, 5, 7, accent);
    }
  }

  // 底部状态行 + 进度条
  const uint32_t elapsedTenths = (uint32_t)(((float)step + frac) * (float)stepMs / 100.0f);
  char stbuf[32];
  snprintf(stbuf, sizeof(stbuf), "%s %u/%u", buildStatusVerb(lang), (unsigned)(step + 1u), (unsigned)BUILD_STEPS);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(rgb565(132, 156, 182), bg);
  ui->drawString(stbuf, 4, 108);
  char et[12];
  snprintf(et, sizeof(et), "%lu.%lus", (unsigned long)(elapsedTenths / 10u), (unsigned long)(elapsedTenths % 10u));
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(accent, bg);
  ui->drawString(et, TFT_WIDTH - 4, 108);
  ui->fillRoundRect(4, 120, 152, 5, 2, rgb565(14, 22, 38));
  const int fillW = (int)((float)pct * 152.0f / 100.0f + 0.5f);
  if (fillW > 0) {
    const int fw = (fillW < 5) ? 5 : fillW;
    ui->fillRoundRect(4, 120, fw, 5, 2, step >= BUILD_STEPS - 2 ? C_GREEN : accent);
    if (fw > 8) ui->fillRect(6, 121, fw - 4, 1, blend565(accent, C_TEXT, 130));
  }
}

// ================= v5.10.0 代码编译动画重设计 =================
// 去掉语言徽章 / 标题 / 百分比 / 进度条：整屏只呈现无限向上滚动的源码，
// 行内容由行号哈希确定性生成（同一条目不会闪烁变化），带语法高亮与输入光标。
static const char* const COMPILE_POOL_CPP[] = {
  "#include <WiFi.h>", "#include \"config.h\"", "static uint32_t lastTick = 0;",
  "void setup() {", "  Serial.begin(115200);", "  displayInit();",
  "  wifiConnect(ssid, pass);", "  loadSystemSettings();", "}",
  "void loop() {", "  uint32_t now = millis();", "  if (now - lastTick >= FRAME_MS) {",
  "    lastTick = now;", "    renderFrame(now);", "  }", "  pollEncoder();", "}",
  "// compile ok, 0 warnings", "for (int i = 0; i < N; i++) {",
  "  sum += data[i] * gain;", "}", "return sum;",
  "static bool ready = (state == RUN);", "uint16_t col = blend565(a, b, k);"
};
static const char* const COMPILE_POOL_JS[] = {
  "import { createApp } from 'vue';", "const cfg = loadConfig();", "async function connect() {",
  "  const port = await navigator.serial.requestPort();", "  await port.open({ baudRate: 115200 });",
  "  return port;", "}", "let frame = 0;", "export default {",
  "  data() { return { ready: false }; },", "  methods: {", "    start() {",
  "      this.ready = true;", "      console.log('started');", "    }", "  }", "};",
  "const list = items.filter(x => x.ok);", "setTimeout(() => {", "  refresh();", "}, 1000);",
  "// build bundle done", "try {", "  await send('PING');", "} catch (err) {",
  "  toast(err.message);", "}", "for (let i = 0; i < 8; i++) {",
  "  sum += list[i] * 2;", "}"
};
static const char* const COMPILE_POOL_PHP[] = {
  "<?php", "namespace App\\Core;", "use App\\Models\\User;", "class Router {",
  "  private array $routes = [];", "  public function get($path, $fn) {",
  "    $this->routes[$path] = $fn;", "  }", "  public function dispatch() {",
  "    $uri = $_SERVER['REQUEST_URI'];", "    return $this->routes[$uri] ?? null;",
  "  }", "}", "$app = new Router();", "$app->get('/', function () {",
  "  echo json_encode(['ok' => true]);", "});", "// php lint ok",
  "$data = array_map('trim', $rows);", "if ($count > 0) {",
  "  $result = array_slice($data, 0, 10);", "}", "foreach ($data as $key => $val) {",
  "  $total += $val;", "}"
};
static const char* const COMPILE_POOL_JAVA[] = {
  "package com.macropad.app;", "import java.util.List;", "public class Main {",
  "  private final int max = 60;", "  public static void main(String[] args) {",
  "    Main app = new Main();", "    app.run();", "  }", "  void run() {",
  "    for (int i = 0; i < max; i++) {", "      if (i % 2 == 0) {",
  "        System.out.println(i);", "      }", "    }", "  }", "}",
  "// javac done, 0 errors", "List<String> names = items.stream().map(Item::name).toList();",
  "return names.size() > 0;", "@Override public String toString() { return \"Main\"; }",
  "final int size = data.length;", "if (size > 0 && ready) {", "  update(size);", "}"
};
static const char* const COMPILE_POOL_PY[] = {
  "import os, sys, json", "from pathlib import Path", "class Worker:",
  "    def __init__(self, name):", "        self.name = name", "        self.count = 0",
  "    def run(self, data):", "        for item in data:", "            if item is None:",
  "                continue", "            self.count += 1", "        return self.count",
  "def main():", "    cfg = json.loads(Path('cfg.json').read_text())",
  "    worker = Worker(cfg['name'])", "    print(worker.run(cfg['items']))", "# python compile ok",
  "if __name__ == '__main__':", "    main()",
  "result = [x * 2 for x in range(10) if x % 2 == 0]", "data = {'ok': True, 'n': 0}",
  "for i, val in enumerate(result):", "    total += val"
};

static void compilePool(uint8_t lang, const char* const*& pool, size_t& count) {
  switch (lang) {
    case BUILD_LANG_JS:   pool = COMPILE_POOL_JS;   count = sizeof(COMPILE_POOL_JS) / sizeof(COMPILE_POOL_JS[0]); break;
    case BUILD_LANG_PHP:  pool = COMPILE_POOL_PHP;  count = sizeof(COMPILE_POOL_PHP) / sizeof(COMPILE_POOL_PHP[0]); break;
    case BUILD_LANG_JAVA: pool = COMPILE_POOL_JAVA; count = sizeof(COMPILE_POOL_JAVA) / sizeof(COMPILE_POOL_JAVA[0]); break;
    case BUILD_LANG_PY:   pool = COMPILE_POOL_PY;   count = sizeof(COMPILE_POOL_PY) / sizeof(COMPILE_POOL_PY[0]); break;
    default:              pool = COMPILE_POOL_CPP;  count = sizeof(COMPILE_POOL_CPP) / sizeof(COMPILE_POOL_CPP[0]); break;
  }
}

static uint32_t compileHash(uint32_t idx, uint8_t lang) {
  uint32_t h = (idx + 1u) * 2654435761u ^ ((uint32_t)lang + 3u) * 2246822519u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
  return h;
}

static bool compileIsKeyword(const char* s, size_t len) {
  static const char* const KW[] = {
    "if","else","for","while","return","function","const","let","var","class","void","int",
    "static","public","private","final","new","import","from","export","default","async","await",
    "try","catch","finally","throw","def","self","None","True","False","elif","lambda","with",
    "as","package","extends","implements","String","List","print","namespace","use","echo",
    "struct","bool","float","uint32_t","uint16_t","uint8_t","char","nullptr","true","false",
    "null","this","super","in","is","not","and","or","continue","break","switch","case",
    "array","array_map","array_slice","foreach","override","final","enum"
  };
  for (size_t k = 0; k < sizeof(KW) / sizeof(KW[0]); k++) {
    if (strlen(KW[k]) == len && strncmp(KW[k], s, len) == 0) return true;
  }
  return false;
}

static bool compileIsIdentStart(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}
static bool compileIsIdentChar(char c) {
  return compileIsIdentStart(c) || (c >= '0' && c <= '9');
}

static void compileColorize(const char* s, uint16_t* cols, size_t len, uint16_t accent) {
  const uint16_t cDefault = rgb565(196, 212, 226);
  const uint16_t cComment = rgb565(96, 130, 122);
  const uint16_t cString = rgb565(255, 186, 108);
  const uint16_t cNumber = rgb565(255, 146, 104);
  const uint16_t cKeyword = blend565(accent, C_TEXT, 90);
  const uint16_t cFunc = rgb565(248, 222, 132);
  const uint16_t cPunct = rgb565(112, 132, 158);
  const uint16_t cPre = rgb565(214, 132, 230);
  size_t i = 0;
  while (i < len) {
    const char c = s[i];
    if (c == ' ') { cols[i] = cDefault; i++; continue; }
    // 行注释
    if ((c == '/' && i + 1 < len && s[i + 1] == '/') ||
        (c == '#' && !(i == 0 && len > 1 && s[i + 1] != '!' && strncmp(s, "#include", 8) == 0) &&
         !(i == 0 && strncmp(s, "#define", 7) == 0))) {
      while (i < len && s[i] != '\0') { cols[i] = cComment; i++; }
      break;
    }
    // C/C++ 预处理指令整行
    if (c == '#' && i == 0) {
      while (i < len && s[i] != '\0') { cols[i] = cPre; i++; }
      break;
    }
    // 字符串 / 字符字面量
    if (c == '"' || c == '\'') {
      const char q = c;
      cols[i] = cString; i++;
      while (i < len) {
        cols[i] = cString;
        if (s[i] == '\\' && i + 1 < len) { i++; cols[i] = cString; i++; continue; }
        if (s[i] == q) { i++; break; }
        i++;
      }
      continue;
    }
    // 数字
    if (c >= '0' && c <= '9') {
      while (i < len && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == 'x' || s[i] == 'X' ||
                         (s[i] >= 'a' && s[i] <= 'f') || (s[i] >= 'A' && s[i] <= 'F'))) {
        cols[i] = cNumber; i++;
      }
      continue;
    }
    // 标识符 / 关键字 / 函数名
    if (compileIsIdentStart(c)) {
      const size_t start = i;
      while (i < len && compileIsIdentChar(s[i])) i++;
      const size_t idLen = i - start;
      uint16_t col = cDefault;
      if (compileIsKeyword(s + start, idLen)) col = cKeyword;
      else if (idLen > 1 && s[start] >= 'A' && s[start] <= 'Z' && !(s[start] >= 'a' && s[start] <= 'z')) {
        bool allUpper = true;
        for (size_t k = 0; k < idLen; k++) if (s[start + k] >= 'a' && s[start + k] <= 'z') { allUpper = false; break; }
        col = allUpper ? rgb565(150, 210, 240) : rgb565(126, 210, 204);
      } else {
        size_t j = i;
        while (j < len && s[j] == ' ') j++;
        if (j < len && s[j] == '(') col = cFunc;
        else if (s[start] == '$') col = rgb565(140, 206, 250);
      }
      for (size_t k = start; k < i; k++) cols[k] = col;
      continue;
    }
    cols[i] = (c == '{' || c == '}' || c == '[' || c == ']') ? rgb565(152, 174, 198) : cPunct;
    i++;
  }
}

static void drawCompileAnim(uint32_t now, uint8_t lang) {
  const uint16_t bg = rgb565(4, 8, 15);
  const uint16_t accent = buildAccent(lang);
  ui->fillScreen(bg);
  // 极淡扫描线，仅保留终端屏幕质感
  for (int y = 2; y < TFT_HEIGHT; y += 4) ui->fillRect(0, y, TFT_WIDTH, 1, rgb565(6, 11, 20));

  const int lineH = 9;
  // 整数像素滚动，避免长时间运行后浮点精度抖动
  const uint32_t scrollPx = (uint32_t)(((uint64_t)now * 27ULL) / 1000ULL);
  const uint32_t firstLine = scrollPx / (uint32_t)lineH;
  const int frac = (int)(scrollPx % (uint32_t)lineH);
  const char* const* pool = nullptr;
  size_t poolN = 0;
  compilePool(lang, pool, poolN);

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);

  const int bottomRow = 13;   // 14 行 × 9px = 126px，整屏铺满
  for (int row = 0; row <= bottomRow; row++) {
    const int y = row * lineH - frac;
    const uint32_t lineIdx = firstLine + (uint32_t)row;
    const uint32_t h = compileHash(lineIdx, lang);
    if (((h >> 20) % 19u) == 0u) continue;   // 偶发空行，模拟代码段落
    const char* src = pool[h % (uint32_t)poolN];
    const int indent = (int)((h >> 8) % 4u) * 2u;
    char text[56];
    int len = 0;
    for (int k = 0; k < indent && len < 50; k++) text[len++] = ' ';
    for (size_t k = 0; src[k] && len < 50; k++) text[len++] = src[k];
    text[len] = '\0';
    if (len > 25) len = 25;   // 160px 宽（左边距 3px，6px/字符）最多显示 25 个半角字符

    int ch = len;
    const bool newest = (row == bottomRow);
    if (newest) {
      // 最新一行随行滚动进度逐字敲出，带闪烁块状光标
      int target = (int)(((float)frac / (float)lineH) * 1.35f * (float)len) + 1;
      if (target < 1) target = 1;
      if (target < ch) ch = target;
    }
    uint16_t cols[56];
    compileColorize(text, cols, (size_t)len, accent);
    int i = 0;
    while (i < ch) {
      const uint16_t c = cols[i];
      int j = i + 1;
      while (j < ch && cols[j] == c) j++;
      char seg[56];
      int sl = j - i;
      if (sl > 54) sl = 54;
      memcpy(seg, text + i, (size_t)sl);
      seg[sl] = '\0';
      ui->setTextColor(c, bg);
      ui->drawString(seg, 3 + i * 6, y);
      i = j;
    }
    if (newest && ((now / 90U) & 1U) == 0U) {
      int cx = 3 + ch * 6;
      if (cx > TFT_WIDTH - 5) cx = TFT_WIDTH - 5;
      ui->fillRect(cx, y + 1, 5, 7, accent);
    }
  }
}

// 03 霓虹示波：全屏示波器网格 + 双频正弦波 + 扫描光带
static void drawAnimWave(uint32_t now) {
  const uint16_t bg = rgb565(4, 8, 20);
  ui->fillScreen(bg);
  const uint16_t grid = rgb565(18, 30, 58);
  for (int x = 10; x < TFT_WIDTH; x += 16) ui->fillRect(x, 0, 1, TFT_HEIGHT, grid);
  for (int y = 8; y < TFT_HEIGHT; y += 16) ui->fillRect(0, y, TFT_WIDTH, 1, grid);
  const int cy = 64;
  ui->fillRect(0, cy, TFT_WIDTH, 1, rgb565(36, 62, 98));
  const int sweepX = (int)((now / 20U) % (uint32_t)TFT_WIDTH);
  for (int k = 0; k < 3; k++) {
    const int sx = sweepX - k;
    if (sx >= 0) ui->fillRect(sx, 0, 1, TFT_HEIGHT, blend565(bg, rgb565(90, 180, 220), (uint8_t)(k == 0 ? 110 : 40)));
  }
  const float t = (float)now * 0.001f;
  const uint16_t pink = rgb565(255, 96, 170);
  for (int x = 0; x < TFT_WIDTH; x++) {
    const float fx = (float)x;
    const int y1 = cy + (int)(sinf(fx * 0.085f + t * 3.2f) * 30.0f + sinf(fx * 0.031f - t * 1.7f) * 12.0f);
    const int y2 = cy + (int)(sinf(fx * 0.055f - t * 2.3f) * 23.0f + sinf(fx * 0.14f + t * 4.1f) * 8.0f);
    if (y1 > 2 && y1 < TFT_HEIGHT - 2) {
      ui->drawPixel(x, y1, C_CYAN);
      ui->drawPixel(x, y1 + 1, blend565(C_CYAN, bg, 130));
      ui->drawPixel(x, y1 - 1, blend565(C_CYAN, bg, 70));
    }
    if (y2 > 2 && y2 < TFT_HEIGHT - 2) {
      ui->drawPixel(x, y2, pink);
      ui->drawPixel(x, y2 + 1, blend565(pink, bg, 130));
      ui->drawPixel(x, y2 - 1, blend565(pink, bg, 90));
    }
  }
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_CYAN, bg);
  ui->drawString("CH1 32Hz", 5, 5);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(pink, bg);
  ui->drawString("CH2 16Hz", 155, 5);
}

// 04 黑洞视界：吸积盘 + 事件视界 + 光子环，星流被引力加速吸入黑洞
static void drawBlackHoleDiskPass(int cx, int cy, float t, int pass) {
  for (int i = 0; i < 84; i++) {
    const uint32_t h = (uint32_t)(i + 1) * 2654435761u;
    const float a0 = (float)(h & 0xFFFFu) * (6.2831853f / 65536.0f);
    const float rr = 0.66f + (float)((h >> 16) & 0xFFu) * (0.48f / 255.0f);   // 0.66..1.14
    const float speed = 1.35f / (0.55f + rr);
    const float a = a0 + t * speed * (1.0f + (float)(i % 3) * 0.04f);
    const float wob = sinf(a * 2.0f + (float)i * 1.7f) * 1.6f;
    const float ex = cosf(a) * 50.0f * (rr / 1.14f);
    const float ey = sinf(a) * 12.5f * (rr / 1.14f) + wob;
    const bool front = (ey >= 0.0f);
    if ((pass == 1) != front) continue;
    const int x = cx + (int)ex;
    const int y = cy + (int)ey;
    if (x < 1 || x >= TFT_WIDTH - 1 || y < 1 || y >= TFT_HEIGHT - 1) continue;
    const float heat = 1.0f - (rr - 0.66f) / 0.48f;   // 1=内侧
    uint16_t col;
    if (heat > 0.72f) col = rgb565(255, 240, 196);
    else if (heat > 0.42f) col = rgb565(255, 168, 72);
    else if (heat > 0.18f) col = rgb565(226, 96, 84);
    else col = rgb565(150, 72, 150);
    const int tx = (int)(-sinf(a) * 4.0f);
    const int ty = (int)(cosf(a) * 1.2f);
    ui->drawLine(x, y, x + tx, y + ty, col);
    if ((i & 3) == 0) ui->drawPixel(x, y - 1, blend565(col, rgb565(4, 6, 16), 100));
  }
}

static void drawAnimStars(uint32_t now) {
  const uint16_t bg = rgb565(2, 4, 12);
  ui->fillScreen(bg);
  const float t = (float)now * 0.001f;
  const int cx = 80, cy = 64;
  // 深空星云渐变
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    const int d = abs(y + 4 - cy);
    const uint8_t k = (d < 76) ? (uint8_t)((76 - d) * 2) : 0;
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(bg, rgb565(19, 17, 54), k));
  }
  const float pulse = 0.8f * sinf(t * 2.1f);
  const int hr = 16 + (int)pulse;
  // 吸积盘后半部分（在黑洞后面）
  drawBlackHoleDiskPass(cx, cy, t, 0);
  // 星流：从屏幕四周向黑洞加速坠落，越靠近越亮并拉出拖尾
  const float rMax = 96.0f;
  for (int i = 0; i < 118; i++) {
    const uint32_t h1 = (uint32_t)(i + 3) * 2654435761u;
    const uint32_t h2 = (uint32_t)(i + 19) * 40503u + 7u;
    const float ang = (float)(h1 & 0xFFFFu) * (6.2831853f / 65536.0f);
    const float speed = 0.11f + (float)(h2 % 36u) * 0.0042f;
    const float seed = (float)((h2 >> 8) % 255u) / 255.0f;
    const float phase = fmodf(seed + t * speed, 1.0f);
    const float r = (float)hr + 3.0f + (rMax - (float)hr - 3.0f) * (1.0f - phase) * (1.0f - phase);
    if (r <= (float)hr + 3.5f) continue;
    const float swirl = 0.38f * (1.0f - phase);
    const float a = ang + swirl;
    const float aspect = 1.18f;
    const int x = cx + (int)(cosf(a) * r * aspect);
    const int y = cy + (int)(sinf(a) * r);
    // 上一位置（拖尾）
    const float prevPhase = phase - 0.045f;
    float pr = r + 10.0f;
    if (prevPhase >= 0.0f) {
      pr = (float)hr + 3.0f + (rMax - (float)hr - 3.0f) * (1.0f - prevPhase) * (1.0f - prevPhase);
    }
    if (pr > rMax) pr = rMax;
    const float pa = ang + 0.38f * (1.0f - (prevPhase >= 0.0f ? prevPhase : 0.0f));
    const int px = cx + (int)(cosf(pa) * pr * aspect);
    const int py = cy + (int)(sinf(pa) * pr);
    uint16_t base = rgb565(236, 244, 255);
    if ((i % 5) == 1) base = rgb565(116, 214, 255);
    else if ((i % 5) == 3) base = rgb565(210, 150, 255);
    else if ((i % 7) == 2) base = rgb565(255, 190, 130);
    const uint8_t br = (uint8_t)(90 + phase * 165.0f);
    const uint16_t col = blend565(rgb565(30, 40, 90), base, br);
    if (px > -4 && px < TFT_WIDTH + 4 && py > -4 && py < TFT_HEIGHT + 4) {
      ui->drawLine(px, py, x, y, col);
    }
    if (x >= 0 && x < TFT_WIDTH && y >= 0 && y < TFT_HEIGHT) {
      ui->drawPixel(x, y, phase > 0.72f ? C_TEXT : col);
    }
  }
  // 黑洞：引力阴影 + 事件视界
  ui->fillCircle(cx, cy, hr + 6, rgb565(12, 8, 24));
  ui->fillCircle(cx, cy, hr + 3, rgb565(44, 24, 26));
  ui->fillCircle(cx, cy, hr, rgb565(0, 0, 0));
  // 引力透镜弧（上下被拉长的光环）
  for (int i = 0; i <= 70; i++) {
    const float a = -3.1415926f + (float)i * (6.2831853f / 70.0f);
    const float rr = (float)hr + 4.0f + 2.6f * sinf(a * 3.0f + t * 1.2f);
    const int x = cx + (int)(cosf(a) * rr);
    const int y = cy + (int)(sinf(a) * (rr + 2.5f * sinf(a) * sinf(a)));
    const uint16_t c = blend565(rgb565(255, 196, 104), rgb565(150, 86, 214), (uint8_t)((sinf(a) * 0.5f + 0.5f) * 210.0f));
    ui->drawPixel(x, y, c);
  }
  // 光子环（紧贴事件视界）
  for (int i = 0; i < 200; i++) {
    const float a = (float)i * (6.2831853f / 200.0f);
    const float rr = (float)hr + 2.0f + 0.55f * sinf(a * 4.0f + t * 2.4f);
    const int x = cx + (int)(cosf(a) * rr);
    const int y = cy + (int)(sinf(a) * rr);
    uint16_t c;
    if ((i % 4) == 0) c = rgb565(255, 246, 214);
    else c = blend565(rgb565(255, 176, 84), rgb565(255, 104, 160), (uint8_t)((sinf(a) * 0.5f + 0.5f) * 255.0f));
    ui->drawPixel(x, y, c);
  }
  // 吸积盘前半部分（从黑洞前方穿过）
  drawBlackHoleDiskPass(cx, cy, t, 1);
}

// 05 霓虹弹球：6 颗彩色小球在全屏边框内弹跳并带残影
static void drawAnimBounce(uint32_t now) {
  const uint16_t bg = rgb565(7, 6, 20);
  ui->fillScreen(bg);
  ui->drawRoundRect(3, 3, 154, 122, 10, rgb565(40, 44, 90));
  ui->fillRoundRect(4, 4, 152, 2, 1, rgb565(20, 24, 58));
  static const uint16_t cols[6] = {
    rgb565(72, 214, 255), rgb565(255, 96, 170), rgb565(64, 228, 152),
    rgb565(255, 206, 84), rgb565(170, 112, 255), rgb565(255, 150, 70)
  };
  const float t = (float)now * 0.001f;
  const float x0 = 14.0f, x1 = 146.0f, y0 = 17.0f, y1 = 112.0f;
  for (int b = 0; b < 6; b++) {
    const uint32_t h = (uint32_t)(b + 3) * 2654435761u;
    const float vx = 0.18f + (float)((h >> 8) % 28u) * 0.01f;
    const float vy = 0.24f + (float)((h >> 16) % 26u) * 0.01f;
    const float ox = (float)((h >> 4) % 100u) * 0.01f;
    const float oy = (float)((h >> 12) % 100u) * 0.01f;
    const uint16_t col = cols[b];
    for (int k = 5; k >= 0; k--) {
      const float tt = t - (float)k * 0.055f;
      const float ux = fmodf(tt * vx + ox + 200.0f, 2.0f);
      const float uy = fmodf(tt * vy + oy + 200.0f, 2.0f);
      const float tx = (ux <= 1.0f) ? ux : (2.0f - ux);
      const float ty = (uy <= 1.0f) ? uy : (2.0f - uy);
      const int x = (int)(x0 + tx * (x1 - x0) + 0.5f);
      const int y = (int)(y0 + ty * (y1 - y0) + 0.5f);
      if (k == 0) {
        ui->fillCircle(x, y, 5, col);
        ui->fillCircle(x - 1, y - 1, 2, blend565(col, C_TEXT, 150));
      } else {
        const int r = 5 - k / 2;
        ui->drawCircle(x, y, r, blend565(col, bg, (uint8_t)(k * 42)));
      }
    }
  }
}

// 06 智能之眼：机器人双眼，时不时眨眼、灵动地向左 / 向右看
static int robotGazeTarget(uint32_t seg) {
  const uint32_t h = seg * 2654435761u + 0x9E3779B9u;
  switch ((h >> 28) & 7u) {
    case 0: return -9;
    case 1: return -6;
    case 2: return -3;
    case 3: return -1;
    case 4: return 2;
    case 5: return 5;
    case 6: return 7;
    default: return 9;
  }
}

static float robotGazeX(uint32_t now, int& gy) {
  const uint32_t segDur = 1900;
  const uint32_t seg = now / segDur;
  const uint32_t rem = now % segDur;
  const float a = (float)robotGazeTarget(seg > 0 ? seg - 1 : 0);
  const float b = (float)robotGazeTarget(seg);
  float u = (float)rem / 180.0f;
  if (u > 1.0f) u = 1.0f;
  const float e = u * u * (3.0f - 2.0f * u);   // smoothstep：快速扫视后停顿
  gy = ((seg & 1u) ? 1 : -1) * (((seg >> 2) & 1u) ? 2 : 1);
  return a + (b - a) * e;
}

static float robotBlinkOpen(uint32_t now) {
  const uint32_t period = 3300;
  const uint32_t seg = now / period;
  const uint32_t t = now % period;
  const uint32_t h = seg * 40503u + 17u;
  const uint32_t start = 2050u + (h % 800u);
  auto curve = [](uint32_t b) -> float {
    if (b < 70u) return 1.0f - (float)b / 70.0f;
    if (b < 135u) return 0.0f;
    if (b < 215u) return (float)(b - 135u) / 80.0f;
    return 1.0f;
  };
  if (t >= start && t < start + 215u) return curve(t - start);
  if ((h & 7u) == 0u && t >= start + 260u && t < start + 475u) return curve(t - start - 260u);
  return 1.0f;
}

static void drawRobotEye(int cx, int cy, int w, int h, float open, int gx, int gy, uint16_t baseCol, uint16_t glowCol, uint16_t bg) {
  int eh = (int)((float)h * open + 0.5f);
  if (eh < 4) eh = 4;
  const int x = cx - w / 2;
  const int y = cy - eh / 2;
  // 外发光
  for (int k = 3; k >= 1; k--) {
    const int ew = w + k * 2, eh2 = eh + k * 2;
    int rr = eh2 / 2;
    if (rr > 15 + k) rr = 15 + k;
    ui->drawRoundRect(x - k, y - k, ew, eh2, rr, blend565(glowCol, bg, (uint8_t)(35 + k * 28)));
  }
  if (open <= 0.22f) {
    // 闭眼：一条霓虹眼线
    ui->fillRoundRect(x, cy - 2, w, 4, 2, blend565(baseCol, bg, 60));
    ui->fillRect(x + 5, cy - 1, w - 10, 1, blend565(baseCol, C_TEXT, 130));
    return;
  }
  int rr = eh / 2;
  if (rr > 14) rr = 14;
  ui->fillRoundRect(x, y, w, eh, rr, baseCol);
  if (eh > 14) {
    ui->fillRoundRect(x + 3, y + 3, w - 6, eh / 3, 5, blend565(baseCol, C_TEXT, 150));
    ui->fillRoundRect(x + 3, y + eh / 2, w - 6, eh / 2 - 3, 5, blend565(baseCol, rgb565(16, 80, 140), 105));
  }
  // 瞳孔（随视线移动）
  int pw = 16, ph = 26;
  if (eh < ph + 8) {
    ph = eh - 6;
    if (ph < 6) ph = 6;
  }
  int px = cx + gx - pw / 2;
  int py = cy + gy - ph / 2;
  if (py < y + 2) py = y + 2;
  if (py + ph > y + eh - 2) py = y + eh - 2 - ph;
  if (px < x + 2) px = x + 2;
  if (px + pw > x + w - 2) px = x + w - 2 - pw;
  int pr = ph / 2;
  if (pr > 9) pr = 9;
  ui->fillRoundRect(px, py, pw, ph, pr, rgb565(6, 12, 28));
  ui->fillRoundRect(px + 3, py + 2, pw - 6, (ph > 14 ? 5 : 3), 2, rgb565(28, 66, 108));
  // 高光点（玻璃质感）
  ui->fillCircle(cx + gx / 2 - 4, cy - eh / 6 - 2, 3, C_TEXT);
  ui->fillCircle(cx + gx / 3 + 4, cy + eh / 5 + 1, 1, blend565(baseCol, C_TEXT, 190));
}

static void drawAnimRobotEyes(uint32_t now) {
  const uint16_t bgTop = rgb565(6, 12, 28);
  const uint16_t bgBot = rgb565(2, 4, 12);
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(bgTop, bgBot, (uint8_t)((y * 255) / 127)));
  }
  const float t = (float)now * 0.001f;
  // 面部周围柔和光晕
  ui->fillCircle(80, 64, 60, blend565(rgb565(6, 12, 28), rgb565(14, 34, 64), 140));
  ui->fillCircle(80, 64, 46, blend565(rgb565(6, 12, 28), rgb565(18, 44, 80), 165));
  // 面部玻璃面板
  ui->fillRoundRect(18, 26, 124, 76, 26, rgb565(10, 18, 36));
  ui->drawRoundRect(18, 26, 124, 76, 26, rgb565(36, 76, 118));
  ui->drawRoundRect(20, 28, 120, 72, 24, rgb565(18, 34, 60));
  // 顶部状态灯
  const bool ledBlink = ((now / 600U) & 1U) != 0;
  ui->fillCircle(24, 36, 2, ledBlink ? C_CYAN : rgb565(20, 70, 90));
  ui->fillCircle(136, 36, 2, ledBlink ? rgb565(255, 96, 170) : rgb565(90, 40, 70));
  // 眼睛
  int gy = 0;
  const float gx = robotGazeX(now, gy);
  const float open = robotBlinkOpen(now);
  const uint16_t eyeBase = blend565(rgb565(64, 214, 255), rgb565(120, 255, 230),
                                    (uint8_t)((sinf(t * 1.3f) * 0.5f + 0.5f) * 140.0f));
  const uint16_t eyeGlow = rgb565(56, 180, 255);
  const uint16_t bg = rgb565(8, 14, 30);
  drawRobotEye(53, 60, 38, 42, open, (int)gx, gy, eyeBase, eyeGlow, bg);
  drawRobotEye(107, 60, 38, 42, open, (int)gx, gy, eyeBase, eyeGlow, bg);
  // 腮红呼吸灯 + 微笑
  const uint8_t cheek = (uint8_t)(((now / 80U) & 1U) ? 95 : 60);
  ui->fillCircle(31, 91, 3, blend565(rgb565(10, 18, 36), rgb565(255, 96, 170), cheek));
  ui->fillCircle(129, 91, 3, blend565(rgb565(10, 18, 36), rgb565(255, 96, 170), cheek));
  for (int dx = -9; dx <= 9; dx++) {
    const int y = 93 + (dx * dx) / 28;
    ui->drawPixel(80 + dx, y, rgb565(64, 206, 236));
    ui->drawPixel(80 + dx, y + 1, rgb565(22, 84, 112));
  }
}

// 11 极光流带 v5.10.0：分层极光帘幕（逐格透明合成）+ 雪山剪影 + 湖面倒影与波光
static void drawAnimAurora(uint32_t now) {
  const float t = (float)now * 0.001f;
  const uint16_t skyTop = rgb565(2, 4, 16);
  const uint16_t skyMid = rgb565(8, 14, 42);
  const uint16_t skyLow = rgb565(22, 30, 74);
  const int horizon = 96;
  auto skyAt = [&](int y) -> uint16_t {
    int yy = y;
    if (yy < 0) yy = 0;
    if (yy >= horizon) yy = horizon - 1;
    const uint8_t k = (uint8_t)(yy * 255 / (horizon - 1));
    return (k < 128) ? blend565(skyTop, skyMid, (uint8_t)(k * 2))
                     : blend565(skyMid, skyLow, (uint8_t)((k - 128) * 2));
  };
  // 夜空渐变（逐行，保证与合成时采样颜色一致）
  for (int y = 0; y < horizon; y++) ui->fillRect(0, y, TFT_WIDTH, 1, skyAt(y));
  // 星点
  for (int i = 0; i < 52; i++) {
    const uint32_t h = (uint32_t)(i + 1) * 2654435761u;
    const int x = (int)((h >> 8) % (uint32_t)TFT_WIDTH);
    const int y = (int)((h >> 16) % 78u);
    const float tw = 0.45f + 0.55f * sinf(t * (0.9f + (float)(i % 5) * 0.33f) + (float)i * 0.7f);
    if (tw < 0.25f) continue;
    const uint16_t c = blend565(skyAt(y), rgb565(224, 238, 255), (uint8_t)(tw * 190.0f));
    ui->drawPixel(x, y, c);
    if ((i % 8) == 0) {
      ui->drawPixel(x + 1, y, blend565(c, skyAt(y), 110));
      ui->drawPixel(x, y + 1, blend565(c, skyAt(y), 140));
    }
  }

  // 三层极光帘幕参数（后 → 前）
  static const int L_BASE[3] = { 58, 74, 90 };
  static const int L_HEIGHT[3] = { 46, 56, 44 };
  static const float L_AMP[3] = { 5.0f, 7.0f, 5.0f };
  static const float L_SPEED[3] = { 0.24f, 0.36f, -0.30f };
  static const float L_FREQ[3] = { 0.021f, 0.028f, 0.036f };
  static const float L_PHASE[3] = { 0.4f, 2.0f, 4.1f };
  static const float L_ALPHA[3] = { 0.42f, 0.55f, 0.80f };
  const uint16_t lTop[3] = { rgb565(96, 54, 196), rgb565(40, 112, 224), rgb565(52, 198, 236) };
  const uint16_t lBot[3] = { rgb565(190, 104, 244), rgb565(58, 236, 206), rgb565(128, 255, 136) };
  const int COLS = 80;   // 2px 一列
  int colTop[3][80];
  int colBot[3][80];
  float colRay[3][80];
  for (int l = 0; l < 3; l++) {
    for (int c = 0; c < COLS; c++) {
      const float fx = (float)(c * 2);
      const float wav = sinf(fx * L_FREQ[l] + t * L_SPEED[l] + L_PHASE[l]) * 0.62f
                      + sinf(fx * L_FREQ[l] * 2.37f - t * L_SPEED[l] * 1.6f + L_PHASE[l] * 1.9f) * 0.38f;
      const float lowF = (float)L_BASE[l] + wav * L_AMP[l];
      const float hgt = (float)L_HEIGHT[l] * (0.70f + 0.30f * sinf(fx * 0.047f + t * L_SPEED[l] * 0.7f + L_PHASE[l] * 1.3f));
      int bot = (int)lowF;
      if (bot > horizon - 1) bot = horizon - 1;
      if (bot < 2) bot = 2;
      int top = (int)(lowF - hgt);
      if (top < 0) top = 0;
      if (top > bot) top = bot;
      colTop[l][c] = top;
      colBot[l][c] = bot;
      const float fine = sinf(fx * 0.58f + t * 0.85f + sinf(fx * 0.11f + t * 0.30f + (float)l) * 2.2f);
      colRay[l][c] = 0.58f + 0.42f * fine;
    }
  }
  // 逐格把三层极光合成到天空上（底缘最亮，向上渐隐并偏蓝紫）
  for (int c = 0; c < COLS; c++) {
    const int x = c * 2;
    for (int y = 0; y < horizon; y += 2) {
      uint16_t col = 0;
      bool touched = false;
      for (int l = 0; l < 3; l++) {
        if (y < colTop[l][c] || y > colBot[l][c]) continue;
        const int span = colBot[l][c] - colTop[l][c] + 1;
        float kk = (float)(y - colTop[l][c]) / (float)span;
        if (kk < 0.0f) kk = 0.0f;
        if (kk > 1.0f) kk = 1.0f;
        float a = kk * kk * (0.30f + 0.70f * kk) * colRay[l][c] * L_ALPHA[l];
        if (y + 2 > colBot[l][c]) a *= 1.25f;
        if (a < 0.025f) continue;
        if (a > 0.92f) a = 0.92f;
        if (!touched) { col = skyAt(y); touched = true; }
        const uint16_t hue = blend565(lTop[l], lBot[l], (uint8_t)(kk * 235.0f));
        col = blend565(col, hue, (uint8_t)(a * 255.0f));
      }
      if (touched) ui->fillRect(x, y, 2, 2, col);
    }
  }

  // 雪山剪影（远景带雪线高光 + 近景深色山脊）
  for (int x = 0; x < TFT_WIDTH; x++) {
    const float fx = (float)x;
    const float peak = 74.0f
      + sinf(fx * 0.055f + 0.8f) * 7.0f
      + sinf(fx * 0.131f + 2.2f) * 3.6f
      + sinf(fx * 0.27f + 0.3f) * 1.5f;
    int py = (int)peak;
    if (py < 62) py = 62;
    if (py > horizon - 1) py = horizon - 1;
    ui->fillRect(x, py, 1, horizon - py, rgb565(10, 16, 44));
    ui->drawPixel(x, py, (x % 2) ? rgb565(94, 120, 178) : rgb565(70, 92, 146));
    const float near = 86.0f + sinf(fx * 0.083f + 4.0f) * 4.5f + sinf(fx * 0.21f + 1.1f) * 2.0f;
    int ny = (int)near;
    if (ny < 78) ny = 78;
    if (ny > horizon - 1) ny = horizon - 1;
    ui->fillRect(x, ny, 1, horizon - ny, rgb565(5, 9, 26));
    ui->drawPixel(x, ny, rgb565(28, 42, 84));
  }

  // 湖面 + 地平线高光
  for (int y = horizon; y < TFT_HEIGHT; y++) {
    const uint8_t k = (uint8_t)((y - horizon) * 255 / (TFT_HEIGHT - horizon));
    ui->fillRect(0, y, TFT_WIDTH, 1, blend565(rgb565(12, 22, 54), rgb565(2, 5, 14), k));
  }
  ui->fillRect(0, horizon, TFT_WIDTH, 1, rgb565(44, 66, 128));

  // 湖面倒影：压缩采样天空极光，随水波横向抖动
  for (int x = 0; x < TFT_WIDTH; x += 2) {
    for (int y = horizon + 2; y < TFT_HEIGHT; y += 2) {
      const float depth = (float)(y - horizon) / (float)(TFT_HEIGHT - horizon);
      const float ripple = sinf((float)y * 0.62f + t * 2.6f + (float)x * 0.045f) * (1.2f + depth * 2.6f);
      int sx = x + (int)ripple;
      if (sx < 0) sx = 0;
      if (sx > TFT_WIDTH - 2) sx = TFT_WIDTH - 2;
      int sy = horizon - 2 - (int)(depth * 58.0f + 3.0f);
      if (sy < 0) sy = 0;
      const int c = sx >> 1;
      uint16_t col = 0;
      bool touched = false;
      for (int l = 0; l < 3; l++) {
        if (sy < colTop[l][c] || sy > colBot[l][c]) continue;
        const int span = colBot[l][c] - colTop[l][c] + 1;
        float kk = (float)(sy - colTop[l][c]) / (float)span;
        if (kk < 0.0f) kk = 0.0f;
        if (kk > 1.0f) kk = 1.0f;
        const float a = kk * kk * colRay[l][c] * L_ALPHA[l] * 0.62f;
        if (a < 0.03f) continue;
        if (!touched) {
          const uint8_t k = (uint8_t)((y - horizon) * 255 / (TFT_HEIGHT - horizon));
          col = blend565(rgb565(12, 22, 54), rgb565(2, 5, 14), k);
          touched = true;
        }
        const uint16_t hue = blend565(lTop[l], lBot[l], (uint8_t)(kk * 235.0f));
        col = blend565(col, hue, (uint8_t)(a * 255.0f));
      }
      if (touched) ui->fillRect(x, y, 2, 2, col);
    }
  }
  // 水面波光
  for (int i = 0; i < 26; i++) {
    const uint32_t h = (uint32_t)(i + 5) * 2246822519u;
    const float ph = fmodf(t * (0.12f + (float)(i % 5) * 0.035f) + (float)(h % 97u) / 97.0f, 1.0f);
    const int x = (int)((h >> 9) % (uint32_t)TFT_WIDTH) + (int)(sinf(t * 1.1f + (float)i) * 3.0f);
    const int y = horizon + 5 + (int)((h >> 17) % (uint32_t)(TFT_HEIGHT - horizon - 6));
    const uint8_t bright = (uint8_t)((0.5f + 0.5f * sinf(ph * 6.2831853f)) * 150.0f);
    if (bright < 24) continue;
    const int w = 1 + (int)((h >> 26) % 4u);
    if (x >= 0 && x + w < TFT_WIDTH && y < TFT_HEIGHT) {
      ui->fillRect(x, y, w, 1, blend565(rgb565(6, 12, 32), rgb565(120, 220, 224), bright));
    }
  }
}

// 12 星际穿梭：从中心向外加速飞出的星流拖尾
static void drawAnimWarp(uint32_t now) {
  const uint16_t bg = rgb565(2, 4, 12);
  ui->fillScreen(bg);
  const int cx = 80, cy = 64;
  for (int i = 0; i < 5; i++) {
    const int r = 30 - i * 5;
    const uint8_t a = (uint8_t)(20 + i * 24);
    ui->fillCircle(cx, cy, r, blend565(bg, rgb565(24, 52, 120), a));
  }
  const float t = (float)now * 0.001f;
  const float tau = 6.2831853f;
  for (int i = 0; i < 120; i++) {
    const uint32_t h1 = (uint32_t)(i + 1) * 2654435761u;
    const uint32_t h2 = (uint32_t)(i + 7) * 40503u + 11u;
    const float ang = (float)(h1 & 0xFFFFu) * (tau / 65536.0f);
    const float baseR = 0.16f + (float)((h2 >> 8) & 0xFFu) * (0.84f / 255.0f);
    const float speed = 0.16f + (float)(h2 % 29u) * 0.008f;
    const float phase = fmodf(t * speed + (float)((h2 >> 3) % 251u) / 251.0f, 1.0f);
    const float sc = phase * phase;
    const int x = cx + (int)(cosf(ang) * baseR * sc * 118.0f * 1.28f);
    const int y = cy + (int)(sinf(ang) * baseR * sc * 118.0f * 0.92f);
    if (x < -4 || x > TFT_WIDTH + 4 || y < -4 || y > TFT_HEIGHT + 4) continue;
    uint16_t base = rgb565(232, 242, 255);
    if ((i % 5) == 1) base = rgb565(110, 214, 255);
    else if ((i % 5) == 3) base = rgb565(196, 150, 255);
    else if ((i % 7) == 2) base = rgb565(255, 188, 130);
    const uint16_t col = blend565(bg, base, (uint8_t)(55.0f + phase * 200.0f));
    const float prev = phase - 0.05f;
    if (prev > 0.0f) {
      const float psc = prev * prev;
      const int px = cx + (int)(cosf(ang) * baseR * psc * 118.0f * 1.28f);
      const int py = cy + (int)(sinf(ang) * baseR * psc * 118.0f * 0.92f);
      if (px >= -2 && px <= TFT_WIDTH + 2 && py >= -2 && py <= TFT_HEIGHT + 2) {
        ui->drawLine(px, py, x, y, blend565(bg, col, 170));
      }
    }
    if (x >= 0 && x < TFT_WIDTH && y >= 0 && y < TFT_HEIGHT) {
      ui->drawPixel(x, y, col);
      if (phase > 0.62f) {
        ui->drawPixel(x + 1, y, col);
        ui->drawPixel(x, y + 1, blend565(bg, col, 140));
      }
    }
  }
  ui->fillCircle(cx, cy, 5, blend565(bg, rgb565(110, 200, 255), 130));
  ui->fillCircle(cx, cy, 2, blend565(bg, C_TEXT, 220));
}

// 13 赛博隧道：旋转收缩的霓虹方环向中心无限延伸
static void drawAnimTunnel(uint32_t now) {
  const uint16_t bg = rgb565(5, 3, 16);
  ui->fillScreen(bg);
  const int cx = 80, cy = 64;
  const float t = (float)now * 0.001f;
  ui->fillCircle(cx, cy, 16, rgb565(11, 7, 30));
  ui->fillCircle(cx, cy, 10, rgb565(20, 10, 44));
  for (int s = 0; s < 8; s++) {
    const float a = (float)s * 0.7853982f + t * 0.12f;
    const int x = cx + (int)(cosf(a) * 130.0f);
    const int y = cy + (int)(sinf(a) * 130.0f);
    ui->drawLine(cx, cy, x, y, rgb565(19, 10, 40));
  }
  const int RINGS = 16;
  for (int k = 0; k < RINGS; k++) {
    const float z = fmodf(t * 0.24f + (float)k / (float)RINGS, 1.0f);
    const float size = 4.0f + z * z * 92.0f;
    const float rot = t * 0.55f + z * 1.7f + (float)k * 0.23f;
    uint16_t hue = blend565(rgb565(64, 220, 255), rgb565(255, 80, 190), (uint8_t)(z * 255.0f));
    hue = blend565(hue, rgb565(160, 110, 255),
                   (uint8_t)((sinf((float)k * 1.1f + t * 0.8f) * 0.5f + 0.5f) * 100.0f));
    const uint16_t col = blend565(bg, hue, (uint8_t)(90.0f + z * 160.0f));
    int px[4], py[4];
    for (int c = 0; c < 4; c++) {
      const float a = rot + (float)c * 1.5707963f;
      px[c] = cx + (int)(cosf(a) * size + 0.5f);
      py[c] = cy + (int)(sinf(a) * size * 0.82f + 0.5f);
    }
    for (int c = 0; c < 4; c++) {
      const int n = (c + 1) & 3;
      if (z > 0.28f) ui->drawLine(px[c] + 1, py[c], px[n] + 1, py[n], blend565(bg, col, 110));
      ui->drawLine(px[c], py[c], px[n], py[n], col);
    }
    if (z > 0.55f) {
      for (int c = 0; c < 4; c++) ui->drawPixel(px[c], py[c], blend565(col, C_TEXT, 130));
    }
  }
  ui->fillCircle(cx, cy, 5, blend565(bg, C_CYAN, 130));
  ui->fillCircle(cx, cy, 2, blend565(bg, C_TEXT, 230));
}

// 14 霓虹立方：外层主立方 + 内层反向旋转小立方（3D 线框透视投影）
static void cubeProject(int idx, float ry, float rx, float scale, float persp, int& sx, int& sy) {
  const float x = (idx & 1) ? 1.0f : -1.0f;
  const float y = (idx & 2) ? 1.0f : -1.0f;
  const float z = (idx & 4) ? 1.0f : -1.0f;
  const float x1 = x * cosf(ry) + z * sinf(ry);
  const float z1 = -x * sinf(ry) + z * cosf(ry);
  const float y1 = y * cosf(rx) - z1 * sinf(rx);
  const float z2 = y * sinf(rx) + z1 * cosf(rx);
  const float p = persp / (persp + z2);
  sx = 80 + (int)(x1 * scale * p + 0.5f);
  sy = 64 + (int)(y1 * scale * p + 0.5f);
}

static void drawCubeWire(float ry, float rx, float scale, float persp,
                         uint16_t colA, uint16_t colB, uint16_t bg, float t, bool dots) {
  int vx[8], vy[8];
  for (int i = 0; i < 8; i++) cubeProject(i, ry, rx, scale, persp, vx[i], vy[i]);
  int edge = 0;
  for (int i = 0; i < 8; i++) {
    for (int b = 0; b < 3; b++) {
      if (i & (1 << b)) continue;
      const int j = i | (1 << b);
      const uint16_t hue = blend565(colA, colB,
        (uint8_t)((sinf(t * 0.8f + (float)edge * 0.55f) * 0.5f + 0.5f) * 255.0f));
      const uint16_t col = blend565(bg, hue, 225);
      ui->drawLine(vx[i] + 1, vy[i], vx[j] + 1, vy[j], blend565(bg, col, 105));
      ui->drawLine(vx[i], vy[i], vx[j], vy[j], col);
      edge++;
    }
  }
  if (dots) {
    for (int i = 0; i < 8; i++) {
      ui->fillCircle(vx[i], vy[i], 2, blend565(bg, colA, 150));
      ui->fillCircle(vx[i], vy[i], 1, C_TEXT);
    }
  }
}

static void drawAnimCube(uint32_t now) {
  const uint16_t bg = rgb565(4, 5, 16);
  ui->fillScreen(bg);
  ui->fillCircle(80, 64, 58, rgb565(7, 8, 26));
  ui->fillCircle(80, 64, 40, rgb565(10, 11, 34));
  const float t = (float)now * 0.001f;
  // 背景轨道粒子
  for (int i = 0; i < 26; i++) {
    const float a = (float)i * (6.2831853f / 26.0f) + t * 0.5f;
    const int x = 80 + (int)(cosf(a) * 64.0f);
    const int y = 64 + (int)(sinf(a) * 24.0f);
    ui->drawPixel(x, y, blend565(bg, rgb565(90, 140, 255), 150));
  }
  drawCubeWire(-t * 1.15f + 0.5f, t * 0.85f, 15.5f, 5.0f,
               rgb565(255, 170, 70), rgb565(255, 96, 170), bg, t + 1.7f, false);
  drawCubeWire(t * 0.9f, 0.58f + sinf(t * 0.6f) * 0.24f, 29.0f, 4.8f,
               rgb565(64, 224, 255), rgb565(180, 110, 255), bg, t, true);
}

// 15 心跳脉冲：心电监护仪网格 + 滚动 ECG 波形 + 呼吸心形
static float ecgWaveAt(float p) {
  if (p < 0.10f) return 0.0f;
  if (p < 0.16f) return 4.0f * (p - 0.10f) / 0.06f;          // P 波上升
  if (p < 0.22f) return 4.0f * (0.22f - p) / 0.06f;          // P 波下降
  if (p < 0.26f) return 0.0f;
  if (p < 0.28f) return -3.0f * (p - 0.26f) / 0.02f;         // Q 小凹
  if (p < 0.305f) return -3.0f + 43.0f * (p - 0.28f) / 0.025f;  // R 尖峰
  if (p < 0.33f) return 40.0f - 52.0f * (p - 0.305f) / 0.025f;  // S 回落
  if (p < 0.37f) return -12.0f + 12.0f * (p - 0.33f) / 0.04f;
  if (p < 0.44f) return 0.0f;
  if (p < 0.50f) return 7.0f * (p - 0.44f) / 0.06f;          // T 波上升
  if (p < 0.60f) return 7.0f * (0.60f - p) / 0.10f;          // T 波下降
  return 0.0f;
}

static void drawAnimEcg(uint32_t now) {
  const uint16_t bg = rgb565(2, 10, 12);
  const uint16_t grid = rgb565(7, 28, 30);
  const uint16_t gridHi = rgb565(13, 46, 46);
  ui->fillScreen(bg);
  for (int x = 0; x < TFT_WIDTH; x += 8) ui->fillRect(x, 0, 1, TFT_HEIGHT, ((x % 32) == 0) ? gridHi : grid);
  for (int y = 0; y < TFT_HEIGHT; y += 8) ui->fillRect(0, y, TFT_WIDTH, 1, ((y % 32) == 0) ? gridHi : grid);
  // 顶部状态条
  ui->fillRect(0, 0, TFT_WIDTH, 12, rgb565(3, 16, 18));
  ui->fillRect(0, 11, TFT_WIDTH, 1, rgb565(20, 78, 62));
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(rgb565(80, 150, 130), rgb565(3, 16, 18));
  ui->drawString("HR", 4, 2);
  ui->setTextColor(rgb565(130, 255, 180), rgb565(3, 16, 18));
  ui->drawString("72", 20, 2);
  ui->setTextColor(rgb565(80, 150, 130), rgb565(3, 16, 18));
  ui->drawString("BPM", 38, 2);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(rgb565(100, 220, 200), rgb565(3, 16, 18));
  ui->drawString("SpO2 98%", 155, 2);
  const float t = (float)now * 0.001f;
  // 随心跳脉动的小心形
  const float beat = fmodf(t * 1.2f, 1.0f);
  const bool pulse = beat < 0.15f;
  const uint16_t hc = pulse ? rgb565(255, 96, 126) : rgb565(120, 42, 58);
  const int hx = 11, hy = 23;
  ui->fillCircle(hx - 3, hy, 3, hc);
  ui->fillCircle(hx + 3, hy, 3, hc);
  for (int dy = 0; dy < 5; dy++) {
    const int half = 4 - dy;
    ui->fillRect(hx - half, hy + 2 + dy, half * 2 + 1, 1, hc);
  }
  // 滚动 ECG 波形（约 72 BPM）
  const float scroll = t * 76.8f;
  const int baseY = 72;
  for (int x = 0; x < TFT_WIDTH; x++) {
    const float p = fmodf(((float)x + scroll) / 64.0f, 1.0f);
    const float v = ecgWaveAt(p);
    int y = baseY - (int)(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
    if (y < 14) y = 14;
    if (y > 115) y = 115;
    const uint16_t core = (v > 18.0f) ? rgb565(210, 255, 225) : rgb565(96, 255, 164);
    ui->drawPixel(x, y, core);
    ui->drawPixel(x, y + 1, blend565(bg, rgb565(50, 220, 130), 150));
    ui->drawPixel(x, y - 1, blend565(bg, rgb565(40, 160, 110), 90));
  }
  // 底部导联标识
  ui->setTextDatum(lgfx::textdatum_t::bottom_left);
  ui->setTextColor(rgb565(54, 112, 100), bg);
  ui->drawString("LEAD II", 4, 126);
  ui->setTextDatum(lgfx::textdatum_t::bottom_right);
  ui->drawString("25mm/s", 156, 126);
}

void drawBuiltinAnim(uint32_t now) {
  switch (animPreset) {
    case 1: drawCompileAnim(now, BUILD_LANG_CPP); break;
    case 2: drawAnimWave(now); break;
    case 3: drawAnimStars(now); break;
    case 4: drawAnimBounce(now); break;
    case 5: drawAnimRobotEyes(now); break;
    case 6: drawCompileAnim(now, BUILD_LANG_JS); break;
    case 7: drawCompileAnim(now, BUILD_LANG_PHP); break;
    case 8: drawCompileAnim(now, BUILD_LANG_JAVA); break;
    case 9: drawCompileAnim(now, BUILD_LANG_PY); break;
    case 10: drawAnimAurora(now); break;
    case 11: drawAnimWarp(now); break;
    case 12: drawAnimTunnel(now); break;
    case 13: drawAnimCube(now); break;
    case 14: drawAnimEcg(now); break;
    default: drawAnimRain(now); break;
  }
}


// 把一帧 160×128 RGB565（大端，40KB）画面直推屏幕并叠加弹窗 / 通知浮层
void displayPushAnimFrameFrom(const uint8_t* frame) {
  if (!frame) return;
  // 帧数据是电脑发来的**大端** RGB565 字节流（每个像素 [高字节, 低字节]），
  // ST7735S 的像素流正好也是大端：必须以 swapBytes=false 原样推给屏幕。
  // v5.2 这里误用了 setSwapBytes(true)，会把每个像素的高低字节交换，导致图片 / GIF 颜色错乱。
  tft.setSwapBytes(false);
  const uint32_t t0 = micros();
  tft.pushImage(0, 0, TFT_WIDTH, TFT_HEIGHT, reinterpret_cast<const uint16_t*>(frame));
#if TFT2_ENABLE
  // v5.10.3：跟随主屏时镜像；副屏常驻动画页时也同步推帧（不叠加主屏弹窗 / 通知）
  const bool secondMirror = (!displaySecondActive || secondPage < 0);
  if (secondMirror || secondPage == (int8_t)DPAGE_ANIM) {
    // v5.10.12：副屏颜色校准（未启用时等同于原 setSwapBytes(false) + pushImage）
    secondTonePush(frame);
  }
#endif
  perfNotePush((uint32_t)(micros() - t0));
  // 自定义帧 / GIF 直接推送到屏幕，模式切换弹窗同样叠加显示在帧上
  const uint32_t now = millis();
  drawOverlayToastOn(&tft, now);
  assistantOverlayPush(&tft);
#if TFT2_ENABLE
  // 仅跟随主屏模式在第二块屏叠加弹窗 / 通知浮层；副屏常驻画面保持纯净
  if (!displaySecondActive || secondPage < 0) {
    drawOverlayToastOn(&tft2, now);
    assistantOverlayPush(&tft2);
  }
#endif
}
void displayPushAnimFrame() {
  displayPushAnimFrameFrom(animFrameBuf);
}

void drawAnimPage(uint32_t now) {
  if (animHasFrame && animFrameBuf) {
    displayPushAnimFrame();
    return;
  }
  drawBuiltinAnim(now);
  drawOverlayToast(now);
  uiPush();
}

// ---------- 第 5 页：网络信息（v5.2 双卡片重设计） ----------
void drawNetPage(uint32_t now) {
  drawBackdrop();
  // v5.8.1：去掉空顶栏，两张大卡片从 y=3 开始铺满到底部
  // v5.10.0：网络信息支持 4 套样式（经典卡片 / 信号仪表 / 数据面板 / 极简条带）
  char buf[64];
  const bool conn = (wifiState == WS_CONNECTED);
  const uint16_t wcol = wifiStateColor();
  const int rssi = conn ? WiFi.RSSI() : 0;
  int sig = 0;
  if (conn) {
    if (rssi >= -55) sig = 4;
    else if (rssi >= -65) sig = 3;
    else if (rssi >= -75) sig = 2;
    else if (rssi >= -85) sig = 1;
  }
  const char* q = (rssi >= -60) ? "强" : (rssi >= -75) ? "中" : (rssi >= -85) ? "弱" : "很差";
  const uint16_t qcol = (rssi >= -60) ? C_GREEN : (rssi >= -75) ? C_YELLOW : C_RED;
  char ipStr[20];
  if (conn) {
    const IPAddress ip = WiFi.localIP();
    snprintf(ipStr, sizeof(ipStr), "%u.%u.%u.%u", (unsigned)ip[0], (unsigned)ip[1], (unsigned)ip[2], (unsigned)ip[3]);
  } else strlcpy(ipStr, "--", sizeof(ipStr));
  char ssidStr[40];
  if (wifiSsid.length()) fitUtf8(ssidStr, sizeof(ssidStr), wifiSsid.c_str(), 15, true);
  else strlcpy(ssidStr, "--", sizeof(ssidStr));
  char timeStr[28];
  if (!formatLocalTime("%m-%d %H:%M:%S", timeStr, sizeof(timeStr))) {
    strlcpy(timeStr, conn ? "等待校时" : "未同步", sizeof(timeStr));
  }
  const char* wsrc = "未获取";
  uint16_t wsrcCol = C_DIM;
  if (!wxOn) { wsrc = "已关闭"; }
  else if (weatherInfo.valid && strcmp(weatherInfo.source, "wifi") == 0) { wsrc = "WiFi 在线"; wsrcCol = C_GREEN; }
  else if (weatherInfo.valid && strcmp(weatherInfo.source, "pc") == 0) { wsrc = "电脑推送"; wsrcCol = C_CYAN; }
  char aqiStr[40];
  uint16_t aqiCol = C_DIM;
  if (weatherInfo.valid && weatherInfo.aqi >= 0) {
    const char* grade = aqiGradeCn((int)weatherInfo.aqi, aqiCol);
    if (weatherInfo.pm25 >= 0) snprintf(aqiStr, sizeof(aqiStr), "AQI %d %s PM2.5 %d", (int)weatherInfo.aqi, grade, (int)weatherInfo.pm25);
    else snprintf(aqiStr, sizeof(aqiStr), "AQI %d %s", (int)weatherInfo.aqi, grade);
  } else {
    strlcpy(aqiStr, "--", sizeof(aqiStr));
  }
  const uint16_t sigCol = (sig >= 3) ? C_GREEN : (sig == 2 ? C_YELLOW : (sig == 1 ? C_ORANGE : C_RED));

  if (netStyle == 1) {
    // ===== 样式 1：信号仪表（WiFi 弧线信号 + 网络信息卡 + 底部三行状态） =====
    drawCard(5, 3, 73, 63, C_CARD, blend565(wcol, C_LINE, 150), 7);
    ui->fillCircle(11, 13, 2, wcol);
    snprintf(buf, sizeof(buf), "%s", wifiStateCn());
    drawCn(17, 7, buf, wcol, C_CARD);
    const int cx = 41, cy = 46;
    ui->fillCircle(cx, cy, 3, conn ? sigCol : C_HINT);
    for (int k = 0; k < 4; k++) {
      const int r = 9 + k * 8;
      const uint16_t rc = (k < sig) ? sigCol : rgb565(34, 46, 78);
      for (int a = -140; a <= -40; a += 4) {
        const float ra = (float)a * 0.0174533f;
        ui->drawPixel(cx + (int)(cosf(ra) * r), cy + (int)(sinf(ra) * r), rc);
        ui->drawPixel(cx + (int)(cosf(ra) * (r - 1)), cy + (int)(sinf(ra) * (r - 1)), rc);
      }
    }
    if (conn) snprintf(buf, sizeof(buf), "%ddBm %s", rssi, q);
    else strlcpy(buf, "--", sizeof(buf));
    drawCn(41, 52, buf, conn ? qcol : C_HINT, C_CARD, lgfx::textdatum_t::top_center);

    drawCard(82, 3, 73, 63, C_CARD, blend565(C_CYAN, C_LINE, 150), 7);
    drawCn(88, 7, "网络名称", C_HINT, C_CARD);
    drawCn(88, 21, ssidStr, conn ? C_TEXT : C_DIM, C_CARD);
    ui->fillRect(88, 38, 61, 1, rgb565(30, 42, 74));
    drawCn(88, 42, "IP 地址", C_HINT, C_CARD);
    drawCn(88, 55, ipStr, conn ? C_CYAN : C_DIM, C_CARD);

    drawCard(5, 70, 150, 53, C_CARD, C_LINE, 6);
    drawCn(11, 73, "时间", C_HINT, C_CARD);
    drawCn(44, 73, timeStr, conn ? C_TEXT : C_DIM, C_CARD);
    ui->fillRect(11, 87, 138, 1, rgb565(30, 42, 74));
    drawCn(11, 90, "天气", C_HINT, C_CARD);
    drawCn(44, 90, wsrc, wsrcCol, C_CARD);
    snprintf(buf, sizeof(buf), "%.14s", aqiStr);
    drawCn(150, 90, buf, aqiCol, C_CARD, lgfx::textdatum_t::top_right);
    ui->fillRect(11, 104, 138, 1, rgb565(30, 42, 74));
    drawCn(11, 107, "空气", C_HINT, C_CARD);
    drawCn(44, 107, aqiStr, aqiCol, C_CARD);
    return;
  }
  if (netStyle == 2) {
    // ===== 样式 2：数据面板（2 列 × 3 行磁贴） =====
    auto tile = [&](int x, int y, int w, int h, const char* label, const char* val, uint16_t vcol, uint16_t accent) {
      drawCard(x, y, w, h, C_CARD, blend565(accent, C_LINE, 160), 6);
      ui->fillRoundRect(x + 4, y + 5, 2, 9, 1, accent);
      drawCn(x + 10, y + 3, label, C_HINT, C_CARD);
      char vb[40];
      fitUtf8(vb, sizeof(vb), val, 11, false);
      drawCn(x + 10, y + 19, vb, vcol, C_CARD);
      (void)h;
    };
    if (conn) snprintf(buf, sizeof(buf), "%s %ddBm", wifiStateCn(), rssi);
    else strlcpy(buf, wifiStateCn(), sizeof(buf));
    tile(5, 3, 73, 35, "WiFi 状态", buf, wcol, wcol);
    if (conn) snprintf(buf, sizeof(buf), "%d/4 %s", sig, q);
    else strlcpy(buf, "--", sizeof(buf));
    tile(82, 3, 73, 35, "信号强度", buf, sigCol, sigCol);
    tile(5, 42, 73, 35, "IP 地址", ipStr, conn ? C_CYAN : C_DIM, C_CYAN);
    tile(82, 42, 73, 35, "网络名称", ssidStr, conn ? C_TEXT : C_DIM, C_BLUE);
    tile(5, 81, 73, 35, "当前时间", timeStr, conn ? C_TEXT : C_DIM, C_PURPLE);
    tile(82, 81, 73, 35, "天气来源", wsrc, wsrcCol, wsrcCol);
    return;
  }
  if (netStyle == 3) {
    // ===== 样式 3：极简条带（5 条横向数据带） =====
    int y = 3;
    auto strip = [&](uint16_t col, const char* label, const char* val) {
      ui->fillRoundRect(5, y, 150, 17, 5, C_CARD);
      ui->drawRoundRect(5, y, 150, 17, 5, blend565(col, C_LINE, 170));
      ui->fillRoundRect(5, y + 2, 3, 13, 1, col);
      drawCn(13, y + 2, label, C_HINT, C_CARD);
      char vb[40];
      fitUtf8(vb, sizeof(vb), val, 13, false);
      drawCn(150, y + 2, vb, col, C_CARD, lgfx::textdatum_t::top_right);
      y += 19;
    };
    if (conn) snprintf(buf, sizeof(buf), "%s %ddBm %s", wifiStateCn(), rssi, q);
    else strlcpy(buf, wifiStateCn(), sizeof(buf));
    strip(conn ? qcol : wcol, "WiFi", buf);
    strip(C_BLUE, "网络", ssidStr);
    strip(C_CYAN, "地址", ipStr);
    strip(C_PURPLE, "时间", timeStr);
    strip(wsrcCol, "天气", wsrc);
    strip(aqiCol, "空气", aqiStr);
    return;
  }

  // ===== 样式 0（默认）：经典双卡片 =====
  // 卡片 1：WiFi 状态 / 信号 / 名称 / IP
  drawCard(5, 3, 150, 57);
  ui->fillCircle(13, 13, 3, wcol);
  snprintf(buf, sizeof(buf), "WiFi %s", wifiStateCn());
  drawCn(20, 7, buf, wcol, C_CARD);
  if (conn) {
    snprintf(buf, sizeof(buf), "%ddBm %s", rssi, q);
    drawCn(150, 7, buf, qcol, C_CARD, lgfx::textdatum_t::top_right);
  } else {
    drawCn(150, 7, "--", C_HINT, C_CARD, lgfx::textdatum_t::top_right);
  }

  drawCn(11, 24, "名称", C_HINT, C_CARD);
  drawCn(43, 24, ssidStr, conn ? C_TEXT : C_DIM, C_CARD);

  drawCn(11, 41, "地址", C_HINT, C_CARD);
  drawCn(43, 41, ipStr, conn ? C_CYAN : C_DIM, C_CARD);

  // 卡片 2：本地时间 / 天气来源 / 空气质量
  drawCard(5, 63, 150, 62);
  drawCn(11, 67, "时间", C_HINT, C_CARD);
  drawCn(43, 67, timeStr, conn ? C_TEXT : C_DIM, C_CARD);
  ui->fillRect(11, 82, 138, 1, rgb565(30, 42, 74));

  drawCn(11, 86, "天气", C_HINT, C_CARD);
  drawCn(43, 86, wsrc, wsrcCol, C_CARD);
  ui->fillRect(11, 101, 138, 1, rgb565(30, 42, 74));

  drawCn(11, 105, "空气", C_HINT, C_CARD);
  drawCn(43, 105, aqiStr, aqiCol, C_CARD);

}

// ---------- 第 6 页（v5.1）：游戏模式（仅手柄模式）— DiRT Rally 2.0 UDP 遥测仪表 / 等待启动动画 ----------
static bool gameTelemetryFresh(uint32_t now) {
  return gameHasTelemetry && (uint32_t)(now - gameLastPacketAt) <= GAME_TELEMETRY_TIMEOUT_MS;
}

// 等待游戏启动的 2.5D 透视公路 + 车尾（参考桌面项目「尘埃拉力显示档位和速度」的等待动画，适配 160x128 横屏）
static void gameDrawCarRear(int cx, int cy) {
  const uint16_t c_tire  = rgb565(46, 52, 66);
  const uint16_t c_body  = rgb565(220, 44, 48);
  const uint16_t c_bodyD = rgb565(120, 20, 26);
  const uint16_t c_glass = rgb565(52, 190, 240);
  const uint16_t c_white = rgb565(240, 244, 252);
  const uint16_t c_amber = rgb565(255, 176, 48);
  const uint16_t c_dark  = rgb565(18, 20, 28);

  // 1. 轮胎（左右两侧）
  ui->fillRect(cx - 32, cy + 8, 10, 16, c_tire);
  ui->fillRect(cx + 22, cy + 8, 10, 16, c_tire);
  // 2. 宽体车身与尾部扩散器
  ui->fillRect(cx - 28, cy + 4, 56, 18, c_body);
  ui->fillRect(cx - 24, cy + 18, 48, 6, c_bodyD);
  // 3. 驾驶舱与挡风玻璃
  ui->fillTriangle(cx - 20, cy + 4, cx - 14, cy - 12, cx + 14, cy - 12, c_glass);
  ui->fillTriangle(cx - 20, cy + 4, cx + 14, cy - 12, cx + 20, cy + 4, c_glass);
  // 4. 大型竞技尾翼
  ui->fillRect(cx - 26, cy - 16, 52, 4, c_white);
  ui->fillRect(cx - 16, cy - 12, 4, 8, c_tire);
  ui->fillRect(cx + 12, cy - 12, 4, 8, c_tire);
  // 5. LED 尾灯与车牌
  ui->fillRect(cx - 24, cy + 5, 17, 5, c_dark);
  ui->fillRect(cx + 7, cy + 5, 17, 5, c_dark);
  ui->fillRect(cx - 22, cy + 7, 13, 2, c_white);
  ui->fillRect(cx + 9, cy + 7, 13, 2, c_white);
  ui->fillRect(cx - 7, cy + 11, 14, 6, c_white);
  ui->fillRect(cx - 5, cy + 12, 10, 4, c_amber);
  // 6. 尾部双边排气管
  ui->drawCircle(cx - 14, cy + 21, 2, c_white);
  ui->drawCircle(cx + 14, cy + 21, 2, c_white);
}

// 游戏等待页顶部状态条：有实际游戏状态文字（不是空标题栏）
static void drawGameTopBar(uint16_t accent) {
  ui->fillRect(0, 0, TFT_WIDTH, 18, C_HEADER);
  for (int x = 0; x < TFT_WIDTH; x += 8) {
    const int w = (x + 8 <= TFT_WIDTH) ? 8 : TFT_WIDTH - x;
    ui->fillRect(x, 16, w, 2, blend565(accent, C_HEADER, (uint8_t)(x * 235 / (TFT_WIDTH - 1))));
  }
}

static void drawGameWaiting(uint32_t now) {
  const uint16_t c_lane  = rgb565(255, 200, 60);
  const uint16_t c_railR = rgb565(240, 76, 96);
  const uint16_t c_railW = rgb565(238, 244, 255);
  const int horizon = 58;
  const bool wifiOk = (wifiState == WS_CONNECTED);

  drawBackdrop();
  drawGameTopBar(C_ORANGE);

  // 顶栏状态行（游戏数据 + 连接状态；页面标题已改为切页弹窗）
  {
    const int dots = (int)((now / 360UL) & 3U);
    char hs[48];
    if (wifiOk) {
      strlcpy(hs, "DiRT 2.0 等待数据", sizeof(hs));
      for (int i = 0; i < dots; i++) strlcat(hs, ".", sizeof(hs));
    } else {
      strlcpy(hs, "DiRT 2.0 WiFi 未连接", sizeof(hs));
    }
    drawCn(8, 3, hs, wifiOk ? C_YELLOW : C_ORANGE, C_HEADER);
    const uint8_t pulse = (uint8_t)((now / 70UL) & 0x3FU);
    ui->fillCircle(152, 9, 3, blend565(C_HEADER, wifiOk ? C_GREEN : C_RED, (uint8_t)(120 + pulse)));
    ui->fillCircle(152, 9, 2, wifiOk ? C_GREEN : C_RED);
  }

  // 夜空渐变 + 闪烁星点
  const uint16_t skyTop = rgb565(7, 11, 32);
  const uint16_t skyHor = rgb565(88, 54, 106);
  for (int y = 18; y < horizon; y += 4) {
    ui->fillRect(0, y, TFT_WIDTH, 4, blend565(skyTop, skyHor, (uint8_t)((y - 18) * 255 / (horizon - 18))));
  }
  for (int i = 0; i < 26; i++) {
    const int sx = (i * 37 + 11) % TFT_WIDTH;
    const int sy = 19 + (i * 13 + 3) % (horizon - 25);
    const uint32_t ph = (now / 85U + (uint32_t)i * 37U) % 100U;
    const uint16_t sc = (ph < 55U) ? rgb565(224, 236, 255) : rgb565(88, 100, 142);
    ui->drawPixel(sx, sy, sc);
  }
  // 远山剪影
  for (int x = 0; x < TFT_WIDTH; x++) {
    const float fx = (float)x;
    const int mh = (int)(sinf(fx * 0.055f + 1.1f) * 5.0f + sinf(fx * 0.13f) * 2.5f + sinf(fx * 0.26f) * 1.2f);
    int my = horizon - 5 + mh;
    if (my < 22) my = 22;
    if (my > horizon) my = horizon;
    ui->fillRect(x, my, 1, horizon - my, rgb565(18, 16, 38));
  }
  // 地平线霓虹光带
  for (int x = 0; x < TFT_WIDTH; x += 8) {
    const int w = (x + 8 <= TFT_WIDTH) ? 8 : TFT_WIDTH - x;
    ui->fillRect(x, horizon - 1, w, 2, blend565(C_CYAN, C_PURPLE, (uint8_t)(x * 255 / (TFT_WIDTH - 1))));
  }

  // 拉力赛起步灯架（5 盏红灯依次点亮 → 全绿 → 熄灭循环）
  {
    const uint32_t phase = (now / 300UL) % 9UL;   // 0..4 红灯 1..5；5..6 绿灯；7..8 熄灭
    ui->fillRect(54, 33, 2, horizon - 33, rgb565(34, 38, 58));
    ui->fillRect(104, 33, 2, horizon - 33, rgb565(34, 38, 58));
    ui->fillRoundRect(48, 28, 64, 5, 2, rgb565(34, 38, 58));
    for (int i = 0; i < 5; i++) {
      const int lx = 56 + i * 12;
      ui->fillRoundRect(lx - 5, 32, 10, 9, 2, rgb565(10, 12, 22));
      uint16_t lc;
      bool on = false;
      if (phase < 5UL) {
        on = ((uint32_t)i <= phase);
        lc = on ? rgb565(255, 64, 64) : rgb565(52, 22, 28);
      } else if (phase < 7UL) {
        on = true;
        lc = rgb565(64, 255, 140);
      } else {
        lc = rgb565(42, 22, 26);
      }
      if (on) ui->fillCircle(lx, 36, 5, blend565(skyHor, lc, 110));
      ui->fillCircle(lx, 36, 3, lc);
      if (on) ui->drawPixel(lx - 1, 35, C_TEXT);
    }
  }

  // 透视路面
  ui->fillTriangle(TFT_WIDTH / 2, horizon, -24, TFT_HEIGHT, TFT_WIDTH + 24, TFT_HEIGHT, rgb565(16, 18, 30));
  ui->drawLine(TFT_WIDTH / 2, horizon, -24, TFT_HEIGHT, blend565(C_CYAN, C_BG, 160));
  ui->drawLine(TFT_WIDTH / 2, horizon, TFT_WIDTH + 24, TFT_HEIGHT, blend565(C_PURPLE, C_BG, 160));

  // 车道虚线 + 红白护栏（随 gameRoadOffset 透视滚动）
  const float roadOff = gameRoadOffset;
  for (int i = 0; i < 6; i++) {
    const float z = (float)i * 20.0f + roadOff;
    if (z <= 0.0f) continue;
    const float scale = 60.0f / (z + 10.0f);
    const int pY = horizon + (int)(scale * 20.0f);
    if (pY >= TFT_HEIGHT - 2) continue;
    int lw = (int)(scale * 2.4f); if (lw < 1) lw = 1;
    int lh = (int)(scale * 3.4f); if (lh < 1) lh = 1;
    ui->fillRect(TFT_WIDTH / 2 - lw / 2, pY, lw, lh, c_lane);
    int rw = (int)(scale * 3.2f); if (rw < 1) rw = 1;
    int rh = (int)(scale * 2.2f); if (rh < 1) rh = 1;
    const int railL = TFT_WIDTH / 2 - (int)(scale * 35.0f);
    const int railR = TFT_WIDTH / 2 + (int)(scale * 35.0f);
    const uint16_t rc = (i % 2 == 0) ? c_railR : c_railW;
    ui->fillRect(railL, pY, rw, rh, rc);
    ui->fillRect(railR, pY, rw, rh, rc);
  }

  // 迎面飞来的尘土 / 速度粒子
  for (int i = 0; i < 12; i++) {
    const uint32_t h = (uint32_t)(i + 5) * 2654435761u;
    const float ph = fmodf((float)(now % 5000UL) / 5000.0f + (float)((h >> 8) & 0xFFu) / 255.0f, 1.0f);
    const float spread = ((float)((h >> 16) % 101u) - 50.0f) * 0.012f;
    const int py = horizon + 8 + (int)(ph * ph * 62.0f);
    const int px = TFT_WIDTH / 2 + (int)(spread * (float)(py - horizon) * 1.5f);
    if (px < 2 || px > TFT_WIDTH - 2 || py > TFT_HEIGHT - 4) continue;
    const uint8_t br = (uint8_t)(160 - ph * 120.0f);
    ui->drawLine(px, py, px + (spread > 0 ? 1 : -1), py + 2, blend565(rgb565(30, 26, 38), C_YELLOW, br));
  }

  // 宽体赛车车尾（引擎震动 + 尾灯闪烁 + 排气管雾气）
  const int vib = ((now / 70U) & 1U) ? 1 : 0;
  const int cyCar = 94 + vib;
  // 尾灯向地面投射的红光
  const uint8_t tailGlow = (uint8_t)(((now / 90U) & 1U) ? 130 : 80);
  ui->fillCircle(TFT_WIDTH / 2 - 18, cyCar + 14, 9, blend565(rgb565(16, 18, 30), rgb565(255, 60, 60), tailGlow));
  ui->fillCircle(TFT_WIDTH / 2 + 18, cyCar + 14, 9, blend565(rgb565(16, 18, 30), rgb565(255, 60, 60), tailGlow));
  gameDrawCarRear(TFT_WIDTH / 2, cyCar);
  // 排气管雾气
  for (int i = 0; i < 4; i++) {
    const float ph = fmodf((float)now * 0.0018f + (float)i * 0.25f, 1.0f);
    const int side = (i & 1) ? 1 : -1;
    const int px = TFT_WIDTH / 2 + side * 14 + (int)(sinf(ph * 5.0f + (float)i) * 3.0f);
    const int py = cyCar + 22 - (int)(ph * 15.0f);
    const uint16_t pc = blend565(rgb565(16, 18, 30), rgb565(170, 176, 196), (uint8_t)(120 - ph * 100.0f));
    ui->fillCircle(px, py, 2 + (int)(ph * 2.0f), pc);
  }
}

// DiRT Rally 2.0 仪表盘：RPM 条 / 大字档位 / 大字时速 / 刹车 & 油门条
// trans = 0..1：刚切到仪表盘时的划入进度（RPM 条随进度从 0 扫到当前值）
static void drawGameDashboard(uint32_t now, float trans) {
  // 数据清洗（NaN / 越界都按 0 处理）
  float throttle = gameTelemetry.throttle;
  float brake = gameTelemetry.brake;
  throttle = (throttle > 0.0f) ? (throttle < 1.0f ? throttle : 1.0f) : 0.0f;
  brake    = (brake > 0.0f) ? (brake < 1.0f ? brake : 1.0f) : 0.0f;
  const int brakePct = (int)(brake * 100.0f + 0.5f);
  const int throttlePct = (int)(throttle * 100.0f + 0.5f);

  float speedF = gameTelemetry.speed;
  speedF = (speedF > 0.0f) ? speedF : 0.0f;
  int speedKmh = (int)(speedF * 3.6f);     // m/s -> km/h
  if (speedKmh < 0) speedKmh = 0;
  if (speedKmh > 999) speedKmh = 999;

  // 档位解析（与桌面项目一致：<0 = R 倒档，0 = N 空档，正数直出）
  const int rawGear = (int)gameTelemetry.gear;
  char gearStr[4];
  if (rawGear < 0) strcpy(gearStr, "R");
  else if (rawGear == 0) strcpy(gearStr, "N");
  else { snprintf(gearStr, sizeof(gearStr), "%d", rawGear); if (rawGear > 9) strcpy(gearStr, "9"); }

  // 换档闪烁：档位文字短暂变成黄色
  static char lastGear[4] = "";
  static uint32_t gearFlashUntil = 0;
  if (strcmp(gearStr, lastGear) != 0) {
    strlcpy(lastGear, gearStr, sizeof(lastGear));
    gearFlashUntil = now + 160UL;
  }
  const bool gearFlash = ((int32_t)(gearFlashUntil - now) > 0);

  // RPM：rpm * 10 映射到 0..8000，颜色随转速 绿 -> 黄 -> 红
  float curRpm = gameTelemetry.rpm * 10.0f;
  if (!(curRpm >= 0.0f)) curRpm = 0.0f;
  if (curRpm > 8000.0f) curRpm = 8000.0f;
  if (trans < 1.0f) curRpm *= trans;
  const int rpmPct = (int)((curRpm * 100.0f) / 8000.0f + 0.5f);
  uint16_t rpmCol = C_GREEN;
  if (curRpm > 7000.0f) rpmCol = C_RED;
  else if (curRpm > 5500.0f) rpmCol = C_YELLOW;

  drawBackdrop();
  // v5.8.1：去掉空顶栏，仪表从 y=3 开始铺满全屏
  // v5.10.0：每款游戏 3 套仪表样式 + 参数独立显隐（gameStyle / gameVis，由游戏设置页维护）
  const uint8_t gStyle = gameStyle[0];
  if (gStyle == 1) {
    // ===== 样式 1：大字聚焦（档位徽章 + 巨幅车速 + 弧形转速条 + 两侧竖条踏板） =====
    if (gameShow(0, 1)) {
      ui->fillRoundRect(6, 7, 40, 34, 7, C_CARD);
      ui->drawRoundRect(6, 7, 40, 34, 7, gearFlash ? C_YELLOW : blend565(C_PURPLE, C_LINE, 150));
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(4.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(gearFlash ? C_YELLOW : (rawGear < 0 ? C_ORANGE : C_TEXT), C_CARD);
      ui->drawString(gearStr, 26, 25);
      ui->setTextSize(1.0f);
    }
    if (gameShow(0, 0)) {
      char sp[8];
      snprintf(sp, sizeof(sp), "%d", speedKmh);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(5.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_right);
      ui->setTextColor(C_YELLOW, backdropColorAt(32));
      ui->drawString(sp, 152, 30);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_right);
      ui->setTextColor(C_CYAN, backdropColorAt(52));
      ui->drawString("km/h", 152, 50);
    }
    if (gameShow(0, 2)) {
      drawBar(10, 62, 140, 8, rpmPct, rpmCol, C_PANEL2);
      ui->drawRoundRect(10, 62, 140, 8, 4, C_LINE);
    }
    if (gameShow(0, 3)) {
      const int bh = 34;
      const int fb = (bh * brakePct) / 100;
      const int ft = (bh * throttlePct) / 100;
      ui->fillRoundRect(8, 82, 16, bh, 4, C_PANEL2);
      if (fb > 0) ui->fillRoundRect(8, 82 + bh - fb, 16, fb, 4, C_RED);
      ui->fillRoundRect(136, 82, 16, bh, 4, C_PANEL2);
      if (ft > 0) ui->fillRoundRect(136, 82 + bh - ft, 16, ft, 4, C_GREEN);
      char pbuf[12];
      drawCn(30, 86, "刹车", C_HINT, backdropColorAt(90));
      snprintf(pbuf, sizeof(pbuf), "%d%%", brakePct);
      drawCn(30, 102, pbuf, C_RED, backdropColorAt(106));
      drawCn(130, 86, "油门", C_HINT, backdropColorAt(90), lgfx::textdatum_t::top_right);
      snprintf(pbuf, sizeof(pbuf), "%d%%", throttlePct);
      drawCn(130, 102, pbuf, C_GREEN, backdropColorAt(106), lgfx::textdatum_t::top_right);
    }
    return;
  }
  if (gStyle == 2) {
    // ===== 样式 2：赛博条带（4 条横向数据带，按显隐自动堆叠） =====
    int y = 4;
    auto strip = [&](uint16_t col, const char* label, const char* val, int pct) {
      ui->fillRoundRect(6, y, 148, 26, 5, C_CARD);
      ui->drawRoundRect(6, y, 148, 26, 5, blend565(col, C_LINE, 150));
      ui->fillRoundRect(6, y + 3, 3, 20, 1, col);
      drawCn(14, y + 2, label, C_HINT, C_CARD);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(2.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_right);
      ui->setTextColor(col, C_CARD);
      ui->drawString(val, 150, y + 3);
      ui->setTextSize(1.0f);
      if (pct >= 0) drawBar(14, y + 19, 134, 4, pct, col, C_PANEL2);
      y += 30;
    };
    char vb[18];
    if (gameShow(0, 0)) { snprintf(vb, sizeof(vb), "%d km/h", speedKmh); strip(C_YELLOW, "车速", vb, -1); }
    if (gameShow(0, 1)) { strip(C_PURPLE, "档位", gearStr, -1); }
    if (gameShow(0, 2)) { snprintf(vb, sizeof(vb), "%d%%", rpmPct); strip(rpmCol, "转速", vb, rpmPct); }
    if (gameShow(0, 3)) { snprintf(vb, sizeof(vb), "%d/%d%%", brakePct, throttlePct); strip(C_GREEN, "刹车/油门", vb, throttlePct); }
    (void)now;
    return;
  }

  // RPM 进度条（圆角渐变条 + 5500 / 7000 刻度）
  if (gameShow(0, 2)) {
    drawBar(6, 3, 148, 9, rpmPct, rpmCol, C_PANEL2);
    ui->drawRoundRect(6, 3, 148, 9, 4, C_LINE);
    ui->drawFastVLine(6 + (148 * 5500) / 8000, 3, 9, blend565(C_LINE, C_TEXT, 90));
    ui->drawFastVLine(6 + (148 * 7000) / 8000, 3, 9, blend565(C_RED, C_TEXT, 70));
  }

  // 档位卡片（左中，换档时边框与文字一起闪烁）
  if (gameShow(0, 1)) {
  drawCard(6, 15, 66, 69, C_CARD, gearFlash ? C_YELLOW : blend565(C_PURPLE, C_LINE, 150), 7);
  if (gearFlash) ui->fillRoundRect(8, 16, 62, 2, 1, C_YELLOW);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(6.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(gearFlash ? C_YELLOW : (rawGear < 0 ? C_ORANGE : C_TEXT), C_CARD);
  ui->drawString(gearStr, 39, 45);
  ui->setTextSize(1.0f);
  drawCn(39, 77, "档位", C_HINT, C_CARD, lgfx::textdatum_t::middle_center);
  }

  // 时速卡片（右中）
  if (gameShow(0, 0)) {
  drawCard(76, 15, 78, 69, C_CARD, blend565(C_CYAN, C_LINE, 150), 7);
  char speedStr[8];
  snprintf(speedStr, sizeof(speedStr), "%d", speedKmh);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(4.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_right);
  ui->setTextColor(C_YELLOW, C_CARD);
  ui->drawString(speedStr, 148, 46);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_right);
  ui->setTextColor(C_CYAN, C_CARD);
  ui->drawString("km/h", 148, 75);
  }

  // 刹车（红，左） / 油门（绿，右）卡片
  if (gameShow(0, 3)) {
  drawCard(6, 89, 72, 36, C_CARD, blend565(C_RED, C_LINE, 150), 6);
  drawCard(82, 89, 72, 36, C_CARD, blend565(C_GREEN, C_LINE, 150), 6);
  drawCn(11, 92, "刹车", C_DIM, C_CARD);
  char pbuf[8];
  snprintf(pbuf, sizeof(pbuf), "%d%%", brakePct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_RED, C_CARD);
  ui->drawString(pbuf, 73, 94);
  drawBar(11, 110, 62, 8, brakePct, C_RED);

  drawCn(87, 92, "油门", C_DIM, C_CARD);
  snprintf(pbuf, sizeof(pbuf), "%d%%", throttlePct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_GREEN, C_CARD);
  ui->drawString(pbuf, 149, 94);
  drawBar(87, 110, 62, 8, throttlePct, C_GREEN);
  }
}

// ---------- v5.3 游戏中心：欧卡2 (ETS2) 与 CS2 遥测来自 pc-agent（UDP 20779） ----------
static bool ets2TelemetryFresh(uint32_t now) {
  return ets2HasTelemetry && (uint32_t)(now - ets2LastPacketAt) <= GAME_ETS2_TIMEOUT_MS;
}

static bool cs2TelemetryFresh(uint32_t now) {
  return cs2HasTelemetry && (uint32_t)(now - cs2LastPacketAt) <= GAME_CS2_TIMEOUT_MS;
}

bool gameSelTelemetryFresh(uint8_t sel, uint32_t now) {
  if (sel == GAME_SEL_ETS2) return ets2TelemetryFresh(now);
  if (sel == GAME_SEL_CS2)  return cs2TelemetryFresh(now);
  return gameTelemetryFresh(now);
}

static const char* gameSelKeyName(int sel) {
  switch (sel) {
    case GAME_SEL_ETS2: return "ets2";
    case GAME_SEL_CS2:  return "cs2";
    default:            return "dirt";
  }
}

static const char* gameSelTitle(int sel) {
  switch (sel) {
    case GAME_SEL_ETS2: return "欧卡2";
    case GAME_SEL_CS2:  return "CS2";
    default:            return "DiRT 2.0";
  }
}

// 欧卡2 等待动画（v5.8）：夜间高速 + 城市天际线 + 路灯 + 厢式货车尾部（双闪危险灯 + 排烟）
static void drawEts2Waiting(uint32_t now) {
  const int horizon = 56;
  const bool wifiOk = (wifiState == WS_CONNECTED);
  const bool bridgeOk = ets2BridgeAt && (uint32_t)(now - ets2BridgeAt) <= GAME_BRIDGE_TIMEOUT_MS;
  drawBackdrop();
  drawGameTopBar(C_SKY);

  // 顶栏状态行
  {
    const int dots = (int)((now / 360UL) & 3U);
    char hs[48];
    if (wifiOk) {
      strlcpy(hs, "欧卡2 等待数据", sizeof(hs));
      for (int i = 0; i < dots; i++) strlcat(hs, ".", sizeof(hs));
    } else {
      strlcpy(hs, "欧卡2 WiFi 未连接", sizeof(hs));
    }
    drawCn(8, 3, hs, wifiOk ? C_YELLOW : C_ORANGE, C_HEADER);
    const uint8_t pulse = (uint8_t)((now / 70UL) & 0x3FU);
    const uint16_t sc = !wifiOk ? C_RED : (bridgeOk ? C_GREEN : C_YELLOW);
    ui->fillCircle(152, 9, 3, blend565(C_HEADER, sc, (uint8_t)(120 + pulse)));
    ui->fillCircle(152, 9, 2, sc);
  }

  // 夜空渐变 + 星点 + 月牙
  const uint16_t skyTop = rgb565(6, 12, 32);
  const uint16_t skyHor = rgb565(58, 86, 132);
  for (int y = 18; y < horizon; y += 4) {
    ui->fillRect(0, y, TFT_WIDTH, 4, blend565(skyTop, skyHor, (uint8_t)((y - 18) * 255 / (horizon - 18))));
  }
  for (int i = 0; i < 22; i++) {
    const int sx = (i * 41 + 7) % TFT_WIDTH;
    const int sy = 19 + (i * 11 + 5) % (horizon - 26);
    const uint32_t ph = (now / 95U + (uint32_t)i * 29U) % 100U;
    ui->drawPixel(sx, sy, (ph < 50U) ? rgb565(220, 234, 255) : rgb565(80, 98, 138));
  }
  const uint16_t moonBg = blend565(skyTop, skyHor, (uint8_t)((30 - 18) * 255 / (horizon - 18)));
  ui->fillCircle(134, 31, 8, rgb565(236, 240, 255));
  ui->fillCircle(138, 28, 7, moonBg);

  // 远处城市天际线 + 零星窗灯
  {
    const int bx[] = {2, 15, 27, 40, 55, 70, 86, 101, 118, 132, 145};
    const int bw[] = {11, 10, 12, 13, 9, 12, 11, 13, 10, 12, 10};
    const int bh[] = {9, 15, 11, 18, 8, 13, 10, 16, 9, 12, 8};
    for (int i = 0; i < 11; i++) {
      const int top = horizon - bh[i];
      ui->fillRect(bx[i], top, bw[i], bh[i], rgb565(10, 16, 34));
      for (int k = 0; k < 3; k++) {
        const uint32_t h = (uint32_t)(i * 17 + k * 31 + 5) * 2654435761u;
        if ((h >> 12) & 1u) {
          const int wx = bx[i] + 2 + (int)((h >> 8) % (uint32_t)(bw[i] - 4));
          const int wy = top + 2 + (int)((h >> 16) % (uint32_t)(bh[i] - 4 > 0 ? bh[i] - 4 : 1));
          const bool tw = ((now / 700UL + (uint32_t)i + (uint32_t)k) & 1U) != 0;
          ui->drawPixel(wx, wy, tw ? rgb565(255, 214, 120) : rgb565(130, 100, 70));
        }
      }
    }
  }
  for (int x = 0; x < TFT_WIDTH; x += 8) {
    const int w = (x + 8 <= TFT_WIDTH) ? 8 : TFT_WIDTH - x;
    ui->fillRect(x, horizon - 1, w, 2, blend565(C_CYAN, rgb565(255, 170, 90), (uint8_t)(x * 255 / (TFT_WIDTH - 1))));
  }

  // 透视路面
  ui->fillTriangle(TFT_WIDTH / 2, horizon, -24, TFT_HEIGHT, TFT_WIDTH + 24, TFT_HEIGHT, rgb565(14, 18, 30));
  ui->drawLine(TFT_WIDTH / 2, horizon, -24, TFT_HEIGHT, blend565(C_CYAN, C_BG, 150));
  ui->drawLine(TFT_WIDTH / 2, horizon, TFT_WIDTH + 24, TFT_HEIGHT, blend565(C_CYAN, C_BG, 150));

  // 透视线：车道虚线 + 反光柱 + 两侧路灯
  const float scroll = fmodf((float)now * 0.045f, 20.0f);
  for (int i = 0; i < 6; i++) {
    const float z = (float)i * 20.0f + (20.0f - scroll);
    if (z <= 0.0f) continue;
    const float scale = 60.0f / (z + 10.0f);
    const int pY = horizon + (int)(scale * 20.0f);
    if (pY >= TFT_HEIGHT - 2) continue;
    int lw = (int)(scale * 2.2f); if (lw < 1) lw = 1;
    int lh = (int)(scale * 3.0f); if (lh < 1) lh = 1;
    ui->fillRect(TFT_WIDTH / 2 - lw / 2, pY, lw, lh, C_YELLOW);
    const int postL = TFT_WIDTH / 2 - (int)(scale * 38.0f);
    const int postR = TFT_WIDTH / 2 + (int)(scale * 38.0f);
    ui->fillRect(postL, pY, 2, lh + 1, (i & 1) ? C_CYAN : C_TEXT);
    ui->fillRect(postR, pY, 2, lh + 1, (i & 1) ? C_TEXT : C_CYAN);
    // 路灯（隔一组深度出现，灯头随透视变大）
    if ((i & 1) == 0 && scale < 2.2f) {
      const int poleH = (int)(scale * 26.0f) + 4;
      const int lampR = 1 + (int)(scale * 0.9f);
      const int lx1 = postL - 3, lx2 = postR + 4, ly = pY - poleH;
      ui->drawLine(lx1, pY, lx1, ly, rgb565(70, 88, 120));
      ui->drawLine(lx2, pY, lx2, ly, rgb565(70, 88, 120));
      ui->drawLine(lx1, ly, lx1 + (int)(scale * 5.0f), ly, rgb565(70, 88, 120));
      ui->drawLine(lx2, ly, lx2 - (int)(scale * 5.0f), ly, rgb565(70, 88, 120));
      const int hx1 = lx1 + (int)(scale * 5.0f), hx2 = lx2 - (int)(scale * 5.0f);
      ui->fillCircle(hx1, ly + 1, lampR + 2, blend565(rgb565(16, 22, 40), C_YELLOW, 80));
      ui->fillCircle(hx2, ly + 1, lampR + 2, blend565(rgb565(16, 22, 40), C_YELLOW, 80));
      ui->fillCircle(hx1, ly + 1, lampR, C_YELLOW);
      ui->fillCircle(hx2, ly + 1, lampR, C_YELLOW);
    }
  }

  // 厢式货车尾部（悬挂轻微起伏 + 双闪危险灯 + 排烟）
  const int cx = TFT_WIDTH / 2;
  const int bob = (int)(sinf((float)now * 0.0075f) * 1.1f + 0.5f);
  // 车底阴影
  ui->fillRoundRect(cx - 42, 106, 84, 9, 4, rgb565(5, 8, 18));
  // 轮胎
  ui->fillRoundRect(cx - 36, 99 + bob, 13, 15, 3, rgb565(20, 24, 36));
  ui->fillRoundRect(cx + 23, 99 + bob, 13, 15, 3, rgb565(20, 24, 36));
  ui->fillCircle(cx - 28, 108 + bob, 3, rgb565(76, 86, 108));
  ui->fillCircle(cx + 31, 108 + bob, 3, rgb565(76, 86, 108));
  // 驾驶室顶部 + 导流罩
  ui->fillRoundRect(cx - 22, 58 + bob, 44, 10, 4, rgb565(34, 110, 200));
  ui->fillRoundRect(cx - 14, 53 + bob, 28, 8, 3, rgb565(26, 82, 158));
  // 货厢主体
  ui->fillRoundRect(cx - 37, 65 + bob, 74, 40, 4, rgb565(208, 218, 236));
  ui->fillRoundRect(cx - 37, 65 + bob, 74, 6, 3, C_RED);
  ui->fillRect(cx - 37, 76 + bob, 74, 3, C_CYAN);
  ui->drawFastVLine(cx, 72 + bob, 29, rgb565(156, 168, 190));
  ui->fillRect(cx - 28, 82 + bob, 15, 8, rgb565(180, 192, 212));
  ui->fillRect(cx + 13, 82 + bob, 15, 8, rgb565(180, 192, 212));
  ui->fillRect(cx - 37, 96 + bob, 74, 3, rgb565(120, 132, 154));
  // 保险杠 + 挡泥板 + 尾灯
  ui->fillRoundRect(cx - 38, 100 + bob, 76, 6, 2, rgb565(38, 44, 64));
  ui->fillRect(cx - 34, 105 + bob, 11, 8, rgb565(20, 24, 36));
  ui->fillRect(cx + 23, 105 + bob, 11, 8, rgb565(20, 24, 36));
  const bool blink = ((now / 280U) & 1U) != 0U;
  const uint16_t tail = blink ? rgb565(255, 90, 80) : rgb565(130, 34, 42);
  const uint16_t amber = blink ? C_YELLOW : rgb565(120, 82, 26);
  if (blink) {
    ui->fillCircle(cx - 28, 103 + bob, 6, blend565(rgb565(30, 40, 64), amber, 110));
    ui->fillCircle(cx + 28, 103 + bob, 6, blend565(rgb565(30, 40, 64), amber, 110));
  }
  ui->fillRoundRect(cx - 31, 101 + bob, 10, 4, 1, tail);
  ui->fillRoundRect(cx + 21, 101 + bob, 10, 4, 1, tail);
  ui->fillRoundRect(cx - 29, 103 + bob, 6, 2, 1, amber);
  ui->fillRoundRect(cx + 23, 103 + bob, 6, 2, 1, amber);
  ui->fillRoundRect(cx - 8, 100 + bob, 16, 6, 1, C_YELLOW);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(rgb565(24, 24, 30), C_YELLOW);
  ui->drawString("ETS2", cx, 103 + bob);
  // 排气管烟雾（左侧向上飘散）
  for (int i = 0; i < 5; i++) {
    const float ph = fmodf((float)now * 0.0015f + (float)i * 0.2f, 1.0f);
    const int px = cx - 43 - (int)(ph * 11.0f) + (int)(sinf(ph * 6.0f + (float)i) * 2.0f);
    const int py = 66 - (int)(ph * 30.0f);
    if (py < 19) continue;
    const uint16_t pc = blend565(skyHor, rgb565(190, 200, 218), (uint8_t)(100 - ph * 85.0f));
    ui->fillCircle(px, py, 2 + (int)(ph * 3.0f), pc);
  }
}

static void drawEts2Dashboard(uint32_t now, float trans) {
  float speedF = ets2Telemetry.speedKmh;
  if (!(speedF == speedF)) speedF = 0.0f;
  speedF = fabsf(speedF);
  int speedKmh = (int)(speedF + 0.5f);
  if (speedKmh > 999) speedKmh = 999;

  const int rawGear = (int)ets2Telemetry.gear;
  char gearStr[8];
  if (rawGear < 0) strcpy(gearStr, "R");
  else if (rawGear == 0) strcpy(gearStr, "N");
  else snprintf(gearStr, sizeof(gearStr), "%d", rawGear);

  float rpm = ets2Telemetry.rpm;
  float rpmMax = ets2Telemetry.rpmMax;
  if (!(rpmMax > 1.0f)) rpmMax = 2500.0f;
  if (!(rpm >= 0.0f)) rpm = 0.0f;
  if (rpm > rpmMax) rpm = rpmMax;
  int rpmPct = (int)(rpm * 100.0f / rpmMax + 0.5f);
  if (rpmPct < 0) rpmPct = 0;
  if (rpmPct > 100) rpmPct = 100;
  if (trans < 1.0f) rpmPct = (int)((float)rpmPct * trans);
  uint16_t rpmCol = (rpmPct > 85) ? C_RED : (rpmPct > 65 ? C_YELLOW : C_GREEN);

  float fuel = ets2Telemetry.fuel, cap = ets2Telemetry.fuelCapacity;
  int fuelPct = (cap > 0.1f && fuel >= 0.0f) ? (int)(fuel * 100.0f / cap + 0.5f) : 0;
  if (fuelPct < 0) fuelPct = 0;
  if (fuelPct > 100) fuelPct = 100;
  const uint16_t fuelCol = (fuelPct < 15) ? C_RED : (fuelPct < 30 ? C_YELLOW : C_GREEN);

  drawBackdrop();
  // v5.8.1：去掉空顶栏，仪表从 y=3 开始铺满全屏
  const uint8_t gStyle = gameStyle[1];
  const bool cruiseOn = (ets2Telemetry.flags & 0x04) != 0;
  const bool paused = (ets2Telemetry.flags & 0x02) != 0;
  const int limit = (int)(ets2Telemetry.navSpeedLimit + 0.5f);
  const int navDist = (int)(ets2Telemetry.navDistance + 0.5f);
  const int navSec = (int)(ets2Telemetry.navTime + 0.5f);
  const int restMin = (int)ets2Telemetry.restMinutes;
  char navDb[12], navTb[12], navStr[28];
  if (navDist >= 1000) snprintf(navDb, sizeof(navDb), "%.1fkm", (double)navDist / 1000.0);
  else if (navDist > 0) snprintf(navDb, sizeof(navDb), "%dm", navDist);
  else strcpy(navDb, "--");
  if (navSec >= 3600) snprintf(navTb, sizeof(navTb), "%dh%02d", navSec / 3600, (navSec % 3600) / 60);
  else if (navSec >= 60) snprintf(navTb, sizeof(navTb), "%d分", navSec / 60);
  else if (navSec > 0) strcpy(navTb, "<1分");
  else strcpy(navTb, "--");
  if (navDist > 0 || navSec > 0) snprintf(navStr, sizeof(navStr), "%s %s", navDb, navTb);
  else strcpy(navStr, "无导航");
  char gearStrTmp[10];
  strlcpy(gearStrTmp, gearStr, sizeof(gearStrTmp));
  if (gStyle == 1) {
    // ===== 样式 1：大字聚焦（档位徽章 + 巨幅车速 + 转速条 + 紧凑信息行） =====
    if (gameShow(1, 1)) {
      ui->fillRoundRect(8, 7, 40, 36, 7, C_CARD);
      ui->drawRoundRect(8, 7, 40, 36, 7, blend565(C_CYAN, C_LINE, 150));
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(4.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(rawGear < 0 ? C_ORANGE : C_CYAN, C_CARD);
      ui->drawString(gearStrTmp, 28, 25);
      ui->setTextSize(1.0f);
    }
    if (gameShow(1, 0)) {
      char sp[12];
      snprintf(sp, sizeof(sp), "%d", speedKmh);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(5.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_right);
      ui->setTextColor(paused ? C_DIM : C_YELLOW, backdropColorAt(32));
      ui->drawString(sp, 152, 30);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_right);
      ui->setTextColor(C_CYAN, backdropColorAt(52));
      ui->drawString("km/h", 152, 51);
    }
    if (gameShow(1, 2)) {
      drawBar(10, 62, 140, 7, rpmPct, rpmCol, C_PANEL2);
      ui->drawRoundRect(10, 62, 140, 7, 3, C_LINE);
    }
    int cy = 80;
    char vb[32];
    if (gameShow(1, 3)) {
      drawCn(10, cy, "油量", C_HINT, backdropColorAt(cy + 3));
      snprintf(vb, sizeof(vb), "%d%%", fuelPct);
      drawCn(42, cy, vb, fuelCol, backdropColorAt(cy + 3));
      drawBar(88, cy + 4, 62, 4, fuelPct, fuelCol, C_PANEL2);
      cy += 12;
    }
    if (gameShow(1, 4)) {
      if (limit > 0) snprintf(vb, sizeof(vb), "限速 %d", limit); else strcpy(vb, "限速 --");
      drawCn(10, cy, vb, limit > 0 ? C_YELLOW : C_HINT, backdropColorAt(cy + 3));
      if (cruiseOn) snprintf(vb, sizeof(vb), "定速 %d", (int)(ets2Telemetry.cruiseSpeedKmh + 0.5f));
      else strcpy(vb, "定速 关");
      drawCn(88, cy, vb, cruiseOn ? C_GREEN : C_HINT, backdropColorAt(cy + 3));
      cy += 12;
    }
    if (gameShow(1, 5)) {
      drawCn(10, cy, "导航", C_HINT, backdropColorAt(cy + 3));
      drawCn(88, cy, navStr, (navDist > 0 || navSec > 0) ? C_TEXT : C_DIM, backdropColorAt(cy + 3));
      cy += 12;
    }
    if (gameShow(1, 6)) {
      drawCn(10, cy, "休息", C_HINT, backdropColorAt(cy + 3));
      if (restMin > 0) {
        if (restMin >= 60) snprintf(vb, sizeof(vb), "%dh%02d", restMin / 60, restMin % 60);
        else snprintf(vb, sizeof(vb), "%d分", restMin);
        drawCn(88, cy, vb, restMin <= 20 ? C_RED : (restMin <= 60 ? C_YELLOW : C_GREEN), backdropColorAt(cy + 3));
      } else drawCn(88, cy, "--", C_HINT, backdropColorAt(cy + 3));
      cy += 12;
    }
    (void)now;
    return;
  }
  if (gStyle == 2) {
    // ===== 样式 2：赛博条带（每项一行紧凑数据条，按显隐自动堆叠） =====
    int y = 4;
    auto row = [&](uint16_t col, const char* label, const char* val, int pct) {
      ui->fillRoundRect(5, y, 150, 14, 4, C_CARD);
      ui->drawRoundRect(5, y, 150, 14, 4, blend565(col, C_LINE, 170));
      ui->fillRoundRect(5, y + 2, 2, 10, 1, col);
      drawCn(11, y + 1, label, C_HINT, C_CARD);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_right);
      ui->setTextColor(col, C_CARD);
      ui->drawString(val, 150, y + 3);
      if (pct >= 0) drawBar(11, y + 11, 138, 2, pct, col, C_PANEL2);
      y += 16;
    };
    char vb[28];
    if (gameShow(1, 0)) { snprintf(vb, sizeof(vb), "%d km/h", speedKmh); row(C_YELLOW, "车速", vb, -1); }
    if (gameShow(1, 1)) { row(C_CYAN, "档位", gearStrTmp, -1); }
    if (gameShow(1, 2)) { snprintf(vb, sizeof(vb), "%d%%", rpmPct); row(rpmCol, "转速", vb, rpmPct); }
    if (gameShow(1, 3)) { snprintf(vb, sizeof(vb), "%d%%", fuelPct); row(fuelCol, "油量", vb, fuelPct); }
    if (gameShow(1, 4)) {
      if (limit > 0 && cruiseOn) snprintf(vb, sizeof(vb), "%d / %d", limit, (int)(ets2Telemetry.cruiseSpeedKmh + 0.5f));
      else if (limit > 0) snprintf(vb, sizeof(vb), "%d / --", limit);
      else if (cruiseOn) snprintf(vb, sizeof(vb), "-- / %d", (int)(ets2Telemetry.cruiseSpeedKmh + 0.5f));
      else strcpy(vb, "-- / --");
      row(C_YELLOW, "限速/定速", vb, -1);
    }
    if (gameShow(1, 5)) { row(C_GREEN, "导航", navStr, -1); }
    if (gameShow(1, 6)) {
      if (restMin > 0) {
        if (restMin >= 60) snprintf(vb, sizeof(vb), "%dh%02d", restMin / 60, restMin % 60);
        else snprintf(vb, sizeof(vb), "%d分", restMin);
      } else strcpy(vb, "--");
      row(restMin > 0 && restMin <= 20 ? C_RED : C_GREEN, "休息", vb, -1);
    }
    (void)now;
    return;
  }

  // RPM 条（顶部全宽）
  if (gameShow(1, 2)) {
    drawBar(6, 3, 148, 8, rpmPct, rpmCol);
    ui->drawRoundRect(6, 3, 148, 8, 4, C_LINE);
    ui->drawFastVLine(6 + (148 * 65) / 100, 3, 8, blend565(C_LINE, C_TEXT, 80));
  }

  // 车速卡片（左）：车速 / 档位独立显隐
  if (gameShow(1, 0) || gameShow(1, 1)) {
  drawCard(5, 15, 80, 68, C_CARD, blend565(C_CYAN, C_LINE, 150), 7);
  if (gameShow(1, 1)) {
    ui->fillRoundRect(9, 18, 30, 13, 5, C_CARD_HI);
    drawCn(24, 24, gearStrTmp, rawGear < 0 ? C_ORANGE : C_CYAN, C_CARD_HI, lgfx::textdatum_t::middle_center);
  }
  if (cruiseOn && gameShow(1, 4)) {
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_right);
    ui->setTextColor(C_GREEN, C_CARD);
    ui->drawString("CC", 79, 20);
  }
  if (gameShow(1, 0)) {
    char sp[12];
    snprintf(sp, sizeof(sp), "%d", speedKmh);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(3.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_right);
    ui->setTextColor(paused ? C_DIM : C_YELLOW, C_CARD);
    ui->drawString(sp, 79, 49);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::bottom_right);
    ui->setTextColor(C_CYAN, C_CARD);
    ui->drawString("km/h", 79, 78);
  }
  }

  // 右侧信息卡：油量 / 限速 / 定速
  if (gameShow(1, 3) || gameShow(1, 4)) {
  drawCard(88, 15, 67, 68, C_CARD, blend565(C_YELLOW, C_LINE, 150), 7);
  char vb[20];
  if (gameShow(1, 3)) {
    drawCn(92, 18, "油量", C_HINT, C_CARD);
    snprintf(vb, sizeof(vb), "%d%%", fuelPct);
    drawCn(150, 18, vb, fuelCol, C_CARD, lgfx::textdatum_t::top_right);
    drawBar(93, 34, 57, 6, fuelPct, fuelCol);
  }

  if (gameShow(1, 4)) {
    drawCn(92, 44, "限速", C_HINT, C_CARD);
    if (limit > 0) snprintf(vb, sizeof(vb), "%d", limit); else strcpy(vb, "--");
    drawCn(150, 44, vb, limit > 0 ? C_YELLOW : C_HINT, C_CARD, lgfx::textdatum_t::top_right);

    drawCn(92, 62, "定速", C_HINT, C_CARD);
    if (cruiseOn) snprintf(vb, sizeof(vb), "%d", (int)(ets2Telemetry.cruiseSpeedKmh + 0.5f));
    else strcpy(vb, "关");
    drawCn(150, 62, vb, cruiseOn ? C_GREEN : C_HINT, C_CARD, lgfx::textdatum_t::top_right);
  }
  }

  // 底部卡片：导航 / 休息
  if (gameShow(1, 5)) {
  drawCard(5, 87, 80, 38, C_CARD, C_LINE, 6);
  drawCn(10, 90, "导航", C_HINT, C_CARD);
  if (navDist > 0 || navSec > 0) {
    drawCn(10, 110, navStr, C_TEXT, C_CARD);
  } else {
    drawCn(10, 110, "无导航", C_DIM, C_CARD);
  }
  }

  if (gameShow(1, 6)) {
  drawCard(88, 87, 67, 38, C_CARD, C_LINE, 6);
  drawCn(93, 90, "休息", C_HINT, C_CARD);
  char rest[20];
  if (restMin > 0) {
    if (restMin >= 60) snprintf(rest, sizeof(rest), "%dh%02d", restMin / 60, restMin % 60);
    else snprintf(rest, sizeof(rest), "%d分", restMin);
    drawCn(93, 110, rest, restMin <= 20 ? C_RED : (restMin <= 60 ? C_YELLOW : C_GREEN), C_CARD);
  } else {
    drawCn(93, 110, "--", C_HINT, C_CARD);
  }
  }
  (void)now;
}

static void drawGameEts2Page(uint32_t now) {
  static bool dashShown = false;
  static bool transActive = false;
  static uint32_t transStart = 0;
  const bool fresh = ets2TelemetryFresh(now);
  if (fresh != dashShown) {
    dashShown = fresh;
    transActive = true;
    transStart = now;
  }
  float trans = 1.0f;
  if (transActive) {
    const uint32_t el = (uint32_t)(now - transStart);
    if (el >= GAME_TRANSITION_MS) transActive = false;
    else trans = (float)el / (float)GAME_TRANSITION_MS;
  }
  if (fresh) drawEts2Dashboard(now, trans);
  else drawEts2Waiting(now);
  if (transActive) {
    const float eased = 1.0f - (1.0f - trans) * (1.0f - trans);
    int wipeX = (int)((float)TFT_WIDTH * eased + 0.5f);
    if (wipeX < 0) wipeX = 0;
    if (wipeX < TFT_WIDTH) {
      ui->fillRect(wipeX, 0, TFT_WIDTH - wipeX, TFT_HEIGHT, C_BG);
      ui->fillRect(wipeX, 0, 2, TFT_HEIGHT, C_CYAN);
    }
  }
}

// CS2 等待动画（v5.8）：战术雷达扫描 + 旋转余辉 + 移动目标 + 锁定框 + 扫描脉冲
static void drawCs2Waiting(uint32_t now) {
  const bool wifiOk = (wifiState == WS_CONNECTED);
  const bool bridgeOk = cs2BridgeAt && (uint32_t)(now - cs2BridgeAt) <= GAME_BRIDGE_TIMEOUT_MS;
  const uint16_t bg = rgb565(3, 7, 16);
  drawBackdrop();
  drawGameTopBar(C_YELLOW);

  // 顶栏状态行
  {
    const int dots = (int)((now / 360UL) & 3U);
    char hs[48];
    if (wifiOk) {
      strlcpy(hs, "CS2 等待数据", sizeof(hs));
      for (int i = 0; i < dots; i++) strlcat(hs, ".", sizeof(hs));
    } else {
      strlcpy(hs, "CS2 WiFi 未连接", sizeof(hs));
    }
    drawCn(8, 3, hs, wifiOk ? C_YELLOW : C_ORANGE, C_HEADER);
    const uint8_t pulse = (uint8_t)((now / 70UL) & 0x3FU);
    const uint16_t sc = !wifiOk ? C_RED : (bridgeOk ? C_GREEN : C_YELLOW);
    ui->fillCircle(152, 9, 3, blend565(C_HEADER, sc, (uint8_t)(120 + pulse)));
    ui->fillCircle(152, 9, 2, sc);
  }

  // 暗色战术背景 + 网格
  const uint16_t grid = rgb565(8, 18, 34);
  for (int x = 0; x < TFT_WIDTH; x += 16) ui->fillRect(x, 18, 1, TFT_HEIGHT - 18, grid);
  for (int y = 18; y < TFT_HEIGHT; y += 16) ui->fillRect(0, y, TFT_WIDTH, 1, grid);
  // 四角战术框
  const uint16_t yel = C_YELLOW;
  const int cxm = 10, cym = 25;
  ui->fillRect(cxm, cym, 12, 2, yel); ui->fillRect(cxm, cym, 2, 8, yel);
  ui->fillRect(TFT_WIDTH - cxm - 12, cym, 12, 2, yel); ui->fillRect(TFT_WIDTH - cxm - 2, cym, 2, 8, yel);
  ui->fillRect(cxm, TFT_HEIGHT - 8, 12, 2, yel); ui->fillRect(cxm, TFT_HEIGHT - 14, 2, 8, yel);
  ui->fillRect(TFT_WIDTH - cxm - 12, TFT_HEIGHT - 8, 12, 2, yel); ui->fillRect(TFT_WIDTH - cxm - 2, TFT_HEIGHT - 14, 2, 8, yel);

  const int cx = 80, cy = 69, rad = 42;
  const uint16_t line = rgb565(30, 64, 86);
  const uint16_t lineHi = rgb565(64, 130, 156);
  const uint16_t scopeBg = rgb565(4, 14, 24);
  ui->fillCircle(cx, cy, rad + 1, rgb565(16, 34, 52));
  ui->fillCircle(cx, cy, rad, scopeBg);
  ui->drawCircle(cx, cy, rad, lineHi);
  ui->drawCircle(cx, cy, rad * 2 / 3, line);
  ui->drawCircle(cx, cy, rad / 3, line);
  ui->drawFastHLine(cx - rad, cy, rad * 2, line);
  ui->drawFastVLine(cx, cy - rad, rad * 2, line);
  for (int i = 0; i < 12; i++) {
    const float a = (float)i * 0.523599f;
    ui->drawLine(cx + (int)(cosf(a) * (float)(rad - 4)), cy + (int)(sinf(a) * (float)(rad - 4)),
                 cx + (int)(cosf(a) * (float)rad), cy + (int)(sinf(a) * (float)rad), lineHi);
  }
  // 外扩扫描脉冲环
  const float sp = fmodf((float)now * 0.00048f, 1.0f);
  const int spr = (int)(sp * (float)rad);
  if (spr > 3) ui->drawCircle(cx, cy, spr, blend565(scopeBg, C_CYAN, (uint8_t)(120 - sp * 110.0f)));

  // 旋转扫描线 + 余辉扇形
  const float sa = (float)now * 0.0018f;
  for (int k = 10; k >= 0; k--) {
    const float a = sa - (float)k * 0.068f;
    const int ex = cx + (int)(cosf(a) * (float)(rad - 1));
    const int ey = cy + (int)(sinf(a) * (float)(rad - 1));
    const uint8_t br = (uint8_t)(165 - k * 14);
    ui->drawLine(cx, cy, ex, ey, blend565(scopeBg, C_CYAN, br));
  }
  ui->drawLine(cx, cy, cx + (int)(cosf(sa) * (float)(rad - 1)), cy + (int)(sinf(sa) * (float)(rad - 1)), C_TEXT);

  // 移动目标光点 + 锁定框
  int bx[5], by[5];
  for (int i = 0; i < 5; i++) {
    const float ba = (float)((i * 103 + 35) % 360) * 0.0174533f + (float)now * 0.0001f * ((i & 1) ? 0.9f : -0.7f);
    const int br = 13 + (i * 11) % 24;
    bx[i] = cx + (int)(cosf(ba) * (float)br);
    by[i] = cy + (int)(sinf(ba) * (float)br);
    const uint16_t bc = (i % 3 == 0) ? rgb565(255, 96, 110) : (i % 3 == 1 ? C_YELLOW : rgb565(92, 255, 170));
    const float pu = fmodf((float)now * 0.001f * (0.45f + (float)i * 0.07f) + (float)i * 0.27f, 1.0f);
    ui->fillCircle(bx[i], by[i], 2, bc);
    if (pu < 0.75f) {
      const int pr = 3 + (int)(pu * 10.0f);
      ui->drawCircle(bx[i], by[i], pr, blend565(scopeBg, bc, (uint8_t)(190 - pu * 170.0f)));
    }
  }
  const int lock = (int)(((uint32_t)now / 1800UL) % 5UL);
  {
    const int lx = bx[lock], ly = by[lock];
    const int h = 5 + (int)(((now / 120UL) & 1U) ? 1 : 0);
    const uint16_t lc = ((now / 240UL) & 1U) ? C_TEXT : C_YELLOW;
    ui->drawLine(lx - h, ly - h, lx - h + 4, ly - h, lc); ui->drawLine(lx - h, ly - h, lx - h, ly - h + 4, lc);
    ui->drawLine(lx + h, ly - h, lx + h - 4, ly - h, lc); ui->drawLine(lx + h, ly - h, lx + h, ly - h + 4, lc);
    ui->drawLine(lx - h, ly + h, lx - h + 4, ly + h, lc); ui->drawLine(lx - h, ly + h, lx - h, ly + h - 4, lc);
    ui->drawLine(lx + h, ly + h, lx + h - 4, ly + h, lc); ui->drawLine(lx + h, ly + h, lx + h, ly + h - 4, lc);
  }
  // 中心准星
  const int pulse = 2 + (int)(sinf((float)now * 0.005f) * 1.0f);
  ui->drawCircle(cx, cy, pulse + 3, rgb565(96, 170, 190));
  ui->fillCircle(cx, cy, 2, C_YELLOW);

  // 底部扫描文字
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(rgb565(110, 170, 180), bg);
  ui->drawString("TACTICAL SCAN", 14, 116);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  const int dots = (int)((now / 220UL) % 4UL);
  char st[24];
  strlcpy(st, "SEARCHING", sizeof(st));
  for (int i = 0; i < dots; i++) strlcat(st, ".", sizeof(st));
  ui->setTextColor(yel, bg);
  ui->drawString(st, 146, 116);
}

static void sanitizeAscii(char* dst, size_t n, const char* src) {
  if (!n) return;
  size_t j = 0;
  for (size_t i = 0; src && src[i] && j + 1 < n; i++) {
    const unsigned char c = (unsigned char)src[i];
    dst[j++] = (c >= 32 && c < 127) ? (char)c : ' ';
  }
  dst[j] = '\0';
}

static void drawCs2Dashboard(uint32_t now, float trans) {
  const uint8_t flags = cs2Telemetry.flags;
  const bool alive = (flags & 0x02) != 0;
  const bool teamT = (flags & 0x40) != 0;
  const bool bombPlanted = (flags & 0x10) != 0;
  const bool bombDefusing = (flags & 0x20) != 0;
  const bool defuseKit = (flags & 0x08) != 0;
  const int health = (int)(cs2Telemetry.health > 100 ? 100 : cs2Telemetry.health);
  const int armor = (int)(cs2Telemetry.armor > 100 ? 100 : cs2Telemetry.armor);
  const uint16_t teamCol = teamT ? C_ORANGE : C_CYAN;

  drawBackdrop();
  // v5.8.1：去掉空顶栏，面板从 y=3 开始铺满全屏
  const uint8_t gStyle = gameStyle[2];
  char sb[24];
  char tb[10];
  if (cs2Telemetry.roundTimeSec == 0xFFFF) strcpy(tb, "--:--");
  else snprintf(tb, sizeof(tb), "%u:%02u", (unsigned)(cs2Telemetry.roundTimeSec / 60U),
                (unsigned)(cs2Telemetry.roundTimeSec % 60U));
  uint16_t tcol = C_TEXT;
  if (cs2Telemetry.roundPhase == 1) tcol = C_CYAN;
  else if (cs2Telemetry.roundPhase == 3 || cs2Telemetry.roundPhase == 4) tcol = C_DIM;
  if (bombPlanted) tcol = (((now / 250U) & 1U) ? C_RED : C_ORANGE);
  else if (bombDefusing) tcol = C_GREEN;
  char wn[16];
  sanitizeAscii(wn, sizeof(wn), cs2Telemetry.weapon);
  if (!wn[0]) strcpy(wn, "--");
  char wfit[24];
  fitUtf8(wfit, sizeof(wfit), wn, 7, false);
  const char* st = "";
  uint16_t stc = C_DIM;
  if (bombPlanted) {
    st = bombDefusing ? "拆弹中" : "C4 已安放";
    stc = bombDefusing ? C_GREEN : (((now / 250U) & 1U) ? C_RED : C_ORANGE);
  } else if (defuseKit) {
    st = "有拆弹器";
    stc = C_CYAN;
  }
  const uint16_t hcol = health > 50 ? C_GREEN : (health > 25 ? C_YELLOW : C_RED);

  if (gStyle == 1) {
    // ===== 样式 1：战术大字（生命 / 弹药双巨幅 + 顶部回合信息 + 底部状态条） =====
    if (gameShow(2, 5)) {
      ui->fillRoundRect(5, 3, 150, 18, 5, C_CARD);
      snprintf(sb, sizeof(sb), "CT %u", (unsigned)cs2Telemetry.scoreCT);
      drawCn(12, 6, sb, teamT ? C_DIM : C_CYAN, C_CARD);
      snprintf(sb, sizeof(sb), "%u T", (unsigned)cs2Telemetry.scoreT);
      drawCn(148, 6, sb, teamT ? C_ORANGE : C_DIM, C_CARD, lgfx::textdatum_t::top_right);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(tcol, C_CARD);
      ui->drawString(tb, 80, 12);
    }
    if (gameShow(2, 0)) {
      ui->fillRoundRect(5, 25, 73, 66, 7, C_CARD);
      ui->drawRoundRect(5, 25, 73, 66, 7, blend565(teamCol, C_LINE, 150));
      drawCn(11, 28, "生命", C_HINT, C_CARD);
      snprintf(sb, sizeof(sb), "甲 %d", armor);
      drawCn(72, 28, sb, armor > 0 ? C_CYAN : C_HINT, C_CARD, lgfx::textdatum_t::top_right);
      if (!alive) {
        drawCn(41, 56, "已阵亡", C_RED, C_CARD, lgfx::textdatum_t::middle_center);
      } else {
        snprintf(sb, sizeof(sb), "%d", health);
        ui->setFont(&lgfx::fonts::Font0);
        ui->setTextSize(4.0f);
        ui->setTextDatum(lgfx::textdatum_t::top_left);
        ui->setTextColor(hcol, C_CARD);
        ui->drawString(sb, 11, 44);
        ui->setTextSize(1.0f);
        drawBar(11, 80, 61, 5, health, hcol, C_PANEL2);
      }
    }
    if (gameShow(2, 1) || gameShow(2, 2)) {
      ui->fillRoundRect(82, 25, 73, 66, 7, C_CARD);
      ui->drawRoundRect(82, 25, 73, 66, 7, blend565(C_CYAN, C_LINE, 150));
      if (gameShow(2, 2)) drawCn(88, 28, wfit, C_YELLOW, C_CARD);
      if (gameShow(2, 1)) {
        snprintf(sb, sizeof(sb), "/ %u", (unsigned)cs2Telemetry.ammoReserve);
        drawCn(150, 28, sb, C_DIM, C_CARD, lgfx::textdatum_t::top_right);
        snprintf(sb, sizeof(sb), "%u", (unsigned)cs2Telemetry.ammoClip);
        ui->setFont(&lgfx::fonts::Font0);
        ui->setTextSize(4.0f);
        ui->setTextDatum(lgfx::textdatum_t::top_left);
        ui->setTextColor(cs2Telemetry.ammoClip > 0 ? C_TEXT : C_HINT, C_CARD);
        ui->drawString(sb, 88, 44);
        ui->setTextSize(1.0f);
        if (gameShow(2, 2)) drawCn(88, 80, wfit, C_YELLOW, C_CARD);
      }
    }
    // 底部状态条：击杀 / 金钱 / C4
    int bx = 6;
    if (gameShow(2, 3)) {
      ui->fillRoundRect(bx, 95, 60, 28, 5, C_CARD);
      snprintf(sb, sizeof(sb), "K %u D %u", (unsigned)cs2Telemetry.kills, (unsigned)cs2Telemetry.deaths);
      drawCn(bx + 5, 99, sb, C_TEXT, C_CARD);
      snprintf(sb, sizeof(sb), "A %u", (unsigned)cs2Telemetry.assists);
      drawCn(bx + 5, 112, sb, C_DIM, C_CARD);
      bx += 64;
    }
    if (gameShow(2, 4)) {
      ui->fillRoundRect(bx, 95, 42, 28, 5, C_CARD);
      snprintf(sb, sizeof(sb), "$%u", (unsigned)cs2Telemetry.money);
      drawCn(bx + 21, 105, sb, C_YELLOW, C_CARD, lgfx::textdatum_t::middle_center);
      bx += 46;
    }
    if (gameShow(2, 6) && st[0]) {
      const int w = 156 - bx;
      if (w >= 30) {
        ui->fillRoundRect(bx, 95, w, 28, 5, C_CARD);
        drawCn(bx + w / 2, 105, st, stc, C_CARD, lgfx::textdatum_t::middle_center);
      }
    }
    (void)trans;
    return;
  }
  if (gStyle == 2) {
    // ===== 样式 2：赛博条带（紧凑数据行，按显隐自动堆叠） =====
    int y = 4;
    auto row = [&](uint16_t col, const char* label, const char* val, int pct) {
      ui->fillRoundRect(5, y, 150, 14, 4, C_CARD);
      ui->drawRoundRect(5, y, 150, 14, 4, blend565(col, C_LINE, 170));
      ui->fillRoundRect(5, y + 2, 2, 10, 1, col);
      drawCn(11, y + 1, label, C_HINT, C_CARD);
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_right);
      ui->setTextColor(col, C_CARD);
      ui->drawString(val, 150, y + 3);
      if (pct >= 0) drawBar(11, y + 11, 138, 2, pct, col, C_PANEL2);
      y += 16;
    };
    char vb[28];
    if (gameShow(2, 0)) { snprintf(vb, sizeof(vb), "%d / 甲 %d", alive ? health : 0, armor); row(alive ? hcol : C_RED, "生命/护甲", alive ? vb : "已阵亡", health); }
    if (gameShow(2, 1)) { snprintf(vb, sizeof(vb), "%u / %u", (unsigned)cs2Telemetry.ammoClip, (unsigned)cs2Telemetry.ammoReserve); row(C_CYAN, "弹药", vb, (int)cs2Telemetry.ammoClip > 100 ? 100 : (int)cs2Telemetry.ammoClip); }
    if (gameShow(2, 2)) { row(C_YELLOW, "武器", wfit, -1); }
    if (gameShow(2, 3)) { snprintf(vb, sizeof(vb), "%u/%u/%u", (unsigned)cs2Telemetry.kills, (unsigned)cs2Telemetry.deaths, (unsigned)cs2Telemetry.assists); row(C_GREEN, "击杀/死亡/助攻", vb, -1); }
    if (gameShow(2, 4)) { snprintf(vb, sizeof(vb), "$%u", (unsigned)cs2Telemetry.money); row(C_YELLOW, "金钱", vb, -1); }
    if (gameShow(2, 5)) { snprintf(vb, sizeof(vb), "CT %u : %u T  %s", (unsigned)cs2Telemetry.scoreCT, (unsigned)cs2Telemetry.scoreT, tb); row(tcol, "回合/比分", vb, -1); }
    if (gameShow(2, 6)) { row(st[0] ? stc : C_HINT, "C4 状态", st[0] ? st : "无", -1); }
    (void)trans;
    return;
  }

  // 比分 / 回合计时卡
  if (gameShow(2, 5)) {
  drawCard(5, 3, 150, 22, C_CARD, blend565(C_YELLOW, C_LINE, 150), 6);
  snprintf(sb, sizeof(sb), "CT %u", (unsigned)cs2Telemetry.scoreCT);
  drawCn(12, 7, sb, teamT ? C_DIM : C_CYAN, C_CARD);
  snprintf(sb, sizeof(sb), "%u T", (unsigned)cs2Telemetry.scoreT);
  drawCn(148, 7, sb, teamT ? C_ORANGE : C_DIM, C_CARD, lgfx::textdatum_t::top_right);

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(2.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(tcol, C_CARD);
  ui->drawString(tb, TFT_WIDTH / 2, 14);
  ui->setTextSize(1.0f);
  }

  // 生命 / 护甲卡
  if (gameShow(2, 0)) {
  drawCard(5, 29, 73, 52, C_CARD, blend565(teamCol, C_LINE, 150), 7);
  drawCn(11, 32, "生命", C_HINT, C_CARD);
  snprintf(sb, sizeof(sb), "甲 %d", armor);
  drawCn(73, 32, sb, armor > 0 ? C_CYAN : C_HINT, C_CARD, lgfx::textdatum_t::top_right);
  if (!alive) {
    drawCn(41, 55, "已阵亡", C_RED, C_CARD, lgfx::textdatum_t::middle_center);
  } else {
    snprintf(sb, sizeof(sb), "%d", health);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(3.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(hcol, C_CARD);
    ui->drawString(sb, 11, 48);
    ui->setTextSize(1.0f);
  }
  }

  // 弹药 / 武器卡
  if (gameShow(2, 1) || gameShow(2, 2)) {
  drawCard(82, 29, 73, 52, C_CARD, blend565(C_CYAN, C_LINE, 150), 7);
  drawCn(88, 32, wfit, C_YELLOW, C_CARD);
  if (gameShow(2, 1)) {
    snprintf(sb, sizeof(sb), "/ %u", (unsigned)cs2Telemetry.ammoReserve);
    drawCn(150, 32, sb, C_DIM, C_CARD, lgfx::textdatum_t::top_right);
    snprintf(sb, sizeof(sb), "%u", (unsigned)cs2Telemetry.ammoClip);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(3.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(cs2Telemetry.ammoClip > 0 ? C_TEXT : C_HINT, C_CARD);
    ui->drawString(sb, 88, 48);
    ui->setTextSize(1.0f);
  } else {
    // 只显示武器名时居中放大一点，避免卡片空洞
    if (gameShow(2, 2)) drawCn(88, 56, wfit, C_YELLOW, C_CARD);
  }
  }

  // 击杀 / 金钱 / C4 状态卡
  if (gameShow(2, 3) || gameShow(2, 4) || gameShow(2, 6)) {
  drawCard(5, 86, 150, 39, C_CARD, C_LINE, 6);
  if (gameShow(2, 3)) {
    snprintf(sb, sizeof(sb), "击杀 %u  死亡 %u", (unsigned)cs2Telemetry.kills, (unsigned)cs2Telemetry.deaths);
    drawCn(11, 90, sb, C_TEXT, C_CARD);
    snprintf(sb, sizeof(sb), "助攻 %u", (unsigned)cs2Telemetry.assists);
    drawCn(11, 109, sb, C_DIM, C_CARD);
  }
  if (gameShow(2, 4)) {
    snprintf(sb, sizeof(sb), "$%u", (unsigned)cs2Telemetry.money);
    drawCn(150, 90, sb, C_YELLOW, C_CARD, lgfx::textdatum_t::top_right);
  }
  if (gameShow(2, 6) && st[0]) drawCn(150, 109, st, stc, C_CARD, lgfx::textdatum_t::top_right);
  }
  (void)trans;
}

static void drawGameCs2Page(uint32_t now) {
  static bool dashShown = false;
  static bool transActive = false;
  static uint32_t transStart = 0;
  const bool fresh = cs2TelemetryFresh(now);
  if (fresh != dashShown) {
    dashShown = fresh;
    transActive = true;
    transStart = now;
  }
  float trans = 1.0f;
  if (transActive) {
    const uint32_t el = (uint32_t)(now - transStart);
    if (el >= GAME_TRANSITION_MS) transActive = false;
    else trans = (float)el / (float)GAME_TRANSITION_MS;
  }
  if (fresh) drawCs2Dashboard(now, trans);
  else drawCs2Waiting(now);
  if (transActive) {
    const float eased = 1.0f - (1.0f - trans) * (1.0f - trans);
    int wipeX = (int)((float)TFT_WIDTH * eased + 0.5f);
    if (wipeX < 0) wipeX = 0;
    if (wipeX < TFT_WIDTH) {
      ui->fillRect(wipeX, 0, TFT_WIDTH - wipeX, TFT_HEIGHT, C_BG);
      ui->fillRect(wipeX, 0, 2, TFT_HEIGHT, C_YELLOW);
    }
  }
}

static void drawGameDirtPage(uint32_t now);

// 游戏页入口：按当前选中的游戏分发（DiRT / 欧卡2 / CS2）
void drawGamePage(uint32_t now) {
  if (gameSel == GAME_SEL_ETS2) { drawGameEts2Page(now); return; }
  if (gameSel == GAME_SEL_CS2)  { drawGameCs2Page(now); return; }
  drawGameDirtPage(now);
}

static void drawGameDirtPage(uint32_t now) {
  static bool dashShown = false;
  static bool transActive = false;
  static uint32_t transStart = 0;
  static uint32_t lastFrameAt = 0;

  const bool fresh = gameTelemetryFresh(now);
  if (fresh != dashShown) {
    dashShown = fresh;
    transActive = true;
    transStart = now;
  }
  float trans = 1.0f;
  if (transActive) {
    const uint32_t el = (uint32_t)(now - transStart);
    if (el >= GAME_TRANSITION_MS) transActive = false;
    else trans = (float)el / (float)GAME_TRANSITION_MS;
  }

  // 等待动画的道路滚动（帧率无关；离开游戏页较久时把 dt 限制在 120ms 内）
  const uint32_t dtMs = lastFrameAt ? (uint32_t)(now - lastFrameAt) : 0;
  lastFrameAt = now;
  const float dt = (dtMs > 120U ? 120.0f : (float)dtMs) * 0.001f;
  if (!fresh) {
    gameRoadOffset -= 55.0f * dt;
    if (gameRoadOffset <= 0.0f) gameRoadOffset += 20.0f;
  }

  if (fresh) drawGameDashboard(now, trans);
  else drawGameWaiting(now);

  // 状态切换效果：黑色幕布从右向左擦除（露出新画面）+ 青色扫描线（等待 <-> 仪表）
  if (transActive) {
    const float eased = 1.0f - (1.0f - trans) * (1.0f - trans);
    int wipeX = (int)((float)TFT_WIDTH * eased + 0.5f);
    if (wipeX < 0) wipeX = 0;
    if (wipeX < TFT_WIDTH) {
      ui->fillRect(wipeX, 0, TFT_WIDTH - wipeX, TFT_HEIGHT, C_BG);
      ui->fillRect(wipeX, 0, 2, TFT_HEIGHT, C_CYAN);
    }
  }
}

// ================= v5.4–v5.6 音乐中心（UDP 20780，SMTC 歌曲 / 歌词 / 进度 / 16 段真实频谱；3 种播放器样式） =================
static void drawMusicNote(int x, int y, uint16_t col, uint16_t bg) {
  ui->fillCircle(x + 2, y + 9, 2, col);
  ui->fillCircle(x + 9, y + 7, 2, col);
  ui->fillRect(x + 3, y, 1, 9, col);
  ui->fillRect(x + 10, y - 2, 1, 9, col);
  ui->fillRect(x + 3, y, 8, 2, col);
  (void)bg;
}

// ---------- v5.6 频谱平滑 / 峰值帽 / 节拍光晕 ----------
static inline int musicSpecHeight(int i, int maxH) {
  if (i < 0 || i >= (int)MUSIC_BAND_COUNT) return 0;
  int h = (int)((musicSpecSmooth[i] * (float)maxH) / 255.0f + 0.5f);
  if (h < 0) h = 0;
  if (h > maxH) h = maxH;
  return h;
}
static inline int musicPeakHeight(int i, int maxH) {
  if (i < 0 || i >= (int)MUSIC_BAND_COUNT) return 0;
  int h = (int)((musicSpecPeak[i] * (float)maxH) / 255.0f + 0.5f);
  if (h < 0) h = 0;
  if (h > maxH) h = maxH;
  return h;
}

static void musicAnimateVisuals(uint32_t now) {
  uint32_t dms = musicVisualLastAt ? (uint32_t)(now - musicVisualLastAt) : 16U;
  musicVisualLastAt = now;
  if (dms > 100U) dms = 100U;
  const float dt = (float)dms * 0.001f;
  const bool fresh = musicHasTelemetry && (uint32_t)(now - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  const bool playing = fresh && (musicTelemetry.flags & 0x02);
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
    const float target = playing ? (float)musicTelemetry.spectrum[i] : 0.0f;
    float cur = musicSpecSmooth[i];
    const float tau = (target > cur) ? 0.045f : 0.22f;      // 快起慢落
    cur += (target - cur) * (1.0f - expf(-dt / tau));
    if (cur < 0.2f) cur = 0.0f;
    musicSpecSmooth[i] = cur;
    if (cur >= musicSpecPeak[i]) {
      musicSpecPeak[i] = cur;
    } else {
      musicSpecPeak[i] -= 130.0f * dt;                       // 峰值帽缓慢下落
      if (musicSpecPeak[i] < cur) musicSpecPeak[i] = cur;
      if (musicSpecPeak[i] < 0.0f) musicSpecPeak[i] = 0.0f;
    }
  }
  const float lvlT = playing ? (float)musicTelemetry.level : 0.0f;
  musicLevelSmooth += (lvlT - musicLevelSmooth) *
                      (1.0f - expf(-dt / (lvlT > musicLevelSmooth ? 0.05f : 0.25f)));
  const float beatT = playing ? (float)musicTelemetry.beat : 0.0f;
  musicBeatSmooth += (beatT - musicBeatSmooth) *
                     (1.0f - expf(-dt / (beatT > musicBeatSmooth ? 0.03f : 0.18f)));
}

static void musicResetVisuals() {
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
    musicSpecSmooth[i] = 0.0f;
    musicSpecPeak[i] = 0.0f;
  }
  musicLevelSmooth = 0.0f;
  musicBeatSmooth = 0.0f;
  musicVisualLastAt = 0;
}

// ---------- v5.6 歌词平滑滚动（上 / 下滚动 + 大跳淡入淡出） ----------
struct MusicLyricState {
  bool valid;
  char prev[72], cur[72], next[72];
  char oldPrev[72], oldCur[72], oldNext[72];
  uint32_t changeAt;
  uint8_t transition;    // 0 无，1 前进一行（上滑），2 后退一行（下滑），3 淡入淡出
};
static MusicLyricState musicLyr = {};
static const uint32_t LYRIC_ANIM_MS = 460;

static bool musicStrEq(const char* a, const char* b) { return strcmp(a ? a : "", b ? b : "") == 0; }
static void musicLyricsCopy(char* dst, size_t n, const char* src) { strlcpy(dst, src ? src : "", n); }

static void musicLyricsReset() {
  musicLyr.valid = false;
  musicLyr.transition = 0;
}

static void musicLyricsUpdate(uint32_t now, const char* p, const char* c, const char* n) {
  if (!musicLyr.valid) {
    musicLyricsCopy(musicLyr.prev, sizeof(musicLyr.prev), p);
    musicLyricsCopy(musicLyr.cur, sizeof(musicLyr.cur), c);
    musicLyricsCopy(musicLyr.next, sizeof(musicLyr.next), n);
    musicLyr.valid = true;
    musicLyr.transition = 0;
    musicLyr.changeAt = now;
    return;
  }
  if (musicStrEq(p, musicLyr.prev) && musicStrEq(c, musicLyr.cur) && musicStrEq(n, musicLyr.next)) {
    if (musicLyr.transition && (uint32_t)(now - musicLyr.changeAt) >= LYRIC_ANIM_MS) musicLyr.transition = 0;
    return;
  }
  if (musicStrEq(c, musicLyr.cur)) {
    // 当前行未变，只刷新上下行（例如前奏进入第一句）
    musicLyricsCopy(musicLyr.prev, sizeof(musicLyr.prev), p);
    musicLyricsCopy(musicLyr.next, sizeof(musicLyr.next), n);
    return;
  }
  uint8_t tr = 3;
  if (musicStrEq(p, musicLyr.cur) && musicStrEq(c, musicLyr.next)) tr = 1;        // 顺播：前进一行
  else if (musicStrEq(c, musicLyr.prev) && musicStrEq(n, musicLyr.cur)) tr = 2;   // 回退一行
  musicLyricsCopy(musicLyr.oldPrev, sizeof(musicLyr.oldPrev), musicLyr.prev);
  musicLyricsCopy(musicLyr.oldCur, sizeof(musicLyr.oldCur), musicLyr.cur);
  musicLyricsCopy(musicLyr.oldNext, sizeof(musicLyr.oldNext), musicLyr.next);
  musicLyricsCopy(musicLyr.prev, sizeof(musicLyr.prev), p);
  musicLyricsCopy(musicLyr.cur, sizeof(musicLyr.cur), c);
  musicLyricsCopy(musicLyr.next, sizeof(musicLyr.next), n);
  musicLyr.transition = tr;
  musicLyr.changeAt = now;
}

static void musicDrawLyricLine(const char* text, bool isCur, int y, uint16_t fg, uint16_t bg) {
  const char* s = text ? text : "";
  if (isCur && !s[0]) s = "♪ 纯音乐 / 暂无歌词";
  if (!s[0]) return;
  char buf[84];
  fitUtf8(buf, sizeof(buf), s, 24, false);
  drawCn(80, y, buf, fg, bg, lgfx::textdatum_t::top_center);
}

static void musicDrawLyricTriplet(const char* p, const char* c, const char* n, int y0, int lineH, int dy,
                                  uint16_t cp, uint16_t cc, uint16_t cn, uint16_t bg) {
  musicDrawLyricLine(p, false, y0 + dy, cp, bg);
  musicDrawLyricLine(c, true, y0 + lineH + dy, cc, bg);
  musicDrawLyricLine(n, false, y0 + 2 * lineH + dy, cn, bg);
}

// 在 [bandX, bandY, bandW, bandH] 裁剪区域内平滑绘制三行歌词（lineH=12 / 14）
static void musicDrawLyrics(uint32_t now, int bandX, int bandY, int bandW, int bandH, int y0, int lineH, uint16_t bandBg) {
  if (!musicLyr.valid) return;
  float e = 1.0f;
  const uint8_t tr = musicLyr.transition;
  if (tr) {
    const uint32_t dt = (uint32_t)(now - musicLyr.changeAt);
    if (dt >= LYRIC_ANIM_MS) {
      musicLyr.transition = 0;
    } else {
      const float u = (float)dt / (float)LYRIC_ANIM_MS;
      e = u * u * (3.0f - 2.0f * u);
    }
  }
  const uint8_t mode = musicLyr.transition ? tr : 0;
  ui->fillRect(bandX, bandY, bandW, bandH, bandBg);
  ui->setClipRect(bandX, bandY, bandW, bandH);
  if (mode == 1) {
    // 前进一行：旧三行整体上滑并变暗，新三行从下方滑入
    const int oldDy = -(int)(e * (float)lineH + 0.5f);
    const int newDy = (int)((1.0f - e) * (float)lineH + 0.5f);
    const uint8_t f = (uint8_t)(e * 255.0f + 0.5f);
    musicDrawLyricTriplet(musicLyr.oldPrev, musicLyr.oldCur, musicLyr.oldNext, y0, lineH, oldDy,
                          blend565(C_HINT, bandBg, f), blend565(C_YELLOW, C_HINT, f), blend565(C_DIM, C_YELLOW, f), bandBg);
    musicDrawLyricTriplet(musicLyr.prev, musicLyr.cur, musicLyr.next, y0, lineH, newDy,
                          blend565(C_YELLOW, C_HINT, f), blend565(C_DIM, C_YELLOW, f), blend565(bandBg, C_DIM, f), bandBg);
  } else if (mode == 2) {
    // 后退一行：旧三行整体下滑并变暗，新三行从上方滑入
    const int oldDy = (int)(e * (float)lineH + 0.5f);
    const int newDy = -(int)((1.0f - e) * (float)lineH + 0.5f);
    const uint8_t f = (uint8_t)(e * 255.0f + 0.5f);
    musicDrawLyricTriplet(musicLyr.oldPrev, musicLyr.oldCur, musicLyr.oldNext, y0, lineH, oldDy,
                          blend565(C_HINT, C_YELLOW, f), blend565(C_YELLOW, C_DIM, f), blend565(C_DIM, bandBg, f), bandBg);
    musicDrawLyricTriplet(musicLyr.prev, musicLyr.cur, musicLyr.next, y0, lineH, newDy,
                          blend565(bandBg, C_HINT, f), blend565(C_HINT, C_YELLOW, f), blend565(C_YELLOW, C_DIM, f), bandBg);
  } else if (mode == 3) {
    // 切歌或大跳：旧三行淡出上移，新三行淡入落位
    if (e < 0.5f) {
      const uint8_t f = (uint8_t)(e * 2.0f * 255.0f + 0.5f);
      const int dy = -(int)(3.0f * e + 0.5f);
      musicDrawLyricTriplet(musicLyr.oldPrev, musicLyr.oldCur, musicLyr.oldNext, y0, lineH, dy,
                            blend565(C_HINT, bandBg, f), blend565(C_YELLOW, bandBg, f), blend565(C_DIM, bandBg, f), bandBg);
    } else {
      const uint8_t f = (uint8_t)((e - 0.5f) * 2.0f * 255.0f + 0.5f);
      const int dy = (int)(3.0f * (1.0f - e) + 0.5f);
      musicDrawLyricTriplet(musicLyr.prev, musicLyr.cur, musicLyr.next, y0, lineH, dy,
                            blend565(bandBg, C_HINT, f), blend565(bandBg, C_YELLOW, f), blend565(bandBg, C_DIM, f), bandBg);
    }
  } else {
    musicDrawLyricTriplet(musicLyr.prev, musicLyr.cur, musicLyr.next, y0, lineH, 0,
                          C_HINT, C_YELLOW, C_DIM, bandBg);
  }
  ui->clearClipRect();
}

// 底部时间 / 暂停提示（Font0）
static void musicDrawTimes(uint32_t now, int y, bool playing, const char* t1, const char* t2) {
  (void)now;
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(playing ? rgb565(255, 130, 190) : C_DIM, backdropColorAt(y + 4));
  ui->drawString(t1, 6, y);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_DIM, backdropColorAt(y + 4));
  ui->drawString(t2, 154, y);
  if (!playing) {
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(C_YELLOW, backdropColorAt(y + 4));
    ui->drawString("PAUSED", 80, y);
  }
}

// ================= v5.10.3 新增：8 套音乐播放器样式（9..16，保留原设计布局，只修复文字/律动/真实数据） =================
// 文字规则：纯 ASCII 用 Font0 1x（整数像素字，不缩放），中文用 efontCN_12 1x；所有文字限制在各自控件矩形内并裁剪，
// 超宽英文在框内横向滚动，中文超宽截断加 ..；不再用示例歌名/示例歌手/示例歌词充当固定界面元素。
static bool musAsciiOnly(const char* s) {
  if (!s) return true;
  for (const unsigned char* p = (const unsigned char*)s; *p; ++p) if (*p >= 0x80) return false;
  return true;
}
// 频谱归一化：sqrt 映射让小音量也能顶起柱体，静音严格为 0（去掉固定假动画）
static float musBandUnit(int i) {
  if (i < 0 || i >= (int)MUSIC_BAND_COUNT) return 0.0f;
  float v = musicSpecSmooth[i];
  if (v <= 1.0f) return 0.0f;
  if (v > 255.0f) v = 255.0f;
  return sqrtf(v / 255.0f);
}
static float musPeakUnit(int i) {
  if (i < 0 || i >= (int)MUSIC_BAND_COUNT) return 0.0f;
  float v = musicSpecPeak[i];
  if (v <= 1.0f) return 0.0f;
  if (v > 255.0f) v = 255.0f;
  return sqrtf(v / 255.0f);
}
static float musSample(float pos) {
  if (pos <= 0.0f) return musBandUnit(0);
  if (pos >= (float)(MUSIC_BAND_COUNT - 1)) return musBandUnit(MUSIC_BAND_COUNT - 1);
  const int i = (int)pos;
  const float f = pos - (float)i;
  return musBandUnit(i) * (1.0f - f) + musBandUnit(i + 1) * f;
}
static float musPeakSample(float pos) {
  if (pos <= 0.0f) return musPeakUnit(0);
  if (pos >= (float)(MUSIC_BAND_COUNT - 1)) return musPeakUnit(MUSIC_BAND_COUNT - 1);
  const int i = (int)pos;
  const float f = pos - (float)i;
  return musPeakUnit(i) * (1.0f - f) + musPeakUnit(i + 1) * f;
}
// 在矩形 [x,y,w,h] 内绘制一行清晰文字（align: 0 左 / 1 中 / 2 右），带裁剪与滚动
static void musLabel(uint32_t now, int x, int y, int w, int h, const char* src, uint16_t fg, uint16_t bg, uint8_t align) {
  const char* s = src ? src : "";
  if (!s[0] || w <= 2 || h <= 0) return;
  if (musAsciiOnly(s)) {
    char buf[96];
    strlcpy(buf, s, sizeof(buf));
    const int tw = (int)strlen(buf) * 6;
    ui->setClipRect(x, y, w, h);
    if (tw <= w) {
      const int oy = (h - 8) / 2;
      const int tx = (align == 1) ? (x + w / 2) : ((align == 2) ? (x + w) : x);
      const lgfx::textdatum_t dm = (align == 1) ? lgfx::textdatum_t::top_center
                                   : ((align == 2) ? lgfx::textdatum_t::top_right : lgfx::textdatum_t::top_left);
      drawPxF(tx, y + oy, buf, fg, bg, 1.0f, dm);
    } else {
      const int gap = 18;
      const int span = tw + gap;
      const int off = (int)((now / 55UL) % (uint32_t)span);
      const int ty = y + (h - 8) / 2;
      const int x0 = x - off;
      drawPxF(x0, ty, buf, fg, bg, 1.0f, lgfx::textdatum_t::top_left);
      if (x0 + tw < x + w) drawPxF(x0 + span, ty, buf, fg, bg, 1.0f, lgfx::textdatum_t::top_left);
    }
    ui->clearClipRect();
  } else {
    char buf[96];
    int maxCols = (w + 2) / 6;
    if (maxCols < 4) maxCols = 4;
    fitUtf8(buf, sizeof(buf), s, maxCols, true);
    const int oy = (h - 12) / 2;
    const int tx = (align == 1) ? (x + w / 2) : ((align == 2) ? (x + w) : x);
    const lgfx::textdatum_t dm = (align == 1) ? lgfx::textdatum_t::top_center
                                 : ((align == 2) ? lgfx::textdatum_t::top_right : lgfx::textdatum_t::top_left);
    ui->setClipRect(x, y, w, h);
    drawCn(tx, y + (oy < 0 ? 0 : oy), buf, fg, bg, dm);
    ui->clearClipRect();
  }
}
static const char* musTitleStr() { return musicTelemetry.title[0] ? musicTelemetry.title : "MUSIC PLAYER"; }
static const char* musArtistStr() { return musicTelemetry.artist[0] ? musicTelemetry.artist : "UNKNOWN ARTIST"; }
static void musTitle(uint32_t now, int x, int y, int w, int h, uint16_t fg, uint16_t bg, uint8_t align) {
  if (musicShow(MV_TITLE)) musLabel(now, x, y, w, h, musTitleStr(), fg, bg, align);
}
static void musArtist(uint32_t now, int x, int y, int w, int h, uint16_t fg, uint16_t bg, uint8_t align) {
  if (musicShow(MV_ARTIST)) musLabel(now, x, y, w, h, musArtistStr(), fg, bg, align);
}
static void musLyric(uint32_t now, int x, int y, int w, int h, uint16_t fg, uint16_t bg) {
  if (!musicShow(MV_LYRICS)) return;
  const char* s = musicTelemetry.lyricCur[0] ? musicTelemetry.lyricCur : "纯音乐 / 暂无歌词";
  musLabel(now, x, y, w, h, s, fg, bg, 1);
}
static void musTimeSlash(const char* t1, const char* t2, int xRight, int y, uint16_t fg, uint16_t bg) {
  if (!musicShow(MV_TIMES)) return;
  char tm[24];
  snprintf(tm, sizeof(tm), "%s / %s", t1, t2);
  drawPxF(xRight, y, tm, fg, bg, 1.0f, lgfx::textdatum_t::top_right);
}
static void musTimeSingle(const char* t, int x, int y, uint16_t fg, uint16_t bg, lgfx::textdatum_t dt = lgfx::textdatum_t::top_left) {
  if (!musicShow(MV_TIMES)) return;
  drawPxF(x, y, t, fg, bg, 1.0f, dt);
}
static void musSegProgress(int x, int y, int w, int h, int pct, int segs, uint16_t fill, uint16_t fillHi, uint16_t track) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  ui->fillRoundRect(x, y, w, h, (h >= 5) ? 2 : 1, track);
  const int inner = w - 2;
  const int gap = 1;
  const int segW = (inner - (segs - 1) * gap) / segs;
  if (segW <= 0) return;
  for (int i = 0; i < segs; i++) {
    const int sx = x + 1 + i * (segW + gap);
    const bool on = (i + 0.5f) * 100.0f / (float)segs <= (float)pct;
    ui->fillRect(sx, y + 1, segW, h - 2, on ? fill : blend565(track, fill, 38));
    if (on) ui->fillRect(sx, y + 1, segW, 1, fillHi);
  }
}

// 样式 9：复古卡片（保留奶油卡片/对称音频柱/分段进度/歌词卡布局，只做清晰文字 + 真实数据柱）
static void drawMusicStyle9(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)beat; (void)level;
  const uint16_t bg = rgb565(234, 224, 196);
  const uint16_t bgHi = rgb565(246, 238, 214);
  const uint16_t dark = rgb565(58, 36, 22);
  const uint16_t mid = rgb565(122, 88, 54);
  const uint16_t pale = rgb565(204, 186, 150);
  const uint16_t paleHi = rgb565(222, 208, 176);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->drawRoundRect(1, 1, 158, 126, 5, dark);
  ui->drawRoundRect(2, 2, 156, 124, 4, blend565(bg, dark, 45));
  ui->fillRect(24, 0, 112, 19, bg);
  ui->drawLine(24, 18, 18, 11, dark);
  ui->drawLine(18, 11, 18, 2, dark);
  ui->drawLine(136, 18, 142, 11, dark);
  ui->drawLine(142, 11, 142, 2, dark);
  // 顶部：歌名 / 歌手 / 时间（真实数据，各占独立矩形）
  musTitle(now, 28, 4, 104, 12, dark, bg, 1);
  musArtist(now, 14, 15, 60, 12, mid, bg, 0);
  if (musicShow(MV_TIMES)) {
    char tm[24];
    snprintf(tm, sizeof(tm), "%s/%s", t1, t2);
    drawPxF(154, 17, tm, dark, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  ui->fillRect(14, 28, 132, 1, blend565(bg, dark, 70));
  // 中央对称音频柱（严格由 16 段频谱插值，去掉固定 ripple 动画，振幅加大）
  const int baseY = 60;
  ui->fillRect(15, baseY, 130, 1, blend565(bg, dark, 80));
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < 42; i++) {
      const int x = 17 + i * 3;
      const float pos = (float)i * 15.0f / 41.0f;
      const float v = musSample(pos);
      int h = (int)(v * 25.0f + 0.5f);
      if (h > 26) h = 26;
      const int gh = 4 + (int)(((uint32_t)(i * 37 + 11) % 15u));
      ui->fillRect(x, baseY - gh, 2, gh, (i & 1) ? pale : paleHi);
      if (h > 0) {
        ui->fillRect(x, baseY - h, 2, h, dark);
        ui->drawPixel(x, baseY - h, mid);
        const int lh = (h * 4) / 5;
        for (int k = 0; k < lh; k += 2) {
          const uint16_t c = (k < lh / 3) ? mid : ((k < (lh * 2) / 3) ? blend565(mid, paleHi, 90) : paleHi);
          ui->fillRect(x, baseY + 1 + k, 2, (k + 2 <= lh) ? 2 : 1, c);
        }
      }
      const float pv = musPeakSample(pos);
      const int ph = (int)(pv * 25.0f + 0.5f);
      if (ph > h + 1) ui->fillRect(x, baseY - ph, 2, 1, mid);
    }
  }
  // 两侧小箭头
  for (int side = 0; side < 2; side++) {
    const int x = side ? 150 : 4;
    ui->fillRoundRect(x, 53, 8, 14, 2, paleHi);
    ui->drawRoundRect(x, 53, 8, 14, 2, blend565(bg, dark, 80));
    const uint16_t ac = blend565(dark, mid, 90);
    if (side == 0) {
      ui->drawLine(x + 5, 57, x + 2, 60, ac); ui->drawLine(x + 5, 63, x + 2, 60, ac);
      ui->drawLine(x + 3, 57, x + 1, 60, ac); ui->drawLine(x + 3, 63, x + 1, 60, ac);
    } else {
      ui->drawLine(x + 2, 57, x + 5, 60, ac); ui->drawLine(x + 2, 63, x + 5, 60, ac);
      ui->drawLine(x + 4, 57, x + 6, 60, ac); ui->drawLine(x + 4, 63, x + 6, 60, ac);
    }
  }
  // 进度条 + 时间
  if (musicShow(MV_TIMES)) {
    drawPxF(5, 86, t1, dark, bg, 1.0f);
    drawPxF(155, 86, t2, dark, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  if (musicShow(MV_PROGRESS)) {
    musSegProgress(40, 88, 82, 6, pct, 10, dark, mid, paleHi);
    ui->drawRoundRect(40, 88, 82, 6, 2, blend565(bg, dark, 120));
  }
  for (int x = 8; x <= 150; x += 3) ui->drawPixel(x, 99, blend565(bg, dark, 110));
  ui->fillRect(6, 98, 2, 2, mid); ui->fillRect(151, 98, 2, 2, mid);
  if (musicShow(MV_LYRICS)) {
    ui->fillRoundRect(8, 104, 144, 20, 3, bgHi);
    ui->drawRoundRect(8, 104, 144, 20, 3, blend565(bg, dark, 90));
    musLyric(now, 12, 104, 136, 20, dark, bgHi);
  }
}

// 磁带卷轴图案（复古磁带样式专用，随音乐转动）
static void drawCassetteReel(int cx, int cy, int r, float ang, uint16_t cDark, uint16_t cRust, uint16_t cOrange, uint16_t cCream) {
  const float RPI = 3.14159265f;
  ui->fillCircle(cx, cy, r, cDark);
  ui->drawCircle(cx, cy, r, blend565(cRust, cDark, 80));
  ui->fillCircle(cx, cy, r - 2, cDark);
  ui->fillCircle(cx, cy, r - 4, cRust);
  ui->fillCircle(cx, cy, r - 5, blend565(cRust, cOrange, 110));
  for (int k = 0; k < 6; k++) {
    const float a = ang + (float)k * (RPI / 3.0f);
    const float da = 0.27f;
    const int rr = r - 5;
    ui->fillTriangle(cx, cy, cx + (int)(cosf(a - da) * rr), cy + (int)(sinf(a - da) * rr),
                     cx + (int)(cosf(a + da) * rr), cy + (int)(sinf(a + da) * rr), cDark);
  }
  ui->fillCircle(cx, cy, r - 11, cCream);
  ui->drawCircle(cx, cy, r - 10, cOrange);
  ui->fillCircle(cx, cy, r - 13, cDark);
  ui->drawCircle(cx, cy, r - 13, cOrange);
  for (int k = 0; k < 5; k++) {
    const float a = ang * 1.4f + (float)k * (2.0f * RPI / 5.0f);
    ui->fillCircle(cx + (int)(cosf(a) * (float)(r - 16)), cy + (int)(sinf(a) * (float)(r - 16)), 2, cOrange);
  }
  ui->fillCircle(cx, cy, 3, cDark);
  ui->fillCircle(cx, cy, 2, cRust);
}

// 样式 10：复古磁带（保留磁带窗/双卷轴/底部滑块布局；标题移到顶部标签，底部卡片只放歌词，不再重叠）
static void drawMusicStyle10(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  const uint16_t bg = rgb565(236, 224, 194);
  const uint16_t bgHi = rgb565(246, 236, 210);
  const uint16_t dark = rgb565(46, 28, 18);
  const uint16_t win = rgb565(62, 42, 28);
  const uint16_t rust = rgb565(82, 48, 30);
  const uint16_t orange = rgb565(228, 116, 44);
  const uint16_t orangeHi = rgb565(246, 158, 72);
  const uint16_t cream = rgb565(244, 230, 202);
  static float reelAng = 0.0f;
  static uint32_t reelLast = 0;
  if (reelLast == 0) reelLast = now;
  uint32_t dt = (uint32_t)(now - reelLast);
  reelLast = now;
  if (dt > 100UL) dt = 100UL;
  if (playing) {
    reelAng += (float)dt * 0.001f * (1.2f + 3.6f * level + 2.4f * beat);
    if (reelAng > 6.2831853f) reelAng -= 6.2831853f;
  }
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int i = 0; i < 48; i++) {
    const uint32_t h = (uint32_t)(i + 9) * 2654435761u;
    ui->drawPixel((int)((h >> 8) % 160u), (int)((h >> 18) % 128u), blend565(bg, dark, 18));
  }
  ui->drawRoundRect(1, 1, 158, 126, 5, dark);
  ui->drawRoundRect(2, 2, 156, 124, 4, blend565(bg, dark, 50));
  auto screw = [&](int x, int y) {
    ui->fillCircle(x, y, 3, blend565(bg, dark, 90));
    ui->drawCircle(x, y, 3, dark);
    ui->drawLine(x - 1, y, x + 1, y, dark);
    ui->drawLine(x, y - 1, x, y + 1, dark);
  };
  screw(5, 5); screw(154, 5); screw(5, 122); screw(154, 122);
  // 顶部标签：真实歌名 + 右侧 SIDE A（保留磁带风格，不再显示示例歌名）
  ui->fillRoundRect(8, 8, 108, 12, 3, blend565(bgHi, orange, 30));
  ui->drawRoundRect(8, 8, 108, 12, 3, dark);
  musTitle(now, 12, 8, 100, 12, dark, blend565(bgHi, orange, 30), 0);
  drawPxF(154, 10, "SIDE A", dark, bg, 1.0f, lgfx::textdatum_t::top_right);

  // 磁带窗（保留原位置/大小；卷轴下移 2px 给顶部标签让位）
  ui->fillRoundRect(8, 22, 144, 71, 6, dark);
  ui->fillRoundRect(10, 24, 140, 67, 5, win);
  ui->drawRoundRect(11, 25, 138, 65, 4, blend565(rust, orange, 80));
  ui->fillRect(16, 29, 6, 5, orangeHi);
  ui->fillRect(17, 30, 4, 2, orange);
  // 窗口内：歌手 + 时间标签（各自成框，文字裁剪）
  ui->fillRoundRect(40, 24, 72, 11, 2, cream);
  ui->drawRoundRect(40, 24, 72, 11, 2, rust);
  musArtist(now, 43, 24, 66, 11, dark, cream, 1);
  ui->fillRoundRect(116, 24, 34, 11, 2, cream);
  ui->drawRoundRect(116, 24, 34, 11, 2, rust);
  musTimeSingle(t1, 133, 26, dark, cream, lgfx::textdatum_t::top_center);
  // 两个卷轴（仅播放时随音量/节拍旋转，暂停即停）
  drawCassetteReel(45, 57, 22, reelAng, dark, rust, orange, cream);
  drawCassetteReel(113, 57, 22, reelAng * 0.93f + 0.5f, dark, rust, orange, cream);
  // 窗口底部动态振频（按真实频谱插值，去掉固定正弦）
  const int waveY = 86;
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < 42; i++) {
      const float pos = (float)i * 15.0f / 41.0f;
      const float v = musSample(pos);
      int h = (int)(v * 6.0f + 0.5f);
      if (h > 6) h = 6;
      const int x = 15 + i * 3;
      ui->fillRect(x, waveY - h + 1, 2, h, (h > 0) ? orange : blend565(win, orange, 35));
      if (h > 0) ui->drawPixel(x, waveY - h + 1, orangeHi);
    }
  }
  ui->fillRect(80, 80, 1, 8, blend565(dark, orange, 90));
  // 底部时间与进度滑块（只有一个随进度移动的滑块）
  musTimeSingle(t1, 6, 95, dark, bg);
  musTimeSingle(t2, 154, 95, dark, bg, lgfx::textdatum_t::top_right);
  ui->fillRoundRect(39, 94, 84, 13, 3, bgHi);
  ui->drawRoundRect(39, 94, 84, 13, 3, dark);
  ui->fillRoundRect(42, 99, 78, 4, 2, rgb565(210, 196, 164));
  ui->drawRoundRect(42, 99, 78, 4, 2, blend565(bg, dark, 100));
  if (musicShow(MV_PROGRESS)) {
    int kx = 42 + (78 * pct) / 100;
    if (kx < 46) kx = 46;
    if (kx > 116) kx = 116;
    ui->fillRect(44, 100, kx - 44, 2, orange);
    ui->fillRoundRect(kx - 4, 96, 9, 10, 2, orange);
    ui->drawRoundRect(kx - 4, 96, 9, 10, 2, dark);
    ui->fillRect(kx - 2, 97, 5, 1, orangeHi);
  }
  // 底部歌词卡片（只放歌词，不再和歌名在同一张小卡里叠字）
  if (musicShow(MV_LYRICS)) {
    ui->fillRoundRect(16, 108, 128, 17, 3, bgHi);
    ui->drawRoundRect(16, 108, 128, 17, 3, blend565(bg, dark, 110));
    musLyric(now, 20, 108, 120, 17, rust, bgHi);
  }
}

// 样式 11：宇宙星神（保留声呐圆盘/扫描线/右侧电平条布局；以 16 段径向频谱为主体，扫描线仅播放时转动）
static void drawMusicStyle11(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  const uint16_t bg = rgb565(5, 13, 6);
  const uint16_t lime = rgb565(156, 240, 58);
  const uint16_t limeHi = rgb565(214, 250, 104);
  const uint16_t dim = rgb565(24, 72, 26);
  const uint16_t dim2 = rgb565(12, 36, 16);
  const uint16_t mid = rgb565(72, 150, 40);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 顶部：真实歌名 / 歌手（时间保留在底部进度条两侧，避免重复）
  musTitle(now, 5, 3, 146, 12, lime, bg, 0);
  musArtist(now, 5, 14, 146, 12, mid, bg, 0);

  const int cx = 80, cy = 57;
  // 外部虚线弧（静态底图）
  for (int side = 0; side < 2; side++) {
    for (int a = 0; a < 70; a += 5) {
      const float ang = (side == 0 ? (2.25f + (float)a * 0.017f) : (-0.85f + (float)a * 0.017f));
      const int px = cx + (int)(cosf(ang) * 59.0f), py = cy + (int)(sinf(ang) * 40.0f);
      ui->drawPixel(px, py, (a % 4 == 0) ? mid : dim);
    }
  }
  // 同心参考环
  for (int k = 0; k < 2; k++) {
    const int r = (k == 0) ? 18 : 27;
    for (int a = 0; a < 360; a += 5) {
      const float ar = (float)a * 0.0174533f;
      ui->drawPixel(cx + (int)(cosf(ar) * (float)r), cy + (int)(sinf(ar) * (float)r), dim2);
    }
  }
  // 扫描线与拖尾：只有播放时才前进（暂停即静止）
  static float sweep = 0.0f;
  static uint32_t sweepLast = 0;
  if (sweepLast == 0) sweepLast = now;
  uint32_t sdt = (uint32_t)(now - sweepLast);
  sweepLast = now;
  if (sdt > 100UL) sdt = 100UL;
  if (playing) {
    sweep += (float)sdt * 0.001f * (1.3f + 2.0f * level + 1.2f * beat);
    if (sweep > 6.2831853f) sweep -= 6.2831853f;
  }
  for (int k = 0; k < 5; k++) {
    const float a = sweep - (float)k * 0.06f;
    const uint16_t c = (k == 0) ? limeHi : ((k == 1) ? lime : ((k == 2) ? mid : dim));
    const int rr = (k == 0) ? 32 : (30 - k * 2);
    ui->drawLine(cx, cy, cx + (int)(cosf(a) * (float)rr), cy + (int)(sinf(a) * (float)rr), c);
  }
  // 中央十字
  ui->fillRect(cx - 5, cy, 11, 1, mid);
  ui->fillRect(cx, cy - 5, 1, 11, mid);
  ui->fillRect(cx - 2, cy - 2, 5, 5, bg);
  ui->fillRect(cx, cy, 1, 1, lime);
  // 16 段环形频谱（主视觉）：由中心向外伸出，长度随真实频段 0..20px
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const float ang = -1.5707963f + (float)i * (6.2831853f / 16.0f);
      const float ca = cosf(ang), sa = sinf(ang);
      const float v = musBandUnit(i);
      const float pv = musPeakUnit(i);
      const int r0 = 10;
      const int len = (int)(v * 20.0f + 0.5f);
      const int r1 = r0 + len;
      const uint16_t c = (v > 0.78f) ? limeHi : ((v > 0.35f) ? lime : mid);
      const int nx = (int)(-sa), ny = (int)(ca);
      if (len > 0) {
        for (int o = 0; o <= 1; o++) {
          ui->drawLine(cx + (int)(ca * (float)r0) + nx * o, cy + (int)(sa * (float)r0) + ny * o,
                       cx + (int)(ca * (float)r1) + nx * o, cy + (int)(sa * (float)r1) + ny * o, c);
        }
        ui->fillRect(cx + (int)(ca * (float)r1), cy + (int)(sa * (float)r1), 2, 2, limeHi);
      }
      const int pr = r0 + (int)(pv * 20.0f + 0.5f) + 2;
      if (pr > r1 + 1 && pr <= 34) ui->fillRect(cx + (int)(ca * (float)pr), cy + (int)(sa * (float)pr), 2, 2, lime);
    }
  }
  // 右侧竖向电平条（随音量/节拍）
  const int bars = 22;
  const int lit = clampInt((int)((level * 0.75f + beat * 0.25f) * (float)bars), 0, bars);
  for (int k = 0; k < bars; k++) {
    const int y = 92 - k * 3;
    ui->fillRect(153, y, 3, 2, (k < lit) ? ((k > bars - 5) ? limeHi : lime) : dim2);
  }
  // 进度条 + 时间（保持原位置）
  if (musicShow(MV_TIMES)) {
    drawPxF(4, 96, t1, lime, bg, 1.0f);
    drawPxF(156, 96, t2, lime, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  ui->fillRect(40, 99, 80, 2, dim2);
  if (musicShow(MV_PROGRESS)) {
    const int fw = (80 * pct) / 100;
    if (fw > 0) ui->fillRect(40, 99, fw, 2, lime);
    int kx = 40 + fw;
    if (kx < 41) kx = 41;
    if (kx > 119) kx = 119;
    ui->fillRect(kx - 1, 98, 3, 4, limeHi);
  }
  // 底部歌词条
  if (musicShow(MV_LYRICS)) {
    ui->fillRoundRect(6, 105, 148, 19, 2, rgb565(8, 22, 10));
    ui->drawRoundRect(6, 105, 148, 19, 2, dim2);
    musLyric(now, 10, 105, 140, 19, lime, rgb565(8, 22, 10));
  }
}

// 样式 12：模拟声呐（保留 NOVA SCAN 示波面板/刻度/滑块/歌词布局；波形改为由真实频谱插值驱动的高振幅波形）
static void drawMusicStyle12(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)beat; (void)level;
  const uint16_t bg = rgb565(5, 17, 22);
  const uint16_t cyan = rgb565(86, 234, 230);
  const uint16_t pale = rgb565(214, 250, 250);
  const uint16_t blue = rgb565(44, 150, 172);
  const uint16_t dim = rgb565(20, 72, 78);
  const uint16_t dim2 = rgb565(10, 38, 44);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 24; y < 104; y += 8) ui->fillRect(4, y, 152, 1, rgb565(7, 26, 32));
  musTitle(now, 5, 4, 80, 12, cyan, bg, 0);
  musTimeSlash(t1, t2, 155, 5, cyan, bg);
  // 背景包络折线
  const uint16_t envCol = rgb565(12, 46, 52);
  for (int k = 0; k < 3; k++) {
    const int yL = 40 + k * 7, yR = 55 + k * 3;
    ui->drawLine(8, yL, 152, yR, envCol);
    ui->drawLine(8, 128 - yL, 152, 128 - yR, envCol);
  }
  // 左右刻度
  for (int y = 30; y <= 100; y += 7) {
    ui->fillRect(3, y, 2, 1, dim);
    ui->fillRect(155, y, 2, 1, dim);
  }
  const int cy = 64;
  ui->fillRect(20, 64, 120, 1, dim2);
  // 数据驱动的示波柱：x 轴映射 16 段频谱，上振幅 0..30px、下振幅略短，峰值帽实时跟随
  if (musicShow(MV_SPECTRUM)) {
    for (int x = 10; x <= 150; x += 2) {
      const float pos = (float)(x - 10) * 15.0f / 140.0f;
      const float v = musSample(pos);
      const float pv = musPeakSample(pos);
      int h = (int)(v * 30.0f + 0.5f);
      if (h > 30) h = 30;
      const int hd = (h * 3) / 4;
      if (h > 0) {
        ui->drawLine(x, cy, x, cy - h, (h > 18) ? pale : cyan);
        ui->drawLine(x + 1, cy, x + 1, cy - (h * 2) / 3, (h > 12) ? cyan : blue);
        if (hd > 1) ui->drawLine(x, cy, x, cy + hd, (h > 12) ? cyan : dim);
        if (h > 15) ui->fillRect(x, cy - h, 2, 1, pale);
      } else {
        ui->drawPixel(x, cy, dim2);
      }
      const int ph = (int)(pv * 30.0f + 0.5f);
      if (ph > h + 1) ui->fillRect(x, cy - ph, 2, 1, pale);
    }
  }
  // 时间 + 时间轴滑块
  if (musicShow(MV_TIMES)) {
    drawPxF(4, 103, t1, cyan, bg, 1.0f);
    drawPxF(156, 103, t2, cyan, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  for (int x = 40; x <= 132; x += 3) ui->drawPixel(x, 105, dim);
  ui->fillRect(39, 102, 1, 5, cyan);
  ui->fillRect(132, 102, 1, 5, cyan);
  if (musicShow(MV_PROGRESS)) {
    const int kx = 40 + (88 * pct) / 100;
    if (kx > 40) ui->fillRect(40, 105, kx - 40, 1, blue);
    ui->fillRect(kx - 2, 101, 5, 7, cyan);
    ui->fillRect(kx - 1, 102, 3, 5, pale);
  }
  // 歌词条
  if (musicShow(MV_LYRICS)) {
    ui->fillRect(4, 112, 152, 14, rgb565(6, 24, 28));
    musLyric(now, 8, 112, 144, 14, pale, rgb565(6, 24, 28));
  }
}

// 样式 13：绿野仙踪（保留 VFD 点阵频谱/右侧电平条/底部进度歌词布局；全高 15 行点阵 + 数据包络线，去掉固定正弦）
static void drawMusicStyle13(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)beat; (void)level;
  const uint16_t bg = rgb565(4, 11, 5);
  const uint16_t yellow = rgb565(240, 220, 72);
  const uint16_t lime = rgb565(172, 236, 56);
  const uint16_t green = rgb565(56, 158, 46);
  const uint16_t dimG = rgb565(10, 36, 16);
  const uint16_t red = rgb565(240, 68, 50);
  const uint16_t orange = rgb565(246, 150, 42);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->drawRoundRect(2, 2, 156, 124, 6, rgb565(12, 30, 14));
  // 顶部：真实歌名 / 歌手 / 峰值
  musTitle(now, 10, 4, 100, 12, yellow, bg, 0);
  musArtist(now, 112, 4, 44, 12, lime, bg, 2);
  float peakF = 0.0f;
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) if (musicSpecPeak[i] > peakF) peakF = musicSpecPeak[i];
  char pkb[16];
  snprintf(pkb, sizeof(pkb), "PEAK %d", (int)(peakF * 100.0f / 255.0f));
  drawPxF(155, 16, pkb, blend565(yellow, lime, 100), bg, 1.0f, lgfx::textdatum_t::top_right);
  // 16 列 VFD 点阵频谱（全高 15 行，每列两枚点）
  int topY[16];
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = 11 + i * 8;
      const float v = musBandUnit(i);
      const float pv = musPeakUnit(i);
      int rows = (int)(v * 15.0f + 0.5f);
      if (rows > 15) rows = 15;
      for (int r = 0; r < 15; r++) {
        const int y = 81 - r * 3;
        uint16_t c = dimG;
        if (r < rows) {
          const float tt = (float)r / 11.0f;
          c = blend565(lime, green, (uint8_t)((tt > 1.0f ? 1.0f : tt) * 180.0f));
          c = blend565(c, yellow, (uint8_t)((r == rows - 1) ? 115.0f : (10.0f + r * 5.0f)));
          if (r == rows - 1) c = blend565(c, rgb565(250, 250, 210), 100);
        }
        ui->fillRect(x, y, 2, 2, c);
        ui->fillRect(x + 4, y, 2, 2, c);
      }
      const int pRow = (int)(pv * 14.0f + 0.5f);
      if (pv > 0.04f && pRow >= rows) {
        const int py = 81 - pRow * 3;
        ui->fillRect(x, py, 2, 2, yellow);
        ui->fillRect(x + 4, py, 2, 2, yellow);
      }
      topY[i] = (rows > 0) ? (81 - (rows - 1) * 3) : 84;
    }
    // 横贯频谱的黄色包络线（连接各列顶端，随数据起伏）
    for (int i = 0; i < 15; i++) {
      const int xa = 11 + i * 8 + 3, xb = xa + 8;
      ui->drawLine(xa, topY[i], xb, topY[i + 1], yellow);
      ui->fillRect(xa - 1, topY[i] - 1, 2, 2, rgb565(255, 248, 180));
    }
    ui->fillRect(11 + 15 * 8 + 2, topY[15] - 1, 2, 2, rgb565(255, 248, 180));
  } else {
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = 11 + i * 8;
      for (int r = 0; r < 15; r++) {
        const int y = 81 - r * 3;
        ui->fillRect(x, y, 2, 2, dimG);
        ui->fillRect(x + 4, y, 2, 2, dimG);
      }
    }
  }
  // 右侧峰值柱（保持原位）
  const int meterX = 146, meterBottom = 82, segs = 18;
  const int lit = clampInt((int)((level * 0.7f + peakF / 255.0f * 0.3f) * (float)segs), 0, segs);
  for (int k = 0; k < segs; k++) {
    const int y = meterBottom - k * 3 - 2;
    uint16_t c = dimG;
    if (k < lit) {
      if (k < 7) c = green;
      else if (k < 11) c = blend565(lime, yellow, 120);
      else if (k < 15) c = yellow;
      else c = red;
    }
    ui->fillRect(meterX, y, 6, 2, c);
  }
  // 底部小刻度标记
  for (int i = 0; i < 16; i++) {
    const uint32_t h = (uint32_t)(i + 1) * 2654435761u;
    const bool hot = ((h >> 8) % 5u) == 0;
    const uint16_t c = hot ? red : ((h & 3u) ? orange : rgb565(80, 44, 20));
    const int hh = 1 + (int)((h >> 12) % 3u);
    ui->fillRect(16 + i * 8, 85 - hh, 2, hh, c);
  }
  // 进度条 + 时间
  ui->fillRect(12, 90, 136, 5, dimG);
  if (musicShow(MV_PROGRESS)) {
    const int fw = (136 * pct) / 100;
    if (fw > 0) {
      ui->fillRect(12, 90, fw, 5, green);
      ui->fillRect(12, 90, fw, 2, lime);
    }
  }
  if (musicShow(MV_TIMES)) {
    drawPxF(10, 97, t1, yellow, bg, 1.0f);
    drawPxF(148, 97, t2, yellow, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  // 底部歌词卡片
  if (musicShow(MV_LYRICS)) {
    ui->fillRoundRect(6, 106, 148, 18, 3, rgb565(6, 17, 7));
    ui->drawRoundRect(6, 106, 148, 18, 3, dimG);
    musLyric(now, 10, 106, 140, 18, lime, rgb565(6, 17, 7));
  }
}

// 样式 14：调节器（保留橄榄绿双组电平柱面板/分段进度/歌词布局；清理背景杂点，16 段全部接入真实频谱）
static void drawMusicStyle14(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)beat; (void)level;
  const uint16_t bg = rgb565(132, 138, 86);
  const uint16_t frame = rgb565(52, 62, 38);
  const uint16_t deep = rgb565(80, 90, 54);
  const uint16_t cellBg = rgb565(64, 74, 44);
  const uint16_t lime = rgb565(230, 236, 176);
  const uint16_t limeDim = rgb565(160, 178, 104);
  const uint16_t cream = rgb565(238, 242, 218);
  const uint16_t shadow = rgb565(34, 44, 26);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRoundRect(2, 2, 156, 124, 8, deep);
  ui->drawRoundRect(2, 2, 156, 124, 8, frame);
  ui->fillRoundRect(4, 4, 152, 120, 7, bg);
  ui->drawRoundRect(4, 4, 152, 120, 7, blend565(bg, frame, 120));
  // 顶部：真实歌名 / 歌手（单层清晰文字，无重影）
  musTitle(now, 12, 7, 136, 12, cream, bg, 0);
  musArtist(now, 12, 20, 100, 12, limeDim, bg, 0);
  ui->fillRect(10, 33, 140, 1, frame);
  // 两组方格均衡器：左组 band 0..7，右组 band 8..15（全部真实数据）
  const int colTop = 35, colH = 43, rows = 10;
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < 16; i++) {
      const int x = ((i < 8) ? 16 : 88) + (i % 8) * 8;
      const float v = musBandUnit(i);
      const float pv = musPeakUnit(i);
      int cells = (int)(v * (float)rows + 0.5f);
      if (cells > rows) cells = rows;
      ui->fillRoundRect(x - 1, colTop, 8, colH, 1, frame);
      ui->fillRoundRect(x, colTop + 1, 6, colH - 2, 1, cellBg);
      for (int k = 0; k < rows; k++) {
        const int y = colTop + colH - 4 - k * 4;
        ui->fillRect(x, y, 6, 3, cellBg);
        if (k < cells) {
          const uint16_t c = blend565(lime, limeDim, (uint8_t)((9 - k) * 16));
          ui->fillRect(x, y, 6, 3, c);
          ui->fillRect(x + 1, y, 4, 1, (k == cells - 1) ? cream : blend565(c, cream, 150));
        }
      }
      const int pRow = (int)(pv * (float)(rows - 1) + 0.5f);
      if (pv > 0.04f && pRow >= cells) {
        const int py = colTop + colH - 4 - pRow * 4;
        ui->fillRect(x, py, 6, 1, cream);
      }
    }
  } else {
    for (int i = 0; i < 16; i++) {
      const int x = ((i < 8) ? 16 : 88) + (i % 8) * 8;
      ui->fillRoundRect(x - 1, colTop, 8, colH, 1, frame);
      ui->fillRoundRect(x, colTop + 1, 6, colH - 2, 1, cellBg);
      for (int k = 0; k < rows; k++) ui->fillRect(x, colTop + colH - 4 - k * 4, 6, 3, cellBg);
    }
  }
  // 中缝分隔
  ui->fillRect(79, colTop, 1, colH, blend565(bg, frame, 90));
  // 进度条 + 时间（左右时间与进度框留出间距，文字不压线）
  if (musicShow(MV_TIMES)) {
    drawPxF(6, 90, t1, cream, bg, 1.0f);
    drawPxF(154, 90, t2, cream, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  if (musicShow(MV_PROGRESS)) {
    ui->fillRoundRect(40, 90, 82, 9, 2, frame);
    musSegProgress(40, 90, 82, 9, pct, 12, lime, cream, cellBg);
  }
  ui->fillRect(10, 103, 140, 1, frame);
  // 歌词
  musLyric(now, 10, 108, 140, 15, cream, bg);
}

// 样式 15：赛博点整（保留大网格面板 + 右侧小频谱双栏布局；大面板改为 16 段真实频谱律动块，去掉自走滚动）
static void drawMusicStyle15(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)level;
  const uint16_t bg = rgb565(16, 10, 28);
  const uint16_t panel = rgb565(20, 13, 34);
  const uint16_t cellBg = rgb565(30, 20, 54);
  const uint16_t purple = rgb565(126, 86, 240);
  const uint16_t dim = rgb565(42, 28, 68);
  const uint16_t pink = rgb565(240, 58, 168);
  const uint16_t cyan = rgb565(70, 222, 230);
  const uint16_t teal = rgb565(44, 170, 190);
  const uint16_t white = rgb565(226, 232, 244);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 4; y < 128; y += 6) for (int x = ((y / 6) & 1) * 3; x < 160; x += 6) ui->drawPixel(x, y, rgb565(24, 16, 42));
  // 顶部信息（中文 12px 歌名/歌手也不重叠：标题 2..14，歌手 14..26，时间在右侧独立列）
  musTitle(now, 8, 2, 144, 12, pink, bg, 0);
  musArtist(now, 8, 14, 74, 12, cyan, bg, 0);
  musTimeSlash(t1, t2, 152, 16, white, bg);

  // 左侧大网格面板（y 下移 4px 给两行标题让位）：16 列 × 9 行，每列对应一个真实频段
  ui->fillRoundRect(7, 29, 117, 57, 2, panel);
  ui->drawRoundRect(7, 29, 117, 57, 2, blend565(purple, bg, 130));
  const int x0 = 11, step = 7, rows = 9, bottomTop = 78;
  for (int c = 0; c < 16; c++) {
    const int x = x0 + c * step;
    const float v = musBandUnit(c);
    const float pv = musPeakUnit(c);
    int lit = (int)(v * (float)rows + 0.5f);
    if (lit > rows) lit = rows;
    for (int r = 0; r < rows; r++) {
      const int y = bottomTop - r * 6;
      ui->fillRect(x, y, 5, 4, cellBg);
    }
    for (int r = 0; r < lit; r++) {
      const int y = bottomTop - r * 6;
      uint16_t col;
      if (r < 3) col = (c & 1) ? cyan : teal;
      else if (r < 6) col = purple;
      else col = pink;
      if (r == lit - 1) col = blend565(col, white, 95);
      else if (beat > 0.25f) col = blend565(col, white, (uint8_t)(beat * 45.0f));
      ui->fillRect(x, y, 5, 4, col);
      ui->fillRect(x, y, 5, 1, blend565(col, white, 110));
      ui->fillRect(x, y + 3, 5, 1, blend565(col, bg, 90));
    }
    const int pRow = (int)(pv * (float)(rows - 1) + 0.5f);
    if (pv > 0.04f && pRow >= lit) {
      const int py = bottomTop - pRow * 6;
      ui->fillRect(x, py, 5, 1, white);
    }
  }
  // 右侧小频谱（保留四列点阵，取 4 个代表频段 2/6/10/14，真实数据驱动）
  ui->fillRoundRect(127, 29, 24, 57, 2, rgb565(17, 11, 32));
  ui->drawRoundRect(127, 29, 24, 57, 2, blend565(purple, bg, 140));
  const int mBands[4] = {2, 6, 10, 14};
  const int mX[4] = {131, 136, 141, 146};
  int maxRow = 0;
  for (int i = 0; i < 4; i++) {
    const int bandRows = (int)(musBandUnit(mBands[i]) * 16.0f + 0.5f);
    if (bandRows > maxRow) maxRow = bandRows;
    for (int r = 0; r < 16; r++) {
      const int y = 80 - r * 3;
      uint16_t c = rgb565(22, 20, 48);
      if (r < bandRows) c = (r < 5) ? blend565(cyan, white, 80) : ((r < 10) ? blend565(rgb565(64, 120, 250), purple, 80) : blend565(purple, pink, 80));
      ui->fillRect(mX[i], y, 3, 2, c);
      ui->fillRect(mX[i], y, 1, 2, blend565(c, white, 50));
    }
  }
  const int pR = (int)(musPeakUnit(10) * 15.0f + 0.5f);
  if (pR > 1 && pR > maxRow - 1) {
    const int sy = 80 - pR * 3 - 2;
    ui->fillRect(135, sy - 2, 1, 5, white);
    ui->fillRect(133, sy, 5, 1, white);
  }
  // 进度条 + 时间 + 歌词（保持原区域）
  if (musicShow(MV_TIMES)) {
    drawPxF(8, 92, t1, white, bg, 1.0f);
    drawPxF(153, 92, t2, white, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  for (int x = 42; x <= 118; x += 3) ui->drawPixel(x, 96, purple);
  ui->fillRect(42, 100, 76, 4, rgb565(28, 18, 44));
  if (musicShow(MV_PROGRESS)) {
    const int fw = (76 * pct) / 100;
    if (fw > 0) ui->fillRect(42, 100, fw, 4, pink);
    int kx = 42 + fw;
    if (kx < 43) kx = 43;
    if (kx > 117) kx = 117;
    ui->fillRect(kx - 1, 98, 3, 8, cyan);
  }
  if (musicShow(MV_LYRICS)) {
    ui->fillRoundRect(6, 106, 148, 19, 3, rgb565(22, 14, 38));
    ui->drawRoundRect(6, 106, 148, 19, 3, blend565(purple, bg, 150));
    musLyric(now, 10, 106, 140, 19, cyan, rgb565(22, 14, 38));
  }
}

// 样式 16：赛博频段（保留圆点矩阵频谱 + 两侧电平条 + 底部滑块/歌词布局；去掉固定正弦叠加，全屏矩阵与包络线完全跟随音乐）
static void drawMusicStyle16(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)playing; (void)beat; (void)level;
  const uint16_t bg = rgb565(5, 8, 16);
  const uint16_t cyan = rgb565(76, 226, 240);
  const uint16_t white = rgb565(226, 250, 252);
  const uint16_t blue = rgb565(64, 120, 250);
  const uint16_t purple = rgb565(128, 74, 236);
  const uint16_t pink = rgb565(240, 58, 168);
  const uint16_t dim = rgb565(10, 22, 38);
  const uint16_t meterDim = rgb565(9, 18, 32);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int x = 8; x < 160; x += 8) ui->fillRect(x, 24, 1, 82, dim);
  musTitle(now, 8, 3, 144, 12, cyan, bg, 0);
  musArtist(now, 8, 15, 144, 12, pink, bg, 0);
  // 16 段圆点频谱：每段两列 3px 点阵（2x2），最高 23 行，从下往上渐变；全部高度来自真实频谱
  const int x0 = 15, step = 8, baseY = 102, rowsMax = 23;
  int topY[16];
  if (musicShow(MV_SPECTRUM)) {
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = x0 + i * step;
      const float v = musBandUnit(i);
      const float pv = musPeakUnit(i);
      int rows = (int)(v * (float)rowsMax + 0.5f);
      if (rows > rowsMax) rows = rowsMax;
      for (int r = 0; r < rows; r++) {
        const int y = baseY - r * 3 - 2;
        uint16_t c;
        if (r < 5) c = blend565(white, cyan, (uint8_t)(r * 55));
        else if (r < 10) c = blend565(cyan, blue, (uint8_t)((r - 5) * 48));
        else if (r < 15) c = blend565(blue, purple, (uint8_t)((r - 10) * 48));
        else c = blend565(purple, pink, (uint8_t)((r - 15) * 44));
        if (r == rows - 1) c = blend565(c, white, 120);
        ui->fillRect(x, y, 2, 2, c);
        ui->fillRect(x + 3, y, 2, 2, c);
        if (r == rows - 1) {
          ui->fillRect(x, y, 2, 1, white);
          ui->fillRect(x + 3, y, 2, 1, white);
        }
      }
      const int pRow = (int)(pv * (float)(rowsMax - 1) + 0.5f);
      if (pv > 0.04f && pRow >= rows) {
        const int py = baseY - pRow * 3 - 2;
        ui->fillRect(x, py, 2, 2, pink);
        ui->fillRect(x + 3, py, 2, 2, pink);
      }
      topY[i] = (rows > 0) ? (baseY - (rows - 1) * 3 - 2) : (baseY + 2);
    }
    // 亮青色数据包络线（连接各频段柱顶，取代原先的固定正弦波）
    for (int i = 0; i < 15; i++) {
      const int xa = x0 + i * step + 2, xb = xa + step;
      ui->drawLine(xa, topY[i], xb, topY[i + 1], (i & 1) ? cyan : white);
      ui->fillRect(xa - 1, topY[i] - 1, 2, 2, white);
    }
    ui->fillRect(x0 + 15 * step + 2, topY[15] - 1, 2, 2, white);
  } else {
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = x0 + i * step;
      for (int r = 0; r < 6; r++) {
        const int y = baseY - r * 3 - 2;
        ui->fillRect(x, y, 2, 2, dim);
        ui->fillRect(x + 3, y, 2, 2, dim);
      }
    }
  }
  // 左右两侧电平条（低频 / 高频段均值，真实数据）
  float lowSum = 0.0f, highSum = 0.0f;
  for (int i = 0; i < 8; i++) { lowSum += musBandUnit(i); highSum += musBandUnit(15 - i); }
  const int litL = clampInt((int)(lowSum / 8.0f * 22.0f + 0.5f), 0, 22);
  const int litR = clampInt((int)(highSum / 8.0f * 22.0f + 0.5f), 0, 22);
  for (int side = 0; side < 2; side++) {
    const int sx = side ? 153 : 3;
    const int lit = side ? litR : litL;
    for (int k = 0; k < 24; k++) {
      const int y = 28 + k * 3;
      uint16_t c = meterDim;
      if (k < lit) c = (k < 8) ? cyan : ((k < 16) ? blue : purple);
      ui->fillRect(sx, y, 4, 2, c);
    }
  }
  // 时间 / 进度线 / 滑块
  if (musicShow(MV_TIMES)) {
    drawPxF(4, 100, t1, cyan, bg, 1.0f);
    drawPxF(156, 100, t2, cyan, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  ui->fillRect(22, 110, 116, 1, purple);
  ui->fillRect(20, 111, 2, 2, cyan);
  ui->fillRect(138, 111, 2, 2, cyan);
  if (musicShow(MV_PROGRESS)) {
    const int kx = 22 + (116 * pct) / 100;
    if (kx > 22) ui->fillRect(22, 109, kx - 22, 3, blend565(purple, cyan, 120));
    ui->fillRect(kx - 2, 107, 5, 5, cyan);
    ui->fillRect(kx - 1, 108, 3, 3, white);
  }
  // 歌词
  musLyric(now, 8, 115, 144, 13, cyan, bg);
}

// 样式 17：RETRO MIX 复古磁带播放器（双卷轴反向旋转 + 左右音频波形 + 电平表 + 歌词 / 进度）
static void drawMusicStyle17(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  const uint16_t bg        = rgb565(15, 13, 11);
  const uint16_t black     = rgb565(10, 9, 8);
  const uint16_t frame     = rgb565(112, 87, 65);
  const uint16_t gold      = rgb565(226, 190, 145);
  const uint16_t cream     = rgb565(248, 211, 164);
  const uint16_t orange    = rgb565(239, 145, 67);
  const uint16_t orange2   = rgb565(175, 87, 37);
  const uint16_t brown     = rgb565(91, 52, 29);
  const uint16_t darkBrown = rgb565(47, 30, 21);
  const uint16_t dim       = rgb565(91, 71, 53);
  if (level < 0.0f) level = 0.0f; else if (level > 1.0f) level = 1.0f;
  if (beat  < 0.0f) beat  = 0.0f; else if (beat  > 1.0f) beat  = 1.0f;

  // ----------------------------
  // 背景 / 外框 / 顶部名牌 / 底部控制台
  // ----------------------------
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRoundRect(1, 1, 158, 126, 8, black);
  ui->drawRoundRect(2, 2, 156, 124, 7, gold);
  ui->drawRoundRect(5, 5, 150, 118, 6, frame);
  ui->drawRoundRect(8, 8, 144, 112, 5, dim);
  // 顶部两角装饰（底部两角改为底部控制台面板，避免压到歌词 / 歌手）
  ui->drawLine(5, 13, 13, 5, cream);
  ui->drawLine(147, 5, 155, 13, cream);
  // 底部控制台面板：盖住会穿过时间 / 歌手 / 歌词的内框线，保留最外圈金边
  ui->fillRect(6, 96, 148, 26, bg);
  ui->fillRect(5, 95, 150, 1, frame);

  // 顶部铭牌 + 标题
  ui->fillRoundRect(47, 3, 66, 12, 3, bg);
  ui->drawRoundRect(47, 3, 66, 12, 3, frame);
  drawPxF(80, 5, "RETRO MIX", orange, bg, 1.0f, lgfx::textdatum_t::top_center);
  drawMusicNote(13, 4, orange, bg);
  drawMusicNote(137, 4, orange, bg);

  // ----------------------------
  // 左右音频波形（仅频谱可见时显示；跟随真实频谱）
  // ----------------------------
  if (musicShow(MV_SPECTRUM)) {
    // 左侧上组：低频段 0..5
    for (int i = 0; i < 6; i++) {
      const float v = musBandUnit(i);
      const int h = 3 + (int)(v * 12.0f);
      ui->fillRect(6 + i * 3, 48 - h / 2, 2, h, (v > 0.65f) ? cream : orange);
    }
    // 左侧下组：高频段 15..10
    for (int i = 0; i < 6; i++) {
      const float v = musBandUnit(15 - i);
      const int h = 3 + (int)(v * 15.0f);
      ui->fillRect(6 + i * 3, 78 - h / 2, 2, h, (v > 0.65f) ? cream : orange);
    }
    // 右侧上组：中高频段 6..12（移到控制面板上方，不再被面板遮住）
    for (int i = 0; i < 7; i++) {
      const float v = musBandUnit(i + 6);
      const int h = 3 + (int)(v * 10.0f);
      ui->fillRect(134 + i * 3, 29 - h / 2, 2, h, (v > 0.65f) ? cream : orange);
    }
  }

  // ----------------------------
  // 磁带外壳（整体左移 3px，给右侧 24px 内宽的控制面板留出空间）
  // ----------------------------
  const int dx = 24;
  const int dy = 29;
  const int dw = 105;
  const int dh = 63;

  ui->fillRoundRect(dx, dy, dw, dh, 7, darkBrown);
  ui->drawRoundRect(dx, dy, dw, dh, 7, frame);
  ui->drawRoundRect(dx + 3, dy + 3, dw - 6, dh - 6, 5, gold);
  ui->fillRoundRect(29, 34, 96, 53, 5, black);

  // 磁带顶部标签（13px 高：中文歌名 12px 可完整显示，不被裁掉下半截）
  ui->fillRoundRect(34, 35, 86, 16, 3, orange);
  ui->fillRect(37, 37, 80, 13, cream);
  musTitle(now, 38, 37, 78, 13, darkBrown, cream, 1);

  // 磁带内部背景
  ui->fillRect(30, 52, 94, 25, brown);
  ui->fillRect(32, 54, 90, 21, rgb565(119, 62, 31));

  // ----------------------------
  // 双卷轴（播放时旋转速度随电平 / 节拍变化，两个卷轴方向相反）
  // ----------------------------
  static float tapeAngle = 0.0f;
  static uint32_t tapeLast = 0;
  if (tapeLast == 0) tapeLast = now;
  uint32_t dt = (uint32_t)(now - tapeLast);
  tapeLast = now;
  if (dt > 80UL) dt = 80UL;
  if (playing) {
    // 1.6 ~ 7.5 rad/s，避免高电平 / 强节拍时 4 根辐条在 30fps 下频闪过重
    const float speed = 0.0016f + level * 0.0046f + beat * 0.0013f;
    tapeAngle += (float)dt * speed;
    if (tapeAngle > 6.2831853f) tapeAngle -= 6.2831853f;
  }

  const int reelX[2] = {56, 98};
  const int reelY = 64;
  for (int r = 0; r < 2; r++) {
    const int cx = reelX[r];
    const int cy = reelY;

    ui->fillCircle(cx, cy, 12, black);                 // 卷轴外阴影
    ui->fillCircle(cx, cy, 10, cream);                 // 外圈
    ui->drawCircle(cx, cy, 10, orange2);
    ui->drawCircle(cx, cy, 8, orange);
    ui->fillCircle(cx, cy, 6, rgb565(225, 188, 133));  // 内圈

    const float direction = (r == 0) ? 1.0f : -1.0f;
    const float a0 = tapeAngle * direction;
    for (int k = 0; k < 4; k++) {
      const float a = a0 + (float)k * 1.5707963f;
      const int x1 = cx + (int)(cosf(a) * 2.0f);
      const int y1 = cy + (int)(sinf(a) * 2.0f);
      const int x2 = cx + (int)(cosf(a) * 7.0f);
      const int y2 = cy + (int)(sinf(a) * 7.0f);
      ui->drawLine(x1, y1, x2, y2, darkBrown);
      ui->drawLine(x1 + 1, y1, x2 + 1, y2, orange2);
    }

    ui->fillCircle(cx, cy, 2, black);
    ui->drawPixel(cx, cy, cream);
  }

  // ----------------------------
  // 磁带底部标签（8px 内高正好容纳 Font0 1x 的 "OLD SCHOOL"）
  // ----------------------------
  ui->fillRoundRect(38, 77, 78, 10, 2, orange);
  ui->fillRect(40, 78, 74, 8, cream);
  drawPxF(77, 78, "OLD SCHOOL", darkBrown, cream, 1.0f, lgfx::textdatum_t::top_center);

  // ----------------------------
  // 磁带四角螺丝
  // ----------------------------
  const int sx[4] = {31, 122, 31, 122};
  const int sy[4] = {34, 34, 86, 86};
  for (int i = 0; i < 4; i++) {
    ui->fillCircle(sx[i], sy[i], 2, darkBrown);
    ui->drawCircle(sx[i], sy[i], 2, gold);
    ui->drawPixel(sx[i], sy[i], black);
  }

  // ----------------------------
  // 磁带下方机械底座（整体上移 1px，螺丝不再被底部歌词条裁切）
  // ----------------------------
  ui->fillRoundRect(44, 89, 66, 7, 2, dim);
  ui->drawLine(46, 90, 107, 90, gold);
  ui->fillCircle(77, 92, 3, black);
  ui->drawCircle(77, 92, 3, frame);
  ui->drawPixel(77, 92, gold);
  ui->fillCircle(45, 93, 3, black);
  ui->drawCircle(45, 93, 3, frame);
  ui->fillCircle(109, 93, 3, black);
  ui->drawCircle(109, 93, 3, frame);

  // ----------------------------
  // 右侧控制面板（内宽 24px，刚好放下 Font0 1x 的 4 个字符）
  // ----------------------------
  ui->fillRoundRect(131, 40, 26, 52, 3, black);
  ui->drawRoundRect(131, 40, 26, 52, 3, frame);
  // PLAY / PAUSE：Font0 1x 的 "PAUSE" 宽 30px 放不进 24px，改用 ▶ / ❚❚ 图标
  ui->fillRect(132, 43, 24, 12, playing ? orange2 : darkBrown);
  if (playing) {
    ui->fillTriangle(140, 45, 140, 53, 149, 49, cream);
  } else {
    ui->fillRect(140, 45, 3, 9, cream);
    ui->fillRect(146, 45, 3, 9, cream);
  }
  ui->fillRect(132, 57, 24, 10, brown);
  drawPxF(144, 58, "MONO", cream, brown, 1.0f, lgfx::textdatum_t::top_center);
  drawPxF(144, 69, "VOL", cream, black, 1.0f, lgfx::textdatum_t::top_center);
  char volText[8];
  snprintf(volText, sizeof(volText), "%d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(144, 79, volText, cream, black, 1.0f, lgfx::textdatum_t::top_center);

  // ----------------------------
  // 歌词滚动区域（x8..113，给右侧时间列让位）
  // ----------------------------
  if (musicShow(MV_LYRICS)) {
    const uint16_t lyricBg = rgb565(24, 17, 12);
    ui->fillRoundRect(8, 97, 106, 12, 2, lyricBg);
    ui->drawRoundRect(8, 97, 106, 12, 2, darkBrown);
    musLyric(now, 11, 97, 100, 12, cream, lyricBg);
  }

  // ----------------------------
  // 底部左侧：歌手（12px 高，中文歌手名不再被裁切）
  // ----------------------------
  if (musicShow(MV_ARTIST)) {
    musArtist(now, 8, 110, 52, 12, orange, bg, 0);
  } else {
    drawPxF(8, 112, "OLD TAPE", orange, bg, 1.0f);
  }

  // ----------------------------
  // 播放进度条（内宽 46px，滑块在两端也留在轨道内）
  // ----------------------------
  const int barX = 65;
  const int barY = 114;
  const int barW = 48;
  ui->fillRect(barX, barY, barW, 4, darkBrown);
  ui->drawRect(barX, barY, barW, 4, frame);
  if (musicShow(MV_PROGRESS)) {
    const int pp = clampInt(pct, 0, 100);
    const int innerW = barW - 2;
    const int fw = (innerW * pp + 50) / 100;
    if (fw > 0) ui->fillRect(barX + 1, barY + 1, fw, 2, orange);
    int kx = barX + fw;
    if (kx > barX + barW - 3) kx = barX + barW - 3;
    ui->fillRect(kx, barY - 1, 2, 6, cream);
  }

  // ----------------------------
  // 时间（Font0 1x，两行 30px 宽；放在歌词右侧，不与装饰齿轮重叠）
  // ----------------------------
  if (musicShow(MV_TIMES)) {
    drawPxF(116, 97, t1, cream, bg, 1.0f);
    drawPxF(116, 105, t2, cream, bg, 1.0f);
  }

  // ----------------------------
  // 右下角小齿轮装饰（缩小并移到时间下方，不再压住时间数字）
  // ----------------------------
  const int mx = 146;
  const int my = 117;
  for (int i = 0; i < 12; i++) {
    const float a = (float)i * 0.523599f;
    const int x = mx + (int)(cosf(a) * 4.0f);
    const int y = my + (int)(sinf(a) * 4.0f);
    ui->drawPixel(x, y, cream);
  }
  ui->fillCircle(mx, my, 3, cream);
  ui->fillCircle(mx, my, 2, orange2);
  ui->fillCircle(mx, my, 1, cream);
}

// ================= v5.10.9 新增：5 套新音乐样式（18..22，STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX） =================
// 共用辅助（只供新样式使用，不影响旧样式）
static inline int musRound(float v) { return (int)lroundf(v); }
// 频段平均值（lo..hi 闭区间，0..1），用于真实低/高频统计与推子位置
static float musRangeAvg(int lo, int hi) {
  if (lo < 0) lo = 0;
  if (hi >= (int)MUSIC_BAND_COUNT) hi = (int)MUSIC_BAND_COUNT - 1;
  if (hi < lo) return 0.0f;
  float sum = 0.0f;
  for (int i = lo; i <= hi; i++) sum += musBandUnit(i);
  return sum / (float)(hi - lo + 1);
}
// 6x8 像素小音符（单符，用于新样式装饰）
static void musMiniNote(int x, int y, uint16_t col) {
  ui->fillRect(x + 1, y + 5, 3, 2, col);
  ui->fillRect(x, y + 6, 1, 1, col);
  ui->fillRect(x + 3, y, 1, 6, col);
  ui->fillRect(x + 4, y, 2, 1, col);
  ui->fillRect(x + 5, y + 1, 1, 2, col);
}
// 粗线（Bresenham + 方形笔刷），用于唱臂 / 天线等斜线装饰
static void musLineThick(int x0, int y0, int x1, int y1, int thick, uint16_t col) {
  int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
  int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
  int err = dx + dy;
  const int half = thick / 2;
  for (;;) {
    ui->fillRect(x0 - half, y0 - half, thick, thick, col);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}
// 环形进度色带：紫 → 粉 → 青 → 绿 → 黄 → 紫（f 0..1 循环）
static uint16_t musRingColor(float f) {
  static const float stops[6] = { 0.00f, 0.22f, 0.42f, 0.60f, 0.78f, 1.00f };
  static const uint16_t cols[6] = {
    rgb565(168, 104, 250), rgb565(250, 96, 196), rgb565(84, 230, 236),
    rgb565(130, 240, 150), rgb565(248, 232, 110), rgb565(168, 104, 250)
  };
  f -= floorf(f);
  if (f < 0.0f) f += 1.0f;
  for (int k = 0; k < 5; k++) {
    if (f <= stops[k + 1]) {
      const float t = (f - stops[k]) / (stops[k + 1] - stops[k]);
      return blend565(cols[k], cols[k + 1], (uint8_t)clampInt((int)(t * 255.0f + 0.5f), 0, 255));
    }
  }
  return cols[5];
}
// 黑胶唱片斜向高光带：在圆内沿 angle 方向、半宽 hw 绘制三层高光（紫边 + 亮芯 + 白芯）
static void musDiscSheen(int cx, int cy, int r, float ang, float hw, uint16_t colOuter, uint16_t colMid, uint16_t colCore) {
  static const float fracs[3] = { 1.0f, 0.55f, 0.2f };
  const uint16_t cols[3] = { colOuter, colMid, colCore };
  const float s = sinf(ang), co = cosf(ang);
  const float rr = (float)(r - 1);
  if (fabsf(s) >= fabsf(co)) {
    for (int dy = -(r - 1); dy <= (r - 1); dy++) {
      const float ch = sqrtf(rr * rr - (float)(dy * dy));
      const float c0 = (float)dy * co / s;
      const float sp = hw / fabsf(s);
      for (int k = 0; k < 3; k++) {
        float lo = c0 - sp * fracs[k], hi = c0 + sp * fracs[k];
        if (lo < -ch) lo = -ch;
        if (hi > ch) hi = ch;
        if (hi <= lo) continue;
        const int xa = cx + (int)floorf(lo + 0.5f);
        const int xb = cx + (int)floorf(hi - 0.5f);
        if (xb >= xa) ui->fillRect(xa, cy + dy, xb - xa + 1, 1, cols[k]);
      }
    }
  } else {
    for (int dx = -(r - 1); dx <= (r - 1); dx++) {
      const float ch = sqrtf(rr * rr - (float)(dx * dx));
      const float c0 = (float)dx * s / co;
      const float sp = hw / fabsf(co);
      for (int k = 0; k < 3; k++) {
        float lo = c0 - sp * fracs[k], hi = c0 + sp * fracs[k];
        if (lo < -ch) lo = -ch;
        if (hi > ch) hi = ch;
        if (hi <= lo) continue;
        const int ya = cy + (int)floorf(lo + 0.5f);
        const int yb = cy + (int)floorf(hi - 0.5f);
        if (yb >= ya) ui->fillRect(cx + dx, ya, 1, yb - ya + 1, cols[k]);
      }
    }
  }
}

// 样式 18：STARLIGHT 星光唱片（紫色星域 + 中央大黑胶 + 彩色环形进度 + 唱臂 + 真实低/高频统计 + 歌词）
static void drawMusicStyle18(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  const uint16_t bg = rgb565(11, 6, 22);
  const uint16_t white = rgb565(246, 242, 255);
  const uint16_t labelBg = rgb565(20, 14, 34);
  const uint16_t lavender = rgb565(214, 170, 250);
  const uint16_t dimLabel = rgb565(176, 150, 226);
  const int cx = 73, cy = 66;
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 唱片光晕
  ui->fillCircle(cx, cy, 59, rgb565(15, 8, 30));
  ui->fillCircle(cx, cy, 54, rgb565(23, 12, 46));
  ui->fillCircle(cx, cy, 51, rgb565(33, 18, 64));
  // 闪烁星点（固定分布 + 缓慢明暗）
  for (int i = 0; i < 56; i++) {
    const int sx = 3 + (i * 47 + 13) % 154;
    const int sy = 3 + (i * 29 + 17) % 120;
    const int dx = sx - cx, dy = sy - cy;
    if (dx * dx + dy * dy < 54 * 54) continue;
    if (sx < 82 && sy < 15) continue;
    if (sy > 112 && sx < 74) continue;
    if (sx > 74 && sy > 114) continue;
    if (sx > 120 && sy > 43) continue;
    uint16_t sc;
    switch (i % 5) {
      case 0: sc = rgb565(236, 232, 252); break;
      case 1: sc = rgb565(196, 160, 255); break;
      case 2: sc = rgb565(110, 230, 242); break;
      case 3: sc = rgb565(250, 234, 128); break;
      default: sc = rgb565(250, 130, 224); break;
    }
    const float tw = sinf((float)now * 0.002f + (float)i * 1.7f) * 0.5f + 0.5f;
    const uint16_t col = blend565(bg, sc, (uint8_t)(150.0f + tw * 105.0f));
    if ((i % 7) == 0) {
      ui->drawPixel(sx, sy, col);
      const uint16_t c2 = blend565(bg, col, 120);
      ui->drawPixel(sx - 1, sy, c2); ui->drawPixel(sx + 1, sy, c2);
      ui->drawPixel(sx, sy - 1, c2); ui->drawPixel(sx, sy + 1, c2);
    } else {
      ui->drawPixel(sx, sy, col);
    }
  }
  // 左侧小音符装饰
  musMiniNote(9, 40, rgb565(186, 150, 246));
  musMiniNote(5, 68, rgb565(96, 222, 236));
  musMiniNote(12, 96, rgb565(214, 130, 236));
  // 外圈（进度环底）
  ui->drawCircle(cx, cy, 50, rgb565(58, 38, 100));
  ui->drawCircle(cx, cy, 49, rgb565(86, 60, 142));
  ui->drawCircle(cx, cy, 46, rgb565(44, 28, 80));
  if (musicShow(MV_PROGRESS)) {
    const int steps = (360 * clampInt(pct, 0, 100)) / 100;
    int lastX = cx, lastY = cy - 50;
    uint16_t lastC = rgb565(168, 104, 250);
    for (int deg = 0; deg < steps; deg += 2) {
      const float a = (float)(deg - 90) * 0.0174533f;
      const int x = cx + musRound(cosf(a) * 50.0f);
      const int y = cy + musRound(sinf(a) * 50.0f);
      const uint16_t col = musRingColor((float)deg / 360.0f);
      ui->fillCircle(x, y, 1, col);
      lastX = x; lastY = y; lastC = col;
    }
    if (steps > 4) {
      ui->fillCircle(lastX, lastY, 2, blend565(lastC, white, 150));
      ui->fillCircle(lastX, lastY, 1, white);
    }
  }
  // 黑胶盘体
  ui->fillCircle(cx, cy, 42, rgb565(14, 10, 22));
  for (int rr = 40; rr > 19; rr -= 3) {
    ui->drawCircle(cx, cy, rr, ((rr / 3) & 1) ? rgb565(34, 24, 52) : rgb565(24, 17, 38));
  }
  // 旋转高光（播放时随电平 / 节拍缓慢转动）
  static float starSheen = 0.7853982f;
  static uint32_t starSheenAt = 0;
  if (starSheenAt == 0) starSheenAt = now;
  uint32_t sdt = (uint32_t)(now - starSheenAt);
  starSheenAt = now;
  if (sdt > 80UL) sdt = 80UL;
  if (playing) {
    starSheen += (float)sdt * (0.00035f + level * 0.0008f + beat * 0.0003f);
    if (starSheen > 6.2831853f) starSheen -= 6.2831853f;
  }
  musDiscSheen(cx, cy, 42, starSheen, 9.0f, rgb565(64, 42, 110), rgb565(126, 88, 196), rgb565(236, 224, 255));
  ui->drawCircle(cx, cy, 37, rgb565(40, 28, 62));
  ui->drawCircle(cx, cy, 31, rgb565(40, 28, 62));
  ui->drawCircle(cx, cy, 25, rgb565(40, 28, 62));
  ui->drawCircle(cx, cy, 42, rgb565(58, 38, 96));
  ui->drawCircle(cx, cy, 41, rgb565(28, 18, 44));
  // 中心标签
  ui->fillCircle(cx, cy, 17, labelBg);
  ui->drawCircle(cx, cy, 17, rgb565(60, 42, 100));
  ui->drawCircle(cx, cy, 16, rgb565(40, 26, 66));
  ui->drawCircle(cx, cy, 15, rgb565(30, 20, 50));
  drawPxF(cx, cy - 9, "NOW", rgb565(236, 226, 255), labelBg, 1.0f, lgfx::textdatum_t::top_center);
  if (playing) drawPxF(cx, cy + 1, "PLAY", white, labelBg, 1.0f, lgfx::textdatum_t::top_center);
  else drawPxF(cx, cy + 1, "PAUSE", rgb565(248, 232, 110), labelBg, 1.0f, lgfx::textdatum_t::top_center);
  // 唱臂：配重 + 转轴 + 连杆 + 唱臂 + 唱头
  ui->fillCircle(148, 11, 6, rgb565(44, 28, 76));
  ui->fillCircle(148, 11, 5, rgb565(146, 104, 224));
  ui->fillCircle(148, 11, 3, rgb565(90, 62, 160));
  ui->drawPixel(147, 9, rgb565(236, 228, 252));
  musLineThick(141, 20, 147, 13, 2, rgb565(140, 96, 216));
  ui->fillCircle(138, 25, 9, rgb565(26, 16, 46));
  ui->fillCircle(138, 25, 8, rgb565(50, 34, 86));
  ui->fillCircle(138, 25, 7, rgb565(110, 76, 190));
  ui->fillCircle(138, 25, 6, rgb565(164, 122, 236));
  ui->drawCircle(138, 25, 5, rgb565(96, 66, 170));
  ui->fillCircle(138, 25, 3, rgb565(70, 46, 120));
  ui->fillCircle(138, 25, 1, rgb565(220, 204, 252));
  musLineThick(137, 27, 114, 74, 2, rgb565(74, 56, 110));
  musLineThick(136, 26, 113, 73, 2, rgb565(206, 198, 224));
  ui->drawLine(136, 27, 113, 73, rgb565(232, 226, 246));
  musLineThick(113, 74, 107, 86, 7, rgb565(104, 70, 190));
  musLineThick(113, 74, 108, 85, 3, rgb565(206, 184, 250));
  ui->fillRect(105, 87, 3, 2, rgb565(238, 232, 252));
  // 曲名 / 时间
  musTitle(now, 5, 2, 72, 12, white, bg, 0);
  musTimeSlash(t1, t2, 157, 4, rgb565(214, 200, 246), bg);
  // 右侧统计：VOL + BASS / TREBLE（真实频段均值）
  drawPxF(158, 45, "VOL", dimLabel, bg, 1.0f, lgfx::textdatum_t::top_right);
  char volText[12];
  snprintf(volText, sizeof(volText), "%d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(158, 54, volText, white, bg, 1.0f, lgfx::textdatum_t::top_right);
  if (musicShow(MV_SPECTRUM)) {
    char num[8];
    ui->fillRect(127, 66, 31, 1, rgb565(48, 30, 82));
    drawPxF(158, 69, "BASS", dimLabel, bg, 1.0f, lgfx::textdatum_t::top_right);
    snprintf(num, sizeof(num), "%d", clampInt((int)(musRangeAvg(0, 4) * 99.0f + 0.5f), 0, 99));
    drawPxF(158, 78, num, white, bg, 1.0f, lgfx::textdatum_t::top_right);
    ui->fillRect(127, 90, 31, 1, rgb565(48, 30, 82));
    drawPxF(158, 93, "TREBLE", dimLabel, bg, 1.0f, lgfx::textdatum_t::top_right);
    snprintf(num, sizeof(num), "%d", clampInt((int)(musRangeAvg(11, 15) * 99.0f + 0.5f), 0, 99));
    drawPxF(158, 102, num, white, bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  // 歌手 / 歌词
  musArtist(now, 5, 114, 66, 12, lavender, bg, 0);
  musLyric(now, 75, 116, 82, 12, rgb565(200, 180, 240), bg);
}

// 19：WAVE MODE 电磁脉冲（点阵深蓝底 + 镜像数据声波带 + 中央竖线 + 右侧刻度 + 虚线渐变进度 + 底部栏）
static void drawMusicStyle19(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)beat;
  const uint16_t bg = rgb565(6, 17, 36);
  const uint16_t footerBg = rgb565(8, 21, 44);
  const uint16_t white = rgb565(232, 242, 252);
  const uint16_t cyan = rgb565(110, 226, 240);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 2; y < TFT_HEIGHT; y += 4) {
    for (int x = 2; x < TFT_WIDTH; x += 4) ui->drawPixel(x, y, rgb565(14, 32, 62));
  }
  drawPxF(80, 2, "WAVE MODE", white, bg, 1.0f, lgfx::textdatum_t::top_center);
  if (musicShow(MV_TIMES)) {
    char tm[24];
    snprintf(tm, sizeof(tm), "%s / %s", t1, t2);
    drawPxF(5, 13, tm, rgb565(226, 236, 250), bg, 1.0f);
  }
  {
    const char* st = playing ? "PLAY" : "PAUSE";
    const int tw = (int)strlen(st) * 6;
    const int tx = 157 - tw;
    drawPxF(157, 13, st, cyan, bg, 1.0f, lgfx::textdatum_t::top_right);
    if (playing) {
      ui->fillTriangle(tx - 8, 14, tx - 8, 21, tx - 2, 17, cyan);
    } else {
      ui->fillRect(tx - 8, 14, 2, 7, rgb565(240, 214, 96));
      ui->fillRect(tx - 5, 14, 2, 7, rgb565(240, 214, 96));
    }
  }
  // 声波区域：x 3..132，中心线 y=52；数据全部来自真实频谱
  const int x0 = 3, x1 = 132, yc = 52;
  const int n = x1 - x0 + 1;
  float amps[130];
  for (int i = 0; i < n; i++) {
    const float u = (float)i / (float)(n - 1);
    amps[i] = musSample(u * 15.0f) * (1.0f - 0.66f * u);
  }
  static const float ribbonFrac[5] = { 1.0f, 0.82f, 0.64f, 0.47f, 0.32f };
  const uint16_t ribbonCol[5] = {
    rgb565(118, 92, 240), rgb565(86, 150, 246), rgb565(86, 228, 236),
    rgb565(104, 236, 170), rgb565(238, 172, 236)
  };
  const bool showSpec = musicShow(MV_SPECTRUM);
  for (int i = 0; i < n; i++) {
    const int x = x0 + i;
    const float A = amps[i];
    const int ho = musRound(A * 27.0f) + ((A > 0.02f) ? 1 : 0);
    if (ho > 0) {
      ui->fillRect(x, yc - ho, 1, 2 * ho, rgb565(10, 38, 78));
      const int hm = musRound(A * 20.0f);
      if (hm > 0) ui->fillRect(x, yc - hm, 1, 2 * hm, rgb565(15, 62, 116));
      const int hi = musRound(A * 13.0f);
      if (hi > 0) ui->fillRect(x, yc - hi, 1, 2 * hi, rgb565(22, 92, 150));
    }
    const int he = musRound(A * 15.0f);
    if (he > 0 && showSpec) {
      ui->drawLine(x, yc - he, x, yc + he, (x & 1) ? rgb565(70, 206, 232) : rgb565(96, 226, 240));
      if (he >= 3) {
        ui->drawLine(x, yc - he / 2, x, yc + he / 2, (x & 1) ? rgb565(150, 240, 248) : rgb565(200, 252, 255));
      }
      ui->drawPixel(x, yc - he, rgb565(234, 252, 255));
    } else if (!showSpec) {
      ui->fillRect(x, yc - 1, 1, 3, rgb565(30, 90, 130));
    }
  }
  if (showSpec) {
    // 五层镜像包络带（外紫 / 蓝 / 青 / 绿 / 粉白）
    for (int k = 0; k < 5; k++) {
      int px = 0, pt = 0, pb = 0;
      for (int i = 0; i < n; i++) {
        const int x = x0 + i;
        const int off = musRound(amps[i] * 30.0f * ribbonFrac[k]);
        const int ty = yc - off, by = yc + off;
        if (i > 0) {
          ui->drawLine(px, pt, x, ty, ribbonCol[k]);
          ui->drawLine(px, pb, x, by, ribbonCol[k]);
        }
        px = x; pt = ty; pb = by;
        if ((i % 19) == k * 3 && off > 3) {
          ui->drawPixel(x, ty, rgb565(244, 248, 255));
          ui->drawPixel(x, by, rgb565(244, 248, 255));
        }
      }
    }
  }
  // 中央竖线
  ui->fillRect(80, 10, 1, 79, rgb565(110, 228, 244));
  // 右侧刻度 + 真实频段数值
  for (int k = 0; k < 6; k++) {
    const int ty = 26 + k * 11;
    ui->fillRect(150, ty, 8, 1, rgb565(60, 120, 150));
    if (showSpec) {
      char num[8];
      snprintf(num, sizeof(num), "%02d", clampInt((int)(musBandUnit(k * 3) * 99.0f + 0.5f), 0, 99));
      drawPxF(157, ty + 2, num, rgb565(220, 246, 252), bg, 1.0f, lgfx::textdatum_t::top_right);
    }
  }
  // 虚线渐变进度线
  if (musicShow(MV_PROGRESS)) {
    const int wline = x1 - 2;   // 129
    const int fw = (wline * clampInt(pct, 0, 100)) / 100;
    for (int x = 5; x < 5 + wline; x++) {
      if (((x - 5) % 6) >= 4) continue;
      const uint16_t col = (x - 5 < fw) ? musRingColor(0.04f + 0.74f * (float)(x - 5) / (float)wline) : rgb565(24, 48, 82);
      ui->drawPixel(x, 88, col);
    }
    const int kx = 5 + fw;
    ui->fillRect(clampInt(kx - 1, 5, 5 + wline - 2), 86, 2, 5, rgb565(240, 250, 255));
  }
  // 信息行：VOL / 进度百分比 / 右下迷你频谱
  char volText[16];
  snprintf(volText, sizeof(volText), "VOL %d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(5, 91, volText, rgb565(150, 226, 244), bg, 1.0f);
  if (musicShow(MV_PROGRESS)) {
    char pctText[8];
    snprintf(pctText, sizeof(pctText), "%d%%", clampInt(pct, 0, 100));
    drawPxF(78, 91, pctText, rgb565(226, 246, 252), bg, 1.0f, lgfx::textdatum_t::top_center);
  }
  for (int i = 0; i < 8; i++) {
    const int bx = 101 + i * 4;
    const int h = showSpec ? (1 + musRound(musBandUnit(i * 2) * 7.0f)) : 1;
    const uint16_t col = showSpec ? blend565(rgb565(110, 232, 240), rgb565(142, 240, 150), (uint8_t)(i * 255 / 7)) : rgb565(26, 56, 90);
    ui->fillRect(bx, 99 - h, 2, h, col);
  }
  // 歌词 + 底部栏（曲名左 / 歌手右）
  musLyric(now, 8, 100, 144, 12, rgb565(176, 232, 246), bg);
  ui->fillRect(0, 113, TFT_WIDTH, 15, footerBg);
  ui->fillRect(0, 113, TFT_WIDTH, 1, rgb565(36, 82, 124));
  musTitle(now, 4, 115, 74, 12, rgb565(246, 250, 255), footerBg, 0);
  musArtist(now, 82, 115, 74, 12, rgb565(220, 232, 250), footerBg, 2);
}

// 20：MUSIC MODE 青幻点阵（黑底绿色点阵 + 居中标题 + 16 段真实频谱块 + 白色像素音符 + 时间 / 播放 / 歌词 / 进度）
static void drawMusicStyle20(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)beat;
  const uint16_t bg = rgb565(2, 7, 3);
  const uint16_t white = rgb565(238, 246, 240);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 1; y < TFT_HEIGHT; y += 4) {
    for (int x = 1; x < TFT_WIDTH; x += 4) ui->drawPixel(x, y, rgb565(8, 34, 14));
  }
  drawPxF(80, 3, "MUSIC MODE", white, bg, 1.0f, lgfx::textdatum_t::top_center);
  // 左上曲名 / 右上歌手（关闭对应显示位时恢复参考图样式）
  musTitle(now, 2, 3, 42, 12, rgb565(170, 250, 180), bg, 0);
  musArtist(now, 116, 3, 42, 12, rgb565(140, 236, 190), bg, 2);
  // 16 段真实频谱块（青 → 绿 → 黄绿，顶部高亮 + 峰值帽）
  if (musicShow(MV_SPECTRUM)) {
    const int x0 = 17, bw = 6, step = 8, baseBottom = 99, maxBlocks = 15;
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = x0 + i * step;
      const int lit = clampInt(musRound(musBandUnit(i) * (float)maxBlocks), 0, maxBlocks);
      const float pv = musPeakUnit(i);
      for (int r = 0; r < maxBlocks; r++) {
        ui->fillRect(x, baseBottom - (r + 1) * 5 + 1, bw, 4, rgb565(8, 28, 14));
      }
      for (int r = 0; r < lit; r++) {
        const int y = baseBottom - (r + 1) * 5 + 1;
        uint16_t col;
        if (r < 5) col = blend565(rgb565(40, 232, 224), rgb565(52, 244, 110), (uint8_t)(r * 255 / 4));
        else col = blend565(rgb565(52, 244, 110), rgb565(128, 250, 50), (uint8_t)((r - 5) * 255 / 9));
        if (r == lit - 1) col = blend565(col, white, 110);
        ui->fillRect(x, y, bw, 4, col);
        ui->fillRect(x, y, bw, 1, blend565(col, white, 80));
      }
      const int pRow = musRound(pv * (float)(maxBlocks - 1));
      if (pv > 0.05f && pRow >= lit) {
        const int y = baseBottom - (pRow + 1) * 5 + 1;
        ui->fillRect(x, y, bw, 4, rgb565(204, 255, 174));
        ui->fillRect(x, y, bw, 1, rgb565(244, 255, 238));
      }
    }
  }
  // 左右白色像素音符
  drawMusicNote(2, 57, rgb565(232, 242, 236), bg);
  drawMusicNote(146, 57, rgb565(232, 242, 236), bg);
  // 时间
  if (musicShow(MV_TIMES)) {
    char tm[24];
    snprintf(tm, sizeof(tm), "%s / %s", t1, t2);
    drawPxF(80, 102, tm, white, bg, 1.0f, lgfx::textdatum_t::top_center);
  }
  // 底部：▶ PLAY / ❚❚ PAUSE 左下，VOL 右下，中间歌词
  if (playing) {
    ui->fillTriangle(3, 113, 3, 121, 11, 117, white);
    drawPxF(15, 113, "PLAY", white, bg, 1.0f);
  } else {
    ui->fillRect(3, 113, 3, 9, rgb565(250, 224, 120));
    ui->fillRect(8, 113, 3, 9, rgb565(250, 224, 120));
    drawPxF(15, 113, "PAUSE", rgb565(250, 224, 120), bg, 1.0f);
  }
  char volText[16];
  snprintf(volText, sizeof(volText), "VOL %d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(158, 113, volText, white, bg, 1.0f, lgfx::textdatum_t::top_right);
  musLyric(now, 46, 110, 68, 12, rgb565(170, 246, 170), bg);
  if (!musicShow(MV_LYRICS)) {
    ui->drawCircle(80, 116, 5, rgb565(170, 240, 180));
    ui->fillCircle(80, 116, 1, rgb565(170, 240, 180));
  }
  // 最底部进度线
  if (musicShow(MV_PROGRESS)) {
    ui->fillRect(0, 125, TFT_WIDTH, 2, rgb565(8, 32, 16));
    const int fw = (TFT_WIDTH * clampInt(pct, 0, 100)) / 100;
    if (fw > 0) {
      ui->fillRect(0, 125, fw, 2, rgb565(70, 236, 120));
      ui->fillRect(clampInt(fw - 2, 0, TFT_WIDTH - 2), 125, 2, 2, rgb565(232, 255, 224));
    }
  }
}

// 21：RADIO MODE 复古收音机（浅灰点阵 + 天线 / 旋钮 / 双 LCD / 扬声器网罩 + 左侧波形 + 右侧 EQ + STEREO 徽标 + 底部控制条）
static void drawMusicStyle21(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  (void)beat;
  const uint16_t bg = rgb565(214, 220, 225);
  const bool showSpec = musicShow(MV_SPECTRUM);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 2; y < TFT_HEIGHT; y += 4) {
    for (int x = 2; x < TFT_WIDTH; x += 4) ui->drawPixel(x, y, rgb565(196, 204, 210));
  }
  ui->drawRoundRect(1, 1, 158, 126, 6, rgb565(84, 96, 106));
  ui->drawRoundRect(2, 2, 156, 124, 5, rgb565(238, 242, 244));
  // 顶部标题条 + 红音符 + 歌手（RDS 滚动）
  const uint16_t hdr = rgb565(108, 122, 134);
  ui->fillRoundRect(5, 5, 150, 16, 3, hdr);
  ui->fillRect(8, 6, 144, 1, rgb565(140, 154, 164));
  drawPxF(10, 10, "RADIO MODE", rgb565(40, 52, 62), hdr, 1.0f, lgfx::textdatum_t::top_left);
  drawPxF(9, 9, "RADIO MODE", rgb565(246, 250, 252), hdr, 1.0f, lgfx::textdatum_t::top_left);
  drawMusicNote(139, 7, rgb565(228, 56, 54), hdr);
  musArtist(now, 73, 8, 63, 12, rgb565(230, 240, 244), hdr, 2);
  // 左侧 5 根青色波形条（真实频谱）
  static const int bands5[5] = { 1, 4, 8, 12, 15 };
  for (int i = 0; i < 5; i++) {
    const int bx = 6 + i * 5;
    const int h = showSpec ? (8 + musRound(musBandUnit(bands5[i]) * 20.0f)) : 8;
    ui->fillRoundRect(bx + 1, 66 - h / 2 + 1, 4, h, 2, rgb565(150, 162, 170));
    ui->fillRoundRect(bx, 66 - h / 2, 4, h, 2, rgb565(44, 190, 186));
    ui->fillRect(bx + 1, 66 - h / 2 + 1, 1, h - 2, rgb565(120, 230, 226));
  }
  // 天线
  ui->fillRect(99, 24, 2, 17, rgb565(124, 136, 144));
  ui->fillRect(99, 24, 1, 17, rgb565(206, 214, 220));
  ui->fillCircle(100, 22, 2, rgb565(88, 100, 110));
  ui->fillCircle(100, 22, 1, rgb565(200, 210, 216));
  musLineThick(42, 38, 99, 26, 2, rgb565(120, 132, 140));
  ui->drawLine(42, 37, 99, 25, rgb565(228, 234, 238));
  ui->fillRect(40, 36, 6, 4, rgb565(120, 132, 140));
  // 顶部旋钮（含红色大旋钮）
  ui->fillRoundRect(46, 35, 7, 6, 1, rgb565(120, 132, 140));
  ui->fillRect(47, 36, 5, 1, rgb565(190, 200, 206));
  ui->fillRoundRect(60, 36, 5, 5, 1, rgb565(120, 132, 140));
  ui->fillRoundRect(74, 36, 5, 5, 1, rgb565(120, 132, 140));
  ui->fillRoundRect(86, 34, 10, 7, 2, rgb565(224, 60, 56));
  ui->fillRect(87, 35, 8, 1, rgb565(250, 120, 112));
  // 机身
  ui->fillRoundRect(34, 41, 86, 53, 5, rgb565(84, 96, 104));
  ui->fillRoundRect(33, 40, 86, 53, 5, rgb565(230, 236, 240));
  ui->drawRoundRect(34, 41, 84, 51, 4, rgb565(150, 162, 170));
  ui->drawRoundRect(36, 43, 80, 47, 3, rgb565(184, 194, 200));
  ui->fillRoundRect(37, 44, 78, 45, 2, rgb565(204, 212, 218));
  // 左 LCD：FM + 迷你频谱
  const uint16_t lcd1 = rgb565(14, 58, 60);
  ui->fillRoundRect(40, 47, 29, 17, 2, lcd1);
  ui->drawRoundRect(40, 47, 29, 17, 2, rgb565(70, 86, 94));
  drawPxF(42, 48, "FM", rgb565(72, 212, 200), lcd1, 1.0f);
  for (int i = 0; i < 8; i++) {
    const int h = showSpec ? (1 + musRound(musBandUnit(i * 2) * 7.0f)) : ((i % 3 == 0) ? 3 : 1);
    ui->fillRect(43 + i * 3, 63 - h, 2, h, rgb565(64, 208, 196));
  }
  // 右 LCD：FM 96.8（固定频率显示）
  const uint16_t lcd2 = rgb565(96, 220, 208);
  ui->fillRoundRect(72, 47, 42, 17, 2, lcd2);
  ui->drawRoundRect(72, 47, 42, 17, 2, rgb565(60, 80, 88));
  drawPxF(93, 52, "96.8", rgb565(12, 58, 58), lcd2, 1.0f, lgfx::textdatum_t::top_center);
  // 左下深色面板：CITY FM
  const uint16_t pan = rgb565(30, 42, 48);
  ui->fillRoundRect(40, 68, 29, 19, 2, pan);
  ui->drawRoundRect(40, 68, 29, 19, 2, rgb565(74, 88, 96));
  drawPxF(54, 71, "CITY", rgb565(238, 66, 60), pan, 1.0f, lgfx::textdatum_t::top_center);
  drawPxF(54, 80, "FM", rgb565(238, 66, 60), pan, 1.0f, lgfx::textdatum_t::top_center);
  // 右下扬声器网罩
  ui->fillRoundRect(72, 68, 42, 19, 2, rgb565(184, 194, 200));
  ui->drawRoundRect(72, 68, 42, 19, 2, rgb565(150, 162, 170));
  for (int r = 0; r < 4; r++) {
    for (int cc = 0; cc < 12; cc++) ui->fillRect(75 + cc * 3, 72 + r * 4, 2, 2, rgb565(96, 108, 116));
  }
  // 右侧 4 列 EQ 方块（下两格青 / 上三格红）
  static const int eqBands[4] = { 1, 5, 9, 13 };
  for (int ci = 0; ci < 4; ci++) {
    const int x = 123 + ci * 8;
    const int lit = showSpec ? clampInt(musRound(musBandUnit(eqBands[ci]) * 5.0f), 0, 5) : 0;
    for (int r = 0; r < 5; r++) {
      uint16_t col = rgb565(170, 182, 190);
      if (r < lit) col = (r < 2) ? rgb565(58, 198, 194) : rgb565(238, 72, 68);
      ui->fillRect(x, 73 - r * 6, 6, 5, col);
    }
  }
  // STEREO 徽标
  const uint16_t pill = rgb565(92, 204, 198);
  ui->fillRoundRect(120, 81, 38, 11, 2, pill);
  ui->drawRoundRect(120, 81, 38, 11, 2, rgb565(44, 130, 128));
  drawPxF(139, 83, "STEREO", rgb565(12, 54, 56), pill, 1.0f, lgfx::textdatum_t::top_center);
  // 机身下方：曲名（无则 CITY FM）+ 歌词（无则 STEREO）+ 进度线
  if (musicShow(MV_TITLE)) musTitle(now, 4, 95, 45, 12, rgb565(48, 64, 74), bg, 0);
  else drawPxF(5, 99, "CITY FM", rgb565(58, 74, 84), bg, 1.0f);
  if (musicShow(MV_LYRICS)) {
    musLyric(now, 52, 95, 104, 12, rgb565(44, 60, 70), bg);
  } else if (!musicShow(MV_ARTIST)) {
    drawPxF(155, 99, "STEREO", rgb565(24, 126, 126), bg, 1.0f, lgfx::textdatum_t::top_right);
  }
  if (musicShow(MV_PROGRESS)) {
    ui->fillRect(5, 108, 150, 1, rgb565(168, 180, 188));
    const int fw = (150 * clampInt(pct, 0, 100)) / 100;
    if (fw > 0) {
      ui->fillRect(5, 108, fw, 1, rgb565(40, 158, 158));
      ui->fillRect(clampInt(5 + fw - 1, 5, 153), 107, 2, 3, rgb565(30, 120, 122));
    }
  }
  // 底部控制条：红音符 + 时间 + 喇叭图标 + 播放状态图标 + VOL
  const uint16_t bar = rgb565(62, 74, 82);
  ui->fillRoundRect(4, 110, 152, 15, 3, bar);
  ui->fillRect(8, 111, 144, 1, rgb565(102, 116, 126));
  drawMusicNote(6, 112, rgb565(236, 60, 58), bar);
  if (musicShow(MV_TIMES)) drawPxF(23, 113, t1, rgb565(96, 236, 220), bar, 1.0f);
  // 喇叭图标
  ui->fillRect(58, 115, 3, 5, rgb565(240, 246, 250));
  ui->fillTriangle(61, 115, 65, 112, 65, 122, rgb565(240, 246, 250));
  ui->fillTriangle(61, 115, 65, 122, 61, 119, rgb565(240, 246, 250));
  ui->drawPixel(67, 114, rgb565(240, 246, 250));
  ui->drawPixel(68, 116, rgb565(240, 246, 250));
  ui->drawPixel(68, 118, rgb565(240, 246, 250));
  ui->drawPixel(67, 120, rgb565(240, 246, 250));
  // 播放 / 暂停图标
  if (playing) {
    ui->fillTriangle(92, 112, 92, 121, 101, 117, rgb565(240, 246, 250));
  } else {
    ui->fillRect(92, 112, 3, 10, rgb565(250, 224, 120));
    ui->fillRect(97, 112, 3, 10, rgb565(250, 224, 120));
  }
  char volText[16];
  snprintf(volText, sizeof(volText), "VOL %d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(153, 113, volText, rgb565(246, 250, 252), bar, 1.0f, lgfx::textdatum_t::top_right);
}

// 22：DJ MIX（黑粉霓虹控制台 + 双打碟盘 + 中央推子 + 时间牌 + VOL 胶囊 + 迷你频谱 + 歌词 + 进度）
static void musDjDeck(int px, int py, float ang) {
  ui->fillRoundRect(px, py, 56, 53, 3, rgb565(150, 36, 88));
  ui->drawRoundRect(px, py, 56, 53, 3, rgb565(72, 20, 46));
  ui->drawRoundRect(px + 1, py + 1, 54, 51, 3, rgb565(206, 58, 120));
  static const int dotPos[4][2] = { {4, 4}, {50, 4}, {4, 47}, {50, 47} };
  for (int i = 0; i < 4; i++) ui->fillRect(px + dotPos[i][0], py + dotPos[i][1], 2, 2, rgb565(250, 110, 182));
  const int cx = px + 28, cy = py + 26;
  ui->fillCircle(cx, cy, 22, rgb565(26, 16, 30));
  for (int rr = 20; rr > 8; rr -= 3) {
    ui->drawCircle(cx, cy, rr, ((rr / 3) & 1) ? rgb565(46, 28, 54) : rgb565(36, 22, 44));
  }
  musDiscSheen(cx, cy, 22, ang, 6.0f, rgb565(86, 52, 142), rgb565(148, 100, 214), rgb565(246, 232, 255));
  ui->drawCircle(cx, cy, 18, rgb565(40, 24, 48));
  ui->drawCircle(cx, cy, 13, rgb565(40, 24, 48));
  ui->drawCircle(cx, cy, 22, rgb565(58, 34, 70));
  ui->fillCircle(cx, cy, 8, rgb565(22, 14, 26));
  ui->drawCircle(cx, cy, 8, rgb565(206, 52, 116));
  ui->drawCircle(cx, cy, 6, rgb565(112, 30, 68));
  ui->fillCircle(cx, cy, 2, rgb565(50, 26, 54));
  ui->drawPixel(cx, cy, rgb565(236, 220, 246));
}

static void drawMusicStyle22(uint32_t now, bool playing, int pct, const char* t1, const char* t2, float beat, float level) {
  const uint16_t bg = rgb565(8, 5, 10);
  const uint16_t pink = rgb565(238, 44, 124);
  const uint16_t pinkDim = rgb565(120, 28, 70);
  const uint16_t palePink = rgb565(250, 196, 224);
  const uint16_t yellow = rgb565(240, 214, 96);
  const uint16_t white = rgb565(246, 242, 252);
  const bool showSpec = musicShow(MV_SPECTRUM);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->drawRoundRect(1, 1, 158, 126, 6, pink);
  ui->drawRoundRect(2, 2, 156, 124, 5, rgb565(96, 22, 58));
  // 顶部条：有曲名 / 歌手时显示文字，否则显示装饰图标带（还原参考图）
  if (musicShow(MV_TITLE) || musicShow(MV_ARTIST)) {
    musMiniNote(4, 5, pink);
    musTitle(now, 15, 4, 62, 12, white, bg, 0);
    ui->fillRect(79, 6, 1, 8, pinkDim);
    musArtist(now, 83, 4, 72, 12, palePink, bg, 2);
  } else {
    static const int sepX[4] = { 30, 58, 90, 122 };
    for (int i = 0; i < 4; i++) ui->fillRect(sepX[i], 5, 1, 12, pinkDim);
    musMiniNote(12, 6, pink);
    drawMusicNote(38, 6, palePink, bg);
    musMiniNote(60, 6, pink);
    musMiniNote(68, 4, palePink);
    musMiniNote(98, 6, pink);
    drawMusicNote(128, 6, pink, bg);
    musMiniNote(146, 6, palePink);
  }
  ui->fillRect(4, 20, 152, 1, rgb565(150, 34, 84));
  // DECK A / MIX / DECK B 标签行
  const uint16_t lblBg = rgb565(22, 8, 24);
  ui->fillRoundRect(5, 22, 56, 10, 2, lblBg);
  ui->drawRoundRect(5, 22, 56, 10, 2, pinkDim);
  drawPxF(8, 23, "DECK A", white, lblBg, 1.0f);
  ui->fillRoundRect(99, 22, 56, 10, 2, lblBg);
  ui->drawRoundRect(99, 22, 56, 10, 2, pinkDim);
  drawPxF(152, 23, "DECK B", white, lblBg, 1.0f, lgfx::textdatum_t::top_right);
  drawPxF(80, 23, "MIX", yellow, bg, 1.0f, lgfx::textdatum_t::top_center);
  // 双打碟盘（共享同一旋转角，右盘偏转 90°）
  static float djAngle = 0.0f;
  static uint32_t djLastAt = 0;
  if (djLastAt == 0) djLastAt = now;
  uint32_t ddt = (uint32_t)(now - djLastAt);
  djLastAt = now;
  if (ddt > 80UL) ddt = 80UL;
  if (playing) {
    djAngle += (float)ddt * (0.0009f + level * 0.0018f + beat * 0.0006f);
    if (djAngle > 6.2831853f) djAngle -= 6.2831853f;
  }
  musDjDeck(5, 32, 0.7853982f + djAngle);
  musDjDeck(99, 32, 0.7853982f + djAngle + 1.5707963f);
  // 中央混音台：两列推子（左推子跟低频、右推子跟高频）
  ui->fillRoundRect(63, 32, 34, 53, 2, rgb565(16, 8, 18));
  ui->drawRoundRect(63, 32, 34, 53, 2, rgb565(100, 26, 62));
  {
    const float lowAvg = musRangeAvg(0, 5);
    const float highAvg = musRangeAvg(10, 15);
    for (int fi = 0; fi < 2; fi++) {
      const int fx = (fi == 0) ? 73 : 87;
      for (int yy = 40; yy <= 80; yy += 4) ui->fillRect(fx - 3, yy, 7, 1, rgb565(84, 32, 70));
      ui->fillRect(fx, 38, 1, 43, rgb565(170, 56, 116));
      const float avg = (fi == 0) ? lowAvg : highAvg;
      const int fy = clampInt(38 + musRound((1.0f - avg) * 38.0f), 38, 80);
      ui->fillRoundRect(fx - 4, fy - 2, 9, 5, 1, rgb565(230, 226, 236));
      ui->fillRect(fx - 3, fy - 1, 7, 1, rgb565(170, 160, 180));
      ui->fillRect(fx - 3, fy + 1, 7, 1, rgb565(118, 108, 132));
    }
    ui->fillRect(78, 81, 2, 1, yellow);
    ui->fillRect(82, 81, 2, 1, yellow);
  }
  // 时间牌：左 t1 / 右 t2（关闭时间位时左牌显示播放状态）
  const uint16_t tile = rgb565(22, 10, 24);
  ui->fillRoundRect(5, 86, 56, 10, 2, tile);
  ui->drawRoundRect(5, 86, 56, 10, 2, rgb565(226, 58, 124));
  ui->fillRect(8, 89, 4, 4, rgb565(156, 98, 236));
  if (musicShow(MV_TIMES)) {
    drawPxF(15, 87, t1, white, tile, 1.0f);
  } else if (playing) {
    ui->fillTriangle(15, 87, 15, 94, 21, 91, white);
    drawPxF(24, 87, "PLAY", white, tile, 1.0f);
  } else {
    ui->fillRect(15, 87, 2, 7, yellow);
    ui->fillRect(19, 87, 2, 7, yellow);
    drawPxF(24, 87, "PAUSE", yellow, tile, 1.0f);
  }
  ui->fillRoundRect(99, 86, 56, 10, 2, tile);
  ui->drawRoundRect(99, 86, 56, 10, 2, rgb565(226, 58, 124));
  ui->fillRect(102, 89, 4, 4, rgb565(156, 98, 236));
  if (musicShow(MV_TIMES)) drawPxF(109, 87, t2, white, tile, 1.0f);
  ui->fillRect(144, 89, 1, 4, rgb565(238, 206, 92));
  ui->fillRect(147, 87, 1, 6, rgb565(238, 206, 92));
  ui->fillRect(150, 89, 1, 4, rgb565(238, 206, 92));
  // 底部：左右迷你频谱盒 + 中央 VOL 胶囊（真实电平 + 播放图标）
  const uint16_t mb = rgb565(18, 8, 20);
  const uint16_t mbd = rgb565(98, 40, 100);
  for (int side = 0; side < 2; side++) {
    const int bx = (side == 0) ? 5 : 121;
    ui->fillRoundRect(bx, 98, 34, 12, 2, mb);
    ui->drawRoundRect(bx, 98, 34, 12, 2, mbd);
    for (int i = 0; i < 6; i++) {
      const int h = showSpec ? (1 + musRound(musBandUnit(i * 3) * 7.0f)) : 1;
      const uint16_t col = !showSpec ? rgb565(70, 40, 74) : ((i < 2) ? yellow : ((i < 4) ? pink : palePink));
      ui->fillRect(bx + 4 + i * 4, 109 - h, 2, h, col);
    }
  }
  const uint16_t pill = rgb565(22, 10, 24);
  ui->fillRoundRect(43, 98, 74, 12, 2, pill);
  ui->drawRoundRect(43, 98, 74, 12, 2, pink);
  if (playing) {
    ui->fillTriangle(48, 101, 48, 107, 54, 104, yellow);
  } else {
    ui->fillRect(48, 101, 2, 6, yellow);
    ui->fillRect(52, 101, 2, 6, yellow);
  }
  char volText[16];
  snprintf(volText, sizeof(volText), "VOL %d%%", clampInt((int)(level * 100.0f + 0.5f), 0, 100));
  drawPxF(58, 100, volText, white, pill, 1.0f);
  // 歌词（关闭歌词位时中间显示播放状态）
  musLyric(now, 6, 111, 148, 12, palePink, bg);
  if (!musicShow(MV_LYRICS)) {
    drawPxF(80, 112, playing ? "PLAY" : "PAUSE", playing ? palePink : yellow, bg, 1.0f, lgfx::textdatum_t::top_center);
  }
  // 底部霓虹进度线
  if (musicShow(MV_PROGRESS)) {
    ui->fillRect(7, 124, 146, 2, rgb565(58, 20, 44));
    const int fw = (146 * clampInt(pct, 0, 100)) / 100;
    if (fw > 0) {
      ui->fillRect(7, 124, fw, 2, pink);
      ui->fillRect(clampInt(7 + fw - 1, 7, 7 + 146 - 2), 123, 2, 4, white);
    }
  }
}

// ================= v5.11.0 收音机 FM 页面（4 套主题界面；频谱来自 pc-agent UDP 20780 回传的电台音频） =================
static int radioFreqToX(uint16_t freqX10, int x0, int w) {
  const int span = (int)RADIO_FREQ_MAX_X10 - (int)RADIO_FREQ_MIN_X10;
  int v = (int)freqX10 - (int)RADIO_FREQ_MIN_X10;
  if (v < 0) v = 0;
  if (v > span) v = span;
  return x0 + (v * w + span / 2) / span;
}
static uint16_t radioStatusColor() {
  if (!radioOn) return C_DIM;
  if (radioStationIdx() < 0) return C_ORANGE;
  if (radioPcState == 2) return C_GREEN;
  if (radioPcState == 3) return C_RED;
  return C_YELLOW;
}

static void drawRadioPage(uint32_t now) {
  const int idx = radioStationIdx();
  const RadioStation* stCur = radioStationAt(idx);   // v5.11.3：当前地区内电台
  const char* stName = stCur ? stCur->name : "无电台";
  const char* stShort = radioStateShortCn();
  const uint16_t stCol = radioStatusColor();
  const bool playing = (radioOn && idx >= 0 && radioPcState == 2);
  const bool audioFresh = playing && musicHasTelemetry && (uint32_t)(now - musicLastPacketAt) <= MUSIC_TIMEOUT_MS
                          && (musicTelemetry.flags & 0x02) && musicAudioActive;
  const float beat = audioFresh ? (musicBeatSmooth / 255.0f) : 0.0f;
  char fb[10];
  radioFormatFreq(fb, sizeof(fb));

  if (radioStyle == 0) {
    // ===== 0 经典调频：深蓝 VFD 面板 + 琥珀大数字 + 水平刻度盘 + 16 段频谱 =====
    const uint16_t bg = rgb565(5, 11, 22);
    const uint16_t panel = rgb565(10, 20, 38);
    const uint16_t amber = rgb565(255, 176, 56);
    const uint16_t amberDim = rgb565(122, 84, 30);
    const uint16_t cyan = rgb565(72, 214, 255);
    ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
    ui->fillRect(0, 0, TFT_WIDTH, 15, panel);
    ui->fillRect(0, 15, TFT_WIDTH, 1, amberDim);
    drawPxF(5, 4, "FM TUNER", amber, panel);
    ui->fillCircle(60, 7, 2, stCol);
    drawCn(TFT_WIDTH - 5, 2, stShort, stCol, panel, lgfx::textdatum_t::top_right);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(amber, bg);
    ui->drawString(fb, 8, 20);
    drawPxF(84, 31, "MHz", amberDim, bg);
    drawPxF(84, 42, "STEREO", (playing || audioFresh) ? cyan : amberDim, bg);
    drawCn(8, 51, stName, playing ? C_TEXT : C_DIM, bg);
    // v5.11.1：编码器旋转模式徽标（调频 / 音量；单击编码器切换）
    ui->fillRoundRect(121, 39, 28, 14, 4, amber);
    drawCn(135, 40, radioEncVolMode ? "音量" : "调频", bg, amber, lgfx::textdatum_t::top_center);
    // 音量小柱（右上）
    for (int i = 0; i < 5; i++) {
      const bool lit = ((int)radioVolume >= (i + 1) * 20);
      ui->fillRect(TFT_WIDTH - 10, 58 - i * 5, 4, 3, lit ? cyan : rgb565(26, 44, 66));
    }
    // 调谐刻度盘（87.5–108.0MHz）
    const int sx = 12, sw = TFT_WIDTH - 24;
    ui->fillRect(sx, 78, sw, 1, rgb565(42, 74, 110));
    for (uint16_t f = 880; f <= 1080; f += 5) {
      const int tx = radioFreqToX(f, sx, sw - 1);
      const bool major = (f % 10 == 0);
      ui->fillRect(tx, 78 - (major ? 5 : 2), 1, major ? 6 : 3, major ? cyan : rgb565(42, 74, 110));
    }
    // v5.11.3：刻度点只显示当前地区电台
    for (int i = 0; i < radioRegionCount(radioRegion); i++) {
      const RadioStation* st = radioStationAt(i);
      if (!st) continue;
      const int mx = radioFreqToX(st->freqX10, sx, sw - 1);
      const bool tuned = (st->freqX10 == radioFreqX10);
      ui->fillRect(mx - 1, 81, 3, tuned ? 4 : 2, tuned ? amber : rgb565(58, 96, 136));
    }
    const int px = radioFreqToX(radioFreqX10, sx, sw - 1);
    ui->fillTriangle(px - 4, 65, px + 4, 65, px, 73, amber);
    ui->fillRect(px - 1, 72, 2, 12, amber);
    // 16 段频谱
    const int baseY = 108;
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = 12 + i * 8 + (i / 4);
      const int h = audioFresh ? musicSpecHeight(i, 16) : 0;
      const int ph = audioFresh ? musicPeakHeight(i, 16) : 0;
      const uint16_t col = blend565(cyan, amber, (uint8_t)(i * 255 / 15));
      ui->fillRect(x, baseY, 6, 1, rgb565(22, 40, 64));
      if (h > 0) {
        ui->fillRoundRect(x, baseY - h, 6, h, h >= 4 ? 2 : 1, col);
        ui->fillRect(x + 1, baseY - h + 1, 2, h > 3 ? h / 2 : 1, blend565(col, C_TEXT, 110));
      }
      if (ph > h + 1) ui->fillRect(x, baseY - ph - 1, 6, 1, blend565(col, C_TEXT, 180));
    }
    char vb[8];
    snprintf(vb, sizeof(vb), "%d%%", (int)radioVolume);
    if (radioEncVolMode) {
      // v5.11.1：音量模式高亮 VOL 区（此时旋转编码器调音量）
      ui->fillRoundRect(7, 112, 48, 14, 4, amber);
      drawPxF(10, 114, "VOL", bg, amber);
      drawPxF(28, 114, vb, bg, amber);
    } else {
      drawPxF(10, 114, "VOL", amberDim, bg);
      drawPxF(28, 114, vb, amber, bg);
    }
    if (radioPcState == 3 && radioPcMsg[0]) {
      char mb[40];
      fitUtf8(mb, sizeof(mb), radioPcMsg, 13, true);
      drawPxF(TFT_WIDTH - 6, 114, mb, C_RED, bg, 1.0f, lgfx::textdatum_t::top_right);
    } else {
      drawPxF(TFT_WIDTH - 6, 114, (idx >= 0) ? "SEEK OK" : "NO STATION", (idx >= 0) ? cyan : amberDim, bg, 1.0f, lgfx::textdatum_t::top_right);
    }
    return;
  }

  if (radioStyle == 1) {
    // ===== 1 复古收音机：木纹机身 + 奶油色刻度窗 + 红色指针 + 扬声器网罩 + 暖色 VU 频谱 =====
    const uint16_t wood = rgb565(84, 50, 28);
    const uint16_t woodD = rgb565(56, 32, 18);
    const uint16_t woodL = rgb565(116, 72, 40);
    const uint16_t cream = rgb565(232, 214, 178);
    const uint16_t ink = rgb565(58, 36, 22);
    const uint16_t red = rgb565(208, 52, 40);
    const uint16_t amber = rgb565(212, 132, 44);
    const uint16_t paper = rgb565(244, 230, 198);
    ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, wood);
    for (int y = 4; y < TFT_HEIGHT; y += 9) ui->fillRect(0, y, TFT_WIDTH, 1, woodD);
    ui->fillRect(0, 0, TFT_WIDTH, 3, woodL);
    // 奶油色刻度窗
    ui->fillRoundRect(8, 8, 114, 48, 6, cream);
    ui->drawRoundRect(8, 8, 114, 48, 6, ink);
    ui->drawRoundRect(10, 10, 110, 44, 5, rgb565(176, 152, 112));
    drawPxF(14, 12, "FM", ink, cream);
    drawPxF(94, 12, "MHz", ink, cream);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(ink, cream);
    ui->drawString(fb, 20, 19);
    const int sx0 = 16, sw = 98;
    ui->fillRect(sx0, 45, sw, 1, ink);
    for (uint16_t f = 880; f <= 1080; f += 10) {
      const int tx = radioFreqToX(f, sx0, sw - 1);
      ui->fillRect(tx, 41, 1, 4, ink);
    }
    const int px = radioFreqToX(radioFreqX10, sx0, sw - 1);
    ui->fillTriangle(px - 3, 47, px + 3, 47, px, 42, red);
    ui->fillRect(px, 33, 1, 8, red);
    // v5.11.1：编码器旋转模式徽标（调频 / 音量；单击编码器切换）
    ui->fillRoundRect(126, 8, 28, 14, 4, red);
    drawCn(140, 9, radioEncVolMode ? "音量" : "调频", paper, red, lgfx::textdatum_t::top_center);
    // 台名 + 状态
    drawCn(8, 59, stName, paper, wood);
    ui->fillCircle(63, 74, 2, stCol);
    drawCn(69, 68, stShort, paper, wood);
    // 左侧扬声器网罩
    const int cx = 28, cy = 98, cr = 20;
    ui->fillCircle(cx, cy, cr, woodD);
    ui->drawCircle(cx, cy, cr, woodL);
    ui->fillCircle(cx, cy, cr - 3, rgb565(38, 22, 12));
    for (int dy = -15; dy <= 15; dy += 5) {
      for (int dx = -15; dx <= 15; dx += 5) {
        if (dx * dx + dy * dy <= 15 * 15) ui->fillCircle(cx + dx, cy + dy, 1, rgb565(92, 58, 34));
      }
    }
    // 右侧 16 段暖色 VU 频谱
    const int baseY = 104, x0 = 56, bw = 5, gap = 1;
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = x0 + i * (bw + gap);
      const int h = audioFresh ? musicSpecHeight(i, 18) : 0;
      const int ph = audioFresh ? musicPeakHeight(i, 18) : 0;
      const uint16_t col = blend565(amber, red, (uint8_t)(i * 255 / 15));
      ui->fillRect(x, baseY, bw, 1, woodD);
      if (h > 0) ui->fillRect(x, baseY - h, bw, h, col);
      if (ph > h + 1) ui->fillRect(x, baseY - ph - 1, bw, 1, paper);
    }
    char vb[16];
    snprintf(vb, sizeof(vb), "VOL %d%%", (int)radioVolume);
    if (radioEncVolMode) {
      // v5.11.1：音量模式高亮 VOL 区
      ui->fillRoundRect(54, 112, 48, 14, 4, red);
      drawPxF(56, 114, vb, paper, red);
    } else {
      drawPxF(56, 114, vb, paper, wood);
    }
    const char* en = "STOPPED";
    if (radioOn) {
      if (idx < 0) en = "NO STATION";
      else if (radioPcState == 2) en = "PLAYING";
      else if (radioPcState == 3) en = "NO SIGNAL";
      else en = "TUNING...";
    }
    drawPxF(TFT_WIDTH - 5, 114, en, paper, wood, 1.0f, lgfx::textdatum_t::top_right);
    return;
  }

  if (radioStyle == 2) {
    // ===== 2 霓虹电台：深紫黑霓虹外框 + ON AIR 灯牌 + 青色大频率 + 渐变频谱 =====
    const uint16_t bg = rgb565(10, 6, 22);
    const uint16_t pink = rgb565(255, 72, 176);
    const uint16_t magenta = rgb565(188, 80, 255);
    const uint16_t cyan = rgb565(64, 232, 255);
    const uint16_t dim = rgb565(96, 72, 140);
    ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
    const uint16_t frame = blend565(pink, bg, (uint8_t)(120 + beat * 90));
    ui->drawRoundRect(2, 2, TFT_WIDTH - 4, TFT_HEIGHT - 4, 8, frame);
    ui->drawRoundRect(4, 4, TFT_WIDTH - 8, TFT_HEIGHT - 8, 7, blend565(magenta, bg, 150));
    const bool onAir = playing || audioFresh;
    const uint16_t signBg = onAir ? rgb565(206, 28, 88) : rgb565(60, 20, 42);
    ui->fillRoundRect(10, 10, 42, 15, 4, signBg);
    drawPxF(15, 14, "ON AIR", onAir ? C_TEXT : dim, signBg);
    if (onAir) ui->fillCircle(46, 17, 2, ((now / 250UL) & 1UL) ? C_TEXT : rgb565(255, 140, 170));
    // v5.11.1：编码器旋转模式徽标（调频 / 音量；单击编码器切换）
    ui->fillRoundRect(56, 10, 28, 14, 4, pink);
    drawCn(70, 11, radioEncVolMode ? "音量" : "调频", C_TEXT, pink, lgfx::textdatum_t::top_center);
    drawCn(TFT_WIDTH - 10, 11, stShort, stCol, bg, lgfx::textdatum_t::top_right);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(blend565(pink, bg, 170), bg);
    ui->drawString(fb, TFT_WIDTH / 2 + 1, 30);
    ui->setTextColor(cyan, bg);
    ui->drawString(fb, TFT_WIDTH / 2, 29);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(dim, bg);
    ui->drawString("MHz", TFT_WIDTH - 40, 44);
    drawCn(TFT_WIDTH / 2, 58, stName, playing ? C_TEXT : C_DIM, bg, lgfx::textdatum_t::top_center);
    const int baseY = 104, bw = 6, gap = 2, x0 = 10;
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = x0 + i * (bw + gap);
      const int h = audioFresh ? musicSpecHeight(i, 22) : 0;
      const int ph = audioFresh ? musicPeakHeight(i, 22) : 0;
      const uint16_t col = blend565(pink, cyan, (uint8_t)(i * 255 / 15));
      ui->fillRect(x, baseY, bw, 1, rgb565(40, 26, 66));
      if (h > 0) {
        const uint16_t bright = blend565(col, C_TEXT, (uint8_t)(beat * 70.0f));
        ui->fillRoundRect(x, baseY - h, bw, h, h >= 4 ? 2 : 1, bright);
      }
      if (ph > h + 1) ui->fillRect(x, baseY - ph - 1, bw, 1, blend565(col, C_TEXT, 200));
    }
    const uint16_t volCol = radioEncVolMode ? blend565(pink, cyan, 230) : blend565(pink, cyan, 128);
    drawBar(12, 111, 86, 6, (int)radioVolume, volCol, rgb565(36, 24, 58));
    if (radioEncVolMode) ui->drawRoundRect(9, 108, 141, 13, 4, cyan);   // v5.11.1：音量模式高亮音量条
    char vb[16];
    snprintf(vb, sizeof(vb), "VOL %d%%", (int)radioVolume);
    drawPxF(106, 111, vb, radioEncVolMode ? C_TEXT : cyan, bg);
    return;
  }

  // ===== 3 极简大字：浅灰纸面 + 黑色超大频率 + 细橙线 + 极简频谱 =====
  const uint16_t paper = rgb565(238, 240, 244);
  const uint16_t ink = rgb565(18, 22, 30);
  const uint16_t sub = rgb565(108, 116, 130);
  const uint16_t accent = rgb565(240, 132, 32);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, paper);
  ui->fillRect(0, 0, 3, TFT_HEIGHT, accent);
  drawPxF(12, 8, "FM", accent, paper);
  drawPxF(30, 8, "87.5-108.0MHz", sub, paper);
  // v5.11.1：编码器旋转模式徽标（调频 / 音量；单击编码器切换）
  ui->fillRoundRect(122, 6, 30, 14, 4, accent);
  drawCn(137, 7, radioEncVolMode ? "音量" : "调频", paper, accent, lgfx::textdatum_t::top_center);
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(ink, paper);
  ui->drawString(fb, TFT_WIDTH / 2, 28);
  const int uw = 64;
  const int ux = radioFreqToX(radioFreqX10, 48, uw);
  ui->fillRect(48, 61, uw, 1, rgb565(198, 202, 210));
  ui->fillRect(ux - 4, 60, 8, 3, accent);
  drawCn(TFT_WIDTH / 2, 68, stName, ink, paper, lgfx::textdatum_t::top_center);
  ui->fillCircle(TFT_WIDTH / 2 - 26, 93, 2, stCol);
  drawCn(TFT_WIDTH / 2 - 20, 87, stShort, sub, paper);
  const int baseY = 110;
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
    const int x = 14 + i * 8;
    const int h = audioFresh ? musicSpecHeight(i, 12) : 0;
    ui->fillRect(x, baseY - (h > 0 ? h : 1), 5, (h > 0 ? h : 1), (h > 0) ? blend565(sub, ink, 120) : rgb565(206, 210, 218));
  }
  // v5.11.1：音量模式加粗音量条（此时旋转编码器调音量）
  const int vh = radioEncVolMode ? 4 : 2;
  const int vy = 118 - vh;
  ui->fillRect(14, vy, 132, vh, rgb565(214, 218, 226));
  ui->fillRect(14, vy, 132 * (int)radioVolume / 100, vh, accent);
}

static void drawMusicPage(uint32_t now) {
  const uint16_t pink = rgb565(255, 96, 170);
  drawBackdrop();
  // v5.8.1：去掉空顶栏，全部样式从 y=3 起铺满屏幕

  const bool wifiOk = (wifiState == WS_CONNECTED);
  const bool fresh = musicHasTelemetry && (uint32_t)(now - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  if (!fresh) {
    musicLyricsReset();
    musicResetVisuals();
    const bool bridgeOk = musicBridgeAt && (uint32_t)(now - musicBridgeAt) <= MUSIC_BRIDGE_TIMEOUT_MS;
    // 等待界面：中心双音符 + 呼吸圆环 + 状态胶囊
    const int cx = 80, cy = 42;
    const uint8_t pulse = (uint8_t)((now / 45U) & 0x3FU);
    ui->drawCircle(cx, cy, 21 + (pulse / 10), blend565(pink, C_BG, 180));
    ui->drawCircle(cx, cy, 29 + (pulse / 14), blend565(C_CYAN, C_BG, 210));
    ui->fillCircle(cx, cy, 20, C_CARD);
    ui->drawCircle(cx, cy, 20, blend565(pink, C_LINE, 130));
    drawMusicNote(cx - 6, cy - 10, C_TEXT, C_CARD);
    const uint16_t pillBg = rgb565(9, 16, 34);
    ui->fillRoundRect(10, 82, 140, 40, 8, pillBg);
    ui->drawRoundRect(10, 82, 140, 40, 8, blend565(wifiOk ? pink : C_RED, C_LINE, 150));
    ui->fillCircle(19, 94, 2, !wifiOk ? C_RED : (bridgeOk ? C_GREEN : C_YELLOW));
    drawCn(25, 88, wifiOk ? "等待电脑音乐数据..." : "WiFi 未连接", wifiOk ? C_TEXT : C_ORANGE, pillBg);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(wifiOk ? (bridgeOk ? C_GREEN : C_DIM) : C_RED, pillBg);
    ui->drawString(wifiOk ? (bridgeOk ? "PC-AGENT MUSIC ONLINE" : "PC-AGENT MUSIC OFFLINE") : "NO WIFI  NO MUSIC", 25, 108);
    return;
  }

  musicAnimateVisuals(now);
  musicLyricsUpdate(now, musicTelemetry.lyricPrev, musicTelemetry.lyricCur, musicTelemetry.lyricNext);

  const bool playing = (musicTelemetry.flags & 0x02) != 0;
  uint32_t dur = (uint32_t)musicTelemetry.durationSec;
  uint32_t elapsed = (uint32_t)musicTelemetry.progressSec;
  if (playing) elapsed += (uint32_t)((now - musicLastPacketAt) / 1000UL);
  if (dur > 0 && elapsed > dur) elapsed = dur;
  const int pct = (dur > 0) ? (int)((elapsed * 100UL) / dur) : 0;
  char t1[12], t2[12];
  snprintf(t1, sizeof(t1), "%02lu:%02lu", (unsigned long)(elapsed / 60UL), (unsigned long)(elapsed % 60UL));
  if (dur > 0) snprintf(t2, sizeof(t2), "%02lu:%02lu", (unsigned long)(dur / 60UL), (unsigned long)(dur % 60UL));
  else strlcpy(t2, "--:--", sizeof(t2));
  char tb[112];
  const float beat = musicBeatSmooth / 255.0f;
  const float level = musicLevelSmooth / 255.0f;

  if (musicStyle == 1) {
    // ===== 样式 1：沉浸歌词（顶部歌名 + 大歌词平滑滚动卡片 + 16 段真实频谱 + 进度） =====
    char line[112], fitted[84];
    if (musicShow(MV_TITLE) && musicShow(MV_ARTIST)) snprintf(line, sizeof(line), "%s - %s", musicTelemetry.title, musicTelemetry.artist);
    else if (musicShow(MV_TITLE)) strlcpy(line, musicTelemetry.title, sizeof(line));
    else if (musicShow(MV_ARTIST)) strlcpy(line, musicTelemetry.artist, sizeof(line));
    else line[0] = '\0';
    if (line[0]) {
      fitUtf8(fitted, sizeof(fitted), line, 22, true);
      const uint16_t topBg = backdropColorAt(9);
      ui->fillCircle(11, 9, 2 + (int)(beat * 1.6f), playing ? pink : C_DIM);
      drawCn(18, 3, fitted, playing ? C_TEXT : C_DIM, topBg);
    }

    if (musicShow(MV_LYRICS)) {
      // 歌词卡片（x 4..156, y 18..86）
      drawCard(4, 18, 152, 68, rgb565(17, 20, 42), blend565(pink, C_LINE, (uint8_t)(140 + beat * 90)), 8);
      ui->fillRoundRect(5, 24, 2, 56, 1, blend565(pink, C_LINE, (uint8_t)(110 + beat * 130)));
      ui->fillRoundRect(153, 24, 2, 56, 1, blend565(C_CYAN, C_LINE, 160));
      musicDrawLyrics(now, 7, 21, 146, 63, 29, 17, rgb565(17, 20, 42));
    }

    // 16 段频谱（底部基线 104，最高 16px）
    if (musicShow(MV_SPECTRUM)) {
      const int baseY = 104;
      const uint8_t glow = (uint8_t)(40 + beat * 140);
      ui->fillRoundRect(9, 105, 142, 1, 0, blend565(backdropColorAt(105), pink, glow));
      for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
        const int x = 9 + i * 9;
        const int h = musicSpecHeight(i, 16);
        const int ph = musicPeakHeight(i, 16);
        const uint16_t col = (i < 8) ? blend565(C_CYAN, C_PURPLE, (uint8_t)(i * 255 / 8))
                                     : blend565(C_PURPLE, pink, (uint8_t)((i - 8) * 255 / 7));
        ui->fillRect(x, 104, 6, 1, rgb565(26, 36, 64));   // 底线
        if (h > 0) {
          const uint16_t bright = blend565(col, C_TEXT, (uint8_t)(beat * 70.0f));
          ui->fillRoundRect(x, baseY - h, 6, h, h >= 4 ? 2 : 1, bright);
          ui->fillRect(x + 1, baseY - h + 1, 2, h > 3 ? h / 2 : 1, blend565(bright, C_TEXT, 130));
        }
        if (ph > h + 1) ui->fillRect(x, baseY - ph - 1, 6, 1, blend565(col, C_TEXT, 190));
      }
    }

    if (musicShow(MV_PROGRESS)) drawBar(6, 110, 148, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 2) {
    // ===== 样式 2：霓虹电台（封面 + ON AIR 卡片 + 平滑歌词 + 镜像频谱 + 进度） =====
    drawCard(4, 3, 152, 46, C_CARD, blend565(C_LINE, pink, (uint8_t)(120 + beat * 130)), 7);
    // 封面：动态渐变方块 + 音符 + 节拍脉冲描边
    const uint16_t artA = blend565(C_CYAN, C_PURPLE, (uint8_t)((sinf((float)now * 0.0012f) * 0.5f + 0.5f) * 160.0f));
    const uint16_t artB = blend565(artA, pink, (uint8_t)(level * 140.0f));
    ui->fillRoundRect(10, 9, 30, 30, 7, artB);
    ui->fillRoundRect(12, 11, 26, 26, 6, blend565(artB, C_CARD, 70));
    drawMusicNote(15, 12, C_TEXT, artB);
    if (beat > 0.08f) ui->drawRoundRect(9, 8, 32, 32, 8, blend565(artB, C_TEXT, (uint8_t)(beat * 170.0f)));
    // 标题 / 歌手 / 状态
    if (musicShow(MV_TITLE)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.title, 16, true);
      drawCn(46, 6, tb, C_TEXT, C_CARD);
    }
    if (musicShow(MV_ARTIST)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.artist, 16, true);
      drawCn(46, 21, tb, C_DIM, C_CARD);
    }
    ui->fillCircle(48, 41, 2, playing ? C_GREEN : C_YELLOW);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(playing ? C_GREEN : C_YELLOW, C_CARD);
    ui->drawString(playing ? "ON AIR" : "PAUSED", 54, 41);

    // 歌词卡片
    if (musicShow(MV_LYRICS)) {
      drawCard(4, 53, 152, 41, rgb565(14, 18, 36), blend565(C_LINE, C_PURPLE, 140), 7);
      musicDrawLyrics(now, 6, 55, 148, 37, 55, 12, rgb565(14, 18, 36));
    }

    // 镜像频谱（中心线 105，上下各最多 5px）
    if (musicShow(MV_SPECTRUM)) {
      const int cyS = 102;
      for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
        const int x = 10 + i * 9;
        const int h = musicSpecHeight(i, 5);
        const int ph = musicPeakHeight(i, 5);
        const uint16_t col = (i < 8) ? blend565(C_CYAN, C_PURPLE, (uint8_t)(i * 255 / 8))
                                     : blend565(C_PURPLE, pink, (uint8_t)((i - 8) * 255 / 7));
        const uint16_t col2 = blend565(col, C_TEXT, (uint8_t)(beat * 65.0f));
        ui->fillRect(x, cyS, 5, 1, rgb565(26, 36, 64));
        if (h > 0) {
          ui->fillRoundRect(x, cyS - h, 5, h, 1, col2);
          ui->fillRoundRect(x, cyS + 1, 5, h, 1, blend565(col, C_BG, 90));
        }
        if (ph > h + 1) {
          ui->drawPixel(x + 2, cyS - ph - 1, blend565(col, C_TEXT, 190));
          ui->drawPixel(x + 2, cyS + ph + 1, blend565(col, C_BG, 120));
        }
      }
    }

    if (musicShow(MV_PROGRESS)) drawBar(6, 110, 148, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 3) {
    // ===== 样式 3：频谱舞台（大频谱柱 + 镜像倒影 + 当前歌词 + 节拍底线） =====
    char line[112], fitted[84];
    if (musicShow(MV_TITLE) || musicShow(MV_ARTIST)) {
      if (musicShow(MV_TITLE) && musicShow(MV_ARTIST)) snprintf(line, sizeof(line), "%s - %s", musicTelemetry.title, musicTelemetry.artist);
      else if (musicShow(MV_TITLE)) strlcpy(line, musicTelemetry.title, sizeof(line));
      else strlcpy(line, musicTelemetry.artist, sizeof(line));
      fitUtf8(fitted, sizeof(fitted), line, 23, true);
      drawCn(80, 3, fitted, playing ? C_TEXT : C_DIM, backdropColorAt(9), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_LYRICS)) {
      const char* cur = musicTelemetry.lyricCur;
      if (!cur[0]) cur = "♪ 纯音乐 / 暂无歌词";
      fitUtf8(fitted, sizeof(fitted), cur, 22, false);
      drawCn(80, 17, fitted, playing ? C_YELLOW : C_DIM, backdropColorAt(23), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_SPECTRUM)) {
    const int baseY = 96, maxH = 48, startX = 9, step = 9, bw = 6;
    const uint16_t glow = (uint8_t)(40 + beat * 150);
    ui->fillRoundRect(7, baseY + 1, 146, 1, 0, blend565(backdropColorAt(baseY), pink, glow));
    for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
      const int x = startX + i * step;
      const int h = musicSpecHeight(i, maxH);
      const int ph = musicPeakHeight(i, maxH);
      const uint16_t col = (i < 8) ? blend565(C_CYAN, C_PURPLE, (uint8_t)(i * 255 / 8))
                                   : blend565(C_PURPLE, pink, (uint8_t)((i - 8) * 255 / 7));
      const uint16_t bright = blend565(col, C_TEXT, (uint8_t)(beat * 70.0f));
      const int rh = h / 4;
      if (rh > 0) ui->fillRoundRect(x, baseY + 4, bw, rh > 8 ? 8 : rh, 1, blend565(backdropColorAt(baseY + 4), bright, 80));
      if (h > 0) {
        ui->fillRoundRect(x, baseY - h, bw, h, h >= 4 ? 2 : 1, bright);
        ui->fillRect(x + 1, baseY - h + 1, 2, h > 3 ? h / 2 : 1, blend565(bright, C_TEXT, 130));
        if (beat > 0.15f) ui->fillCircle(x + bw / 2, baseY - h - 2, 1, blend565(bright, C_TEXT, (uint8_t)(beat * 160.0f)));
      }
      if (ph > h + 1) ui->fillRect(x, baseY - ph - 1, bw, 1, blend565(col, C_TEXT, 190));
      ui->fillCircle(x + bw / 2, baseY + 3, 1, blend565(backdropColorAt(baseY + 3), bright, 150));
    }
    for (int i = 0; i < 7; i++) {
      const uint32_t hsh = (uint32_t)(i + 3) * 2654435761u;
      const int px = 14 + (int)((hsh >> 8) % 132u);
      const int py = baseY - 12 - (int)(fmodf((float)now * 0.018f + (float)((hsh >> 16) & 0x7Fu), 1.0f) * 34.0f);
      if (py > 36) ui->drawPixel(px, py, blend565(backdropColorAt(py), pink, (uint8_t)(110 + beat * 120.0f)));
    }
    }
    if (musicShow(MV_PROGRESS)) drawBar(6, 110, 148, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 4) {
    // ===== 样式 4：复古磁带（双卷轴旋转 + L/R VU 电平表 + 歌词） =====
    char fitted[84], line[112];
    if (musicShow(MV_TITLE) || musicShow(MV_ARTIST)) {
      if (musicShow(MV_TITLE) && musicShow(MV_ARTIST)) snprintf(line, sizeof(line), "%s - %s", musicTelemetry.title, musicTelemetry.artist);
      else if (musicShow(MV_TITLE)) strlcpy(line, musicTelemetry.title, sizeof(line));
      else strlcpy(line, musicTelemetry.artist, sizeof(line));
      fitUtf8(fitted, sizeof(fitted), line, 23, true);
      drawCn(80, 3, fitted, playing ? C_TEXT : C_DIM, backdropColorAt(9), lgfx::textdatum_t::top_center);
    }
    const uint16_t amber = rgb565(255, 186, 96);
    const uint16_t body = rgb565(38, 28, 34);
    ui->fillRoundRect(9, 19, 144, 66, 8, rgb565(6, 8, 16));
    ui->fillRoundRect(8, 17, 144, 66, 8, body);
    ui->drawRoundRect(8, 17, 144, 66, 8, blend565(amber, pink, (uint8_t)(60 + beat * 150.0f)));
    ui->fillRoundRect(12, 19, 136, 2, 1, blend565(body, amber, 120));
    for (int sx = 13; sx <= 147; sx += 134) {
      ui->fillCircle(sx, 21, 1, rgb565(140, 120, 110));
      ui->fillCircle(sx, 78, 1, rgb565(140, 120, 110));
    }
    ui->fillRoundRect(18, 27, 124, 34, 4, rgb565(14, 10, 18));
    ui->drawRoundRect(18, 27, 124, 34, 4, blend565(amber, C_LINE, 130));
    ui->fillRect(52, 40, 56, 6, rgb565(74, 54, 48));
    ui->fillRect(52, 40, 56, 1, rgb565(110, 84, 70));
    const float rot = playing ? ((float)now * (0.0022f + 0.0040f * level)) : 0.35f;
    for (int r = 0; r < 2; r++) {
      const int rx = (r == 0) ? 50 : 110;
      const int ry = 44;
      const uint16_t rim = blend565(body, amber, playing ? 150 : 80);
      ui->fillCircle(rx, ry, 15, rgb565(20, 16, 24));
      ui->drawCircle(rx, ry, 15, rim);
      ui->drawCircle(rx, ry, 10, rgb565(70, 56, 62));
      ui->fillCircle(rx, ry, 5, blend565(amber, body, 110));
      ui->fillCircle(rx, ry, 1, C_TEXT);
      for (int k = 0; k < 4; k++) {
        const float a = rot * (r == 0 ? 1.0f : 1.08f) + (float)k * 1.5707963f;
        ui->drawLine(rx + (int)(cosf(a) * 6.0f), ry + (int)(sinf(a) * 6.0f),
                     rx + (int)(cosf(a) * 14.0f), ry + (int)(sinf(a) * 14.0f), rgb565(236, 220, 196));
      }
    }
    float lvL = 0.0f, lvR = 0.0f;
    for (int i = 0; i < 8; i++) { lvL += musicSpecSmooth[i]; lvR += musicSpecSmooth[i + 8]; }
    int vuL = clampInt((int)(lvL / 8.0f * 100.0f / 255.0f), 0, 100);
    int vuR = clampInt((int)(lvR / 8.0f * 100.0f / 255.0f), 0, 100);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(rgb565(190, 170, 150), body);
    ui->drawString("L", 20, 73);
    ui->drawString("R", 88, 73);
    drawBar(29, 70, 48, 6, vuL, blend565(C_GREEN, C_YELLOW, (uint8_t)(vuL * 2)), rgb565(24, 18, 24));
    drawBar(97, 70, 48, 6, vuR, blend565(C_GREEN, C_YELLOW, (uint8_t)(vuR * 2)), rgb565(24, 18, 24));
    if (musicShow(MV_LYRICS)) {
      const char* cur = musicTelemetry.lyricCur;
      if (!cur[0]) cur = "♪ 纯音乐 / 暂无歌词";
      fitUtf8(fitted, sizeof(fitted), cur, 22, false);
      drawCn(80, 88, fitted, playing ? C_YELLOW : C_DIM, backdropColorAt(94), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_PROGRESS)) drawBar(6, 110, 148, 4, pct, playing ? amber : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 5) {
    // ===== 样式 5：声波星球（中心发光球 + 环形频谱 + 轨道粒子 + 歌词） =====
    char fitted[84], line[112];
    if (musicShow(MV_TITLE) || musicShow(MV_ARTIST)) {
      if (musicShow(MV_TITLE) && musicShow(MV_ARTIST)) snprintf(line, sizeof(line), "%s - %s", musicTelemetry.title, musicTelemetry.artist);
      else if (musicShow(MV_TITLE)) strlcpy(line, musicTelemetry.title, sizeof(line));
      else strlcpy(line, musicTelemetry.artist, sizeof(line));
      fitUtf8(fitted, sizeof(fitted), line, 22, true);
      drawCn(80, 3, fitted, playing ? C_TEXT : C_DIM, backdropColorAt(9), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_ARTIST)) {
      fitUtf8(fitted, sizeof(fitted), musicTelemetry.artist, 22, true);
      drawCn(80, 16, fitted, C_DIM, backdropColorAt(22), lgfx::textdatum_t::top_center);
    }
    const int cx = 80, cy = 64;
    const int halo = 20 + (int)(beat * 4.0f);
    ui->fillCircle(cx, cy, halo, blend565(backdropColorAt(cy), pink, (uint8_t)(45 + beat * 90.0f)));
    ui->fillCircle(cx, cy, 16, rgb565(10, 14, 32));
    const float ant = 6.2831853f / 32.0f;
    const int ringMaxH = musicShow(MV_SPECTRUM) ? 12 : 0;
    for (int k = 0; k < 32; k++) {
      const int band = (k < 16) ? k : (31 - k);
      const int h = ringMaxH > 0 ? musicSpecHeight(band, ringMaxH) : 0;
      const int ph = ringMaxH > 0 ? musicPeakHeight(band, ringMaxH) : 0;
      const float a = (float)k * ant - 1.5707963f + sinf((float)now * 0.0005f) * 0.08f;
      const float ca = cosf(a), sa = sinf(a);
      const uint16_t col = blend565(C_CYAN, pink, (uint8_t)(band * 255 / 15));
      const uint16_t bright = blend565(col, C_TEXT, (uint8_t)(beat * 70.0f));
      if (h > 0) {
        ui->drawLine(cx + (int)(ca * 18.0f), cy + (int)(sa * 18.0f),
                     cx + (int)(ca * (float)(18 + h)), cy + (int)(sa * (float)(18 + h)), bright);
        if (h > 1) ui->drawLine(cx + (int)(ca * 18.0f) + 1, cy + (int)(sa * 18.0f),
                                cx + (int)(ca * (float)(18 + h)) + 1, cy + (int)(sa * (float)(18 + h)),
                                blend565(backdropColorAt(cy), bright, 90));
        if (ph > h + 1) ui->drawPixel(cx + (int)(ca * (float)(19 + ph)), cy + (int)(sa * (float)(19 + ph)), C_TEXT);
      }
    }
    for (int i = 0; i < 10; i++) {
      const float a = (float)now * 0.001f * (0.45f + (float)(i % 3) * 0.12f) + (float)i * 0.6283185f;
      const float rr = 26.0f + sinf((float)now * 0.002f + (float)i) * 2.0f;
      const int px = cx + (int)(cosf(a) * rr);
      const int py = cy + (int)(sinf(a) * rr * 0.92f);
      const uint16_t pc = (i % 3 == 0) ? C_YELLOW : ((i % 3 == 1) ? C_CYAN : pink);
      ui->fillCircle(px, py, (i % 4 == 0) ? 2 : 1, pc);
    }
    float mix = level * 160.0f + beat * 95.0f;
    if (mix > 255.0f) mix = 255.0f;
    const uint16_t core = blend565(C_CYAN, pink, (uint8_t)mix);
    ui->fillCircle(cx, cy, 13, blend565(backdropColorAt(cy), core, 150));
    ui->fillCircle(cx, cy, 11, core);
    ui->fillCircle(cx - 3, cy - 4, 6, blend565(core, C_TEXT, 110));
    drawMusicNote(cx - 6, cy - 9, rgb565(8, 10, 24), core);
    if (musicShow(MV_LYRICS)) {
      const char* cur = musicTelemetry.lyricCur;
      if (!cur[0]) cur = "♪ 纯音乐 / 暂无歌词";
      fitUtf8(fitted, sizeof(fitted), cur, 22, false);
      drawCn(80, 96, fitted, playing ? C_YELLOW : C_DIM, backdropColorAt(102), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_PROGRESS)) drawBar(6, 112, 148, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 6) {
    // ===== 样式 6：极光律动（全屏流动极光波带 + 中央歌曲信息 + 歌词 / 进度） =====
    const uint16_t bgTop = rgb565(4, 7, 22);
    ui->fillScreen(bgTop);
    auto sky6 = [&](int y) -> uint16_t {
      if (y < 0) y = 0;
      if (y > TFT_HEIGHT - 1) y = TFT_HEIGHT - 1;
      return blend565(rgb565(4, 7, 22), rgb565(14, 22, 52), (uint8_t)(y * 255 / 127));
    };
    for (int y = 0; y < TFT_HEIGHT; y += 8) {
      ui->fillRect(0, y, TFT_WIDTH, 8, blend565(rgb565(4, 7, 22), rgb565(14, 22, 52), (uint8_t)(y * 255 / 124)));
    }
    for (int r = 0; r < 3; r++) {
      const uint16_t cLow = (r == 0) ? rgb565(64, 230, 190) : ((r == 1) ? rgb565(90, 140, 255) : pink);
      const uint16_t cHigh = (r == 2) ? rgb565(255, 150, 210) : rgb565(70, 220, 255);
      for (int x = 0; x < TFT_WIDTH; x += 2) {
        const float fx = (float)x;
        const float sp = 0.55f + (float)r * 0.17f;
        const float yBase = 46.0f + (float)r * 22.0f
          + sinf(fx * 0.036f + (float)now * 0.0014f * sp + (float)r * 1.9f) * (9.0f + beat * 7.0f)
          + sinf(fx * 0.088f - (float)now * 0.0011f + (float)r) * 4.0f;
        for (int k = 0; k < 4; k++) {
          const int yy = (int)yBase - k * 2;
          if (yy < 0 || yy >= TFT_HEIGHT - 1) continue;
          const uint8_t a = (uint8_t)((k == 0 ? 150 : 150 - k * 36) * (0.65f + 0.35f * level));
          if (a < 10) continue;
          ui->fillRect(x, yy, 2, 2, blend565(sky6(yy), blend565(cLow, cHigh, (uint8_t)(k * 55)), a));
        }
      }
    }
    // 中央歌曲信息
    if (musicShow(MV_TITLE)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.title, 18, true);
      drawCn(80, 30, tb, C_TEXT, sky6(36), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_ARTIST)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.artist, 20, true);
      drawCn(80, 46, tb, C_DIM, sky6(52), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_LYRICS)) {
      const char* cur = musicTelemetry.lyricCur;
      if (!cur[0]) cur = "♪ 纯音乐 / 暂无歌词";
      fitUtf8(tb, sizeof(tb), cur, 22, false);
      drawCn(80, 72, tb, playing ? C_YELLOW : C_DIM, sky6(78), lgfx::textdatum_t::top_center);
    }
    if (musicShow(MV_SPECTRUM)) {
      for (int i = 0; i < 16; i++) {
        const int h = musicSpecHeight(i, 12);
        if (h <= 0) continue;
        const int x = 14 + i * 8;
        ui->fillRoundRect(x, 109 - h, 5, h, 2, blend565(C_CYAN, pink, (uint8_t)(i * 255 / 15)));
      }
    }
    if (musicShow(MV_PROGRESS)) drawBar(8, 112, 144, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 7) {
    // ===== 样式 7：黑胶特写（左侧旋转大唱片 + 右侧信息栏 + 进度） =====
    const int vx = 46, vy = 62, vr = 44;
    const int glowR = vr + 4 + (int)(beat * 4.0f);
    ui->fillCircle(vx, vy, glowR, blend565(backdropColorAt(vy), pink, (uint8_t)(40 + beat * 120.0f)));
    ui->fillCircle(vx, vy, vr, rgb565(8, 10, 18));
    for (int r = vr - 3; r >= 8; r -= 5) {
      ui->drawCircle(vx, vy, r, ((r / 5) & 1) ? rgb565(38, 42, 62) : rgb565(20, 23, 38));
    }
    const float rot = playing ? ((float)now * (0.0024f + 0.0034f * level)) : 0.6f;
    for (int k = 0; k < 16; k++) {
      const float a = rot + (float)k * 0.098f;
      const int r0 = vr - 10 - (k % 3) * 7;
      ui->drawPixel(vx + (int)(cosf(a) * (float)r0), vy + (int)(sinf(a) * (float)r0), blend565(rgb565(8, 10, 18), C_TEXT, 120));
    }
    // 环形频谱贴在外沿
    if (musicShow(MV_SPECTRUM)) {
      for (int i = 0; i < 16; i++) {
        const float a = -1.5707963f + (float)i * (6.2831853f / 16.0f);
        const int h = musicSpecHeight(i, 9);
        const uint16_t col = blend565(C_CYAN, pink, (uint8_t)(i * 255 / 15));
        ui->drawLine(vx + (int)(cosf(a) * 46.0f), vy + (int)(sinf(a) * 46.0f),
                     vx + (int)(cosf(a) * (46.0f + (float)h)), vy + (int)(sinf(a) * (46.0f + (float)h)), col);
      }
    }
    ui->fillCircle(vx, vy, 15, blend565(pink, C_TEXT, 30));
    ui->fillCircle(vx, vy, 13, blend565(pink, rgb565(60, 30, 70), 120));
    ui->fillCircle(vx, vy, 3, C_BG);
    ui->drawPixel(vx + (int)(cosf(rot) * 8.0f), vy + (int)(sinf(rot) * 8.0f), C_TEXT);
    // 右侧信息
    if (musicShow(MV_TITLE)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.title, 5, true);
      drawCn(96, 8, tb, C_TEXT, backdropColorAt(14));
    }
    if (musicShow(MV_ARTIST)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.artist, 5, true);
      drawCn(96, 24, tb, C_DIM, backdropColorAt(30));
    }
    if (musicShow(MV_LYRICS)) {
      const char* cur = musicTelemetry.lyricCur;
      if (!cur[0]) cur = "♪ 纯音乐";
      fitUtf8(tb, sizeof(tb), cur, 5, false);
      drawCn(96, 42, tb, playing ? C_YELLOW : C_DIM, backdropColorAt(48));
    }
    if (musicShow(MV_TIMES)) {
      ui->setFont(&lgfx::fonts::Font0);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_left);
      ui->setTextColor(playing ? pink : C_DIM, backdropColorAt(62));
      ui->drawString(t1, 96, 58);
      ui->setTextColor(C_DIM, backdropColorAt(62));
      ui->drawString(t2, 96, 68);
    }
    if (musicShow(MV_PROGRESS)) {
      drawBar(96, 80, 58, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    }
    ui->fillCircle(98, 98, 2, playing ? C_GREEN : C_YELLOW);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(playing ? C_GREEN : C_YELLOW, backdropColorAt(98));
    ui->drawString(playing ? "PLAYING" : "PAUSED", 104, 98);
    if (musicShow(MV_SPECTRUM)) {
      for (int i = 0; i < 8; i++) {
        const int h = musicSpecHeight(i, 14);
        if (h > 0) ui->fillRoundRect(96 + i * 8, 114 - h, 5, h, 1, blend565(C_CYAN, pink, (uint8_t)(i * 255 / 7)));
      }
    }
    return;
  }

  if (musicStyle == 8) {
    // ===== 样式 8：歌词卡片（大圆角歌词卡 + 顶部渐变信息条 + 底部频谱与进度） =====
    const uint16_t artA = blend565(C_CYAN, C_PURPLE, (uint8_t)((sinf((float)now * 0.0010f) * 0.5f + 0.5f) * 150.0f));
    const uint16_t artB = blend565(artA, pink, (uint8_t)(80 + beat * 130.0f));
    ui->fillRoundRect(4, 3, 152, 28, 7, blend565(C_CARD, artB, 70));
    if (musicShow(MV_TITLE)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.title, 20, true);
      drawCn(10, 6, tb, C_TEXT, blend565(C_CARD, artB, 70));
    }
    if (musicShow(MV_ARTIST)) {
      fitUtf8(tb, sizeof(tb), musicTelemetry.artist, 20, true);
      drawCn(10, 18, tb, C_DIM, blend565(C_CARD, artB, 70));
    }
    if (musicShow(MV_LYRICS)) {
      drawCard(4, 34, 152, 56, rgb565(16, 20, 42), blend565(pink, C_LINE, (uint8_t)(130 + beat * 90)), 8);
      musicDrawLyrics(now, 8, 36, 144, 52, 45, 15, rgb565(16, 20, 42));
    } else if (musicShow(MV_SPECTRUM)) {
      // 隐藏歌词时用大频谱填补卡片区域
      drawCard(4, 34, 152, 56, rgb565(16, 20, 42), C_LINE, 8);
      for (int i = 0; i < 16; i++) {
        const int h = musicSpecHeight(i, 44);
        if (h <= 0) continue;
        const int x = 12 + i * 9;
        ui->fillRoundRect(x, 87 - h, 6, h, 2, blend565(C_CYAN, pink, (uint8_t)(i * 255 / 15)));
      }
    }
    if (musicShow(MV_SPECTRUM) && musicShow(MV_LYRICS)) {
      for (int i = 0; i < 16; i++) {
        const int h = musicSpecHeight(i, 12);
        if (h > 0) ui->fillRoundRect(12 + i * 9, 104 - h, 6, h, 1, blend565(C_CYAN, pink, (uint8_t)(i * 255 / 15)));
      }
    }
    if (musicShow(MV_PROGRESS)) drawBar(6, 110, 148, 4, pct, playing ? pink : C_DIM, C_PANEL2);
    if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
    return;
  }

  if (musicStyle == 9)  { drawMusicStyle9(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 10) { drawMusicStyle10(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 11) { drawMusicStyle11(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 12) { drawMusicStyle12(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 13) { drawMusicStyle13(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 14) { drawMusicStyle14(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 15) { drawMusicStyle15(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 16) { drawMusicStyle16(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 17) { drawMusicStyle17(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 18) { drawMusicStyle18(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 19) { drawMusicStyle19(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 20) { drawMusicStyle20(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 21) { drawMusicStyle21(now, playing, pct, t1, t2, beat, level); return; }
  if (musicStyle == 22) { drawMusicStyle22(now, playing, pct, t1, t2, beat, level); return; }

  // ===== 样式 0（默认）：流光唱片（旋转黑胶 + 环形真实频谱 + 节拍光晕 + 平滑歌词 + 进度） =====
  const int vx = 29, vy = 34, vr = 15;
  // 环形频谱：16 段沿圆周分布（r 18..23）
  const float ant = 6.2831853f / (float)MUSIC_BAND_COUNT;
  if (musicShow(MV_SPECTRUM)) {
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
    const float ang = -1.5707963f + (float)i * ant;
    const float ca = cosf(ang), sa = sinf(ang);
    const int h = musicSpecHeight(i, 5);
    const uint16_t col = blend565(C_CYAN, rgb565(255, 190, 84), (uint8_t)(i * 255 / 15));
    const int x0 = vx + (int)(ca * 18.0f), yy0 = vy + (int)(sa * 18.0f);
    if (h > 0) {
      const int x1 = vx + (int)(ca * (float)(18 + h)), yy1 = vy + (int)(sa * (float)(18 + h));
      ui->drawLine(x0, yy0, x1, yy1, blend565(col, C_TEXT, (uint8_t)(beat * 80.0f)));
      ui->drawLine(x0 + 1, yy0, x1 + 1, yy1, blend565(col, backdropColorAt(vy), 90));
    } else {
      ui->drawPixel(x0, yy0, rgb565(40, 54, 92));
    }
    const int ph = musicPeakHeight(i, 5);
    if (ph > h) ui->drawPixel(vx + (int)(ca * (float)(19 + ph)), vy + (int)(sa * (float)(19 + ph)), C_TEXT);
  }
  }
  // 节拍光晕 + 黑胶唱片
  const int glowR = vr + 3 + (int)(beat * 3.0f);
  ui->fillCircle(vx, vy, glowR, blend565(backdropColorAt(vy), pink, (uint8_t)(45 + beat * 130.0f)));
  ui->fillCircle(vx, vy, vr, rgb565(9, 11, 20));
  for (int r = vr - 2; r >= 5; r -= 3) ui->drawCircle(vx, vy, r, (r % 2 == 0) ? rgb565(34, 38, 56) : rgb565(20, 23, 36));
  const float rot = playing ? ((float)now * (0.0026f + 0.0032f * level)) : 0.7f;
  for (int k = 0; k < 10; k++) {
    const float a = rot + (float)k * 0.11f;
    ui->drawPixel(vx + (int)(cosf(a) * (float)(vr - 4)), vy + (int)(sinf(a) * (float)(vr - 4)),
                  blend565(rgb565(9, 11, 20), C_TEXT, 135));
  }
  ui->fillCircle(vx, vy, 5, blend565(pink, C_TEXT, 30));
  ui->fillCircle(vx, vy, 4, pink);
  ui->fillCircle(vx, vy, 1, C_CARD);
  ui->drawPixel(vx + (int)(cosf(rot) * 4.0f), vy + (int)(sinf(rot) * 4.0f), C_TEXT);

  // 右侧歌名 / 歌手 / 状态
  if (musicShow(MV_TITLE)) {
    fitUtf8(tb, sizeof(tb), musicTelemetry.title, 16, true);
    drawCn(54, 5, tb, C_TEXT, backdropColorAt(11));
  }
  if (musicShow(MV_ARTIST)) {
    fitUtf8(tb, sizeof(tb), musicTelemetry.artist, 16, true);
    drawCn(54, 19, tb, C_DIM, backdropColorAt(25));
  }
  ui->fillCircle(56, 41, 2, playing ? C_GREEN : C_YELLOW);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_left);
  ui->setTextColor(playing ? pink : C_DIM, backdropColorAt(41));
  ui->drawString(playing ? "NOW PLAYING" : "PAUSED", 62, 41);

  // 歌词卡片（x 4..156, y 58..106）
  if (musicShow(MV_LYRICS)) {
    drawCard(4, 58, 152, 48, rgb565(14, 18, 38), blend565(pink, C_LINE, 130), 6);
    musicDrawLyrics(now, 6, 60, 148, 44, 61, 12, rgb565(14, 18, 38));
  }

  // 进度条 + 播放头光点 + 时间
  if (musicShow(MV_PROGRESS)) {
    drawBar(6, 110, 148, 5, pct, playing ? pink : C_DIM, C_PANEL2);
    ui->drawRoundRect(6, 110, 148, 5, 2, C_LINE);
    if (playing && pct > 0) {
      int hx = 6 + (148 * pct) / 100;
      if (hx > 152) hx = 152;
      ui->fillCircle(hx, 112, 2 + (int)(beat * 1.5f), blend565(pink, C_TEXT, 170));
    }
  }
  if (musicShow(MV_TIMES)) musicDrawTimes(now, 118, playing, t1, t2);
}

// ================= v5.4 时钟页（4 样式 + 农历 / 节假日 + 秒表 / 倒计时） =================
const char* clockStyleNameCn(int style) {
  switch (style) {
    case 1: return "霓虹矩阵";
    case 2: return "经典腕表";
    case 3: return "巨幕秒数";
    case 4: return "翻页时钟";
    case 5: return "辉光管";
    case 6: return "世界时钟";
    case 7: return "便利贴";
    case 8: return "冷色调";
    case 9: return "喜庆节日";
    case 10: return "复古电子表";
    case 11: return "太空人一";
    case 12: return "太空人二";
    case 13: return "巨型月亮";
    case 14: return "绿色竹林";
    case 15: return "绿色调";
    case 16: return "赛博朋克";
    case 17: return "青黄色调";
    case 18: return "黑白调";
    case 19: return "任务时钟";
    default: return "流光极简";
  }
}
const char* clockStyleShortCn(int style) { return clockStyleNameCn(style); }

const char* countdownStyleNameCn(int style) {
  switch (style) {
    case 1: return "霓虹光环";
    case 2: return "翻页大字";
    case 3: return "心跳警报";
    case 4: return "宇航员一";
    case 5: return "宇航员二";
    case 6: return "宇航员三";
    default: return "经典沙漏";
  }
}
const char* stopwatchStyleNameCn(int style) {
  switch (style) {
    case 1: return "宇航员一";
    case 2: return "宇航员二";
    case 3: return "宇航员三";
    default: return "经典秒表";
  }
}

const char* alarmSoundNameCn(int sound) {
  switch (sound) {
    case 1: return "警车警报";
    case 2: return "卡农";
    case 3: return "致爱丽丝";
    case 4: return "欢乐颂";
    case 5: return "小星星";
    default: return "滴嘟警报";
  }
}

const char* clockInfoStyleNameCn(int style) {
  switch (style) {
    case 1: return "经典卡片";
    case 2: return "霓虹胶囊";
    case 3: return "翻页贴纸";
    case 4: return "极简文字";
    default: return "跟随表盘";
  }
}

// 2020..2045 农历年编码（lunardate YEAR_INFOS：低 4 位闰月，bit16 闰月大小，bit(16-m) 各月大小，1=30 天 0=29 天）
static const uint32_t LUNAR_INFOS[26] = {
  0x07954, 0x06AA0, 0x0AD50, 0x05B52, 0x04B60, 0x0A6E6, 0x0A4E0, 0x0D260, 0x0EA65,
  0x0D530, 0x05AA0, 0x076A3, 0x096D0, 0x04AFB, 0x04AD0, 0x0A4D0, 0x1D0B6, 0x0D250,
  0x0D520, 0x0DD45, 0x0B5A0, 0x056D0, 0x055B2, 0x049B0, 0x0A577, 0x0A4B0
};
const int LUNAR_FIRST_YEAR = 2020;
const int LUNAR_YEAR_COUNT = 26;

struct LunarDateInfo {
  bool ok;
  int year;
  int month;
  int day;
  bool leap;
  int monthDays;   // 当月天数
};

static long daysFromCivil(int y, int m, int d) {
  y -= (m <= 2);
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153U * (unsigned)(m + (m > 2 ? -3 : 9)) + 2U) / 5U + (unsigned)d - 1U;
  const unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
  return (long)era * 146097L + (long)doe - 719468L;
}

static int lunarYearDays(uint32_t info) {
  int days = 0;
  for (int m = 1; m <= 12; m++) days += ((info >> (16 - m)) & 1U) ? 30 : 29;
  if (info & 0x0F) days += ((info >> 16) & 1U) ? 30 : 29;
  return days;
}

static int lunarMonthDays(uint32_t info, int month) {
  return ((info >> (16 - month)) & 1U) ? 30 : 29;
}

static bool solarToLunar(int sy, int sm, int sd, LunarDateInfo& out) {
  memset(&out, 0, sizeof(out));
  long offset = daysFromCivil(sy, sm, sd) - daysFromCivil(2020, 1, 25);
  if (offset < 0) return false;
  int idx = 0;
  for (; idx < LUNAR_YEAR_COUNT; idx++) {
    int yd = lunarYearDays(LUNAR_INFOS[idx]);
    if (offset < yd) break;
    offset -= yd;
  }
  if (idx >= LUNAR_YEAR_COUNT) return false;
  const uint32_t info = LUNAR_INFOS[idx];
  const int leap = (int)(info & 0x0FU);
  int rem = (int)offset;
  int month = 0, day = 0, mdays = 29;
  bool isLeap = false;
  for (int m = 1; m <= 12 && !month; m++) {
    int len = lunarMonthDays(info, m);
    if (rem < len) { month = m; day = rem + 1; mdays = len; isLeap = false; break; }
    rem -= len;
    if (leap == m) {
      int llen = ((info >> 16) & 1U) ? 30 : 29;
      if (rem < llen) { month = m; day = rem + 1; mdays = llen; isLeap = true; break; }
      rem -= llen;
    }
  }
  if (!month) return false;
  out.ok = true;
  out.year = LUNAR_FIRST_YEAR + idx;
  out.month = month;
  out.day = day;
  out.leap = isLeap;
  out.monthDays = mdays;
  return true;
}

static void holidayAppend(char* buf, size_t n, const char* name) {
  if (!name || !name[0]) return;
  size_t len = strlen(buf);
  if (len && len + 2 < n) { buf[len++] = '\xb7'; buf[len] = '\0'; }   // '·'
  strlcat(buf, name, n);
}

static void buildLunarAndHoliday(const struct tm& lt, char* lunarLine, size_t ln, char* holiday, size_t hn) {
  lunarLine[0] = '\0';
  holiday[0] = '\0';
  static const char* MONTHS[12] = {"正月", "二月", "三月", "四月", "五月", "六月",
                                   "七月", "八月", "九月", "十月", "冬月", "腊月"};
  static const char* DAYS[30] = {"初一", "初二", "初三", "初四", "初五", "初六", "初七", "初八", "初九", "初十",
                                 "十一", "十二", "十三", "十四", "十五", "十六", "十七", "十八", "十九", "二十",
                                 "廿一", "廿二", "廿三", "廿四", "廿五", "廿六", "廿七", "廿八", "廿九", "三十"};
  static const char* STEMS[10] = {"甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸"};
  static const char* BRANCHES[12] = {"子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"};
  static const char* ZODIAC[12] = {"鼠", "牛", "虎", "兔", "龙", "蛇", "马", "羊", "猴", "鸡", "狗", "猪"};

  const int sy = lt.tm_year + 1900, sm = lt.tm_mon + 1, sd = lt.tm_mday;
  LunarDateInfo lu;
  const bool lok = solarToLunar(sy, sm, sd, lu);
  if (lok) {
    const int si = ((lu.year - 4) % 10 + 10) % 10;
    const int bi = ((lu.year - 4) % 12 + 12) % 12;
    snprintf(lunarLine, ln, "农历%s%s%s%s%s", lu.leap ? "闰" : "", MONTHS[lu.month - 1], DAYS[lu.day - 1],
             STEMS[si], BRANCHES[bi]);
    // 补上生肖与“年”
    if (strlen(lunarLine) + 3 + 3 < ln) {
      strlcat(lunarLine, ZODIAC[bi], ln);
      strlcat(lunarLine, "年", ln);
    }
  }

  // 公历固定节日
  struct { uint8_t m, d; const char* name; } solar[] = {
    {1, 1, "元旦"}, {3, 8, "妇女节"}, {3, 12, "植树节"}, {5, 1, "劳动节"}, {5, 4, "青年节"},
    {6, 1, "儿童节"}, {7, 1, "建党节"}, {8, 1, "建军节"}, {9, 10, "教师节"}, {10, 1, "国庆节"},
    {12, 24, "平安夜"}, {12, 25, "圣诞节"}
  };
  for (size_t i = 0; i < sizeof(solar) / sizeof(solar[0]); i++) {
    if (sm == solar[i].m && sd == solar[i].d) holidayAppend(holiday, hn, solar[i].name);
  }
  // 清明（2000-2099 近似公式）
  if (sm == 4) {
    const int y = sy % 100;
    const int qd = (int)(y * 0.2422f + 4.81f) - y / 4;
    if (sd == qd) holidayAppend(holiday, hn, "清明节");
  }
  // 农历节日
  if (lok) {
    if (lu.month == 12 && !lu.leap && lu.day == lu.monthDays) holidayAppend(holiday, hn, "除夕");
    if (!lu.leap) {
      if (lu.month == 1 && lu.day == 1) holidayAppend(holiday, hn, "春节");
      else if (lu.month == 1 && lu.day == 15) holidayAppend(holiday, hn, "元宵节");
      else if (lu.month == 2 && lu.day == 2) holidayAppend(holiday, hn, "龙抬头");
      else if (lu.month == 5 && lu.day == 5) holidayAppend(holiday, hn, "端午节");
      else if (lu.month == 7 && lu.day == 7) holidayAppend(holiday, hn, "七夕节");
      else if (lu.month == 7 && lu.day == 15) holidayAppend(holiday, hn, "中元节");
      else if (lu.month == 8 && lu.day == 15) holidayAppend(holiday, hn, "中秋节");
      else if (lu.month == 9 && lu.day == 9) holidayAppend(holiday, hn, "重阳节");
      else if (lu.month == 12 && lu.day == 8) holidayAppend(holiday, hn, "腊八节");
      else if (lu.month == 12 && lu.day == 23) holidayAppend(holiday, hn, "小年");
    }
  }
}

// ================= v5.10.3 新增：时钟控件通用辅助（真实农历/节气、统一清晰像素字、3D 宇航员） =================
static const char* const CLK_WEEK_CN[7] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
static const char* const CLK_WEEK_FULL_CN[7] = {"星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};
static const char* const SOLAR_TERM_EN[24] = {
  "XIAOHAN", "DAHAN", "LICHUN", "YUSHUI", "JINGZHE", "CHUNFEN", "QINGMING", "GUYU",
  "LIXIA", "XIAOMAN", "MANGZHONG", "XIAZHI", "XIAOSHU", "DASHU", "LIQIU", "CHUSHU",
  "BAILU", "QIUFEN", "HANLU", "SHUANGJIANG", "LIDONG", "XIAOXUE", "DAXUE", "DONGZHI"
};
static const char* const SOLAR_TERM_CN[24] = {
  "小寒", "大寒", "立春", "雨水", "惊蛰", "春分", "清明", "谷雨",
  "立夏", "小满", "芒种", "夏至", "小暑", "大暑", "立秋", "处暑",
  "白露", "秋分", "寒露", "霜降", "立冬", "小雪", "大雪", "冬至"
};
static const char* solarTermCnFromEn(const char* en) {
  if (en) for (int i = 0; i < 24; i++) if (strcmp(en, SOLAR_TERM_EN[i]) == 0) return SOLAR_TERM_CN[i];
  return "节气";
}

static int solarTermDayOfMonth(int year, int idx) {
  static const float TERM_C[24] = {
    5.4055f, 20.12f, 3.87f, 18.73f, 5.63f, 20.646f, 4.81f, 20.1f,
    5.52f, 21.04f, 5.678f, 21.37f, 7.108f, 22.83f, 7.5f, 23.13f,
    7.646f, 23.042f, 8.318f, 23.438f, 7.438f, 22.36f, 7.18f, 21.94f
  };
  static const int MDAYS[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const int y = ((year % 100) + 100) % 100;
  int day = (int)floorf((float)y * 0.2422f + TERM_C[idx]) - (y - 1) / 4;
  const int maxd = MDAYS[idx / 2];
  if (day < 1) day = 1;
  if (day > maxd) day = maxd;
  return day;
}

// 紧凑农历（如“丙午年 冬月十五”）与当前节气英文大写
static void buildClockLunarNew(const struct tm& lt, char* lunarOut, size_t ln, char* termOut, size_t tn) {
  static const char* MONTHS[12] = {"正月", "二月", "三月", "四月", "五月", "六月",
                                   "七月", "八月", "九月", "十月", "冬月", "腊月"};
  static const char* DAYS[30] = {"初一", "初二", "初三", "初四", "初五", "初六", "初七", "初八", "初九", "初十",
                                 "十一", "十二", "十三", "十四", "十五", "十六", "十七", "十八", "十九", "二十",
                                 "廿一", "廿二", "廿三", "廿四", "廿五", "廿六", "廿七", "廿八", "廿九", "三十"};
  static const char* STEMS[10] = {"甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸"};
  static const char* BRANCHES[12] = {"子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"};
  if (lunarOut && ln) lunarOut[0] = '\0';
  if (termOut && tn) termOut[0] = '\0';
  const int sy = lt.tm_year + 1900, sm = lt.tm_mon + 1, sd = lt.tm_mday;
  LunarDateInfo lu;
  if (solarToLunar(sy, sm, sd, lu)) {
    const int si = ((lu.year - 4) % 10 + 10) % 10;
    const int bi = ((lu.year - 4) % 12 + 12) % 12;
    if (lunarOut && ln) {
      snprintf(lunarOut, ln, "%s%s%s年 %s%s", lu.leap ? "闰" : "", STEMS[si], BRANCHES[bi], MONTHS[lu.month - 1], DAYS[lu.day - 1]);
    }
  } else if (lunarOut && ln) {
    strlcpy(lunarOut, "农历 --", ln);
  }
  if (termOut && tn) {
    int best = -1;
    for (int m = 1; m <= 12; m++) {
      for (int k = 0; k < 2; k++) {
        const int idx = (m - 1) * 2 + k;
        const int d = solarTermDayOfMonth(sy, idx);
        if (m < sm || (m == sm && d <= sd)) best = idx;
      }
    }
    if (best < 0) best = 23;
    strlcpy(termOut, SOLAR_TERM_EN[best], tn);
  }
}

static void clkMakeHMS(const struct tm& lt, char* out, size_t n) {
  snprintf(out, n, "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
}
static void clkMakeDateDot(const struct tm& lt, char* out, size_t n) {
  snprintf(out, n, "%04d.%02d.%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

static void clkLunarCompact(const char* lunar, char* out, size_t n) {
  if (!n) return;
  size_t j = 0;
  for (const char* p = lunar ? lunar : ""; *p && j + 1 < n; ++p) {
    if (*p != ' ') out[j++] = *p;
  }
  out[j] = '\0';
}

// 统一大号时间：Font0 整数倍像素字（3x = 24px 高 / 144px 宽；2x = 16px 高 / 96px 宽），中文绝不缩放
static void clkDrawHms(int cx, int y, float scale, const char* hms, uint16_t colHM, uint16_t colSec, uint16_t bg, bool centered) {
  if (!hms || strlen(hms) < 8) return;
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(scale);
  char head[8];
  memcpy(head, hms, 6);
  head[6] = '\0';
  const int wh = ui->textWidth(head);
  const int ws = ui->textWidth(hms + 6);
  const int total = wh + ws;
  const int x = centered ? (cx - total / 2) : cx;
  drawPxF(x, y, head, colHM, bg, scale, lgfx::textdatum_t::top_left);
  drawPxF(x + wh, y, hms + 6, colSec, bg, scale, lgfx::textdatum_t::top_left);
}

// 倒计时 / 秒表共用的时间字符串（统一 HH:MM:SS）
static void dialFormatTime(bool isCountdown, char* out, size_t n) {
  if (isCountdown) {
    uint32_t sec = (cdRemainMs + 999UL) / 1000UL;
    snprintf(out, n, "%02lu:%02lu:%02lu", (unsigned long)(sec / 3600UL), (unsigned long)((sec % 3600UL) / 60UL),
             (unsigned long)(sec % 60UL));
  } else {
    uint32_t sec = swAccumMs / 1000UL;
    uint32_t h = sec / 3600UL;
    if (h > 99UL) h = 99UL;
    snprintf(out, n, "%02lu:%02lu:%02lu", (unsigned long)h, (unsigned long)((sec % 3600UL) / 60UL),
             (unsigned long)(sec % 60UL));
  }
}

// ---------- 3D 像素宇航员：绕自身竖直轴做真正的 3D 转身 ----------
// 头部用球面逐像素渲染：面罩是随偏航角滑动的球面帽（正面→侧面收窄成月牙→背面消失并露出后舱接缝），
// 躯干 / 背包 / 四肢为带透视收窄与前后遮挡排序的 3D 长方体。
static void drawAstronaut3D(int cx, int cy, float yaw, float scale, uint16_t white, uint16_t gray, uint16_t dark, uint16_t bg) {
  if (scale <= 0.02f) return;
  const float TAU = 6.2831853f;
  while (yaw < 0.0f) yaw += TAU;
  while (yaw >= TAU) yaw -= TAU;
  const float c = cosf(yaw), s = sinf(yaw);
  const float fx = s, fz = c;   // 面朝方向（视角坐标，+z 朝观众）
  const float rear = (c < 0.0f) ? -c : 0.0f;
  const uint16_t suitFront = white;
  const uint16_t suitBack = blend565(white, gray, 45);
  const uint16_t sideR = blend565(white, gray, 85);
  const uint16_t sideL = blend565(white, gray, 110);
  const uint16_t lineC = blend565(gray, dark, 80);
  const uint16_t lineL = gray;

  auto drawBox = [&](float x0, float x1, float y0, float y1, float z0, float z1,
                     uint16_t cf, uint16_t cb, uint16_t csr, uint16_t csl, uint16_t ol) {
    struct Face { float xa, xb, za; uint16_t col; };
    const float xm = (x0 + x1) * 0.5f, zm = (z0 + z1) * 0.5f;
    Face f[4] = {
      {x0 * c + z1 * s, x1 * c + z1 * s, -xm * s + z1 * c, cf},
      {x0 * c + z0 * s, x1 * c + z0 * s, -xm * s + z0 * c, cb},
      {x1 * c + z0 * s, x1 * c + z1 * s, -x1 * s + zm * c, csr},
      {x0 * c + z0 * s, x0 * c + z1 * s, -x0 * s + zm * c, csl}
    };
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) {
      if (f[j].za < f[i].za) { Face t = f[i]; f[i] = f[j]; f[j] = t; }
    }
    const int iy0 = cy + (int)lroundf(y0 * scale);
    const int iy1 = cy + (int)lroundf(y1 * scale);
    if (iy1 - iy0 < 0) return;
    const int ih = iy1 - iy0 + 1;
    for (int k = 0; k < 4; k++) {
      if (fabsf(f[k].xb - f[k].xa) < 0.05f) continue;
      int xa = cx + (int)lroundf(f[k].xa * scale);
      int xb = cx + (int)lroundf(f[k].xb * scale);
      if (xa > xb) { int t = xa; xa = xb; xb = t; }
      const int w = xb - xa + 1;
      if (w <= 0) continue;
      ui->fillRect(xa, iy0, w, ih, f[k].col);
      if (ol && k == 3) ui->drawRect(xa, iy0, w, ih, ol);
    }
  };

  // 手臂（远离观众的一侧先画，近侧在躯干之后画）
  auto drawArm = [&](float sideX) {
    const float x0 = sideX - 2.7f, x1 = sideX + 2.7f;
    drawBox(x0, x1, -2.0f, 11.5f, -3.2f, 3.4f, suitFront, suitBack, sideR, sideL, lineC);
    const int gx = cx + (int)lroundf((sideX * c + 2.4f * s) * scale);
    const int gy = cy + (int)lroundf(13.4f * scale);
    const int gr = (int)lroundf(2.6f * scale);
    if (gr >= 1) {
      ui->fillCircle(gx, gy, gr, (sideX * s > 0.05f) ? suitFront : sideR);
      ui->drawCircle(gx, gy, gr, lineC);
    }
  };
  const float depthArmR = -11.2f * s, depthArmL = 11.2f * s;
  const bool leftArmNear = depthArmL >= depthArmR;
  if (leftArmNear) drawArm(11.2f); else drawArm(-11.2f);

  // 双腿（按深度排序）+ 靴子
  auto drawLeg = [&](float sideX) {
    drawBox(sideX - 3.2f, sideX + 3.2f, 13.5f, 24.8f, -3.8f, 3.8f, suitFront, suitBack, sideR, sideL, lineC);
    drawBox(sideX * 1.04f - 4.0f, sideX * 1.04f + 4.0f, 22.6f, 26.5f, -4.3f, 4.8f,
            blend565(white, gray, 35), blend565(white, gray, 75), blend565(white, gray, 95), blend565(white, gray, 115), lineC);
  };
  const bool leftLegNear = (4.6f * s >= 0.0f);
  if (leftLegNear) drawLeg(4.6f); else drawLeg(-4.6f);
  if (leftLegNear) drawLeg(-4.6f); else drawLeg(4.6f);

  // 背包（背面朝观众时盖在躯干上）
  const uint16_t packFront = blend565(white, gray, 85);
  const uint16_t packBack = blend565(white, gray, 55);
  auto drawPack = [&]() {
    drawBox(-6.6f, 6.6f, -2.0f, 13.0f, -10.2f, -5.2f, packFront, packBack,
            blend565(white, gray, 110), blend565(white, gray, 130), lineC);
    if (c < -0.18f) {
      const int pcx = cx + (int)lroundf((-10.2f * s) * scale);
      const int pw = (int)lroundf(7.5f * fabsf(c) * scale);
      const int py = cy + (int)lroundf(1.0f * scale);
      const int ph = (int)lroundf(8.0f * scale);
      if (pw >= 4 && ph >= 4) {
        ui->fillRect(pcx - pw / 2, py, pw, ph, dark);
        ui->drawRect(pcx - pw / 2, py, pw, ph, lineL);
        const int mw = pw - 4 > 0 ? pw - 4 : 1;
        ui->fillRect(pcx - mw / 2, py + 2, mw, 1, gray);
        ui->fillRect(pcx - mw / 2, py + ph - 3, mw, 1, rgb565(92, 132, 152));
        ui->fillRect(pcx - mw / 2, py + 2, mw, 1, gray);
      }
      ui->fillRect(pcx - 1, py - 3, 2, 3, lineL);
    }
  };
  if (c >= 0.0f) drawPack();

  // 躯干
  drawBox(-8.0f, 8.0f, -4.0f, 14.5f, -5.0f, 5.4f, suitFront, suitBack, sideR, sideL, lineC);
  // 胸前控制面板（随正面透视收窄并左右滑动）
  if (c > 0.22f) {
    const int pcx = cx + (int)lroundf((5.4f * s) * scale);
    const int pw = (int)lroundf(7.2f * c * scale);
    const int py = cy + (int)lroundf(0.0f * scale);
    const int ph = (int)lroundf(7.0f * scale);
    if (pw >= 3 && ph >= 3) {
      ui->fillRect(pcx - pw / 2, py, pw, ph, dark);
      ui->drawRect(pcx - pw / 2, py, pw, ph, lineL);
      if (pw >= 7 && ph >= 5) {
        ui->fillRect(pcx - pw / 2 + 2, py + 2, pw - 4, 1, gray);
        ui->fillRect(pcx - pw / 2 + 2, py + 4, pw - 4, 1, rgb565(84, 124, 144));
      }
    }
  }
  if (c < 0.0f) drawPack();

  // 近侧手臂
  if (leftArmNear) drawArm(-11.2f); else drawArm(11.2f);

  // 颈环
  drawBox(-7.2f, 7.2f, -7.2f, -3.8f, -4.5f, 4.5f, suitFront, suitBack, sideR, sideL, lineC);

  // 头盔两侧耳机
  drawBox(-13.4f, -11.0f, -18.2f, -9.8f, -2.6f, 2.6f, blend565(white, gray, 75), gray, gray, blend565(gray, dark, 90), lineC);
  drawBox(11.0f, 13.4f, -18.2f, -9.8f, -2.6f, 2.6f, blend565(white, gray, 75), gray, gray, blend565(gray, dark, 90), lineC);

  // 球形头盔
  const float R = 11.5f * scale;
  const int hx = cx;
  const int hy = cy + (int)lroundf(-14.0f * scale);
  const int ri = (int)ceilf(R);
  const uint16_t suitBase = blend565(white, gray, (uint8_t)(rear * 70.0f));
  const uint16_t suitEdge = blend565(suitBase, gray, 115);
  const float R2 = R * R;
  for (int dy = -ri; dy <= ri; dy++) {
    for (int dx = -ri; dx <= ri; dx++) {
      const float d2 = (float)(dx * dx + dy * dy);
      if (d2 > R2) continue;
      const float dz = sqrtf(R2 - d2);
      const float nx = (float)dx / R, ny = (float)dy / R, nz = dz / R;
      const float ndf = nx * fx + nz * fz;
      uint16_t col = blend565(suitEdge, suitBase, (uint8_t)(nz * 255.0f));
      if (ndf > 0.52f) {
        // 球面面罩：随偏航真实转动、收窄、从侧面滑过
        const float tx = nx * fz - nz * fx;
        if (ndf < 0.58f) {
          col = blend565(gray, dark, 130);
        } else {
          col = blend565(dark, rgb565(10, 16, 22), 90);
          if (ny > -0.62f && ny < -0.20f && tx > -0.42f && tx < 0.02f) col = white;
          else if (ny > 0.20f && ny < 0.42f && tx > 0.15f && tx < 0.38f) col = gray;
        }
      } else if (rear > 0.35f && ndf < -0.32f) {
        // 背面：圆形后舱盖 + 舱盖密封圈 + 两条短散热缝（不再画成十字准星）
        float backDot = -ndf;
        if (backDot > 1.0f) backDot = 1.0f;
        if (backDot < -1.0f) backDot = -1.0f;
        const float backAng = acosf(backDot);
        col = blend565(suitBase, gray, 42);
        if (backAng < 0.95f) {
          if (backAng > 0.78f) {
            col = lineC;                       // 舱盖外圈
          } else {
            col = blend565(suitBase, gray, 58);
            const float tx = nx * fz - nz * fx;
            if (backAng < 0.60f) {
              if (fabsf(fabsf(tx) - 0.22f) < 0.055f && fabsf(ny - 0.04f) < 0.24f) col = lineL;
              if (tx * tx + (ny - 0.04f) * (ny - 0.04f) < 0.030f) col = lineC;
            }
          }
        }
      }
      if (nz < 0.20f) col = blend565(gray, col, 110);
      ui->drawPixel(hx + dx, hy + dy, col);
    }
  }
  ui->drawCircle(hx, hy, (int)(R + 0.5f), lineC);
  (void)bg;
}

// ---------- 表盘公共标题行：中文清晰 1x，不重叠 ----------
static void dialDrawHeader(bool isCountdown, uint32_t now, uint16_t fg, uint16_t dim, uint16_t accent, uint16_t bg, bool flying) {
  drawCn(12, 7, isCountdown ? "倒计时" : "秒表", fg, bg);
  const char* st;
  uint16_t sc = accent;
  if (isCountdown) {
    const bool finished = (cdRemainMs == 0);
    if (finished) {
      st = flying ? "升空中" : "时间到";
      sc = flying ? rgb565(255, 208, 90) : rgb565(255, 112, 96);
    } else if (cdRunning) {
      st = "计时中";
      sc = rgb565(120, 236, 152);
    } else {
      st = "已暂停";
      sc = rgb565(250, 208, 92);
    }
  } else {
    st = swRunning ? "计时中" : "已暂停";
    sc = swRunning ? rgb565(120, 236, 152) : rgb565(250, 208, 92);
  }
  drawCn(148, 7, st, sc, bg, lgfx::textdatum_t::top_right);
  (void)now; (void)dim;
}

// ---------- 宇航员表盘一：宽面罩头盔 + 面罩内 2x 像素时间（高对比、无遮挡） ----------
static void drawAstronautDial1(bool isCountdown, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(6, 8, 10);
  const uint16_t white = rgb565(238, 242, 246);
  const uint16_t pale = rgb565(206, 212, 218);
  const uint16_t gray = rgb565(148, 156, 164);
  const uint16_t mid = rgb565(92, 100, 108);
  const uint16_t dim = rgb565(38, 44, 50);
  const uint16_t visorBg = rgb565(7, 12, 16);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int i = 0; i < 30; i++) {
    const uint32_t h = (uint32_t)(i + 5) * 2654435761u;
    const int x = 8 + (int)((h >> 9) % 144u);
    const int y = 28 + (int)((h >> 19) % 94u);
    ui->drawPixel(x, y, (i % 4 == 0) ? white : gray);
  }
  ui->drawRoundRect(3, 4, 154, 120, 7, rgb565(206, 212, 218));
  ui->drawRoundRect(4, 5, 152, 118, 6, rgb565(74, 82, 90));

  // 顶部标题（背景干净，绝不与任何图形重叠）
  dialDrawHeader(isCountdown, now, white, gray, white, bg, false);
  ui->fillRect(12, 21, 136, 1, blend565(gray, bg, 120));

  // 两侧小星球
  drawPixelDisc(20, 35, 4, pale, gray, mid, 17, false);
  drawPixelDisc(140, 35, 4, pale, gray, mid, 23, false);

  // 肩部宇航服
  ui->fillRoundRect(12, 104, 136, 18, 6, rgb565(166, 174, 182));
  ui->fillRoundRect(14, 103, 132, 5, 3, rgb565(206, 212, 218));
  for (int k = 0; k < 3; k++) {
    ui->drawLine(24 + k * 7, 108, 20 + k * 7, 121, rgb565(112, 120, 128));
    ui->drawLine(136 - k * 7, 108, 140 - k * 7, 121, rgb565(112, 120, 128));
  }
  ui->fillRoundRect(62, 113, 36, 8, 3, rgb565(96, 104, 112));
  ui->drawRoundRect(62, 113, 36, 8, 3, rgb565(64, 72, 80));

  // 耳机
  ui->fillRoundRect(13, 64, 14, 26, 5, rgb565(170, 178, 186));
  ui->drawRoundRect(13, 64, 14, 26, 5, gray);
  ui->fillRect(17, 70, 6, 3, mid); ui->fillRect(17, 80, 6, 3, mid);
  ui->fillRoundRect(133, 64, 14, 26, 5, rgb565(170, 178, 186));
  ui->drawRoundRect(133, 64, 14, 26, 5, gray);
  ui->fillRect(137, 70, 6, 3, mid); ui->fillRect(137, 80, 6, 3, mid);

  // 头盔外壳（宽体头盔，顶部圆润）
  ui->fillRoundRect(23, 37, 114, 70, 25, rgb565(194, 200, 206));
  ui->drawRoundRect(23, 37, 114, 70, 25, gray);
  ui->fillRoundRect(25, 35, 110, 64, 23, white);
  ui->drawRoundRect(25, 35, 110, 64, 23, rgb565(176, 182, 188));
  // 顶部高光
  ui->fillRoundRect(56, 39, 48, 3, 1, rgb565(250, 252, 254));

  // 宽幅暗色面罩（时间完整落在面罩内部）
  ui->fillRoundRect(28, 56, 104, 40, 8, visorBg);
  ui->drawRoundRect(27, 55, 106, 42, 9, gray);
  ui->drawRoundRect(29, 57, 102, 38, 8, rgb565(38, 48, 56));
  ui->fillRoundRect(33, 60, 10, 2, 1, rgb565(120, 154, 170));
  ui->fillRect(35, 64, 5, 1, rgb565(74, 104, 120));
  ui->fillRoundRect(120, 89, 8, 2, 1, rgb565(74, 104, 120));

  // 时间：标准 Font0 2x（96x16），亮白 + 秒为浅青色
  char tstr[16];
  dialFormatTime(isCountdown, tstr, sizeof(tstr));
  const uint16_t secCol = isCountdown ? rgb565(255, 218, 108) : rgb565(120, 228, 248);
  clkDrawHms(80, 68, 2.0f, tstr, white, secCol, visorBg, true);

  // 面罩下方状态小灯（装饰，不压字）
  ui->fillCircle(72, 101, 2, (isCountdown && cdRemainMs == 0) ? rgb565(255, 104, 92) : rgb565(96, 216, 142));
  ui->fillCircle(80, 101, 2, rgb565(250, 208, 92));
  ui->fillCircle(88, 101, 2, rgb565(96, 216, 142));
}

// ---------- 宇航员表盘二：时间 + 着陆场景；倒计时结束后宇航员点火升空 ----------
static void drawAstronautDial2(bool isCountdown, uint32_t now) {
  const uint16_t bg = rgb565(6, 8, 10);
  const uint16_t panel = rgb565(9, 13, 16);
  const uint16_t white = rgb565(234, 238, 242);
  const uint16_t gray = rgb565(158, 166, 172);
  const uint16_t mid = rgb565(96, 104, 110);
  const uint16_t dark = rgb565(40, 46, 50);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 星空（仅画在中下部，顶部文字区保持干净）
  for (int i = 0; i < 30; i++) {
    const uint32_t h = (uint32_t)(i + 3) * 2654435761u;
    const int x = 8 + (int)((h >> 9) % 144u);
    const int y = 56 + (int)((h >> 18) % 52u);
    ui->drawPixel(x, y, (i % 5 == 0) ? white : gray);
  }
  ui->drawRoundRect(3, 3, 154, 122, 5, rgb565(196, 202, 208));
  ui->drawRoundRect(4, 4, 152, 120, 4, rgb565(74, 82, 88));

  // —— 场景（先画，随后用顶部天空底色覆盖，使升空时可自然飞出取景框）——
  const bool finished = isCountdown && (cdRemainMs == 0);
  uint32_t flyElapsed = 0;
  if (finished) flyElapsed = cdFinishedAt ? (uint32_t)(now - cdFinishedAt) : 0;
  float fly = 0.0f;
  if (finished && flyElapsed > 900UL) {
    float u = (float)(flyElapsed - 900UL) / 4500.0f;
    if (u > 1.0f) u = 1.0f;
    fly = u * u * (3.0f - 2.0f * u);
  }
  const float ascale = 0.58f;
  const float astroCy = 92.0f - fly * 82.0f;
  const bool flying = finished && flyElapsed > 900UL;

  // 右侧大星球弧面
  ui->fillCircle(157, 108, 31, rgb565(80, 88, 86));
  ui->fillCircle(153, 104, 26, rgb565(124, 132, 128));
  for (int i = 0; i < 6; i++) {
    const uint32_t h = (uint32_t)(i + 11) * 2654435761u;
    ui->fillCircle(136 + (int)((h >> 8) % 22u), 92 + (int)((h >> 16) % 16u), 1 + (int)((h >> 24) % 2u), rgb565(94, 102, 100));
  }
  // 月面
  ui->fillRect(5, 108, 150, 15, rgb565(148, 158, 154));
  ui->fillRect(5, 107, 150, 2, rgb565(190, 198, 194));
  for (int x = 5; x < 155; x += 9) {
    const int hh = 1 + (int)(((uint32_t)(x + 3) * 2654435761u >> 12) % 3u);
    ui->fillRect(x, 107 - hh, 9, hh, rgb565(148, 158, 154));
  }
  for (int i = 0; i < 12; i++) {
    const uint32_t h = (uint32_t)(i + 7) * 2654435761u;
    const int crx = 10 + (int)((h >> 8) % 138u), cry = 112 + (int)((h >> 17) % 8u);
    const int rw = 2 + (int)((h >> 25) % 4u);
    ui->fillRect(crx - rw, cry, rw * 2, 2, rgb565(96, 104, 102));
    ui->drawPixel(crx, cry - 1, rgb565(196, 204, 200));
  }
  // 左侧着陆器（装饰）
  ui->drawLine(30, 99, 14, 119, gray); ui->drawLine(31, 99, 15, 119, white);
  ui->drawLine(30, 99, 46, 119, gray); ui->drawLine(29, 99, 45, 119, white);
  ui->fillRect(21, 92, 18, 4, rgb565(206, 212, 208));
  ui->fillRoundRect(17, 95, 6, 9, 2, rgb565(176, 184, 180));
  ui->fillRoundRect(37, 95, 6, 9, 2, rgb565(176, 184, 180));
  ui->fillRect(23, 96, 14, 9, rgb565(196, 202, 198));
  ui->fillRect(26, 88, 8, 5, rgb565(214, 220, 216));
  ui->fillRect(29, 79, 2, 9, gray);
  ui->fillRect(25, 78, 10, 2, white);
  ui->fillRect(24, 102, 5, 3, rgb565(212, 164, 62));
  ui->fillRect(23, 107, 7, 2, dark); ui->fillRect(36, 107, 7, 2, dark);
  ui->fillRect(33, 102, 5, 3, dark);

  // 宇航员（3D 旋转；升空阶段快速旋转并向上飞）
  const float yaw = (float)(now % 6200UL) * (6.2831853f / 6200.0f) + fly * 5.0f;
  drawAstronaut3D(80, (int)astroCy, yaw, ascale, white, gray, dark, bg);

  // 点火 / 尾焰（倒计时结束 0.2s 后出现，升空后拖在脚下）
  // 宇航员已飞出取景框后不再单独留下尾焰，避免火焰孤零零挂在标题下方
  if (finished && flyElapsed > 200UL && astroCy > 46.5f) {
    const int grow = (flyElapsed >= 900UL) ? 1 : (int)(flyElapsed / 200UL);
    const int footY = (int)(astroCy + 26.5f * ascale);
    const int flick = (int)((now / 40UL) % 3UL);
    const int flen = 5 + grow * 5 + flick * 2;
    // 只画在画面内
    const int bx = 80;
    ui->fillTriangle(bx - 6, footY - 1, bx, footY + flen + 4, bx + 6, footY - 1, rgb565(244, 132, 40));
    ui->fillTriangle(bx - 4, footY - 1, bx, footY + flen, bx + 4, footY - 1, rgb565(255, 206, 74));
    ui->fillTriangle(bx - 2, footY - 1, bx, footY + flen - 3, bx + 2, footY - 1, rgb565(255, 248, 214));
    if (flyElapsed > 900UL) {
      for (int k = 0; k < 4; k++) {
        const uint32_t h = (uint32_t)(k + 3) * 2654435761u;
        const int dy = (int)((flyElapsed / 12UL + (uint32_t)k * 19u) % 28u);
        const int px = bx - 7 + (int)((h >> 8) % 15u);
        const int py = footY + 8 + dy;
        if (py < 123 && py > 56) ui->fillRect(px, py, 2, 2, (k & 1) ? gray : rgb565(244, 150, 60));
      }
    }
  }

  // —— 顶部干净信息区（连屏幕最上沿一起覆盖，再重描边框；升空时宇航员从 y=57 处飞出画面，不会在顶部露出碎片）——
  ui->fillRect(5, 0, 150, 57, bg);
  ui->drawRoundRect(3, 3, 154, 122, 5, rgb565(196, 202, 208));
  ui->drawRoundRect(4, 4, 152, 120, 4, rgb565(74, 82, 88));
  // 顶部小星点（避开文字）
  ui->drawPixel(8, 25, gray); ui->drawPixel(151, 31, white); ui->drawPixel(10, 46, gray); ui->drawPixel(150, 45, gray);

  char tstr[16];
  dialFormatTime(isCountdown, tstr, sizeof(tstr));
  dialDrawHeader(isCountdown, now, white, gray, white, bg, flying);
  const uint16_t secCol = isCountdown ? rgb565(255, 214, 98) : rgb565(120, 228, 248);
  clkDrawHms(80, 24, 2.0f, tstr, white, secCol, bg, true);
  const char* sub;
  if (finished) sub = flying ? "月面起飞" : "点火升空";
  else sub = isCountdown ? "距离着陆" : "已用时间";
  drawCn(80, 43, sub, flying ? rgb565(255, 214, 98) : gray, bg, lgfx::textdatum_t::top_center);
  (void)panel;
}

// ---------- 宇航员表盘三：MISSION 07（3x 大时间 + 站立宇航员 + 控制台 + 星球） ----------
static void drawAstronautDial3(bool isCountdown, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(7, 9, 11);
  const uint16_t white = rgb565(236, 240, 244);
  const uint16_t gray = rgb565(160, 166, 172);
  const uint16_t mid = rgb565(96, 102, 108);
  const uint16_t dark = rgb565(40, 44, 48);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 6; y < 124; y += 8) for (int x = 4; x < 160; x += 8) ui->drawPixel(x + ((y / 8) & 1) * 4, y, rgb565(20, 24, 28));
  ui->drawRoundRect(3, 3, 154, 122, 5, rgb565(196, 202, 208));
  ui->drawRoundRect(4, 4, 152, 120, 4, rgb565(74, 82, 88));
  for (int i = 0; i < 26; i++) {
    const uint32_t h = (uint32_t)(i + 9) * 2654435761u;
    const int x = 8 + (int)((h >> 9) % 144u);
    const int y = 68 + (int)((h >> 19) % 38u);
    ui->drawPixel(x, y, (i % 6 == 0) ? white : mid);
  }
  // 顶部标题 / 状态
  drawCn(10, 7, "MISSION 07", white, bg);
  const bool finished = isCountdown && (cdRemainMs == 0);
  const char* st;
  uint16_t stc = white;
  if (isCountdown) {
    if (finished) { st = "时间到"; stc = rgb565(255, 112, 96); }
    else if (cdRunning) { st = "计时中"; stc = rgb565(120, 236, 152); }
    else { st = "已暂停"; stc = rgb565(250, 208, 92); }
  } else {
    st = swRunning ? "计时中" : "已暂停";
    stc = swRunning ? rgb565(120, 236, 152) : rgb565(250, 208, 92);
  }
  drawCn(150, 7, st, stc, bg, lgfx::textdatum_t::top_right);
  ui->fillRect(10, 20, 140, 1, rgb565(64, 72, 80));

  // 3x 大时间（144x24）
  char tstr[16];
  dialFormatTime(isCountdown, tstr, sizeof(tstr));
  const uint16_t secCol = isCountdown ? rgb565(255, 214, 98) : rgb565(120, 228, 248);
  clkDrawHms(80, 24, 3.0f, tstr, white, secCol, bg, true);
  drawCn(80, 51, isCountdown ? "倒计时" : "秒表", gray, bg, lgfx::textdatum_t::top_center);

  // 左侧带环行星
  drawPixelDisc(30, 88, 10, rgb565(126, 134, 128), rgb565(72, 80, 76), rgb565(58, 66, 62), 21, true);
  // 控制台
  ui->fillRect(61, 95, 12, 10, mid);
  ui->fillRect(57, 104, 20, 2, rgb565(204, 210, 206));
  ui->fillRect(56, 88, 22, 8, rgb565(196, 202, 198));
  ui->drawLine(56, 88, 53, 92, white);
  ui->fillRect(59, 90, 3, 3, dark); ui->fillRect(64, 90, 3, 3, dark); ui->fillRect(69, 90, 3, 3, dark);
  ui->fillRect(62, 99, 10, 2, dark);
  // 站立宇航员（正面 3D 模型，小尺寸更统一）
  drawAstronaut3D(104, 89, 0.0f, 0.56f, white, gray, dark, bg);
  // 右侧小卫星（装饰）
  ui->fillCircle(139, 81, 2, white);
  ui->fillRect(133, 80, 4, 2, gray); ui->fillRect(141, 79, 4, 2, gray);
  ui->drawLine(139, 78, 142, 74, gray);
  ui->fillRect(138, 80, 2, 2, rgb565(214, 180, 70));

  // 底部信息：目标/已用时间 + 任务状态（同一基线的 12px 中文/像素字，不重叠）
  ui->fillRect(10, 108, 140, 1, rgb565(64, 72, 80));
  char hdr[24];
  snprintf(hdr, sizeof(hdr), "T%c%s", isCountdown ? '-' : '+', tstr);
  drawCn(10, 112, hdr, white, bg);
  const char* foot = isCountdown ? (finished ? "发射成功" : "准备发射") : (swRunning ? "太空计时" : "任务完成");
  drawCn(150, 112, foot, (isCountdown && finished) ? rgb565(255, 214, 98) : gray, bg, lgfx::textdatum_t::top_right);
}

// 统一入口：style 1/2/3 对应 宇航员一/二/三
static void drawAstronautDial(uint8_t style, bool isCountdown, uint32_t now) {
  if (style == 1) drawAstronautDial1(isCountdown, now);
  else if (style == 2) drawAstronautDial2(isCountdown, now);
  else drawAstronautDial3(isCountdown, now);
}

// ================= v5.10.3 新增：12 套时钟表盘（7..18，旧表盘 0..6 不变） =================
// 统一清晰原则：时间用 Font0 3x（144x24 像素字），日期用 Font0 1x/2x，中文星期/农历/节气用 efontCN 12px
// 一律 1x 不缩放；星期一律中文（星期三 / 周三），不再出现英文缩写。

// 样式 7：便利贴（奶油便签 + 图钉/胶带/小花 + 3x 时间 + 日期/中文星期 + 农历/节气）
static void drawClockNew7(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(58, 36, 24);
  const uint16_t paper = rgb565(244, 230, 196);
  const uint16_t paperHi = rgb565(250, 242, 222);
  const uint16_t dark = rgb565(58, 32, 18);
  const uint16_t tan = rgb565(206, 184, 146);
  const uint16_t tape = rgb565(216, 200, 166);
  const uint16_t red = rgb565(208, 36, 24);
  const uint16_t yellow = rgb565(244, 196, 70);
  const uint16_t green = rgb565(72, 140, 60);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRoundRect(5, 4, 150, 119, 5, paper);
  ui->drawRoundRect(5, 4, 150, 119, 5, rgb565(214, 194, 156));
  // 顶部胶带（避开正文）
  ui->fillRoundRect(132, 1, 24, 9, 2, tape);
  for (int i = 0; i < 3; i++) ui->drawLine(135 + i * 6, 2, 134 + i * 6, 9, rgb565(190, 172, 136));
  // 图钉
  ui->fillRect(79, 0, 2, 4, dark);
  ui->fillCircle(80, 7, 4, dark);
  ui->fillCircle(80, 7, 2, paper);
  // 小花（左上角，避开时间）
  for (int k = 0; k < 5; k++) {
    const float a = (float)k * 1.2566f;
    ui->fillCircle(16 + (int)(cosf(a) * 4.0f), 16 + (int)(sinf(a) * 4.0f), 2, rgb565(250, 196, 206));
  }
  ui->fillCircle(16, 16, 2, yellow);
  ui->fillCircle(16, 16, 1, rgb565(238, 140, 36));
  ui->drawLine(14, 20, 12, 26, green);
  ui->fillTriangle(13, 23, 8, 24, 12, 26, green);
  ui->fillTriangle(13, 24, 17, 23, 13, 26, green);
  // 星星点缀（避开时间/文字）
  auto star = [&](int x, int y, uint16_t c) { ui->fillRect(x - 2, y, 5, 1, c); ui->fillRect(x, y - 2, 1, 5, c); };
  star(141, 15, yellow);

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 3x 大时间
  clkDrawHms(80, 24, 3.0f, hms, dark, red, paper, true);
  // 日期卡 + 中文星期卡
  const int by = 57, bh = 22;
  ui->fillRoundRect(10, by, 68, bh, 2, paperHi);
  ui->drawRoundRect(10, by, 68, bh, 2, tan);
  ui->fillRoundRect(82, by, 68, bh, 2, paperHi);
  ui->drawRoundRect(82, by, 68, bh, 2, tan);
  drawPxF(44, by + 7, dateDot, dark, paperHi, 1.0f, lgfx::textdatum_t::top_center);
  drawCn(116, by + 5, CLK_WEEK_CN[lt.tm_wday], dark, paperHi, lgfx::textdatum_t::top_center);
  // 底部农历 / 节气
  ui->fillRoundRect(8, 89, 144, 25, 3, paperHi);
  ui->drawRoundRect(8, 89, 144, 25, 3, tan);
  drawCn(14, 95, lunarC, dark, paperHi);
  drawCn(147, 95, solarTermCnFromEn(term), red, paperHi, lgfx::textdatum_t::top_right);
}

// 样式 8：冷色调（冰蓝几何边框 + 3x 时间 + 日期/中文星期 + 农历/节气胶囊）
static void drawClockNew8(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(5, 12, 22);
  const uint16_t ice = rgb565(206, 238, 250);
  const uint16_t iceHi = rgb565(236, 250, 254);
  const uint16_t iceDim = rgb565(80, 138, 178);
  const uint16_t frame = rgb565(28, 86, 130);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->drawRoundRect(3, 3, 154, 122, 9, iceDim);
  ui->drawRoundRect(5, 5, 150, 118, 8, frame);
  ui->drawRoundRect(8, 8, 144, 112, 6, rgb565(10, 30, 50));
  // 边框刻度（位于内容区外侧）
  for (int x = 16; x <= 144; x += 8) {
    const int len = (x % 16 == 0) ? 3 : 2;
    ui->fillRect(x, 4, 1, len, (x % 16 == 0) ? ice : iceDim);
    ui->fillRect(x, 121, 1, len, (x % 16 == 0) ? ice : iceDim);
  }
  for (int y = 20; y <= 108; y += 8) {
    ui->fillRect(4, y, 2, 1, iceDim);
    ui->fillRect(154, y, 2, 1, iceDim);
  }
  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 3x 时间
  clkDrawHms(80, 27, 3.0f, hms, iceHi, ice, bg, true);
  // 日期（左）+ 中文星期（右）
  drawPxF(12, 64, dateDot, ice, bg, 1.0f);
  drawCn(148, 59, CLK_WEEK_CN[lt.tm_wday], ice, bg, lgfx::textdatum_t::top_right);
  ui->fillRect(18, 79, 124, 1, iceDim);
  // 农历 + 节气胶囊
  drawCn(12, 92, lunarC, ice, bg);
  ui->fillRoundRect(112, 87, 36, 18, 3, ice);
  drawCn(130, 90, solarTermCnFromEn(term), bg, ice, lgfx::textdatum_t::top_center);
}

// 样式 9：喜庆节日（卷轴 + 灯笼 + 3x 时间 + 日期大卡 + 农历/节气 + 梅花枝）
static void drawClockNew9(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(58, 28, 16);
  const uint16_t paper = rgb565(246, 236, 212);
  const uint16_t paper2 = rgb565(238, 224, 194);
  const uint16_t dark = rgb565(60, 30, 16);
  const uint16_t tan = rgb565(206, 180, 138);
  const uint16_t rod = rgb565(214, 186, 136);
  const uint16_t rodHi = rgb565(238, 216, 174);
  const uint16_t orange = rgb565(236, 92, 28);
  const uint16_t red = rgb565(206, 40, 20);
  const uint16_t gold = rgb565(244, 178, 52);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRoundRect(6, 5, 148, 118, 2, paper);
  ui->drawRoundRect(6, 5, 148, 118, 2, tan);
  // 左右卷轴杆
  for (int side = 0; side < 2; side++) {
    const int x = side ? 154 : 0;
    ui->fillRoundRect(x, 3, 6, 122, 3, rod);
    ui->fillRect(x + 1, 5, 2, 118, rodHi);
    ui->fillRoundRect(x - 1, 1, 8, 5, 2, rgb565(120, 70, 36));
    ui->fillRoundRect(x - 1, 122, 8, 5, 2, rgb565(120, 70, 36));
  }
  // 顶部横幅卷轴（中文“星期三”）
  ui->fillRoundRect(40, 6, 80, 19, 3, paper2);
  ui->drawRoundRect(40, 6, 80, 19, 3, dark);
  ui->fillRoundRect(35, 7, 8, 17, 3, rod);
  ui->fillRoundRect(117, 7, 8, 17, 3, rod);
  ui->drawRoundRect(35, 7, 8, 17, 3, dark);
  ui->drawRoundRect(117, 7, 8, 17, 3, dark);
  drawCn(80, 9, CLK_WEEK_FULL_CN[lt.tm_wday], dark, paper2, lgfx::textdatum_t::top_center);
  // 左侧灯笼（位于横幅左侧，避开时间）
  ui->fillRect(18, 7, 2, 3, gold);
  ui->fillCircle(19, 16, 7, orange);
  ui->fillCircle(19, 16, 5, rgb565(250, 164, 60));
  ui->fillCircle(19, 16, 3, gold);
  ui->drawLine(16, 11, 16, 21, red); ui->drawLine(19, 9, 19, 23, red); ui->drawLine(22, 11, 22, 21, red);
  ui->fillRect(16, 23, 6, 2, gold);
  ui->drawLine(19, 25, 19, 28, red);
  // 祥云淡纹（右侧，避开文字与时间）
  for (int k = 0; k < 2; k++) {
    const int cx = 128 + k * 10, cy = 32 + k * 4;
    ui->drawCircle(cx, cy, 4, tan); ui->drawCircle(cx + 5, cy + 1, 3, tan);
  }
  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 3x 时间
  clkDrawHms(80, 31, 3.0f, hms, dark, red, paper, true);
  // 日期大卡
  ui->fillRoundRect(14, 61, 132, 41, 4, paper2);
  ui->drawRoundRect(14, 61, 132, 41, 4, tan);
  drawPxF(80, 65, dateDot, dark, paper2, 2.0f, lgfx::textdatum_t::top_center);
  ui->fillRect(20, 84, 120, 1, tan);
  drawCn(18, 88, lunarC, dark, paper2);
  drawCn(142, 88, solarTermCnFromEn(term), red, paper2, lgfx::textdatum_t::top_right);
  // 右下梅花枝（仅在卡片下方的空白区域）
  const uint16_t branch = rgb565(74, 40, 24);
  ui->drawLine(156, 121, 146, 113, branch); ui->drawLine(146, 113, 138, 106, branch);
  ui->drawLine(146, 113, 150, 105, branch); ui->drawLine(138, 106, 136, 103, branch);
  ui->drawLine(150, 105, 154, 103, branch);
  const int buds[][2] = {{138, 106}, {142, 110}, {146, 104}, {150, 108}, {153, 112}, {136, 103}, {154, 103}};
  for (int i = 0; i < 7; i++) {
    ui->fillCircle(buds[i][0], buds[i][1], 2, (i % 3 == 0) ? red : rgb565(228, 60, 44));
    ui->drawPixel(buds[i][0], buds[i][1], gold);
  }
  ui->drawLine(16, 113, 40, 114, tan); ui->drawLine(44, 115, 66, 113, tan);
}

// 样式 10：复古电子表（灰壳 LCD + 2x 清晰像素时间 + 中文星期/日期/节气 + 农历 + 分钟进度）
static void drawClockNew10(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t ink = rgb565(16, 28, 22);
  const uint16_t lcd = rgb565(190, 210, 172);
  const uint16_t lcdHi = rgb565(206, 224, 188);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, rgb565(36, 40, 38));
  ui->fillRoundRect(3, 3, 154, 122, 9, rgb565(62, 66, 64));
  ui->drawRoundRect(3, 3, 154, 122, 9, rgb565(100, 104, 102));
  ui->fillRoundRect(7, 7, 146, 114, 7, rgb565(30, 34, 32));
  ui->drawRoundRect(7, 7, 146, 114, 7, rgb565(18, 20, 20));
  ui->fillRoundRect(11, 11, 138, 106, 5, rgb565(48, 52, 50));
  for (int k = 0; k < 3; k++) {
    ui->fillRect(0, 40 + k * 15, 4, 7, rgb565(20, 22, 22));
    ui->fillRect(156, 40 + k * 15, 4, 7, rgb565(20, 22, 22));
  }
  // LCD 屏
  ui->fillRoundRect(15, 22, 130, 88, 5, lcd);
  ui->drawRoundRect(14, 21, 132, 90, 5, rgb565(120, 140, 112));
  ui->drawRoundRect(17, 24, 126, 84, 4, lcdHi);

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 顶行：中文星期（左） / 日期（中，像素字） / 节气（右），三块互不重叠
  drawCn(21, 28, CLK_WEEK_CN[lt.tm_wday], ink, lcd);
  drawPxF(80, 33, dateDot, ink, lcd, 1.0f, lgfx::textdatum_t::top_center);
  drawCn(139, 28, solarTermCnFromEn(term), ink, lcd, lgfx::textdatum_t::top_right);
  ui->fillRect(21, 44, 118, 1, ink);
  // 2x 时间（96x16，居中，清楚锐利）
  clkDrawHms(80, 51, 2.0f, hms, ink, ink, lcd, true);
  ui->fillRect(21, 72, 118, 1, ink);
  // 农历
  drawCn(80, 78, lunarC, ink, lcd, lgfx::textdatum_t::top_center);
  // 分钟进度点阵（真实秒进度）
  const int cells = 28, cw = 2, gap = 2;
  const int bx = 80 - (cells * (cw + gap) - gap) / 2;
  for (int i = 0; i < cells; i++) {
    const bool on = (lt.tm_sec * cells) / 60 > i;
    ui->fillRect(bx + i * (cw + gap), 98, cw, 3, on ? ink : blend565(lcd, ink, 45));
  }
  ui->drawLine(22, 28, 30, 28, lcdHi);
}

// 样式 11：太空人一（黑色星空 + 3x 时间 + 中文星期/农历/节气 + 真正 3D 旋转宇航员）
static void drawClockNew11(const struct tm& lt, uint32_t now) {
  const uint16_t bg = rgb565(6, 8, 10);
  const uint16_t white = rgb565(234, 238, 242);
  const uint16_t gray = rgb565(142, 150, 156);
  const uint16_t moonC = rgb565(198, 204, 210);
  const uint16_t moonS = rgb565(110, 118, 126);
  const uint16_t moonK = rgb565(78, 86, 94);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->drawRoundRect(3, 3, 154, 122, 6, rgb565(190, 196, 202));
  ui->drawRoundRect(4, 4, 152, 120, 5, rgb565(66, 72, 78));
  for (int i = 0; i < 30; i++) {
    const uint32_t h = (uint32_t)(i + 3) * 2654435761u;
    const int x = 8 + (int)((h >> 9) % 144u), y = 8 + (int)((h >> 19) % 112u);
    ui->drawPixel(x, y, (i % 5 == 0) ? white : gray);
  }
  // 小星球（装饰，位于角落）
  drawPixelDisc(13, 12, 4, moonC, moonS, moonK, 11, false);
  drawPixelDisc(147, 12, 3, moonC, moonS, moonK, 15, false);

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));

  // 3x 时间（y 14..38）
  clkDrawHms(80, 14, 3.0f, hms, white, white, bg, true);
  // 日期 + 中文星期
  drawPxF(10, 45, dateDot, white, bg, 1.0f);
  drawCn(150, 42, CLK_WEEK_CN[lt.tm_wday], white, bg, lgfx::textdatum_t::top_right);
  // 农历 + 节气
  drawCn(34, 56, lunarC, white, bg);
  drawCn(150, 56, solarTermCnFromEn(term), gray, bg, lgfx::textdatum_t::top_right);

  // 左右星体装饰
  drawPixelDisc(22, 94, 7, moonC, moonS, moonK, 19, true);
  // 右侧小飞行器
  ui->fillCircle(139, 86, 2, white);
  ui->fillRect(132, 85, 5, 2, gray); ui->fillRect(141, 85, 5, 2, gray);
  ui->drawLine(139, 84, 143, 79, gray);
  ui->fillRect(138, 84, 2, 2, rgb565(214, 180, 70));

  // 底部月面山丘（保留原设计稿的月面元素，位于宇航员身后）
  ui->fillCircle(-6, 134, 26, moonS);
  ui->fillCircle(166, 134, 26, moonS);
  ui->fillCircle(-2, 130, 22, moonC);
  ui->fillCircle(164, 130, 22, moonC);
  for (int k = 0; k < 5; k++) {
    const uint32_t h = (uint32_t)(k + 5) * 2654435761u;
    ui->fillCircle((int)((h >> 8) % 24u) - 2, 108 + (int)((h >> 16) % 14u), 1 + (int)((h >> 24) % 2u), moonS);
    ui->fillCircle(138 + (int)((h >> 8) % 22u), 108 + (int)((h >> 16) % 14u), 1 + (int)((h >> 24) % 2u), moonS);
  }

  // 3D 旋转宇航员（绕自身竖直轴，正面/侧面/背面背包完整过渡）
  const float yaw = (float)(now % 7200UL) * (6.2831853f / 7200.0f);
  drawAstronaut3D(80, 96, yaw, 0.92f, white, gray, moonK, bg);
}

// 样式 12：太空人二（白底黑卡：日期/中文星期 + 3x 时间 + 紧凑 3D 旋转宇航员 + 农历/节气；无步数/距离/卡路里）
static void drawClockNew12(const struct tm& lt, uint32_t now) {
  const uint16_t page = rgb565(240, 240, 234);
  const uint16_t bg = rgb565(8, 8, 8);
  const uint16_t white = rgb565(238, 240, 242);
  const uint16_t gray = rgb565(136, 140, 144);
  const uint16_t dim = rgb565(64, 68, 72);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, page);
  ui->fillRoundRect(4, 3, 152, 122, 8, bg);
  ui->drawRoundRect(3, 2, 154, 124, 9, rgb565(140, 140, 138));
  ui->drawRoundRect(4, 3, 152, 122, 8, rgb565(58, 60, 62));

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));

  // 顶行：日期（左）+ 中文星期（右）
  drawPxF(12, 11, dateDot, white, bg, 1.0f);
  drawCn(148, 8, CLK_WEEK_CN[lt.tm_wday], white, bg, lgfx::textdatum_t::top_right);
  ui->fillRect(12, 25, 136, 1, gray);
  // 3x 时间（x 8..152，卡片内宽 144）
  clkDrawHms(80, 29, 3.0f, hms, white, white, bg, true);
  ui->fillRect(12, 58, 136, 1, rgb565(48, 50, 52));

  // 中部：3D 旋转宇航员（紧凑占位 y 62..108）+ 小星
  const float yaw = (float)(now % 6800UL) * (6.2831853f / 6800.0f);
  drawAstronaut3D(80, 87, yaw, 0.80f, white, gray, dim, bg);
  ui->fillRect(36, 72, 2, 2, white); ui->fillRect(122, 76, 2, 2, gray);
  ui->fillRect(30, 92, 2, 1, gray); ui->fillRect(127, 94, 2, 2, white);
  ui->drawPixel(42, 100, dim); ui->drawPixel(118, 68, dim);

  // 底部：农历 + 节气标签（一行排满，无空白断层）
  drawCn(12, 110, lunarC, white, bg);
  ui->fillRect(100, 111, 1, 11, dim);
  ui->fillRoundRect(104, 109, 44, 14, 3, white);
  drawCn(126, 110, solarTermCnFromEn(term), bg, white, lgfx::textdatum_t::top_center);
}

// 样式 13：巨型月亮（按真实本地时间切换太阳 / 月亮 + 3x 日期/中文星期/节气/农历）
static void drawClockNew13(const struct tm& lt, uint32_t now) {
  (void)now;
  const bool isDay = (lt.tm_hour >= 6 && lt.tm_hour < 18);
  const uint16_t bg = isDay ? rgb565(16, 54, 96) : rgb565(6, 12, 24);
  const uint16_t bg2 = isDay ? rgb565(28, 82, 134) : rgb565(10, 20, 38);
  const uint16_t cardBg = isDay ? rgb565(12, 42, 76) : rgb565(10, 22, 38);
  const uint16_t white = rgb565(234, 240, 246);
  const uint16_t cyan = isDay ? rgb565(255, 232, 150) : rgb565(96, 220, 242);
  const uint16_t cardLine = isDay ? rgb565(44, 102, 148) : rgb565(28, 56, 88);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 柔和色带背景
  for (int y = 0; y < 128; y += 16) {
    if ((y / 16) & 1) ui->fillRect(0, y, 160, 16, blend565(bg, bg2, 70));
  }
  ui->drawRoundRect(2, 2, 156, 124, 8, cardLine);
  // 星点（仅时间下方；顶部时间区保持干净）
  const int starCount = isDay ? 8 : 34;
  for (int i = 0; i < starCount; i++) {
    const uint32_t h = (uint32_t)(i + 3) * 2654435761u;
    const int x = 8 + (int)((h >> 9) % 144u), y = 25 + (int)((h >> 19) % 96u);
    ui->drawPixel(x, y, (i % 6 == 0) ? white : (isDay ? rgb565(140, 186, 220) : rgb565(102, 130, 164)));
  }
  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));

  // 顶部时间：2x 清晰像素字
  clkDrawHms(80, 5, 2.0f, hms, white, cyan, bg, true);

  // 左下太阳 / 月亮圆盘
  const int cx = 44, cy = 67, r = 29;
  if (!isDay) {
    ui->fillCircle(cx, cy, r + 3, rgb565(20, 34, 56));
    drawPixelDisc(cx, cy, r, rgb565(206, 212, 220), rgb565(128, 138, 152), rgb565(94, 104, 118), 7, false);
    // 大块月海 + 环形山
    ui->fillCircle(cx - 8, cy - 8, 6, rgb565(112, 122, 136));
    ui->fillCircle(cx + 8, cy - 4, 7, rgb565(116, 126, 140));
    ui->fillCircle(cx + 2, cy + 10, 7, rgb565(118, 128, 142));
    ui->fillCircle(cx - 11, cy + 7, 5, rgb565(120, 130, 144));
    ui->fillCircle(cx - 4, cy - 16, 4, rgb565(170, 178, 188));
    ui->fillCircle(cx + 15, cy + 11, 3, rgb565(94, 104, 118));
    for (int i = 0; i < 18; i++) {
      const uint32_t h = (uint32_t)(i + 9) * 2654435761u;
      const int px = cx - 23 + (int)((h >> 8) % 46u), py = cy - 23 + (int)((h >> 16) % 46u);
      if ((px - cx) * (px - cx) + (py - cy) * (py - cy) < (r - 3) * (r - 3)) ui->drawPixel(px, py, (i & 1) ? white : rgb565(168, 176, 186));
    }
    ui->drawCircle(cx, cy, r + 1, rgb565(74, 98, 128));
  } else {
    ui->fillCircle(cx, cy, r + 8, rgb565(36, 82, 112));
    for (int k = 0; k < 12; k++) {
      const float a = (float)k * 0.5235988f + 0.13f;
      const float ca = cosf(a), sa = sinf(a);
      const int r0 = r - 2, r1 = r + ((k & 1) ? 7 : 10);
      ui->fillTriangle(cx + (int)(ca * (float)r0) - 3, cy + (int)(sa * (float)r0),
                       cx + (int)(ca * (float)r0) + 3, cy + (int)(sa * (float)r0),
                       cx + (int)(ca * (float)r1), cy + (int)(sa * (float)r1),
                       (k & 1) ? rgb565(250, 190, 60) : rgb565(252, 222, 96));
    }
    ui->fillCircle(cx, cy, r, rgb565(248, 164, 42));
    ui->fillCircle(cx, cy, r - 4, rgb565(252, 196, 58));
    ui->fillCircle(cx, cy, r - 11, rgb565(255, 224, 96));
    ui->fillCircle(cx - 5, cy - 5, r - 17, rgb565(255, 240, 160));
    ui->drawCircle(cx, cy, r + 1, rgb565(255, 206, 90));
  }

  // 右侧信息卡：日期 / 中文星期 / 节气
  const int px0 = 84, py0 = 34, pw = 70, ph = 60;
  ui->fillRoundRect(px0, py0, pw, ph, 4, cardBg);
  ui->drawRoundRect(px0, py0, pw, ph, 4, cardLine);
  drawPxF(px0 + pw / 2, py0 + 6, dateDot, white, cardBg, 1.0f, lgfx::textdatum_t::top_center);
  ui->fillRect(px0 + 6, py0 + 18, pw - 12, 1, cardLine);
  drawCn(px0 + pw / 2, py0 + 22, CLK_WEEK_CN[lt.tm_wday], white, cardBg, lgfx::textdatum_t::top_center);
  ui->fillRect(px0 + 6, py0 + 36, pw - 12, 1, cardLine);
  drawCn(px0 + pw / 2, py0 + 40, solarTermCnFromEn(term), isDay ? rgb565(255, 224, 130) : rgb565(178, 202, 226), cardBg, lgfx::textdatum_t::top_center);

  // 底部农历
  drawCn(80, 109, lunarC, white, bg, lgfx::textdatum_t::top_center);
}

// 样式 14：绿色竹林（竹节边框 + 3x 深绿时间 + 日期/中文星期双框 + 农历/节气 + 竹叶点缀）
static void drawClockNew14(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(10, 42, 18);
  const uint16_t paper = rgb565(238, 240, 226);
  const uint16_t paper2 = rgb565(246, 246, 234);
  const uint16_t ink = rgb565(18, 62, 30);
  const uint16_t inkSec = rgb565(28, 120, 50);
  const uint16_t olive = rgb565(128, 148, 98);
  const uint16_t bam = rgb565(96, 158, 62);
  const uint16_t bamHi = rgb565(160, 206, 108);
  const uint16_t bamDark = rgb565(46, 102, 36);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRoundRect(5, 5, 150, 118, 2, paper);
  // 淡网格纸
  for (int y = 12; y < 120; y += 8) ui->fillRect(12, y, 130, 1, rgb565(226, 232, 216));
  for (int x = 16; x < 148; x += 8) ui->fillRect(x, 8, 1, 112, rgb565(228, 234, 218));
  // 顶部 / 底部横竹
  ui->fillRoundRect(1, 1, 158, 5, 2, bam);
  ui->fillRect(3, 1, 154, 1, bamHi);
  ui->fillRoundRect(1, 122, 158, 5, 2, bam);
  ui->fillRect(3, 122, 154, 1, bamHi);
  for (int x = 26; x < 150; x += 30) {
    ui->fillRect(x, 1, 2, 5, bamDark);
    ui->fillRect(x, 122, 2, 5, bamDark);
  }
  // 左右竖竹
  for (int side = 0; side < 2; side++) {
    const int x = side ? 155 : 0;
    ui->fillRoundRect(x, 4, 5, 121, 2, bam);
    ui->fillRect(x + 1, 6, 1, 117, bamHi);
    ui->fillRect(x + 4, 6, 1, 117, bamDark);
    for (int y = 20; y < 122; y += 24) {
      ui->fillRect(x, y, 5, 2, bamDark);
      ui->fillRect(x + 1, y - 1, 3, 1, bamHi);
    }
  }
  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 顶部竹叶装饰（贴近边框，不压文字）
  auto leaf = [&](int x0, int y0, int x1, int y1, uint16_t col) {
    ui->drawLine(x0, y0, x1, y1, col);
    const int mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    const int dx = (y0 - y1) / 4, dy = (x1 - x0) / 4;
    ui->fillTriangle(x0, y0, x1, y1, mx + dx, my + dy, col);
    ui->fillTriangle(x0, y0, x1, y1, mx - dx, my - dy, col);
  };
  leaf(9, 10, 21, 8, bamDark); leaf(9, 12, 19, 16, bam);
  leaf(150, 10, 139, 8, bamDark); leaf(150, 12, 140, 16, bam);
  // 3x 时间（y 22..46）
  clkDrawHms(80, 22, 3.0f, hms, ink, inkSec, paper, true);
  // 日期 / 中文星期双框
  ui->fillRoundRect(11, 55, 68, 22, 2, paper2);
  ui->drawRoundRect(11, 55, 68, 22, 2, olive);
  ui->fillRoundRect(81, 55, 68, 22, 2, paper2);
  ui->drawRoundRect(81, 55, 68, 22, 2, olive);
  drawPxF(45, 62, dateDot, ink, paper2, 1.0f, lgfx::textdatum_t::top_center);
  drawCn(115, 60, CLK_WEEK_CN[lt.tm_wday], ink, paper2, lgfx::textdatum_t::top_center);
  // 农历 + 节气胶囊
  drawCn(13, 91, lunarC, ink, paper);
  ui->fillRoundRect(110, 86, 38, 18, 3, paper2);
  ui->drawRoundRect(110, 86, 38, 18, 3, olive);
  drawCn(129, 89, solarTermCnFromEn(term), ink, paper2, lgfx::textdatum_t::top_center);
  // 底部两片装饰竹叶
  leaf(12, 114, 24, 112, bamDark); leaf(12, 116, 22, 120, bam);
  leaf(148, 114, 137, 112, bamDark); leaf(148, 116, 138, 120, bam);
}

// 样式 15：绿色调（紫黑扫描线 + 3x 荧光绿时间 + 真实农历/节气/星期 + 秒进度刻度条）
static void drawClockNew15(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(10, 6, 18);
  const uint16_t panel = rgb565(16, 10, 28);
  const uint16_t lime = rgb565(132, 244, 60);
  const uint16_t limeYellow = rgb565(244, 240, 86);
  const uint16_t limeDim = rgb565(42, 112, 34);
  const uint16_t pink = rgb565(238, 62, 166);
  const uint16_t purp = rgb565(74, 30, 106);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 2; y < 128; y += 4) ui->fillRect(0, y, 160, 1, rgb565(16, 8, 28));
  // 顶部日期（左）+ 中文星期（右）
  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  drawPxF(10, 9, dateDot, lime, bg, 1.0f);
  drawCn(150, 5, CLK_WEEK_CN[lt.tm_wday], lime, bg, lgfx::textdatum_t::top_right);
  // 3x 时间（y 25..49）
  clkDrawHms(80, 25, 3.0f, hms, lime, limeYellow, bg, true);
  // 信息框：农历 + 节气（中文 1x）
  ui->fillRoundRect(8, 59, 144, 26, 3, panel);
  ui->drawRoundRect(8, 59, 144, 26, 3, limeDim);
  ui->drawRoundRect(9, 60, 142, 24, 2, purp);
  drawCn(14, 66, lunarC, lime, panel);
  drawCn(146, 66, solarTermCnFromEn(term), pink, panel, lgfx::textdatum_t::top_right);
  // 底部：真实秒进度刻度（60 格）+ 静态故障条装饰
  const int tx0 = 20, ty = 96;
  for (int i = 0; i < 60; i++) {
    const int x = tx0 + i * 2;
    uint16_t c = purp;
    if (i < lt.tm_sec) c = (i < 30) ? lime : limeYellow;
    else if (i == lt.tm_sec) c = pink;
    ui->fillRect(x, ty - ((i % 5 == 0) ? 3 : 0), 1, 4 + ((i % 5 == 0) ? 3 : 0), c);
  }
  // 装饰故障条（只在空白处）
  ui->fillRect(14, 110, 38, 1, pink);
  ui->fillRect(56, 110, 22, 1, purp);
  ui->fillRect(104, 112, 36, 1, limeDim);
  ui->fillRect(80, 116, 28, 1, purp);
  ui->fillRect(30, 118, 44, 1, pink);
  for (int k = 0; k < 5; k++) {
    const int x = 125 + k * 5;
    ui->fillRect(x, 108 + (k & 1) * 3, 2, 2, (k & 1) ? pink : limeDim);
  }
}

// 样式 16：赛博朋克（青/品红霓虹外框 + 3x 时间 + 四格日期/中文星期 + 农历/节气）
static void drawClockNew16(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(10, 6, 18);
  const uint16_t cyan = rgb565(80, 230, 238);
  const uint16_t magenta = rgb565(240, 60, 170);
  const uint16_t dimP = rgb565(64, 34, 92);
  const uint16_t panel = rgb565(18, 12, 34);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  for (int y = 4; y < 128; y += 6) for (int x = ((y / 6) & 1) * 3; x < 160; x += 6) ui->drawPixel(x, y, rgb565(20, 12, 34));
  // 八边形霓虹边框（位于内容外侧）
  auto poly = [&](int off, uint16_t c) {
    const int x0 = 12 + off, y0 = 5 + off, x1 = 148 - off, yTop2 = 11 + off, xr = 155 - off;
    const int yb = 122 - off, y2 = 123 - off, xl = 4 + off, yl = 117 - off, yl2 = 11 + off;
    ui->drawLine(x0, y0, x1, y0, c); ui->drawLine(x1, y0, xr, yTop2, c);
    ui->drawLine(xr, yTop2, xr, yb, c); ui->drawLine(xr, yb, x1, y2, c);
    ui->drawLine(x1, y2, x0, y2, c); ui->drawLine(x0, y2, xl, yl, c);
    ui->drawLine(xl, yl, xl, yl2, c); ui->drawLine(xl, yl2, x0, y0, c);
  };
  poly(1, dimP); poly(0, cyan);
  ui->drawLine(5, 18, 5, 110, magenta);
  ui->drawLine(5, 118, 12, 123, magenta);
  ui->drawLine(20, 123, 138, 123, magenta);
  ui->drawLine(147, 122, 153, 116, magenta);

  char hms[12], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 3x 时间（y 19..43）
  clkDrawHms(80, 19, 3.0f, hms, cyan, magenta, bg, true);

  // 日期四格：年 / 月 / 日 / 中文星期（y 51..75）
  auto dateBox = [&](int x, int y, int w, int h, uint16_t bc) {
    ui->fillRoundRect(x, y, w, h, 4, panel);
    ui->drawRoundRect(x, y, w, h, 4, bc);
    ui->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 3, blend565(bc, panel, 150));
  };
  const int y = 51, h = 24;
  dateBox(8, y, 52, h, cyan);
  dateBox(63, y, 26, h, magenta);
  dateBox(92, y, 26, h, cyan);
  dateBox(121, y, 31, h, magenta);
  char ys[8], ms[4], ds[4];
  snprintf(ys, sizeof(ys), "%04d", lt.tm_year + 1900);
  snprintf(ms, sizeof(ms), "%02d", lt.tm_mon + 1);
  snprintf(ds, sizeof(ds), "%02d", lt.tm_mday);
  drawPxF(34, y + 4, ys, cyan, panel, 2.0f, lgfx::textdatum_t::top_center);
  drawPxF(76, y + 4, ms, cyan, panel, 2.0f, lgfx::textdatum_t::top_center);
  drawPxF(105, y + 4, ds, cyan, panel, 2.0f, lgfx::textdatum_t::top_center);
  drawCn(136, y + 6, CLK_WEEK_CN[lt.tm_wday], magenta, panel, lgfx::textdatum_t::top_center);

  // 底部农历 + 节气
  ui->fillRoundRect(8, 83, 144, 30, 3, panel);
  ui->drawRoundRect(8, 83, 144, 30, 3, blend565(cyan, panel, 110));
  ui->drawRoundRect(9, 84, 142, 28, 2, blend565(magenta, panel, 170));
  drawCn(14, 92, lunarC, cyan, panel);
  drawCn(146, 92, solarTermCnFromEn(term), magenta, panel, lgfx::textdatum_t::top_right);
}

// 样式 17：青黄色调（HUD 刻度边框 + 顶部中文“星期几” + 3x 绿/黄时间 + 2x 日期 + 农历/节气）
static void drawClockNew17(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t bg = rgb565(4, 14, 8);
  const uint16_t green = rgb565(142, 240, 86);
  const uint16_t greenHi = rgb565(184, 248, 118);
  const uint16_t yellow = rgb565(250, 210, 86);
  const uint16_t dim = rgb565(26, 72, 36);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  // 四周刻度（位于内容区外侧）
  for (int x = 12; x <= 148; x += 4) {
    const uint32_t h = (uint32_t)(x * 53) * 2654435761u;
    const int hh = 2 + (int)((h >> 12) % 3u);
    const uint16_t c = (x % 12 == 0) ? yellow : ((x % 8 == 0) ? green : dim);
    ui->fillRect(x, 1, 1, hh, c);
    ui->fillRect(x, 126 - hh, 1, hh, c);
  }
  for (int y = 16; y <= 114; y += 4) {
    const int len = (y % 12 == 0) ? 3 : 2;
    const uint16_t c = (y % 24 == 0) ? yellow : ((y % 8 == 0) ? green : dim);
    ui->fillRect(1, y, len, 1, c);
    ui->fillRect(158 - len, y, len, 1, c);
  }
  // 四角括号
  auto bracket = [&](int x, int y, int sx, int sy) {
    ui->drawLine(x, y, x + 8 * sx, y, greenHi);
    ui->drawLine(x, y, x, y + 8 * sy, greenHi);
  };
  bracket(10, 8, 1, 1); bracket(149, 8, -1, 1); bracket(10, 119, 1, -1); bracket(149, 119, -1, -1);

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 顶部：完整中文星期
  drawCn(80, 8, CLK_WEEK_FULL_CN[lt.tm_wday], green, bg, lgfx::textdatum_t::top_center);
  // 3x 时间（y 27..51）
  clkDrawHms(80, 27, 3.0f, hms, green, yellow, bg, true);
  // 2x 日期
  drawPxF(80, 62, dateDot, greenHi, bg, 2.0f, lgfx::textdatum_t::top_center);
  ui->fillRect(30, 84, 100, 1, dim);
  ui->fillRect(76, 83, 8, 3, green);
  // 农历 + 节气
  drawCn(8, 96, lunarC, rgb565(218, 238, 156), bg);
  drawCn(152, 96, solarTermCnFromEn(term), yellow, bg, lgfx::textdatum_t::top_right);
}

// 样式 18：黑白调（白底黑卡 + 顶部“星期三” + 3x 白色时间 + 2x 日期 + 灰底农历/节气标签）
static void drawClockNew18(const struct tm& lt, uint32_t now) {
  (void)now;
  const uint16_t page = rgb565(232, 234, 236);
  const uint16_t bg = rgb565(8, 8, 10);
  const uint16_t white = rgb565(240, 242, 244);
  const uint16_t gray = rgb565(150, 154, 158);
  const uint16_t box = rgb565(216, 218, 220);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, page);
  for (int y = 4; y < 128; y += 6) {
    for (int x = ((y / 6) & 1) * 4; x < 160; x += 12) ui->fillRect(x, y, 6, 1, rgb565(206, 208, 212));
  }
  ui->fillRoundRect(4, 3, 152, 122, 8, bg);
  ui->drawRoundRect(3, 2, 154, 124, 9, gray);
  ui->drawRoundRect(4, 3, 152, 122, 8, rgb565(60, 62, 64));

  char hms[12], dateDot[16], lunar[40], lunarC[40], term[16];
  clkMakeHMS(lt, hms, sizeof(hms));
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  // 顶部完整中文星期
  drawCn(80, 11, CLK_WEEK_FULL_CN[lt.tm_wday], white, bg, lgfx::textdatum_t::top_center);
  for (int x = 16; x <= 140; x += 8) ui->fillRect(x, 28, 4, 1, rgb565(120, 124, 128));
  // 3x 时间（y 36..60）
  clkDrawHms(80, 36, 3.0f, hms, white, white, bg, true);
  // 2x 日期
  drawPxF(80, 68, dateDot, white, bg, 2.0f, lgfx::textdatum_t::top_center);
  ui->fillRect(16, 91, 128, 1, white);
  // 底部灰底标签
  ui->fillRoundRect(10, 98, 96, 23, 3, box);
  ui->fillRoundRect(110, 98, 40, 23, 3, box);
  drawCn(58, 103, lunarC, bg, box, lgfx::textdatum_t::top_center);
  drawCn(130, 103, solarTermCnFromEn(term), bg, box, lgfx::textdatum_t::top_center);
}

// ================= v5.10.10 新增：时钟表盘 19「任务时钟 MISSION CLOCK」 =================
// 参考图：MISSION CLOCK 复古任务面板——橙色标题条 + 琥珀 LCD 7 段大数字 + 农历/星期/日期 + HOLD 状态；
// 下方场景：左侧波形 + 两个旋转齿轮（左顺 / 右逆）+ 月面；宇航员随机动作（时不时转头张望、挥手、指齿轮、敬礼、欢呼、伸展）；
// 右侧 3D 自转星球（球面逐像素光照 + 条带 / 风暴斑随自转移动 + 环的前后遮挡）、星座、持续喷焰的小火箭。
// 全部动画只由 now（millis）确定、所有日期 / 农历 / 星期来自设备真实时间；不新增 NVS 键。
static const int32_t CLK19_SLOT_MS = 4200;   // 宇航员动作时隙（每个时隙一个动作，相邻时隙动作必不相同）
static const uint16_t C19_FRAME_DARK = rgb565(24, 14, 9);
static const uint16_t C19_FRAME_MID = rgb565(92, 58, 34);
static const uint16_t C19_FRAME_HI = rgb565(126, 84, 50);
static const uint16_t C19_BG = rgb565(58, 38, 24);
static const uint16_t C19_BG_DOT = rgb565(46, 30, 18);
static const uint16_t C19_SCREW = rgb565(142, 116, 88);
static const uint16_t C19_SCREW_DK = rgb565(34, 22, 14);
static const uint16_t C19_SCREW_HI = rgb565(206, 184, 150);
static const uint16_t C19_HDR_EDGE = rgb565(96, 44, 18);
static const uint16_t C19_HDR_ORANGE = rgb565(226, 110, 34);
static const uint16_t C19_HDR_HI = rgb565(250, 150, 58);
static const uint16_t C19_HDR_LO = rgb565(172, 76, 24);
static const uint16_t C19_HDR_DOT = rgb565(190, 86, 28);
static const uint16_t C19_HDR_TEXT = rgb565(255, 228, 156);
static const uint16_t C19_LCD_EDGE = rgb565(92, 40, 18);
static const uint16_t C19_LCD_ORANGE = rgb565(242, 126, 38);
static const uint16_t C19_LCD_ORANGE_HI = rgb565(255, 174, 84);
static const uint16_t C19_LCD_ORANGE_LO = rgb565(186, 84, 26);
static const uint16_t C19_LCD_BG = rgb565(250, 206, 112);
static const uint16_t C19_LCD_HI = rgb565(255, 226, 152);
static const uint16_t C19_LCD_LO = rgb565(228, 172, 78);
static const uint16_t C19_LCD_STRIP = rgb565(255, 220, 136);
static const uint16_t C19_DIGIT = rgb565(82, 46, 20);
static const uint16_t C19_DIGIT_HI = rgb565(112, 68, 32);
static const uint16_t C19_INFO_TXT = rgb565(74, 40, 18);
static const uint16_t C19_INFO_DIM = rgb565(168, 112, 52);
static const uint16_t C19_WAVE_COL = rgb565(244, 200, 96);
static const uint16_t C19_WAVE_HI = rgb565(255, 238, 170);
static const uint16_t C19_WAVE_DIM = rgb565(148, 112, 56);
static const uint16_t C19_METAL = rgb565(142, 120, 94);
static const uint16_t C19_METAL_HI = rgb565(198, 178, 146);
static const uint16_t C19_METAL_LO = rgb565(86, 68, 50);
static const uint16_t C19_RECESS = rgb565(40, 26, 16);
static const uint16_t C19_RECESS_HI = rgb565(62, 42, 26);
static const uint16_t C19_GEAR = rgb565(198, 174, 136);
static const uint16_t C19_GEAR_HI = rgb565(240, 224, 192);
static const uint16_t C19_GEAR_SH = rgb565(128, 102, 74);
static const uint16_t C19_MOON = rgb565(176, 170, 156);
static const uint16_t C19_MOON_HI = rgb565(210, 204, 190);
static const uint16_t C19_MOON_SH = rgb565(140, 134, 122);
static const uint16_t C19_MOON_LOW = rgb565(164, 158, 144);
static const uint16_t C19_CRATER = rgb565(116, 110, 100);
static const uint16_t C19_CRATER_HI = rgb565(222, 216, 202);
static const uint16_t C19_CRATER_SH = rgb565(96, 90, 82);
static const uint16_t C19_MOON_OUT = rgb565(34, 22, 14);
static const uint16_t C19_ASTRO_W = rgb565(240, 238, 230);
static const uint16_t C19_ASTRO_W2 = rgb565(252, 250, 244);
static const uint16_t C19_ASTRO_SH = rgb565(186, 182, 172);
static const uint16_t C19_ASTRO_G = rgb565(146, 142, 134);
static const uint16_t C19_ASTRO_D = rgb565(50, 46, 44);
static const uint16_t C19_ASTRO_BOX = rgb565(224, 216, 202);
static const uint16_t C19_ASTRO_SHADOW = rgb565(127, 121, 110);
static const uint16_t C19_VISOR = rgb565(24, 22, 26);
static const uint16_t C19_VISOR_RIM = rgb565(104, 100, 96);
static const uint16_t C19_VISOR_GLINT = rgb565(128, 152, 174);
static const uint16_t C19_VISOR_GLINT2 = rgb565(70, 84, 100);
static const uint16_t C19_ORANGE_EM = rgb565(234, 118, 42);
static const uint16_t C19_CHEST_Y = rgb565(246, 198, 74);
static const uint16_t C19_CHEST_R = rgb565(222, 74, 44);
static const uint16_t C19_CHEST_R_DIM = rgb565(140, 56, 40);
static const uint16_t C19_LED_G = rgb565(110, 232, 132);
static const uint16_t C19_LED_R = rgb565(250, 96, 72);
static const uint16_t C19_STAR = rgb565(248, 232, 172);
static const uint16_t C19_STAR_DIM = rgb565(196, 176, 122);
static const uint16_t C19_CONST_LINE = rgb565(176, 156, 108);
static const uint16_t C19_RKT_W = rgb565(242, 236, 224);
static const uint16_t C19_RKT_W2 = rgb565(255, 252, 246);
static const uint16_t C19_RKT_SH = rgb565(188, 180, 168);
static const uint16_t C19_RKT_O = rgb565(236, 112, 40);
static const uint16_t C19_RKT_O_HI = rgb565(252, 162, 74);
static const uint16_t C19_RKT_O_LO = rgb565(170, 68, 24);
static const uint16_t C19_RKT_D = rgb565(52, 38, 30);
static const uint16_t C19_RKT_WIN = rgb565(28, 36, 48);
static const uint16_t C19_RKT_WIN_HI = rgb565(140, 172, 196);
static const uint16_t C19_FLAME_O = rgb565(244, 116, 34);
static const uint16_t C19_FLAME_M = rgb565(255, 192, 62);
static const uint16_t C19_FLAME_C = rgb565(255, 244, 190);
static const uint16_t C19_RING_BACK_OUT = rgb565(190, 152, 98);
static const uint16_t C19_RING_BACK_IN = rgb565(146, 108, 66);
static const uint16_t C19_RING_FRONT_OUT = rgb565(244, 212, 152);
static const uint16_t C19_RING_FRONT_IN = rgb565(192, 148, 92);

static inline uint32_t clk19Hash(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352dUL;
  x ^= x >> 15; x *= 0x846ca68bUL;
  x ^= x >> 16;
  return x;
}
static inline float clk19Ease(float u) {
  if (u <= 0.0f) return 0.0f;
  if (u >= 1.0f) return 1.0f;
  return u * u * (3.0f - 2.0f * u);
}
static inline float clk19Ramp(int32_t t, int32_t a, int32_t d) {
  return clk19Ease((float)(t - a) / (float)d);
}
static inline int clk19Rnd(float v) { return (int)floorf(v + 0.5f); }

// 实心椭圆（逐行 fillRect，像素风无抗锯齿）
static void clk19FillEllipse(int cx, int cy, int rx, int ry, uint16_t col) {
  if (ry <= 0) { ui->fillRect(cx - rx, cy, rx * 2 + 1, 1, col); return; }
  for (int dy = -ry; dy <= ry; dy++) {
    const float t = 1.0f - (float)(dy * dy) / (float)(ry * ry);
    if (t < 0.0f) continue;
    const int hw = (int)((float)rx * sqrtf(t));
    ui->fillRect(cx - hw, cy + dy, hw * 2 + 1, 1, col);
  }
}

// ---- 7 段数码管：16x28 单字，4px 粗，尖角笔段 + 1px 高光 ----
static void clk19SegH(int x, int y, int ln, uint16_t col, uint16_t hi) {
  ui->fillRect(x + 2, y, ln - 4, 4, col);
  ui->fillTriangle(x, y + 2, x + 2, y, x + 2, y + 3, col);
  ui->fillTriangle(x + ln - 1, y + 2, x + ln - 3, y, x + ln - 3, y + 3, col);
  ui->fillRect(x + 3, y, ln - 6, 1, hi);
}
static void clk19SegV(int x, int y, int ln, uint16_t col, uint16_t hi) {
  ui->fillRect(x, y + 2, 4, ln - 4, col);
  ui->fillTriangle(x + 2, y, x, y + 2, x + 3, y + 2, col);
  ui->fillTriangle(x + 2, y + ln - 1, x, y + ln - 3, x + 3, y + ln - 3, col);
  ui->drawPixel(x + 1, y + 1, hi);
  ui->drawPixel(x + 1, y + 2, hi);
}
static void clk19Digit(int x0, int y0, int d) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const uint8_t s = SEG[(d < 0 || d > 9) ? 0 : d];
  const int W = 16, H = 28;
  if (s & 0x01) clk19SegH(x0, y0, W, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x40) clk19SegH(x0, y0 + 12, W, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x08) clk19SegH(x0, y0 + H - 4, W, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x20) clk19SegV(x0, y0 + 1, 13, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x02) clk19SegV(x0 + W - 4, y0 + 1, 13, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x10) clk19SegV(x0, y0 + 15, 13, C19_DIGIT, C19_DIGIT_HI);
  if (s & 0x04) clk19SegV(x0 + W - 4, y0 + 15, 13, C19_DIGIT, C19_DIGIT_HI);
}

// ---- 左侧齿轮（8 齿 + 亮环 + 深孔；ang 为旋转角） ----
static void clk19Gear(int cx, int cy, float ang) {
  ui->fillCircle(cx, cy, 5, C19_GEAR);
  ui->fillCircle(cx, cy, 4, C19_GEAR_SH);
  ui->fillCircle(cx, cy, 3, C19_GEAR);
  for (int k = 0; k < 8; k++) {
    const float a = ang + (float)k * 0.7853982f;
    const int tx = cx + clk19Rnd(cosf(a) * 4.9f);
    const int ty = cy + clk19Rnd(sinf(a) * 4.9f);
    ui->fillRect(tx - 1, ty - 1, 2, 2, C19_GEAR);
  }
  ui->fillCircle(cx, cy, 2, C19_RECESS);
  ui->drawPixel(cx - 1, cy - 1, C19_RECESS_HI);
  ui->drawPixel(cx - 3, cy - 3, C19_GEAR_HI);
  ui->drawPixel(cx + 3, cy + 3, C19_GEAR_SH);
}

static void clk19GearPanel(uint32_t now) {
  const int px = 8, py = 93, pw = 44, ph = 21;
  ui->fillRoundRect(px, py, pw, ph, 3, rgb565(30, 20, 12));          // 投影
  ui->fillRoundRect(px + 1, py, pw - 2, ph - 1, 2, C19_METAL);       // 金属面板
  ui->fillRect(px + 4, py, pw - 8, 1, C19_METAL_HI);
  ui->fillRect(px + 1, py + 3, 1, 14, C19_METAL_HI);
  ui->fillRect(px + 4, py + ph - 2, pw - 8, 1, C19_METAL_LO);
  ui->fillRect(px + pw - 2, py + 3, 1, 14, C19_METAL_LO);
  // 内凹槽
  ui->fillRoundRect(12, 96, 36, 15, 2, C19_RECESS);
  ui->fillRect(14, 96, 32, 1, rgb565(28, 18, 11));
  ui->fillRect(14, 110, 32, 1, C19_RECESS_HI);
  // 中间小计数器标签
  ui->fillRect(28, 99, 4, 9, rgb565(66, 46, 30));
  ui->fillRect(29, 100, 3, 7, C19_METAL);
  ui->drawPixel(30, 101, C19_METAL_LO);
  ui->drawPixel(30, 103, C19_METAL_HI);
  ui->drawPixel(30, 104, C19_METAL_LO);
  // 四角铆钉
  static const int8_t RV[4][2] = {{11, 95}, {48, 95}, {11, 110}, {48, 110}};
  for (int i = 0; i < 4; i++) {
    ui->drawPixel(RV[i][0], RV[i][1], rgb565(226, 208, 176));
    ui->drawPixel(RV[i][0], RV[i][1] + 1, C19_METAL_LO);
  }
  // 双齿轮：左顺时针、右逆时针（转速约 2.4 秒 / 圈）
  const float ga = (float)(now % 600000UL) * 0.0026f;
  clk19Gear(20, 103, ga);
  clk19Gear(40, 103, -ga + 0.3926991f);
}

// ---- 左侧黄色波形（随 now 推进的锯齿波，两端渐弱） ----
static void clk19Wave(uint32_t now) {
  const int cy = 86, x0 = 10, x1 = 62;
  for (int x = x0; x <= x1; x++) ui->drawPixel(x, cy, C19_WAVE_DIM);
  const uint32_t shift = now / 100UL;
  int prev = cy;
  for (int x = x0; x <= x1; x++) {
    float env = (float)(x - x0) / 7.0f;
    const float e2 = (float)(x1 - x) / 8.0f;
    if (e2 < env) env = e2;
    if (env > 1.0f) env = 1.0f;
    if (env < 0.0f) env = 0.0f;
    const uint32_t idx = (uint32_t)x + shift;
    const uint32_t h = clk19Hash(idx * 2654435761UL + 0x51ED270BUL);
    const uint32_t h2 = clk19Hash(idx * 2246822519UL + 0x9E3779B9UL);
    const float v = (float)((h >> 15) & 0xFFFFu) / 32767.5f - 1.0f;
    const float ampv = 0.55f + 0.45f * ((float)((h2 >> 16) & 0xFFu) / 255.0f);
    const int y = cy - clk19Rnd(v * ampv * env * 5.5f);
    if (x > x0) ui->drawLine(x - 1, prev, x, y, C19_WAVE_COL);
    if ((y > cy ? y - cy : cy - y) >= 4) ui->drawPixel(x, y, C19_WAVE_HI);
    prev = y;
  }
}

// ---- 底部月面（椭圆穹顶 + 环形山 + 宇航员脚下阴影） ----
static void clk19Crater(int cx, int cy, int rx, int ry) {
  clk19FillEllipse(cx, cy, rx, ry, C19_CRATER);
  for (int dx = -rx + 1; dx <= rx - 1; dx++) {
    if (dx * dx <= (rx - 1) * (rx - 1) * 7 / 10) ui->drawPixel(cx + dx, cy - ry, C19_CRATER_HI);
  }
  ui->fillRect(cx - rx / 2, cy + ry, rx, 1, C19_CRATER_SH);
}

static void clk19Moon() {
  const float cyM = 134.0f, ry = 20.0f, rx = 68.0f;
  int prevHw = -1;
  for (int y = 114; y <= 127; y++) {
    const float dy = (cyM - (float)y) / ry;
    if (dy >= 1.0f || dy <= -1.0f) continue;
    const int hw = clk19Rnd(rx * sqrtf(1.0f - dy * dy));
    const uint16_t col = (y <= 117) ? C19_MOON_HI : ((y <= 123) ? C19_MOON : C19_MOON_LOW);
    ui->fillRect(80 - hw, y, hw * 2 + 1, 1, col);
    if (prevHw >= 0 && hw > prevHw) {
      ui->fillRect(80 - hw, y, hw - prevHw, 1, C19_MOON_OUT);
      ui->fillRect(80 + prevHw + 1, y, hw - prevHw, 1, C19_MOON_OUT);
    } else if (prevHw < 0) {
      ui->drawPixel(80, y - 1, C19_MOON_OUT);
      ui->drawPixel(79, y - 1, C19_MOON_OUT);
      ui->drawPixel(80, y, C19_MOON_HI);
      ui->drawPixel(79, y, C19_MOON_HI);
    }
    prevHw = hw;
  }
  for (int y = 115; y <= 123; y++) {
    const float dy = (cyM - (float)y) / ry;
    const int hw = clk19Rnd(rx * sqrtf(1.0f - dy * dy));
    ui->drawPixel(80 - hw + 2, y, C19_MOON_HI);
    ui->drawPixel(80 + hw - 2, y, C19_MOON_SH);
  }
  clk19Crater(26, 122, 5, 2);
  clk19Crater(42, 119, 3, 1);
  clk19Crater(58, 125, 4, 1);
  clk19Crater(66, 120, 3, 1);
  clk19Crater(100, 119, 5, 2);
  clk19Crater(116, 122, 4, 2);
  clk19Crater(130, 125, 5, 1);
  clk19Crater(92, 124, 3, 1);
  clk19Crater(76, 127, 4, 1);
  clk19FillEllipse(79, 124, 14, 2, C19_ASTRO_SHADOW);
}

// ---- 右侧星球：球面逐像素 3D 自转（条带 + 风暴斑随经度移动 + 左上光照）+ 环（后半圈 / 球体 / 前半圈） ----
static void clk19PlanetRGB(float lat, float lon, int& r, int& g, int& b) {
  const float band = sinf(lat * 10.5f + 0.95f * sinf(lon * 2.0f + lat * 3.2f) + 0.45f * sinf(lon * 3.0f - 1.0f - lat * 4.0f));
  if (band > 0.42f) { r = 246; g = 212; b = 138; }
  else if (band > -0.12f) { r = 224; g = 176; b = 90; }
  else if (band > -0.58f) { r = 188; g = 132; b = 66; }
  else { r = 156; g = 104; b = 54; }
  float dl = lon - 0.55f;
  while (dl > 3.14159265f) dl -= 6.2831853f;
  while (dl < -3.14159265f) dl += 6.2831853f;
  if (dl > -1.6f && dl < 1.6f) {
    const float a = dl / 0.55f, c = (lat + 0.18f) / 0.34f;
    const float e = a * a + c * c;
    if (e < 1.0f) {
      r = 202; g = 110; b = 48;
      if (e < 0.38f) { r = 236; g = 158; b = 78; }
    }
  }
}

static void clk19Planet(int cx, int cy, float phase) {
  const int R = 8;
  const float ct = 0.9396926f, st = -0.3420201f;   // 环倾角 -20°
  // 后半圈（v < 0，位于球体后面）
  for (int sy = -8; sy <= 8; sy++) {
    for (int sx = -15; sx <= 15; sx++) {
      const float u = (float)sx * ct + (float)sy * st;
      const float v = -(float)sx * st + (float)sy * ct;
      if (v >= 0.0f) continue;
      const float rho = sqrtf((u / 13.6f) * (u / 13.6f) + (v / 4.7f) * (v / 4.7f));
      if (rho >= 0.93f && rho <= 1.045f) ui->drawPixel(cx + sx, cy + sy, C19_RING_BACK_OUT);
      else if (rho >= 0.77f && rho <= 0.87f) ui->drawPixel(cx + sx, cy + sy, C19_RING_BACK_IN);
    }
  }
  // 球体
  for (int dy = -R; dy <= R; dy++) {
    for (int dx = -R; dx <= R; dx++) {
      const int d2 = dx * dx + dy * dy;
      if (d2 > R * R) continue;
      const float nzr = sqrtf((float)(R * R - d2)) / (float)R;
      const float nx = (float)dx / (float)R, ny = (float)dy / (float)R;
      const float lon = atan2f(nx, nzr) + phase;
      float latS = ny;
      if (latS > 1.0f) latS = 1.0f;
      if (latS < -1.0f) latS = -1.0f;
      const float lat = asinf(latS);
      int r, g, b;
      clk19PlanetRGB(lat, lon, r, g, b);
      float dot = nx * (-0.50f) + ny * (-0.56f) + nzr * 0.66f;
      if (dot < 0.0f) dot = 0.0f;
      float shade = (0.40f + 0.70f * dot) * (0.86f + 0.14f * nzr);
      int rr = (int)((float)r * shade), gg = (int)((float)g * shade), bb = (int)((float)b * shade);
      if (rr > 255) rr = 255;
      if (gg > 255) gg = 255;
      if (bb > 255) bb = 255;
      ui->drawPixel(cx + dx, cy + dy, rgb565((uint8_t)rr, (uint8_t)gg, (uint8_t)bb));
    }
  }
  // 前半圈（v >= 0，压在球体前面）
  for (int sy = -8; sy <= 8; sy++) {
    for (int sx = -15; sx <= 15; sx++) {
      const float u = (float)sx * ct + (float)sy * st;
      const float v = -(float)sx * st + (float)sy * ct;
      if (v < 0.0f) continue;
      const float rho = sqrtf((u / 13.6f) * (u / 13.6f) + (v / 4.7f) * (v / 4.7f));
      if (rho >= 0.93f && rho <= 1.045f) ui->drawPixel(cx + sx, cy + sy, C19_RING_FRONT_OUT);
      else if (rho >= 0.77f && rho <= 0.87f) ui->drawPixel(cx + sx, cy + sy, C19_RING_FRONT_IN);
    }
  }
}

// ---- 星座：折线虚线 + 闪烁十字星 ----
static void clk19Constellation(uint32_t now) {
  static const int16_t ST[9][3] = {
    {124, 88, 1}, {131, 92, 1}, {125, 98, 1}, {134, 102, 1}, {127, 108, 1}, {135, 112, 0},
    {137, 96, 0}, {122, 103, 0}, {131, 114, 0}
  };
  static const uint8_t LK[5][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}};
  for (int i = 0; i < 5; i++) {
    const int x0 = ST[LK[i][0]][0], y0 = ST[LK[i][0]][1];
    const int x1 = ST[LK[i][1]][0], y1 = ST[LK[i][1]][1];
    const int dx = x1 - x0, dy = y1 - y0;
    const int n = (abs(dx) > abs(dy)) ? abs(dx) : abs(dy);
    for (int k = 1; k < n; k++) {
      if (k % 3 == 1) ui->drawPixel(x0 + clk19Rnd((float)dx * (float)k / (float)n), y0 + clk19Rnd((float)dy * (float)k / (float)n), C19_CONST_LINE);
    }
  }
  for (int i = 0; i < 9; i++) {
    const int sx = ST[i][0], sy = ST[i][1];
    const uint32_t tw = (now / 520UL + (uint32_t)i * 3u) % 5u;
    const uint16_t col = (tw != 0) ? C19_STAR : C19_STAR_DIM;
    ui->drawPixel(sx, sy, col);
    if (ST[i][2]) {
      ui->drawPixel(sx - 1, sy, col); ui->drawPixel(sx + 1, sy, col);
      ui->drawPixel(sx, sy - 1, col); ui->drawPixel(sx, sy + 1, col);
      if (tw == 2 || tw == 4) {
        ui->drawPixel(sx - 1, sy - 1, C19_STAR_DIM);
        ui->drawPixel(sx + 1, sy + 1, C19_STAR_DIM);
      }
    } else {
      ui->drawPixel(sx - 1, sy, C19_STAR_DIM);
      ui->drawPixel(sx + 1, sy, C19_STAR_DIM);
    }
  }
}

// ---- 右侧小火箭：持续喷射的火焰（长度 / 摆动 / 火星随 now 变化） ----
static void clk19Rocket(uint32_t now) {
  const int rx = 146;
  // 尾焰
  const int fy = 106;
  const int fl = 9 + (int)(clk19Hash(now / 65UL) % 3u);
  const int sway = (int)((now / 90UL) % 3UL) - 1;
  ui->fillTriangle(rx - 3, fy, rx, fy + fl, rx + 3, fy, C19_FLAME_O);
  ui->fillTriangle(rx - 2, fy, rx + sway, fy + fl - 2, rx + 2, fy, C19_FLAME_M);
  ui->fillTriangle(rx - 1, fy, rx + (sway / 2), fy + fl - 5, rx + 1, fy, C19_FLAME_C);
  for (int k = 0; k < 3; k++) {
    const int ph = (int)((now / 55UL + (uint32_t)k * 5u) % 11u);
    const int py = fy + 5 + ph;
    const int px = rx + ((k % 3) - 1) + (((ph / 3) & 1) ? -1 : 1) * (k == 1 ? 1 : 0);
    if (py <= 123) ui->drawPixel(px, py, (ph & 1) ? C19_FLAME_M : C19_FLAME_O);
  }
  // 尾翼
  ui->fillTriangle(rx - 4, 98, rx - 8, 108, rx - 4, 106, C19_RKT_O);
  ui->fillTriangle(rx + 4, 98, rx + 8, 108, rx + 4, 106, C19_RKT_O);
  ui->drawLine(rx - 8, 108, rx - 4, 106, C19_RKT_O_LO);
  ui->drawLine(rx + 8, 108, rx + 4, 106, C19_RKT_O_LO);
  ui->drawLine(rx - 4, 98, rx - 8, 108, C19_RKT_O_LO);
  ui->drawLine(rx + 4, 98, rx + 8, 108, C19_RKT_O_LO);
  // 喷口
  ui->fillRect(rx - 3, 104, 7, 2, C19_RKT_D);
  ui->fillRect(rx - 2, 104, 5, 1, C19_RKT_O_LO);
  // 箭体
  ui->fillRect(rx - 5, 90, 11, 15, C19_RKT_D);
  ui->fillRect(rx - 4, 91, 9, 13, C19_RKT_W);
  ui->fillRect(rx - 4, 91, 2, 12, C19_RKT_W2);
  ui->fillRect(rx + 3, 92, 2, 11, C19_RKT_SH);
  ui->fillRect(rx - 4, 101, 9, 2, C19_RKT_O);
  ui->fillRect(rx - 4, 101, 2, 2, C19_RKT_O_HI);
  ui->fillRect(rx + 3, 101, 2, 2, C19_RKT_O_LO);
  // 橙色鼻锥
  ui->fillTriangle(rx, 83, rx - 5, 90, rx + 5, 90, C19_RKT_O);
  ui->fillTriangle(rx, 84, rx - 4, 90, rx - 1, 90, C19_RKT_O_HI);
  ui->fillTriangle(rx, 84, rx + 4, 90, rx + 2, 90, C19_RKT_O_LO);
  // 舷窗
  ui->fillCircle(rx, 96, 3, C19_RKT_D);
  ui->fillCircle(rx, 96, 2, C19_RKT_WIN);
  ui->drawPixel(rx - 1, 95, C19_RKT_WIN_HI);
  ui->drawPixel(rx - 1, 96, C19_RKT_WIN_HI);
}

// ---- 中央宇航员：随机动作（0 待机 / 1 转头张望 / 2 挥右手 / 3 左手指向齿轮 / 4 敬礼 / 5 举双手欢呼 / 6 双臂伸展） ----
struct Clk19AstroPose {
  uint32_t slot;
  int32_t t;
  uint8_t action;
  float yaw, eL, eR;
  uint8_t modeL, modeR;
  int wave, bobA;
};

static void clk19AstroPose(uint32_t now, Clk19AstroPose& p) {
  memset(&p, 0, sizeof(p));
  p.slot = now / (uint32_t)CLK19_SLOT_MS;
  p.t = (int32_t)(now % (uint32_t)CLK19_SLOT_MS);
  const uint32_t r = clk19Hash(p.slot * 2654435761UL + 0x9E3779B9UL);
  p.action = (uint8_t)(((r >> 8) + p.slot) % 7u);
  const int32_t t = p.t;
  switch (p.action) {
    case 1:   // 时不时转头张望：左看 → 停 → 右看 → 停 → 回正
      p.yaw = -clk19Ramp(t, 0, 500) + 2.0f * clk19Ramp(t, 1300, 600) - clk19Ramp(t, 2800, 600);
      break;
    case 2:   // 举起右手挥动
      p.eR = clk19Ramp(t, 0, 450) - clk19Ramp(t, 1700, 450);
      p.modeR = 1;
      if (t >= 450 && t <= 1700) p.wave = clk19Rnd(sinf((float)(t - 450) / 190.0f * 6.2831853f) * 2.0f);
      break;
    case 3:   // 左手指向左侧齿轮
      p.eL = clk19Ramp(t, 0, 450) - clk19Ramp(t, 1700, 450);
      p.modeL = 2;
      if (t >= 450 && t <= 1700) p.bobA = clk19Rnd(sinf((float)(t - 450) / 330.0f * 6.2831853f));
      break;
    case 4:   // 右手敬礼
      p.eR = clk19Ramp(t, 0, 500) - clk19Ramp(t, 1500, 500);
      p.modeR = 3;
      break;
    case 5:   // 双手举高欢呼（带小弹跳）
      p.eL = clk19Ramp(t, 0, 400) - clk19Ramp(t, 1400, 400);
      p.eR = p.eL;
      p.modeL = 4; p.modeR = 4;
      if (t >= 400 && t <= 1400) p.bobA = ((int32_t)((t - 400) / 220) & 1) == 0 ? -1 : 0;
      break;
    case 6:   // 双臂向两侧伸展
      p.eL = clk19Ramp(t, 0, 450) - clk19Ramp(t, 1400, 450);
      p.eR = p.eL;
      p.modeL = 5; p.modeR = 5;
      break;
    default:  // 0 待机：呼吸起伏 + 胸口 / 背包指示灯闪烁
      break;
  }
}

static void clk19AstroArm(int sx, int sy, int ex, int ey, int hx, int hy) {
  musLineThick(sx, sy, ex, ey, 5, C19_ASTRO_D);
  musLineThick(ex, ey, hx, hy, 5, C19_ASTRO_D);
  ui->fillCircle(hx, hy, 3, C19_ASTRO_D);
  musLineThick(sx, sy, ex, ey, 3, C19_ASTRO_W);
  musLineThick(ex, ey, hx, hy, 3, C19_ASTRO_W);
  ui->fillCircle(hx, hy, 2, C19_ASTRO_W);
  ui->drawPixel(hx + 1, hy + 1, C19_ASTRO_SH);
  ui->drawPixel(hx, hy + 2, C19_ASTRO_SH);
  ui->drawPixel(hx + 1, hy - 1, C19_ASTRO_W2);
}

struct Clk19Joint { int x, y; };
struct Clk19Arm { Clk19Joint s, e, h; };

static void clk19Astro(uint32_t now) {
  const int cx = 79;
  Clk19AstroPose p;
  clk19AstroPose(now, p);
  const int bob = ((now % 3200UL) < 1600UL) ? 0 : 1;   // 呼吸起伏 1px
  const float yaw = p.yaw;

  // 背包（躯干右后方）
  ui->fillRoundRect(cx + 7, 95 + bob, 6, 12, 2, C19_ASTRO_D);
  ui->fillRoundRect(cx + 8, 96 + bob, 4, 10, 1, C19_ASTRO_G);
  ui->fillRect(cx + 8, 97 + bob, 1, 7, C19_ASTRO_W);
  const bool ledOn = (((now / 700UL) + p.slot) & 1UL) == 0UL;
  ui->drawPixel(cx + 10, 103 + bob, ledOn ? C19_LED_G : C19_LED_R);

  // 双腿 + 靴子（固定在地面）
  ui->fillRoundRect(69, 108, 9, 16, 2, C19_ASTRO_D);
  ui->fillRoundRect(70, 109, 7, 13, 2, C19_ASTRO_W);
  ui->fillRect(75, 111, 2, 9, C19_ASTRO_SH);
  ui->fillRect(71, 115, 5, 2, C19_ASTRO_G);
  ui->fillRect(72, 115, 3, 1, C19_ASTRO_W);
  ui->fillRoundRect(68, 119, 11, 5, 2, C19_ASTRO_D);
  ui->fillRoundRect(69, 119, 9, 3, 1, C19_ASTRO_W);
  ui->fillRect(69, 122, 9, 1, C19_ASTRO_G);
  ui->fillRect(70, 119, 2, 2, C19_ASTRO_W2);
  ui->fillRoundRect(81, 108, 9, 16, 2, C19_ASTRO_D);
  ui->fillRoundRect(82, 109, 7, 13, 2, C19_ASTRO_W);
  ui->fillRect(87, 111, 2, 9, C19_ASTRO_SH);
  ui->fillRect(83, 115, 5, 2, C19_ASTRO_G);
  ui->fillRect(84, 115, 3, 1, C19_ASTRO_W);
  ui->fillRoundRect(80, 119, 11, 5, 2, C19_ASTRO_D);
  ui->fillRoundRect(81, 119, 9, 3, 1, C19_ASTRO_W);
  ui->fillRect(81, 122, 9, 1, C19_ASTRO_G);
  ui->fillRect(82, 119, 2, 2, C19_ASTRO_W2);

  // 躯干
  ui->fillRoundRect(69, 96 + bob, 21, 14, 4, C19_ASTRO_D);
  ui->fillRoundRect(70, 97 + bob, 19, 12, 3, C19_ASTRO_W);
  ui->fillRect(85, 99 + bob, 3, 9, C19_ASTRO_SH);
  ui->fillRect(71, 98 + bob, 1, 8, C19_ASTRO_W2);
  // 肩部橙色徽标
  ui->fillRect(71, 98 + bob, 2, 2, C19_ORANGE_EM);
  ui->fillRect(85, 98 + bob, 2, 2, C19_ORANGE_EM);
  ui->drawPixel(71, 98 + bob, C19_RKT_O_HI);
  // 胸前控制盒
  ui->fillRect(74, 99 + bob, 11, 8, C19_ASTRO_D);
  ui->fillRect(75, 100 + bob, 9, 6, C19_ASTRO_BOX);
  ui->fillRect(76, 101 + bob, 2, 2, C19_CHEST_Y);
  ui->fillRect(79, 101 + bob, 2, 2, ((now / 800UL) & 1UL) == 0UL ? C19_CHEST_R : C19_CHEST_R_DIM);
  ui->fillRect(82, 101 + bob, 1, 2, C19_ASTRO_D);
  ui->fillRect(76, 104 + bob, 2, 1, C19_ASTRO_G);
  ui->fillRect(79, 104 + bob, 2, 1, C19_ASTRO_G);
  ui->fillRect(82, 104 + bob, 1, 1, C19_ASTRO_G);

  // 颈环
  ui->fillRoundRect(74, 93 + bob, 11, 4, 2, C19_ASTRO_D);
  ui->fillRoundRect(75, 94 + bob, 9, 2, 1, C19_ASTRO_G);

  // 头盔（转头时整体偏移 1px，面罩偏移最多 3px）
  const int hx = cx + clk19Rnd(yaw * 1.0f);
  const int hy = 85 + bob;
  ui->fillCircle(hx, hy, 10, C19_ASTRO_D);
  ui->fillCircle(hx, hy, 9, C19_ASTRO_SH);
  ui->fillCircle(hx - 1, hy - 1, 8, C19_ASTRO_W);
  ui->fillRect(hx - 4, hy - 8, 6, 1, C19_ASTRO_W2);
  ui->fillRect(hx - 6, hy - 6, 2, 1, C19_ASTRO_W2);
  // 两侧耳罩
  ui->fillRoundRect(hx - 12, hy - 2, 3, 5, 1, C19_ASTRO_D);
  ui->fillRect(hx - 11, hy - 1, 1, 3, C19_ASTRO_G);
  ui->fillRoundRect(hx + 10, hy - 2, 3, 5, 1, C19_ASTRO_D);
  ui->fillRect(hx + 11, hy - 1, 1, 3, C19_ASTRO_G);
  // 面罩（随转头方向滑动）
  const int vx = hx + clk19Rnd(yaw * 2.6f);
  const int vy = hy + 1;
  clk19FillEllipse(vx, vy, 7, 6, C19_VISOR_RIM);
  clk19FillEllipse(vx, vy, 6, 5, C19_VISOR);
  // 面罩高光（随面罩一起滑动）
  ui->fillRect(vx - 3, vy - 3, 3, 1, C19_VISOR_GLINT);
  ui->fillRect(vx - 4, vy - 2, 1, 2, C19_VISOR_GLINT);
  ui->drawPixel(vx - 2, vy - 4, C19_VISOR_GLINT2);
  ui->fillRect(vx + 2, vy + 3, 2, 1, C19_VISOR_GLINT2);
  ui->drawPixel(vx + 4, vy + 2, C19_VISOR_GLINT2);

  // 手臂（在头盔 / 躯干前）
  const Clk19Arm idleL = {{cx - 9, 99 + bob}, {cx - 12, 104 + bob}, {cx - 11, 110 + bob}};
  const Clk19Arm idleR = {{cx + 9, 99 + bob}, {cx + 12, 104 + bob}, {cx + 11, 110 + bob}};
  Clk19Arm tgtL = idleL, tgtR = idleR;
  if (p.modeL == 2) tgtL = {idleL.s, {cx - 15, 99 + bob}, {cx - 21, 98 + bob + p.bobA}};
  else if (p.modeL == 4) tgtL = {idleL.s, {cx - 14, 92 + bob}, {cx - 13, 82 + bob + p.bobA}};
  else if (p.modeL == 5) tgtL = {idleL.s, {cx - 15, 99 + bob}, {cx - 20, 98 + bob}};
  if (p.modeR == 1) tgtR = {idleR.s, {cx + 15, 93 + bob}, {cx + 15 + p.wave, 85 + bob}};
  else if (p.modeR == 3) tgtR = {idleR.s, {cx + 14, 92 + bob}, {cx + 10, 81 + bob}};
  else if (p.modeR == 4) tgtR = {idleR.s, {cx + 14, 92 + bob}, {cx + 13, 82 + bob + p.bobA}};
  else if (p.modeR == 5) tgtR = {idleR.s, {cx + 15, 99 + bob}, {cx + 20, 98 + bob}};
  for (int side = 0; side < 2; side++) {
    const float e = (side == 0) ? p.eL : p.eR;
    const Clk19Arm& a0 = (side == 0) ? idleL : idleR;
    const Clk19Arm& a1 = (side == 0) ? tgtL : tgtR;
    const int ex = clk19Rnd((float)a0.e.x + (float)(a1.e.x - a0.e.x) * e);
    const int ey = clk19Rnd((float)a0.e.y + (float)(a1.e.y - a0.e.y) * e);
    const int hx2 = clk19Rnd((float)a0.h.x + (float)(a1.h.x - a0.h.x) * e);
    const int hy2 = clk19Rnd((float)a0.h.y + (float)(a1.h.y - a0.h.y) * e);
    clk19AstroArm(a0.s.x, a0.s.y, ex, ey, hx2, hy2);
  }
}

static void drawClockNew19(const struct tm& lt, uint32_t now) {
  // ---- 机壳 / 木纹背景 ----
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, C19_FRAME_DARK);
  ui->fillRoundRect(0, 0, TFT_WIDTH, TFT_HEIGHT, 5, C19_FRAME_MID);
  ui->fillRoundRect(2, 2, 156, 124, 4, C19_BG);
  // 四角螺丝
  static const int16_t SC[4][2] = {{5, 5}, {154, 5}, {5, 122}, {154, 122}};
  for (int i = 0; i < 4; i++) {
    const int sx = SC[i][0], sy = SC[i][1];
    ui->fillCircle(sx, sy, 2, C19_SCREW_DK);
    ui->fillCircle(sx, sy, 1, C19_SCREW);
    ui->drawPixel(sx, sy, C19_SCREW_DK);
    ui->drawPixel(sx - 1, sy - 1, C19_SCREW_HI);
  }
  // 下半区背景点阵（细微）
  for (int y = 80; y < 126; y += 4) {
    const int off = ((y / 4) & 1) * 3;
    for (int x = 6 + off; x < 155; x += 8) ui->drawPixel(x, y, C19_BG_DOT);
  }

  // ---- 橙色标题条 MISSION CLOCK ----
  ui->fillRoundRect(8, 6, 144, 12, 2, C19_HDR_EDGE);
  ui->fillRoundRect(9, 7, 142, 10, 2, C19_HDR_ORANGE);
  ui->fillRect(11, 7, 138, 1, C19_HDR_HI);
  ui->fillRect(11, 16, 138, 1, C19_HDR_LO);
  for (int x = 12; x < 22; x += 2) {
    for (int y = 9; y <= 15; y += 2) {
      const int o = (y >> 1) & 1;
      ui->drawPixel(x + o, y, C19_HDR_DOT);
      ui->drawPixel(147 - x - o, y, C19_HDR_DOT);
    }
  }
  drawPxF(41, 8, "MISSION CLOCK", C19_HDR_TEXT, C19_HDR_ORANGE, 1.0f, lgfx::textdatum_t::top_left);

  // ---- 琥珀 LCD 面板 ----
  ui->fillRoundRect(10, 20, 140, 55, 4, C19_LCD_EDGE);
  ui->fillRoundRect(11, 21, 138, 53, 4, C19_LCD_ORANGE);
  ui->fillRect(15, 21, 130, 1, C19_LCD_ORANGE_HI);
  ui->fillRect(15, 72, 130, 1, C19_LCD_ORANGE_LO);
  ui->fillRoundRect(12, 22, 136, 51, 3, C19_LCD_BG);
  ui->fillRect(15, 23, 130, 1, C19_LCD_HI);
  ui->fillRect(15, 71, 130, 1, C19_LCD_LO);
  ui->drawPixel(13, 23, C19_LCD_HI);
  ui->drawPixel(14, 23, C19_LCD_HI);
  // 顶部信息条：农历（左）+ 中文星期（右）
  ui->fillRoundRect(14, 23, 132, 12, 2, C19_LCD_STRIP);
  ui->fillRect(17, 35, 126, 1, C19_LCD_LO);
  char lunar[40], lunarC[40], term[16];
  buildClockLunarNew(lt, lunar, sizeof(lunar), term, sizeof(term));
  clkLunarCompact(lunar, lunarC, sizeof(lunarC));
  drawCn(16, 23, lunarC, C19_INFO_TXT, C19_LCD_STRIP, lgfx::textdatum_t::top_left);
  drawCn(144, 23, CLK_WEEK_CN[lt.tm_wday], C19_INFO_TXT, C19_LCD_STRIP, lgfx::textdatum_t::top_right);

  // 7 段大数字 HH:MM:SS（每位 16x28，y 36..63）
  const int hh = lt.tm_hour, mm = lt.tm_min, ss = lt.tm_sec;
  static const int8_t DX[6] = {19, 37, 63, 81, 107, 125};
  clk19Digit(DX[0], 36, hh / 10);
  clk19Digit(DX[1], 36, hh % 10);
  clk19Digit(DX[2], 36, mm / 10);
  clk19Digit(DX[3], 36, mm % 10);
  clk19Digit(DX[4], 36, ss / 10);
  clk19Digit(DX[5], 36, ss % 10);
  // 冒号（上下两个 4x4 方点）
  static const int8_t CX[2] = {56, 100};
  for (int i = 0; i < 2; i++) {
    ui->fillRect(CX[i], 44, 4, 4, C19_DIGIT);
    ui->fillRect(CX[i], 55, 4, 4, C19_DIGIT);
    ui->fillRect(CX[i] + 1, 44, 2, 1, C19_DIGIT_HI);
    ui->fillRect(CX[i] + 1, 55, 2, 1, C19_DIGIT_HI);
  }
  // 底部信息行：日期（左）+ 点线 + HOLD（右）
  char dateDot[16];
  clkMakeDateDot(lt, dateDot, sizeof(dateDot));
  drawPxF(16, 65, dateDot, C19_INFO_TXT, C19_LCD_BG, 1.0f, lgfx::textdatum_t::top_left);
  for (int x = 84; x < 116; x += 4) ui->drawPixel(x, 69, C19_INFO_DIM);
  drawPxF(144, 65, "HOLD", C19_INFO_TXT, C19_LCD_BG, 1.0f, lgfx::textdatum_t::top_right);

  // ---- 下半区场景 ----
  clk19Wave(now);
  clk19GearPanel(now);
  clk19Moon();
  clk19Planet(108, 96, (float)(now % 600000UL) * 0.00065f + 0.4f);
  clk19Constellation(now);
  clk19Rocket(now);
  clk19Astro(now);
}

// 新增时钟表盘统一入口（7..19）
static void drawClockNewStyle(const struct tm& lt, uint32_t now) {
  switch (clockStyle) {
    case 7:  drawClockNew7(lt, now); break;
    case 8:  drawClockNew8(lt, now); break;
    case 9:  drawClockNew9(lt, now); break;
    case 10: drawClockNew10(lt, now); break;
    case 11: drawClockNew11(lt, now); break;
    case 12: drawClockNew12(lt, now); break;
    case 13: drawClockNew13(lt, now); break;
    case 14: drawClockNew14(lt, now); break;
    case 15: drawClockNew15(lt, now); break;
    case 16: drawClockNew16(lt, now); break;
    case 17: drawClockNew17(lt, now); break;
    case 18: drawClockNew18(lt, now); break;
    case 19: drawClockNew19(lt, now); break;
    default: drawClockNew7(lt, now); break;
  }
}

static void formatMMSS(uint32_t val, char* out, size_t n, bool withTenths) {
  if (withTenths) {
    // 调用方传毫秒：mm:ss.d（≥ 1 小时显示 H:MM:SS）
    if (val >= 3600000UL) {
      const uint32_t s = val / 1000UL;
      snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600UL), (unsigned long)((s % 3600UL) / 60UL),
               (unsigned long)(s % 60UL));
    } else {
      snprintf(out, n, "%02lu:%02lu.%lu", (unsigned long)((val / 1000UL) / 60UL),
               (unsigned long)((val / 1000UL) % 60UL), (unsigned long)((val % 1000UL) / 100UL));
    }
  } else if (val >= 3600UL) {
    snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)(val / 3600UL), (unsigned long)((val % 3600UL) / 60UL),
             (unsigned long)(val % 60UL));
  } else {
    snprintf(out, n, "%02lu:%02lu", (unsigned long)(val / 60UL), (unsigned long)(val % 60UL));
  }
}

static const float CLOCK_PI = 3.14159265f;

static uint16_t clockStyleAccent(int style) {
  switch (style) {
    case 1: return C_PURPLE;
    case 2: return C_BLUE;
    case 3: return C_YELLOW;
    case 4: return C_ORANGE;
    case 5: return rgb565(255, 170, 80);
    case 6: return C_CYAN;
    case 7: return rgb565(244, 196, 96);
    case 8: return rgb565(180, 232, 250);
    case 9: return rgb565(236, 110, 50);
    case 10: return rgb565(190, 210, 172);
    case 11: return rgb565(234, 238, 242);
    case 12: return rgb565(234, 238, 242);
    case 13: return rgb565(210, 226, 244);
    case 14: return rgb565(110, 170, 80);
    case 15: return rgb565(120, 242, 54);
    case 16: return rgb565(80, 230, 238);
    case 17: return rgb565(190, 236, 100);
    case 18: return rgb565(230, 232, 234);
    default: return C_CYAN;
  }
}

// Font4 渐变色 ASCII 字符串（逐字符着色；用于流光数字 / 大字秒数）
static void drawAsciiGradient(int x, int y, const char* s, uint16_t c0, uint16_t c1, uint16_t bg) {
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  const int n = (int)strlen(s);
  int cx = x;
  for (int i = 0; i < n; i++) {
    char ch[2] = {s[i], 0};
    const uint16_t c = blend565(c0, c1, (n > 1) ? (uint8_t)(i * 255 / (n - 1)) : 0);
    ui->setTextColor(c, bg);
    ui->drawString(ch, cx, y);
    cx += ui->textWidth(ch);
  }
}

// 7 套时钟表盘共用的顶部日期 / 星期条（v5.8.1：y 3..16，无空顶栏）
static void drawClockDateStrip(const struct tm& lt, uint16_t accent) {
  static const char* WEEKDAYS[7] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
  char dl[24];
  snprintf(dl, sizeof(dl), "%04d-%02d-%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
  const uint16_t bg = backdropColorAt(9);
  drawCn(8, 3, dl, C_DIM, bg);
  drawCn(152, 3, WEEKDAYS[lt.tm_wday], accent, bg, lgfx::textdatum_t::top_right);
  for (int x = 8; x < 152; x += 8) {
    const int w = (x + 8 <= 152) ? 8 : (152 - x);
    ui->fillRect(x, 16, w, 1, blend565(accent, bg, (uint8_t)(60 + (x - 8) * 2)));
  }
}

// 底部信息卡（v5.8.1：y 80..125 高 45px，4 种样式；默认跟随表盘自动变化）
static void drawClockInfoCard(const struct tm& lt, uint16_t accent) {
  char lunar[80], holiday[64];
  buildLunarAndHoliday(lt, lunar, sizeof(lunar), holiday, sizeof(holiday));
  const int variant = (clockInfoStyle == 0) ? (clockStyle % 4) : (clockInfoStyle - 1);
  const char* ltxt = lunar[0] ? lunar : "农历 --";
  const char* htxt = holiday[0] ? holiday : "今日无节假日";
  char fitted[80];
  if (variant == 1) {
    // 样式 1：霓虹胶囊（两枚大胶囊）
    const uint16_t lBg = blend565(C_CYAN, C_BG, 115);
    ui->fillRoundRect(5, 80, 150, 20, 10, lBg);
    ui->drawRoundRect(5, 80, 150, 20, 10, C_CYAN);
    fitUtf8(fitted, sizeof(fitted), ltxt, 22, false);
    drawCn(12, 84, fitted, C_TEXT, lBg);
    const uint16_t hCol = holiday[0] ? C_YELLOW : C_HINT;
    const uint16_t hBg = blend565(hCol, C_BG, 115);
    ui->fillRoundRect(5, 103, 150, 20, 10, hBg);
    ui->drawRoundRect(5, 103, 150, 20, 10, hCol);
    fitUtf8(fitted, sizeof(fitted), htxt, 22, true);
    drawCn(12, 107, fitted, holiday[0] ? C_TEXT : C_DIM, hBg);
  } else if (variant == 2) {
    // 样式 2：翻页贴纸（上下两片 + 中缝铰链）
    ui->fillRoundRect(5, 80, 150, 45, 6, rgb565(22, 30, 58));
    ui->drawRoundRect(5, 80, 150, 45, 6, blend565(accent, C_LINE, 150));
    ui->fillRect(6, 80, 148, 22, rgb565(27, 37, 70));
    ui->fillRect(6, 102, 148, 1, rgb565(8, 12, 24));
    ui->fillCircle(10, 102, 1, rgb565(170, 160, 150));
    ui->fillCircle(150, 102, 1, rgb565(170, 160, 150));
    fitUtf8(fitted, sizeof(fitted), ltxt, 22, false);
    drawCn(12, 85, fitted, lunar[0] ? C_TEXT : C_HINT, rgb565(27, 37, 70));
    fitUtf8(fitted, sizeof(fitted), htxt, 22, true);
    drawCn(12, 108, fitted, holiday[0] ? C_YELLOW : C_HINT, rgb565(22, 30, 58));
  } else if (variant == 3) {
    // 样式 3：极简文字（左侧色条 + 细分隔线，无卡片底）
    const uint16_t bg = backdropColorAt(102);
    ui->fillRoundRect(5, 84, 3, 37, 1, accent);
    fitUtf8(fitted, sizeof(fitted), ltxt, 22, false);
    drawCn(13, 86, fitted, lunar[0] ? C_CYAN : C_HINT, bg);
    ui->fillRect(13, 102, 139, 1, blend565(accent, bg, 90));
    fitUtf8(fitted, sizeof(fitted), htxt, 22, true);
    drawCn(13, 108, fitted, holiday[0] ? C_YELLOW : C_DIM, bg);
  } else {
    // 样式 0：经典卡片（圆角卡片 + 左侧主题色竖条）
    drawCard(5, 80, 150, 45, C_CARD, blend565(accent, C_LINE, 170), 6);
    ui->fillRoundRect(6, 83, 2, 39, 1, accent);
    fitUtf8(fitted, sizeof(fitted), ltxt, 22, false);
    drawCn(12, 86, fitted, lunar[0] ? C_CYAN : C_HINT, C_CARD);
    ui->fillRect(12, 102, 136, 1, rgb565(30, 42, 74));
    fitUtf8(fitted, sizeof(fitted), htxt, 22, true);
    drawCn(12, 108, fitted, holiday[0] ? C_YELLOW : C_HINT, C_CARD);
  }
}

static void drawClockStyleArea(const struct tm& lt, uint32_t now) {
  char hh[4], mm[4], ss[4], hm[8];
  snprintf(hh, sizeof(hh), "%02d", lt.tm_hour);
  snprintf(mm, sizeof(mm), "%02d", lt.tm_min);
  snprintf(ss, sizeof(ss), "%02d", lt.tm_sec);
  snprintf(hm, sizeof(hm), "%02d:%02d", lt.tm_hour, lt.tm_min);

  switch (clockStyle) {
    case 1: {   // 霓虹矩阵：时 / 分 / 秒三张霓虹玻璃卡片 + 呼吸冒号
      const char* vals[3] = {hh, mm, ss};
      const char* labs[3] = {"时", "分", "秒"};
      const uint16_t accents[3] = {C_CYAN, C_PURPLE, C_GREEN};
      for (int i = 0; i < 3; i++) {
        const int x = 5 + i * 53, y = 19, w = 44, h = 50;
        // 卡片投影 + 主体
        ui->fillRoundRect(x + 1, y + 2, w, h, 8, rgb565(5, 8, 18));
        ui->fillRoundRect(x, y, w, h, 8, C_CARD);
        ui->drawRoundRect(x, y, w, h, 8, blend565(accents[i], C_LINE, 130));
        ui->fillRoundRect(x + 6, y + 1, w - 12, 2, 1, accents[i]);
        ui->setFont(&lgfx::fonts::Font4);
        ui->setTextSize(1.0f);
        ui->setTextDatum(lgfx::textdatum_t::middle_center);
        ui->setTextColor(i == 2 ? C_YELLOW : C_TEXT, C_CARD);
        ui->drawString(vals[i], x + w / 2, y + 20);
        drawCn(x + w / 2, y + 39, labs[i], accents[i], C_CARD, lgfx::textdatum_t::middle_center);
      }
      const uint16_t dotCol = ((now / 480UL) & 1U) ? C_CYAN : blend565(C_CYAN, C_CARD, 120);
      ui->fillCircle(54, 36, 1, dotCol);
      ui->fillCircle(54, 45, 1, dotCol);
      ui->fillCircle(107, 36, 1, dotCol);
      ui->fillCircle(107, 45, 1, dotCol);
      break;
    }
    case 2: {   // 经典腕表：左侧圆形腕表 + 右侧数字时间与秒胶囊
      const int cx = 39, cy = 46, r = 25;
      ui->fillCircle(cx, cy, r + 3, C_CARD);
      ui->drawCircle(cx, cy, r + 3, blend565(C_CYAN, C_LINE, 140));
      ui->drawCircle(cx, cy, r + 2, rgb565(30, 40, 74));
      ui->fillCircle(cx, cy, r, rgb565(8, 12, 24));
      ui->drawCircle(cx, cy, r - 1, blend565(C_BLUE, C_LINE, 150));
      for (int i = 0; i < 60; i++) {
        const float a = (float)i * 6.0f * 0.0174533f;
        const float sx = sinf(a), cyv = -cosf(a);
        const bool major = (i % 5 == 0);
        const float r0 = major ? (float)(r - 6) : (float)(r - 3);
        const uint16_t tc = major ? C_TEXT : rgb565(74, 94, 136);
        const int x0 = cx + (int)(sx * r0), y0 = cy + (int)(cyv * r0);
        const int x1 = cx + (int)(sx * (float)(r - 1)), y1 = cy + (int)(cyv * (float)(r - 1));
        ui->drawLine(x0, y0, x1, y1, tc);
        if (major) ui->drawLine(x0 + 1, y0, x1 + 1, y1, tc);
      }
      // 玻璃反光
      ui->drawLine(cx - 14, cy - 7, cx - 7, cy - 14, rgb565(36, 58, 92));
      ui->drawLine(cx - 11, cy - 4, cx - 4, cy - 11, rgb565(28, 48, 80));
      const float secF = (float)lt.tm_sec + (float)(now % 1000UL) / 1000.0f;
      const float hAng = ((float)(lt.tm_hour % 12) + (float)lt.tm_min / 60.0f) * 30.0f * 0.0174533f;
      const float mAng = ((float)lt.tm_min + (float)lt.tm_sec / 60.0f) * 6.0f * 0.0174533f;
      const float sAng = secF * 6.0f * 0.0174533f;
      const int hx = cx + (int)(sinf(hAng) * (float)(r - 11));
      const int hy = cy - (int)(cosf(hAng) * (float)(r - 11));
      ui->drawLine(cx, cy, hx, hy, C_TEXT);
      ui->drawLine(cx + 1, cy, hx + 1, hy, C_TEXT);
      const int mx = cx + (int)(sinf(mAng) * (float)(r - 6));
      const int my = cy - (int)(cosf(mAng) * (float)(r - 6));
      ui->drawLine(cx, cy, mx, my, C_CYAN);
      ui->drawLine(cx + 1, cy, mx + 1, my, C_CYAN);
      const int sx2 = cx + (int)(sinf(sAng) * (float)(r - 4));
      const int sy2 = cy - (int)(cosf(sAng) * (float)(r - 4));
      const int tx2 = cx - (int)(sinf(sAng) * 5.0f);
      const int ty2 = cy + (int)(cosf(sAng) * 5.0f);
      ui->drawLine(tx2, ty2, sx2, sy2, C_RED);
      ui->fillCircle(cx, cy, 2, C_YELLOW);
      ui->fillCircle(cx, cy, 1, C_TEXT);
      // 右侧数字时间 + 秒胶囊
      ui->setFont(&lgfx::fonts::Font4);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_left);
      ui->setTextColor(C_TEXT, backdropColorAt(36));
      ui->drawString(hm, 72, 24);
      drawCard(72, 54, 80, 17, C_CARD, blend565(C_CYAN, C_LINE, 150), 5);
      drawCn(78, 56, "秒", C_HINT, C_CARD);
      ui->setFont(&lgfx::fonts::Font2);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_right);
      ui->setTextColor(C_YELLOW, C_CARD);
      ui->drawString(ss, 146, 63);
      break;
    }
    case 3: {   // 巨幕秒数：左侧时:分 + 发光冒号分隔 + 右侧 2 倍大字秒卡片
      ui->setFont(&lgfx::fonts::Font4);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::top_left);
      ui->setTextColor(C_TEXT, backdropColorAt(36));
      ui->drawString(hm, 8, 23);
      drawCn(8, 52, "时:分", C_HINT, backdropColorAt(58));
      const uint16_t dotCol = ((now / 480UL) & 1U) ? C_CYAN : blend565(C_CYAN, C_BG, 110);
      ui->fillCircle(80, 36, 2, dotCol);
      ui->fillCircle(80, 48, 2, dotCol);
      const uint16_t scol = blend565(C_CYAN, C_YELLOW, (uint8_t)((lt.tm_sec * 255) / 59));
      ui->fillRoundRect(88, 17, 64, 54, 9, C_CARD);
      ui->drawRoundRect(88, 17, 64, 54, 9, blend565(scol, C_LINE, 110));
      ui->setFont(&lgfx::fonts::Font4);
      ui->setTextSize(2.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(scol, C_CARD);
      ui->drawString(ss, 120, 44);
      ui->setTextSize(1.0f);
      break;
    }
    case 4: {   // 翻页时钟：三张翻页卡片 + 中缝翻页扫光 + 闪烁冒号
      const char* vals[3] = {hh, mm, ss};
      const uint16_t card = rgb565(26, 34, 62);
      const uint16_t cardTop = rgb565(35, 46, 84);
      const uint32_t secPhase = now % 1000UL;
      for (int i = 0; i < 3; i++) {
        const int x = 8 + i * 50, y = 19, w = 43, h = 48;
        ui->fillRoundRect(x + 1, y + 2, w, h, 7, rgb565(5, 8, 18));
        ui->fillRoundRect(x, y, w, h, 7, card);
        ui->drawRoundRect(x, y, w, h, 7, blend565(C_ORANGE, C_LINE, 140));
        ui->fillRect(x + 1, y + 1, w - 2, h / 2 - 1, cardTop);
        ui->fillRect(x + 1, y + h / 2 - 1, w - 2, 2, rgb565(8, 12, 24));
        ui->fillCircle(x + 3, y + h / 2, 1, rgb565(160, 150, 140));
        ui->fillCircle(x + w - 3, y + h / 2, 1, rgb565(160, 150, 140));
        ui->setFont(&lgfx::fonts::Font4);
        ui->setTextSize(1.0f);
        ui->setTextDatum(lgfx::textdatum_t::middle_center);
        ui->setTextColor(i == 2 ? C_YELLOW : C_TEXT, (i == 2 && secPhase < 160UL) ? blend565(card, C_YELLOW, 60) : card);
        ui->drawString(vals[i], x + w / 2, y + h / 2 + 1);
        // 翻页动画：每秒前 180ms 有一道翻转高光扫过中缝
        if (secPhase < 180UL) {
          const int fy = y + (int)((float)secPhase / 180.0f * (float)h);
          ui->fillRect(x + 2, fy, w - 4, 1, blend565(C_ORANGE, C_TEXT, 170));
          if (fy + 1 < y + h - 1) ui->fillRect(x + 2, fy + 1, w - 4, 2, rgb565(10, 14, 28));
        }
      }
      const uint16_t dotCol = ((now / 480UL) & 1U) ? C_ORANGE : blend565(C_ORANGE, C_BG, 130);
      ui->fillCircle(54, 37, 2, dotCol);
      ui->fillCircle(54, 51, 2, dotCol);
      ui->fillCircle(104, 37, 2, dotCol);
      ui->fillCircle(104, 51, 2, dotCol);
      break;
    }
    case 5: {   // 辉光管：三只暖橙色辉光管 + 网格阳极 + 灯丝闪烁
      const char* vals[3] = {hh, mm, ss};
      const uint16_t glass = rgb565(20, 10, 14);
      for (int i = 0; i < 3; i++) {
        const int x = 9 + i * 50, y = 19, w = 42, h = 48;
        ui->fillRoundRect(x + 1, y + 2, w, h, 11, rgb565(4, 5, 10));
        ui->fillRoundRect(x, y, w, h, 11, glass);
        ui->drawRoundRect(x, y, w, h, 11, rgb565(150, 74, 38));
        ui->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 9, rgb565(74, 34, 22));
        // 阳极网格
        for (int yy = y + 7; yy <= y + h - 7; yy += 5) {
          ui->fillRect(x + 4, yy, w - 8, 1, rgb565(44, 22, 20));
        }
        // 灯丝辉光 + 数字（按秒轻微闪烁）
        const uint32_t fl = (now / 43UL + (uint32_t)i * 61UL) % 96UL;
        const uint16_t dcol = blend565(rgb565(255, 126, 32), rgb565(255, 236, 168), (uint8_t)(130 + fl));
        ui->setFont(&lgfx::fonts::Font4);
        ui->setTextSize(1.0f);
        ui->setTextDatum(lgfx::textdatum_t::middle_center);
        ui->setTextColor(blend565(glass, rgb565(255, 120, 30), 110), glass);
        ui->drawString(vals[i], x + w / 2 + 1, y + h / 2 + 1);
        ui->setTextColor(dcol, glass);
        ui->drawString(vals[i], x + w / 2, y + h / 2);
        // 玻璃反光
        ui->drawLine(x + 5, y + 6, x + 5, y + 17, rgb565(70, 42, 36));
        ui->fillCircle(x + 6, y + 6, 1, rgb565(120, 80, 60));
      }
      const uint16_t dotCol = ((now / 460UL) & 1U) ? rgb565(255, 174, 80) : rgb565(110, 54, 26);
      ui->fillCircle(54, 37, 2, dotCol);
      ui->fillCircle(54, 51, 2, dotCol);
      ui->fillCircle(104, 37, 2, dotCol);
      ui->fillCircle(104, 51, 2, dotCol);
      break;
    }
    case 6: {   // 世界时钟：左侧本地大时间 + 右侧东京 / 伦敦 / 纽约
      drawCard(4, 19, 78, 53, C_CARD, blend565(C_CYAN, C_LINE, 150), 7);
      drawCn(9, 20, "本地", C_HINT, C_CARD);
      ui->setFont(&lgfx::fonts::Font4);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(C_TEXT, C_CARD);
      ui->drawString(hm, 43, 46);
      const uint16_t dotCol = ((now / 480UL) & 1U) ? C_CYAN : blend565(C_CYAN, C_CARD, 130);
      ui->fillCircle(43 - 9, 61, 1, dotCol);
      drawCn(43, 60, ss, C_YELLOW, C_CARD, lgfx::textdatum_t::top_center);

      drawCard(86, 19, 69, 53, C_CARD, blend565(C_PURPLE, C_LINE, 150), 7);
      static const char* CITIES[3] = {"东京", "伦敦", "纽约"};
      static const int OFFS[3] = {9, 0, -5};
      static const uint16_t CDOT[3] = {rgb565(255, 110, 170), C_CYAN, C_YELLOW};
      const time_t nowT = time(nullptr);
      for (int i = 0; i < 3; i++) {
        int ch = lt.tm_hour, cm = lt.tm_min;
        if (nowT >= 1700000000) {
          time_t ct = nowT + (time_t)OFFS[i] * 3600;
          struct tm ctm;
          gmtime_r(&ct, &ctm);
          ch = ctm.tm_hour;
          cm = ctm.tm_min;
        }
        const int y = 22 + i * 16;
        const uint8_t bl = ((now / 80UL + (uint32_t)i * 3U) & 1U) ? 220 : 150;
        ui->fillCircle(92, y + 6, 2, blend565(C_CARD, CDOT[i], bl));
        char cb[32];
        snprintf(cb, sizeof(cb), "%s %02d:%02d", CITIES[i], ch, cm);
        drawCn(98, y, cb, i == 0 ? C_TEXT : C_DIM, C_CARD);
      }
      break;
    }
    default: {  // 流光极简：渐变 HH:MM:SS + 底部 60 格秒刻度光带
      char hms[16];
      snprintf(hms, sizeof(hms), "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
      const int tw = 14 * 6 + 7 * 2;   // Font4: 数字 14px，冒号 7px
      const int x = (TFT_WIDTH - tw) / 2;
      const int y = 24;
      drawAsciiGradient(x + 1, y + 1, hms, blend565(C_CYAN, C_BG, 70), blend565(rgb565(255, 120, 190), C_BG, 70), backdropColorAt(y + 14));
      drawAsciiGradient(x, y, hms, C_CYAN, rgb565(255, 130, 190), backdropColorAt(y + 14));
      for (int i = 0; i < 60; i++) {
        const int sx = 20 + i * 2;
        uint16_t col;
        if (i < lt.tm_sec) {
          col = blend565(C_CYAN, rgb565(255, 120, 190), (uint8_t)(i * 255 / 59));
        } else if (i == lt.tm_sec) {
          col = ((now / 180UL) & 1U) ? C_TEXT : C_YELLOW;
        } else {
          col = rgb565(26, 36, 64);
        }
        const int h = (i % 5 == 0) ? 8 : 5;
        ui->fillRect(sx, 65 - h, 1, h, col);
      }
      break;
    }
  }
}

static void drawClockPage(uint32_t now) {
  drawBackdrop();
  drawHeader(pageTitleCn(DPAGE_CLOCK), C_BLUE);

  const time_t nowT = time(nullptr);
  if (nowT < 1700000000) {
    drawCard(16, 20, 128, 88, C_CARD, C_LINE, 8);
    // v5.11.2：只有从未校时且 NVS 没有保存时间时才显示等待页；校时过一次后断网 / 重启都由本地时钟继续走时
    drawCn(80, 42, "等待校时...", C_YELLOW, C_CARD, lgfx::textdatum_t::middle_center);
    drawCn(80, 64, "连接 WiFi 自动校时", C_DIM, C_CARD, lgfx::textdatum_t::middle_center);
    drawCn(80, 86, "断网后本地继续走时", C_HINT, C_CARD, lgfx::textdatum_t::middle_center);
    return;
  }
  struct tm lt;
  localtime_r(&nowT, &lt);
  if (clockStyle >= 7) {
    drawClockNewStyle(lt, now);
    return;
  }
  const uint16_t accent = clockStyleAccent(clockStyle);
  drawClockDateStrip(lt, accent);
  drawClockStyleArea(lt, now);
  drawClockInfoCard(lt, accent);
}

// ================= v5.5 时钟工具独立全屏界面（秒表 / 倒计时） =================
// 沿圆弧绘制粗线（用于环形进度）；角度：0 = 右侧，-PI/2 = 顶部，顺时针增加
static void drawThickArc(int cx, int cy, int rOuter, int rInner, float aStart, float aEnd, uint16_t col) {
  if (aEnd <= aStart) return;
  const float step = 0.018f;   // 约 0.5px 弧长（r≈30），连续平滑
  for (float a = aStart; a <= aEnd; a += step) {
    const float ca = cosf(a), sa = sinf(a);
    ui->drawLine(cx + (int)(ca * (float)rInner), cy + (int)(sa * (float)rInner),
                 cx + (int)(ca * (float)rOuter), cy + (int)(sa * (float)rOuter), col);
  }
  const float ca = cosf(aEnd), sa = sinf(aEnd);
  ui->drawLine(cx + (int)(ca * (float)rInner), cy + (int)(sa * (float)rInner),
               cx + (int)(ca * (float)rOuter), cy + (int)(sa * (float)rOuter), col);
}

static void drawClockStopwatchScreen(uint32_t now) {
  if (stopwatchStyle >= 1) {
    drawAstronautDial((uint8_t)stopwatchStyle, false, now);
    return;
  }
  drawBackdrop();
  drawCn(8, 3, "秒表", C_CYAN, backdropColorAt(9));
  drawCn(152, 3, swRunning ? "运行中" : "已暂停", swRunning ? C_GREEN : C_YELLOW, backdropColorAt(9),
         lgfx::textdatum_t::top_right);
  const int cx = 80, cy = 60, rOut = 35, rIn = 32;
  // 外圈 12 个刻度
  for (int i = 0; i < 12; i++) {
    const float a = (float)i * (CLOCK_PI / 6.0f);
    const int x0 = cx + (int)(cosf(a) * 39.0f), y0 = cy + (int)(sinf(a) * 39.0f);
    const int x1 = cx + (int)(cosf(a) * 43.0f), y1 = cy + (int)(sinf(a) * 43.0f);
    ui->drawLine(x0, y0, x1, y1, i == 0 ? C_CYAN : rgb565(60, 80, 120));
  }
  // 环形进度：当前分钟内的秒进度
  const float minFrac = (float)(swAccumMs % 60000UL) / 60000.0f;
  drawThickArc(cx, cy, rOut, rIn, 0.0f, 2.0f * CLOCK_PI, rgb565(20, 30, 56));
  const uint16_t arcCol = swRunning ? C_CYAN : blend565(C_CYAN, C_LINE, 130);
  if (minFrac > 0.0005f) {
    const float end = -CLOCK_PI * 0.5f + minFrac * 2.0f * CLOCK_PI;
    drawThickArc(cx, cy, rOut, rIn, -CLOCK_PI * 0.5f, end, arcCol);
    const float mr = ((float)rOut + (float)rIn) * 0.5f;
    ui->fillCircle(cx + (int)(cosf(end) * mr), cy + (int)(sinf(end) * mr), 2, blend565(arcCol, C_TEXT, 190));
  }
  // 大数字：≥1 小时显示 H:MM:SS，否则 MM:SS.d
  if (swAccumMs >= 3600000UL) {
    char ts[20];
    formatMMSS(swAccumMs, ts, sizeof(ts), false);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_center);
    ui->setTextColor(swRunning ? C_TEXT : C_DIM, backdropColorAt(cy));
    ui->drawString(ts, cx, cy);
  } else {
    const uint32_t totalSec = swAccumMs / 1000UL;
    char ms[12], tenths[6];
    snprintf(ms, sizeof(ms), "%02lu:%02lu", (unsigned long)(totalSec / 60UL), (unsigned long)(totalSec % 60UL));
    snprintf(tenths, sizeof(tenths), ".%lu", (unsigned long)((swAccumMs % 1000UL) / 100UL));
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    const int w1 = ui->textWidth(ms);
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextSize(1.0f);
    const int w2 = ui->textWidth(tenths);
    const int startX = cx - (w1 + w2) / 2;
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(swRunning ? C_TEXT : C_DIM, backdropColorAt(cy));
    ui->drawString(ms, startX, cy - 13);
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(swRunning ? C_YELLOW : C_DIM, backdropColorAt(cy));
    ui->drawString(tenths, startX + w1 + 1, cy - 5);
  }
  // 底部细进度条（当前分钟内秒进度，纯装饰）
  drawBar(50, 111, 60, 3, (int)(minFrac * 100.0f), swRunning ? C_CYAN : C_LINE, rgb565(24, 34, 60));
}

static void drawClockCountdownScreen(uint32_t now) {
  if (countdownStyle >= 4) {
    drawAstronautDial((uint8_t)(countdownStyle - 3), true, now);
    return;
  }
  drawBackdrop();
  const bool finished = (cdRemainMs == 0);
  const uint32_t totalMs = (uint32_t)cdSetSec * 1000UL;
  float frac = totalMs ? (float)cdRemainMs / (float)totalMs : 0.0f;
  if (frac < 0.0f) frac = 0.0f;
  if (frac > 1.0f) frac = 1.0f;
  const uint32_t remSec = (cdRemainMs + 999UL) / 1000UL;
  const bool urgent = cdRunning && remSec <= 10;
  const uint16_t topBg = backdropColorAt(9);

  // 顶栏：左=倒计时样式（或报警音效+剩余秒数），右=状态（或“短按停止”）
  if (cdAlarmActive) {
    const uint32_t elapsed = (uint32_t)(now - cdAlarmStartedAt);
    const uint32_t left = (elapsed >= CD_ALARM_MAX_MS) ? 0 : ((CD_ALARM_MAX_MS - elapsed + 999UL) / 1000UL);
    char lb[48];
    snprintf(lb, sizeof(lb), "%s %lus", alarmSoundNameCn(alarmSound), (unsigned long)left);
    const bool blink = ((now / 220UL) & 1U) != 0U;
    drawCn(8, 3, lb, blink ? C_RED : C_YELLOW, topBg);
    drawCn(152, 3, "短按停止", C_TEXT, topBg, lgfx::textdatum_t::top_right);
  } else {
    char lb[32];
    fitUtf8(lb, sizeof(lb), countdownStyleNameCn(countdownStyle), 10, true);
    drawCn(8, 3, lb, C_CYAN, topBg);
    const char* st = finished ? "时间到" : (cdRunning ? (urgent ? "最后冲刺" : "运行中") : "已暂停");
    uint16_t stc = finished ? C_RED : (cdRunning ? (urgent ? C_RED : C_GREEN) : C_YELLOW);
    if (finished) stc = ((now / 220UL) & 1U) ? C_RED : C_YELLOW;
    drawCn(152, 3, st, stc, topBg, lgfx::textdatum_t::top_right);
  }

  char ts[16];
  formatMMSS(remSec, ts, sizeof(ts), false);
  const uint16_t tcol = finished ? (((now / 220UL) & 1U) ? C_RED : rgb565(120, 50, 60))
                                 : (cdAlarmActive ? (((now / 180UL) & 1U) ? C_TEXT : C_RED)
                                  : (cdRunning ? (urgent ? C_RED : C_TEXT) : C_YELLOW));

  if (countdownStyle == 1) {
    // ===== 样式 1：霓虹光环（多重旋转弧 + 进度环 + 轨道粒子 + 中央大数字） =====
    const int cx = 80, cy = 67, rOut = 44, rIn = 40;
    uint16_t arcCol = (frac > 0.5f) ? C_GREEN : ((frac > 0.2f) ? C_YELLOW : C_RED);
    if (cdAlarmActive || finished) arcCol = ((now / 180UL) & 1U) ? C_RED : C_YELLOW;
    else if (!cdRunning) arcCol = blend565(arcCol, C_LINE, 110);
    drawThickArc(cx, cy, rOut, rIn, 0.0f, 2.0f * CLOCK_PI, rgb565(20, 30, 56));
    if (frac > 0.0005f) {
      const float end = -CLOCK_PI * 0.5f + frac * 2.0f * CLOCK_PI;
      drawThickArc(cx, cy, rOut, rIn, -CLOCK_PI * 0.5f, end, arcCol);
      const float mr = ((float)rOut + (float)rIn) * 0.5f;
      ui->fillCircle(cx + (int)(cosf(end) * mr), cy + (int)(sinf(end) * mr), 2, blend565(arcCol, C_TEXT, 190));
    }
    if (cdAlarmActive && ((now / 160UL) & 1U)) ui->drawCircle(cx, cy, 47, C_RED);
    // 旋转弧段（内圈双向旋转）
    const float rot = (float)now * (urgent || cdAlarmActive ? 0.0042f : 0.0022f);
    const uint16_t rc[3] = {C_CYAN, C_PURPLE, rgb565(255, 130, 190)};
    for (int k = 0; k < 3; k++) {
      const float a0 = rot * ((k & 1) ? -1.0f : 1.0f) + (float)k * 2.094395f;
      drawThickArc(cx, cy, 35, 32, a0, a0 + 0.95f, rc[k]);
    }
    // 轨道粒子
    for (int i = 0; i < 5; i++) {
      const float a = -rot * 1.4f + (float)i * 1.256637f + 0.4f;
      const int px = cx + (int)(cosf(a) * 38.0f);
      const int py = cy + (int)(sinf(a) * 38.0f);
      ui->fillCircle(px, py, (i == 0) ? 2 : 1, (i & 1) ? C_YELLOW : C_CYAN);
    }
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_center);
    ui->setTextColor(tcol, backdropColorAt(cy));
    ui->drawString(ts, cx, cy - 2);
    char tot[20];
    formatMMSS(cdSetSec, tot, sizeof(tot), false);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(C_HINT, backdropColorAt(98));
    char foot[28];
    snprintf(foot, sizeof(foot), "TOTAL %s", tot);
    ui->drawString(foot, cx, 88);
    return;
  }

  if (countdownStyle == 2) {
    // ===== 样式 2：翻页大字（四张翻页卡片 MM:SS；≥1 小时用宽卡片 H:MM:SS） =====
    const uint32_t secPhase = now % 1000UL;
    const uint16_t card = rgb565(26, 34, 62);
    const uint16_t cardTop = rgb565(35, 46, 84);
    const uint16_t accent = (cdAlarmActive || finished) ? (((now / 220UL) & 1U) ? C_RED : C_YELLOW)
                                                        : (urgent ? C_RED : C_ORANGE);
    if (cdSetSec >= 3600 || remSec >= 3600) {
      const int x = 6, y = 38, w = 148, h = 50;
      ui->fillRoundRect(x + 1, y + 2, w, h, 7, rgb565(5, 8, 18));
      ui->fillRoundRect(x, y, w, h, 7, card);
      ui->drawRoundRect(x, y, w, h, 7, accent);
      ui->fillRect(x + 1, y + 1, w - 2, h / 2 - 1, cardTop);
      ui->fillRect(x + 1, y + h / 2 - 1, w - 2, 2, rgb565(8, 12, 24));
      ui->fillCircle(x + 4, y + h / 2, 1, rgb565(160, 150, 140));
      ui->fillCircle(x + w - 4, y + h / 2, 1, rgb565(160, 150, 140));
      char hs[12];
      snprintf(hs, sizeof(hs), "%lu:%02lu:%02lu", (unsigned long)(remSec / 3600UL),
               (unsigned long)((remSec % 3600UL) / 60UL), (unsigned long)(remSec % 60UL));
      ui->setFont(&lgfx::fonts::Font4);
      ui->setTextSize(1.0f);
      ui->setTextDatum(lgfx::textdatum_t::middle_center);
      ui->setTextColor(tcol, card);
      ui->drawString(hs, 80, y + h / 2 + 1);
      if (secPhase < 180UL) {
        const int fy = y + (int)((float)secPhase / 180.0f * (float)h);
        ui->fillRect(x + 2, fy, w - 4, 1, blend565(accent, C_TEXT, 170));
      }
    } else {
      const uint32_t mm = remSec / 60UL, ss = remSec % 60UL;
      char digits[4] = {(char)('0' + (mm / 10) % 10), (char)('0' + mm % 10),
                        (char)('0' + (ss / 10) % 10), (char)('0' + ss % 10)};
      const int xs[4] = {8, 40, 88, 120};
      for (int k = 0; k < 4; k++) {
        const int x = xs[k], y = 34, w = 28, h = 52;
        ui->fillRoundRect(x + 1, y + 2, w, h, 6, rgb565(5, 8, 18));
        ui->fillRoundRect(x, y, w, h, 6, card);
        ui->drawRoundRect(x, y, w, h, 6, accent);
        ui->fillRect(x + 1, y + 1, w - 2, h / 2 - 1, cardTop);
        ui->fillRect(x + 1, y + h / 2 - 1, w - 2, 2, rgb565(8, 12, 24));
        ui->fillCircle(x + 3, y + h / 2, 1, rgb565(160, 150, 140));
        ui->fillCircle(x + w - 3, y + h / 2, 1, rgb565(160, 150, 140));
        const uint16_t bgc = (k >= 2 && secPhase < 150UL) ? blend565(card, accent, 55) : card;
        char dc[2] = {digits[k], 0};
        ui->setFont(&lgfx::fonts::Font4);
        ui->setTextSize(1.0f);
        ui->setTextDatum(lgfx::textdatum_t::middle_center);
        ui->setTextColor(k >= 2 ? (urgent ? C_YELLOW : C_TEXT) : C_TEXT, bgc);
        ui->drawString(dc, x + w / 2, y + h / 2 + 1);
        if (k >= 2 && secPhase < 160UL) {
          const int fy = y + (int)((float)secPhase / 160.0f * (float)h);
          ui->fillRect(x + 2, fy, w - 4, 1, blend565(accent, C_TEXT, 170));
          if (fy + 1 < y + h - 1) ui->fillRect(x + 2, fy + 1, w - 4, 2, rgb565(10, 14, 28));
        }
      }
      const uint16_t dotCol = ((now / 480UL) & 1U) ? accent : blend565(accent, C_BG, 140);
      ui->fillCircle(78, 51, 2, dotCol);
      ui->fillCircle(78, 69, 2, dotCol);
    }
    char tot[20];
    formatMMSS(cdSetSec, tot, sizeof(tot), false);
    char foot[32];
    snprintf(foot, sizeof(foot), "总时长 %s", tot);
    drawCn(80, 94, foot, C_HINT, backdropColorAt(100), lgfx::textdatum_t::top_center);
    return;
  }

  if (countdownStyle == 3) {
    // ===== 样式 3：心跳警报（心电网格 + 滚动 ECG 波形 + 呼吸心形 + 大数字） =====
    const uint16_t bg = rgb565(3, 10, 14);
    for (int y = 18; y < TFT_HEIGHT; y += 12) ui->fillRect(0, y, TFT_WIDTH, 1, rgb565(8, 26, 28));
    for (int x = 0; x < TFT_WIDTH; x += 16) ui->fillRect(x, 18, 1, TFT_HEIGHT - 18, rgb565(8, 26, 28));
    const float speed = (urgent || cdAlarmActive) ? 92.0f : 58.0f;
    const float scroll = (float)now * 0.001f * speed;
    const int baseY = 47;
    uint16_t wcol = (cdAlarmActive || finished) ? (((now / 160UL) & 1U) ? C_RED : C_YELLOW)
                                                : (urgent ? C_RED : C_GREEN);
    if (!cdRunning && !finished && !cdAlarmActive) wcol = blend565(wcol, C_BG, 100);
    for (int x = 0; x < TFT_WIDTH; x++) {
      const float p = fmodf(((float)x + scroll) / 44.0f, 1.0f);
      const int v = (int)(ecgWaveAt(p) * 0.72f);
      const int y = baseY - v;
      if (y < 18 || y > 62) continue;
      ui->drawPixel(x, y, wcol);
      ui->drawPixel(x, y + 1, blend565(bg, wcol, 150));
      ui->drawPixel(x, y - 1, blend565(bg, wcol, 80));
    }
    // 心跳心形（随节拍脉动）
    const float beat = fmodf((float)now * 0.001f * (urgent || cdAlarmActive ? 1.9f : 1.15f), 1.0f);
    const bool pulse = beat < 0.16f;
    const uint16_t hc = pulse ? rgb565(255, 110, 130) : rgb565(130, 44, 58);
    const int hx = 17, hy = 76;
    ui->fillCircle(hx - 3, hy, 3, hc);
    ui->fillCircle(hx + 3, hy, 3, hc);
    for (int dy = 0; dy < 5; dy++) {
      const int half = 4 - dy;
      ui->fillRect(hx - half, hy + 2 + dy, half * 2 + 1, 1, hc);
    }
    // 剩余大数字
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(tcol, backdropColorAt(80));
    ui->drawString(ts, 92, 70);
    // 底部进度条 + 总时长
    char tot[20], foot[32];
    formatMMSS(cdSetSec, tot, sizeof(tot), false);
    snprintf(foot, sizeof(foot), "总时长 %s", tot);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(C_HINT, backdropColorAt(120));
    ui->drawString(foot, 80, 104);
    drawBar(20, 114, 120, 4, (int)(frac * 100.0f), cdAlarmActive ? C_RED : (urgent ? C_RED : C_CYAN), C_PANEL2);
    return;
  }

  // ===== 样式 0（默认）：经典沙漏（环形进度 + 漏斗沙粒下落 + 底部大数字） =====
  const int cx = 80, cy = 51, rOut = 32, rIn = 27;
  uint16_t arcCol = (frac > 0.5f) ? C_GREEN : ((frac > 0.2f) ? C_YELLOW : C_RED);
  if (cdAlarmActive || finished) arcCol = ((now / 180UL) & 1U) ? C_RED : C_YELLOW;
  else if (!cdRunning) arcCol = blend565(arcCol, C_LINE, 110);

  drawThickArc(cx, cy, rOut, rIn, 0.0f, 2.0f * CLOCK_PI, rgb565(20, 30, 56));
  if (frac > 0.0005f) {
    const float end = -CLOCK_PI * 0.5f + frac * 2.0f * CLOCK_PI;
    drawThickArc(cx, cy, rOut, rIn, -CLOCK_PI * 0.5f, end, arcCol);
    const float mr = ((float)rOut + (float)rIn) * 0.5f;
    ui->fillCircle(cx + (int)(cosf(end) * mr), cy + (int)(sinf(end) * mr), 2, blend565(arcCol, C_TEXT, 190));
  }
  if (finished && ((now / 200UL) & 1U)) ui->drawCircle(cx, cy, 37, C_RED);
  if (cdAlarmActive && ((now / 150UL) & 1U)) ui->drawCircle(cx, cy, 37, C_YELLOW);

  // 漏斗内部深色底
  ui->fillTriangle(65, 40, 95, 40, 80, 61, rgb565(10, 18, 34));
  ui->fillRect(78, 61, 4, 6, rgb565(10, 18, 34));
  ui->fillRect(79, 67, 2, 8, rgb565(10, 18, 34));
  // 沙子（按剩余比例填充漏斗）
  const uint16_t sandCol = cdRunning ? rgb565(255, 196, 96) : blend565(rgb565(255, 196, 96), C_BG, 90);
  if (frac > 0.008f) {
    int surfaceY = 61 - (int)(frac * 21.0f);
    if (surfaceY < 40) surfaceY = 40;
    for (int y = surfaceY; y < 61; y++) {
      const int half = (int)(15.0f * (61.0f - (float)y) / 21.0f);
      if (half < 1) continue;
      ui->fillRect(80 - half + 1, y, 2 * half - 1, 1,
                   (y == surfaceY) ? blend565(sandCol, C_TEXT, 110) : sandCol);
    }
    ui->fillRect(78, 61, 4, 6, sandCol);
    ui->fillRect(79, 67, 2, 6, blend565(sandCol, C_BG, 70));
  }
  // 漏斗玻璃轮廓
  const uint16_t glass = finished ? blend565(C_CYAN, C_LINE, 120) : C_CYAN;
  ui->fillRoundRect(61, 37, 38, 3, 1, glass);
  ui->drawLine(63, 40, 77, 61, glass);
  ui->drawLine(64, 40, 78, 61, blend565(glass, C_BG, 110));
  ui->drawLine(97, 40, 83, 61, glass);
  ui->drawLine(96, 40, 82, 61, blend565(glass, C_BG, 110));
  ui->drawLine(77, 61, 77, 67, glass);
  ui->drawLine(83, 61, 83, 67, glass);
  ui->drawLine(79, 67, 79, 75, glass);
  ui->drawLine(81, 67, 81, 75, glass);
  ui->drawLine(67, 42, 75, 56, blend565(C_TEXT, C_CYAN, 160));
  // 下落的沙粒
  if (cdRunning && frac > 0.006f) {
    for (int k = 0; k < 3; k++) {
      const float ph = fmodf((float)now * 0.0036f + (float)k * 0.33f, 1.0f);
      const int py = 67 + (int)(ph * 9.0f);
      const int px = 80 + ((k == 1) ? 1 : -1);
      ui->drawPixel(px, py, sandCol);
    }
  }
  // 底部大数字
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(tcol, backdropColorAt(102));
  ui->drawString(ts, 80, 92);
}

// 进入 / 退出时钟工具界面（由时钟快捷设置调用；长按退回时钟表盘）
void clockEnterTool(int view) {
  if (view != 1 && view != 2) return;
  displaySetPage((int)DPAGE_CLOCK, true, true);
  clockToolView = (uint8_t)view;
  uiMode = UI_NORMAL;
  quickMenuMode = false;
  if (view == 1) {
    if (!swRunning) clockToggleStopwatch();
  } else {
    if (!cdRunning) clockToggleCountdown();
  }
  disp.dirty = true;
  disp.lastDraw = 0;
  disp.lastSwitch = millis();
}

void clockExitTool() {
  if (!clockToolView) return;
  clockToolView = 0;
  disp.dirty = true;
  disp.lastDraw = 0;
  disp.lastSwitch = millis();
}

void clockToolShortPress() {
  if (clockToolView == 1) {
    clockToggleStopwatch();
  } else if (clockToolView == 2) {
    clockToggleCountdown();
  }
  disp.dirty = true;
  disp.lastDraw = 0;
}

// ================= v5.12.0 第 10 页：终端（PC 键盘输入 + 设备屏幕输出） =================
// 顶栏 14px（标题「终端」+ LIVE/UPn 滚动指示 + 行数）；正文 8 行 × 14px（12px 中文字体，26 列 ≈ 156px）。
static void drawTermPage(uint32_t now) {
  (void)now;
  const uint16_t bg  = rgb565(6, 9, 18);
  const uint16_t hdr = rgb565(13, 20, 38);
  const uint16_t sep = rgb565(28, 42, 72);
  const uint16_t lineCol[TERM_KIND_COUNT] = {
    rgb565(228, 236, 250),   // 0 普通输出
    C_CYAN,                  // 1 命令回显
    C_RED,                   // 2 错误输出
    rgb565(132, 148, 182),   // 3 系统提示
    C_GREEN,                 // 4 成功
    C_YELLOW                 // 5 警告
  };
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRect(0, 0, TFT_WIDTH, 14, hdr);
  ui->fillRect(0, 13, TFT_WIDTH, 1, sep);
  // 左侧绿色竖条 + 标题
  ui->fillRoundRect(3, 3, 2, 8, 1, C_GREEN);
  drawCn(9, 0, "终端", C_GREEN, hdr);
  // 右侧：行数 + 跟随 / 历史滚动状态
  if (termCount > 0) {
    char cb[16];
    snprintf(cb, sizeof(cb), "%u/%u", (unsigned)termCount, (unsigned)TERM_CAP);
    drawPxF(120, 3, cb, C_HINT, hdr, 1.0f, lgfx::textdatum_t::top_right);
  }
  char sb[16];
  const bool live = (termScroll == 0);
  if (live) strlcpy(sb, "LIVE", sizeof(sb));
  else snprintf(sb, sizeof(sb), "UP%u", (unsigned)termScroll);
  drawPxF(155, 3, sb, live ? C_GREEN : C_YELLOW, hdr, 1.0f, lgfx::textdatum_t::top_right);

  if (termCount == 0) {
    // 空屏引导
    drawCn(8, 24, "等待电脑终端输出…", C_TEXT, bg);
    drawCn(8, 44, "在电脑运行 pc-term.py", C_CYAN, bg);
    drawCn(8, 66, "编码器旋转翻历史", C_HINT, bg);
    drawCn(8, 84, "单击编码器回到最新", C_HINT, bg);
    return;
  }

  const int maxScroll = (termCount > TERM_VISIBLE) ? (int)(termCount - TERM_VISIBLE) : 0;
  int sc = (int)termScroll;
  if (sc > maxScroll) sc = maxScroll;
  int start = (int)termCount - (int)TERM_VISIBLE - sc;
  if (start < 0) start = 0;
  const int oldest = ((int)termHead + (int)TERM_CAP - (int)termCount) % (int)TERM_CAP;
  for (int r = 0; r < (int)TERM_VISIBLE; r++) {
    const int logical = start + r;
    if (logical >= (int)termCount) break;
    const int idx = (oldest + logical) % (int)TERM_CAP;
    char out[TERM_LINE_LEN];
    fitUtf8(out, sizeof(out), termLines[idx], (int)TERM_COLS, false);
    const uint8_t k = (termKinds[idx] < TERM_KIND_COUNT) ? termKinds[idx] : 0;
    drawCn(2, 15 + r * 14, out, lineCol[k], bg);
  }
}

void drawCurrentPage(uint32_t now) {
  switch (disp.page) {
    case DPAGE_PC:      drawPcPage(now); break;
    case DPAGE_WEATHER: drawWeatherPage(now); break;
    case DPAGE_ANIM:    drawAnimPage(now); return;
    case DPAGE_NET:     drawNetPage(now); break;
    case DPAGE_GAME:    drawGamePage(now); break;
    case DPAGE_MUSIC:   drawMusicPage(now); break;
    case DPAGE_RADIO:   drawRadioPage(now); break;
    case DPAGE_TERM:    drawTermPage(now); break;
    case DPAGE_CLOCK:
      if (clockToolView == 1) drawClockStopwatchScreen(now);
      else if (clockToolView == 2) drawClockCountdownScreen(now);
      else drawClockPage(now);
      break;
    case DPAGE_STATUS:
    default:            drawStatusPage(now); break;
  }
  drawOverlayToast(now);
  uiPush();
}

// ================= v5.0 屏幕系统菜单 =================
// 操作逻辑：长按编码器按键进入；旋转移动光标 / 调节数值；短按确认；长按返回 / 取消。
enum MenuItem : uint8_t {
  MI_PAGE = 0,    // 显示页面（子页面选择 5 页）
  MI_SECOND,      // v5.10.3：副屏常驻显示（跟随主屏 / 指定页面）
  MI_AUTO,        // 自动轮播 开/关
  MI_BRIGHT,      // 背光亮度（0..100，编辑模式）
  MI_WIFI,        // WiFi 开关
  MI_WEATHER,     // 在线天气 开/关
  MI_WXSTYLE,     // v5.8：天气页面样式（短按循环 4 种）
  MI_REFRESH,     // 立即刷新天气
  MI_BOOTANIM,    // 开机动画 开/关
  MI_SOUND,       // 按键声音 开/关
  MI_LED,         // LED 指示灯 开/关
  MI_RGBMODE,     // v5.10.6：板载 RGB 灯效（熄灭 / 常亮 / 呼吸 / 呼吸换色 / 闪烁 / 彩虹 / 彩色闪烁）
  MI_RGBMUSIC,    // v5.10.6：RGB 灯跟随音乐律动 开/关
  MI_RGBBRIGHT,   // v5.10.6：RGB 亮度（0..100，编辑模式）
  MI_RGBCOLOR,    // v5.10.6：RGB 颜色（预设色循环）
  MI_ANIM,        // v5.3：内置动画预设（短按循环切换 5 个内置动画）
  MI_CLOCKSTYLE,  // v5.4：时钟样式（短按循环 4 种）
  MI_CLOCKBEEP,   // v5.4：计时蜂鸣 开/关
  MI_STOPWATCH,   // v5.4：秒表 开始/暂停
  MI_STOPRST,     // v5.4：秒表归零
  MI_COUNTDOWN,   // v5.5：进入倒计时独立全屏界面（运行中）
  MI_CDSET,       // v5.4/v5.8.1：倒计时时长（分:秒，编辑模式）
  MI_CDRST,       // v5.8.1：清空 / 重置倒计时
  MI_CDSTYLE,     // v5.8.1：倒计时动画样式（4 种 + 3 种宇航员表盘）
  MI_SWSTYLE,     // v5.10.3：秒表表盘（经典秒表 + 3 种宇航员表盘）
  MI_ALARMSTYLE,  // v5.8.1：结束报警音效（6 种）
  MI_ALARM,       // v5.8.1：倒计时结束报警开关（独立于计时蜂鸣）
  MI_CLOCKINFO,   // v5.8.1：农历 / 节假日日历样式（5 种）
  MI_MUSICSTYLE,  // v5.5：音乐播放器样式（短按循环切换）
  MI_PCSTYLE,     // v5.10.0：电脑状态页面样式（短按循环切换 4 种）
  MI_NETSTYLE,    // v5.10.0：网络信息页面样式（短按循环切换 4 种）
  MI_RADIOTOGGLE, // v5.11.0：电台开关（播放 / 停止）
  MI_RADIOPREV,   // v5.11.0：上一电台（按电台表循环）
  MI_RADIONEXT,   // v5.11.0：下一电台（按电台表循环）
  MI_RADIOREGION, // v5.11.3：电台地区（短按循环 32 个地区，自动调到新地区最接近当前频率的电台）
  MI_RADIOSTYLE,  // v5.11.0：电台主题界面（短按循环 4 种）
  MI_RADIOVOL,    // v5.11.0：电脑音量（v5.11.3 起 = 电脑系统输出音量 / 默认播放设备主音量）0..100（编辑模式）
  MI_CLEARANIM,   // 清除自定义动画
  MI_FACTORY,     // 恢复出厂设置（确认框）
  MI_EXIT,        // 退出菜单
  MI_COUNT
};
// v5.5：快捷设置专用的“全部设置”入口（不属于完整菜单列表，因此不参与 MI_COUNT）
const uint8_t MI_MORE = 255;
static const int MENU_VISIBLE = 6;
static const int MENU_ROW_H = 15;

// v5.10.0：完整设置菜单不再包含秒表 / 倒计时这两个独立模块的运行项
// （它们已迁移到时钟页长按打开的“时钟中心”模块卡片，不再作为设置条目出现）。
static const uint8_t FULL_MENU_ITEMS[] = {
  MI_PAGE, MI_SECOND, MI_AUTO, MI_BRIGHT, MI_WIFI, MI_WEATHER, MI_WXSTYLE, MI_REFRESH, MI_BOOTANIM,
  MI_SOUND, MI_LED, MI_RGBMODE, MI_RGBMUSIC, MI_RGBBRIGHT, MI_RGBCOLOR, MI_ANIM, MI_CLOCKSTYLE, MI_CLOCKBEEP, MI_CDSET, MI_CDSTYLE, MI_SWSTYLE, MI_ALARMSTYLE,
  MI_ALARM, MI_CLOCKINFO, MI_MUSICSTYLE, MI_PCSTYLE, MI_NETSTYLE, MI_RADIOTOGGLE, MI_RADIOPREV, MI_RADIONEXT, MI_RADIOREGION, MI_RADIOSTYLE, MI_RADIOVOL,
  MI_CLEARANIM, MI_FACTORY, MI_EXIT
};
static const int FULL_MENU_COUNT = (int)(sizeof(FULL_MENU_ITEMS) / sizeof(FULL_MENU_ITEMS[0]));
static int menuFindItem(int itemId) {
  for (int i = 0; i < FULL_MENU_COUNT; i++) {
    if ((int)FULL_MENU_ITEMS[i] == itemId) return i;
  }
  return 0;
}
static int menuSelCount() { return quickMenuMode ? (int)quickCount : FULL_MENU_COUNT; }
static int menuSelItemId(int sel) {
  if (quickMenuMode) return (sel >= 0 && sel < (int)quickCount) ? (int)quickItems[sel] : (int)MI_EXIT;
  return (sel >= 0 && sel < FULL_MENU_COUNT) ? (int)FULL_MENU_ITEMS[sel] : (int)MI_EXIT;
}

static const char* menuLabel(int i) {
  switch (i) {
    case MI_PAGE:      return "显示页面";
    case MI_SECOND:    return "副屏常驻";
    case MI_AUTO:      return "自动轮播";
    case MI_BRIGHT:    return "背光亮度";
    case MI_WIFI:      return "WiFi 开关";
    case MI_WEATHER:   return "在线天气";
    case MI_WXSTYLE:   return "天气样式";
    case MI_REFRESH:   return "立即刷新天气";
    case MI_BOOTANIM:  return "开机动画";
    case MI_SOUND:     return "按键声音";
    case MI_LED:       return "LED 指示灯";
    case MI_RGBMODE:   return "RGB 灯效";
    case MI_RGBMUSIC:  return "RGB 音乐律动";
    case MI_RGBBRIGHT: return "RGB 亮度";
    case MI_RGBCOLOR:  return "RGB 颜色";
    case MI_ANIM:      return "动态屏保";
    case MI_CLOCKSTYLE: return "表盘样式";
    case MI_CLOCKBEEP:  return "计时蜂鸣";
    case MI_STOPWATCH:  return "秒表";
    case MI_STOPRST:    return "秒表归零";
    case MI_COUNTDOWN:  return "倒计时";
    case MI_CDSET:      return "倒计时时长";
    case MI_CDRST:      return "清空倒计时";
    case MI_CDSTYLE:    return "倒计时动画";
    case MI_SWSTYLE:    return "秒表表盘";
    case MI_ALARMSTYLE: return "报警音效";
    case MI_ALARM:      return "结束报警";
    case MI_CLOCKINFO:  return "日历样式";
    case MI_MUSICSTYLE: return "播放器样式";
    case MI_PCSTYLE:    return "电脑页面样式";
    case MI_NETSTYLE:   return "网络页面样式";
    case MI_RADIOTOGGLE: return "电台开关";
    case MI_RADIOPREV:   return "上一电台";
    case MI_RADIONEXT:   return "下一电台";
    case MI_RADIOREGION: return "电台地区";
    case MI_RADIOSTYLE:  return "电台主题";
    case MI_RADIOVOL:    return "电脑音量";
    case MI_CLEARANIM: return "清除自定义动画";
    case MI_FACTORY:   return "恢复出厂设置";
    case MI_MORE:      return "全部设置";
    case MI_EXIT:      return "退出";
    default:           return "";
  }
}

// 保持光标在 0..当前菜单项数-1 内，并调整滚动窗口使光标可见（快捷菜单 / 完整菜单共用）
static void menuScrollFix() {
  const int cnt = menuSelCount();
  if (cnt <= 0) return;
  if (menuIndex < 0) menuIndex = cnt - 1;
  if (menuIndex >= cnt) menuIndex = 0;
  if (menuIndex < menuTop) menuTop = menuIndex;
  if (menuIndex >= menuTop + MENU_VISIBLE) menuTop = menuIndex - MENU_VISIBLE + 1;
  if (menuTop < 0) menuTop = 0;
  if (menuTop > cnt - MENU_VISIBLE) menuTop = cnt - MENU_VISIBLE;
  if (menuTop < 0) menuTop = 0;
}

// 主菜单每一项右侧显示的当前值
static void menuItemValue(int idx, char* out, size_t n, uint16_t& col) {
  out[0] = '\0';
  col = C_DIM;
  switch (idx) {
    case MI_PAGE:      strlcpy(out, pageTitleCn((int)disp.page), n); col = C_CYAN; break;
    case MI_SECOND:
      if (secondPage < 0) { strlcpy(out, "跟随主屏", n); col = C_TEAL; }
      else { strlcpy(out, pageTitleCn((int)secondPage), n); col = C_TEAL; }
      break;
    case MI_AUTO:      strlcpy(out, disp.autoRotate ? "开" : "关", n); col = disp.autoRotate ? C_GREEN : C_DIM; break;
    case MI_BRIGHT:    snprintf(out, n, "%d%%", (int)disp.brightness); col = C_CYAN; break;
    case MI_WIFI:      strlcpy(out, wifiOn ? "开" : "关", n); col = wifiOn ? C_GREEN : C_DIM; break;
    case MI_WEATHER:   strlcpy(out, wxOn ? "开" : "关", n); col = wxOn ? C_GREEN : C_DIM; break;
    case MI_WXSTYLE:   strlcpy(out, weatherStyleShortCn(weatherStyle), n); col = weatherStyleAccent(weatherStyle); break;
    case MI_REFRESH:   strlcpy(out, "执行", n); col = C_DIM; break;
    case MI_BOOTANIM:  strlcpy(out, bootStyleShortCn(bootStyle), n); col = C_CYAN; break;
    case MI_SOUND:     strlcpy(out, keySoundEnabled ? "开" : "关", n); col = keySoundEnabled ? C_GREEN : C_DIM; break;
    case MI_LED:       strlcpy(out, ledEnabled ? "开" : "关", n); col = ledEnabled ? C_GREEN : C_DIM; break;
    case MI_RGBMODE:   strlcpy(out, rgbModeNameCn(rgbMode), n); col = (rgbMode == RGB_OFF || rgbBright == 0) ? C_DIM : C_CYAN; break;
    case MI_RGBMUSIC:  strlcpy(out, rgbMusic ? "开" : "关", n); col = rgbMusic ? C_GREEN : C_DIM; break;
    case MI_RGBBRIGHT: snprintf(out, n, "%d%%", (int)rgbBright); col = C_CYAN; break;
    case MI_RGBCOLOR:  snprintf(out, n, "#%06lX", (unsigned long)(rgbColor & 0xFFFFFFUL)); col = C_CYAN; break;
    case MI_ANIM:
      if (animOfflineSelected()) { strlcpy(out, "离线动图", n); col = C_CYAN; }
      else { strlcpy(out, animPresetShortCn(animPreset), n); col = animPresetAccent(animPreset); }
      break;
    case MI_CLOCKSTYLE: strlcpy(out, clockStyleShortCn(clockStyle), n); col = C_CYAN; break;
    case MI_CLOCKBEEP:  strlcpy(out, clockBeep ? "开" : "关", n); col = clockBeep ? C_GREEN : C_DIM; break;
    case MI_STOPWATCH: {
      if (swAccumMs >= 3600000UL) {
        const uint32_t s = swAccumMs / 1000UL;
        snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600UL), (unsigned long)((s % 3600UL) / 60UL), (unsigned long)(s % 60UL));
      } else {
        formatMMSS(swAccumMs, out, n, true);
      }
      col = swRunning ? C_GREEN : C_DIM;
      break;
    }
    case MI_STOPRST:    strlcpy(out, "执行", n); col = C_DIM; break;
    case MI_COUNTDOWN: {
      char cs[20];
      if (cdAlarmActive) {
        const uint32_t el = (uint32_t)(millis() - cdAlarmStartedAt);
        const uint32_t left = (el >= CD_ALARM_MAX_MS) ? 0UL : ((CD_ALARM_MAX_MS - el + 999UL) / 1000UL);
        snprintf(cs, sizeof(cs), "报警 %lus", (unsigned long)left);
      } else {
        formatMMSS((cdRemainMs + 999UL) / 1000UL, cs, sizeof(cs), false);
      }
      strlcpy(out, cs, n);
      col = cdAlarmActive ? C_RED : (cdRunning ? C_GREEN : (cdFinishedAt ? C_YELLOW : C_DIM));
      break;
    }
    case MI_CDSET:      formatMMSS(cdSetSec, out, n, false); col = C_CYAN; break;
    case MI_CDRST:      strlcpy(out, "执行", n); col = C_DIM; break;
    case MI_CDSTYLE:    strlcpy(out, countdownStyleNameCn(countdownStyle), n); col = C_CYAN; break;
    case MI_SWSTYLE:    strlcpy(out, stopwatchStyleNameCn(stopwatchStyle), n); col = C_CYAN; break;
    case MI_ALARMSTYLE: strlcpy(out, alarmSoundNameCn(alarmSound), n); col = C_YELLOW; break;
    case MI_ALARM:      strlcpy(out, cdAlarmEnabled ? "开" : "关", n); col = cdAlarmEnabled ? C_GREEN : C_DIM; break;
    case MI_CLOCKINFO:  strlcpy(out, clockInfoStyleNameCn(clockInfoStyle), n); col = C_CYAN; break;
    case MI_RADIOTOGGLE:
      if (radioOn) {
        strlcpy(out, radioStateShortCn(), n);
        col = (radioPcState == 2) ? C_GREEN : ((radioPcState == 3) ? C_RED : C_YELLOW);
      } else { strlcpy(out, "已停止", n); col = C_DIM; }
      break;
    case MI_RADIONEXT:  // 右侧显示当前电台频率 / 台名（上下台动作见左侧标题）
    case MI_RADIOPREV: {
      char fb[10], sb[40];
      radioFormatFreq(fb, sizeof(fb));
      snprintf(sb, sizeof(sb), "%s %s", fb, radioStationName());
      strlcpy(out, sb, n);
      col = C_ORANGE;
      break;
    }
    case MI_RADIOREGION: strlcpy(out, RADIO_REGIONS[radioRegion].name, n); col = C_ORANGE; break;
    case MI_RADIOSTYLE: strlcpy(out, radioStyleNameCn(radioStyle), n); col = C_ORANGE; break;
    case MI_RADIOVOL:   snprintf(out, n, "%d%%", (int)radioVolume); col = C_CYAN; break;
    case MI_MUSICSTYLE: strlcpy(out, musicStyleNameCn(musicStyle), n); col = rgb565(255, 130, 190); break;
    case MI_PCSTYLE:    strlcpy(out, pcStyleNameCn(pcStyle), n); col = C_CYAN; break;
    case MI_NETSTYLE:   strlcpy(out, netStyleNameCn(netStyle), n); col = C_TEAL; break;
    case MI_CLEARANIM: strlcpy(out, animHasFrame ? "执行" : "--", n); col = animHasFrame ? C_DIM : C_HINT; break;
    case MI_FACTORY:   strlcpy(out, "执行", n); col = C_ORANGE; break;
    case MI_MORE:      strlcpy(out, "进入", n); col = C_CYAN; break;
    case MI_EXIT:      strlcpy(out, "返回", n); col = C_DIM; break;
    default: break;
  }
}

// 菜单底部：有临时提示时显示提示（黄色），否则显示操作提示
static void drawMenuFooter(uint32_t now) {
  if (menuToast[0] && (int32_t)(menuToastUntil - now) > 0) {
    char tb[56];
    fitUtf8(tb, sizeof(tb), menuToast, 22, true);
    drawHintCenter(tb, C_YELLOW, rgb565(40, 36, 24));
  } else {
    drawHintCenter("短按确认 · 长按返回", C_DIM, C_HEADER);
  }
}

// 主菜单 / 页面专属快捷设置列表（6 行滚动窗口 + 右侧滚动条）
static void drawMenuList(uint32_t now) {
  drawBackdrop();
  const int cnt = menuSelCount();
  const uint16_t accent = quickMenuMode ? pageAccentColor((int)quickPage) : C_PURPLE;
  char idxBuf[10];
  snprintf(idxBuf, sizeof(idxBuf), "%d/%d", menuIndex + 1, cnt);
  drawMenuHeader(quickMenuMode ? pageQuickTitleCn((int)quickPage) : "系统菜单", idxBuf, accent);

  for (int r = 0; r < MENU_VISIBLE; r++) {
    const int idx = menuTop + r;
    if (idx >= cnt) break;
    const int itemId = menuSelItemId(idx);
    const int y = 21 + r * MENU_ROW_H;
    const bool sel = (idx == menuIndex);
    const uint16_t rowBg = sel ? C_MENUSEL : C_BG;
    if (sel) {
      ui->fillRoundRect(4, y - 1, 149, 14, 4, C_MENUSEL);
      ui->drawRoundRect(4, y - 1, 149, 14, 4, blend565(accent, C_MENUSEL, 120));
      ui->fillRoundRect(5, y + 1, 2, 10, 1, accent);
    }
    char lbl[48];
    fitUtf8(lbl, sizeof(lbl), menuLabel(itemId), 16, false);
    drawCn(11, y, lbl, sel ? C_TEXT : C_DIM, rowBg);

    char val[24];
    uint16_t vcol = C_DIM;
    menuItemValue(itemId, val, sizeof(val), vcol);
    if (val[0]) {
      uint16_t showCol = sel ? vcol : (vcol == C_GREEN ? C_GREEN : (vcol == C_ORANGE ? C_ORANGE : C_HINT));
      if (!sel) showCol = blend565(showCol, C_BG, 70);
      drawCn(150, y, val, showCol, rowBg, lgfx::textdatum_t::top_right);
    }
  }

  // 右侧滚动条（圆角细条）
  if (cnt > MENU_VISIBLE) {
    const int trackX = 156, trackY = 21, trackH = 89;
    ui->fillRoundRect(trackX, trackY, 2, trackH, 1, C_LINE);
    const int thumbH = trackH * MENU_VISIBLE / cnt;
    const int maxTop = cnt - MENU_VISIBLE;
    const int thumbY = trackY + (trackH - thumbH) * menuTop / maxTop;
    ui->fillRoundRect(trackX, thumbY, 2, thumbH, 1, accent);
  }

  drawMenuFooter(now);
}

// v5.5：动态屏保选择器（2 列 × 3 行卡片；短按播放并退出 / 长按返回）
// v5.10.11：离线文件存在时追加第 16 张卡片「离线动图」（索引 15），与 15 个内置动画并存切换
static void drawAnimPicker() {
  drawBackdrop();
  const int perPage = 6;   // 2 列 × 3 行
  const int total = (int)ANIM_BUILTIN_COUNT + (animOfflineAvailable() ? 1 : 0);
  const int pages = (total + perPage - 1) / perPage;
  int cur = (int)animPickIdx;
  if (cur < 0) cur = 0;
  if (cur >= total) cur = total - 1;
  const int page = cur / perPage;
  char rb[12];
  snprintf(rb, sizeof(rb), "%d/%d", page + 1, pages);
  drawMenuHeader(pageTitleCn(DPAGE_ANIM), rb, C_GREEN);
  const int first = page * perPage;
  const bool offlineSel = animOfflineSelected();
  for (int slot = 0; slot < perPage; slot++) {
    const int r = first + slot;
    if (r >= total) break;
    const bool isOffline = (r >= (int)ANIM_BUILTIN_COUNT);
    const int col = slot % 2;
    const int row = slot / 2;
    const int x = 4 + col * 78;
    const int y = 22 + row * 30;
    const bool sel = (r == cur);
    const uint16_t acc = isOffline ? C_CYAN : animPresetAccent(r);
    const uint16_t bg = sel ? C_MENUSEL : C_CARD;
    ui->fillRoundRect(x, y, 74, 27, 6, bg);
    ui->drawRoundRect(x, y, 74, 27, 6, sel ? blend565(acc, C_TEXT, 110) : C_LINE);
    if (sel) ui->fillRoundRect(x + 1, y + 2, 2, 23, 1, acc);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::middle_left);
    ui->setTextColor(acc, bg);
    if (isOffline) {
      ui->drawString("GIF", x + 2, y + 14);
      char nm[24];
      fitUtf8(nm, sizeof(nm), "离线动图", 4, false);
      drawCn(x + 21, y + 7, nm, sel ? C_TEXT : C_DIM, bg);
      if (offlineSel && !animHasFrame) ui->fillCircle(x + 68, y + 21, 2, C_GREEN);
    } else {
      char num[4];
      snprintf(num, sizeof(num), "%02d", r + 1);
      ui->drawString(num, x + 5, y + 14);
      char nm[24];
      fitUtf8(nm, sizeof(nm), animPresetShortCn(r), 8, false);
      drawCn(x + 20, y + 7, nm, sel ? C_TEXT : C_DIM, bg);
      if (r == animPreset && !offlineSel && !animHasFrame) ui->fillCircle(x + 68, y + 21, 2, C_GREEN);
    }
  }
  drawHintCenter("旋转翻页 · 短按播放", C_DIM, C_HEADER);
}

static void menuSetToast(const char* msg) {
  fitUtf8(menuToast, sizeof(menuToast), msg, 24, true);
  menuToastUntil = millis() + 1800UL;
  menuNeedsRedraw = true;
}

// 子页面：显示页面选择（v5.11.0 共 9 页，2 列 × 5 行卡片，手柄模式含游戏页）
static void drawMenuPageSelect() {
  drawBackdrop();
  int pages[(int)DPAGE_COUNT];
  int cnt = 0;
  for (int i = 0; i < (int)DPAGE_COUNT; i++) {
    if (pageAllowedForCurrentMode(i)) pages[cnt++] = i;
  }
  int selPos = 0;
  for (int i = 0; i < cnt; i++) {
    if (pages[i] == (int)menuPageIdx) selPos = i;
  }
  char rb[12];
  snprintf(rb, sizeof(rb), "%d/%d", selPos + 1, cnt);
  drawMenuHeader("显示页面", rb, C_PURPLE);

  // 每个页面一个主题色（10 页：新增终端绿色）
  static const uint16_t pageAccent[(int)DPAGE_COUNT] = {C_BLUE, C_CYAN, C_SKY, C_GREEN, C_TEAL, C_ORANGE, rgb565(255, 96, 170), C_YELLOW, C_ORANGE, C_GREEN};
  const int colW = 74;
  for (int r = 0; r < cnt; r++) {
    const int pg = pages[r];
    const int col = r / 5;
    const int row = r % 5;
    const int x = 4 + col * 78;
    const int y = 19 + row * 18;
    const bool sel = (pg == (int)menuPageIdx);
    const uint16_t accent = pageAccent[pg];
    const uint16_t rowBg = sel ? C_MENUSEL : C_CARD;
    ui->fillRoundRect(x, y, colW, 17, 5, rowBg);
    ui->drawRoundRect(x, y, colW, 17, 5, sel ? blend565(accent, C_TEXT, 90) : C_LINE);
    if (sel) ui->fillRoundRect(x + 1, y + 2, 2, 13, 1, accent);
    ui->fillCircle(x + 10, y + 8, 3, accent);
    char lbl[32];
    fitUtf8(lbl, sizeof(lbl), pageTitleCn(pg), 9, false);
    drawCn(x + 17, y + 1, lbl, sel ? C_TEXT : C_DIM, rowBg);
    if (pg == (int)disp.page) {
      ui->fillCircle(x + colW - 6, y + 4, 2, C_GREEN);
    }
  }
  drawHintCenter("短按切换 · 长按返回", C_DIM, C_HEADER);
}

// v5.10.3：副屏常驻选择器（0=跟随主屏镜像，1..8=常驻显示页面 0..7；独立于主屏当前页）
static void drawMenuSecondSelect() {
  drawBackdrop();
  const int cnt = 1 + (int)DPAGE_COUNT;
  const int sel = clampInt((int)menuSecondIdx, 0, cnt - 1);
  char rb[12];
  snprintf(rb, sizeof(rb), "%d/%d", sel + 1, cnt);
  drawMenuHeader("副屏常驻", rb, C_TEAL);
  {
    const int x = 4, y = 21, w = 152, h = 15;
    const bool s = (sel == 0);
    const uint16_t bg = s ? C_MENUSEL : C_CARD;
    ui->fillRoundRect(x, y, w, h, 5, bg);
    ui->drawRoundRect(x, y, w, h, 5, s ? blend565(C_TEAL, C_TEXT, 90) : C_LINE);
    if (s) ui->fillRoundRect(x + 1, y + 2, 2, h - 4, 1, C_TEAL);
    ui->fillCircle(x + 10, y + h / 2, 3, C_TEAL);
    char lbl[32];
    fitUtf8(lbl, sizeof(lbl), "跟随主屏", 16, false);
    drawCn(x + 17, y + 1, lbl, s ? C_TEXT : C_DIM, bg);
    drawCn(x + w - 6, y + 1, "镜像", s ? C_TEAL : C_HINT, bg, lgfx::textdatum_t::top_right);
  }
  static const uint16_t pageAccent[(int)DPAGE_COUNT] = {C_BLUE, C_CYAN, C_SKY, C_GREEN, C_TEAL, C_ORANGE, rgb565(255, 96, 170), C_YELLOW, C_ORANGE, C_GREEN};
  for (int pg = 0; pg < (int)DPAGE_COUNT; pg++) {
    const int opt = pg + 1;
    const int col = pg % 2;
    const int row = pg / 2;
    const int x = 4 + col * 78;
    const int y = 38 + row * 15;
    const int w = 74, h = 14;
    const bool s = (opt == sel);
    const uint16_t accent = pageAccent[pg];
    const uint16_t bg = s ? C_MENUSEL : C_CARD;
    ui->fillRoundRect(x, y, w, h, 5, bg);
    ui->drawRoundRect(x, y, w, h, 5, s ? blend565(accent, C_TEXT, 90) : C_LINE);
    if (s) ui->fillRoundRect(x + 1, y + 2, 2, h - 4, 1, accent);
    ui->fillCircle(x + 10, y + h / 2, 3, accent);
    char lbl[32];
    fitUtf8(lbl, sizeof(lbl), pageTitleCn(pg), 8, false);
    drawCn(x + 17, y + 1, lbl, s ? C_TEXT : C_DIM, bg);
    if (pg == (int)secondPage) ui->fillCircle(x + w - 6, y + 3, 2, C_GREEN);
  }
  drawHintCenter("短按选择 · 长按返回", C_DIM, C_HEADER);
}

// 子页面：编辑（背光亮度 0..100 实时预览 / 倒计时时长 分:秒 双字段）
static void drawMenuEdit() {
  drawBackdrop();
  const bool cdEdit = (editTarget == 1);
  if (cdEdit) {
    drawMenuHeader("倒计时时长", "", C_PURPLE);
    drawCard(12, 26, 136, 54, C_CARD, C_LINE, 6);
    char mb[8], sb[8];
    if (editMinPart >= 100) snprintf(mb, sizeof(mb), "%u", (unsigned)editMinPart);
    else snprintf(mb, sizeof(mb), "%02u", (unsigned)editMinPart);
    snprintf(sb, sizeof(sb), "%02u", (unsigned)editSecPart);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextSize(1.0f);
    const int wm = ui->textWidth(mb);
    const int wc = ui->textWidth(":");
    const int ws = ui->textWidth(sb);
    const int totalW = wm + wc + ws;
    const int x0 = (TFT_WIDTH - totalW) / 2;
    const int y0 = 38;
    // 高亮当前正在编辑的字段
    if (editField == 0) {
      ui->fillRoundRect(x0 - 4, 34, wm + 8, 34, 5, C_CARD_HI);
      ui->drawRoundRect(x0 - 4, 34, wm + 8, 34, 5, C_CYAN);
    } else {
      ui->fillRoundRect(x0 + wm + wc - 4, 34, ws + 8, 34, 5, C_CARD_HI);
      ui->drawRoundRect(x0 + wm + wc - 4, 34, ws + 8, 34, 5, C_YELLOW);
    }
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    const uint16_t mBg = (editField == 0) ? C_CARD_HI : C_CARD;
    const uint16_t sBg = (editField == 1) ? C_CARD_HI : C_CARD;
    ui->setTextColor((editField == 0) ? C_CYAN : C_DIM, mBg);
    ui->drawString(mb, x0, y0);
    ui->setTextColor(C_DIM, C_CARD);
    ui->drawString(":", x0 + wm, y0);
    ui->setTextColor((editField == 1) ? C_YELLOW : C_DIM, sBg);
    ui->drawString(sb, x0 + wm + wc, y0);
    // 字段标签
    drawCn(x0 + wm / 2, 63, "分", (editField == 0) ? C_CYAN : C_HINT, C_CARD, lgfx::textdatum_t::top_center);
    drawCn(x0 + wm + wc + ws / 2, 63, "秒", (editField == 1) ? C_YELLOW : C_HINT, C_CARD, lgfx::textdatum_t::top_center);
    const uint16_t editBg = backdropColorAt(100);
    drawCn(80, 86, (editField == 0) ? "旋转调分 · 短按切到秒" : "旋转调秒 · 短按保存", C_DIM, editBg, lgfx::textdatum_t::top_center);
    drawCn(80, 101, "范围 00:01 ~ 180:00", C_HINT, editBg, lgfx::textdatum_t::top_center);
    drawHintCenter("长按取消", C_DIM, C_HEADER);
    return;
  }
  // v5.10.6：editTarget 0 = 背光亮度，2 = RGB 亮度；v5.11.0：3 = 电台音量（共用同一亮度编辑界面）
  const bool rgbEdit = (editTarget == 2);
  const bool radioEdit = (editTarget == 3);
  drawMenuHeader(radioEdit ? "电脑音量" : (rgbEdit ? "RGB 亮度" : "背光亮度"), "", C_PURPLE);
  drawCard(24, 26, 112, 44, C_CARD, C_LINE, 6);
  char vb[16];
  snprintf(vb, sizeof(vb), "%d%%", editValue);
  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_TEXT, C_CARD);
  ui->drawString(vb, TFT_WIDTH / 2, 48);
  if (rgbEdit) {
    // 左上角显示当前 RGB 颜色色点
    const uint16_t cc = rgb565((uint8_t)((rgbColor >> 16) & 0xFF), (uint8_t)((rgbColor >> 8) & 0xFF), (uint8_t)(rgbColor & 0xFF));
    ui->fillCircle(38, 48, 6, cc);
    ui->drawCircle(38, 48, 6, blend565(cc, C_TEXT, 120));
  }

  const uint16_t editBg = backdropColorAt(100);
  drawBar(18, 78, 124, 9, editValue, editValue < 30 ? C_ORANGE : C_CYAN);
  drawCn(20, 91, "0", C_HINT, editBg);
  drawCn(140, 91, "100", C_HINT, editBg, lgfx::textdatum_t::top_right);
  drawCn(TFT_WIDTH / 2, 101, radioEdit ? "旋转调节电脑音量" : (rgbEdit ? "旋转调节 RGB 亮度" : "旋转调节亮度"), C_DIM, editBg, lgfx::textdatum_t::middle_center);
  drawHintCenter("短按保存 · 长按取消", C_DIM, C_HEADER);
}

// 子页面：恢复出厂设置确认框（默认停在“取消”，防止误触）
static void drawMenuConfirm() {
  drawBackdrop();
  drawMenuHeader("恢复出厂设置", "", C_RED);
  drawCard(12, 23, 136, 58, C_CARD, blend565(C_DANGER, C_LINE, 120), 6);
  // 警告三角图标
  ui->fillTriangle(TFT_WIDTH / 2, 26, TFT_WIDTH / 2 - 8, 40, TFT_WIDTH / 2 + 8, 40, C_ORANGE);
  ui->fillRect(TFT_WIDTH / 2 - 1, 31, 2, 5, C_CARD);
  ui->fillRect(TFT_WIDTH / 2 - 1, 37, 2, 2, C_CARD);
  drawCn(TFT_WIDTH / 2, 49, "恢复出厂设置?", C_YELLOW, C_CARD, lgfx::textdatum_t::middle_center);
  drawCn(TFT_WIDTH / 2, 62, "按键 / WiFi / 屏幕设置", C_DIM, C_CARD, lgfx::textdatum_t::middle_center);
  drawCn(TFT_WIDTH / 2, 74, "都将清空并重启", C_HINT, C_CARD, lgfx::textdatum_t::middle_center);

  const int by = 91, bh = 20, bw = 58;
  const int x0 = 17, x1 = 85;
  const bool selYes = (confirmIdx == 0);

  if (selYes) {
    ui->fillRoundRect(x0, by, bw, bh, 6, C_RED);
    ui->drawRoundRect(x0, by, bw, bh, 6, C_TEXT);
  } else {
    ui->fillRoundRect(x0, by, bw, bh, 6, C_CARD);
    ui->drawRoundRect(x0, by, bw, bh, 6, C_LINE);
  }
  drawCn(x0 + bw / 2, by + bh / 2, "确认", selYes ? C_TEXT : C_DIM, selYes ? C_RED : C_CARD, lgfx::textdatum_t::middle_center);

  if (!selYes) {
    ui->fillRoundRect(x1, by, bw, bh, 6, C_BLUE);
    ui->drawRoundRect(x1, by, bw, bh, 6, C_TEXT);
  } else {
    ui->fillRoundRect(x1, by, bw, bh, 6, C_CARD);
    ui->drawRoundRect(x1, by, bw, bh, 6, C_LINE);
  }
  drawCn(x1 + bw / 2, by + bh / 2, "取消", !selYes ? C_TEXT : C_DIM, !selYes ? C_BLUE : C_CARD, lgfx::textdatum_t::middle_center);

  drawHintCenter("旋转选择 · 短按执行", C_DIM, C_HEADER);
}

// v5.10.0：时钟多媒体中心（长按时钟页进入）：秒表 / 倒计时作为两个独立模块大卡片直接进入，
// 下方保留时钟设置与全部设置入口；长按返回时钟表盘。
static void drawClockHub() {
  drawBackdrop();
  drawMenuHeader("时钟中心", "", C_YELLOW);
  char tb[20];
  const int cardY = 22, cardH = 58, cardW = 74;
  // ---- 秒表模块卡片 ----
  {
    const bool sel = (clockHubIdx == 0);
    const int x = 4;
    ui->fillRoundRect(x, cardY, cardW, cardH, 8, sel ? C_MENUSEL : C_CARD);
    ui->drawRoundRect(x, cardY, cardW, cardH, 8, sel ? blend565(C_CYAN, C_TEXT, 110) : C_LINE);
    if (sel) ui->fillRoundRect(x + 2, cardY + 2, cardW - 4, 2, 1, C_CYAN);
    // 秒表图标
    const int cx = x + cardW / 2, cy = cardY + 13;
    ui->drawCircle(cx, cy, 8, C_CYAN);
    ui->fillRect(cx - 2, cy - 11, 4, 3, C_CYAN);
    ui->drawLine(cx, cy, cx, cy - 5, C_TEXT);
    ui->drawLine(cx, cy, cx + 3, cy + 2, C_CYAN);
    drawCn(cx, cardY + 23, "秒表", sel ? C_TEXT : C_DIM, C_BG);
    formatMMSS(swAccumMs, tb, sizeof(tb), swAccumMs < 3600000UL);
    if (swAccumMs >= 3600000UL) {
      const uint32_t s = swAccumMs / 1000UL;
      snprintf(tb, sizeof(tb), "%lu:%02lu:%02lu", (unsigned long)(s / 3600UL), (unsigned long)((s % 3600UL) / 60UL), (unsigned long)(s % 60UL));
    }
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(swRunning ? C_GREEN : C_YELLOW, C_BG);
    ui->drawString(tb, cx, cardY + 36);
    drawCn(cx, cardY + 46, swRunning ? "运行中" : "已暂停", swRunning ? C_GREEN : C_HINT, C_BG, lgfx::textdatum_t::top_center);
  }
  // ---- 倒计时模块卡片 ----
  {
    const bool sel = (clockHubIdx == 1);
    const int x = 82;
    ui->fillRoundRect(x, cardY, cardW, cardH, 8, sel ? C_MENUSEL : C_CARD);
    ui->drawRoundRect(x, cardY, cardW, cardH, 8, sel ? blend565(C_ORANGE, C_TEXT, 110) : C_LINE);
    if (sel) ui->fillRoundRect(x + 2, cardY + 2, cardW - 4, 2, 1, C_ORANGE);
    // 沙漏图标
    const int cx = x + cardW / 2, cy = cardY + 13;
    ui->fillTriangle(cx - 6, cy - 8, cx + 6, cy - 8, cx, cy, C_ORANGE);
    ui->fillTriangle(cx - 6, cy + 8, cx + 6, cy + 8, cx, cy, C_ORANGE);
    ui->fillRect(cx - 8, cy - 10, 16, 2, C_TEXT);
    ui->fillRect(cx - 8, cy + 8, 16, 2, C_TEXT);
    drawCn(cx, cardY + 23, "倒计时", sel ? C_TEXT : C_DIM, C_BG);
    const uint32_t remSec = (cdRemainMs + 999UL) / 1000UL;
    formatMMSS(remSec, tb, sizeof(tb), false);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextSize(1.0f);
    ui->setTextDatum(lgfx::textdatum_t::top_center);
    ui->setTextColor(cdAlarmActive ? C_RED : (cdRemainMs == 0 ? C_RED : (cdRunning ? C_GREEN : C_YELLOW)), C_BG);
    ui->drawString(tb, cx, cardY + 36);
    const char* st = cdAlarmActive ? "报警中" : (cdRemainMs == 0 ? "时间到" : (cdRunning ? "运行中" : "已暂停"));
    drawCn(cx, cardY + 46, st, cdAlarmActive || cdRemainMs == 0 ? C_RED : (cdRunning ? C_GREEN : C_HINT), C_BG, lgfx::textdatum_t::top_center);
  }
  // ---- 设置入口行 ----
  for (int i = 0; i < 2; i++) {
    const int idx = 2 + i;
    const bool sel = (clockHubIdx == idx);
    const int y = 83 + i * 15;
    if (sel) {
      ui->fillRoundRect(4, y, 152, 14, 4, C_MENUSEL);
      ui->drawRoundRect(4, y, 152, 14, 4, blend565(C_YELLOW, C_MENUSEL, 120));
      ui->fillRoundRect(5, y + 2, 2, 10, 1, C_YELLOW);
    }
    drawCn(12, y + 1, i == 0 ? "时钟设置" : "全部设置", sel ? C_TEXT : C_DIM, sel ? C_MENUSEL : C_BG);
    drawCn(150, y + 1, i == 0 ? "表盘/倒计时" : "进入", sel ? C_CYAN : C_HINT, sel ? C_MENUSEL : C_BG, lgfx::textdatum_t::top_right);
  }
  drawHintCenter("旋转选择 · 短按进入 · 长按返回", C_DIM, C_HEADER);
}

// v5.10.0：游戏专属设置页（手柄模式游戏页三连击进入）：第 1 项切换仪表样式，其余各项独立显隐参数；
// 旋转移动光标、短按切换、长按返回当前游戏仪表盘。
static void drawGameSettings() {
  drawBackdrop();
  const uint8_t g = (gameSel < 3) ? gameSel : 0;
  const int n = 1 + (int)gameParamCount(g);
  const int visibleRows = 7;
  if (gameSetIdx < 0) gameSetIdx = 0;
  if (gameSetIdx >= n) gameSetIdx = 0;
  if (gameSetIdx < gameSetTop) gameSetTop = gameSetIdx;
  if (gameSetIdx >= gameSetTop + visibleRows) gameSetTop = gameSetIdx - visibleRows + 1;
  if (gameSetTop < 0) gameSetTop = 0;
  if (gameSetTop > n - visibleRows) gameSetTop = n - visibleRows;
  if (gameSetTop < 0) gameSetTop = 0;
  char rb[10];
  snprintf(rb, sizeof(rb), "%d/%d", gameSetIdx + 1, n);
  drawMenuHeader(gameSelTitle(g), rb, C_ORANGE);
  for (int r = 0; r < visibleRows; r++) {
    const int idx = gameSetTop + r;
    if (idx >= n) break;
    const int y = 21 + r * 13;
    const bool sel = (idx == gameSetIdx);
    const uint16_t rowBg = sel ? C_MENUSEL : C_BG;
    if (sel) {
      ui->fillRoundRect(4, y - 1, 152, 13, 4, C_MENUSEL);
      ui->drawRoundRect(4, y - 1, 152, 13, 4, blend565(C_ORANGE, C_MENUSEL, 120));
      ui->fillRoundRect(5, y + 1, 2, 9, 1, C_ORANGE);
    }
    char lbl[28];
    if (idx == 0) {
      strlcpy(lbl, "仪表样式", sizeof(lbl));
    } else {
      fitUtf8(lbl, sizeof(lbl), gameParamLabelCn(g, (uint8_t)(idx - 1)), 10, false);
    }
    drawCn(11, y, lbl, sel ? C_TEXT : C_DIM, rowBg);
    char val[24];
    uint16_t vcol = C_CYAN;
    if (idx == 0) {
      snprintf(val, sizeof(val), "%s", gameGaugeStyleNameCn(gameStyle[g]));
      vcol = C_CYAN;
    } else if (gameShow(g, (uint8_t)(idx - 1))) {
      strlcpy(val, "显示", sizeof(val));
      vcol = C_GREEN;
    } else {
      strlcpy(val, "隐藏", sizeof(val));
      vcol = C_HINT;
    }
    if (!sel) vcol = blend565(vcol, C_BG, 60);
    drawCn(150, y, val, vcol, rowBg, lgfx::textdatum_t::top_right);
  }
  drawHintCenter("旋转选择 · 短按切换 · 长按返回", C_DIM, C_HEADER);
}

// 菜单界面总入口：根据当前 UI 模式绘制对应视图并推屏
static void drawMenuScreen(uint32_t now) {
  if (!disp.present) return;
  switch (uiMode) {
    case UI_PAGE_SELECT: drawMenuPageSelect(); break;
    case UI_SECOND_SELECT: drawMenuSecondSelect(); break;
    case UI_EDIT:        drawMenuEdit(); break;
    case UI_CONFIRM:     drawMenuConfirm(); break;
    case UI_ANIM_PICK:   drawAnimPicker(); break;
    case UI_CLOCK_HUB:   drawClockHub(); break;
    case UI_GAME_SETTINGS: drawGameSettings(); break;
    case UI_MENU:
    default:             drawMenuList(now); break;
  }
  drawOverlayToast(now);
  uiPush();
  menuNeedsRedraw = false;
}

// ---------- 菜单状态机逻辑 ----------
static void menuRedrawNow() {
  menuNeedsRedraw = true;
  disp.lastDraw = 0;   // 让 displayTick 立即重绘
}

static void menuBackToNormal() {
  uiMode = UI_NORMAL;
  quickMenuMode = false;
  disp.lastSwitch = millis();   // 重置自动轮播计时，退出菜单后不会马上翻页
  disp.dirty = true;
  disp.lastDraw = 0;
  // 退出菜单时如果当前页是动画页且已有自定义帧，需要把整帧重新推回屏幕
  if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
}

static void performFactoryReset(bool announceOk) {
  animStreamActive = false;
  if (wifiState != WS_OFF) {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
  }
  prefs.clear();
  if (announceOk) {
    txOk();
    serialDrain(250);
  } else {
    Serial.flush();
  }
  delay(80);
  ESP.restart();
}

// 打开完整系统菜单（默认停在第一项）
void menuOpen() {
  quickMenuMode = false;
  uiMode = UI_MENU;
  menuIndex = 0;
  menuTop = 0;
  menuToast[0] = '\0';
  menuToastUntil = 0;
  menuRedrawNow();
  disp.dirty = true;
}

// v5.5：打开当前页面专属快捷设置（长按直接进入，不用再去完整菜单翻找）
void quickOpen(int page) {
  quickMenuMode = true;
  quickPage = (uint8_t)page;
  quickCount = 0;
  auto add = [&](int id) {
    if (quickCount < (int)(sizeof(quickItems) / sizeof(quickItems[0]))) {
      quickItems[quickCount++] = (uint8_t)id;
    }
  };
  switch (page) {
    case DPAGE_STATUS:
      add(MI_BRIGHT); add(MI_AUTO); add(MI_PAGE); add(MI_SECOND); add(MI_SOUND); add(MI_LED);
      add(MI_RGBMODE); add(MI_MORE); add(MI_EXIT);   // v5.10.6：状态页快捷设置可直接切换 RGB 灯效
      break;
    case DPAGE_PC:
      add(MI_BRIGHT); add(MI_AUTO); add(MI_PCSTYLE); add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    case DPAGE_WEATHER:
      add(MI_WXSTYLE); add(MI_WEATHER); add(MI_REFRESH); add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    case DPAGE_NET:
      add(MI_WIFI); add(MI_REFRESH); add(MI_NETSTYLE); add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    case DPAGE_MUSIC:
      // v5.10.6：音乐页快捷设置新增 RGB 灯效与音乐律动开关
      add(MI_MUSICSTYLE); add(MI_RGBMODE); add(MI_RGBMUSIC); add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    case DPAGE_CLOCK:
      // v5.10.0：秒表 / 倒计时已迁移到长按打开的“时钟中心”模块卡片，不再出现在设置列表里
      add(MI_CLOCKSTYLE); add(MI_CDSET);
      add(MI_CDSTYLE); add(MI_SWSTYLE); add(MI_ALARMSTYLE); add(MI_ALARM);
      add(MI_CLOCKBEEP); add(MI_CLOCKINFO); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    case DPAGE_RADIO:
      // v5.11.0：收音机页快捷设置（长按编码器打开）：电台开关 / 上下台 / 地区 / 主题 / 音量 / 页面 / 副屏常驻 / 全部设置
      // v5.11.3：新增「电台地区」
      add(MI_RADIOTOGGLE); add(MI_RADIOPREV); add(MI_RADIONEXT); add(MI_RADIOREGION); add(MI_RADIOSTYLE); add(MI_RADIOVOL);
      add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
    default:
      add(MI_PAGE); add(MI_SECOND); add(MI_MORE); add(MI_EXIT);
      break;
  }
  uiMode = UI_MENU;
  menuIndex = 0;
  menuTop = 0;
  menuToast[0] = '\0';
  menuToastUntil = 0;
  menuRedrawNow();
  disp.dirty = true;
}

// v5.10.0：打开时钟多媒体中心（时钟页长按进入）
void clockHubOpen() {
  clockHubIdx = 0;
  quickMenuMode = false;
  uiMode = UI_CLOCK_HUB;
  menuToast[0] = '\0';
  menuToastUntil = 0;
  menuRedrawNow();
  disp.dirty = true;
}

// v5.10.0：打开当前游戏的专属设置页（游戏页三连击进入）
void gameSettingsOpen() {
  if (!(currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME)) return;
  gameSetIdx = 0;
  gameSetTop = 0;
  quickMenuMode = false;
  uiMode = UI_GAME_SETTINGS;
  menuToast[0] = '\0';
  menuToastUntil = 0;
  menuRedrawNow();
  disp.dirty = true;
}

// v5.5：打开动态屏保选择器（fromMenu=true 时返回完整菜单，否则返回屏保页面）
void animPickerOpen(bool fromMenu) {
  // v5.10.11：当前使用离线动图时预选第 16 项（索引 15），否则预选当前内置预设
  animPickIdx = animOfflineSelected() ? (int8_t)ANIM_BUILTIN_COUNT : (int8_t)animPreset;
  animPickReturnMenu = fromMenu;
  if (fromMenu) animPickReturnIdx = menuIndex;
  uiMode = UI_ANIM_PICK;
  menuToast[0] = '\0';
  menuToastUntil = 0;
  menuRedrawNow();
  disp.dirty = true;
}

// 常态长按：游戏页退出；屏保页打开动画选择器；时钟页打开多媒体中心；其他页面打开专属快捷设置
void handleNormalLongPress() {
  if (currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME) {
    gameExitToNormalPage();
    return;
  }
  if (disp.page == DPAGE_ANIM) {
    animPickerOpen(false);
    return;
  }
  if (disp.page == DPAGE_CLOCK) {
    clockHubOpen();
    return;
  }
  quickOpen((int)disp.page);
}

// 菜单内旋转：主菜单 / 快捷设置移动光标；选择器移动光标；子页面切换页面 / 调亮度 / 切换确认按钮
void menuRotate(int dir) {
  if (dir == 0) return;
  switch (uiMode) {
    case UI_MENU:
      menuIndex += dir;
      menuScrollFix();
      break;
    case UI_ANIM_PICK: {
      int p = (int)animPickIdx + dir;
      const int n = (int)ANIM_BUILTIN_COUNT + (animOfflineAvailable() ? 1 : 0);
      p %= n;
      if (p < 0) p += n;
      animPickIdx = (int8_t)p;
      break;
    }
    case UI_PAGE_SELECT: {
      // 只允许在可用页面间移动：非手柄模式跳过“游戏模式”页
      int p = menuPageIdx;
      for (int i = 0; i < (int)DPAGE_COUNT; i++) {
        p = (p + dir + (int)DPAGE_COUNT) % (int)DPAGE_COUNT;
        if (pageAllowedForCurrentMode(p)) { menuPageIdx = (int8_t)p; break; }
      }
      break;
    }
    case UI_SECOND_SELECT: {
      const int n = 1 + (int)DPAGE_COUNT;
      int p = (int)menuSecondIdx + dir;
      p %= n;
      if (p < 0) p += n;
      menuSecondIdx = (int8_t)p;
      break;
    }
    case UI_EDIT:
      if (editTarget == 1) {
        // v5.8.1：分 / 秒双字段编辑，旋转只调当前字段（分 0..180，秒 0..59，总时长 00:01..180:00）
        if (editField == 0) editMinPart = (uint16_t)clampInt((int)editMinPart + dir, 0, 180);
        else editSecPart = (uint16_t)clampInt((int)editSecPart + dir, 0, 59);
        int total = (int)editMinPart * 60 + (int)editSecPart;
        if (total < 1) { editSecPart = 1; total = 1; }
        if (total > 10800) { editMinPart = 180; editSecPart = 0; total = 10800; }
        if (!cdRunning) {
          cdRemainMs = (uint32_t)total * 1000UL;
          cdLastBeepSec = 0xFFFFFFFFUL;
          cdFinishedAt = 0;
        }
      } else if (editTarget == 2) {
        // v5.10.6：RGB 亮度实时预览（短按保存 NVS，长按恢复原值）
        editValue = clampInt(editValue + dir * 5, 0, 100);
        rgbBright = (uint8_t)editValue;
        rgbLastOutValid = false;
        rgbNextSendAt = 0;
      } else if (editTarget == 3) {
        // v5.11.0/v5.11.3：电脑音量实时预览（立即保存到 NVS，pc-agent 下一次轮询写入电脑系统音量；长按恢复原值）
        editValue = clampInt(editValue + dir * 5, 0, 100);
        radioSetVolume(editValue);
      } else {
        editValue = clampInt(editValue + dir * 5, 0, 100);
        disp.brightness = (uint8_t)editValue;   // 实时预览
        displayApplyBrightness();
      }
      break;
    case UI_CONFIRM:
      confirmIdx = confirmIdx ? 0 : 1;
      break;
    case UI_CLOCK_HUB: {
      int p = (int)clockHubIdx + dir;
      p %= 4;
      if (p < 0) p += 4;
      clockHubIdx = (int8_t)p;
      break;
    }
    case UI_GAME_SETTINGS: {
      const uint8_t g = (gameSel < 3) ? gameSel : 0;
      const int n = 1 + (int)gameParamCount(g);
      int p = (int)gameSetIdx + dir;
      p %= n;
      if (p < 0) p += n;
      gameSetIdx = (int8_t)p;
      break;
    }
    default:
      break;
  }
  menuRedrawNow();
}

// 主菜单 / 快捷设置短按：执行当前选中项
static void menuActivate() {
  const int itemId = menuSelItemId(menuIndex);
  switch (itemId) {
    case MI_PAGE:
      menuPageReturn = menuIndex;
      menuPageIdx = (int8_t)disp.page;
      uiMode = UI_PAGE_SELECT;
      break;
    case MI_SECOND:
      menuSecondReturn = menuIndex;
      menuSecondIdx = (secondPage < 0) ? 0 : (int8_t)((int)secondPage + 1);
      uiMode = UI_SECOND_SELECT;
      break;
    case MI_AUTO:
      disp.autoRotate = !disp.autoRotate;
      disp.lastSwitch = millis();
      displaySaveSettings();
      menuSetToast(disp.autoRotate ? "自动轮播已开启" : "自动轮播已关闭");
      break;
    case MI_BRIGHT:
      editTarget = 0;
      editReturnItem = menuIndex;
      editOldValue = (int)disp.brightness;
      editValue = (int)disp.brightness;
      uiMode = UI_EDIT;
      break;
    case MI_WIFI:
      wifiOn = !wifiOn;
      prefs.putBool("wifiOn", wifiOn);
      if (wifiOn) {
        if (safeModeBoot) {
          safeModeBoot = false;
          txEvent("[WIFI] safe mode cleared by user");
        }
        wifiRetryAt = 0;
        wifiReconnectReq = (wifiSsid.length() > 0);
        menuSetToast("WiFi 已开启");
      } else {
        menuSetToast("WiFi 已关闭");
      }
      wifiTick(millis());
      break;
    case MI_WEATHER:
      wxOn = !wxOn;
      prefs.putBool("wxOn", wxOn);
      if (wxOn) {
        wxNextDueAt = 0;
        menuSetToast("在线天气已开启");
      } else {
        menuSetToast("在线天气已关闭");
      }
      break;
    case MI_WXSTYLE: {
      weatherStyle = (uint8_t)((weatherStyle + 1) % WEATHER_STYLE_COUNT);
      prefs.putUChar("wxStyle", weatherStyle);
      if (disp.page == DPAGE_WEATHER) { disp.dirty = true; disp.lastDraw = 0; }
      char tb[48];
      snprintf(tb, sizeof(tb), "天气样式: %s", weatherStyleShortCn(weatherStyle));
      menuSetToast(tb);
      break;
    }
    case MI_REFRESH:
      if (!wxOn) menuSetToast("在线天气已关闭");
      else if (!wifiOn) menuSetToast("WiFi 已关闭");
      else if (wifiSsid.length() == 0) menuSetToast("请先在配置工具设置WiFi");
      else if (wifiState != WS_CONNECTED) menuSetToast("WiFi 未连接，无法刷新");
      else {
        weatherRequestRefresh();
        menuSetToast("正在刷新天气...");
      }
      break;
    case MI_BOOTANIM: {
      // v5.8.2：开机动画固定保留，短按循环切换 4 种样式
      bootStyle = (uint8_t)((bootStyle + 1) % BOOT_STYLE_COUNT);
      prefs.putUChar("bootStyle", bootStyle);
      char tb[48];
      snprintf(tb, sizeof(tb), "开机动画: %s", bootStyleShortCn(bootStyle));
      menuSetToast(tb);
      break;
    }
    case MI_SOUND:
      keySoundEnabled = !keySoundEnabled;
      saveCoreConfigNVS();
      menuSetToast(keySoundEnabled ? "按键声音已开启" : "按键声音已关闭");
      break;
    case MI_LED:
      ledEnabled = !ledEnabled;
      prefs.putBool("ledOn", ledEnabled);
      applyModeLeds();
      menuSetToast(ledEnabled ? "LED 指示灯已开启" : "LED 指示灯已关闭");
      break;
    case MI_RGBMODE: {
      // v5.10.6：循环切换 RGB 灯效（熄灭 → 常亮 → 呼吸 → 呼吸换色 → 闪烁 → 彩虹 → 彩色闪烁）
      rgbMode = (uint8_t)((rgbMode + 1) % RGB_MODE_COUNT);
      rgbApplySettings(true);
      char tb[48];
      snprintf(tb, sizeof(tb), "RGB 灯效: %s", rgbModeNameCn(rgbMode));
      menuSetToast(tb);
      break;
    }
    case MI_RGBMUSIC:
      rgbMusic = !rgbMusic;
      rgbApplySettings(false);
      menuSetToast(rgbMusic ? "RGB 音乐律动已开启" : "RGB 音乐律动已关闭");
      break;
    case MI_RGBBRIGHT:
      editTarget = 2;
      editReturnItem = menuIndex;
      editOldValue = (int)rgbBright;
      editValue = (int)rgbBright;
      uiMode = UI_EDIT;
      break;
    case MI_RGBCOLOR: {
      rgbColor = rgbNextPresetColor(rgbColor);
      rgbApplySettings(true);
      char hx[10], tb[48];
      snprintf(hx, sizeof(hx), "#%06lX", (unsigned long)(rgbColor & 0xFFFFFFUL));
      snprintf(tb, sizeof(tb), "RGB 颜色: %s", hx);
      menuSetToast(tb);
      break;
    }
    case MI_ANIM:
      // v5.5：打开动态屏保选择器（不再只是循环切换）
      animPickerOpen(true);
      return;
    case MI_CLOCKSTYLE: {
      clockStyle = (uint8_t)((clockStyle + 1) % CLOCK_STYLE_COUNT);
      prefs.putUChar("clockStyle", clockStyle);
      if (disp.page == DPAGE_CLOCK && clockToolView == 0) { disp.dirty = true; disp.lastDraw = 0; }
      char tb[48];
      snprintf(tb, sizeof(tb), "表盘样式: %s", clockStyleShortCn(clockStyle));
      menuSetToast(tb);
      break;
    }
    case MI_CLOCKBEEP:
      clockBeep = !clockBeep;
      prefs.putBool("clockBeep", clockBeep);
      if (!clockBeep) {
        cdTickPulsesLeft = 0;
        if (!cdAlarmActive) noTone(BUZZER_PIN);
      }
      menuSetToast(clockBeep ? "计时蜂鸣已开启" : "计时蜂鸣已关闭");
      break;
    case MI_STOPWATCH:
      clockEnterTool(1);
      return;
    case MI_STOPRST:
      clockResetStopwatch();
      menuSetToast("秒表已归零");
      break;
    case MI_COUNTDOWN:
      clockEnterTool(2);
      return;
    case MI_CDSET:
      editTarget = 1;
      editReturnItem = menuIndex;
      editOldValue = (int)cdSetSec;
      editOldRemainMs = cdRemainMs;
      editMinPart = (uint16_t)(cdSetSec / 60);
      editSecPart = (uint16_t)(cdSetSec % 60);
      editField = 0;
      uiMode = UI_EDIT;
      break;
    case MI_CDRST:
      clockResetCountdown();
      menuSetToast("倒计时已清空");
      break;
    case MI_CDSTYLE:
      countdownStyle = (uint8_t)((countdownStyle + 1) % COUNTDOWN_STYLE_COUNT);
      prefs.putUChar("cdStyle", countdownStyle);
      if (clockToolView == 2 || disp.page == DPAGE_CLOCK) { disp.dirty = true; disp.lastDraw = 0; }
      {
        char tb[48];
        snprintf(tb, sizeof(tb), "倒计时动画: %s", countdownStyleNameCn(countdownStyle));
        menuSetToast(tb);
      }
      break;
    case MI_SWSTYLE:
      stopwatchStyle = (uint8_t)((stopwatchStyle + 1) % STOPWATCH_STYLE_COUNT);
      prefs.putUChar("swStyle", stopwatchStyle);
      if (clockToolView == 1 || disp.page == DPAGE_CLOCK) { disp.dirty = true; disp.lastDraw = 0; }
      {
        char tb[48];
        snprintf(tb, sizeof(tb), "秒表表盘: %s", stopwatchStyleNameCn(stopwatchStyle));
        menuSetToast(tb);
      }
      break;
    case MI_ALARMSTYLE:
      alarmSound = (uint8_t)((alarmSound + 1) % ALARM_SOUND_COUNT);
      prefs.putUChar("cdAlarm", alarmSound);
      if (cdAlarmActive) { cdAlarmNoteIdx = 0; cdAlarmNextAt = millis(); }
      {
        char tb[48];
        snprintf(tb, sizeof(tb), "报警音效: %s", alarmSoundNameCn(alarmSound));
        menuSetToast(tb);
      }
      break;
    case MI_ALARM:
      cdAlarmEnabled = !cdAlarmEnabled;
      prefs.putBool("cdAlarmOn", cdAlarmEnabled);
      if (!cdAlarmEnabled && cdAlarmActive) clockAlarmStop();
      menuSetToast(cdAlarmEnabled ? "结束报警已开启" : "结束报警已关闭");
      break;
    case MI_CLOCKINFO:
      clockInfoStyle = (uint8_t)((clockInfoStyle + 1) % CLOCK_INFO_STYLE_COUNT);
      prefs.putUChar("clockInfo", clockInfoStyle);
      if (disp.page == DPAGE_CLOCK) { disp.dirty = true; disp.lastDraw = 0; }
      {
        char tb[48];
        snprintf(tb, sizeof(tb), "日历样式: %s", clockInfoStyleNameCn(clockInfoStyle));
        menuSetToast(tb);
      }
      break;
    case MI_MUSICSTYLE: {
      musicStyle = (uint8_t)((musicStyle + 1) % MUSIC_STYLE_COUNT);
      prefs.putUChar("musicStyle", musicStyle);
      if (disp.page == DPAGE_MUSIC) { disp.dirty = true; disp.lastDraw = 0; }
      char tb[48];
      snprintf(tb, sizeof(tb), "播放器样式: %s", musicStyleNameCn(musicStyle));
      menuSetToast(tb);
      break;
    }
    case MI_PCSTYLE: {
      pcStyle = (uint8_t)((pcStyle + 1) % PC_STYLE_COUNT);
      prefs.putUChar("pcStyle", pcStyle);
      if (disp.page == DPAGE_PC) { disp.dirty = true; disp.lastDraw = 0; }
      char tb[48];
      snprintf(tb, sizeof(tb), "电脑样式: %s", pcStyleNameCn(pcStyle));
      menuSetToast(tb);
      break;
    }
    case MI_NETSTYLE: {
      netStyle = (uint8_t)((netStyle + 1) % NET_STYLE_COUNT);
      prefs.putUChar("netStyle", netStyle);
      if (disp.page == DPAGE_NET) { disp.dirty = true; disp.lastDraw = 0; }
      char tb[48];
      snprintf(tb, sizeof(tb), "网络样式: %s", netStyleNameCn(netStyle));
      menuSetToast(tb);
      break;
    }
    case MI_RADIOTOGGLE:
      // v5.11.0：电台开关（后台播放，不影响页面切换）
      if (!radioOn && radioStationIdx() < 0) menuSetToast("当前频率无电台");
      else {
        radioSetOn(!radioOn);
        menuSetToast(radioOn ? "电台已开启" : "电台已停止");
      }
      break;
    case MI_RADIOPREV:
    case MI_RADIONEXT: {
      radioSeekStation((itemId == MI_RADIONEXT) ? 1 : -1);
      char fb[10], tb[48];
      radioFormatFreq(fb, sizeof(fb));
      snprintf(tb, sizeof(tb), "电台: %s %s", fb, radioStationName());
      menuSetToast(tb);
      break;
    }
    case MI_RADIOREGION: {
      // v5.11.3：短按循环切换电台地区（自动调到新地区里最接近当前频率的电台）
      radioSetRegion((uint8_t)(((int)radioRegion + 1) % (int)RADIO_REGION_COUNT), true);
      char tb[48];
      snprintf(tb, sizeof(tb), "电台地区: %s", RADIO_REGIONS[radioRegion].name);
      menuSetToast(tb);
      break;
    }
    case MI_RADIOSTYLE: {
      radioSetStyle((int)radioStyle + 1);
      char tb[48];
      snprintf(tb, sizeof(tb), "电台主题: %s", radioStyleNameCn(radioStyle));
      menuSetToast(tb);
      break;
    }
    case MI_RADIOVOL:
      editTarget = 3;
      editReturnItem = menuIndex;
      editOldValue = (int)radioVolume;
      editValue = (int)radioVolume;
      uiMode = UI_EDIT;
      break;
    case MI_CLEARANIM:
      if (!animHasFrame) menuSetToast("没有自定义动画");
      else {
        animHasFrame = false;
        animFrameDirty = false;
        if (disp.page == DPAGE_ANIM) {
          disp.dirty = true;
          disp.lastDraw = 0;
        }
        menuSetToast("已清除自定义动画");
      }
      break;
    case MI_FACTORY:
      confirmIdx = 1;
      uiMode = UI_CONFIRM;
      break;
    case MI_MORE:
      // 快捷设置 → 完整系统菜单
      quickMenuMode = false;
      uiMode = UI_MENU;
      menuIndex = 0;
      menuTop = 0;
      menuToast[0] = '\0';
      menuToastUntil = 0;
      break;
    case MI_EXIT:
      menuBackToNormal();
      return;
    default:
      break;
  }
  menuRedrawNow();
}

// 菜单内短按（松开时触发）：确认 / 执行
void menuShortPress() {
  switch (uiMode) {
    case UI_MENU:
      menuActivate();
      return;
    case UI_PAGE_SELECT: {
      const int newPage = clampInt((int)menuPageIdx, 0, (int)DPAGE_COUNT - 1);
      if (!pageAllowedForCurrentMode(newPage)) {
        menuSetToast("游戏页仅手柄模式可用");
        menuRedrawNow();
        return;
      }
      displaySetPage(newPage, true, true);   // 写 NVS（游戏页不覆盖普通页）并上报 DISP:PAGE=n
      uiMode = UI_MENU;
      menuIndex = menuPageReturn;
      menuScrollFix();
      char tb[48];
      snprintf(tb, sizeof(tb), "已切换到: %s", pageTitleCn(newPage));
      menuSetToast(tb);
      menuRedrawNow();
      return;
    }
    case UI_SECOND_SELECT: {
      const int opt = clampInt((int)menuSecondIdx, 0, (int)DPAGE_COUNT);
      const int newSecond = (opt == 0) ? -1 : (opt - 1);
      displaySetSecondPage(newSecond, true, true);
      uiMode = UI_MENU;
      menuIndex = menuSecondReturn;
      menuScrollFix();
      if (newSecond < 0) {
        menuSetToast("副屏已跟随主屏");
      } else {
        char tb[48];
        snprintf(tb, sizeof(tb), "副屏常驻: %s", pageTitleCn(newSecond));
        menuSetToast(tb);
      }
      menuRedrawNow();
      return;
    }
    case UI_EDIT:
      if (editTarget == 1) {
        if (editField == 0) {
          editField = 1;   // 先切到“秒”字段，再短按保存
          menuRedrawNow();
          return;
        }
        int total = (int)editMinPart * 60 + (int)editSecPart;
        if (total < 1) total = 1;
        if (total > 10800) total = 10800;
        clockSetCountdownSeconds((uint16_t)total);
        prefs.putUInt("cdSec", (uint32_t)cdSetSec);
        prefs.putUInt("cdMin", (uint32_t)((cdSetSec + 59) / 60));   // 旧版兼容备份
        char cs[20], tb[40];
        formatMMSS(cdSetSec, cs, sizeof(cs), false);
        snprintf(tb, sizeof(tb), "时长 %s 已保存", cs);
        menuSetToast(tb);
      } else if (editTarget == 2) {
        rgbBright = (uint8_t)clampInt(editValue, 0, 100);
        rgbApplySettings(false);
        menuSetToast("RGB 亮度已保存");
      } else if (editTarget == 3) {
        radioSetVolume(clampInt(editValue, 0, 100));
        menuSetToast("电脑音量已保存");
      } else {
        disp.brightness = (uint8_t)clampInt(editValue, 0, 100);
        displayApplyBrightness();
        displaySaveSettings();
        menuSetToast("亮度已保存");
      }
      uiMode = UI_MENU;
      menuIndex = editReturnItem;
      menuScrollFix();
      menuRedrawNow();
      return;
    case UI_CONFIRM:
      if (confirmIdx == 1) {
        uiMode = UI_MENU;
        menuIndex = menuFindItem(MI_FACTORY);
        menuScrollFix();
        menuSetToast("已取消");
        menuRedrawNow();
      } else {
        performFactoryReset(false);
      }
      return;
    case UI_ANIM_PICK: {
      // v5.10.11：离线动图（索引 15）与内置动画（0..14）并存——只切换来源偏好，不删除离线文件
      const int total = (int)ANIM_BUILTIN_COUNT + (animOfflineAvailable() ? 1 : 0);
      const int p = clampInt((int)animPickIdx, 0, total - 1);
      const bool pickOffline = (p >= (int)ANIM_BUILTIN_COUNT);
      if (pickOffline) {
        animUseStored = true;
        prefs.putUChar("animSrc", 1);
      } else {
        animPreset = (uint8_t)p;
        prefs.putUChar("animPreset", animPreset);
        animUseStored = false;
        prefs.putUChar("animSrc", 0);
      }
      // 清除实时自定义帧，立刻显示所选屏保（离线文件保留）
      animHasFrame = false;
      animFrameDirty = false;
      animStorePlayIdx = 0;
      animStoreNextAt = 0;
      secondAnimIdx = 0;
      secondAnimNextAt = 0;
      secondDirty = true;
      if (animPickReturnMenu) {
        uiMode = UI_MENU;
        menuIndex = animPickReturnIdx;
        menuScrollFix();
        char tb[48];
        snprintf(tb, sizeof(tb), "已选择: %s", pickOffline ? "离线动图" : animPresetShortCn(p));
        menuSetToast(tb);
        menuRedrawNow();
      } else {
        uiMode = UI_NORMAL;
        disp.lastSwitch = millis();
        disp.dirty = true;
        disp.lastDraw = 0;
      }
      return;
    }
    case UI_CLOCK_HUB:
      if (clockHubIdx == 0) {
        clockEnterTool(1);            // 直接进入秒表独立模块
        return;
      } else if (clockHubIdx == 1) {
        clockEnterTool(2);            // 直接进入倒计时独立模块
        return;
      } else if (clockHubIdx == 2) {
        quickOpen((int)DPAGE_CLOCK);  // 时钟 / 倒计时参数设置
        return;
      } else {
        menuOpen();                   // 完整系统设置
        return;
      }
    case UI_GAME_SETTINGS: {
      const uint8_t g = (gameSel < 3) ? gameSel : 0;
      const char* key = nullptr;
      if (gameSetIdx == 0) {
        gameStyle[g] = (uint8_t)((gameStyle[g] + 1) % GAME_GAUGE_STYLE_COUNT);
        if (g == 0) prefs.putUChar("gStyle0", gameStyle[g]);
        else if (g == 1) prefs.putUChar("gStyle1", gameStyle[g]);
        else prefs.putUChar("gStyle2", gameStyle[g]);
      } else {
        const uint8_t bit = (uint8_t)(gameSetIdx - 1);
        if (bit < gameParamCount(g)) {
          gameVis[g] ^= (uint8_t)(1u << bit);
          if (g == 0) prefs.putUChar("gVis0", gameVis[g]);
          else if (g == 1) prefs.putUChar("gVis1", gameVis[g]);
          else prefs.putUChar("gVis2", gameVis[g]);
        }
      }
      (void)key;
      disp.dirty = true;
      disp.lastDraw = 0;
      menuRedrawNow();
      return;
    }
    default:
      return;
  }
}

// 菜单内长按（≥650ms）：返回 / 取消
void menuLongPress() {
  switch (uiMode) {
    case UI_MENU:
      menuBackToNormal();
      break;
    case UI_PAGE_SELECT:
      uiMode = UI_MENU;
      menuIndex = menuPageReturn;
      menuScrollFix();
      break;
    case UI_SECOND_SELECT:
      uiMode = UI_MENU;
      menuIndex = menuSecondReturn;
      menuScrollFix();
      break;
    case UI_EDIT:
      // 取消编辑：恢复进入编辑前的值
      if (editTarget == 1) {
        if (!cdRunning) {
          cdRemainMs = editOldRemainMs;
          cdLastBeepSec = 0xFFFFFFFFUL;
          cdFinishedAt = 0;
        }
      } else if (editTarget == 2) {
        editValue = (int)editOldValue;
        rgbBright = (uint8_t)editOldValue;
        rgbLastOutValid = false;
        rgbNextSendAt = 0;
      } else if (editTarget == 3) {
        editValue = (int)editOldValue;
        radioSetVolume(editOldValue);
      } else {
        editValue = (int)editOldValue;
        disp.brightness = (uint8_t)editOldValue;
        displayApplyBrightness();
      }
      uiMode = UI_MENU;
      menuIndex = editReturnItem;
      menuScrollFix();
      menuSetToast("已取消");
      break;
    case UI_CONFIRM:
      uiMode = UI_MENU;
      menuIndex = menuFindItem(MI_FACTORY);
      menuScrollFix();
      break;
    case UI_ANIM_PICK:
      if (animPickReturnMenu) {
        uiMode = UI_MENU;
        menuIndex = animPickReturnIdx;
        menuScrollFix();
      } else {
        menuBackToNormal();
      }
      break;
    case UI_CLOCK_HUB:
      menuBackToNormal();   // 返回时钟表盘
      break;
    case UI_GAME_SETTINGS:
      // 返回当前游戏仪表盘（不离开游戏页）
      menuBackToNormal();
      break;
    default:
      menuBackToNormal();
      break;
  }
  menuRedrawNow();
}

// ================= 屏幕核心（亮度 / 切页 / 设置 / 初始化 / 启动画面） =================
void displayApplyBrightness() {
  if (!disp.present) return;
  int b = disp.brightness;
  if (b < 0) b = 0;
  if (b > 100) b = 100;
  const uint8_t level = (uint8_t)((b * 255 + 50) / 100);
  if (TFT_BL_PIN >= 0) tft.setBrightness(level);
#if TFT2_ENABLE
  // 第二块屏背光按第二屏幕亮度百分比缩放（不同批次 ST7735S 模块背光亮度差异明显，默认 60%）。
  // TFT2_BL_PIN = -1 时副屏不单独控制背光；与主屏共用同一 PWM 引脚时不再重复写，避免覆盖主屏亮度。
  if (TFT2_BL_PIN >= 0 && TFT2_BL_PIN != TFT_BL_PIN) {
    int pct = (int)secondBrightPct;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    uint8_t level2 = (uint8_t)(((int)level * pct + 50) / 100);
#if RGB_LED_ENABLE && (RGB_LED_PIN >= 0)
    // v5.10.6：副屏背光与板载 WS2812 共用引脚时，背光 PWM 已降为 1kHz（见 rgbInit）；
    // 占空比必须 ≤ 70%（8bit 亮度 ≤ 178 → 357/512，低电平 303µs），才能保证每个 PWM 周期低电平
    // 都长于 WS2812 复位时间 280µs，PWM 不会被灯珠当成数据累积成白色。
    if (RGB_LED_PIN == TFT2_BL_PIN && level2 > RGB_BL_MAX_LEVEL) level2 = RGB_BL_MAX_LEVEL;
#endif
    tft2.setBrightness(level2);
  }
#endif
}

// v5.10.12：应用副屏颜色校准（面板级红蓝顺序 / 反色 + RGB 增益 LUT），并立即重绘双屏
void displayApplySecondCal() {
#if TFT2_ENABLE
  // 红蓝互换：反转 MADCTL 的 RGB/BGR 顺序；反色：INVON / INVOFF（相对 TFT_INVERT_COLOR 默认值）
  const bool rgbOrder = ((TFT_RGB_ORDER != 0) != secondSwap);
  tft2.applyPanelOptions(secondInvert, rgbOrder);
  secondToneLutReady = false;
  if (secondToneActive()) secondToneBuildLut();
  secondDirty = true;
  disp.dirty = true;
  disp.lastDraw = 0;
#endif
}

// v5.1：页面可用性（游戏页 DPAGE_GAME 只在手柄 MODE_GAMEPAD 下可用；其他模式不可选 / 不可切到）
bool pageAllowedForCurrentMode(int page) {
  if (page < 0 || page >= (int)DPAGE_COUNT) return false;
  if (page == (int)DPAGE_GAME) return currentMode == MODE_GAMEPAD;
  return true;
}

// 从 page 向后 / 向前找下一个可用页面（不区分 delta 大小，仅方向）
int nextAllowedPage(int page, int delta) {
  int p = page;
  const int step = (delta >= 0) ? 1 : -1;
  for (int i = 0; i < (int)DPAGE_COUNT; i++) {
    p = (p + step) % (int)DPAGE_COUNT;
    if (p < 0) p += (int)DPAGE_COUNT;
    if (pageAllowedForCurrentMode(p)) return p;
  }
  return page;
}

// 统一的切页入口：校验可用性、记录上次普通页、重置轮播计时与动画脏标记；可选写 NVS / 上报 DISP:PAGE
void displaySetPage(int page, bool persist, bool announce) {
  if (page < 0 || page >= (int)DPAGE_COUNT) return;
  if (!pageAllowedForCurrentMode(page)) return;
  const bool changed = ((int)disp.page != page);
  if (page != (int)DPAGE_GAME) disp.lastNormalPage = (DisplayPage)page;
  disp.page = (DisplayPage)page;
  if (disp.page != DPAGE_CLOCK) {
    clockToolView = 0;   // v5.5：离开时钟页时关闭秒表 / 倒计时全屏界面
    if (uiMode == UI_CLOCK_HUB) uiMode = UI_NORMAL;   // v5.10.0：离开时钟页时关闭时钟中心
  }
  if (disp.page != DPAGE_GAME && uiMode == UI_GAME_SETTINGS) uiMode = UI_NORMAL;
  if (disp.page != DPAGE_RADIO) radioEncVolMode = false;   // v5.11.1：离开收音机页恢复默认编码器调频段模式
  if (disp.page != DPAGE_TERM) termScroll = 0;   // v5.12.0：离开终端页恢复跟随最新输出
  disp.lastSwitch = millis();
  disp.dirty = true;
  disp.lastDraw = 0;
  if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  if (changed) showPageToast(page);   // v5.8：切页时短暂弹出页面标题 / 页码
  if (persist) displaySaveSettings();
  if (announce) txEventf("DISP:PAGE=%d", page);
}

void cycleDisplayPage(int delta, bool persist, bool announce) {
  const int p = nextAllowedPage((int)disp.page, delta);
  if (p == (int)disp.page) return;
  displaySetPage(p, persist, announce);
}

// v5.10.3：副屏常驻页面设置（-1 = 跟随主屏镜像；0..7 = 固定页面）。独立于主屏，不影响主屏当前页。
void displaySetSecondPage(int page, bool persist, bool announce) {
  if (page < -1 || page >= (int)DPAGE_COUNT) return;
  const int old = (int)secondPage;
  secondPage = (int8_t)page;
  if (persist) prefs.putInt("dispPage2", (int)secondPage);
  secondDirty = true;
  secondLastDraw = 0;
  if (page == (int)DPAGE_ANIM && old != page) {
    // 切到动画页时常驻动画从第一帧开始播放（离线 GIF 或内置动画）
    secondAnimIdx = 0;
    secondAnimNextAt = 0;
  }
  if (page < 0 && old != page) {
    // 切回“跟随主屏”：让主屏立即重绘（自定义动画页补推当前帧）以便副屏马上同步
    disp.dirty = true;
    disp.lastDraw = 0;
    if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  }
  if (announce) txEventf("DISP:SECOND=%d", (int)secondPage);
}

// v5.3：游戏页内双击切换游戏（DiRT Rally 2.0 / 欧卡2 / CS2），保存在 NVS gameSel
void gameSelectSet(int sel, bool persist, bool announce) {
  if (sel < 0 || sel >= (int)GAME_SEL_COUNT) sel = 0;
  const bool changed = ((uint8_t)sel != gameSel);
  gameSel = (uint8_t)sel;
  if (persist) prefs.putUChar("gameSel", gameSel);
  disp.lastDraw = 0;
  disp.dirty = true;
  if (disp.page == DPAGE_GAME) {
    disp.lastSwitch = millis();
    if (changed) showPageToast(DPAGE_GAME);
  }
  if (announce && (changed || disp.page == DPAGE_GAME)) txEventf("GAME:SEL=%d", (int)gameSel);
}

void gameCycleSel(int delta) {
  int n = (int)gameSel + ((delta >= 0) ? 1 : -1);
  n %= (int)GAME_SEL_COUNT;
  if (n < 0) n += (int)GAME_SEL_COUNT;
  gameSelectSet(n, true, true);
}

// v5.3：游戏页长按退出，自动回到最近一次普通页（lastNormalPage；不写 NVS，也不显示系统菜单）
void gameExitToNormalPage() {
  int back = (int)disp.lastNormalPage;
  if (back < 0 || back >= (int)DPAGE_COUNT || back == (int)DPAGE_GAME) back = (int)DPAGE_STATUS;
  displaySetPage(back, false, true);
}

// 模式切换时的页面同步：进入手柄模式自动显示游戏页；离开手柄模式时若在游戏页则回到上次普通页。
// 游戏页只在 RAM 中自动切换，不写入 NVS dispPage（dispPage 始终保存 0..4 普通页）。
void displaySyncModeChange(Mode oldMode, Mode newMode) {
  if (newMode != MODE_GAMEPAD && uiMode == UI_GAME_SETTINGS) uiMode = UI_NORMAL;
  if (newMode == MODE_GAMEPAD && oldMode != MODE_GAMEPAD) {
    disp.page = DPAGE_GAME;
    disp.lastSwitch = millis();
    disp.dirty = true;
    disp.lastDraw = 0;
    showPageToast(DPAGE_GAME);
    return;
  }
  if (oldMode == MODE_GAMEPAD && newMode != MODE_GAMEPAD) {
    if (disp.page == DPAGE_GAME) {
      int back = (int)disp.lastNormalPage;
      if (back < 0 || back >= (int)DPAGE_COUNT || back == (int)DPAGE_GAME) back = (int)DPAGE_STATUS;
      disp.page = (DisplayPage)back;
      if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
      showPageToast((int)disp.page);
    }
    disp.lastSwitch = millis();
    disp.dirty = true;
    disp.lastDraw = 0;
  }
}

void displaySaveSettings() {
  // dispPage 只保存普通页（除游戏页 5 外的 0..7）：在游戏页时保存的是最近一次普通页，重启后不会卡在游戏页
  int savePage = ((int)disp.page == (int)DPAGE_GAME) ? (int)disp.lastNormalPage : (int)disp.page;
  if (savePage < 0 || savePage >= (int)DPAGE_COUNT || savePage == (int)DPAGE_GAME) savePage = 0;
  prefs.putInt("dispPage", savePage);
  prefs.putInt("dispPage2", (int)secondPage);
  prefs.putBool("dispAuto", disp.autoRotate);
  prefs.putInt("dispBright", (int)disp.brightness);
  prefs.putUChar("dispBright2", secondBrightPct);
  // v5.10.12：副屏颜色校准（RGB 增益打包 + 红蓝互换 + 反色）
  prefs.putUInt("dispTone", (uint32_t)secondToneR | ((uint32_t)secondToneG << 8) | ((uint32_t)secondToneB << 16));
  prefs.putBool("dispRgb2", secondSwap);
  prefs.putBool("dispInv2", secondInvert);
  // v5.11.0：收音机 FM（后台播放状态 / 频率 / 主题 / 音量）
  prefs.putBool("radioOn", radioOn);
  prefs.putUShort("radioFreq", radioFreqX10);
  prefs.putUChar("radioStyle", radioStyle);
  prefs.putUChar("radioVol", radioVolume);
}

void displayLoadSettings() {
  int page = prefs.getInt("dispPage", 0);
  if (page < 0 || page >= (int)DPAGE_COUNT || page == (int)DPAGE_GAME) page = 0;   // 游戏页不持久化
  disp.page = (DisplayPage)page;
  disp.lastNormalPage = (DisplayPage)page;
  disp.autoRotate = prefs.getBool("dispAuto", false);
  int bright = prefs.getInt("dispBright", 80);
  if (bright < 0 || bright > 100) bright = 80;
  disp.brightness = (uint8_t)bright;
  int sb = prefs.getInt("dispBright2", (int)TFT2_BRIGHT_DEFAULT);
  if (sb < 0 || sb > 100) sb = (int)TFT2_BRIGHT_DEFAULT;
  secondBrightPct = (uint8_t)sb;
  // v5.10.12：副屏颜色校准（RGB 增益 50..150%，默认 100/100/100；红蓝互换 / 反色默认关）
  {
    const uint32_t tone = prefs.getUInt("dispTone", 0x00646464UL);
    uint8_t tr = (uint8_t)(tone & 0xFF);
    uint8_t tg = (uint8_t)((tone >> 8) & 0xFF);
    uint8_t tb = (uint8_t)((tone >> 16) & 0xFF);
    if (tr < 50 || tr > 150) tr = 100;
    if (tg < 50 || tg > 150) tg = 100;
    if (tb < 50 || tb > 150) tb = 100;
    secondToneR = tr;
    secondToneG = tg;
    secondToneB = tb;
    secondSwap = prefs.getBool("dispRgb2", false);
    secondInvert = prefs.getBool("dispInv2", false);
  }
  // v5.11.0：收音机 FM（旧版本无键时默认关闭 / 106.1MHz 中国之声 / 主题 0 / 音量 80）
  // v5.11.3：新增 NVS radioRegion（地区序号 0..RADIO_REGION_COUNT-1，默认 0 = 北京，旧版本升级后保持原北京电台设置）
  radioOn = prefs.getBool("radioOn", false);
  {
    uint8_t rr = prefs.getUChar("radioRegion", 0);
    if (rr >= RADIO_REGION_COUNT) rr = 0;
    radioRegion = rr;
    uint16_t rf = prefs.getUShort("radioFreq", RADIO_FREQ_DEFAULT_X10);
    if (rf < RADIO_FREQ_MIN_X10 || rf > RADIO_FREQ_MAX_X10) rf = RADIO_FREQ_DEFAULT_X10;
    radioFreqX10 = rf;
    uint8_t rs = prefs.getUChar("radioStyle", 0);
    if (rs >= RADIO_STYLE_COUNT) rs = 0;
    radioStyle = rs;
    uint8_t rv = prefs.getUChar("radioVol", RADIO_VOL_DEFAULT);
    if (rv > 100) rv = RADIO_VOL_DEFAULT;
    radioVolume = rv;
    radioPcState = (radioOn && radioStationIdx() >= 0) ? 1 : 0;
    radioPcStateAt = millis();
    radioPcMsg[0] = '\0';
  }
  // v5.10.3：副屏常驻页面（-1 = 跟随主屏镜像；旧版本无此键时默认跟随）
  int sp = prefs.getInt("dispPage2", -1);
  if (sp < -1 || sp >= (int)DPAGE_COUNT) sp = -1;
  secondPage = (int8_t)sp;
  secondDirty = true;
  secondLastDraw = 0;
  // v5.3：内置动画预设 / 游戏中心当前游戏
  animPreset = prefs.getUChar("animPreset", 0);
  if (animPreset >= ANIM_BUILTIN_COUNT) animPreset = 0;
  // v5.10.11：动画来源偏好（1=离线动图优先，0=内置动画；旧版本无此键时默认 1，保持“有离线动画就自动播放”的旧行为）
  animUseStored = prefs.getUChar("animSrc", 1) != 0;
  gameSel = prefs.getUChar("gameSel", (uint8_t)GAME_SEL_DIRT);
  if (gameSel >= GAME_SEL_COUNT) gameSel = GAME_SEL_DIRT;
  // v5.4/v5.8.1：时钟样式 / 计时蜂鸣 / 倒计时分秒设定 / 倒计时动画 / 报警音效 / 日历样式
  clockStyle = prefs.getUChar("clockStyle", 0);
  if (clockStyle >= CLOCK_STYLE_COUNT) clockStyle = 0;
  clockBeep = prefs.getBool("clockBeep", true);
  uint32_t cdsec = prefs.getUInt("cdSec", 0);
  if (cdsec < 1 || cdsec > 10800) {
    int cdmin = prefs.getInt("cdMin", 5);
    if (cdmin < 1 || cdmin > 180) cdmin = 5;
    cdsec = (uint32_t)cdmin * 60UL;
  }
  cdSetSec = (uint16_t)cdsec;
  cdRemainMs = (uint32_t)cdSetSec * 1000UL;
  countdownStyle = prefs.getUChar("cdStyle", 0);
  if (countdownStyle >= COUNTDOWN_STYLE_COUNT) countdownStyle = 0;
  stopwatchStyle = prefs.getUChar("swStyle", 0);
  if (stopwatchStyle >= STOPWATCH_STYLE_COUNT) stopwatchStyle = 0;
  alarmSound = prefs.getUChar("cdAlarm", 0);
  if (alarmSound >= ALARM_SOUND_COUNT) alarmSound = 0;
  cdAlarmEnabled = prefs.getBool("cdAlarmOn", true);
  clockInfoStyle = prefs.getUChar("clockInfo", 0);
  if (clockInfoStyle >= CLOCK_INFO_STYLE_COUNT) clockInfoStyle = 0;
  // v5.5：音乐播放器样式
  musicStyle = prefs.getUChar("musicStyle", 0);
  if (musicStyle >= MUSIC_STYLE_COUNT) musicStyle = 0;
  // v5.10.0：音乐参数显隐 / 电脑与网络页面样式 / 各游戏仪表样式与参数显隐
  musicVis = prefs.getUChar("musicVis", 0x3F) & 0x3F;
  pcStyle = prefs.getUChar("pcStyle", 0);
  if (pcStyle >= PC_STYLE_COUNT) pcStyle = 0;
  netStyle = prefs.getUChar("netStyle", 0);
  if (netStyle >= NET_STYLE_COUNT) netStyle = 0;
  {
    static const char* const KS[3] = {"gStyle0", "gStyle1", "gStyle2"};
    static const char* const KV[3] = {"gVis0", "gVis1", "gVis2"};
    static const uint8_t DEF_VIS[3] = {0x0F, 0x7F, 0x7F};
    for (int i = 0; i < 3; i++) {
      uint8_t st = prefs.getUChar(KS[i], 0);
      if (st >= GAME_GAUGE_STYLE_COUNT) st = 0;
      gameStyle[i] = st;
      const uint8_t limit = (uint8_t)((1u << gameParamCount((uint8_t)i)) - 1u);
      gameVis[i] = prefs.getUChar(KV[i], DEF_VIS[i]) & limit;
    }
  }
  // v5.8：天气页面样式
  weatherStyle = prefs.getUChar("wxStyle", 0);
  if (weatherStyle >= WEATHER_STYLE_COUNT) weatherStyle = 0;
  // v5.10.6：板载 RGB 灯设置（旧版本无这些键 → 默认呼吸换色 / 天蓝 / 亮度 30 / 音乐律动开）
  {
    const uint8_t rm = prefs.getUChar("rgbMode", (uint8_t)RGB_BREATH_COLOR);
    rgbMode = (rm < RGB_MODE_COUNT) ? rm : (uint8_t)RGB_BREATH_COLOR;
    rgbColor = prefs.getUInt("rgbColor", RGB_DEFAULT_COLOR) & 0xFFFFFFUL;
    const uint8_t rb = prefs.getUChar("rgbBright", RGB_DEFAULT_BRIGHT);
    rgbBright = (rb <= 100) ? rb : RGB_DEFAULT_BRIGHT;
    rgbMusic = prefs.getBool("rgbMusic", true);
    rgbEffectAt = millis();
    rgbHuePhase = 0.0f;
    rgbFlash = 0.0f;
    rgbBeatPrev = 0.0f;
    rgbLastOutValid = false;
    rgbNextSendAt = 0;
  }
  displayApplyBrightness();
  displayApplySecondCal();   // v5.10.12：副屏颜色校准（红蓝顺序 / 反色 / RGB 增益 LUT）
  disp.lastSwitch = millis();
  disp.lastDraw = 0;
  disp.dirty = true;
}

void displayInit() {
  disp.present = false;
  disp.canvasReady = false;
  ui = reinterpret_cast<lgfx::LovyanGFX*>(&tft);

  tft.init();
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(rgb565(0, 0, 0));

#if TFT2_ENABLE
  // 第二块屏与屏幕 1 共用 RST，用 init_without_reset() 初始化：ST7735S 初始化指令自带 SWRESET，
  // 只会复位第二块屏，不会影响已初始化的屏幕 1。
  tft2.init_without_reset();
  tft2.setRotation(TFT_ROTATION);
  tft2.fillScreen(rgb565(0, 0, 0));
#endif

  // v5.6.1：离屏画布优先放内部 SRAM（160x128x16bit = 40KB），绘制与 SPI 推屏都远快于 PSRAM；
  // 仅当内部堆偏紧（WiFi / 天气缓存等需要余量）时才退回 PSRAM，都失败就直接画 tft
  canvas.setColorDepth(16);
  bool ok = false;
  disp.canvasPsram = false;
  if (ESP.getFreeHeap() > 120UL * 1024UL) {
    canvas.setPsram(false);
    ok = (canvas.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
    if (!ok) canvas.deleteSprite();
  }
  if (!ok && psramFound()) {
    canvas.setPsram(true);
    ok = (canvas.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
    if (ok) disp.canvasPsram = true;
    else canvas.deleteSprite();
  }
  if (!ok) {
    canvas.setPsram(false);
    ok = (canvas.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
  }
  disp.canvasReady = ok;
  if (ok) ui = reinterpret_cast<lgfx::LovyanGFX*>(&canvas);

#if TFT2_ENABLE
  // v5.10.3：副屏常驻离屏画布。优先 PSRAM（40KB，不挤占内部 SRAM 给 WiFi / HTTPS 留余量），
  // 无 PSRAM 且内部堆充足时才放内部 SRAM；都失败则副屏常驻时直接绘制到 tft2。
  canvas2Ready = false;
  canvas2.setColorDepth(16);
  bool ok2 = false;
  if (psramFound()) {
    canvas2.setPsram(true);
    ok2 = (canvas2.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
    if (!ok2) canvas2.deleteSprite();
  }
  if (!ok2 && ESP.getFreeHeap() > 120UL * 1024UL) {
    canvas2.setPsram(false);
    ok2 = (canvas2.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
    if (!ok2) canvas2.deleteSprite();
  }
  canvas2Ready = ok2;
  // v5.10.12：副屏颜色校准中间帧（40KB，优先 PSRAM；无 PSRAM 且内部堆充足时才放内部 SRAM）
  secondToneBuf = nullptr;
  if (psramFound()) {
    secondToneBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!secondToneBuf && ESP.getFreeHeap() > 120UL * 1024UL) {
    secondToneBuf = reinterpret_cast<uint8_t*>(malloc(ANIM_FRAME_BYTES));
  }
  // v5.10.12：16 位整像素校准查表（128KB，仅 PSRAM 可用时分配；失败则热路径退回逐像素计算）
  secondToneMap = nullptr;
  if (psramFound()) {
    secondToneMap = reinterpret_cast<uint16_t*>(heap_caps_malloc(65536UL * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
#endif
  displaySecondActive = false;

  // 动画帧缓冲：优先 PSRAM，失败退回内部 RAM；都失败则只有内置动画，ANIMSTREAM 报错
  animFrameBuf = nullptr;
  if (psramFound()) {
    animFrameBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!animFrameBuf) {
    animFrameBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_8BIT));
  }
  if (!animFrameBuf) {
    animFrameBuf = reinterpret_cast<uint8_t*>(malloc(ANIM_FRAME_BYTES));
  }
  // v5.10.0：双缓冲接收。串口数据先写入 animRxBuf，收满整帧后与 animFrameBuf 交换，
  // 避免原实现中“下一帧写到一半”的缓冲区被显示/保存读到，导致离线动画画面撕裂。
  animRxBuf = nullptr;
  if (psramFound()) {
    animRxBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!animRxBuf && ESP.getFreeHeap() > 160UL * 1024UL) {
    animRxBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_8BIT));
  }
  if (!animRxBuf) animRxBuf = animFrameBuf;   // 内存不足时退回单缓冲（旧行为）

  animHasFrame = false;
  animFrameDirty = false;
  animStreamActive = false;
  animParseState = ANIM_WAIT_SYNC0;
  animPayloadRead = 0;
  animFramesReceived = 0;
  animFramesDropped = 0;

  disp.brightness = 80;
  disp.dirty = true;
  disp.lastDraw = 0;
  disp.lastSwitch = millis();
  rgbInit();             // v5.10.6：板载 WS2812 RGB 灯（复用副屏背光 / CS 引脚时先接管引脚并发送黑帧，清掉复位后的常白）
  disp.present = true;   // 写屏 SPI 无法回读探测，初始化流程完成即视为可用
}

// 启动画面（v5.2 重设计：渐变背景 + 中心品牌卡片 + 胶囊状态栏 + 渐变进度条）
void drawSplashFrame() {
  if (!disp.present) return;
  drawBackdrop();
  // 顶部 / 底部霓虹渐变线
  for (int x = 0; x < TFT_WIDTH; x += 8) {
    const int w = (x + 8 <= TFT_WIDTH) ? 8 : TFT_WIDTH - x;
    ui->fillRect(x, 0, w, 3, blend565(C_BLUE, C_PURPLE, (uint8_t)(x * 255 / (TFT_WIDTH - 1))));
    ui->fillRect(x, TFT_HEIGHT - 3, w, 3, blend565(C_PURPLE, C_CYAN, (uint8_t)(x * 255 / (TFT_WIDTH - 1))));
  }

  // 品牌卡片
  drawCard(10, 16, 140, 72, C_CARD, blend565(C_BLUE, C_LINE, 120), 8);
  ui->fillRoundRect(10, 16, 140, 3, 2, blend565(C_BLUE, C_PURPLE, 130));
  // 顶部小徽标
  ui->fillRoundRect(62, 23, 36, 12, 6, C_NAVY);
  ui->drawRoundRect(62, 23, 36, 12, 6, blend565(C_BLUE, C_TEXT, 80));
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_TEXT, C_NAVY);
  ui->drawString("ESP32-S3", 80, 29);

  drawCn(TFT_WIDTH / 2, 41, "宏键盘 · 三模控制器", C_TEXT, C_CARD, lgfx::textdatum_t::middle_center);

  // 版本胶囊
  ui->fillRoundRect(55, 51, 50, 17, 8, C_BLUE);
  ui->fillRoundRect(57, 52, 46, 3, 2, blend565(C_BLUE, C_TEXT, 110));
  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_TEXT, C_BLUE);
  ui->drawString("V" FW_VERSION, TFT_WIDTH / 2, 60);

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_DIM, C_CARD);
  ui->drawString("ST7735S 160X128  LovyanGFX", TFT_WIDTH / 2, 78);
}

// 启动画面（动态部分）：状态胶囊 + 渐变进度条 + 百分比
void displaySplashProgress(int pct, const char* status) {
  if (!disp.present) return;
  pct = clampInt(pct, 0, 100);

  // 状态胶囊
  ui->fillRoundRect(14, 93, 132, 17, 8, C_HEADER);
  ui->drawRoundRect(14, 93, 132, 17, 8, C_LINE);
  char sbuf[48];
  fitUtf8(sbuf, sizeof(sbuf), status ? status : "", 14, true);
  drawCn(22, 101, sbuf, C_TEXT, C_HEADER, lgfx::textdatum_t::middle_left);
  char pb[8];
  snprintf(pb, sizeof(pb), "%d%%", pct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::middle_right);
  ui->setTextColor(pct >= 100 ? C_GREEN : C_CYAN, C_HEADER);
  ui->drawString(pb, 140, 101);

  // 进度条（圆角底槽 + 填充高光）
  drawBar(14, 114, 132, 8, pct, pct >= 100 ? C_GREEN : C_CYAN, C_PANEL2);
  ui->drawRoundRect(14, 114, 132, 8, 4, C_LINE);
  uiPush();
}

// ================= v5.0 系统 / 网络设置（NVS 读写）与 LED =================
void loadSystemSettings() {
  wifiOn = prefs.getBool("wifiOn", true);
  wifiSsid = prefs.getString("wifiSsid", "");
  wifiPass = prefs.getString("wifiPass", "");
  wxOn = prefs.getBool("wxOn", true);
  wxCity = prefs.getString("wxCity", "");
  wxLat = prefs.getString("wxLat", "");
  wxLon = prefs.getString("wxLon", "");
  wxInterval = prefs.getInt("wxInterval", 15);
  if (wxInterval < 5) wxInterval = 5;
  if (wxInterval > 120) wxInterval = 120;
  tzRule = prefs.getString("tz", "CST-8");
  if (tzRule.length() == 0) tzRule = "CST-8";
  ledEnabled = prefs.getBool("ledOn", true);
  bootStyle = prefs.getUChar("bootStyle", 0);
  if (bootStyle >= BOOT_STYLE_COUNT) bootStyle = 0;
  // v5.8.2：SSID / 城市不再 trim（十六进制字段可保留首尾空格）；经纬度仍去除空白
  wxLat.trim();
  wxLon.trim();
}

void saveNetSettings() {
  prefs.putBool("wifiOn", wifiOn);
  prefs.putString("wifiSsid", wifiSsid);
  prefs.putString("wifiPass", wifiPass);
  prefs.putBool("wxOn", wxOn);
  prefs.putString("wxCity", wxCity);
  prefs.putString("wxLat", wxLat);
  prefs.putString("wxLon", wxLon);
  prefs.putInt("wxInterval", wxInterval);
  prefs.putString("tz", tzRule);
}

// ================= v5.8.2 重启原因 / 异常计数 / 任务看门狗 =================
static const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "poweron";
    case ESP_RST_EXT:      return "ext";
    case ESP_RST_SW:       return "sw";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_INT_WDT:  return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT:      return "wdt";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO:     return "sdio";
    default:               return "unknown";
  }
}

// 在 prefs.begin() 之后调用：记录重启原因、累计启动次数、连续异常次数；连续异常过多时本次进入安全启动
void resetDiagInit() {
  const esp_reset_reason_t r = esp_reset_reason();
  resetReasonStr = resetReasonName(r);
  bootCount = prefs.getUInt("bootCount", 0) + 1;
  prefs.putUInt("bootCount", bootCount);
  crashStreak = prefs.getUInt("crashStreak", 0);
  const bool abnormal = (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT ||
                         r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_BROWNOUT);
  if (abnormal) {
    crashStreak++;
    prefs.putUInt("crashStreak", crashStreak);
  }
  safeModeBoot = (crashStreak >= CRASH_STREAK_SAFE_MODE);
  bootStableMarked = false;
  Serial.printf("[BOOT] reset=%s abnormal=%d bootCount=%lu crashStreak=%lu safeMode=%d\n",
                resetReasonStr, abnormal ? 1 : 0, (unsigned long)bootCount,
                (unsigned long)crashStreak, safeModeBoot ? 1 : 0);
}

// 主循环任务看门狗：默认 15 秒未喂狗触发 panic 重启，由复位原因计数兜底进入安全启动
void watchdogInit() {
#if defined(ESP_IDF_VERSION) && (ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0))
  esp_task_wdt_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.timeout_ms = LOOP_WDT_TIMEOUT_MS;
  cfg.idle_core_mask = 0;
  cfg.trigger_panic = true;
  esp_err_t err = esp_task_wdt_init(&cfg);
  if (err == ESP_ERR_INVALID_STATE) {
    esp_task_wdt_reconfigure(&cfg);
  }
#else
  esp_err_t err = esp_task_wdt_init((LOOP_WDT_TIMEOUT_MS + 999UL) / 1000UL, true);
  (void)err;
#endif
  if (esp_task_wdt_status(NULL) != ESP_OK) {
    esp_task_wdt_add(NULL);
  }
  esp_task_wdt_reset();
}

void watchdogFeed() {
  esp_task_wdt_reset();
}

static void initUsbIdentity() {
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(usbSerial, sizeof(usbSerial), "MP-%04X%04X%04X",
           (unsigned int)((mac >> 32) & 0xFFFFu),
           (unsigned int)((mac >> 16) & 0xFFFFu),
           (unsigned int)(mac & 0xFFFFu));
}

// 两颗模式 LED：宏=LED1 亮；手柄=LED2 亮；键盘映射 / 模式错误=双亮；其它=全灭。
// ledEnabled=false（菜单“LED 指示灯”关闭）时全部熄灭。
void applyModeLeds() {
  if (!ledEnabled) {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, LOW);
    return;
  }
  if (currentMode == MODE_MACRO) {
    digitalWrite(LED_MACRO, HIGH);
    digitalWrite(LED_GAMEPAD, LOW);
  } else if (currentMode == MODE_GAMEPAD) {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, HIGH);
  } else if (currentMode == MODE_NEUTRAL || currentMode == MODE_ERROR) {
    digitalWrite(LED_MACRO, HIGH);
    digitalWrite(LED_GAMEPAD, HIGH);
  } else {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, LOW);
  }
}

// ================= v5.10.3 副屏常驻绘制 =================
// 绘制固定页面内容（不含弹窗 / 通知 / 秒表倒计时全屏等主屏浮层）；调用前 ui 已切到副屏画布。
static void drawFixedPageContent(int page, uint32_t now) {
  switch (page) {
    case DPAGE_PC:      drawPcPage(now); break;
    case DPAGE_WEATHER: drawWeatherPage(now); break;
    case DPAGE_NET:     drawNetPage(now); break;
    case DPAGE_GAME:    drawGamePage(now); break;
    case DPAGE_MUSIC:   drawMusicPage(now); break;
    case DPAGE_RADIO:   drawRadioPage(now); break;
    case DPAGE_CLOCK:   drawClockPage(now); break;   // 副屏始终显示表盘，不跟随秒表 / 倒计时全屏界面
    case DPAGE_TERM:    drawTermPage(now); break;
    case DPAGE_STATUS:
    default:            drawStatusPage(now); break;
  }
}

// 副屏调度：主屏打开菜单 / 全屏工具 / 推送弹窗时仍持续刷新；仅在常驻模式（secondPage 0..7）生效。
static void secondScreenTick(uint32_t now) {
#if TFT2_ENABLE
  if (!displaySecondActive || secondPage < 0 || secondPage >= (int)DPAGE_COUNT) return;
  const int page = (int)secondPage;

  // 动画页：有电脑推来的自定义帧时保持显示最新帧（displayPushAnimFrameFrom 会同步推送）；
  // 否则若选中离线动图（PSRAM 整段缓存可用）由副屏独立循环播放；未选中离线动图 / 文件缺失时播放内置动画。
  if (page == (int)DPAGE_ANIM) {
    if (animHasFrame && animFrameBuf) {
      if (secondDirty) {
        secondDirty = false;
        secondLastDraw = now;
        secondTonePush(animFrameBuf);
      }
      return;
    }
    if (animStreamActive) return;   // 等待第一帧
    if (animOfflineSelected() && !animStoreCacheTried) animStoreCacheLoad();
    const bool storedCache = (animOfflineSelected() && animStoreCache && animStoreCacheFrames == animStoredFrames && animStoredFrames > 0);
    if (storedCache) {
      // 主屏也在动画页时由主屏播放循环统一推双屏（displayPushAnimFrameFrom 会推 tft2），避免重复推屏；
      // 主屏在其他页面 / 菜单时，副屏在这里独立播放离线 GIF。
      if (disp.page == DPAGE_ANIM) return;
      const uint32_t period = 1000UL / (uint32_t)(animStoredFps ? animStoredFps : 10);
      if ((int32_t)(now - secondAnimNextAt) >= 0) {
        if ((uint32_t)(now - secondAnimNextAt) > period * 2UL) secondAnimNextAt = now + period;
        else secondAnimNextAt += period;
        const uint16_t idx = (uint16_t)(secondAnimIdx % animStoredFrames);
        secondAnimIdx = (uint16_t)((idx + 1) % animStoredFrames);
        secondDirty = false;
        secondLastDraw = now;
        secondTonePush(animStoreCache + (size_t)idx * ANIM_FRAME_BYTES);
      }
      return;
    }
  }

  uint32_t interval = 1000;
  switch (page) {
    case DPAGE_PC:      interval = pcStats.valid ? (pcStyle >= 4 ? 100 : 1000) : 500; break;
    case DPAGE_WEATHER: interval = weatherInfo.valid ? 40 : 80; break;
    case DPAGE_NET:     interval = 1000; break;
    case DPAGE_GAME:    interval = 33; break;
    case DPAGE_MUSIC:   interval = 40; break;
    case DPAGE_RADIO:   interval = 50; break;
    case DPAGE_CLOCK:   interval = 50; break;
    case DPAGE_TERM:    interval = 1000; break;
    case DPAGE_ANIM:    interval = 1000UL / 15UL; break;
    case DPAGE_STATUS:
    default:            interval = 1000; break;
  }
  const bool due = (uint32_t)(now - secondLastDraw) >= interval;
  if (!due && !secondDirty) return;
  secondDirty = false;
  secondLastDraw = now;

  lgfx::LovyanGFX* saved = ui;
  if (canvas2Ready) {
    ui = reinterpret_cast<lgfx::LovyanGFX*>(&canvas2);
    if (page == (int)DPAGE_ANIM) drawBuiltinAnim(now);
    else drawFixedPageContent(page, now);
    if (secondToneActive() && secondToneBuf && canvas2.getBuffer()) {
      secondTonePush(canvas2.getBuffer());
    } else {
      canvas2.pushSprite(&tft2, 0, 0);
    }
  } else {
    ui = reinterpret_cast<lgfx::LovyanGFX*>(&tft2);
    if (page == (int)DPAGE_ANIM) drawBuiltinAnim(now);
    else drawFixedPageContent(page, now);
  }
  ui = saved;
#else
  (void)now;
#endif
}

// 屏幕主循环：菜单优先；否则自动轮播 / 按需重绘当前页 / 推送动画帧
void displayTick(uint32_t now) {
  if (!disp.present) return;

  // v5.10.3：副屏常驻先刷新，保证主屏打开菜单 / 弹窗 / 时钟工具时副屏仍独立持续显示
  secondScreenTick(now);

  // v5.7/v5.8：模式 / 切页弹窗生命周期——到期后清除状态并强制重绘一次当前页面以擦除弹窗
  const bool modeAlive = modeToastActive(now);
  const bool pageAlive = pageToastActive(now);
  const bool overlayAlive = modeAlive || pageAlive;
  bool overlaySliding = false;
  if ((modeToastMode != MODE_NONE && !modeAlive) || (pageToastPage >= 0 && !pageAlive)) {
    if (modeToastMode != MODE_NONE && !modeAlive) modeToastMode = MODE_NONE;
    if (pageToastPage >= 0 && !pageAlive) { pageToastPage = -1; pageToastUntil = 0; }
    disp.dirty = true;
    disp.lastDraw = 0;
    menuNeedsRedraw = true;
    if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  } else if (overlayAlive) {
    uint32_t remain, dur;
    if (modeAlive) { remain = (uint32_t)(modeToastUntil - now); dur = MODE_TOAST_MS; }
    else { remain = (uint32_t)(pageToastUntil - now); dur = PAGE_TOAST_MS; }
    const uint32_t age = (remain < dur) ? (dur - remain) : 0;
    overlaySliding = (age < 220UL);
  }

  // 系统菜单打开：只绘制菜单界面，暂停自动轮播与其他页面刷新
  // v5.6.1：菜单内容静态，仅在菜单变化或底部临时提示（1.8s）显示期间重绘；
  // 提示到期后 +150ms 内再补绘一次恢复默认底栏，不再无脑 120ms 轮询
  if (uiMode != UI_NORMAL) {
    const bool toastAlive = menuToast[0] && (int32_t)(menuToastUntil + 150UL - now) > 0;
    const bool slideTick = (overlaySliding || assistantOverlaySliding(now)) && (uint32_t)(now - disp.lastDraw) >= 30UL;
    if (menuNeedsRedraw || (toastAlive && (uint32_t)(now - disp.lastDraw) >= 120UL) || slideTick) {
      disp.lastDraw = now;
      disp.dirty = false;
      drawMenuScreen(now);
    }
    return;
  }

  // 自动轮播：推流期间 / 秒表倒计时全屏界面期间暂停；不写 NVS，避免频繁磨 Flash
  if (disp.autoRotate && !animStreamActive && clockToolView == 0 &&
      (uint32_t)(now - disp.lastSwitch) >= DISPLAY_AUTO_ROTATE_MS) {
    cycleDisplayPage(1, false, false);
  }

  if (disp.page == DPAGE_ANIM) {
    if (animFrameDirty && animHasFrame && animFrameBuf) {
      animFrameDirty = false;
      disp.dirty = false;
      disp.lastDraw = now;
      displayPushAnimFrame();
      return;
    }
    if (animHasFrame) {                 // 保持最后一帧自定义画面；弹窗 / 通知 / OTA 浮层动画期间补推几帧
      if ((overlaySliding || assistantOverlayAnimating(now)) && (uint32_t)(now - disp.lastDraw) >= 30UL) {
        disp.lastDraw = now;
        displayPushAnimFrame();
      }
      return;
    }
    if (animStreamActive) return;       // 正在收流：先不抢 SPI，等第一帧
    // v5.9.0：LittleFS 离线动画循环播放
    // v5.9.2：整段动画缓存到 PSRAM 后直接推帧（不卡顿）；按固定节拍调度，不再把读帧 / 推帧耗时叠加到帧间隔；
    //         无 PSRAM 时回退逐帧读 Flash（同样固定节拍）
    // v5.10.11：只有选中离线动图（animUseStored）时才播放；切到内置动画后离线文件保留但不再播放
    if (!animHasFrame && animOfflineSelected() && (animFrameBuf || animStoreCache) && animStoredFrames > 0) {
      if (!animStoreCacheTried) animStoreCacheLoad();
      const bool useCache = (animStoreCache && animStoreCacheFrames == animStoredFrames);
      const uint32_t period = 1000UL / (uint32_t)(animStoredFps ? animStoredFps : 10);
      // 通知 / OTA 浮层滑入滑出期间，按 ~30fps 补推当前帧让动画跟手
      if ((overlaySliding || assistantOverlayAnimating(now)) && (uint32_t)(now - disp.lastDraw) >= 33UL) {
        disp.lastDraw = now;
        const uint16_t shownIdx = (uint16_t)((animStorePlayIdx + animStoredFrames - 1) % animStoredFrames);
        if (useCache) displayPushAnimFrameFrom(animStoreCache + (size_t)shownIdx * ANIM_FRAME_BYTES);
        else if (animStoreLoadFrame(shownIdx)) displayPushAnimFrame();
        return;
      }
      if ((int32_t)(now - animStoreNextAt) >= 0) {
        const uint16_t idx = animStorePlayIdx;
        // 固定节拍：在上一帧目标时间上累加 period；如果已经落后超过 2 个周期（卡顿 / 切页）则重新对齐
        if ((uint32_t)(now - animStoreNextAt) > period * 2UL) animStoreNextAt = now + period;
        else animStoreNextAt += period;
        if (useCache) {
          animStorePlayIdx = (uint16_t)((animStorePlayIdx + 1) % animStoredFrames);
          disp.lastDraw = now;
          disp.dirty = false;
          displayPushAnimFrameFrom(animStoreCache + (size_t)idx * ANIM_FRAME_BYTES);
          return;
        }
        if (animStoreLoadFrame(idx)) {
          animStorePlayIdx = (uint16_t)((animStorePlayIdx + 1) % animStoredFrames);
          disp.lastDraw = now;
          disp.dirty = false;
          displayPushAnimFrame();
          return;
        } else {
          animStoredActive = false;
          animStoreCacheFree();
        }
      }
      return;
    }
    if ((uint32_t)(now - disp.lastDraw) >= (1000UL / DISPLAY_ANIM_FPS)) {
      disp.lastDraw = now;
      disp.dirty = false;
      drawAnimPage(now);
    }
    return;
  }

  // v5.6.1：按页面内容决定刷新周期——静态页不再高频重绘，状态变化仍由 disp.dirty 立即触发
  uint32_t interval = 1000;                        // 状态页：仅“运行时长”每秒变化，按键 / 模式变化走 dirty
  if (disp.page == DPAGE_PC) interval = pcStats.valid ? (pcStyle >= 4 ? 100 : 1000) : 500;   // 新增 PC 样式 10fps 动画，旧样式保持 1s
  else if (disp.page == DPAGE_WEATHER) interval = weatherInfo.valid ? 40 : 80;   // v5.8：天气页 25fps 实时动画（4 套样式）
  else if (disp.page == DPAGE_NET) interval = 1000;                       // 网络页：时钟秒级刷新，原 500ms 会同一秒内重复重绘
  else if (disp.page == DPAGE_GAME) interval = 33;  // v5.2：游戏仪表 / 等待动画约 30 fps
  else if (disp.page == DPAGE_MUSIC) interval = 40;   // v5.6：频谱 / 歌词 / 黑胶动画约 25fps
  else if (disp.page == DPAGE_RADIO) interval = 50;   // v5.11.0：收音机主题 20fps（刻度指针 / 频谱 / 节拍光环）
  else if (disp.page == DPAGE_CLOCK) interval = (clockToolView != 0) ? 33 : 50;   // v5.8 表盘 20fps（翻页扫光 / 辉光闪烁 / 秒胶囊）；秒表 / 倒计时 30fps
  else if (disp.page == DPAGE_TERM) interval = 1000;   // v5.12.0：终端页静态文本，新行到达走 disp.dirty 立即重绘

  const bool due = (uint32_t)(now - disp.lastDraw) >= interval;
  const bool urgent = disp.dirty && (uint32_t)(now - disp.lastDraw) >= 35;
  const bool slideTick = overlaySliding && (uint32_t)(now - disp.lastDraw) >= 30UL;
  if (!due && !urgent && !slideTick) return;

  disp.lastDraw = now;
  disp.dirty = false;
  drawCurrentPage(now);
}

// ================= v5.0 WiFi 连接状态机 + NTP 校时 =================
const uint32_t WIFI_CONNECT_TIMEOUT_MS = 25000;   // 单次连接超时
const uint32_t WIFI_RETRY_INTERVAL_MS  = 15000;   // 连接失败后的重试间隔
static const char* NTP_SERVER1 = "ntp.aliyun.com";
static const char* NTP_SERVER2 = "ntp.tencent.com";
static const char* NTP_SERVER3 = "pool.ntp.org";

// ================= v5.11.2 本地时钟：联网 NTP 只做校准，时间保存在本地（NVS）断网 / 重启后继续走时 =================
// 说明：ESP32-S3 没有带电池的外部 RTC，但内部定时器在通电期间持续计时。校时一次后把 epoch 存到 NVS `timeEpoch`，
// 启动时恢复并继续由内部定时器推进——断网 / 关闭 WiFi / 重启都不再显示「等待校时...」，WiFi 连上后 NTP 自动校准。
const time_t   TIME_VALID_MIN = 1700000000;         // 2023-11-15 起视为有效时间（与 formatLocalTime / 时钟页判断一致）
const time_t   TIME_MANUAL_MAX = 2500000000;        // 手动 TIME epoch= 上限（2049-03）
const uint32_t TIME_SAVE_INTERVAL_MS = 60000UL;     // 每 60 秒把当前时间写回 NVS（掉电 / 重启最多回退 1 分钟）
uint8_t  timeSource = 0;        // 0 未校时 / 1 本地保存恢复(local) / 2 NTP 联网校准(ntp) / 3 串口手动设置(manual)
bool     timeNtpSynced = false; // 本次运行期间是否收到过 NTP 校准
bool     timeSntpAwaiting = false; // 本次启动 SNTP 后是否等待一次“同步完成”事件（WiFi 重连 / 改时区重新校准时置位）
time_t   timeSavedEpoch = 0;    // 最近写入 NVS 的时间（timeEpoch）
uint32_t timeLastSaveMs = 0;    // 最近一次写入 NVS 的 millis

const char* timeSourceName() {
  switch (timeSource) {
    case 2: return "ntp";
    case 3: return "manual";
    case 1: return "local";
    default: return "none";
  }
}

// 应用 POSIX 时区规则（NVS tz，默认 CST-8）；断网启动时也需要它才能正确显示本地时间
void timeApplyTz() {
  setenv("TZ", tzRule.c_str(), 1);
  tzset();
}

void timeSetSystemEpoch(time_t epoch) {
  struct timeval tv;
  tv.tv_sec = (time_t)epoch;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
}

// 把当前系统时间写入 NVS（timeEpoch）：NTP 校准 / 手动设置后立即保存，运行期间每 60 秒保存一次，重启前也会调用
void timeSaveNow(bool force) {
  const time_t nowT = time(nullptr);
  if (nowT < TIME_VALID_MIN) return;
  if (!force && timeSavedEpoch >= TIME_VALID_MIN && nowT == timeSavedEpoch) return;
  prefs.putUInt("timeEpoch", (uint32_t)nowT);
  static uint32_t saveCount = 0;
  saveCount++;
  (void)saveCount;
  timeSavedEpoch = nowT;
  timeLastSaveMs = millis();
}

// 启动时恢复本地时间（在 loadSystemSettings 之后调用）：先应用时区，再用 NVS 保存的 timeEpoch 设定系统时钟；
// 若系统时钟已经有更晚的有效时间（软重启可能保留）则保持不回拨。恢复后即使不联网也正常走时。
void timeLocalInit() {
  timeApplyTz();
  const uint32_t saved = prefs.getUInt("timeEpoch", 0);
  timeSavedEpoch = (saved >= (uint32_t)TIME_VALID_MIN) ? (time_t)saved : 0;
  const time_t cur = time(nullptr);
  if (timeSavedEpoch >= TIME_VALID_MIN) {
    if (cur < TIME_VALID_MIN || (cur + 5) < timeSavedEpoch) timeSetSystemEpoch(timeSavedEpoch);
    timeSource = 1;
  } else if (cur >= TIME_VALID_MIN) {
    timeSavedEpoch = cur;
    timeSource = 1;
  }
  timeLastSaveMs = millis();
}

// 主循环周期调用：检测 lwIP SNTP 校准完成 → 立即写 NVS；时间有效时每 60 秒写一次 NVS。
// 断网时 SNTP 无状态变化，系统时钟继续由内部定时器推进（time(nullptr) 正常递增）。
void timeKeepTick(uint32_t now) {
  static bool prevSntpCompleted = false;
  const bool sntpCompleted = (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED);
  const time_t nowT = time(nullptr);
  if (sntpCompleted && (!prevSntpCompleted || timeSntpAwaiting) && nowT >= TIME_VALID_MIN) {
    timeSntpAwaiting = false;
    timeNtpSynced = true;
    timeSource = 2;
    timeSaveNow(true);
    disp.dirty = true;
    txEventf("TIME:NTP=%ld", (long)nowT);
  }
  prevSntpCompleted = sntpCompleted;
  if (nowT >= TIME_VALID_MIN && (uint32_t)(now - timeLastSaveMs) >= TIME_SAVE_INTERVAL_MS) {
    timeSaveNow(true);
  }
}

// TIME? → 本地时钟状态（v5.11.2）
void cmdTimeQuery() {
  const time_t nowT = time(nullptr);
  const bool valid = (nowT >= TIME_VALID_MIN);
  char tbuf[24] = "";
  char ubuf[24] = "";
  if (valid) {
    formatLocalTime("%Y-%m-%d %H:%M:%S", tbuf, sizeof(tbuf));
    struct tm g;
    gmtime_r(&nowT, &g);
    strftime(ubuf, sizeof(ubuf), "%Y-%m-%d %H:%M:%S", &g);
  }
  String j;
  j.reserve(300);
  j = "{\"valid\":"; j += valid ? "true" : "false";
  j += ",\"epoch\":"; j += String((unsigned long)(valid ? (uint32_t)nowT : 0));
  j += ",\"local\":\""; j += tbuf; j += "\"";
  j += ",\"utc\":\""; j += ubuf; j += "\"";
  j += ",\"tz\":\""; j += jsonEscape(tzRule.c_str()); j += "\"";
  j += ",\"source\":\""; j += timeSourceName(); j += "\"";
  j += ",\"ntpSynced\":"; j += timeNtpSynced ? "true" : "false";
  j += ",\"savedEpoch\":"; j += String((unsigned long)((timeSavedEpoch >= TIME_VALID_MIN) ? (uint32_t)timeSavedEpoch : 0));
  j += ",\"saveAgeSec\":"; j += String((unsigned long)((millis() - timeLastSaveMs) / 1000UL));
  j += ",\"saveIntervalSec\":"; j += String((unsigned long)(TIME_SAVE_INTERVAL_MS / 1000UL));
  j += "}";
  txJson(j);
}

// TIME epoch=1700000000..2500000000（别名 set=）：手动校准本地时间并立即保存到 NVS（source=manual）
void cmdTime(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  long long newEpoch = -1;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "epoch" || k == "set") {
      if (!v.length() || v.length() > 10) { txErr("bad epoch"); return; }
      long long ev = 0;
      for (size_t c = 0; c < v.length(); c++) {
        const char ch = v[c];
        if (ch < '0' || ch > '9') { txErr("bad epoch"); return; }
        ev = ev * 10 + (ch - '0');
      }
      if (ev < (long long)TIME_VALID_MIN || ev > (long long)TIME_MANUAL_MAX) { txErr("bad epoch"); return; }
      newEpoch = ev;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (newEpoch < 0) { txErr("missing epoch"); return; }
  timeSetSystemEpoch((time_t)newEpoch);
  timeApplyTz();
  timeSource = 3;
  timeNtpSynced = false;
  timeSntpAwaiting = false;
  timeSaveNow(true);
  disp.dirty = true;
  disp.lastDraw = 0;
  menuNeedsRedraw = true;
  txEventf("TIME:SET=%ld", (long)newEpoch);
  txOk();
}

// 启动 SNTP 校时（POSIX TZ 规则默认 CST-8 = 北京时间 UTC+8，可在配置工具修改）
void startNtpSync() {
  timeApplyTz();
  timeSntpAwaiting = true;   // v5.11.2：等待本次 SNTP 同步完成事件（即使 status 之前是 COMPLETED 也能触发校准保存）
  configTzTime(tzRule.c_str(), NTP_SERVER1, NTP_SERVER2, NTP_SERVER3);
}

void wifiSetState(WifiState st, uint32_t now) {
  if (wifiState == st) return;
  wifiState = st;
  wifiStateSince = now;
  disp.dirty = true;
  menuNeedsRedraw = true;
}

static void wifiBeginConnect(uint32_t now) {
  if (wifiSsid.length() == 0) {
    wifiSetState(WS_OFF, now);
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  wifiAttemptAt = now;
  wifiSetState(WS_CONNECTING, now);
}

// WiFi 状态机（非阻塞，在 loop 中周期调用）：
//   OFF / FAILED → 等待重试时间到 → CONNECTING → CONNECTED
//   CONNECTING 超过 25 秒未连上 → FAILED，15 秒后重试
//   CONNECTED 期间掉线 → 2 秒后重连
//   已保存到 NVS 的 SSID / 密码每次上电自动使用，不需要重新配置
void wifiTick(uint32_t now) {
  // v5.8.2 安全启动：连续异常重启后本次保持 WiFi 关闭，直到用户手动开启（WIFI on=1 / WIFI connect / 菜单）
  if (safeModeBoot) {
    if (wifiState != WS_OFF) {
      WiFi.disconnect(true, false);
      WiFi.mode(WIFI_OFF);
      wifiSetState(WS_OFF, now);
    }
    return;
  }
  // 总开关关闭或 SSID 为空：断开射频，进入 OFF
  if (!wifiOn || wifiSsid.length() == 0) {
    if (wifiState != WS_OFF) {
      WiFi.disconnect(true, false);
      WiFi.mode(WIFI_OFF);
      wifiSetState(WS_OFF, now);
    }
    wifiReconnectReq = false;
    return;
  }

  // 配置变更后要求立即重连
  if (wifiReconnectReq) {
    wifiReconnectReq = false;
    WiFi.disconnect(false, false);
    wifiRetryAt = now;
    wifiSetState(WS_FAILED, now);
  }

  switch (wifiState) {
    case WS_OFF:
    case WS_FAILED:
      if ((int32_t)(now - wifiRetryAt) >= 0) wifiBeginConnect(now);
      break;

    case WS_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        wifiConnects++;
        wifiEverConnected = true;
        wifiSetState(WS_CONNECTED, now);
        startNtpSync();          // 连上后立即触发 NTP 校时（后台 SNTP，不阻塞）
        wxNextDueAt = 0;         // 连上后立即拉取一次天气
        wxForceRefresh = true;   // 首次获取不受刷新间隔限制
      } else if ((uint32_t)(now - wifiAttemptAt) >= WIFI_CONNECT_TIMEOUT_MS) {
        wifiFailures++;
        WiFi.disconnect(false, false);
        wifiRetryAt = now + WIFI_RETRY_INTERVAL_MS;
        wifiSetState(WS_FAILED, now);
      }
      break;

    case WS_CONNECTED:
      if (WiFi.status() != WL_CONNECTED) {
        // 掉线：2 秒后重新发起连接；连续失败会走 15 秒重试间隔
        wifiDisconnects++;
        WiFi.disconnect(false, false);
        wifiRetryAt = now + 2000UL;
        wifiSetState(WS_FAILED, now);
      }
      break;
  }
}

// ================= v5.1/v5.3 游戏中心：UDP 遥测接收（DiRT 20778 + pc-agent 20779） =================
void gameUdpStart() {
  if (!gameUdpRunning && gameUdp.begin(GAME_UDP_PORT)) gameUdpRunning = true;
  if (!pcGameUdpRunning && pcGameUdp.begin(PCGAME_UDP_PORT)) pcGameUdpRunning = true;
}

void gameUdpStop() {
  if (gameUdpRunning) {
    gameUdp.stop();
    gameUdpRunning = false;
  }
  if (pcGameUdpRunning) {
    pcGameUdp.stop();
    pcGameUdpRunning = false;
  }
}

// 非阻塞：WiFi 已连接时监听 UDP 20778（DiRT Rally 2.0 原始包）与 20779（pc-agent 的 ETS2 / CS2 包），
// 每个端口一次最多收 8 个包（多余的留在缓冲区下一轮再读）。
void gameTick(uint32_t now) {
  if (wifiState != WS_CONNECTED) {
    gameUdpStop();
    return;
  }
  gameUdpStart();

  if (gameUdpRunning) {
    for (int k = 0; k < 8; k++) {
      int sz = gameUdp.parsePacket();
      if (sz <= 0) break;
      if (sz < 60) {
        gameUdp.read(gamePacketBuf, sizeof(gamePacketBuf));   // 丢弃无效短包
        continue;
      }
      int n = gameUdp.read(gamePacketBuf, sizeof(gamePacketBuf));
      if (n < 60) continue;
      const size_t copyLen = ((size_t)n < sizeof(gameTelemetry)) ? (size_t)n : sizeof(gameTelemetry);
      memcpy(&gameTelemetry, gamePacketBuf, copyLen);
      gameHasTelemetry = true;
      gameLastPacketAt = now;
    }
  }

  if (pcGameUdpRunning) {
    static_assert(sizeof(PcGameEts2Packet) == 48, "PcGameEts2Packet size");
    static_assert(sizeof(PcGameCs2Packet) == 36, "PcGameCs2Packet size");
    static uint8_t pcBuf[96];
    for (int k = 0; k < 8; k++) {
      int sz = pcGameUdp.parsePacket();
      if (sz <= 0) break;
      if (sz < 8 || sz > (int)sizeof(pcBuf)) {
        while (pcGameUdp.available() > 0) pcGameUdp.read();
        continue;
      }
      int n = pcGameUdp.read(pcBuf, sizeof(pcBuf));
      if (n < 8) continue;
      if (pcBuf[0] != PCGAME_MAGIC0 || pcBuf[1] != PCGAME_MAGIC1 || pcBuf[2] != PCGAME_VERSION) continue;
      const uint8_t type = pcBuf[3];
      if (type == PCGAME_TYPE_ETS2) {
        if (n < (int)sizeof(PcGameEts2Packet)) continue;
        PcGameEts2Packet pkt;
        memcpy(&pkt, pcBuf, sizeof(pkt));
        ets2BridgeAt = now;
        if (pkt.flags & 0x01) {
          ets2Telemetry = pkt;
          ets2HasTelemetry = true;
          ets2LastPacketAt = now;
        } else {
          ets2HasTelemetry = false;
        }
      } else if (type == PCGAME_TYPE_CS2) {
        if (n < (int)sizeof(PcGameCs2Packet)) continue;
        PcGameCs2Packet pkt;
        memcpy(&pkt, pcBuf, sizeof(pkt));
        pkt.weapon[15] = '\0';
        cs2BridgeAt = now;
        if (pkt.flags & 0x01) {
          cs2Telemetry = pkt;
          cs2HasTelemetry = true;
          cs2LastPacketAt = now;
        } else {
          cs2HasTelemetry = false;
        }
      }
    }
  }
}

// ================= v5.4 音乐模式：UDP 20780（pc-agent SMTC 音乐 / 歌词 / 进度） =================
void musicUdpStart() {
  if (!musicUdpRunning && musicUdp.begin(MUSIC_UDP_PORT)) musicUdpRunning = true;
}

void musicUdpStop() {
  if (!musicUdpRunning) return;
  musicUdp.stop();
  musicUdpRunning = false;
}

void musicTick(uint32_t now) {
  if (wifiState != WS_CONNECTED) {
    musicUdpStop();
    return;
  }
  musicUdpStart();
  if (!musicUdpRunning) return;
  static_assert(sizeof(MusicPacket) == 330, "MusicPacket size");
  static uint8_t mbuf[sizeof(MusicPacket)];
  for (int k = 0; k < 6; k++) {
    int sz = musicUdp.parsePacket();
    if (sz <= 0) break;
    if (sz < 12 || sz > 512) {
      while (musicUdp.available() > 0) musicUdp.read();
      continue;
    }
    int n = musicUdp.read(mbuf, sizeof(mbuf));
    if (n < 12) continue;
    if (mbuf[0] != MUSIC_MAGIC0 || mbuf[1] != MUSIC_MAGIC1) continue;
    const uint8_t ver = mbuf[2];
    if (ver != 1 && ver != MUSIC_PACKET_VERSION) continue;   // 兼容旧版 308 字节包
    MusicPacket pkt;
    memset(&pkt, 0, sizeof(pkt));
    const size_t copyLen = ((size_t)n < sizeof(pkt)) ? (size_t)n : sizeof(pkt);
    memcpy(&pkt, mbuf, copyLen);
    pkt.title[sizeof(pkt.title) - 1] = '\0';
    pkt.artist[sizeof(pkt.artist) - 1] = '\0';
    pkt.lyricPrev[sizeof(pkt.lyricPrev) - 1] = '\0';
    pkt.lyricCur[sizeof(pkt.lyricCur) - 1] = '\0';
    pkt.lyricNext[sizeof(pkt.lyricNext) - 1] = '\0';
    musicBridgeAt = now;
    if (pkt.flags & 0x01) {
      musicTelemetry = pkt;
      musicLastPacketAt = now;
      musicHasTelemetry = true;
      musicAudioActive = (ver == MUSIC_PACKET_VERSION) && (pkt.audioActive != 0);
    } else {
      musicHasTelemetry = false;
      musicAudioActive = false;
      memset(musicTelemetry.spectrum, 0, sizeof(musicTelemetry.spectrum));
      musicTelemetry.level = 0;
      musicTelemetry.beat = 0;
    }
  }
}

// ================= v5.4 时钟模式：秒表 / 倒计时 / 蜂鸣 =================
void clockToggleStopwatch() {
  swRunning = !swRunning;
  swLastBeepSec = 0xFFFFFFFFUL;
  if (!swRunning) noTone(BUZZER_PIN);
}
void clockResetStopwatch() {
  swRunning = false;
  swAccumMs = 0;
  swLastBeepSec = 0xFFFFFFFFUL;
  noTone(BUZZER_PIN);
}
// 0 滴嘟警报：高-低双音循环（“滴嘟~滴嘟~”）
static const CdAlarmNote CD_ALARM_SIREN[] = {
  {2350, 150, 20}, {1450, 180, 130}
};
// 1 警车警报：快速高-低交替 + 短暂停顿
static const CdAlarmNote CD_ALARM_POLICE[] = {
  {2600, 130, 0}, {1850, 130, 0}, {2600, 130, 0}, {1850, 130, 0}, {0, 70, 40}
};
// 2 卡农（Canon in D 主题，移高两个八度适配无源蜂鸣器）
static const CdAlarmNote CD_ALARM_CANON[] = {
  {1480, 170, 15}, {1319, 170, 15}, {1175, 170, 15}, {1109, 170, 15},
  {988, 170, 15}, {880, 170, 15}, {988, 170, 15}, {1109, 170, 15},
  {1175, 170, 15}, {1109, 170, 15}, {988, 170, 15}, {880, 170, 15},
  {784, 170, 15}, {740, 170, 15}, {784, 170, 15}, {880, 170, 15},
  {988, 170, 15}, {880, 170, 15}, {784, 170, 15}, {740, 170, 15},
  {659, 170, 15}, {587, 170, 15}, {659, 170, 15}, {740, 170, 15}
};
// 3 致爱丽丝（Für Elise 主题）
static const CdAlarmNote CD_ALARM_ELISE[] = {
  {1319, 130, 10}, {1245, 130, 10}, {1319, 130, 10}, {1245, 130, 10},
  {1319, 130, 10}, {988, 130, 10}, {1175, 130, 10}, {1047, 130, 10},
  {880, 190, 15}, {880, 130, 10}, {1047, 130, 10}, {1175, 130, 10},
  {1319, 190, 15}, {1245, 130, 10}, {1319, 130, 10}, {1245, 130, 10},
  {1319, 130, 10}, {988, 130, 10}, {1175, 130, 10}, {1047, 130, 10}, {880, 190, 15}
};
// 4 欢乐颂（Ode to Joy）
static const CdAlarmNote CD_ALARM_ODE[] = {
  {1319, 190, 20}, {1319, 190, 20}, {1397, 190, 20}, {1568, 190, 20},
  {1568, 190, 20}, {1397, 190, 20}, {1319, 190, 20}, {1175, 190, 20},
  {1047, 190, 20}, {1047, 190, 20}, {1175, 190, 20}, {1319, 190, 20},
  {1319, 250, 20}, {1175, 190, 20}, {1175, 250, 20}
};
// 5 小星星（Twinkle Twinkle Little Star）
static const CdAlarmNote CD_ALARM_TWINKLE[] = {
  {1047, 190, 20}, {1047, 190, 20}, {1568, 190, 20}, {1568, 190, 20},
  {1760, 190, 20}, {1760, 190, 20}, {1568, 250, 25},
  {1397, 190, 20}, {1397, 190, 20}, {1319, 190, 20}, {1319, 190, 20},
  {1175, 190, 20}, {1175, 190, 20}, {1047, 250, 25}
};

static uint16_t clockAlarmPatternLen(uint8_t s) {
  switch (s) {
    case 1: return (uint16_t)(sizeof(CD_ALARM_POLICE) / sizeof(CD_ALARM_POLICE[0]));
    case 2: return (uint16_t)(sizeof(CD_ALARM_CANON) / sizeof(CD_ALARM_CANON[0]));
    case 3: return (uint16_t)(sizeof(CD_ALARM_ELISE) / sizeof(CD_ALARM_ELISE[0]));
    case 4: return (uint16_t)(sizeof(CD_ALARM_ODE) / sizeof(CD_ALARM_ODE[0]));
    case 5: return (uint16_t)(sizeof(CD_ALARM_TWINKLE) / sizeof(CD_ALARM_TWINKLE[0]));
    default: return (uint16_t)(sizeof(CD_ALARM_SIREN) / sizeof(CD_ALARM_SIREN[0]));
  }
}

static CdAlarmNote clockAlarmNoteAt(uint8_t s, uint16_t idx) {
  switch (s) {
    case 1: return CD_ALARM_POLICE[idx % (sizeof(CD_ALARM_POLICE) / sizeof(CD_ALARM_POLICE[0]))];
    case 2: return CD_ALARM_CANON[idx % (sizeof(CD_ALARM_CANON) / sizeof(CD_ALARM_CANON[0]))];
    case 3: return CD_ALARM_ELISE[idx % (sizeof(CD_ALARM_ELISE) / sizeof(CD_ALARM_ELISE[0]))];
    case 4: return CD_ALARM_ODE[idx % (sizeof(CD_ALARM_ODE) / sizeof(CD_ALARM_ODE[0]))];
    case 5: return CD_ALARM_TWINKLE[idx % (sizeof(CD_ALARM_TWINKLE) / sizeof(CD_ALARM_TWINKLE[0]))];
    default: return CD_ALARM_SIREN[idx % (sizeof(CD_ALARM_SIREN) / sizeof(CD_ALARM_SIREN[0]))];
  }
}

static void clockAlarmPlayNext(uint32_t now) {
  if (!cdAlarmActive) return;
  // 使用有符号差值：串口/菜单刚启动报警时，本轮的 now 可能比 millis() 略早几毫秒
  if ((int32_t)(now - cdAlarmStartedAt) >= (int32_t)CD_ALARM_MAX_MS) {
    clockAlarmStop();
    return;
  }
  if ((int32_t)(now - cdAlarmNextAt) < 0) return;
  const uint16_t len = clockAlarmPatternLen(alarmSound);
  if (!len) return;
  if (cdAlarmNoteIdx >= len) cdAlarmNoteIdx = 0;
  CdAlarmNote note = clockAlarmNoteAt(alarmSound, cdAlarmNoteIdx);
  if (note.freq > 0) {
    tone(BUZZER_PIN, note.freq, note.dur);
    cdAlarmNotesPlayed++;
  }
  cdAlarmNoteIdx++;
  if (cdAlarmNoteIdx >= len) cdAlarmNoteIdx = 0;
  uint32_t step = (uint32_t)note.dur + (uint32_t)note.gap;
  if (step < 10UL) step = 10UL;
  cdAlarmNextAt = now + step;
}

void clockAlarmStart(uint32_t now, bool force) {
  if (!cdAlarmEnabled && !force) return;
  cdAlarmActive = true;
  cdAlarmStartedAt = now;
  cdAlarmNextAt = now;
  cdAlarmNoteIdx = 0;
  cdAlarmNotesPlayed = 0;
  cdTickPulsesLeft = 0;
  clockAlarmPlayNext(now);
  disp.dirty = true;
  disp.lastDraw = 0;
}

void clockAlarmStop() {
  if (!cdAlarmActive) return;
  cdAlarmActive = false;
  cdAlarmNoteIdx = 0;
  noTone(BUZZER_PIN);
  disp.dirty = true;
  disp.lastDraw = 0;
}

// 倒计时滴答：普通秒清脆短滴；最后 10 秒双连滴；最后 3 秒三连急滴（电影式紧迫感）
static void clockCountdownTickSound(uint32_t now, uint32_t sec) {
  if (sec <= 3) {
    cdTickPulsesLeft = 3;
    cdTickFreq = 3200;
    cdTickDur = 50;
    cdTickGap = 65;
    cdTickNextAt = now;
  } else if (sec <= 10) {
    cdTickPulsesLeft = 2;
    cdTickFreq = 2800;
    cdTickDur = 45;
    cdTickGap = 85;
    cdTickNextAt = now;
  } else {
    tone(BUZZER_PIN, sec <= 30 ? 2500 : 2200, 48);
  }
}

void clockToggleCountdown() {
  if (cdAlarmActive) {
    clockAlarmStop();   // 报警期间短按只关闭报警
    return;
  }
  if (!cdRunning) {
    if (cdRemainMs == 0) {
      cdRemainMs = (uint32_t)cdSetSec * 1000UL;
      cdFinishedAt = 0;
    }
    cdRunning = true;
    cdLastBeepSec = 0xFFFFFFFFUL;
    cdFinishedAt = 0;
    cdTickPulsesLeft = 0;
  } else {
    cdRunning = false;
    cdLastBeepSec = 0xFFFFFFFFUL;
    cdTickPulsesLeft = 0;
    noTone(BUZZER_PIN);
  }
}

void clockSetCountdownSeconds(uint16_t seconds) {
  if (seconds < 1) seconds = 1;
  if (seconds > 10800) seconds = 10800;
  cdSetSec = seconds;
  if (!cdRunning) {
    cdRemainMs = (uint32_t)cdSetSec * 1000UL;
    cdLastBeepSec = 0xFFFFFFFFUL;
    cdFinishedAt = 0;
    cdTickPulsesLeft = 0;
  }
  if (cdAlarmActive) clockAlarmStop();
}

void clockSetCountdownMinutes(int minutes) {
  if (minutes < 1) minutes = 1;
  if (minutes > 180) minutes = 180;
  clockSetCountdownSeconds((uint16_t)(minutes * 60));
}

void clockResetCountdown() {
  cdRunning = false;
  cdRemainMs = (uint32_t)cdSetSec * 1000UL;
  cdLastBeepSec = 0xFFFFFFFFUL;
  cdFinishedAt = 0;
  cdTickPulsesLeft = 0;
  if (cdAlarmActive) clockAlarmStop();
  noTone(BUZZER_PIN);
  disp.dirty = true;
  disp.lastDraw = 0;
}

void clockToolsTick(uint32_t now) {
  if (clockLastTickMs == 0) { clockLastTickMs = now; return; }
  uint32_t dt = now - clockLastTickMs;
  clockLastTickMs = now;
  if (dt > 1000UL) dt = 1000UL;

  if (swRunning) {
    swAccumMs += dt;
    const uint32_t sec = swAccumMs / 1000UL;
    if (swLastBeepSec == 0xFFFFFFFFUL) {
      swLastBeepSec = sec;
    } else if (sec != swLastBeepSec) {
      swLastBeepSec = sec;
      if (clockBeep && !cdAlarmActive) {
        tone(BUZZER_PIN, (sec % 60UL == 0) ? 2400 : 1600, (sec % 60UL == 0) ? 45 : 20);
      }
    }
  }

  // 倒计时滴答脉冲序列（双连滴 / 三连急滴）
  if (cdTickPulsesLeft > 0 && (int32_t)(now - cdTickNextAt) >= 0) {
    if (clockBeep && !cdAlarmActive) tone(BUZZER_PIN, cdTickFreq, cdTickDur);
    cdTickPulsesLeft--;
    cdTickNextAt = now + (uint32_t)cdTickDur + (uint32_t)cdTickGap;
  }

  if (cdRunning) {
    if (cdRemainMs > dt) cdRemainMs -= dt;
    else cdRemainMs = 0;
    const uint32_t sec = (cdRemainMs + 999UL) / 1000UL;
    if (cdLastBeepSec == 0xFFFFFFFFUL) {
      cdLastBeepSec = sec;
    } else if (sec != cdLastBeepSec) {
      cdLastBeepSec = sec;
      if (sec == 0) {
        cdRunning = false;
        cdFinishedAt = now;
        cdTickPulsesLeft = 0;
        clockAlarmStart(now, false);
      } else if (clockBeep) {
        clockCountdownTickSound(now, sec);
      }
    }
    if (cdRemainMs == 0 && cdRunning) {
      cdRunning = false;
      cdFinishedAt = now;
      cdLastBeepSec = 0;
      cdTickPulsesLeft = 0;
      clockAlarmStart(now, false);
    }
  }

  // 结束报警音序器：循环播放所选警报/音乐，最长 60 秒，直到手动关闭
  if (cdAlarmActive) clockAlarmPlayNext(now);
}

// ================= v5.0 在线天气（Open-Meteo 免费接口，HTTP 明文，无需 TLS / API Key） =================
static String urlEncode(const String& s) {
  static const char* hex = "0123456789ABCDEF";
  String out;
  out.reserve(s.length() * 3);
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}

// 发起 HTTP GET，成功（200）时把响应正文写入 out（仅由天气任务调用，不阻塞主循环）
static bool httpGetText(const String& url, String& out, int& httpCode, uint32_t timeoutMs) {
  httpCode = 0;
  out = "";
  WiFiClient client;
  HTTPClient http;
  http.setTimeout((uint16_t)timeoutMs);
  http.setConnectTimeout((int32_t)timeoutMs);
  if (!http.begin(client, url)) {
    wxLastHttpCodeWorker = -1;
    return false;
  }
  httpCode = http.GET();
  wxLastHttpCodeWorker = httpCode;
  const bool ok = (httpCode == HTTP_CODE_OK);
  if (ok) out = http.getString();
  http.end();
  return ok;
}

// 从 i 位置解析 JSON 数字（支持负号 / 小数 / 指数）
static bool parseJsonNumberAt(const String& src, int i, int end, float& out) {
  if (end > (int)src.length()) end = (int)src.length();
  while (i < end && (src[i] == ' ' || src[i] == '\t' || src[i] == '\r' || src[i] == '\n')) i++;
  if (i >= end) return false;
  bool neg = false;
  if (src[i] == '-') { neg = true; i++; }
  int digits = 0;
  double v = 0.0;
  while (i < end && src[i] >= '0' && src[i] <= '9') { v = v * 10.0 + (src[i] - '0'); i++; digits++; }
  if (i < end && src[i] == '.') {
    i++;
    double frac = 0.1;
    while (i < end && src[i] >= '0' && src[i] <= '9') { v += (src[i] - '0') * frac; frac *= 0.1; i++; digits++; }
  }
  if (i < end && (src[i] == 'e' || src[i] == 'E')) {
    i++;
    if (i < end && (src[i] == '+' || src[i] == '-')) i++;
    while (i < end && src[i] >= '0' && src[i] <= '9') i++;
  }
  if (!digits) return false;
  out = (float)(neg ? -v : v);
  return true;
}

// 在 src[start..end) 范围内查找 "key": 后的数字
static bool jsonNumberIn(const String& src, int start, int end, const char* key, float& out) {
  if (start < 0) start = 0;
  if (end > (int)src.length()) end = (int)src.length();
  if (start >= end) return false;
  String pat = String("\"") + key + "\"";
  int k = src.indexOf(pat, start);
  if (k < 0 || k >= end) return false;
  int i = k + (int)pat.length();
  while (i < end && (src[i] == ' ' || src[i] == '\t' || src[i] == '\r' || src[i] == '\n')) i++;
  if (i >= end || src[i] != ':') return false;
  return parseJsonNumberAt(src, i + 1, end, out);
}

// 找到 "key": { ... } 对象的内部范围 [start, end)
static bool jsonObjectRange(const String& src, const char* key, int& start, int& end) {
  String pat = String("\"") + key + "\"";
  int k = src.indexOf(pat);
  if (k < 0) return false;
  int lb = src.indexOf('{', k + (int)pat.length());
  if (lb < 0) return false;
  int rb = src.indexOf('}', lb + 1);
  if (rb < 0) return false;
  start = lb + 1;
  end = rb;
  return true;
}

// 在 src[from..to) 内查找 "key":[数字,...] 的第一个数字
static bool jsonArrayFirst(const String& src, int from, int to, const char* key, float& out) {
  String pat = String("\"") + key + "\"";
  int k = src.indexOf(pat, from);
  if (k < 0 || k >= to) return false;
  int lb = src.indexOf('[', k + (int)pat.length());
  if (lb < 0 || lb >= to) return false;
  return parseJsonNumberAt(src, lb + 1, to, out);
}

// 严格解析浮点数（整段必须都是数字）
static bool parseFloatStrict(const String& s, float& out) {
  String t = s;
  t.trim();
  if (!t.length() || t.length() > 16) return false;
  char* endp = nullptr;
  float v = strtof(t.c_str(), &endp);
  if (endp == t.c_str() || *endp != '\0') return false;
  out = v;
  return true;
}

// WMO 天气代码 → 中文描述
static const char* wmoDescCn(int code) {
  switch (code) {
    case 0: return "晴";
    case 1: return "基本晴朗";
    case 2: return "多云";
    case 3: return "阴";
    case 45: case 48: return "雾";
    case 51: case 53: return "毛毛雨";
    case 55: case 56: case 57: return "冻毛毛雨";
    case 61: case 80: return "小雨";
    case 63: case 81: return "中雨";
    case 65: case 82: return "大雨";
    case 66: case 67: return "冻雨";
    case 71: case 85: return "小雪";
    case 73: case 77: return "中雪";
    case 75: case 86: return "大雪";
    case 95: return "雷阵雨";
    case 96: case 99: return "雷雨冰雹";
    default: return "未知";
  }
}

// ================= v5.0 在线天气获取（Open-Meteo，HTTP 明文，无需 TLS / API Key） =================
void weatherRequestRefresh() {
  wxForceRefresh = true;
  wxNextDueAt = 0;
  disp.dirty = true;
  menuNeedsRedraw = true;
}

// 解析经纬度：优先使用手动配置的 lat/lon；否则用城市名地理编码（结果缓存在任务局部的 geo 中）
static bool resolveLocation(const WxRequest& req, WxGeoCache& geo, uint32_t generation,
                            float& lat, float& lon, char* err, size_t errSize) {
  if (req.lat.length() && req.lon.length()) {
    float a = 0, b = 0;
    if (parseFloatStrict(req.lat, a) && parseFloatStrict(req.lon, b) &&
        a >= -90.0f && a <= 90.0f && b >= -180.0f && b <= 180.0f) {
      lat = a;
      lon = b;
      return true;
    }
    strlcpy(err, "bad latlon", errSize);
    return false;
  }
  if (req.lat.length() || req.lon.length()) {
    strlcpy(err, "latlon incomplete", errSize);
    return false;
  }
  if (geo.resolved && geo.generation == generation) {
    lat = geo.lat;
    lon = geo.lon;
    return true;
  }
  if (req.city.length() == 0) {
    strlcpy(err, "no city", errSize);
    return false;
  }

  String url = "http://geocoding-api.open-meteo.com/v1/search?name=";
  url += urlEncode(req.city);
  url += "&count=1&language=zh&format=json";
  String body;
  int code = 0;
  if (!httpGetText(url, body, code, 6000)) {
    if (code > 0) snprintf(err, errSize, "geo http %d", code);
    else strlcpy(err, "geo connect", errSize);
    return false;
  }
  int k = body.indexOf("\"results\"");
  if (k < 0) { strlcpy(err, "geo parse", errSize); return false; }
  int lb = body.indexOf('[', k);
  int rb = (lb >= 0) ? body.indexOf(']', lb) : -1;
  if (lb < 0 || rb <= lb) { strlcpy(err, "city not found", errSize); return false; }
  float a = 0, b = 0;
  if (!jsonNumberIn(body, lb, rb, "latitude", a) ||
      !jsonNumberIn(body, lb, rb, "longitude", b)) {
    strlcpy(err, "geo parse", errSize);
    return false;
  }
  geo.lat = a;
  geo.lon = b;
  geo.generation = generation;
  geo.resolved = true;
  lat = a;
  lon = b;
  return true;
}

// 空气质量（欧洲 AQI + PM2.5），失败只影响空气字段，不影响天气主体
static bool fetchAirQuality(float lat, float lon, int16_t& aqiOut, int16_t& pm25Out,
                            char* err, size_t errSize) {
  aqiOut = -1;
  pm25Out = -1;
  String url = "http://air-quality-api.open-meteo.com/v1/air-quality?latitude=";
  url += String(lat, 4);
  url += "&longitude=";
  url += String(lon, 4);
  url += "&current=european_aqi,pm2_5&timezone=auto";
  String body;
  int code = 0;
  if (!httpGetText(url, body, code, 5000)) {
    if (code > 0) snprintf(err, errSize, "aq http %d", code);
    else strlcpy(err, "aq connect", errSize);
    return false;
  }
  int cs = 0, ce = 0;
  if (!jsonObjectRange(body, "current", cs, ce)) {
    strlcpy(err, "aq parse", errSize);
    return false;
  }
  float a = 0, p = 0;
  if (!jsonNumberIn(body, cs, ce, "european_aqi", a)) {
    strlcpy(err, "aq parse", errSize);
    return false;
  }
  if (jsonNumberIn(body, cs, ce, "pm2_5", p) && p >= 0) {
    pm25Out = (int16_t)clampInt((int)(p + 0.5f), 0, 2000);
  }
  aqiOut = (int16_t)clampInt((int)(a + 0.5f), 0, 500);
  return true;
}

// 拉取一次完整天气（当前温度 / 湿度 / 天气代码 / 风速 + 今日最高最低 + 空气质量）
// v5.8.2：只在天气任务中运行，结果写入局部 res，不直接改主循环的 weatherInfo
static bool fetchWifiWeather(const WxRequest& req, WxGeoCache& geo, uint32_t generation, WxFetchResult& res) {
  char err[32] = "";
  float lat = 0, lon = 0;
  if (!resolveLocation(req, geo, generation, lat, lon, err, sizeof(err))) {
    strlcpy(res.err, err, sizeof(res.err));
    return false;
  }

  String url = "http://api.open-meteo.com/v1/forecast?latitude=";
  url += String(lat, 4);
  url += "&longitude=";
  url += String(lon, 4);
  url += "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m";
  url += "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1";
  String body;
  int code = 0;
  if (!httpGetText(url, body, code, 6000)) {
    if (code > 0) snprintf(res.err, sizeof(res.err), "wx http %d", code);
    else strlcpy(res.err, "wx connect", sizeof(res.err));
    return false;
  }
  int cs = 0, ce = 0;
  if (!jsonObjectRange(body, "current", cs, ce)) {
    strlcpy(res.err, "wx parse", sizeof(res.err));
    return false;
  }
  float t = 0, wcode = 0;
  if (!jsonNumberIn(body, cs, ce, "temperature_2m", t) ||
      !jsonNumberIn(body, cs, ce, "weather_code", wcode)) {
    strlcpy(res.err, "wx parse", sizeof(res.err));
    return false;
  }
  float h = -1, wind = -1;
  if (!jsonNumberIn(body, cs, ce, "relative_humidity_2m", h)) h = -1;
  if (!jsonNumberIn(body, cs, ce, "wind_speed_10m", wind)) wind = -1;

  float tmax = t, tmin = t;
  int ds = 0, de = 0;
  if (jsonObjectRange(body, "daily", ds, de)) {
    float v = 0;
    if (jsonArrayFirst(body, ds, de, "temperature_2m_max", v)) tmax = v;
    if (jsonArrayFirst(body, ds, de, "temperature_2m_min", v)) tmin = v;
  }

  int16_t aqi = -1, pm25 = -1;
  char aerr[24] = "";
  fetchAirQuality(lat, lon, aqi, pm25, aerr, sizeof(aerr));

  res.ok = true;
  if (req.city.length()) fitUtf8(res.city, sizeof(res.city), req.city.c_str(), 7, false);
  else strlcpy(res.city, "当前位置", sizeof(res.city));
  strlcpy(res.desc, wmoDescCn((int)(wcode + 0.5f)), sizeof(res.desc));
  res.temp = (int16_t)clampInt((int)(t >= 0 ? t + 0.5f : t - 0.5f), -90, 70);
  res.tmin = (int16_t)clampInt((int)(tmin >= 0 ? tmin + 0.5f : tmin - 0.5f), -90, 70);
  res.tmax = (int16_t)clampInt((int)(tmax >= 0 ? tmax + 0.5f : tmax - 0.5f), -90, 70);
  res.humidity = (h >= 0) ? (int8_t)clampInt((int)(h + 0.5f), 0, 100) : -1;
  res.wind = (wind >= 0) ? (int16_t)clampInt((int)(wind + 0.5f), 0, 300) : -1;
  res.code = (uint16_t)clampInt((int)(wcode + 0.5f), 0, 99);
  res.aqi = aqi;
  res.pm25 = pm25;
  return true;
}

// 天气后台任务：阻塞 HTTP / JSON 解析全部在这里执行，绝不占用主循环
static void weatherTaskMain(void* arg) {
  (void)arg;
  WxGeoCache geo = {0, false, 0.0f, 0.0f};
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    WxRequest req;
    uint32_t gen = 0;
    if (xSemaphoreTake(wxMutex, portMAX_DELAY) == pdTRUE) {
      req = wxReqSnapshot;
      gen = wxReqGeneration;
      xSemaphoreGive(wxMutex);
    }
    WxFetchResult res;
    memset(&res, 0, sizeof(res));
    wxLastHttpCodeWorker = 0;
    fetchWifiWeather(req, geo, gen, res);
    res.httpCode = wxLastHttpCodeWorker;
    if (xSemaphoreTake(wxMutex, portMAX_DELAY) == pdTRUE) {
      wxResult = res;
      wxResultGeneration = gen;
      wxPendingReady = true;
      wxBusy = false;
      xSemaphoreGive(wxMutex);
    }
    vTaskDelay(pdMS_TO_TICKS(10));   // 让出 CPU，避免结果刚写入就立刻再次被唤醒
  }
}

void weatherTaskStart() {
  if (wxTaskHandle) return;
  if (!wxMutex) wxMutex = xSemaphoreCreateMutex();
  if (!wxMutex) return;
  if (wxTaskCreateFailedAt && (uint32_t)(millis() - wxTaskCreateFailedAt) < 5000UL) return;
  const BaseType_t ok = xTaskCreatePinnedToCore(
      weatherTaskMain, "wx_http", 9216, nullptr, 1, &wxTaskHandle, 0);
  if (ok != pdPASS) {
    wxTaskHandle = nullptr;
    wxTaskCreateFailedAt = millis();
    Serial.println("[WX] weather task create failed");
  }
}

// 主循环天气协调器（v5.8.2 起不再阻塞）：
//   1. 应用后台任务已完成的结果（位置/开关变化后的过期结果直接丢弃）
//   2. 到点或手动刷新时投递请求给天气任务（同一时间最多一个请求在飞）
void weatherTick(uint32_t now) {
  weatherTaskStart();

  bool got = false;
  bool busy = false;
  WxFetchResult res;
  uint32_t rgen = 0;
  if (wxMutex && xSemaphoreTake(wxMutex, portMAX_DELAY) == pdTRUE) {
    if (wxPendingReady) {
      res = wxResult;
      rgen = wxResultGeneration;
      wxPendingReady = false;
      got = true;
    }
    busy = wxBusy;
    xSemaphoreGive(wxMutex);
  }

  if (got && rgen == wxConfigGeneration && wifiOn && wxOn) {
    if (res.ok) {
      weatherInfo.valid = true;
      strlcpy(weatherInfo.city, res.city, sizeof(weatherInfo.city));
      strlcpy(weatherInfo.desc, res.desc, sizeof(weatherInfo.desc));
      weatherInfo.temp = res.temp;
      weatherInfo.tmin = res.tmin;
      weatherInfo.tmax = res.tmax;
      weatherInfo.humidity = res.humidity;
      weatherInfo.wind = res.wind;
      weatherInfo.aqi = res.aqi;
      weatherInfo.pm25 = res.pm25;
      weatherInfo.code = res.code;
      strlcpy(weatherInfo.source, "wifi", sizeof(weatherInfo.source));
      weatherInfo.lastUpdate = millis();
      wxFetchCount++;
      wxFailCount = 0;
      wxLastOkAt = millis();
      wxNextDueAt = millis() + (uint32_t)wxInterval * 60000UL;
      wxLastError[0] = '\0';
    } else {
      wxFailCount++;
      strlcpy(wxLastError, res.err, sizeof(wxLastError));
      wxNextDueAt = millis() + 30000UL;
    }
    wxLastHttpCode = res.httpCode;
    disp.dirty = true;
    menuNeedsRedraw = true;
  }

  if (!wxTaskHandle || !wxMutex) return;
  if (safeModeBoot) return;
  if (!wifiOn || !wxOn || wifiSsid.length() == 0) return;
  if (wifiState != WS_CONNECTED) return;
  // 推流期间 / 手柄模式停在游戏页时不发起新请求（已有结果仍会正常应用）
  if (animStreamActive || (currentMode == MODE_GAMEPAD && disp.page == DPAGE_GAME)) return;
  if (busy) return;
  if (!wxForceRefresh && (int32_t)(now - wxNextDueAt) < 0) return;

  xSemaphoreTake(wxMutex, portMAX_DELAY);
  wxReqSnapshot.city = wxCity;
  wxReqSnapshot.lat = wxLat;
  wxReqSnapshot.lon = wxLon;
  wxReqGeneration = wxConfigGeneration;
  wxBusy = true;
  xSemaphoreGive(wxMutex);
  wxForceRefresh = false;
  wxLastAttemptAt = now;
  xTaskNotifyGive(wxTaskHandle);
}

// ---------- 屏幕相关串口命令实现 ----------
void cmdPcQuery() {
  String j;
  j.reserve(220);
  j = "{\"valid\":";
  j += pcStats.valid ? "true" : "false";
  j += ",\"cpu\":";     j += String((int)pcStats.cpu);
  j += ",\"mem\":";     j += String((int)pcStats.mem);
  j += ",\"gpu\":";     j += String((int)pcStats.gpu);
  j += ",\"cpuTemp\":"; j += String((int)pcStats.cpuTemp);
  j += ",\"gpuTemp\":"; j += String((int)pcStats.gpuTemp);
  j += ",\"up\":";      j += String((unsigned long)pcStats.netUp);
  j += ",\"down\":";    j += String((unsigned long)pcStats.netDown);
  j += ",\"clock\":";   j += String((int)pcStats.cpuClock);
  j += ",\"age\":";
  j += pcStats.valid ? String((unsigned long)((millis() - pcStats.lastUpdate) / 1000UL)) : String(0);
  j += "}";
  txJson(j);
}

void cmdWeatherQuery() {
  String j;
  j.reserve(360);
  j = "{\"valid\":";
  j += weatherInfo.valid ? "true" : "false";
  j += ",\"city\":\""; j += jsonEscape(weatherInfo.city);
  j += "\",\"desc\":\""; j += jsonEscape(weatherInfo.desc);
  j += "\",\"temp\":"; j += String((int)weatherInfo.temp);
  j += ",\"tmin\":";   j += String((int)weatherInfo.tmin);
  j += ",\"tmax\":";   j += String((int)weatherInfo.tmax);
  j += ",\"hum\":";    j += String((int)weatherInfo.humidity);
  j += ",\"wind\":";   j += String((int)weatherInfo.wind);
  j += ",\"aqi\":";    j += String((int)weatherInfo.aqi);
  j += ",\"pm25\":";   j += String((int)weatherInfo.pm25);
  j += ",\"code\":";   j += String((int)weatherInfo.code);
  j += ",\"source\":\""; j += jsonEscape(weatherInfo.source);
  j += "\",\"style\":"; j += String((int)weatherStyle);
  j += ",\"styleName\":\""; j += weatherStyleNameCn(weatherStyle); j += "\"";
  j += ",\"age\":";
  j += weatherInfo.valid ? String((unsigned long)((millis() - weatherInfo.lastUpdate) / 1000UL)) : String(0);
  j += "}";
  txJson(j);
}

void cmdDispQuery() {
  const char* pn = "status";
  switch (disp.page) {
    case DPAGE_PC:      pn = "pc"; break;
    case DPAGE_WEATHER: pn = "weather"; break;
    case DPAGE_ANIM:    pn = "anim"; break;
    case DPAGE_NET:     pn = "net"; break;
    case DPAGE_GAME:    pn = "game"; break;
    case DPAGE_MUSIC:   pn = "music"; break;
    case DPAGE_CLOCK:   pn = "clock"; break;
    case DPAGE_RADIO:   pn = "radio"; break;
    case DPAGE_TERM:    pn = "term"; break;
    default: break;
  }
  const char* p2n = "follow";
  if (secondPage >= 0) {
    switch ((DisplayPage)secondPage) {
      case DPAGE_PC:      p2n = "pc"; break;
      case DPAGE_WEATHER: p2n = "weather"; break;
      case DPAGE_ANIM:    p2n = "anim"; break;
      case DPAGE_NET:     p2n = "net"; break;
      case DPAGE_GAME:    p2n = "game"; break;
      case DPAGE_MUSIC:   p2n = "music"; break;
      case DPAGE_CLOCK:   p2n = "clock"; break;
      case DPAGE_RADIO:   p2n = "radio"; break;
      case DPAGE_TERM:    p2n = "term"; break;
      case DPAGE_STATUS:
      default:            p2n = "status"; break;
    }
  }
  char tbuf[24] = "";
  formatLocalTime("%Y-%m-%d %H:%M:%S", tbuf, sizeof(tbuf));

  const uint32_t nowMs = millis();
  const bool musicFresh = musicHasTelemetry && (uint32_t)(nowMs - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  String j;
  j.reserve(1400);
  j = "{\"present\":"; j += disp.present ? "true" : "false";
  j += ",\"page\":";   j += String((int)disp.page);
  j += ",\"pageName\":\""; j += pn;
  j += "\",\"secondPage\":"; j += String((int)secondPage);
  j += ",\"secondPageName\":\""; j += p2n;
  j += "\",\"secondMirror\":"; j += (secondPage < 0) ? "true" : "false";
  j += ",\"auto\":"; j += disp.autoRotate ? "true" : "false";
  j += ",\"bright\":"; j += String((int)disp.brightness);
  j += ",\"secondBright\":"; j += String((int)secondBrightPct);
  // v5.10.12：副屏颜色校准（RGB 增益 50..150%，红蓝互换 / 反色）
  j += ",\"secondToneR\":"; j += String((int)secondToneR);
  j += ",\"secondToneG\":"; j += String((int)secondToneG);
  j += ",\"secondToneB\":"; j += String((int)secondToneB);
  j += ",\"secondSwap\":"; j += secondSwap ? "true" : "false";
  j += ",\"secondInvert\":"; j += secondInvert ? "true" : "false";
  // v5.11.0：收音机 FM 状态（后台播放，与当前页面无关）
  j += ",\"radioOn\":"; j += radioOn ? "true" : "false";
  j += ",\"radioFreq\":"; { char rb[10]; radioFormatFreq(rb, sizeof(rb)); j += rb; }
  j += ",\"radioStation\":\""; j += jsonEscape(radioStationName()); j += "\"";
  j += ",\"radioRegion\":"; j += String((int)radioRegion);
  j += ",\"radioRegionName\":\""; j += RADIO_REGIONS[radioRegion].name; j += "\"";
  j += ",\"radioStyle\":"; j += String((int)radioStyle);
  j += ",\"radioStyleName\":\""; j += radioStyleNameCn(radioStyle); j += "\"";
  j += ",\"radioVolume\":"; j += String((int)radioVolume);
  j += ",\"radioPcState\":\""; j += radioPcStateName(radioPcState); j += "\"";
  j += ",\"width\":160,\"height\":128,\"pages\":10";
  j += ",\"sprite\":"; j += disp.canvasReady ? "true" : "false";
  j += ",\"psram\":";  j += psramFound() ? "true" : "false";
  j += ",\"pc\":";     j += pcStats.valid ? "true" : "false";
  j += ",\"weather\":"; j += weatherInfo.valid ? "true" : "false";
  j += ",\"anim\":";   j += animHasFrame ? "true" : "false";
  j += ",\"stream\":"; j += animStreamActive ? "true" : "false";
  j += ",\"frames\":"; j += String((unsigned long)animFramesReceived);
  j += ",\"dropped\":"; j += String((unsigned long)animFramesDropped);
  j += ",\"game\":";   j += gameSelTelemetryFresh(gameSel, nowMs) ? "true" : "false";
  j += ",\"gameSel\":"; j += String((int)gameSel);
  j += ",\"gameName\":\""; j += gameSelKeyName(gameSel); j += "\"";
  j += ",\"gameDirt\":"; j += gameTelemetryFresh(nowMs) ? "true" : "false";
  j += ",\"gameEts2\":"; j += ets2TelemetryFresh(nowMs) ? "true" : "false";
  j += ",\"gameCs2\":";  j += cs2TelemetryFresh(nowMs) ? "true" : "false";
  j += ",\"animPreset\":"; j += String((int)animPreset);
  j += ",\"animName\":\""; j += animPresetNameCn(animPreset); j += "\"";
  j += ",\"animStored\":"; j += animStoredActive ? "true" : "false";
  j += ",\"animStoredFrames\":"; j += String(animStoredActive ? (int)animStoredFrames : 0);
  j += ",\"animStoredFps\":"; j += String(animStoredActive ? (int)animStoredFps : 0);
  // v5.10.11：动画来源（animSource=当前实际来源，动画页上生效；animSourcePref=NVS 保存的来源偏好）
  j += ",\"animSource\":\""; j += animOfflineSelected() ? "offline" : "builtin"; j += "\"";
  j += ",\"animSourcePref\":\""; j += animUseStored ? "offline" : "builtin"; j += "\"";
  j += ",\"music\":"; j += musicFresh ? "true" : "false";
  j += ",\"musicBridge\":"; j += (musicBridgeAt && (uint32_t)(nowMs - musicBridgeAt) <= MUSIC_BRIDGE_TIMEOUT_MS) ? "true" : "false";
  j += ",\"musicTitle\":\""; j += musicFresh ? jsonEscape(musicTelemetry.title) : ""; j += "\"";
  j += ",\"musicStyle\":"; j += String((int)musicStyle);
  j += ",\"musicStyleName\":\""; j += musicStyleNameCn(musicStyle); j += "\"";
  j += ",\"clockStyle\":"; j += String((int)clockStyle);
  j += ",\"clockStyleName\":\""; j += clockStyleNameCn(clockStyle); j += "\"";
  j += ",\"clockBeep\":"; j += clockBeep ? "true" : "false";
  j += ",\"swRunning\":"; j += swRunning ? "true" : "false";
  j += ",\"swMs\":"; j += String((unsigned long)swAccumMs);
  j += ",\"cdRunning\":"; j += cdRunning ? "true" : "false";
  j += ",\"cdRemainSec\":"; j += String((unsigned long)((cdRemainMs + 999UL) / 1000UL));
  j += ",\"cdSetSec\":"; j += String((int)cdSetSec);
  j += ",\"cdSetMin\":"; j += String((int)(cdSetSec / 60));
  j += ",\"cdStyle\":"; j += String((int)countdownStyle);
  j += ",\"cdStyleName\":\""; j += countdownStyleNameCn(countdownStyle); j += "\"";
  j += ",\"swStyle\":"; j += String((int)stopwatchStyle);
  j += ",\"swStyleName\":\""; j += stopwatchStyleNameCn(stopwatchStyle); j += "\"";
  j += ",\"cdAlarmName\":\""; j += alarmSoundNameCn(alarmSound); j += "\"";
  j += ",\"cdAlarmActive\":"; j += cdAlarmActive ? "true" : "false";
  j += ",\"clockTool\":\""; j += (clockToolView == 1 ? "stopwatch" : (clockToolView == 2 ? "countdown" : "none")); j += "\"";
  j += ",\"wxStyle\":"; j += String((int)weatherStyle);
  j += ",\"wxStyleName\":\""; j += weatherStyleNameCn(weatherStyle); j += "\"";
  j += ",\"pcStyle\":"; j += String((int)pcStyle);
  j += ",\"pcStyleName\":\""; j += pcStyleNameCn(pcStyle); j += "\"";
  j += ",\"netStyle\":"; j += String((int)netStyle);
  j += ",\"netStyleName\":\""; j += netStyleNameCn(netStyle); j += "\"";
  j += ",\"musicVis\":"; j += String((int)musicVis);
  j += ",\"gameStyle\":"; j += String((int)gameStyle[gameSel < 3 ? gameSel : 0]);
  j += ",\"gameVis\":"; j += String((int)gameVis[gameSel < 3 ? gameSel : 0]);
  j += ",\"gameStyles\":["; j += String((int)gameStyle[0]); j += ","; j += String((int)gameStyle[1]); j += ","; j += String((int)gameStyle[2]); j += "]";
  j += ",\"gameVisAll\":["; j += String((int)gameVis[0]); j += ","; j += String((int)gameVis[1]); j += ","; j += String((int)gameVis[2]); j += "]";
  j += ",\"wifi\":\""; j += wifiStateKey();
  j += "\",\"wx\":";   j += wxOn ? "true" : "false";
  j += ",\"menu\":";   j += (uiMode != UI_NORMAL) ? "true" : "false";
  j += ",\"tz\":\"";   j += jsonEscape(tzRule.c_str());
  j += "\",\"time\":\""; j += tbuf;
  j += "\"}";
  txJson(j);
}

// PC cpu=<0-100>;mem=<0-100>;gpu=<0-100|-1>;cputemp=<C|-999>;gputemp=<C|-999>;up=<KB/s>;down=<KB/s>;clock=<MHz>
void cmdPcStats(const String& args) {
  KvPair kv[12];
  const int n = parsePairs(args, kv, 12);
  if (!n) { txErr("empty"); return; }

  int cpu = -2, mem = -2;
  int gpu = (int)pcStats.gpu;
  int cpuTemp = (int)pcStats.cpuTemp;
  int gpuTemp = (int)pcStats.gpuTemp;
  uint32_t up = pcStats.netUp, down = pcStats.netDown;
  int clock = (int)pcStats.cpuClock;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    int v = 0;
    if (!parseIntStrict(kv[i].value, v)) { txErr("bad value"); return; }
    if (k == "cpu") {
      if (v < 0 || v > 100) { txErr("bad cpu"); return; }
      cpu = v;
    } else if (k == "mem") {
      if (v < 0 || v > 100) { txErr("bad mem"); return; }
      mem = v;
    } else if (k == "gpu") {
      if (v < -1 || v > 100) { txErr("bad gpu"); return; }
      gpu = v;
    } else if (k == "cputemp") {
      if (v != -999 && (v < -100 || v > 200)) { txErr("bad cputemp"); return; }
      cpuTemp = v;
    } else if (k == "gputemp") {
      if (v != -999 && (v < -100 || v > 200)) { txErr("bad gputemp"); return; }
      gpuTemp = v;
    } else if (k == "up") {
      if (v < 0 || v > 1000000) { txErr("bad up"); return; }
      up = (uint32_t)v;
    } else if (k == "down") {
      if (v < 0 || v > 1000000) { txErr("bad down"); return; }
      down = (uint32_t)v;
    } else if (k == "clock") {
      if (v < 0 || v > 10000) { txErr("bad clock"); return; }
      clock = v;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (cpu == -2 || mem == -2) { txErr("missing cpu/mem"); return; }

  pcStats.cpu = (int8_t)cpu;
  pcStats.mem = (int8_t)mem;
  pcStats.gpu = (int8_t)gpu;
  pcStats.cpuTemp = (int16_t)cpuTemp;
  pcStats.gpuTemp = (int16_t)gpuTemp;
  pcStats.netUp = up;
  pcStats.netDown = down;
  pcStats.cpuClock = (uint16_t)clock;
  pcStats.valid = true;
  pcStats.lastUpdate = millis();
  if (disp.page == DPAGE_PC) disp.dirty = true;
  txOk();
}

// WEA city=..;temp=<C>;desc=..;hum=<0-100>;tmin=<C>;tmax=<C>;code=<WMO>[;wind=<km/h>;aqi=<0-500>;pm25=<ug/m3>]
// 与设备端在线天气共用 weatherInfo（后写覆盖），source 标记为 "pc"
void cmdWeather(const String& args) {
  KvPair kv[12];
  const int n = parsePairs(args, kv, 12);
  if (!n) { txErr("empty"); return; }

  char city[24], desc[32];
  city[0] = '\0';
  desc[0] = '\0';
  bool hasTemp = false, hasTmin = false, hasTmax = false, hasHum = false, hasCode = false;
  bool hasWind = false, hasAqi = false, hasPm25 = false;
  int temp = 0, tmin = 0, tmax = 0, hum = -1, code = 0;
  int wind = -1, aqi = -1, pm25 = -1;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    const String& val = kv[i].value;
    if (k == "city") {
      fitUtf8(city, sizeof(city), val.c_str(), 11, true);
    } else if (k == "desc") {
      fitUtf8(desc, sizeof(desc), val.c_str(), 15, true);
    } else if (k == "temp" || k == "tmin" || k == "tmax") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -90 || v > 70) { txErr("bad temp"); return; }
      if (k == "temp") { temp = v; hasTemp = true; }
      else if (k == "tmin") { tmin = v; hasTmin = true; }
      else { tmax = v; hasTmax = true; }
    } else if (k == "hum") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -1 || v > 100) { txErr("bad hum"); return; }
      hum = v;
      hasHum = true;
    } else if (k == "code") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < 0 || v > 99) { txErr("bad code"); return; }
      code = v;
      hasCode = true;
    } else if (k == "wind") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -1 || v > 300) { txErr("bad wind"); return; }
      wind = v;
      hasWind = true;
    } else if (k == "aqi") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -1 || v > 500) { txErr("bad aqi"); return; }
      aqi = v;
      hasAqi = true;
    } else if (k == "pm25") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -1 || v > 2000) { txErr("bad pm25"); return; }
      pm25 = v;
      hasPm25 = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (!hasTemp) { txErr("missing temp"); return; }
  if (!hasTmin) tmin = temp;
  if (!hasTmax) tmax = temp;

  strlcpy(weatherInfo.city, city, sizeof(weatherInfo.city));
  strlcpy(weatherInfo.desc, desc, sizeof(weatherInfo.desc));
  weatherInfo.temp = (int16_t)temp;
  weatherInfo.tmin = (int16_t)tmin;
  weatherInfo.tmax = (int16_t)tmax;
  weatherInfo.humidity = hasHum ? (int8_t)hum : -1;
  weatherInfo.wind = hasWind ? (int16_t)wind : -1;
  weatherInfo.aqi = hasAqi ? (int16_t)aqi : -1;
  weatherInfo.pm25 = hasPm25 ? (int16_t)pm25 : -1;
  weatherInfo.code = hasCode ? (uint16_t)code : 0;
  strlcpy(weatherInfo.source, "pc", sizeof(weatherInfo.source));
  weatherInfo.valid = true;
  weatherInfo.lastUpdate = millis();
  if (disp.page == DPAGE_WEATHER || disp.page == DPAGE_NET) disp.dirty = true;
  menuNeedsRedraw = true;
  txOk();
}

// DISP page=<0-5|status|pc|weather|anim|net|game|next|prev>;auto=<0|1>;bright=<0-100>;game=<dirt|ets2|cs2|next|0-2>
// v5.1：page=game / 5 仅在手柄（GAMEPAD）模式可用，其他模式返回 ERR:game only in gamepad；next/prev 自动跳过不可用页
void cmdDisp(const String& args) {
  KvPair kv[14];
  const int n = parsePairs(args, kv, 14);
  if (!n) { txErr("empty"); return; }

  int newPage = (int)disp.page;
  bool newAuto = disp.autoRotate;
  int newBright = (int)disp.brightness;
  int newSecondBright = (int)secondBrightPct;
  // v5.10.12：副屏颜色校准（RGB 增益 50..150%，红蓝互换 / 反色）
  int newToneR = (int)secondToneR;
  int newToneG = (int)secondToneG;
  int newToneB = (int)secondToneB;
  bool newSwap = secondSwap;
  bool newInv = secondInvert;
  bool calChanged = false;
  int newSecond = (int)secondPage;
  int newGame = (int)gameSel;
  int newPcStyle = (int)pcStyle;
  int newNetStyle = (int)netStyle;
  int newGStyle = -1;
  int newGVis = -1;
  int newCfgGame = (int)gameSel;   // v5.10.0：gsel 仅指定 gstyle/gvis 作用对象，不切换当前游戏
  bool pageChanged = false;
  bool secondChanged = false;
  bool gameChanged = false;
  bool pcStyleChanged = false;
  bool netStyleChanged = false;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "page") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "next") newPage = nextAllowedPage(newPage, 1);
      else if (lv == "prev") newPage = nextAllowedPage(newPage, -1);
      else if (lv == "status") newPage = (int)DPAGE_STATUS;
      else if (lv == "pc") newPage = (int)DPAGE_PC;
      else if (lv == "weather") newPage = (int)DPAGE_WEATHER;
      else if (lv == "anim") newPage = (int)DPAGE_ANIM;
      else if (lv == "net") newPage = (int)DPAGE_NET;
      else if (lv == "game") newPage = (int)DPAGE_GAME;
      else if (lv == "music") newPage = (int)DPAGE_MUSIC;
      else if (lv == "clock") newPage = (int)DPAGE_CLOCK;
      else if (lv == "radio") newPage = (int)DPAGE_RADIO;
      else if (lv == "term") newPage = (int)DPAGE_TERM;
      else {
        int pv = 0;
        if (!parseIntStrict(v, pv) || pv < 0 || pv >= (int)DPAGE_COUNT) { txErr("bad page"); return; }
        newPage = pv;
      }
      if (!pageAllowedForCurrentMode(newPage)) { txErr("game only in gamepad"); return; }
      pageChanged = true;
    } else if (k == "second" || k == "page2") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "follow" || lv == "mirror" || lv == "main" || lv == "-1") newSecond = -1;
      else if (lv == "status") newSecond = (int)DPAGE_STATUS;
      else if (lv == "pc") newSecond = (int)DPAGE_PC;
      else if (lv == "weather") newSecond = (int)DPAGE_WEATHER;
      else if (lv == "anim") newSecond = (int)DPAGE_ANIM;
      else if (lv == "net") newSecond = (int)DPAGE_NET;
      else if (lv == "game") newSecond = (int)DPAGE_GAME;
      else if (lv == "music") newSecond = (int)DPAGE_MUSIC;
      else if (lv == "clock") newSecond = (int)DPAGE_CLOCK;
      else if (lv == "radio") newSecond = (int)DPAGE_RADIO;
      else if (lv == "term") newSecond = (int)DPAGE_TERM;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < -1 || sv >= (int)DPAGE_COUNT) { txErr("bad second"); return; }
        newSecond = sv;
      }
      secondChanged = true;
    } else if (k == "auto") {
      if (v == "1" || v == "true" || v == "on") newAuto = true;
      else if (v == "0" || v == "false" || v == "off") newAuto = false;
      else { txErr("bad auto"); return; }
    } else if (k == "bright" || k == "brightness") {
      int bv = 0;
      if (!parseIntStrict(v, bv) || bv < 0 || bv > 100) { txErr("bad bright"); return; }
      newBright = bv;
    } else if (k == "bright2" || k == "brightness2" || k == "secondbright") {
      int bv = 0;
      if (!parseIntStrict(v, bv) || bv < 0 || bv > 100) { txErr("bad bright2"); return; }
      newSecondBright = bv;
    } else if (k == "toneR2" || k == "toner2") {
      int tv = 0;
      if (!parseIntStrict(v, tv) || tv < 50 || tv > 150) { txErr("bad toneR2"); return; }
      newToneR = tv;
      calChanged = true;
    } else if (k == "toneG2" || k == "toneg2") {
      int tv = 0;
      if (!parseIntStrict(v, tv) || tv < 50 || tv > 150) { txErr("bad toneG2"); return; }
      newToneG = tv;
      calChanged = true;
    } else if (k == "toneB2" || k == "toneb2") {
      int tv = 0;
      if (!parseIntStrict(v, tv) || tv < 50 || tv > 150) { txErr("bad toneB2"); return; }
      newToneB = tv;
      calChanged = true;
    } else if (k == "swap2" || k == "rgb2") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "1" || lv == "true" || lv == "on" || lv == "bgr" || lv == "swap") newSwap = true;
      else if (lv == "0" || lv == "false" || lv == "off" || lv == "rgb" || lv == "normal") newSwap = false;
      else { txErr("bad swap2"); return; }
      calChanged = true;
    } else if (k == "inv2" || k == "invert2") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "1" || lv == "true" || lv == "on") newInv = true;
      else if (lv == "0" || lv == "false" || lv == "off") newInv = false;
      else { txErr("bad inv2"); return; }
      calChanged = true;
    } else if (k == "game") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "dirt" || lv == "dirt2" || lv == "dirt-rally-2" || lv == "rally") newGame = (int)GAME_SEL_DIRT;
      else if (lv == "ets2" || lv == "eurotruck" || lv == "truck") newGame = (int)GAME_SEL_ETS2;
      else if (lv == "cs2" || lv == "csgo" || lv == "counter-strike") newGame = (int)GAME_SEL_CS2;
      else if (lv == "next") newGame = ((int)gameSel + 1) % (int)GAME_SEL_COUNT;
      else if (lv == "prev") newGame = ((int)gameSel + (int)GAME_SEL_COUNT - 1) % (int)GAME_SEL_COUNT;
      else {
        int gv = 0;
        if (!parseIntStrict(v, gv) || gv < 0 || gv >= (int)GAME_SEL_COUNT) { txErr("bad game"); return; }
        newGame = gv;
      }
      gameChanged = true;
    } else if (k == "pcstyle") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newPcStyle = ((int)pcStyle + 1) % (int)PC_STYLE_COUNT;
      else if (lv == "prev") newPcStyle = ((int)pcStyle + (int)PC_STYLE_COUNT - 1) % (int)PC_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)PC_STYLE_COUNT) { txErr("bad pcstyle"); return; }
        newPcStyle = sv;
      }
      pcStyleChanged = true;
    } else if (k == "netstyle") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newNetStyle = ((int)netStyle + 1) % (int)NET_STYLE_COUNT;
      else if (lv == "prev") newNetStyle = ((int)netStyle + (int)NET_STYLE_COUNT - 1) % (int)NET_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)NET_STYLE_COUNT) { txErr("bad netstyle"); return; }
        newNetStyle = sv;
      }
      netStyleChanged = true;
    } else if (k == "gsel") {
      String lv = v; lv.toLowerCase();
      if (lv == "dirt" || lv == "dirt2" || lv == "rally") newCfgGame = (int)GAME_SEL_DIRT;
      else if (lv == "ets2" || lv == "eurotruck" || lv == "truck") newCfgGame = (int)GAME_SEL_ETS2;
      else if (lv == "cs2" || lv == "csgo") newCfgGame = (int)GAME_SEL_CS2;
      else {
        int gv = 0;
        if (!parseIntStrict(v, gv) || gv < 0 || gv >= (int)GAME_SEL_COUNT) { txErr("bad gsel"); return; }
        newCfgGame = gv;
      }
    } else if (k == "gstyle") {
      int sv = 0;
      if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)GAME_GAUGE_STYLE_COUNT) { txErr("bad gstyle"); return; }
      newGStyle = sv;
    } else if (k == "gvis") {
      int mv = 0;
      if (!parseIntStrict(v, mv) || mv < 0 || mv > 127) { txErr("bad gvis"); return; }
      newGVis = mv;
    } else {
      txErr("unknown field");
      return;
    }
  }

  disp.autoRotate = newAuto;
  disp.brightness = (uint8_t)newBright;
  secondBrightPct = (uint8_t)newSecondBright;
  displayApplyBrightness();
  if (calChanged) {
    secondToneR = (uint8_t)newToneR;
    secondToneG = (uint8_t)newToneG;
    secondToneB = (uint8_t)newToneB;
    secondSwap = newSwap;
    secondInvert = newInv;
    displayApplySecondCal();   // v5.10.12：面板级 + 像素级副屏校准立即生效
  }
  if (pcStyleChanged) {
    pcStyle = (uint8_t)newPcStyle;
    prefs.putUChar("pcStyle", pcStyle);
  }
  if (netStyleChanged) {
    netStyle = (uint8_t)newNetStyle;
    prefs.putUChar("netStyle", netStyle);
  }
  if (gameChanged) {
    gameSelectSet(newGame, true, false);
    disp.dirty = true;
  }
  if (newGStyle >= 0 || newGVis >= 0) {
    const int g = (newCfgGame >= 0 && newCfgGame < 3) ? newCfgGame : 0;
    const uint8_t limit = (uint8_t)((1u << gameParamCount((uint8_t)g)) - 1u);
    if (newGStyle >= 0) {
      gameStyle[g] = (uint8_t)newGStyle;
      if (g == 0) prefs.putUChar("gStyle0", gameStyle[g]);
      else if (g == 1) prefs.putUChar("gStyle1", gameStyle[g]);
      else prefs.putUChar("gStyle2", gameStyle[g]);
    }
    if (newGVis >= 0) {
      gameVis[g] = (uint8_t)newGVis & limit;
      if (g == 0) prefs.putUChar("gVis0", gameVis[g]);
      else if (g == 1) prefs.putUChar("gVis1", gameVis[g]);
      else prefs.putUChar("gVis2", gameVis[g]);
    }
    disp.dirty = true;
    disp.lastDraw = 0;
  }
  if (pageChanged) {
    displaySetPage(newPage, false, false);   // 校验可用性、记录上次普通页、重置轮播计时 / 动画脏标记
  }
  if (secondChanged) {
    displaySetSecondPage(newSecond, false, false);   // 副屏常驻页面（-1=跟随主屏，0..7=固定页面）
  }
  disp.dirty = true;
  displaySaveSettings();
  txOk();
}

// ================= v5.11.0 收音机 FM 串口命令：RADIO? / RADIO ... / RADIOSTAT ... =================
void cmdRadioQuery() {
  const int idx = radioStationIdx();
  const RadioStation* st = radioStationAt(idx);
  String j;
  j.reserve(1280);
  j = "{\"on\":"; j += radioOn ? "true" : "false";
  j += ",\"bandMin\":87.5,\"bandMax\":108.0,\"step\":0.1";
  char fb[10];
  radioFormatFreq(fb, sizeof(fb));
  j += ",\"freq\":"; j += fb;
  j += ",\"freqX10\":"; j += String((int)radioFreqX10);
  // v5.11.3：当前地区与地区内电台序号 / 数量（stationIdx / stationCount 均为当前地区内局部值）
  j += ",\"region\":"; j += String((int)radioRegion);
  j += ",\"regionName\":\""; j += RADIO_REGIONS[radioRegion].name; j += "\"";
  j += ",\"regionCount\":"; j += String((int)RADIO_REGION_COUNT);
  j += ",\"station\":\""; j += st ? jsonEscape(st->name) : ""; j += "\"";
  j += ",\"stationIdx\":"; j += String(idx);
  j += ",\"stationCount\":"; j += String(radioRegionCount(radioRegion));
  j += ",\"url\":\""; j += st ? jsonEscape(st->url) : ""; j += "\"";
  j += ",\"style\":"; j += String((int)radioStyle);
  j += ",\"styleName\":\""; j += radioStyleNameCn(radioStyle); j += "\"";
  j += ",\"styleCount\":"; j += String((int)RADIO_STYLE_COUNT);
  j += ",\"volume\":"; j += String((int)radioVolume);
  j += ",\"pcState\":\"";
  j += (radioOn && idx >= 0) ? radioPcStateName(radioPcState) : "stopped";
  j += "\",\"pcMsg\":\""; j += jsonEscape(radioPcMsg); j += "\"";
  j += ",\"pcStateAge\":"; j += String((unsigned long)((millis() - radioPcStateAt) / 1000UL));
  j += ",\"wifi\":\""; j += wifiStateKey(); j += "\"";
  j += "}";
  txJson(j);
}

// RADIO on=0|1;region=0..31|next|prev;freq=87.5..108.0|next|prev|up|down;style=0..3|next|prev;vol=0..100
// v5.11.3：新增 region（地区 0..31 / next / prev；可与 on/freq/style/vol 同条组合：先切地区，再按新地区处理频率动作；
// 只给 region 时自动调到新地区里最接近当前频率的电台）。频率严格限制在合法 FM 广播频段 87.5–108.0MHz（步进 0.1MHz），
// 越界返回 ERR:bad freq；非法地区 ERR:bad region；on=1 但最终频率在该地区没有电台时 ERR:no station；任一字段非法时整条命令不生效。
void cmdRadio(const String& args) {
  KvPair kv[8];
  const int n = parsePairs(args, kv, 8);
  if (!n) { txErr("empty"); return; }
  bool newOn = radioOn;
  bool onGiven = false;
  int styleSel = (int)radioStyle;
  bool styleGiven = false;
  bool styleNext = false, stylePrev = false;
  int newVol = (int)radioVolume;
  bool volGiven = false;
  int regionSel = (int)radioRegion;
  bool regionGiven = false, regionNext = false, regionPrev = false;
  enum RadioFreqAct { RF_NONE, RF_SET, RF_UP, RF_DOWN, RF_NEXT, RF_PREV };
  RadioFreqAct fAct = RF_NONE;
  uint16_t fSet = radioFreqX10;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "on" || k == "play" || k == "power") {
      String lv = v; lv.toLowerCase();
      if (lv == "1" || lv == "true" || lv == "on" || lv == "play") newOn = true;
      else if (lv == "0" || lv == "false" || lv == "off" || lv == "stop") newOn = false;
      else { txErr("bad on"); return; }
      onGiven = true;
    } else if (k == "region" || k == "area") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") { regionNext = true; regionGiven = true; }
      else if (lv == "prev") { regionPrev = true; regionGiven = true; }
      else {
        int rv = 0;
        if (!parseIntStrict(v, rv) || rv < 0 || rv >= (int)RADIO_REGION_COUNT) { txErr("bad region"); return; }
        regionSel = rv;
        regionGiven = true;
      }
    } else if (k == "freq" || k == "frequency" || k == "fm") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") { fAct = RF_NEXT; }
      else if (lv == "prev") { fAct = RF_PREV; }
      else if (lv == "up") { fAct = RF_UP; }
      else if (lv == "down") { fAct = RF_DOWN; }
      else {
        float fv = 0.0f;
        if (!parseFloatStrict(v, fv)) { txErr("bad freq"); return; }
        long fx10 = lroundf(fv * 10.0f);
        if (fx10 < (long)RADIO_FREQ_MIN_X10 || fx10 > (long)RADIO_FREQ_MAX_X10) { txErr("bad freq"); return; }
        fAct = RF_SET;
        fSet = (uint16_t)fx10;
      }
    } else if (k == "style") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") { styleNext = true; styleGiven = true; }
      else if (lv == "prev") { stylePrev = true; styleGiven = true; }
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)RADIO_STYLE_COUNT) { txErr("bad style"); return; }
        styleSel = sv;
        styleGiven = true;
      }
    } else if (k == "vol" || k == "volume") {
      int vv = 0;
      if (!parseIntStrict(v, vv) || vv < 0 || vv > 100) { txErr("bad vol"); return; }
      newVol = vv;
      volGiven = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  // 生效地区（next / prev 按当前地区循环）
  uint8_t effRegion = radioRegion;
  if (regionGiven) {
    int rs = regionSel;
    if (regionNext) rs = ((int)radioRegion + 1) % (int)RADIO_REGION_COUNT;
    else if (regionPrev) rs = ((int)radioRegion + (int)RADIO_REGION_COUNT - 1) % (int)RADIO_REGION_COUNT;
    effRegion = (uint8_t)rs;
  }
  // 预判最终频率（先切地区并选最接近电台，再应用 freq 动作）：on=1 且该频率在该地区没有电台时拒绝整条命令（避免“播放中”却无台可播）
  const uint16_t startF = regionGiven ? radioRegionNearestFreq(effRegion, radioFreqX10) : radioFreqX10;
  uint16_t eff = startF;
  if (fAct == RF_SET) eff = fSet;
  else if (fAct == RF_UP) eff = (uint16_t)clampInt((int)startF + 1, (int)RADIO_FREQ_MIN_X10, (int)RADIO_FREQ_MAX_X10);
  else if (fAct == RF_DOWN) eff = (uint16_t)clampInt((int)startF - 1, (int)RADIO_FREQ_MIN_X10, (int)RADIO_FREQ_MAX_X10);
  else if (fAct == RF_NEXT) eff = radioSeekTargetIn(effRegion, startF, 1);
  else if (fAct == RF_PREV) eff = radioSeekTargetIn(effRegion, startF, -1);
  if (onGiven && newOn && !radioOn && !radioFreqHasStationIn(effRegion, eff)) { txErr("no station"); return; }
  // 全部字段校验通过后统一应用：先切地区，再按切换后的当前频率应用频率动作
  if (regionGiven) radioSetRegion(effRegion, true);
  if (fAct == RF_UP) radioApplyFreq((uint16_t)clampInt((int)radioFreqX10 + 1, (int)RADIO_FREQ_MIN_X10, (int)RADIO_FREQ_MAX_X10));
  else if (fAct == RF_DOWN) radioApplyFreq((uint16_t)clampInt((int)radioFreqX10 - 1, (int)RADIO_FREQ_MIN_X10, (int)RADIO_FREQ_MAX_X10));
  else if (fAct == RF_NEXT) radioSeekStation(1);
  else if (fAct == RF_PREV) radioSeekStation(-1);
  else if (fAct == RF_SET) radioApplyFreq(fSet);
  if (styleGiven) {
    int st = styleSel;
    if (styleNext) st = ((int)radioStyle + 1) % (int)RADIO_STYLE_COUNT;
    else if (stylePrev) st = ((int)radioStyle + (int)RADIO_STYLE_COUNT - 1) % (int)RADIO_STYLE_COUNT;
    radioSetStyle(st);
  }
  if (volGiven) radioSetVolume(newVol);
  if (onGiven) radioSetOn(newOn);
  txOk();
}

// RADIOSTAT st=connecting|playing|error|stopped[;msg=...]：pc-agent 回传实际播放状态（不持久化）
void cmdRadioStat(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  int newSt = -1;
  bool haveMsg = false;
  char newMsg[48] = "";
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "st" || k == "state") {
      String lv = v; lv.toLowerCase();
      if (lv == "stopped" || lv == "idle" || lv == "stop") newSt = 0;
      else if (lv == "connecting" || lv == "buffering" || lv == "opening") newSt = 1;
      else if (lv == "playing" || lv == "play") newSt = 2;
      else if (lv == "error" || lv == "failed") newSt = 3;
      else { txErr("bad st"); return; }
    } else if (k == "msg" || k == "message") {
      strlcpy(newMsg, v.c_str(), sizeof(newMsg));
      haveMsg = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (newSt < 0) { txErr("missing st"); return; }
  if (radioOn) radioPcState = (uint8_t)newSt;   // 电台关闭时忽略残留状态回传，保持 stopped
  radioPcStateAt = millis();
  if (haveMsg) strlcpy(radioPcMsg, newMsg, sizeof(radioPcMsg));
  else if (newSt != 3) radioPcMsg[0] = '\0';
  radioMarkDirty();
  txOk();
}

// ANIM preset=<0..14|next|prev|offline>[;source=offline|builtin] / ANIM source=offline|builtin
// v5.10.11：内置动画与离线动图并存——切换来源 / 预设只清除实时帧并重置播放进度，不删除 /anim/custom.anim
void cmdAnim(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  int preset = (int)animPreset;
  bool presetGiven = false;
  bool sourceGiven = false;
  bool wantOffline = false;
  bool wantBuiltin = false;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "preset" || k == "builtin" || k == "id") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "offline" || lv == "stored" || lv == "gif") {
        wantOffline = true;
      } else if (lv == "next") {
        preset = ((int)animPreset + 1) % (int)ANIM_BUILTIN_COUNT;
        wantBuiltin = true;
      } else if (lv == "prev") {
        preset = ((int)animPreset + (int)ANIM_BUILTIN_COUNT - 1) % (int)ANIM_BUILTIN_COUNT;
        wantBuiltin = true;
      } else {
        int pv = 0;
        if (!parseIntStrict(v, pv) || pv < 0 || pv >= (int)ANIM_BUILTIN_COUNT) { txErr("bad preset"); return; }
        preset = pv;
        wantBuiltin = true;
      }
      presetGiven = true;
    } else if (k == "source") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "offline" || lv == "stored" || lv == "gif") wantOffline = true;
      else if (lv == "builtin" || lv == "internal" || lv == "preset") wantBuiltin = true;
      else { txErr("bad source"); return; }
      sourceGiven = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (!presetGiven && !sourceGiven) { txErr("missing preset"); return; }
  if (wantOffline && wantBuiltin) { txErr("conflict"); return; }
  if (wantOffline) {
    if (!animOfflineAvailable()) { txErr("no offline anim"); return; }
    animUseStored = true;
    prefs.putUChar("animSrc", 1);
  } else {
    animUseStored = false;
    prefs.putUChar("animSrc", 0);
    if (presetGiven) {
      animPreset = (uint8_t)preset;
      prefs.putUChar("animPreset", animPreset);
    }
  }
  // 清掉实时自定义帧并重置离线播放进度，立刻显示所选来源（离线文件保留）
  animHasFrame = false;
  animFrameDirty = false;
  animStorePlayIdx = 0;
  animStoreNextAt = 0;
  secondAnimIdx = 0;
  secondAnimNextAt = 0;
  secondDirty = true;
  if (disp.page == DPAGE_ANIM) {
    disp.dirty = true;
    disp.lastDraw = 0;
  }
  txOk();
}

// CLOCK? → 时钟样式 / 日历样式 / 计时状态 / 倒计时分秒与报警状态 / 农历与节假日
void cmdClockQuery() {
  char lunar[80] = "", holiday[64] = "";
  const time_t nowT = time(nullptr);
  if (nowT >= 1700000000) {
    struct tm lt;
    localtime_r(&nowT, &lt);
    buildLunarAndHoliday(lt, lunar, sizeof(lunar), holiday, sizeof(holiday));
  }
  String j;
  j.reserve(760);
  j = "{\"style\":"; j += String((int)clockStyle);
  j += ",\"styleName\":\""; j += clockStyleNameCn(clockStyle); j += "\"";
  j += ",\"infoStyle\":"; j += String((int)clockInfoStyle);
  j += ",\"infoStyleName\":\""; j += clockInfoStyleNameCn(clockInfoStyle); j += "\"";
  j += ",\"beep\":"; j += clockBeep ? "true" : "false";
  j += ",\"swRunning\":"; j += swRunning ? "true" : "false";
  j += ",\"swMs\":"; j += String((unsigned long)swAccumMs);
  j += ",\"cdRunning\":"; j += cdRunning ? "true" : "false";
  j += ",\"cdRemainSec\":"; j += String((unsigned long)((cdRemainMs + 999UL) / 1000UL));
  j += ",\"cdSetSec\":"; j += String((int)cdSetSec);
  j += ",\"cdSetMin\":"; j += String((int)(cdSetSec / 60));
  j += ",\"cdStyle\":"; j += String((int)countdownStyle);
  j += ",\"cdStyleName\":\""; j += countdownStyleNameCn(countdownStyle); j += "\"";
  j += ",\"swStyle\":"; j += String((int)stopwatchStyle);
  j += ",\"swStyleName\":\""; j += stopwatchStyleNameCn(stopwatchStyle); j += "\"";
  j += ",\"cdAlarm\":"; j += String((int)alarmSound);
  j += ",\"cdAlarmName\":\""; j += alarmSoundNameCn(alarmSound); j += "\"";
  j += ",\"cdAlarmEnabled\":"; j += cdAlarmEnabled ? "true" : "false";
  j += ",\"cdAlarmActive\":"; j += cdAlarmActive ? "true" : "false";
  uint32_t alarmLeft = 0;
  if (cdAlarmActive) {
    const uint32_t elapsed = (uint32_t)(millis() - cdAlarmStartedAt);
    alarmLeft = (elapsed >= CD_ALARM_MAX_MS) ? 0 : ((CD_ALARM_MAX_MS - elapsed + 999UL) / 1000UL);
  }
  j += ",\"cdAlarmRemainSec\":"; j += String((unsigned long)alarmLeft);
  j += ",\"cdAlarmNotes\":"; j += String((unsigned long)cdAlarmNotesPlayed);
  j += ",\"tool\":\""; j += (clockToolView == 1 ? "stopwatch" : (clockToolView == 2 ? "countdown" : "none")); j += "\"";
  j += ",\"lunar\":\""; j += jsonEscape(lunar);
  j += "\",\"holiday\":\""; j += jsonEscape(holiday); j += "\"}";
  txJson(j);
}

static bool parseMmSs(const String& raw, uint16_t& outSec) {
  String s = raw;
  s.trim();
  const int c = s.indexOf(':');
  if (c <= 0 || c >= (int)s.length() - 1) return false;
  String a = s.substring(0, c);
  String b = s.substring(c + 1);
  a.trim(); b.trim();
  int mm = 0, ss = 0;
  if (!parseIntStrict(a, mm) || !parseIntStrict(b, ss)) return false;
  if (mm < 0 || mm > 180 || ss < 0 || ss > 59) return false;
  const long total = (long)mm * 60L + (long)ss;
  if (total < 1 || total > 10800) return false;
  outSec = (uint16_t)total;
  return true;
}

// CLOCK style=0..19|next|prev; info=0..4|next|prev; beep=0|1; sw=start|pause|reset;
//       cd=start|pause|stop|toggle|reset|clear; sec=1..10800 | min=1..180 | mmss=MM:SS;
//       cdstyle=0..6|next|prev; swstyle=0..3|next|prev; alarm=0..5|next|prev|stop|test; alarm_en=0|1; tool=...
void cmdClock(const String& args) {
  KvPair kv[16];
  const int n = parsePairs(args, kv, 16);
  if (!n) { txErr("empty"); return; }
  int newStyle = (int)clockStyle;
  int newInfoStyle = (int)clockInfoStyle;
  int newCdStyle = (int)countdownStyle;
  int newSwStyle = (int)stopwatchStyle;
  int newAlarmSound = (int)alarmSound;
  bool newBeep = clockBeep;
  bool newAlarmEnabled = cdAlarmEnabled;
  uint16_t newSec = cdSetSec;
  bool styleGiven = false, infoGiven = false, cdStyleGiven = false, swStyleGiven = false, alarmStyleGiven = false;
  bool beepGiven = false, secGiven = false, alarmEnGiven = false;
  bool alarmStopAct = false, alarmTestAct = false;
  String swAct = "", cdAct = "", toolAct = "";
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "style") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newStyle = ((int)clockStyle + 1) % (int)CLOCK_STYLE_COUNT;
      else if (lv == "prev") newStyle = ((int)clockStyle + (int)CLOCK_STYLE_COUNT - 1) % (int)CLOCK_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)CLOCK_STYLE_COUNT) { txErr("bad style"); return; }
        newStyle = sv;
      }
      styleGiven = true;
    } else if (k == "info" || k == "infostyle") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newInfoStyle = ((int)clockInfoStyle + 1) % (int)CLOCK_INFO_STYLE_COUNT;
      else if (lv == "prev") newInfoStyle = ((int)clockInfoStyle + (int)CLOCK_INFO_STYLE_COUNT - 1) % (int)CLOCK_INFO_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)CLOCK_INFO_STYLE_COUNT) { txErr("bad info"); return; }
        newInfoStyle = sv;
      }
      infoGiven = true;
    } else if (k == "beep") {
      String lv = v; lv.toLowerCase();
      if (lv == "1" || lv == "true" || lv == "on") newBeep = true;
      else if (lv == "0" || lv == "false" || lv == "off") newBeep = false;
      else { txErr("bad beep"); return; }
      beepGiven = true;
    } else if (k == "sw") {
      swAct = v; swAct.toLowerCase();
      if (swAct != "start" && swAct != "pause" && swAct != "stop" && swAct != "toggle" && swAct != "reset") { txErr("bad sw"); return; }
    } else if (k == "cd") {
      cdAct = v; cdAct.toLowerCase();
      if (cdAct != "start" && cdAct != "pause" && cdAct != "stop" && cdAct != "toggle" && cdAct != "reset" && cdAct != "clear") { txErr("bad cd"); return; }
    } else if (k == "min" || k == "minutes") {
      int mv = 0;
      if (!parseIntStrict(v, mv) || mv < 1 || mv > 180) { txErr("bad min"); return; }
      newSec = (uint16_t)(mv * 60); secGiven = true;
    } else if (k == "sec" || k == "seconds") {
      int sv = 0;
      if (!parseIntStrict(v, sv) || sv < 1 || sv > 10800) { txErr("bad sec"); return; }
      newSec = (uint16_t)sv; secGiven = true;
    } else if (k == "mmss" || k == "dur") {
      uint16_t parsed = 0;
      if (!parseMmSs(v, parsed)) { txErr("bad mmss"); return; }
      newSec = parsed; secGiven = true;
    } else if (k == "cdstyle") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newCdStyle = ((int)countdownStyle + 1) % (int)COUNTDOWN_STYLE_COUNT;
      else if (lv == "prev") newCdStyle = ((int)countdownStyle + (int)COUNTDOWN_STYLE_COUNT - 1) % (int)COUNTDOWN_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)COUNTDOWN_STYLE_COUNT) { txErr("bad cdstyle"); return; }
        newCdStyle = sv;
      }
      cdStyleGiven = true;
    } else if (k == "swstyle") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newSwStyle = ((int)stopwatchStyle + 1) % (int)STOPWATCH_STYLE_COUNT;
      else if (lv == "prev") newSwStyle = ((int)stopwatchStyle + (int)STOPWATCH_STYLE_COUNT - 1) % (int)STOPWATCH_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)STOPWATCH_STYLE_COUNT) { txErr("bad swstyle"); return; }
        newSwStyle = sv;
      }
      swStyleGiven = true;
    } else if (k == "alarm") {
      String lv = v; lv.toLowerCase();
      if (lv == "stop" || lv == "off") alarmStopAct = true;
      else if (lv == "test" || lv == "start") alarmTestAct = true;
      else if (lv == "next") newAlarmSound = ((int)alarmSound + 1) % (int)ALARM_SOUND_COUNT;
      else if (lv == "prev") newAlarmSound = ((int)alarmSound + (int)ALARM_SOUND_COUNT - 1) % (int)ALARM_SOUND_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)ALARM_SOUND_COUNT) { txErr("bad alarm"); return; }
        newAlarmSound = sv;
      }
      if (!alarmStopAct && !alarmTestAct) alarmStyleGiven = true;
    } else if (k == "alarm_en" || k == "alarmon") {
      String lv = v; lv.toLowerCase();
      if (lv == "1" || lv == "true" || lv == "on") newAlarmEnabled = true;
      else if (lv == "0" || lv == "false" || lv == "off") newAlarmEnabled = false;
      else { txErr("bad alarm_en"); return; }
      alarmEnGiven = true;
    } else if (k == "tool") {
      toolAct = v; toolAct.toLowerCase();
      if (toolAct != "stopwatch" && toolAct != "sw" && toolAct != "countdown" && toolAct != "cd" && toolAct != "exit" && toolAct != "none") {
        txErr("bad tool"); return;
      }
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (styleGiven) {
    clockStyle = (uint8_t)newStyle;
    prefs.putUChar("clockStyle", clockStyle);
  }
  if (infoGiven) {
    clockInfoStyle = (uint8_t)newInfoStyle;
    prefs.putUChar("clockInfo", clockInfoStyle);
  }
  if (beepGiven) {
    clockBeep = newBeep;
    prefs.putBool("clockBeep", clockBeep);
    if (!clockBeep) {
      cdTickPulsesLeft = 0;
      if (!cdAlarmActive) noTone(BUZZER_PIN);
    }
  }
  if (secGiven) {
    clockSetCountdownSeconds(newSec);
    prefs.putUInt("cdSec", (uint32_t)cdSetSec);
    prefs.putUInt("cdMin", (uint32_t)((cdSetSec + 59) / 60));
  }
  if (cdStyleGiven) {
    countdownStyle = (uint8_t)newCdStyle;
    prefs.putUChar("cdStyle", countdownStyle);
  }
  if (swStyleGiven) {
    stopwatchStyle = (uint8_t)newSwStyle;
    prefs.putUChar("swStyle", stopwatchStyle);
  }
  if (alarmStyleGiven) {
    alarmSound = (uint8_t)newAlarmSound;
    prefs.putUChar("cdAlarm", alarmSound);
    if (cdAlarmActive) { cdAlarmNoteIdx = 0; cdAlarmNextAt = millis(); }
  }
  if (alarmEnGiven) {
    cdAlarmEnabled = newAlarmEnabled;
    prefs.putBool("cdAlarmOn", cdAlarmEnabled);
    if (!cdAlarmEnabled && cdAlarmActive) clockAlarmStop();
  }
  if (swAct.length()) {
    if (swAct == "reset") clockResetStopwatch();
    else if (swAct == "start") { if (!swRunning) clockToggleStopwatch(); }
    else if (swAct == "pause" || swAct == "stop") { if (swRunning) clockToggleStopwatch(); }
    else clockToggleStopwatch();
  }
  if (cdAct.length()) {
    if (cdAct == "reset" || cdAct == "clear") clockResetCountdown();
    else if (cdAct == "start") {
      if (cdAlarmActive) clockAlarmStop();
      if (!cdRunning) clockToggleCountdown();
    } else if (cdAct == "pause") {
      if (cdRunning) clockToggleCountdown();
    } else if (cdAct == "stop") {
      if (cdRunning) clockToggleCountdown();
      if (cdAlarmActive) clockAlarmStop();
    } else {
      clockToggleCountdown();
    }
  }
  if (alarmStopAct) clockAlarmStop();
  if (alarmTestAct) clockAlarmStart(millis(), true);
  if (toolAct.length()) {
    if (toolAct == "stopwatch" || toolAct == "sw") clockEnterTool(1);
    else if (toolAct == "countdown" || toolAct == "cd") clockEnterTool(2);
    else clockExitTool();
  }
  if (disp.page == DPAGE_CLOCK || clockToolView != 0) { disp.dirty = true; disp.lastDraw = 0; }
  txOk();
}

// RGB? → 板载 WS2812 灯效 / 颜色 / 亮度 / 音乐律动 / 引脚复用 / 当前输出
void cmdRgbQuery() {
  const uint32_t nowMs = millis();
  const bool fresh = musicHasTelemetry && (uint32_t)(nowMs - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  const bool musicPlaying = fresh && (musicTelemetry.flags & 0x02) && musicAudioActive;
  const bool musicActive = rgbMusic && (rgbMode != RGB_OFF) && (rgbBright > 0) && musicPlaying;
  int pin = -1;
  const char* share = "off";
#if RGB_LED_ENABLE && (RGB_LED_PIN >= 0)
  pin = (int)RGB_LED_PIN;
  share = rgbShareTft2Bl() ? "bl" : (rgbShareTft2Cs() ? "cs" : "gpio");
#endif
  char hex[12], outHex[12];
  snprintf(hex, sizeof(hex), "#%06lX", (unsigned long)(rgbColor & 0xFFFFFFUL));
  snprintf(outHex, sizeof(outHex), "#%06lX", (unsigned long)(rgbLastOut & 0xFFFFFFUL));
  String j;
  j.reserve(300);
  j = "{\"mode\":"; j += String((int)rgbMode);
  j += ",\"modeName\":\""; j += rgbModeNameCn(rgbMode); j += "\"";
  j += ",\"color\":\""; j += hex; j += "\"";
  j += ",\"r\":"; j += String((int)((rgbColor >> 16) & 0xFF));
  j += ",\"g\":"; j += String((int)((rgbColor >> 8) & 0xFF));
  j += ",\"b\":"; j += String((int)(rgbColor & 0xFF));
  j += ",\"bright\":"; j += String((int)rgbBright);
  j += ",\"music\":"; j += rgbMusic ? "true" : "false";
  j += ",\"musicActive\":"; j += musicActive ? "true" : "false";
  j += ",\"pin\":"; j += String(pin);
  j += ",\"share\":\""; j += share; j += "\"";
  j += ",\"out\":\""; j += outHex; j += "\"}";
  txJson(j);
}

// 解析颜色：RRGGBB / #RRGGBB / R,G,B（十进制）
static bool parseRgbColor(const String& in, uint32_t& out) {
  String v = in;
  v.trim();
  if (v.startsWith("#")) v = v.substring(1);
  const int c1 = v.indexOf(',');
  if (c1 >= 0) {
    const int c2 = v.indexOf(',', c1 + 1);
    if (c1 <= 0 || c2 < 0) return false;
    int r = 0, g = 0, b = 0;
    if (!parseIntStrict(v.substring(0, c1), r) || !parseIntStrict(v.substring(c1 + 1, c2), g) ||
        !parseIntStrict(v.substring(c2 + 1), b)) return false;
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) return false;
    out = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    return true;
  }
  if (v.length() != 6) return false;
  uint32_t val = 0;
  for (int i = 0; i < 6; i++) {
    const int n = hexNibble(v[i]);
    if (n < 0) return false;
    val = (val << 4) | (uint32_t)n;
  }
  out = val;
  return true;
}

// RGB mode=0..6|off|solid|breath|breathcolor|blink|rainbow|colorblink|next|prev;color=RRGGBB|#RRGGBB|R,G,B;bright=0..100;music=0|1
void cmdRgb(const String& args) {
  KvPair kv[6];
  const int n = parsePairs(args, kv, 6);
  if (!n) { txErr("empty"); return; }
  int newMode = (int)rgbMode;
  uint32_t newColor = rgbColor;
  int newBright = (int)rgbBright;
  bool newMusic = rgbMusic;
  bool modeGiven = false, colorGiven = false;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    const String& v = kv[i].value;
    if (k == "mode") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "next") newMode = ((int)rgbMode + 1) % (int)RGB_MODE_COUNT;
      else if (lv == "prev") newMode = ((int)rgbMode + (int)RGB_MODE_COUNT - 1) % (int)RGB_MODE_COUNT;
      else if (lv == "off" || lv == "close" || lv == "none") newMode = (int)RGB_OFF;
      else if (lv == "solid" || lv == "on" || lv == "static") newMode = (int)RGB_SOLID;
      else if (lv == "breath" || lv == "breathe") newMode = (int)RGB_BREATH;
      else if (lv == "breathcolor" || lv == "breath-color" || lv == "breath_color" || lv == "breathecolor" || lv == "cycle") newMode = (int)RGB_BREATH_COLOR;
      else if (lv == "blink" || lv == "flash") newMode = (int)RGB_BLINK;
      else if (lv == "rainbow" || lv == "flow") newMode = (int)RGB_RAINBOW;
      else if (lv == "colorblink" || lv == "color-blink" || lv == "color_blink" || lv == "palette") newMode = (int)RGB_COLOR_BLINK;
      else {
        int mv = -1;
        if (!parseIntStrict(lv, mv) || mv < 0 || mv >= (int)RGB_MODE_COUNT) { txErr("bad mode"); return; }
        newMode = mv;
      }
      modeGiven = true;
    } else if (k == "color" || k == "colour") {
      if (!parseRgbColor(v, newColor)) { txErr("bad color"); return; }
      colorGiven = true;
    } else if (k == "bright" || k == "brightness") {
      int bv = -1;
      if (!parseIntStrict(v, bv) || bv < 0 || bv > 100) { txErr("bad bright"); return; }
      newBright = bv;
    } else if (k == "music") {
      if (v == "1" || v == "on" || v == "true") newMusic = true;
      else if (v == "0" || v == "off" || v == "false") newMusic = false;
      else { txErr("bad music"); return; }
    } else {
      txErr("unknown field");
      return;
    }
  }
  rgbMode = (uint8_t)newMode;
  rgbColor = newColor & 0xFFFFFFUL;
  rgbBright = (uint8_t)newBright;
  rgbMusic = newMusic;
  rgbApplySettings(modeGiven || colorGiven);
  txOk();
}

// MUSIC? → 播放器样式 / 当前音乐状态（歌曲 / 歌词 / 进度）
void cmdMusicQuery() {
  const uint32_t nowMs = millis();
  const bool fresh = musicHasTelemetry && (uint32_t)(nowMs - musicLastPacketAt) <= MUSIC_TIMEOUT_MS;
  char prev[80], cur[80], nxt[80];
  if (fresh) {
    fitUtf8(prev, sizeof(prev), musicTelemetry.lyricPrev, 24, false);
    fitUtf8(cur, sizeof(cur), musicTelemetry.lyricCur, 24, false);
    fitUtf8(nxt, sizeof(nxt), musicTelemetry.lyricNext, 24, false);
  } else {
    prev[0] = cur[0] = nxt[0] = '\0';
  }
  String j;
  j.reserve(820);
  j = "{\"style\":"; j += String((int)musicStyle);
  j += ",\"styleName\":\""; j += musicStyleNameCn(musicStyle); j += "\"";
  j += ",\"vis\":"; j += String((int)musicVis);
  j += ",\"active\":"; j += fresh ? "true" : "false";
  j += ",\"playing\":"; j += (fresh && (musicTelemetry.flags & 0x02)) ? "true" : "false";
  j += ",\"title\":\""; j += fresh ? jsonEscape(musicTelemetry.title) : ""; j += "\"";
  j += ",\"artist\":\""; j += fresh ? jsonEscape(musicTelemetry.artist) : ""; j += "\"";
  j += ",\"progressSec\":"; j += String((int)musicTelemetry.progressSec);
  j += ",\"durationSec\":"; j += String((int)musicTelemetry.durationSec);
  j += ",\"level\":"; j += String(fresh ? (int)musicTelemetry.level : 0);
  j += ",\"beat\":"; j += String(fresh ? (int)musicTelemetry.beat : 0);
  j += ",\"audioActive\":"; j += (fresh && musicAudioActive) ? "true" : "false";
  j += ",\"spectrum\":[";
  for (int i = 0; i < (int)MUSIC_BAND_COUNT; i++) {
    if (i) j += ",";
    j += String(fresh ? (int)musicTelemetry.spectrum[i] : 0);
  }
  j += "],\"lyricPrev\":\""; j += jsonEscape(prev);
  j += "\",\"lyricCur\":\""; j += jsonEscape(cur);
  j += "\",\"lyricNext\":\""; j += jsonEscape(nxt); j += "\"}";
  txJson(j);
}

// MUSIC style=0..8|next|prev[;vis=0..63]  → 播放器样式 / 参数显隐位（bit0 歌名 / bit1 歌手 / bit2 歌词 / bit3 进度 / bit4 频谱 / bit5 时间）
void cmdMusic(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  int newStyle = (int)musicStyle;
  int newVis = (int)musicVis;
  bool styleGiven = false;
  bool visGiven = false;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "style") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newStyle = ((int)musicStyle + 1) % (int)MUSIC_STYLE_COUNT;
      else if (lv == "prev") newStyle = ((int)musicStyle + (int)MUSIC_STYLE_COUNT - 1) % (int)MUSIC_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)MUSIC_STYLE_COUNT) { txErr("bad style"); return; }
        newStyle = sv;
      }
      styleGiven = true;
    } else if (k == "vis") {
      int vv = 0;
      if (!parseIntStrict(v, vv) || vv < 0 || vv > 63) { txErr("bad vis"); return; }
      newVis = vv;
      visGiven = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (!styleGiven && !visGiven) { txErr("missing style"); return; }
  if (styleGiven) {
    musicStyle = (uint8_t)newStyle;
    prefs.putUChar("musicStyle", musicStyle);
  }
  if (visGiven) {
    musicVis = (uint8_t)newVis;
    prefs.putUChar("musicVis", musicVis);
  }
  if (disp.page == DPAGE_MUSIC) { disp.dirty = true; disp.lastDraw = 0; }
  txOk();
}

// WX style=0..3|next|prev  → 选择天气页面样式（v5.8）
void cmdWeatherStyle(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  int newStyle = (int)weatherStyle;
  bool styleGiven = false;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "style") {
      String lv = v; lv.toLowerCase();
      if (lv == "next") newStyle = ((int)weatherStyle + 1) % (int)WEATHER_STYLE_COUNT;
      else if (lv == "prev") newStyle = ((int)weatherStyle + (int)WEATHER_STYLE_COUNT - 1) % (int)WEATHER_STYLE_COUNT;
      else {
        int sv = 0;
        if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)WEATHER_STYLE_COUNT) { txErr("bad style"); return; }
        newStyle = sv;
      }
      styleGiven = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (!styleGiven) { txErr("missing style"); return; }
  weatherStyle = (uint8_t)newStyle;
  prefs.putUChar("wxStyle", weatherStyle);
  if (disp.page == DPAGE_WEATHER) { disp.dirty = true; disp.lastDraw = 0; }
  txOk();
}

// ---------- v5.0 WiFi / 在线天气配置命令 ----------
static bool parseOnOff(const String& raw, bool& out) {
  String v = raw;
  v.trim();
  v.toLowerCase();
  if (v == "1" || v == "true" || v == "on") { out = true; return true; }
  if (v == "0" || v == "false" || v == "off") { out = false; return true; }
  return false;
}

// BOOT? → 开机动画样式（v5.8.2：动画固定保留，只切换样式）
void cmdBootQuery() {
  String j;
  j.reserve(260);
  j = "{\"style\":"; j += String((int)bootStyle);
  j += ",\"styleName\":\""; j += bootStyleNameCn(bootStyle); j += "\"";
  j += ",\"alwaysOn\":true,\"styles\":[";
  for (int i = 0; i < (int)BOOT_STYLE_COUNT; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += String(i); j += ",\"name\":\""; j += bootStyleNameCn(i); j += "\"}";
  }
  j += "]}";
  txJson(j);
}

// BOOT style=0..3 | next | prev
void cmdBoot(const String& args) {
  KvPair kv[4];
  const int n = parsePairs(args, kv, 4);
  if (!n) { txErr("empty"); return; }
  int next = (int)bootStyle;
  bool given = false;
  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    const String& val = kv[i].value;
    if (k != "style") { txErr("unknown field"); return; }
    String v = val;
    v.trim();
    v.toLowerCase();
    if (v == "next") next = (next + 1) % (int)BOOT_STYLE_COUNT;
    else if (v == "prev") next = (next + (int)BOOT_STYLE_COUNT - 1) % (int)BOOT_STYLE_COUNT;
    else {
      int sv = 0;
      if (!parseIntStrict(v, sv) || sv < 0 || sv >= (int)BOOT_STYLE_COUNT) { txErr("bad style"); return; }
      next = sv;
    }
    given = true;
  }
  if (!given) { txErr("missing style"); return; }
  bootStyle = (uint8_t)next;
  prefs.putUChar("bootStyle", bootStyle);
  txOk();
}

// WIFI? → 当前 WiFi / 在线天气 / NTP / 系统开关状态（永不回传密码）
void cmdWifiQuery() {
  const bool conn = (wifiState == WS_CONNECTED);
  char tbuf[24] = "";
  formatLocalTime("%Y-%m-%d %H:%M:%S", tbuf, sizeof(tbuf));

  String j;
  j.reserve(560);
  j = "{\"enabled\":";     j += wifiOn ? "true" : "false";
  j += ",\"configured\":"; j += (wifiSsid.length() > 0) ? "true" : "false";
  j += ",\"state\":\"";    j += wifiStateKey(); j += "\"";
  j += ",\"ssid\":\"";     j += jsonEscape(wifiSsid.c_str()); j += "\"";
  j += ",\"ip\":\"";
  if (conn) j += WiFi.localIP().toString();
  j += "\"";
  j += ",\"rssi\":";       j += String(conn ? (int)WiFi.RSSI() : 0);
  j += ",\"city\":\"";     j += jsonEscape(wxCity.c_str()); j += "\"";
  j += ",\"lat\":\"";      j += jsonEscape(wxLat.c_str()); j += "\"";
  j += ",\"lon\":\"";      j += jsonEscape(wxLon.c_str()); j += "\"";
  j += ",\"wx\":";         j += wxOn ? "true" : "false";
  j += ",\"wxInterval\":"; j += String(wxInterval);
  j += ",\"tz\":\"";       j += jsonEscape(tzRule.c_str()); j += "\"";
  j += ",\"timeSynced\":"; j += (time(nullptr) >= 1700000000) ? "true" : "false";
  // v5.11.2：本地时钟状态（timeSynced = 当前时间有效（本地或已校准）；timeCalibrated = 已由 NTP / 手动校准；timeSource = ntp/local/manual/none）
  j += ",\"timeCalibrated\":"; j += (timeSource >= 2 || timeNtpSynced) ? "true" : "false";
  j += ",\"timeSource\":\""; j += timeSourceName(); j += "\"";
  j += ",\"timeSavedEpoch\":"; j += String((unsigned long)((timeSavedEpoch >= TIME_VALID_MIN) ? (uint32_t)timeSavedEpoch : 0));
  j += ",\"time\":\"";     j += tbuf; j += "\"";
  j += ",\"weather\":";    j += weatherInfo.valid ? "true" : "false";
  j += ",\"source\":\"";   j += jsonEscape(weatherInfo.source); j += "\"";
  j += ",\"weatherAge\":";
  j += weatherInfo.valid ? String((unsigned long)((millis() - weatherInfo.lastUpdate) / 1000UL)) : String(0);
  j += ",\"err\":\"";      j += jsonEscape(wxLastError); j += "\"";
  j += ",\"led\":";        j += ledEnabled ? "true" : "false";
  j += ",\"bootAnim\":true";
  j += ",\"bootStyle\":";  j += String((int)bootStyle);
  j += ",\"bootStyleName\":\""; j += bootStyleNameCn(bootStyle); j += "\"";
  j += ",\"wxFetching\":"; j += wxBusy ? "true" : "false";
  j += ",\"connects\":";   j += String((unsigned long)wifiConnects);
  j += ",\"failures\":";   j += String((unsigned long)wifiFailures);
  j += ",\"disconnects\":"; j += String((unsigned long)wifiDisconnects);
  j += ",\"wxFetches\":";  j += String((unsigned long)wxFetchCount);
  j += ",\"wxFails\":";    j += String((unsigned long)wxFailCount);
  j += "}";
  txJson(j);
}

// WIFI on=<0|1>;ssid=..[;pass=..];city=..;lat=..;lon=..;wx=<0|1>;wxinterval=<5-120>;tz=..;refresh=1
// 语义：
//   - 传 pass 键（即使为空）才修改密码，空密码 = 开放网络；不传 pass 保留原密码
//   - 修改 SSID / 密码 / 开关后立即重连；修改城市 / 经纬度 / 天气开关后立即重新获取天气
//   - refresh=1 触发一次立即刷新（等同 WIFI refresh）
void cmdWifi(const String& args) {
  KvPair kv[16];
  const int n = parsePairs(args, kv, 16);
  if (!n) { txErr("empty"); return; }

  bool newWifiOn = wifiOn;
  bool newWxOn = wxOn;
  bool newRefresh = false;
  String newSsid = wifiSsid;
  String newPass = wifiPass;
  String newCity = wxCity;
  String newLat = wxLat;
  String newLon = wxLon;
  String newTz = tzRule;
  int newInterval = wxInterval;
  bool anyConfig = false;
  bool passGiven = false;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    const String& val = kv[i].value;
    if (k == "on" || k == "enabled" || k == "wifi") {
      bool bv = false;
      if (!parseOnOff(val, bv)) { txErr("bad on"); return; }
      newWifiOn = bv;
      anyConfig = true;
    } else if (k == "ssid") {
      if (val.length() > 32) { txErr("ssid too long"); return; }
      newSsid = val;
      anyConfig = true;
    } else if (k == "ssid_hex") {
      String dec;
      if (!decodeHexString(val, dec, 32)) { txErr("bad ssid_hex"); return; }
      newSsid = dec;
      anyConfig = true;
    } else if (k == "pass" || k == "password") {
      if (val.length() > 64) { txErr("pass too long"); return; }
      newPass = val;
      passGiven = true;
      anyConfig = true;
    } else if (k == "pass_hex") {
      String dec;
      if (!decodeHexString(val, dec, 64)) { txErr("bad pass_hex"); return; }
      newPass = dec;
      passGiven = true;
      anyConfig = true;
    } else if (k == "city") {
      if (val.length() > 32) { txErr("city too long"); return; }
      newCity = val;
      anyConfig = true;
    } else if (k == "city_hex") {
      String dec;
      if (!decodeHexString(val, dec, 32)) { txErr("bad city_hex"); return; }
      newCity = dec;
      anyConfig = true;
    } else if (k == "lat" || k == "lon") {
      float fv = 0;
      if (val.length()) {
        if (!parseFloatStrict(val, fv)) { txErr(k == "lat" ? "bad lat" : "bad lon"); return; }
        if (k == "lat") {
          if (fv < -90.0f || fv > 90.0f) { txErr("bad lat"); return; }
        } else {
          if (fv < -180.0f || fv > 180.0f) { txErr("bad lon"); return; }
        }
      }
      if (k == "lat") newLat = val; else newLon = val;
      anyConfig = true;
    } else if (k == "wx" || k == "weather") {
      bool bv = false;
      if (!parseOnOff(val, bv)) { txErr("bad wx"); return; }
      newWxOn = bv;
      anyConfig = true;
    } else if (k == "wxinterval" || k == "interval") {
      int iv = 0;
      if (!parseIntStrict(val, iv) || iv < 5 || iv > 120) { txErr("bad interval"); return; }
      newInterval = iv;
      anyConfig = true;
    } else if (k == "tz") {
      String tv = val;
      tv.trim();
      if (tv.length() < 1 || tv.length() > 40) { txErr("bad tz"); return; }
      newTz = tv;
      anyConfig = true;
    } else if (k == "tz_hex") {
      String dec;
      if (!decodeHexString(val, dec, 40) || dec.length() < 1) { txErr("bad tz_hex"); return; }
      newTz = dec;
      anyConfig = true;
    } else if (k == "refresh") {
      bool bv = false;
      if (!parseOnOff(val, bv)) { txErr("bad refresh"); return; }
      newRefresh = bv;
    } else {
      txErr("unknown field");
      return;
    }
  }

  const bool onChanged     = (newWifiOn != wifiOn);
  const bool ssidChanged   = (newSsid != wifiSsid);
  const bool passChanged   = passGiven && (newPass != wifiPass);
  const bool wxChanged     = (newWxOn != wxOn);
  const bool locChanged    = (newCity != wxCity) || (newLat != wxLat) || (newLon != wxLon);
  const bool tzChanged     = (newTz != tzRule);
  const bool intervalChanged = (newInterval != wxInterval);

  wifiOn = newWifiOn;
  wxOn = newWxOn;
  wifiSsid = newSsid;
  wifiPass = newPass;
  wxCity = newCity;
  wxLat = newLat;
  wxLon = newLon;
  tzRule = newTz;
  wxInterval = newInterval;

  // 用户在安全启动下手动开启 WiFi / 修改凭据 → 退出安全模式，恢复正常联网
  if (safeModeBoot && newWifiOn && (newSsid.length() > 0 || onChanged || ssidChanged || passChanged)) {
    safeModeBoot = false;
    wifiRetryAt = 0;
    txEvent("[WIFI] safe mode cleared by user");
  }

  if (anyConfig) saveNetSettings();

  if (locChanged) {
    wxNextDueAt = 0;
    wxLastError[0] = '\0';
  }
  // 位置 / 凭据 / 开关变化：丢弃正在进行的旧请求结果，并按新配置调度
  if (locChanged || onChanged || ssidChanged || passChanged || (wxChanged && !wxOn)) {
    wxConfigGeneration++;
    wxLastError[0] = '\0';
  }
  if ((intervalChanged || (wxChanged && wxOn)) && wxOn) wxNextDueAt = 0;
  if (tzChanged) timeApplyTz();   // v5.11.2：修改时区立即生效（断网也按新时区显示本地时间）
  if (tzChanged && wifiState == WS_CONNECTED) startNtpSync();

  if (!wifiOn || wifiSsid.length() == 0) {
    wifiReconnectReq = false;
    wifiTick(millis());          // 立即断开射频并进入 OFF
  } else if (onChanged || ssidChanged || passChanged) {
    wifiReconnectReq = true;
    wifiTick(millis());          // 立即按新配置重连
  }

  if (newRefresh) weatherRequestRefresh();
  disp.dirty = true;
  menuNeedsRedraw = true;
  txOk();
}

// WIFI scan → 阻塞扫描附近网络（按信号强度排序、去重、最多 24 个，不返回隐藏网络）
void cmdWifiScan() {
  const wifi_mode_t prevMode = WiFi.getMode();
  if (prevMode == WIFI_OFF) WiFi.mode(WIFI_STA);
  const int n = WiFi.scanNetworks(false, true);

  static String scanSsid[32];
  static int32_t scanRssi[32];
  static uint8_t scanEnc[32];
  int m = 0;
  if (n > 0) {
    const int lim = (n < 128) ? n : 128;
    for (int i = 0; i < lim; i++) {
      String s = WiFi.SSID(i);
      if (s.length() == 0) continue;          // 隐藏网络跳过
      const int32_t r = (int32_t)WiFi.RSSI(i);
      const uint8_t e = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? 0 : 1;
      int found = -1;
      for (int k = 0; k < m; k++) {
        if (scanSsid[k] == s) { found = k; break; }
      }
      if (found >= 0) {
        if (r > scanRssi[found]) { scanRssi[found] = r; scanEnc[found] = e; }
      } else if (m < 32) {
        scanSsid[m] = s;
        scanRssi[m] = r;
        scanEnc[m] = e;
        m++;
      }
    }
  }
  WiFi.scanDelete();
  if (prevMode == WIFI_OFF && !wifiOn) WiFi.mode(WIFI_OFF);

  for (int i = 0; i < m; i++) {
    for (int k = i + 1; k < m; k++) {
      if (scanRssi[k] > scanRssi[i]) {
        String ts = scanSsid[i]; scanSsid[i] = scanSsid[k]; scanSsid[k] = ts;
        int32_t tr = scanRssi[i]; scanRssi[i] = scanRssi[k]; scanRssi[k] = tr;
        uint8_t te = scanEnc[i]; scanEnc[i] = scanEnc[k]; scanEnc[k] = te;
      }
    }
  }

  String j;
  j.reserve(64 + m * 48);
  j = "{\"networks\":[";
  int shown = 0;
  for (int i = 0; i < m && shown < 24; i++) {
    if (shown) j += ',';
    j += "{\"ssid\":\""; j += jsonEscape(scanSsid[i].c_str());
    j += "\",\"rssi\":"; j += String((int)scanRssi[i]);
    j += ",\"enc\":";    j += String((int)scanEnc[i]);
    j += "}";
    shown++;
  }
  j += "]}";
  txJson(j);
}

// WIFI connect → 强制重新连接已保存的网络（已关闭 WiFi 时同时打开总开关）
void cmdWifiConnect() {
  if (wifiSsid.length() == 0) { txErr("no ssid"); return; }
  wifiOn = true;
  prefs.putBool("wifiOn", true);
  if (safeModeBoot) {
    safeModeBoot = false;
    txEvent("[WIFI] safe mode cleared by user");
  }
  wifiRetryAt = millis();
  wifiReconnectReq = true;
  wxNextDueAt = 0;
  wifiTick(millis());
  disp.dirty = true;
  menuNeedsRedraw = true;
  txOk();
}

// WIFI reset → 清除已保存的 SSID / 密码并断开射频（其它设置保持不变）
void cmdWifiReset() {
  wifiSsid = "";
  wifiPass = "";
  prefs.putString("wifiSsid", "");
  prefs.putString("wifiPass", "");
  if (wifiState != WS_OFF || WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
  }
  wifiReconnectReq = false;
  wifiSetState(WS_OFF, millis());
  wxConfigGeneration++;
  wxLastError[0] = '\0';
  disp.dirty = true;
  menuNeedsRedraw = true;
  txOk();
}

// WIFI refresh → 立即刷新一次在线天气（需 WiFi 已连接且在线天气开启）
void cmdWifiRefresh() {
  weatherRequestRefresh();
  txOk();
}

void cmdAnimStream(const String& args) {
  if (!disp.present) { txErr("no display"); return; }
  if (!animFrameBuf) { txErr("no anim buffer"); return; }

  bool save = false;
  bool ack = false;
  int fps = 10;
  if (args.length()) {
    KvPair kv[6];
    int n = parsePairs(args, kv, 6);
    for (int i = 0; i < n; i++) {
      if (kv[i].key == "save") save = (kv[i].value == "1" || kv[i].value == "true" || kv[i].value == "on");
      else if (kv[i].key == "ack") ack = (kv[i].value == "1" || kv[i].value == "true" || kv[i].value == "on");
      else if (kv[i].key == "fps") { int v = kv[i].value.toInt(); if (v >= 1 && v <= 30) fps = v; }
    }
  }
  animStreamAck = false;
  animStoreAbortSave();
  if (save) {
    if (!fsReady) { txErr("no fs"); return; }
    LittleFS.mkdir("/anim");
    animSaveFrames = 0;
    animSaveFps = (uint16_t)fps;
    // v5.9.2：优先把帧缓存到 PSRAM（最多 60 帧 ≈ 2.4MB），END 时一次写入 LittleFS；
    // 没有 PSRAM / 空间不足时回退旧流程（边收边写 Flash）
    const size_t saveTotal = (size_t)ANIM_STORE_MAX_FRAMES * ANIM_FRAME_BYTES;
    if (psramFound() && ESP.getFreePsram() > saveTotal + 262144UL) {
      animSaveBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(saveTotal, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    animSaveBufFrames = 0;
    if (!animSaveBuf) {
      animSaveFile = LittleFS.open(FS_ANIM_TMP, "w");
      if (!animSaveFile) { txErr("fs open failed"); return; }
      AnimStoreHeader hdr{};
      hdr.magic = ANIM_STORE_MAGIC;
      hdr.fps = (uint16_t)fps;
      hdr.frames = 0;
      hdr.frameBytes = ANIM_FRAME_BYTES;
      hdr.reserved = 0;
      if (animSaveFile.write((const uint8_t*)&hdr, sizeof(hdr)) != sizeof(hdr)) {
        animSaveFile.close();
        LittleFS.remove(FS_ANIM_TMP);
        txErr("fs write failed");
        return;
      }
    }
    animSaveMode = true;
  }

  // 自动切到动画页并记住，电脑推流时用户直接看到动图
  disp.page = DPAGE_ANIM;
  disp.lastSwitch = millis();
  disp.dirty = true;
  displaySaveSettings();

  animStreamActive = true;
  animStreamAck = ack;            // v5.10.11：ack=1 时每 4096B 负载回一行 ANIMACK，主机收到后再发下一块
  animParseState = ANIM_WAIT_SYNC0;
  animPayloadRead = 0;
  animLastByteAt = millis();
  animFramesReceived = 0;
  animFramesDropped = 0;
  txOk();
}

void cmdAnimClear() {
  animHasFrame = false;
  animFrameDirty = false;
  animStreamAck = false;
  animStoreAbortSave();
  animStoreDelete();
  // v5.10.11：删除离线文件后回到内置动画（animPreset 保留）
  animUseStored = false;
  prefs.putUChar("animSrc", 0);
  secondDirty = true;
  disp.dirty = true;
  disp.lastDraw = 0;
  txOk();
}

void cmdAnimStoreQuery() {
  AnimStoreHeader hdr{};
  bool exists = animStoreReadHeader(hdr);
  String j = "{\"exists\":";
  j += exists ? "true" : "false";
  j += ",\"frames\":";
  j += String(exists ? (int)hdr.frames : 0);
  j += ",\"fps\":";
  j += String(exists ? (int)hdr.fps : 0);
  j += ",\"active\":";
  j += animStoredActive ? "true" : "false";
  // v5.10.11：selected=离线动图当前是否被选中播放；source=当前生效的动画来源（offline / builtin）
  j += ",\"selected\":";
  j += animOfflineSelected() ? "true" : "false";
  j += ",\"source\":\"";
  j += animOfflineSelected() ? "offline" : "builtin";
  j += "\"";
  j += ",\"frameBytes\":";
  j += String((unsigned long)ANIM_FRAME_BYTES);
  j += "}";
  txJson(j);
}

void cmdFsQuery() {
  String j;
  j.reserve(220);
  j = "{\"ready\":";
  j += fsReady ? "true" : "false";
  j += ",\"total\":"; j += String((unsigned long)(fsReady ? LittleFS.totalBytes() : 0));
  j += ",\"used\":"; j += String((unsigned long)(fsReady ? LittleFS.usedBytes() : 0));
  AnimStoreHeader hdr{};
  bool exists = animStoreReadHeader(hdr);
  j += ",\"animExists\":"; j += exists ? "true" : "false";
  j += ",\"animFrames\":"; j += String(exists ? (int)hdr.frames : 0);
  j += ",\"animFps\":"; j += String(exists ? (int)hdr.fps : 0);
  j += ",\"animActive\":"; j += animStoredActive ? "true" : "false";
  j += ",\"animSelected\":"; j += animOfflineSelected() ? "true" : "false";
  j += ",\"animSource\":\""; j += animOfflineSelected() ? "offline" : "builtin"; j += "\"";
  j += "}";
  txJson(j);
}

// ---------- OTA 命令 ----------
void cmdOtaQuery() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  String j;
  j.reserve(260);
  j = "{\"state\":\""; j += otaStateKey(); j += "\",\"progress\":"; j += String(otaProgress);
  j += ",\"tag\":\""; j += jsonEscape(otaTargetTag);
  j += "\",\"message\":\""; j += jsonEscape(otaMsg);
  j += "\",\"pending\":\""; j += jsonEscape(prefs.getString("otaPending", "").c_str());
  j += "\",\"partition\":\""; j += (running ? running->label : "unknown");
  j += "\",\"current\":\"" FW_VERSION "\"}";
  txJson(j);
}
void cmdOtaCheck() {
  if (wifiState != WS_CONNECTED || !wifiOn) { txErr("wifi not connected"); return; }
  String tag, err;
  if (!otaFetchLatestTag(tag, err)) { txErr(err.c_str()); return; }
  String cur = String("v") + FW_VERSION;
  String j = "{\"current\":\"" FW_VERSION "\",\"latest\":\"";
  j += jsonEscape(tag.c_str());
  j += "\",\"update\":";
  j += (tag != cur ? "true" : "false");
  j += "}";
  txJson(j);
}
void cmdOtaUpdate(const String& args) {
  if (otaTaskHandle || otaState == OTA_DOWNLOADING) { txErr("ota busy"); return; }
  if (wifiState != WS_CONNECTED || !wifiOn) { txErr("wifi not connected"); return; }
  String tag = "";
  if (args.length()) {
    KvPair kv[4];
    int n = parsePairs(args, kv, 4);
    for (int i = 0; i < n; i++) {
      if (kv[i].key == "tag") tag = kv[i].value;
    }
  }
  if (!tag.length()) {
    String err;
    if (!otaFetchLatestTag(tag, err)) { txErr(err.c_str()); return; }
  }
  if (tag.length() < 2 || tag.length() >= sizeof(otaTargetTag) ||
      tag.indexOf("..") >= 0 || tag.indexOf('/') >= 0 || tag.indexOf('\\') >= 0) {
    txErr("bad tag");
    return;
  }
  strlcpy(otaTargetTag, tag.c_str(), sizeof(otaTargetTag));
  otaMsg[0] = '\0';
  otaProgress = 0;
  otaErrorAt = 0;
  otaState = OTA_DOWNLOADING;
  assistantLastOtaDraw = 0;
  BaseType_t ok = xTaskCreatePinnedToCore(otaTaskMain, "otaTask", 12288, nullptr, 1, &otaTaskHandle, 0);
  if (ok != pdPASS) {
    otaTaskHandle = nullptr;
    otaState = OTA_ERROR;
    otaErrorAt = millis();
    snprintf(otaMsg, sizeof(otaMsg), "task create failed");
    txErr("task failed");
    return;
  }
  txOk();
}

// ---------- v5.13.0 本地上传 OTA（串口分块写入，不需要 WiFi） ----------
// 协议：OTA upload begin size=<字节数>  →  OK
//       OTA upload data <偏移> <hex>   →  OK（每块 ≤ 128 字节，偏移必须连续）
//       OTA upload end                 →  OK（校验并切换分区，约 2 秒后自动重启）
//       OTA upload abort               →  OK（取消并丢弃已写入的数据）
static int otaHexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
void cmdOtaUpload(const String& args) {
  String a = args;
  a.trim();
  if (otaTaskHandle || (otaState == OTA_DOWNLOADING && !otaUpActive)) { txErr("ota busy"); return; }
  if (a.startsWith("begin")) {
    if (otaUpActive) { Update.abort(); otaUpActive = false; }
    KvPair kv[4];
    int n = parsePairs(a.substring(5), kv, 4);
    const String* pSize = pairValue(kv, n, "size");
    if (!pSize) { txErr("missing size"); return; }
    long size = pSize->toInt();
    if (size < 4096 || size > 0x290000L) { txErr("bad size"); return; }
    if (!Update.begin((size_t)size, U_FLASH)) {
      char m[64]; snprintf(m, sizeof(m), "begin: %s", Update.errorString()); txErr(m); return;
    }
    otaUpActive = true;
    otaUpTotal = (size_t)size;
    otaUpWritten = 0;
    otaUpLastAt = millis();
    otaMsg[0] = '\0';
    strlcpy(otaTargetTag, "local", sizeof(otaTargetTag));
    otaProgress = 0;
    otaState = OTA_DOWNLOADING;
    assistantLastOtaDraw = 0;
    txOk();
    return;
  }
  if (a == "abort") {
    if (otaUpActive) { Update.abort(); otaUpActive = false; }
    if (otaState == OTA_DOWNLOADING) { otaState = OTA_IDLE; otaProgress = 0; }
    txOk();
    return;
  }
  if (a == "end") {
    if (!otaUpActive) { txErr("no upload"); return; }
    otaUpActive = false;
    if (otaUpWritten != otaUpTotal) {
      Update.abort();
      otaState = OTA_ERROR; otaErrorAt = millis();
      snprintf(otaMsg, sizeof(otaMsg), "incomplete %lu/%lu", (unsigned long)otaUpWritten, (unsigned long)otaUpTotal);
      txErr(otaMsg);
      return;
    }
    if (!Update.end(true)) {
      char m[64]; snprintf(m, sizeof(m), "end: %s", Update.errorString());
      otaState = OTA_ERROR; otaErrorAt = millis(); snprintf(otaMsg, sizeof(otaMsg), "%s", m);
      txErr(m);
      return;
    }
    otaProgress = 100;
    otaState = OTA_DONE;
    otaDoneAt = millis();
    snprintf(otaMsg, sizeof(otaMsg), "updated local");
    prefs.putString("otaPending", "local");
    txOk();
    return;
  }
  if (a.startsWith("data ")) {
    if (!otaUpActive) { txErr("no upload"); return; }
    String rest = a.substring(5);
    int sp = rest.indexOf(' ');
    if (sp <= 0) { txErr("bad chunk"); return; }
    unsigned long off = strtoul(rest.substring(0, sp).c_str(), nullptr, 10);
    String hex = rest.substring(sp + 1);
    hex.trim();
    if (off != (unsigned long)otaUpWritten) { txErr("offset mismatch"); return; }
    if (!hex.length() || (hex.length() & 1) || hex.length() > OTA_UP_CHUNK_MAX * 2) { txErr("bad chunk"); return; }
    uint8_t buf[OTA_UP_CHUNK_MAX];
    size_t blen = hex.length() / 2;
    for (size_t i = 0; i < blen; i++) {
      int hi = otaHexVal(hex[i * 2]), lo = otaHexVal(hex[i * 2 + 1]);
      if (hi < 0 || lo < 0) { txErr("bad hex"); return; }
      buf[i] = (uint8_t)((hi << 4) | lo);
    }
    if (otaUpWritten + blen > otaUpTotal) { txErr("too much data"); return; }
    size_t w = Update.write(buf, blen);
    if (w != blen) {
      char m[64]; snprintf(m, sizeof(m), "write: %s", Update.errorString());
      Update.abort(); otaUpActive = false;
      otaState = OTA_ERROR; otaErrorAt = millis(); snprintf(otaMsg, sizeof(otaMsg), "%s", m);
      txErr(m);
      return;
    }
    otaUpWritten += blen;
    otaUpLastAt = millis();
    otaProgress = (int)(otaUpWritten * 100 / otaUpTotal);
    txOk();
    return;
  }
  txErr("usage: OTA upload begin|data|end|abort");
}

// ---------- 情景配置 Profiles / Scenes 命令 ----------
void cmdProfileQuery() {
  String j = "{\"ready\":";
  j += fsReady ? "true" : "false";
  j += ",\"profiles\":[";
  if (fsReady) {
    File dir = LittleFS.open(FS_PROFILE_DIR);
    if (dir && dir.isDirectory()) {
      File f = dir.openNextFile();
      bool first = true;
      while (f) {
        String name = String(f.name());
        int sl = name.lastIndexOf('/');
        if (sl >= 0) name = name.substring(sl + 1);
        if (!f.isDirectory() && name.endsWith(".bin")) {
          name = name.substring(0, name.length() - 4);
          if (validProfileName(name)) {
            if (!first) j += ",";
            j += "\"";
            j += jsonEscape(name.c_str());
            j += "\"";
            first = false;
          }
        }
        f.close();
        f = dir.openNextFile();
      }
      dir.close();
    }
  }
  j += "],\"active\":\"";
  j += jsonEscape(activeProfile);
  j += "\",\"current\":\"";
  j += jsonEscape(sceneCurrent);
  j += "\"}";
  txJson(j);
}
void cmdProfile(const String& args) {
  if (!args.length() || args == "list") { cmdProfileQuery(); return; }
  KvPair kv[4];
  int n = parsePairs(args, kv, 4);
  String action = "", name = "";
  for (int i = 0; i < n; i++) {
    if (kv[i].key == "save" || kv[i].key == "load" || kv[i].key == "del") { action = kv[i].key; name = kv[i].value; }
    else if (kv[i].key == "action") action = kv[i].value;
    else if (kv[i].key == "name") name = kv[i].value;
  }
  if (!validProfileName(name)) { txErr("bad name"); return; }
  if (action == "save") {
    if (!profileSave(name)) txErr("fs error"); else txOk();
  } else if (action == "load") {
    if (!profileLoad(name)) txErr("load failed"); else txOk();
  } else if (action == "del") {
    if (!profileDelete(name)) txErr("not found"); else txOk();
  } else {
    txErr("bad profile action");
  }
}
void cmdScene(const String& args) {
  if (!args.length() || args == "list") {
    String j = "{\"enabled\":";
    j += sceneEnabled ? "true" : "false";
    j += ",\"rules\":[";
    for (uint8_t i = 0; i < sceneRuleCount; i++) {
      if (i) j += ",";
      j += "{\"match\":\"";
      j += jsonEscape(sceneRules[i].match);
      j += "\",\"profile\":\"";
      j += jsonEscape(sceneRules[i].profile);
      j += "\"}";
    }
    j += "],\"current\":\"";
    j += jsonEscape(sceneCurrent);
    j += "\",\"active\":\"";
    j += jsonEscape(activeProfile);
    j += "\"}";
    txJson(j);
    return;
  }
  if (args.indexOf('=') < 0) {
    // 运行时：pc-agent 上报前台程序名 → 匹配规则并加载对应 scheme
    if (!sceneBaseNameLower(args).length()) { txErr("bad exe"); return; }
    sceneApplyForExe(args);
    txOk();
    return;
  }
  KvPair kv[6];
  int n = parsePairs(args, kv, 6);
  for (int i = 0; i < n; i++) {
    if (kv[i].key == "on") {
      bool bv = false;
      if (!parseOnOff(kv[i].value, bv)) { txErr("bad on"); return; }
      sceneEnabled = bv;
      prefs.putBool("sceneOn", sceneEnabled);
      txOk();
      return;
    } else if (kv[i].key == "clear") {
      sceneRuleCount = 0;
      if (!sceneSaveRules()) { txErr("fs error"); return; }
      txOk();
      return;
    } else if (kv[i].key == "del") {
      String m = kv[i].value; m.trim(); m.toLowerCase();
      int found = -1;
      for (uint8_t r = 0; r < sceneRuleCount; r++) {
        if (m == sceneRules[r].match) { found = r; break; }
      }
      if (found < 0) { txErr("not found"); return; }
      for (uint8_t r = found; r + 1 < sceneRuleCount; r++) sceneRules[r] = sceneRules[r + 1];
      sceneRuleCount--;
      if (!sceneSaveRules()) { txErr("fs error"); return; }
      txOk();
      return;
    } else if (kv[i].key == "add") {
      String m = kv[i].value; m.trim(); m.toLowerCase();
      String p = "";
      for (int k = 0; k < n; k++) if (kv[k].key == "profile") p = kv[k].value;
      if (!m.length() || m.length() > 31 || m.indexOf(' ') >= 0) { txErr("bad match"); return; }
      if (!validProfileName(p)) { txErr("bad profile"); return; }
      int existing = -1;
      for (uint8_t r = 0; r < sceneRuleCount; r++) {
        if (m == sceneRules[r].match) { existing = r; break; }
      }
      if (existing >= 0) {
        strlcpy(sceneRules[existing].profile, p.c_str(), sizeof(sceneRules[existing].profile));
      } else {
        if (sceneRuleCount >= SCENE_MAX) { txErr("rules full"); return; }
        strlcpy(sceneRules[sceneRuleCount].match, m.c_str(), sizeof(sceneRules[sceneRuleCount].match));
        strlcpy(sceneRules[sceneRuleCount].profile, p.c_str(), sizeof(sceneRules[sceneRuleCount].profile));
        sceneRuleCount++;
      }
      if (!sceneSaveRules()) { txErr("fs error"); return; }
      txOk();
      return;
    }
  }
  txErr("bad scene");
}

// 二进制推帧解析：v5.4 单次预算提高到 32KB + 768B 块，整帧（40960B）1~2 轮主循环搬完，避免 GIF 开始卡顿
void handleAnimStream(uint32_t now) {
  if (!animStreamActive) return;

  if ((uint32_t)(now - animLastByteAt) > ANIM_STREAM_TIMEOUT_MS) {
    animStreamActive = false;
    animStreamAck = false;
    animParseState = ANIM_WAIT_SYNC0;
    animPayloadRead = 0;
    if (animSaveMode) animStoreAbortSave();
    txErr("anim timeout");
    return;
  }

  static uint8_t chunk[4096];      // v5.9.2：4096B 批量搬运（减少循环 / 拷贝次数）
  int budget = 32768;
  while (budget > 0) {
    // 像素负载：按串口当前可用字节批量搬运
    if (animParseState == ANIM_PAYLOAD) {
      int avail = Serial.available();
      if (avail <= 0) break;
      int want = (int)(ANIM_FRAME_BYTES - animPayloadRead);
      if (want > avail) want = avail;
      if (want > (int)sizeof(chunk)) want = (int)sizeof(chunk);
      if (want > budget) want = budget;
      // v5.10.0：数据写入独立接收缓冲 animRxBuf；收满整帧后再切换给显示端
      uint8_t* rxBuf = (animRxBuf && animRxBuf != animFrameBuf) ? animRxBuf : animFrameBuf;
      int got = (int)Serial.read(chunk, (size_t)want);
      if (got <= 0) break;
      memcpy(rxBuf + animPayloadRead, chunk, (size_t)got);
      animPayloadRead += (uint32_t)got;
      budget -= got;
      animLastByteAt = now;
      if (animPayloadRead >= ANIM_FRAME_BYTES) {
        animParseState = ANIM_WAIT_SYNC0;
        if (animFrameDirty) animFramesDropped++;
        if (animSaveMode && animSaveFrames < ANIM_STORE_MAX_FRAMES) {
          if (animSaveBuf) {
            // v5.9.2：先拷贝进 PSRAM 缓存（约 1ms），不阻塞接收；END 时统一写 Flash
            memcpy(animSaveBuf + (size_t)animSaveFrames * ANIM_FRAME_BYTES, rxBuf, ANIM_FRAME_BYTES);
            animSaveFrames++;
            animSaveBufFrames = animSaveFrames;
          } else if (animSaveFile && animSaveFile.write(rxBuf, ANIM_FRAME_BYTES) == ANIM_FRAME_BYTES) {
            animSaveFrames++;
          } else {
            animStoreAbortSave();
          }
        }
        // 整帧收齐后原子切换显示缓冲；旧显示缓冲变为下一次接收目标
        if (rxBuf != animFrameBuf) {
          animRxBuf = animFrameBuf;
          animFrameBuf = rxBuf;
        }
        animHasFrame = true;
        animFrameDirty = true;
        animFramesReceived++;
      }
      // v5.10.11：ack=1 流控——每收满 4096 字节负载（含整帧末尾 40960）回一行 ANIMACK；
      // 放在整帧处理之后，主机收到 ACK 时本帧已完成缓存拷贝 / 显示缓冲切换，再发下一块不会挤爆 USB 接收队列
      if (animStreamAck && (animPayloadRead % ANIM_STREAM_ACK_CHUNK) == 0) txLine("ANIMACK");
      continue;
    }

    // 包头 / 操作码
    if (Serial.available() <= 0) break;
    int c = Serial.read();
    if (c < 0) break;
    budget--;
    animLastByteAt = now;
    const uint8_t b = (uint8_t)c;

    if (animParseState == ANIM_WAIT_SYNC0) {
      if (b == ANIM_SYNC0) animParseState = ANIM_WAIT_SYNC1;
    } else if (animParseState == ANIM_WAIT_SYNC1) {
      if (b == ANIM_SYNC1) animParseState = ANIM_WAIT_OP;
      else if (b != ANIM_SYNC0) animParseState = ANIM_WAIT_SYNC0;
    } else {  // ANIM_WAIT_OP
      if (b == ANIM_OP_FRAME) {
        animPayloadRead = 0;
        animParseState = ANIM_PAYLOAD;
      } else if (b == ANIM_OP_END) {
        animStreamActive = false;
        animStreamAck = false;
        animParseState = ANIM_WAIT_SYNC0;
        animPayloadRead = 0;
        if (animSaveMode) {
          animSaveMode = false;
          bool committed = false;
          if (animSaveBuf) {
            // v5.9.2：END 时把 PSRAM 缓存的整段帧一次写入 /anim/tmp.anim，再改名为正式文件
            const uint16_t nFrames = animSaveFrames;
            bool okAll = false;
            if (nFrames > 0 && fsReady) {
              File f = LittleFS.open(FS_ANIM_TMP, "w");
              if (f) {
                AnimStoreHeader hdr{};
                hdr.magic = ANIM_STORE_MAGIC;
                hdr.fps = animSaveFps;
                hdr.frames = nFrames;
                hdr.frameBytes = ANIM_FRAME_BYTES;
                hdr.reserved = 0;
                okAll = (f.write((const uint8_t*)&hdr, sizeof(hdr)) == sizeof(hdr));
                for (uint16_t i = 0; okAll && i < nFrames; i++) {
                  watchdogFeed();
                  okAll = (f.write(animSaveBuf + (size_t)i * ANIM_FRAME_BYTES, ANIM_FRAME_BYTES) == ANIM_FRAME_BYTES);
                }
                f.close();
              }
            }
            if (okAll && fsReady) {
              LittleFS.remove(FS_ANIM_PATH);
              if (LittleFS.rename(FS_ANIM_TMP, FS_ANIM_PATH)) {
                animStoredFrames = nFrames;
                animStoredFps = animSaveFps;
                animStoredMetaValid = true;
                animStoredActive = true;
                // v5.10.11：新保存的离线动画自动成为当前动画来源（内置动画仍可随时切回）
                animUseStored = true;
                prefs.putUChar("animSrc", 1);
                animStorePlayIdx = 0;
                animStoreNextAt = 0;
                secondAnimIdx = 0;
                secondAnimNextAt = 0;
                secondDirty = true;
                animStoreCacheFree();    // 下次播放时重新缓存新保存的动画
                animHasFrame = false;
                animFrameDirty = false;
                disp.dirty = true;
                committed = true;
                txEventf("[ANIM] stored %u frames @ %u fps", (unsigned)animStoredFrames, (unsigned)animStoredFps);
              }
            }
            heap_caps_free(animSaveBuf);
            animSaveBuf = nullptr;
            animSaveBufFrames = 0;
          } else if (animSaveFile) {
            if (animSaveFrames > 0) {
              AnimStoreHeader hdr{};
              hdr.magic = ANIM_STORE_MAGIC;
              hdr.fps = animSaveFps;
              hdr.frames = animSaveFrames;
              hdr.frameBytes = ANIM_FRAME_BYTES;
              hdr.reserved = 0;
              animSaveFile.seek(0, SeekSet);
              bool okHdr = (animSaveFile.write((const uint8_t*)&hdr, sizeof(hdr)) == sizeof(hdr));
              animSaveFile.close();
              if (okHdr && fsReady) {
                LittleFS.remove(FS_ANIM_PATH);
                if (LittleFS.rename(FS_ANIM_TMP, FS_ANIM_PATH)) {
                  animStoredFrames = animSaveFrames;
                  animStoredFps = animSaveFps;
                  animStoredMetaValid = true;
                  animStoredActive = true;
                  // v5.10.11：新保存的离线动画自动成为当前动画来源（内置动画仍可随时切回）
                  animUseStored = true;
                  prefs.putUChar("animSrc", 1);
                  animStorePlayIdx = 0;
                  animStoreNextAt = 0;
                  secondAnimIdx = 0;
                  secondAnimNextAt = 0;
                  secondDirty = true;
                  animStoreCacheFree();    // 下次播放时重新缓存新保存的动画
                  animHasFrame = false;
                  animFrameDirty = false;
                  disp.dirty = true;
                  committed = true;
                  txEventf("[ANIM] stored %u frames @ %u fps", (unsigned)animStoredFrames, (unsigned)animStoredFps);
                }
              }
            } else {
              animSaveFile.close();
            }
          }
          if (!committed && fsReady) LittleFS.remove(FS_ANIM_TMP);
          animSaveFrames = 0;
        }
        txOk();
        return;   // 结束包之后的字节留给文本协议
      } else {
        animParseState = ANIM_WAIT_SYNC0;   // 未知操作码：重新找同步头
      }
    }
  }
}

// ================= v5.0 开机动画（约 5 秒：LED 节奏 + 蜂鸣器旋律 + 中文进度条） =================
const uint32_t BOOT_ANIM_TOTAL_MS = 5000;
const uint32_t BOOT_ANIM_STEP_MS  = 20;

// 开机动画期间也遵守“LED 指示灯”开关；关闭时只保留蜂鸣器与屏幕进度
static void bootLedWrite(bool macroOn, bool gamepadOn) {
  if (!ledEnabled) {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, LOW);
    return;
  }
  digitalWrite(LED_MACRO, macroOn ? HIGH : LOW);
  digitalWrite(LED_GAMEPAD, gamepadOn ? HIGH : LOW);
}

// 非阻塞蜂鸣：tone() 自带时长，主循环继续跑 LED 与进度条
static void bootBeep(uint16_t freq, uint16_t durMs) {
  tone(BUZZER_PIN, freq, durMs);
}

// v5.4 全新开机动画：星点粒子 + 旋转霓虹环 + 中心徽标 + 渐变进度条 + 阶段文字（30fps）
static void bootDrawFrame(uint32_t t) {
  if (!disp.present) return;
  const float tf = (float)t * 0.001f;
  // 背景渐变
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(rgb565(10, 16, 40), rgb565(3, 5, 14), (uint8_t)(y * 255 / 124)));
  }
  const int cx = 80, cy = 42;
  // 背景粒子（由中心向外扩散 / 闪烁）
  for (int i = 0; i < 34; i++) {
    const uint32_t h1 = (uint32_t)(i + 1) * 2654435761u;
    const uint32_t h2 = (uint32_t)(i + 7) * 40503u + 3u;
    const float ang = (float)(h1 & 0xFFFFu) * (6.2831853f / 65536.0f);
    float phase = fmodf(tf * (0.12f + (float)(h2 % 28u) * 0.004f) + (float)(h2 % 200u) * 0.01f, 1.0f);
    const float rad = 12.0f + phase * 78.0f;
    const int x = cx + (int)(cosf(ang) * rad * 1.45f);
    const int y = cy + (int)(sinf(ang) * rad);
    if (x < 1 || x >= TFT_WIDTH - 1 || y < 20 || y >= 122) continue;
    uint16_t base = rgb565(120, 220, 255);
    if ((i % 4) == 1) base = rgb565(255, 120, 190);
    else if ((i % 4) == 2) base = rgb565(170, 130, 255);
    const uint16_t col = blend565(rgb565(12, 20, 46), base, (uint8_t)((1.0f - phase) * 230.0f + 20.0f));
    ui->drawPixel(x, y, col);
    if (i % 6 == 0) ui->drawPixel(x + 1, y, blend565(col, rgb565(5, 8, 20), 120));
  }
  // 外圈旋转霓虹弧（青色，三弧）
  const float rot1 = tf * 1.7f;
  for (int arc = 0; arc < 3; arc++) {
    const float a0 = rot1 + (float)arc * 2.094395f;
    for (int k = 0; k < 24; k++) {
      const float a = a0 + (float)k * 0.030f;
      const int x = cx + (int)(cosf(a) * 34.0f);
      const int y = cy + (int)(sinf(a) * 30.0f);
      if (x < 1 || x >= TFT_WIDTH - 1 || y < 1 || y >= TFT_HEIGHT - 1) continue;
      const uint8_t br = (uint8_t)(210 - k * 6);
      ui->drawPixel(x, y, blend565(rgb565(10, 20, 44), C_CYAN, br));
      ui->drawPixel(x + 1, y, blend565(rgb565(10, 20, 44), C_CYAN, (uint8_t)(br / 2)));
    }
  }
  // 内圈反向旋转弧（紫色）
  const float rot2 = -tf * 2.1f;
  for (int arc = 0; arc < 2; arc++) {
    const float a0 = rot2 + (float)arc * 3.1415926f;
    for (int k = 0; k < 20; k++) {
      const float a = a0 + (float)k * 0.034f;
      const int x = cx + (int)(cosf(a) * 27.0f);
      const int y = cy + (int)(sinf(a) * 24.0f);
      if (x < 1 || x >= TFT_WIDTH - 1 || y < 1 || y >= TFT_HEIGHT - 1) continue;
      ui->drawPixel(x, y, blend565(rgb565(10, 20, 44), C_PURPLE, (uint8_t)(190 - k * 7)));
    }
  }
  // 中心呼吸光晕 + 徽标卡片
  const int pulse = (int)(20.0f + sinf(tf * 3.2f) * 2.0f);
  ui->fillCircle(cx, cy, pulse, blend565(C_NAVY, rgb565(6, 10, 24), 120));
  drawCard(cx - 25, cy - 19, 50, 38, C_CARD, blend565(C_CYAN, C_PURPLE, (uint8_t)((sinf(tf * 2.4f) * 0.5f + 0.5f) * 255.0f)), 8);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_CYAN, C_CARD);
  ui->drawString("ESP32", cx, cy - 12);
  ui->setTextSize(3.0f);
  ui->setTextColor(C_TEXT, C_CARD);
  ui->drawString("S3", cx, cy + 4);

  // 标题与渐变下划线
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(2.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(C_TEXT, backdropColorAt(82));
  ui->drawString("MacroPad", cx, 76);
  for (int x = 40; x < 120; x += 2) {
    const int w = (x + 2 <= 120) ? 2 : 1;
    ui->fillRect(x, 93, w, 2, blend565(C_CYAN, C_PURPLE, (uint8_t)((x - 40) * 255 / 79)));
  }

  // 阶段文字 + 百分比 + 渐变进度条
  const char* stages[5] = {"点亮屏幕", "自检外设", "加载配置", "连接网络", "准备就绪"};
  int stage = 0;
  if (t >= 4300) stage = 4;
  else if (t >= 3150) stage = 3;
  else if (t >= 2000) stage = 2;
  else if (t >= 950) stage = 1;
  const int pct = (t >= 4600) ? 100 : (int)((t * 100UL) / 4600UL);
  ui->setTextSize(1.0f);
  drawCn(10, 98, stages[stage], stage == 4 ? C_GREEN : C_TEXT, C_BG);
  char pb[8];
  snprintf(pb, sizeof(pb), "%d%%", pct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(stage == 4 ? C_GREEN : C_YELLOW, C_BG);
  ui->drawString(pb, 152, 101);
  const uint16_t barCol = blend565(C_CYAN, C_GREEN, (uint8_t)(pct * 255 / 100));
  drawBar(10, 112, 140, 8, pct, barCol, C_PANEL2);
  ui->drawRoundRect(10, 112, 140, 8, 4, C_LINE);
  // 进度条流光
  if (pct > 3) {
    const int bx = 10 + (int)((t * 0.14f) / 1.0f) % (pct * 14 / 10 + 1);
    const int sx = (bx > 10 + 140 - 12) ? (10 + 140 - 12) : bx;
    if (sx >= 10 && sx + 10 <= 10 + 140) ui->fillRoundRect(sx, 113, 10, 6, 3, blend565(barCol, C_TEXT, 120));
  }
  // 底部微标
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::bottom_center);
  ui->setTextColor(C_HINT, C_BG);
  ui->drawString("ST7735S 160x128  LOVYANGFX", cx, 127);
  uiPush();
}

// ================= v5.8.2 开机动画样式（固定播放，不再提供关闭） =================
const char* bootStyleNameCn(int style) {
  switch (style) {
    case 0: return "经典霓虹";
    case 1: return "极简脉冲";
    case 2: return "终端启动";
    case 3: return "像素方块";
    default: return "经典霓虹";
  }
}

const char* bootStyleShortCn(int style) {
  switch (style) {
    case 0: return "经典";
    case 1: return "极简";
    case 2: return "终端";
    case 3: return "像素";
    default: return "经典";
  }
}

static uint32_t bootStyleDuration(uint8_t style) {
  switch (style) {
    case 1: return 3200;
    case 2: return 3600;
    case 3: return 3200;
    default: return 5000;
  }
}

// 样式 1：极简脉冲（深蓝底 + 呼吸光环 + 细进度线）
static void bootDrawMinimal(uint32_t t, uint32_t total) {
  if (!disp.present) return;
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(rgb565(12, 20, 44), rgb565(4, 6, 16), (uint8_t)(y * 255 / 120)));
  }
  const uint32_t pct = (t + 40 >= total) ? 100UL : (t * 100UL) / (total - 40);
  const float tf = (float)t * 0.001f;
  const int cx = 80, cy = 34;
  const int ripple = 14 + (int)((tf * 28.0f - floorf(tf * 1.6f)) / 1.0f) % 14;
  ui->drawCircle(cx, cy, 22, rgb565(24, 44, 78));
  ui->drawCircle(cx, cy, 16, rgb565(34, 76, 118));
  ui->drawCircle(cx, cy, ripple, blend565(rgb565(12, 20, 44), C_CYAN, 180));
  const int core = 5 + (int)(sinf(tf * 5.0f) * 2.0f);
  ui->fillCircle(cx, cy, core, blend565(C_CYAN, C_PURPLE, (uint8_t)((sinf(tf * 3.0f) * 0.5f + 0.5f) * 255.0f)));

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(2.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(C_TEXT, backdropColorAt(62));
  ui->drawString("MacroPad", cx, 58);

  const char* stages[4] = {"初始化 USB", "自检外设", "载入配置", "准备就绪"};
  int stage = (int)(pct / 25UL);
  if (stage > 3) stage = 3;
  drawCn(cx, 80, stages[stage], stage == 3 ? C_GREEN : C_TEXT, backdropColorAt(86), lgfx::textdatum_t::top_center);

  // 细进度线 + 光点
  const int lx = 20, lw = 120, ly = 104;
  ui->fillRect(lx, ly, lw, 3, rgb565(24, 36, 66));
  const int fw = (int)(lw * pct / 100UL);
  if (fw > 0) {
    const uint16_t c = blend565(C_CYAN, C_GREEN, (uint8_t)(pct * 255UL / 100UL));
    ui->fillRect(lx, ly, fw, 3, c);
    if (fw > 5) ui->fillCircle(lx + fw, ly + 1, 3, blend565(c, C_TEXT, 140));
  }
  char pb[8];
  snprintf(pb, sizeof(pb), "%lu%%", (unsigned long)pct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_DIM, backdropColorAt(113));
  ui->drawString(pb, 152, 113);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_HINT, backdropColorAt(123));
  ui->drawString("MINIMAL PULSE  v5.8.2", 8, 121);
  uiPush();
}

// 样式 2：终端启动（BIOS 日志逐行出现 + 闪烁光标 + 进度条）
static void bootDrawTerminal(uint32_t t, uint32_t total) {
  if (!disp.present) return;
  const uint16_t bg = rgb565(3, 9, 8);
  ui->fillRect(0, 0, TFT_WIDTH, TFT_HEIGHT, bg);
  ui->fillRect(0, 0, TFT_WIDTH, 15, rgb565(10, 34, 24));
  ui->drawRect(3, 2, TFT_WIDTH - 6, TFT_HEIGHT - 5, rgb565(36, 120, 82));

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_GREEN, rgb565(10, 34, 24));
  ui->drawString("ESP32-S3 BIOS v5.8.2", 7, 4);
  ui->setTextColor(rgb565(120, 220, 170), rgb565(10, 34, 24));
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->drawString("115200 8N1", 153, 4);

  static const char* lines[7] = {
    "> RESET: WATCHDOG READY",
    "> USB HID: TINYUSB ONLINE",
    "> DISPLAY: ST7735S 160x128",
    "> INPUT: 10 KEYS + ENCODER",
    "> NVS: LOAD CONFIG OK",
    "> WIFI: ASYNC TASK READY",
    "> BOOT ANIMATION: TERMINAL"
  };
  const uint32_t revealSpan = total > 600 ? total - 700 : total;
  int shown = (int)(t * 7UL / revealSpan) + 1;
  if (shown > 7) shown = 7;
  for (int i = 0; i < shown; i++) {
    const bool newest = (i == shown - 1);
    const uint16_t col = newest ? rgb565(190, 255, 215) : rgb565(70, 190, 130);
    ui->setTextColor(col, bg);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->drawString(lines[i], 7, 21 + i * 11);
  }
  // 闪烁光标
  if ((t / 320UL) % 2UL == 0) ui->fillRect(7, 21 + shown * 11, 5, 7, C_GREEN);

  const uint32_t pct = (t + 60 >= total) ? 100UL : (t * 100UL) / (total - 60);
  drawCn(7, 101, "正在载入系统", rgb565(150, 230, 190), bg);
  char pb[8];
  snprintf(pb, sizeof(pb), "%lu%%", (unsigned long)pct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_GREEN, bg);
  ui->drawString(pb, 153, 104);
  ui->fillRect(7, 117, 146, 6, rgb565(10, 30, 22));
  ui->drawRect(7, 117, 146, 6, rgb565(36, 100, 70));
  const int fw = (int)(144UL * pct / 100UL);
  if (fw > 0) ui->fillRect(8, 118, fw, 4, rgb565(64, 228, 152));
  uiPush();
}

static void bootDrawPixelGlyph(int x, int y, const uint8_t rows[7], int px, uint16_t col) {
  for (int r = 0; r < 7; r++) {
    for (int c = 0; c < 5; c++) {
      if (rows[r] & (1u << (4 - c))) ui->fillRect(x + c * px, y + r * px, px, px, col);
    }
  }
}

// 样式 3：像素方块（像素字 S3 + 方块粒子 + 分段进度条）
static void bootDrawPixel(uint32_t t, uint32_t total) {
  if (!disp.present) return;
  for (int y = 0; y < TFT_HEIGHT; y += 8) {
    ui->fillRect(0, y, TFT_WIDTH, 8, blend565(rgb565(38, 24, 78), rgb565(12, 12, 34), (uint8_t)(y * 255 / 120)));
  }
  const uint32_t pct = (t + 40 >= total) ? 100UL : (t * 100UL) / (total - 40);
  // 边缘跳动的装饰方块
  for (int i = 0; i < 10; i++) {
    const int x = (int)((i * 41 + (t / (14 + i % 4 * 4))) % 152);
    const int y = (i & 1) ? ((int)(t / (20 + i * 2) + i * 7) % 116) : (116 - (int)(t / (18 + i * 2) + i * 5) % 116);
    const uint16_t col = (i % 3 == 0) ? C_CYAN : ((i % 3 == 1) ? C_YELLOW : rgb565(255, 120, 190));
    ui->fillRect(x, y, 5, 5, blend565(rgb565(20, 16, 50), col, 170));
  }
  static const uint8_t glyphS[7] = {0x1E, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E};
  static const uint8_t glyph3[7] = {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E};
  const int bob = (int)(sinf((float)t * 0.012f) * 2.0f);
  const uint16_t gcol = blend565(C_CYAN, rgb565(255, 130, 200), (uint8_t)((sinf((float)t * 0.006f) * 0.5f + 0.5f) * 255.0f));
  bootDrawPixelGlyph(54, 20 + bob, glyphS, 4, gcol);
  bootDrawPixelGlyph(86, 20 + bob, glyph3, 4, C_YELLOW);
  // 像素字底部阴影块
  ui->fillRect(54, 52 + bob, 52, 2, rgb565(70, 54, 140));

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(2.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(C_TEXT, backdropColorAt(60));
  ui->drawString("MacroPad", 80, 58);

  const char* stages[3] = {"装载像素世界", "点亮屏幕", "准备就绪"};
  int stage = (pct < 40) ? 0 : (pct < 85 ? 1 : 2);
  drawCn(80, 82, stages[stage], stage == 2 ? C_GREEN : C_TEXT, backdropColorAt(88), lgfx::textdatum_t::top_center);

  // 10 段像素进度条
  for (int i = 0; i < 10; i++) {
    const int sx = 19 + i * 12;
    const bool on = (pct + 9) / 10 > (uint32_t)i;
    const uint16_t col = on ? blend565(C_CYAN, C_YELLOW, (uint8_t)(i * 28)) : rgb565(24, 22, 56);
    ui->fillRect(sx, 104, 10, 8, col);
    if (on) ui->fillRect(sx, 104, 10, 2, blend565(col, C_TEXT, 90));
    ui->drawRect(sx, 104, 10, 8, rgb565(80, 66, 150));
  }
  char pb[16];
  snprintf(pb, sizeof(pb), "%lu%%", (unsigned long)pct);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextSize(1.0f);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_DIM, backdropColorAt(121));
  ui->drawString(pb, 153, 119);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_HINT, backdropColorAt(121));
  ui->drawString("PIXEL BOOT 8BIT", 8, 119);
  uiPush();
}

static const BootBeep BOOT_BEEPS_CLASSIC[] = {
  {200, 784, 70}, {600, 988, 70}, {1000, 1175, 90}, {1350, 1319, 80}, {1600, 1319, 80}, {1850, 1568, 90},
  {2150, 1976, 120}, {2500, 1568, 70}, {2720, 1319, 70}, {2940, 1047, 70}, {3160, 1319, 90}, {3420, 1568, 120},
  {3700, 1047, 80}, {3900, 1319, 80}, {4100, 1568, 80}, {4300, 2093, 100}, {4550, 1568, 100}, {4700, 2093, 220}
};
static const BootBeep BOOT_BEEPS_MINIMAL[] = {
  {150, 880, 60}, {850, 1100, 70}, {1600, 1320, 70}, {2350, 1568, 80}, {2950, 2093, 170}
};
static const BootBeep BOOT_BEEPS_TERMINAL[] = {
  {120, 660, 45}, {600, 880, 45}, {1080, 660, 45}, {1560, 880, 45}, {2040, 990, 50}, {2520, 1320, 60}, {3050, 1760, 140}
};
static const BootBeep BOOT_BEEPS_PIXEL[] = {
  {120, 784, 60}, {480, 988, 60}, {840, 1175, 60}, {1200, 1568, 70}, {1560, 1319, 70}, {1920, 1568, 80},
  {2280, 1760, 80}, {2650, 2093, 180}
};

static void bootGetBeeps(uint8_t style, const BootBeep*& table, int& count) {
  switch (style) {
    case 1: table = BOOT_BEEPS_MINIMAL; count = (int)(sizeof(BOOT_BEEPS_MINIMAL) / sizeof(BOOT_BEEPS_MINIMAL[0])); return;
    case 2: table = BOOT_BEEPS_TERMINAL; count = (int)(sizeof(BOOT_BEEPS_TERMINAL) / sizeof(BOOT_BEEPS_TERMINAL[0])); return;
    case 3: table = BOOT_BEEPS_PIXEL; count = (int)(sizeof(BOOT_BEEPS_PIXEL) / sizeof(BOOT_BEEPS_PIXEL[0])); return;
    default: table = BOOT_BEEPS_CLASSIC; count = (int)(sizeof(BOOT_BEEPS_CLASSIC) / sizeof(BOOT_BEEPS_CLASSIC[0])); return;
  }
}

static void bootDrawStyle(uint8_t style, uint32_t t, uint32_t total) {
  switch (style) {
    case 1: bootDrawMinimal(t, total); break;
    case 2: bootDrawTerminal(t, total); break;
    case 3: bootDrawPixel(t, total); break;
    default: bootDrawFrame(t >= 4850 ? 4850 : t); break;
  }
}

// 通用 LED 节奏（随进度变化，所有样式共用）
static void bootLedPattern(uint32_t t, uint32_t total) {
  const uint32_t pct = (total > 0) ? (t * 100UL / total) : 100UL;
  uint8_t pat = 0;
  if (pct < 28) {
    pat = (((t / 130) & 1) == 0) ? 0x01 : 0x02;
  } else if (pct < 52) {
    if (pct < 40) pat = (((t / 160) & 1) == 0) ? 0x03 : 0x00;
    else pat = (((t / 90) & 1) == 0) ? 0x01 : 0x02;
  } else if (pct < 76) {
    pat = (((t / 70) & 1) == 0) ? 0x01 : 0x02;
  } else if (pct < 92) {
    pat = 0x03;
  } else {
    pat = (((t / 42) & 1) == 0) ? 0x01 : 0x02;
  }
  bootLedWrite((pat & 0x01) != 0, (pat & 0x02) != 0);
}

// 开机动画：固定播放（不可关闭），样式由 bootStyle / NVS bootStyle 决定；30fps 绘制 + LED + 风格化蜂鸣器
void bootAnimation() {
  const uint8_t style = (bootStyle < BOOT_STYLE_COUNT) ? bootStyle : 0;
  const uint32_t total = bootStyleDuration(style);
  const BootBeep* beeps = nullptr;
  int beepCount = 0;
  bootGetBeeps(style, beeps, beepCount);

  const uint32_t start = millis();
  int nextBeep = 0;
  uint32_t lastDraw = 0xFFFFFFFFUL;

  for (;;) {
    const uint32_t t = millis() - start;
    if (t >= total) break;

    bootLedPattern(t, total);
    while (nextBeep < beepCount && t >= beeps[nextBeep].at) {
      bootBeep(beeps[nextBeep].freq, beeps[nextBeep].dur);
      nextBeep++;
    }
    if (lastDraw == 0xFFFFFFFFUL || (uint32_t)(t - lastDraw) >= 33UL) {
      lastDraw = t;
      bootDrawStyle(style, t, total);
    }
    delay(4);
  }

  noTone(BUZZER_PIN);
  bootLedWrite(false, false);
  bootDrawStyle(style, total > 150 ? total - 150 : total, total);
  delay(150);
  bootLedWrite(true, true);
  delay(100);
  bootLedWrite(false, false);
}

// ================= Setup =================
void setup() {
  // v5.9.2：USB CDC 默认 RX 队列只有 256 字节！推 GIF 帧时每帧 40KB 突发到达，主循环推屏（约 9ms）
  // 或其它耗时期间 256 字节瞬间溢出 → 丢字节 → 帧损坏 / 重同步丢帧 → 卡顿。
  // 实测（TinyUSB USBCDC）：RX 队列 16KB 只有 ~90KB/s，≥24KB 可到 ~450KB/s（5~8fps 推流全程不掉帧）；
  // 这里在 begin() 之前把 RX 缓冲扩到 24KB（内部 RAM 允许范围内留足 HTTPS 天气 / OTA 的堆空间）。
  Serial.setRxBufferSize(24576);
  Serial.begin(115200);
#if defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
  Serial.onEvent(ARDUINO_USB_CDC_LINE_STATE_EVENT, cdcLineStateEvent);
#endif
  bootTime = millis();
  delayMicroseconds(500);

  pinMode(MODE_MACRO_PIN, INPUT_PULLUP);
  pinMode(MODE_GAMEPAD_PIN, INPUT_PULLUP);
  pinMode(LED_MACRO, OUTPUT);
  pinMode(LED_GAMEPAD, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  digitalWrite(LED_MACRO, LOW);
  digitalWrite(LED_GAMEPAD, LOW);

  for (int i = 0; i < 10; i++) {
    pinMode(BTN_PINS[i], INPUT_PULLUP);
    bool initial = (digitalRead(BTN_PINS[i]) == LOW);
    btnStates[i] = {initial, initial, initial, !initial, 0, millis(), 0, 0, 0};
  }

  pinMode(ENC_CLK_PIN, INPUT_PULLUP);
  pinMode(ENC_DT_PIN, INPUT_PULLUP);
  pinMode(ENC_SW_PIN, INPUT_PULLUP);
  {
    bool initial = (digitalRead(ENC_SW_PIN) == LOW);
    encSwState = {initial, initial, initial, !initial, 0, millis(), 0, 0, 0};
  }
  setupEncoderInterrupts();

  prefs.begin("macropad", false);
  resetDiagInit();        // v5.8.2：重启原因 / 启动计数 / 连续异常 → 必要时安全启动
  otaRollbackCheck();     // v5.9.0：OTA 后连续异常重启 → 回滚到另一 OTA 分区
  storageInit();          // v5.9.0：LittleFS（离线动画 / 情景配置 / 待办）
  sceneLoadRules();
  {
    String ap = prefs.getString("activeProfile", "");
    strlcpy(activeProfile, ap.c_str(), sizeof(activeProfile));
  }
  assistantTodoLoad();
  loadConfig();
  loadSystemSettings();   // v5.0：WiFi / 在线天气 / 时区 / 开关（NVS）
  timeLocalInit();        // v5.11.2：应用时区并从 NVS timeEpoch 恢复本地时间（断网 / 不连 WiFi 也能显示并继续走时）

  // 屏幕：初始化并显示启动画面，再执行与 LED / 蜂鸣器同步的开机动画
  displayInit();
  displayLoadSettings();
  animStoreLoadMeta();    // v5.9.0：LittleFS 离线动画元数据（断电后自动循环播放）
  drawSplashFrame();
  displaySplashProgress(0, "正在启动...");

  // USB HID：在开机动画之前就绪，电脑可在动画期间完成枚举
  initUsbIdentity();
  USB.manufacturerName("LittleWhite-TT");
  USB.productName("ESP32-S3 MacroPad");
  USB.serialNumber(usbSerial);
  USB.firmwareVersion((uint16_t)0x0582);   // TinyUSB bcdDevice：16 位 BCD（0x0582 = 5.82）
  Keyboard.begin();
  Consumer.begin();
  Gamepad.begin();
  Mouse.begin();
  USB.begin();
  hidLocked = false;   // 上电默认解锁；网页连接后会自动 LOCK 1
  hidLastGuardAt = millis();

  // v5.8.2：开机动画固定播放（可在菜单 / BOOT 命令选择 4 种样式）
  bootAnimation();
  // v5.10.3：开机动画期间双屏镜像；结束后启用副屏常驻（跟随主屏时继续镜像，固定页面由 secondScreenTick 接管）
  displaySecondActive = true;
  secondDirty = true;
  secondLastDraw = 0;
  disp.dirty = true;
  disp.lastDraw = 0;
  watchdogInit();      // 主循环任务看门狗（默认 15s），开机动画结束后启用

  updateMode(true);

  // WiFi：用 NVS 中保存的凭据自动连接（首次需先用配置工具经 USB 写入），之后无需再配置
  // 安全启动（连续 3 次异常重启）时本次跳过 WiFi，保证 USB HID 基础功能可用
  if (!safeModeBoot) {
    wifiRetryAt = millis();
    wifiTick(millis());
  }

  Serial.println();
  Serial.println("====================================");
  Serial.println("ESP32-S3 MacroPad ready (USB HID + WiFi)");
  Serial.printf("Firmware: %s (%s) protocol %d\n", FW_VERSION, FW_BUILD, FW_PROTOCOL);
  Serial.printf("USB: %s / %s / serial=%s\n", "LittleWhite-TT", "ESP32-S3 MacroPad", usbSerial);
  Serial.printf("Reset: %s, bootCount=%lu, crashStreak=%lu, safeMode=%d\n",
                resetReasonStr, (unsigned long)bootCount, (unsigned long)crashStreak, safeModeBoot ? 1 : 0);
  Serial.printf("Boot animation: style %u (%s)\n", (unsigned)bootStyle, bootStyleNameCn(bootStyle));
  Serial.printf("WiFi: %s, state=%s\n", safeModeBoot ? "safe-mode" : (wifiOn ? "enabled" : "disabled"), wifiStateKey());
  Serial.println("Display: ST7735S 160x128, pages=9, Chinese UI, hold knob for menu / game hub");
  Serial.println("Config: USB serial, type HELP? for commands");
  Serial.println("====================================");
}

// ================= Loop 主循环 =================
void loop() {
  watchdogFeed();
  const uint32_t perfLoopT0 = micros();
  const uint32_t now = millis();

  // v5.8.2：稳定运行 60 秒后清零“连续异常重启”计数（避免计数永久累计）
  if (!bootStableMarked && crashStreak > 0 &&
      (uint32_t)(now - bootTime) >= STABLE_RESET_MS) {
    bootStableMarked = true;
    crashStreak = 0;
    prefs.putUInt("crashStreak", 0);
    // v5.9.0：OTA 后稳定运行 60 秒 → 确认新固件有效（清除回滚标记）
    {
      String op = prefs.getString("otaPending", "");
      if (op.length()) {
        prefs.remove("otaPending");
        esp_ota_mark_app_valid_cancel_rollback();
        txEventf("[OTA] firmware %s confirmed after 60s stable", op.c_str());
      }
    }
  }
  // v5.13.0：串口本地上传中途断线 / 页面关闭 → 超时自动放弃，避免一直卡在“升级中”
  if (otaUpActive && (uint32_t)(now - otaUpLastAt) >= OTA_UP_TIMEOUT_MS) {
    otaUpActive = false;
    Update.abort();
    otaState = OTA_ERROR;
    otaErrorAt = millis();
    snprintf(otaMsg, sizeof(otaMsg), "upload timeout");
  }
  if (otaState == OTA_DONE && (uint32_t)(now - otaDoneAt) >= 1800) {
    timeSaveNow(true);   // v5.11.2：OTA 重启前保存本地时间
    txEvent("[OTA] rebooting into new firmware...");
    serialDrain(120);
    delay(60);
    ESP.restart();
  }

  serialPump();
  if (animStreamActive) {
    handleAnimStream(now);   // 二进制推帧模式：不按文本行解析
  } else {
    handleSerialInput();
  }

#if defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
  // v5.6.2：配置工具长时间连接后断开/异常关闭才自动解锁（短 DTR 脉冲不会触发）
  if (cdcAutoUnlockPending) {
    cdcAutoUnlockPending = false;
    if (hidLocked) {
      hidLocked = false;
      resetHIDStates();
    }
  }
#endif

  processAdvancedButtonTimers(now);

  if ((uint32_t)(now - lastModePoll) >= MODE_POLL_INTERVAL) {
    lastModePoll = now;
    updateMode();
  }

  for (int i = 0; i < 10; i++) {
    scanButton(i, now);
  }

  processAxisPulse(now);

  if (currentMode == MODE_GAMEPAD) {
    for (int i = 0; i < 10; i++) {
      // 锁定时按“全部松开”处理：既不会把手柄按键发给电脑，
      // 解锁时也能立刻恢复真实状态。
      const int16_t target = gamepadBtnMap[i];
      if (target <= GAMEPAD_ACTION_BASE) {
        // v5.13.0：该键配置为“宏功能”（如播放/暂停、切歌、打开系统菜单）——按下沿执行一次宏动作，不发送手柄按钮
        if (lastGamepadState[i] && lastGamepadButton[i] >= 0) {
          Gamepad.releaseButton((uint8_t)lastGamepadButton[i]);
          lastGamepadButton[i] = -1;
        }
        const bool held = hidLocked ? false : btnStates[i].debouncedState;
        if (held && !lastGamepadState[i]) executeAction((int)(GAMEPAD_ACTION_BASE - target));
        lastGamepadState[i] = held;
        continue;
      }
      bool pressed = hidLocked ? false : (target >= 0 && btnStates[i].debouncedState);

      if (pressed) {
        // 按钮号可能刚被改掉：先松开旧按钮，再按新按钮。
        if (!lastGamepadState[i] || lastGamepadButton[i] != target) {
          if (lastGamepadState[i] && lastGamepadButton[i] >= 0)
            Gamepad.releaseButton((uint8_t)lastGamepadButton[i]);
          Gamepad.pressButton((uint8_t)target);
          lastGamepadButton[i] = target;
        }
      } else if (lastGamepadState[i]) {
        if (lastGamepadButton[i] >= 0)
          Gamepad.releaseButton((uint8_t)lastGamepadButton[i]);
        lastGamepadButton[i] = -1;
      }
      lastGamepadState[i] = pressed;
    }
  } else {
    bool anyPressed = false;
    for (int i = 0; i < 10; i++) {
      if (lastGamepadState[i]) {
        anyPressed = true;
        break;
      }
    }
    if (anyPressed) resetHIDStates();
  }

  // v5.6.2：周期补发“全部松开”零报文，兜底丢失的松开报文，防止主机修饰键卡住
  if ((uint32_t)(now - hidLastGuardAt) >= HID_IDLE_GUARD_MS) {
    hidLastGuardAt = now;
    hidIdleGuard();
  }

  // 编码器：常态下旋转输出 HID、短按执行配置动作、长按打开系统菜单；
  // 菜单打开时旋转只移动光标 / 调值，短按确认，长按返回 / 取消。
  const int mIdx = modeIndex(currentMode);
  processEncoderRotation(now);
  scanEncoderSwitch(mIdx, now);
  processEncoderSwitchLong(now);
  processEncoderSwitchPending(now);   // v5.1：第一下短按延后一个双击窗口执行（双击切页 / 长按菜单优先）

  wifiTick(now);
  timeKeepTick(now);   // v5.11.2：NTP 校准检测（校准后立即保存）+ 本地时间每 60 秒写回 NVS
  gameTick(now);   // v5.1：游戏中心 UDP 遥测（WiFi 已连接时监听 20778 / 20779，非阻塞）
  musicTick(now);  // v5.4：音乐模式 UDP 20780（SMTC 歌名 / 歌词 / 进度）
  rgbTick(now);    // v5.10.6：板载 WS2812 RGB 灯（常态灯效 + 音乐律动）
  clockToolsTick(now);   // v5.4：秒表 / 倒计时计时与蜂鸣
  // v5.8.2：天气协调器只投递请求 / 应用结果，HTTP 在独立任务中执行，不阻塞主循环
  weatherTick(now);
  assistantTick(now);    // v5.9.0：桌面助手 HTTP 服务 + 番茄钟计时
  const uint32_t perfDispT0 = micros();
  perfTickDrew = false;
  displayTick(now);
  assistantDisplayTick(now);   // v5.9.0：通知 / OTA 浮层保活与到期清除
  const uint32_t perfDispUs = (uint32_t)(micros() - perfDispT0);
  if (perfTickDrew) {
    perfFrames++;
    perfFrameUsSum += perfDispUs;
    if (perfDispUs > perfFrameUsMax) perfFrameUsMax = perfDispUs;
  }

  serialPump();
  const uint32_t perfLoopUs = (uint32_t)(micros() - perfLoopT0);
  if (perfLoopUs > perfLoopUsMax) perfLoopUsMax = perfLoopUs;
}
