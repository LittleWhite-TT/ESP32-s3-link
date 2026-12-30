# 版本策略（不覆盖旧版）

本项目按**大版本**保留历史版本：每发布一个新大版本，上一大版本的代码都会**同时**保留在三处，任何一次更新都不会覆盖旧版：

| 保留方式 | 位置 | 用途 |
| --- | --- | --- |
| Git tag | `git tag`（`v2.0-usb` / `v3.0.0` / `v4.0.0` / `v5.0.0` / `v5.1.0` / `v5.2.0` / `v5.3.0` / `v5.3.1` / `v5.4.0` / `v5.5.0` / `v5.6.0` / `v5.6.1` / `v5.6.2` / `v5.7.0` / `v5.8.0` / `v5.8.1` / `v5.8.2` / `v5.9.0` / `v5.9.1` / `v5.9.2` / `v5.9.3` / `v5.10.0` / `v5.10.1` / `v5.10.2` / `v5.10.3` / `v5.10.4` / `v5.10.5` / `v5.10.6` / `v5.10.7` / `v5.10.8` / `v5.10.9` / `v5.10.10` / `v5.10.11` / `v5.10.12` / `v5.11.0` / `v5.11.1` / `v5.11.2` / `v5.11.3` / `v5.12.0`） | 完整可回溯，随时 `git checkout v5.1.0` |
| 文件归档 | `firmware/archive/<版本>/`、`pc-tool/archive/<版本>/` | 不装 git 也能直接拿到旧固件/旧网页 |
| 发布页 | GitHub Releases（v5.8.2 起由 GitHub Actions 在 `v*` 标签自动构建） | 提供 `.bin` 应用固件、`-merged.bin` 全量镜像与 `SHA256SUMS.txt`；可用网页烧录器 `pc-tool/flasher.html` 一键烧录 |
| 变更记录 | `CHANGELOG.md` | 每个大版本改了什么、有没有破坏性变更 |

当前版本：**v5.12.0**（第 10 页「终端」：PC 键盘输入 + 设备屏幕输出）：新增 `DPAGE_TERM = 9`（`display.pages` 9 → 10，`DISP page=term|9`、`DISP second=term|9`，`DISP?` 的 `pageName / secondPageName` 可为 `term`）——8 行 × 26 列深色终端界面（中文占 2 列；6 种行类型着色：普通白 / 命令青 / 错误红 / 系统灰 / 成功绿 / 警告黄）、64 行 RAM 环形缓冲（重启清空，离开终端页重置滚动），终端页旋转编码器翻历史（每格 1 行、不产生 HID）、单击回到最新，长按 / 双击不变；串口新增 `TERM?` / `TERM add <kind 0..5> <text>` / `TERM clear` / `TERM scroll ±N` / `TERM bottom|follow`（裸 `TERM` → `ERR:unknown command`，`scroll 0|abc` → `ERR:bad scroll`，未知字段 `ERR:unknown field`）；HTTP `GET /term`（`text=...&kind=0..5|cmd|err|sys|ok|warn|text&focus=1|0`，`%0A` 多行、最多 24 行/请求；`action=clear|bottom|follow|state|status|query`；返回 `{ok,added,count,seq,page,pageName}`）与 `/api/status` `pageName=term`、`/api/page?n=term`；`INFO?` 追加 `terminal:{buffer:64,visible:8,cols:26,kinds:6,http:"/term"}`、caps 追加 `terminal`、`display.pages=10`；新增 `pc-tool/pc-term.py`（`TERM_VERSION "5.12.0"`，仅 Python 标准库：PC 键盘输入 PowerShell 执行，经 HTTP `/term` 实时推送，26 列折行、6 种行类型、Tab 补全 / 上下历史、`run` / `send` / `clear` / `status` / 默认 REPL，不占用 COM8）；配置工具「屏幕与动画」新增「终端输出（第 10 页）」卡片、内置桌面助手「终端输出」卡片、10 页菜单网格；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关 / `pc-term.py` 同为 v5.12.0，**protocol 17**（16 → 17）、`CONFIG_VERSION 5` 不变，**不新增 NVS 键**（终端缓冲仅 RAM）；保留 v5.11.3 电脑系统音量双向同步与全国 32 地区 353 台电台、v5.11.2 本地时钟、v5.11.1 收音机页编码器切换、v5.11.0 收音机 FM 与更早全部功能。
v5.11.3（历史）：**电台音量 = 电脑系统输出音量，双向同步 + 全国 32 个地区电台目录 353 台）：设备端「电脑音量」改为 Windows 默认播放设备主音量（Core Audio，pc-agent `SystemVolume` 纯 ctypes 实现）——收音机页音量模式旋转（±2%）、快捷菜单「电脑音量」、配置工具滑杆直接改电脑系统音量，MediaPlayer 固定 100% 输出；鼠标 / 键盘 / 其它程序改电脑音量时 pc-agent 用 `RADIO vol=` 写回设备（`RADIO? volume` / 显示 / NVS `radioVol` 跟随），启动不覆盖电脑当前音量，无音频输出设备自动退回仅调节播放器音量；电台表由 14 个北京电台扩展为 32 个地区 353 个严格校验可访问的公开直播流（0 北京 14 台不变、1 全国 8 台、2..31 各省 / 自治区 / 直辖市，每地区 4–16 台），串口新增 `RADIO region=0..31|next|prev`（别名 `area=`，可与 `on / freq / style / vol` 组合：先切地区选最接近当前频率的电台再处理频率动作；`on=1` 且该地区无此频率电台 `ERR:no station` 整条不生效），`RADIO?` 追加 `region / regionName / regionCount`（`stationIdx / stationCount` 为地区内局部值），`INFO?` 追加 `radioRegion / radioRegionName / radioRegions:[{id,name,count}]` 且 `radioStations` 仅当前地区，`DISP?` 追加 `radioRegion / radioRegionName`，caps 追加 `radio-region`，菜单 / 收音机页快捷菜单新增「电台地区」，配置工具「收音机 FM」卡片新增地区下拉（内嵌 32 地区目录）；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.3，**protocol 16**（15 → 16）、`CONFIG_VERSION 5` 不变，NVS 新增追加键 `radioRegion`（默认 0 = 北京）；保留 v5.11.2 本地时钟、v5.11.1 收音机页编码器「调频段 ↔ 调音量」切换、v5.11.0 收音机 FM 与更早全部功能。
v5.11.2（历史）：**本地时钟：NTP 只做联网校准，时间保存在本地 NVS，断网 / 重启后继续走时 + 修复时钟页双击编码器切页）：时钟不再依赖联网——启动时从 NVS `timeEpoch` 恢复最近时间并应用时区（`tz`），由内部定时器持续走时，关闭 WiFi / 断网 / 重启后照常显示；WiFi 连上仍自动 NTP 校准（`sntp_get_sync_status()` 检测同步完成立即保存），运行中每 60 秒写回 NVS，`BOOTLOADER` / OTA 重启前也保存（掉电最多回退 60 秒）；`WIFI tz=...` 立即生效；串口新增 `TIME?`（valid / epoch / local / utc / tz / source:none|local|ntp|manual / ntpSynced / savedEpoch / saveAgeSec / saveIntervalSec）与 `TIME epoch=1700000000..2500000000`（别名 `set=`，手动校时并保存），`WIFI?` 追加 `timeCalibrated / timeSource / timeSavedEpoch`，`INFO?` caps 追加 `local-time`；修复时钟页双击编码器切页：`scanEncoderSwitch()` 松开时先保存 `encSwSecondClick` 再判断（原代码先清空导致第二下按住稍久漏判双击、不切页反而触发两次单击动作）；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.2，**protocol 15**（14 → 15）、`CONFIG_VERSION 5` 不变，NVS 新增追加键 `timeEpoch`；保留 v5.11.1 收音机页编码器「调频段 ↔ 调音量」切换、v5.11.0 收音机 FM 与更早全部功能。
v5.11.1（历史）：**收音机页编码器：单击切换 调频段 ↔ 调音量）：主屏在收音机页时默认旋转编码器调频段（每格 ±0.1MHz，87.5–108.0MHz 钳制），**单击编码器按钮**切到「调音量」模式（旋转每格 ±2%，0..100 钳制，写入 NVS `radioVol`，`pc-agent` 自动同步电脑端 MediaPlayer 音量），**再单击一次**切回调频段；不执行编码器按键动作，长按仍打开收音机快捷菜单、双击仍切页，离开收音机页自动恢复默认调频段（不持久化）；4 套主题界面显示「调频 / 音量」旋转模式徽标并在音量模式高亮音量区；切换模式上报 `RADIO:ENC=freq|vol`；播放 / 暂停仍由按键动作 38..42 或收音机快捷菜单控制；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.1，**protocol 14**、`CONFIG_VERSION 5` 不变，无新增 NVS 键；保留 v5.11.0 收音机 FM（第 9 页 + 4 套主题 + 87.5–108.0MHz 合法频段 + 14 台北京 FM 网络电台 + 后台播放 + 音乐页频谱联动 + 按键动作 38..42 + NVS `radioOn / radioFreq / radioStyle / radioVol`）与 v5.10.12 副屏颜色校准等全部功能。
v5.11.0（历史）：**收音机 FM：WiFi 网络电台 + 第 9 页 + 4 套主题 + 手动调频 + 后台播放 + 音乐页频谱联动 + 播放/暂停控制按键；无需新增硬件）：ESP32-S3 无射频硬件，收音机模式由设备端提供合法 FM 广播频段 **87.5–108.0MHz**（步进 0.1MHz，越界 `ERR:bad freq`）调频刻度与 14 个北京地区真实 FM 频率映射的公开网络电台表（`INFO?` `radioStations[14]`），`pc-agent.py` 用 WinRT `MediaPlayer` 把电台播放到电脑默认音响（`RadioPlayer` 后台线程，`RADIOSTAT` 回传状态），WASAPI 回环采集电台音频 16 段频谱经 UDP 20780 驱动音乐中心 23 套样式 / 收音机主题 / RGB 律动；第 9 页「收音机 FM」（`DPAGE_RADIO = 8`，`DISP page=radio|8`、`DISP second=radio`，`display.pages=9`），4 套主题 `RADIO style=0..3`（经典调频 / 复古收音机 / 霓虹电台 / 极简大字），收音机页旋转编码器手动调频（0.1MHz/格），后台播放（NVS `radioOn / radioFreq / radioStyle / radioVol`），`RADIO?` / `RADIO on=0|1;freq=87.5..108.0|next|prev|up|down;style=0..3|next|prev;vol=0..100` / `RADIOSTAT st=connecting|playing|error|stopped[;msg=..]`，`DISP?` 追加 `radioOn / radioFreq / radioStation / radioStyle / radioStyleName / radioVolume / radioPcState`，`INFO?` 追加 `radioStyles / radioStations / radioKeyActions / radioBand / radioStep`、caps 追加 `radio`；新增按键动作 38..42：`收音机 播放/暂停 / 播放 / 暂停 / 上一台 / 下一台`（追加在自定义动作 18..37 之后，既有动作编号 0..37 与旧配置不变；不产生 HID、不受 HID 锁定影响；收音机页编码器单击在按键动作保持「无动作」时也切换播放/暂停）；配置工具「屏幕与动画」新增「收音机 FM」卡片（频率滑杆 / 电台列表 / 上一台下一台 / 主题 / 音量 / 播放停止 / 状态）与按键动作下拉 5 项，导出 / 导入 JSON 与演示模式（`5.11.0-demo`）同步；固件与串口 **protocol 14**（v5.10.0 ~ v5.10.12 为 13），`CONFIG_VERSION 5` 不变，NVS 新增追加键 `radioOn / radioFreq / radioStyle / radioVol`；保留 v5.10.12 副屏颜色校准（`dispTone / dispRgb2 / dispInv2`）、v5.10.11 动态屏保离线 GIF / 图片与 15 个内置动画并存 + `ANIMSTREAM ack=1` 分块 `ANIMACK` 流控、v5.10.10 时钟表盘 19「任务时钟」、v5.10.9 音乐中心样式 18..22、v5.10.8 样式 17、v5.10.6 板载 RGB 灯、v5.10.4 副屏背光比例与 v5.10.3 副屏常驻显示等全部功能）。
v5.10.12（历史）：**副屏颜色校准：RGB 三通道增益 + 红蓝互换 + 反色：针对两块 ST7735S 屏幕同一帧像素但颜色明显不一致（不同批次面板色温 / 白平衡 / 红蓝顺序 / 反相差异），新增副屏独立校准——RGB 增益 50..150%（默认 100/100/100，逐通道查表 + 128KB PSRAM 整像素映射表，推给副屏的镜像画布 / 常驻页面 / 离线动画帧 / 实时推流帧全部生效，主屏不变）、红蓝互换 `swap2=0|1`（MADCTL RGB/BGR）、反色 `inv2=0|1`（INVON/INVOFF）；串口 `DISP toneR2=50..150;toneG2=50..150;toneB2=50..150;swap2=0|1;inv2=0|1` 实时生效并保存，`DISP?` 追加 `secondToneR / secondToneG / secondToneB / secondSwap / secondInvert`，`INFO?` caps 追加 `second-tone`；配置工具新增「副屏颜色校准」卡片（三条增益滑杆 + 红蓝互换 / 反色开关 + 恢复默认，调整即实时应用保存）；NVS 新增 `dispTone`（R | G<<8 | B<<16，默认 0x646464）/ `dispRgb2` / `dispInv2`；固件与串口 **protocol 13** 自 v5.10.0 起保持不变，`CONFIG_VERSION 5` 不变：保留 v5.10.11 的动态屏保离线 GIF / 图片与 15 个内置动画并存 + `ANIMSTREAM ack=1` 分块 `ANIMACK` 流控修复 GIF 彩色斑点（`animSrc` / `animSource` / `animSourcePref` / `animSelected` / `anim-ack`）、v5.10.10 的时钟中心表盘 19「任务时钟」（`CLOCK style=0..19`，共 20 套）、v5.10.9 的音乐中心 5 套样式 18..22（共 23 套）、v5.10.8 的样式 17「RETRO MIX」、v5.10.7 的 pc-agent SMTC 轮询重构、v5.10.6 的板载 WS2812 RGB 灯、v5.10.5 的 pc-agent WASAPI 频谱自愈、v5.10.4 的副屏背光独立缩放 `secondBright` 与 v5.10.3 的副屏常驻显示 + 新增主题 / 表盘样式 + 编码器双击优化）。
保留的旧版本：从 `v2.0-usb` 到 `v5.11.3` 的全部版本均保留 git tag，可随时检出；`v4.0.0`（ST7735S 彩色屏幕 4 页 + `pc-agent.py`，离线）、`v3.0.0`（无屏幕）与 `v2.0-usb`（原始基线）另外归档在 `firmware/archive/` 与 `pc-tool/archive/`；`v5.8.2` 界面归档在 `pc-tool/archive/v5.8.2/`。

> 当前版本 **v5.12.0**（第 10 页「终端」：PC 键盘输入 + 设备屏幕输出）：`DPAGE_TERM = 9`、`display.pages=10`，8 行 × 26 列深色终端（中文 2 列 / 6 种行类型着色 / 64 行 RAM 环形缓冲，重启清空），编码器旋转翻历史、单击回最新；串口 `TERM?` / `TERM add <kind 0..5> <text>` / `TERM clear` / `TERM scroll ±N` / `TERM bottom|follow`；HTTP `GET /term`（`text=...&kind=...&focus=1|0`、`action=clear|bottom|follow|state|status|query`）；`INFO?` 追加 `terminal:{buffer:64,visible:8,cols:26,kinds:6,http:"/term"}`、caps 追加 `terminal`、`display.pages=10`；新增 `pc-term.py`（标准库：PC 键盘输入 PowerShell 执行，经 HTTP `/term` 实时推送到设备屏幕，不占用串口）；配置工具 / 桌面助手新增「终端输出」卡片；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关 / `pc-term.py` 同为 v5.12.0，**protocol 17**、`CONFIG_VERSION 5`，**不新增 NVS 键**。
>
> v5.11.3（历史 · 电脑系统音量双向同步 + 全国 32 地区电台目录）：设备「电脑音量」= Windows 默认播放设备主音量（与任务栏音量滑块 / 键盘音量键相同），收音机页音量模式 / 菜单 / 配置工具与电脑系统音量双向同步（`SystemVolume` 纯 ctypes Core Audio，MediaPlayer 固定 100% 输出）；电台扩为全国 32 个地区 353 个公开直播流（0 北京 14 台不变、1 全国 8 台、2..31 各省，每地区 4–16 台），`RADIO region=0..31|next|prev`、`RADIO?` 追加 `region / regionName / regionCount`、`INFO?` 追加 `radioRegion / radioRegionName / radioRegions[]`（`radioStations` 仅当前地区）、`DISP?` 追加 `radioRegion / radioRegionName`、caps 追加 `radio-region`，菜单 / 快捷菜单 / 配置工具新增「电台地区」；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.3，**protocol 16**、`CONFIG_VERSION 5`，NVS 新增 `radioRegion`。
>
> v5.11.2（历史 · 本地时钟 + 编码器双击修复）：NTP 联网只做校准，时间保存在本地 NVS `timeEpoch`（同步完成 / 每 60 秒 / 重启前保存，启动恢复并应用时区），断网 / 关闭 WiFi / 重启后继续实时走时；`TIME?` / `TIME epoch=..` 查询与手动校准，`WIFI?` 追加 `timeCalibrated / timeSource / timeSavedEpoch`，`INFO?` caps 追加 `local-time`；修复时钟页双击编码器不切页（`encSwSecondClick` 判断前被清空）；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.2，**protocol 15**、`CONFIG_VERSION 5`，NVS 新增 `timeEpoch`。
>
> v5.11.1（历史 · 收音机页编码器：单击切换 调频段 ↔ 调音量）：主屏在收音机页时默认旋转编码器调频段（±0.1MHz，87.5–108.0MHz 钳制），单击编码器按钮切到「调音量」模式（旋转 ±2%，写入 NVS `radioVol`，pc-agent 自动同步电脑端音量），再单击切回调频段；不执行编码器按键动作，长按仍开收音机快捷菜单、双击仍切页，离开收音机页恢复默认调频段；4 套主题显示「调频 / 音量」徽标并高亮音量区，切换模式上报 `RADIO:ENC=freq|vol`；播放 / 暂停仍由按键动作 38..42 或快捷菜单控制；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.1，**protocol 14**、`CONFIG_VERSION 5`，无新增 NVS 键。
>
> v5.11.0（历史 · 收音机 FM：WiFi 网络电台 + 4 套主题 + 播放/暂停控制按键）：ESP32-S3 无射频硬件，v5.11.0 的「收音机 FM」为 WiFi 网络电台——设备端提供合法 FM 广播频段 87.5–108.0MHz 调频刻度（0.1MHz 步进）与 14 个北京地区真实 FM 频率映射的公开网络电台表，`pc-agent.py` 通过 WinRT `MediaPlayer` 播放到电脑默认音响并把状态经 `RADIOSTAT` 回传，WASAPI 回环频谱经 UDP 20780 驱动音乐中心 23 套样式 / 收音机主题 / RGB 律动；第 9 页「收音机 FM」（`DISP page=radio|8`、`DISP second=radio`、`display.pages=9`）+ 4 套主题（`RADIO style=0..3` 经典调频 / 复古收音机 / 霓虹电台 / 极简大字）+ 手动调频 + 后台播放（NVS `radioOn / radioFreq / radioStyle / radioVol`）+ 按键动作 38..42（`收音机 播放/暂停 / 播放 / 暂停 / 上一台 / 下一台`，收音机页编码器单击也可播放/暂停）；配置工具新增「收音机 FM」卡片与按键动作下拉 5 项，演示模式 `5.11.0-demo`；固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.11.0，**protocol 14**、`CONFIG_VERSION 5`。
>
> v5.10.12（历史 · 副屏颜色校准：RGB 三通道增益 + 红蓝互换 + 反色）：两块 ST7735S 屏幕显示同一帧像素但颜色明显不一致通常来自面板批次差异（色温 / 白平衡 / 红蓝顺序 / 反相），v5.10.12 为副屏（tft2）新增独立校准，主屏不变——RGB 通道增益 50..150%（默认 100/100/100 = 关闭；逐通道查表 + 128KB PSRAM 整像素映射表，校准启用时对推给副屏的整帧像素生效，未启用走原直推路径）、红蓝互换 `swap2=0|1`（反转 MADCTL RGB/BGR）、反色 `inv2=0|1`（INVON/INVOFF）；串口 `DISP toneR2=50..150;toneG2=50..150;toneB2=50..150;swap2=0|1;inv2=0|1` 实时生效并保存，`DISP?` 追加 `secondToneR / secondToneG / secondToneB / secondSwap / secondInvert`，`INFO?` caps 追加 `second-tone`；配置工具「屏幕与动画」新增「副屏颜色校准」卡片（三条增益滑杆 + 红蓝互换 / 反色开关 + 应用 / 恢复默认，滑杆松开即实时应用保存），配置导出 / 导入 JSON 与演示模式（`5.10.12-demo`）同步支持；NVS 新增 `dispTone`（`R | G<<8 | B<<16`，默认 `0x646464`）、`dispRgb2`、`dispInv2`。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.12，protocol 13、`CONFIG_VERSION 5` 不变，其余设备设置保留。
>
> v5.10.11（历史 · 动态屏保：离线 GIF / 图片与 15 个内置动画并存 + 修复 GIF 彩色斑点）：新增 NVS `animSrc`（`1` = 优先离线动图 / `0` = 内置动画，旧版本无此键时默认 `1`）；内置动画（`ANIM preset=0..14|next|prev` / `ANIM source=builtin` / 选择器前 15 张卡片）与离线动图（`ANIM preset=offline` / `ANIM source=offline` / 选择器第 16 张卡片「离线动图」）可自由来回切换、切内置不再删除或停止离线文件，保存离线动画成功后自动选中离线动图，`ANIMCLEAR` 仍是唯一删除入口；`DISP?` 追加 `animSource / animSourcePref`，`ANIMSTORE?` 追加 `selected / source`，`FS?` 追加 `animSelected / animSource`，`INFO?` caps 追加 `anim-source / anim-ack`。`ANIMSTREAM` 新增 `ack=1` 应用层流控：帧头 + 4096 字节分块，每收满 4096 字节负载（每帧 10 次，含最后一块 40960）设备回一行 `ANIMACK`，主机收到后再发下一块，修复 USB CDC 接收队列溢出丢字节（实测丢 323 字节）导致的 GIF 彩色斑点 / 帧错位；配置工具与 `pc-agent.py` 检测到 `anim-ack` 自动启用，旧固件回退 4096 字节分块 + 5ms 间隔。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.11，protocol 13、`CONFIG_VERSION 5` 不变，其余设备设置保留。
>
> v5.10.10（历史 · 时钟中心新表盘 19「任务时钟 MISSION CLOCK」）：新增 `drawClockNew19`——MISSION CLOCK 复古任务面板：橙色标题条 + 琥珀 LCD 七段大数字 `HH:MM:SS` + 农历 / 中文星期 / 日期 / `HOLD`；左侧黄色锯齿波形 + 两个持续旋转的齿轮（左顺时针 / 右逆时针）、中央宇航员随机动作（每 4.2 秒时隙从 7 种动作中选 1 且相邻不重复：待机呼吸 / 时不时转头张望 / 挥右手 / 左手指向齿轮 / 敬礼 / 举双手欢呼 / 双臂伸展）、右侧 3D 自转星球（球面逐像素光照 + 条带 / 风暴斑随自转移动 + 土星环前后遮挡）+ 星座虚线闪烁 + 小火箭持续喷焰、底部月面穹顶 + 环形山。`CLOCK_STYLE_COUNT` 19 → 20，`CLOCK style=0..19`，`INFO?` 的 `clockStyles[]` 追加 `{id:19,name:"任务时钟"}`（共 20 项）；配置工具兜底列表同步追加。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.10，protocol 13、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。
>
> v5.10.9（历史 · 音乐中心 5 套新样式 18..22：STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX）：新增 `drawMusicStyle18`..`drawMusicStyle22`——18 星光唱片（紫色星域闪烁星点 + 中央大黑胶 + 彩色环形进度 + 唱臂 + 真实低 / 高频统计）、19 电磁脉冲（深蓝点阵 + 五层镜像数据声波带 + 右侧刻度 + 虚线渐变进度）、20 青幻点阵（黑底绿色点阵 + 16 段真实频谱块 + 白色像素音符）、21 复古收音机（浅灰点阵 + 天线 / 旋钮 / 双 LCD / 扬声器网罩 + 左右波形 / EQ + STEREO 徽标 + 底部控制条）、22 DJ MIX（黑粉霓虹控制台 + 双打碟盘 + 中央推子混音台 + 时间牌 + 迷你频谱盒）；全部文字受 `musicVis` 显隐位控制，ASCII 使用 Font0 1x、中文 12px 高度完整显示。`MUSIC_STYLE_COUNT` 18 → 23，`MUSIC style=0..22`，`INFO?` 的 `musicStyles[]` 追加 `{id:18..22}`（共 23 项）；配置工具兜底列表同步追加。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.9，protocol 13、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。
>
> v5.10.8（历史 · 音乐中心新样式 17「RETRO MIX 复古磁带播放器」）：新增 `drawMusicStyle17`——双卷轴反向旋转（速度随电平 / 节拍变化，暂停停转）+ 左右音频波形（仅频谱可见时显示，16 段真实频谱驱动）+ 右侧控制面板（▶ / ❚❚、`MONO`、`VOL` + 音量百分比）+ 磁带标签歌名 + `OLD SCHOOL` 标签 + 歌词滚动 / 歌手 / 进度条 / 两行时间 / 小齿轮；全部 ASCII 使用 Font0 1x（不使用小数缩放），中文 12px 高度完整显示，并修正控制面板文字溢出、右侧波形被遮挡、时间与齿轮 / 边框重叠、螺丝压到歌词条等问题。`MUSIC_STYLE_COUNT` 17 → 18，`MUSIC style=0..17`，`INFO?` 的 `musicStyles[]` 追加 `{id:17,name:"RETRO MIX"}`；配置工具兜底列表同步追加。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.8，protocol 13、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。
>
> v5.10.7（历史 · pc-agent 音乐模式卡顿 / 设备一直等待电脑数据修复）：浏览器视频后再切到酷狗音乐播放时电脑卡顿、关闭浏览器后设备长时间“等待电脑数据 / 等待电脑音乐数据”、再播放音乐也不能及时切回——根因是 `pc-agent.py` 的 `MusicBridge.poll()` 以 15Hz 被调用却每次都重新 `Mgr.request_async()` 申请 SMTC 会话管理器（本机实测单次 0.19~2.5 秒，无媒体 / 切换媒体时直接 2.5 秒超时），发送线程被占满并反复 `TimeoutError`、后台等待 LPC 的线程与内存持续增长（旧进程 2 小时线程 24 → 66、工作集 467MB、偶发单核约 60%）；切歌时酷狗内存时间轴扫描也在这个 15Hz 线程里同步执行（约 200MB / 0.45 秒）；WASAPI 回环在音频设备切换瞬间立刻重开、抖动时反复重开。v5.10.7 的 `pc-agent.py`：SMTC 会话管理器只 `request_async()` 一次并缓存（正常查询约 0.9ms）；查询移到独立 `smtc-worker` 线程（约 3Hz、每会话 0.5s 超时、整体 1.2s 超时、连续 3 次失败退避并重建管理器 / 事件循环、线程退出由 `poll()` 自动拉起）；多会话优先选“正在播放且歌名非空”的会话（当前会话正在播放时直接采用），关闭浏览器 / 开始播放音乐约 1 秒内切换；`poll()` 非阻塞（只读快照 + 15Hz 频谱 / 歌词 + 本地外推进度）；酷狗时间轴读取移入工作线程，vtable 按进程缓存，对象失效最小重扫间隔 1 秒、扫描预算 1.2s / 512MB、失败退避 1→2→4→8 秒；WASAPI 回环默认扬声器变化去抖 0.7 秒、两次重开最小间隔 3 秒、只在连续播放中累计静音时长。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.7（固件仅版本号变化），protocol 13、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。
>
> v5.10.6（历史 · 板载 RGB 灯复位后常白修复 + RGB 灯效与音乐律动）：板载 WS2812 RGB 灯按复位键后一直亮白不灭——根因是旧固件没有 RGB 代码，而副屏背光在共用引脚 GPIO48 上用 12kHz PWM 调光，高电平脉冲被 WS2812 当作连续“1”位锁存为全白，低电平仅约 40µs 不足以复位。v5.10.6 把共用引脚改挂 LEDC 通道 7 / 1kHz / 9bit（独立定时器，主屏 12kHz 与 `tone()` 不受影响）并限制副屏背光占空比 ≤70%（低电平 ≥300µs > 280µs 复位时间），只有发帧的约 35µs 内才临时切成 GPIO 做 24bit GRB 位翻转，发完拉低 320µs 锁存再切回背光 PWM，开机先发黑色清灯；`RGB_LED_PIN` 可选 `48`（默认，副屏背光共用）/ `38`（v1.1 板副屏 CS 共用）/ 独立 GPIO / `-1` 关闭。常态灯效 `rgbMode`：0 熄灭 / 1 常亮 / 2 呼吸 / 3 呼吸换色（默认）/ 4 闪烁 / 5 彩虹 / 6 彩色闪烁；`rgbColor`（默认 `#00A8FF`）、`rgbBright` 0–100（默认 30）；`rgbMusic` 默认开——音乐播放且回环音频有效（`MUSIC?` `audioActive:true`）时自动跟随律动（色相随电平旋转、节拍闪光跳色、亮度随电平 / 节拍 / 闪光变化），暂停 / 无音频恢复常态灯效。串口 `RGB?` / `RGB mode=...;color=...;bright=...;music=...`；`INFO?` caps 追加 `rgb-led` 并返回 `rgbModes / rgbPin / rgbShare`；屏幕菜单新增「RGB 灯效 / RGB 音乐律动 / RGB 亮度 / RGB 颜色」（完整菜单 26 → 30 项，状态页 / 音乐页快捷设置同步新增），配置工具新增「板载 RGB 灯」卡片并支持导出 / 导入 / 演示模式。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.6，protocol 13、`CONFIG_VERSION 5` 不变，全部旧设置保留。
>
> v5.10.5（历史 · 音乐频谱无响应修复）：音乐中心歌名 / 歌词 / 进度正常但 16 段频谱全为 0、所有跟随节奏的律动动画停止；根因是 Windows 休眠恢复 / 切换默认播放设备后 `pc-agent.py` 的 WASAPI 回环流不报错却持续输出全 0（`MUSIC?` 仍显示 `audioActive:true`）。`AudioSpectrumCapture` 新增自愈：播放中连续 **3 秒**无音频信号自动重新打开默认扬声器回环；每秒核对默认扬声器，切换时立即重连；`snapshot()` 超过 **2.5 秒**无新数据将 `audioOk` 置为 `False`；`MusicBridge.poll()` 同步 `set_playing()`；重连写日志「音频频谱回环重新连接: …」（30 秒限频）。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.5（固件仅版本号变化），protocol 13、`CONFIG_VERSION 5` 不变，无新增 NVS 键，全部设备设置保留。
>
> v5.10.4（历史 · 副屏背光过曝修复）：不同批次 1.8 寸 ST7735S 模块背光亮度差异明显，同占空比下第二块屏明显更亮；副屏 PWM 占空比改为主屏亮度 × `secondBright` 百分比（NVS `dispBright2`，默认 **50%**，主屏 80% 时副屏约 40% 占空比），`TFT_BL_PIN` / `TFT2_BL_PIN` 独立生效（共用同一 PWM 引脚时不重复写）。串口 `DISP bright2=0..100`（别名 `brightness2=` / `secondbright=`，非法值 `ERR:bad bright2`）实时调节并保存；`DISP?` 追加 `secondBright`，`INFO?` caps 追加 `second-bright`；配置工具新增「副屏背光比例」滑杆（连接无 `second-bright` 的旧固件时隐藏），导出 / 导入与演示模式同步支持 `secondBright`。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.4，protocol 13、`CONFIG_VERSION 5` 不变。
>
> v5.10.3（历史 · 副屏常驻 + 新增主题）：支持第二块同规格 ST7735S（共用 SPI，新增 `CS→GPIO38`、`BLK→GPIO48`，`TFT2_ENABLE 0` 可关闭）；默认 `secondPage=-1` 跟随主屏镜像（与 v5.10.2 行为一致），菜单「副屏常驻」（完整菜单与各页面快捷菜单）或 `DISP second=follow|mirror|main|...|-1..7` 可固定显示任意页面并写入 NVS `dispPage2`；`DISP?` 追加 `secondPage/secondPageName/secondMirror`，`INFO?` 追加 `display.second:true` 与 caps `second-screen`，配置工具新增「副屏常驻显示」下拉框。新增主机监控 5 套（共 9 套）、音乐中心 8 套（共 17 套，v5.10.8 起 18 套）、时钟中心 12 套表盘（共 19 套）、倒计时 / 秒表各 3 套宇航员表盘；`INFO?` 追加 `stopwatchStyles[]`，`DISP?` / `CLOCK?` 追加 `swStyle/swStyleName`（NVS `swStyle`）；编码器双击改为第一次松开后 520ms 内第二次按下即生效。固件 / 配置工具 / 网页烧录工具 / `pc-agent.py` / 助手开关同为 v5.10.3，protocol 13、`CONFIG_VERSION 5` 不变。
>
> v5.10.2（历史 · 配置工具界面精简与布局修复）：在线配置工具移除大段解释性提示，界面版本下拉框只显示版本号（`v5.8.2` / `v4.0.0` / `v3.0.0` / `v2.0-usb`），说明统一放进 md 文档；修复 `#uiVersion` 造成的页头溢出，桌面端标签页单行、窄屏 5 列 / 2 列，页面样式三卡 / 游戏设置 / 音乐参数显隐网格与输入框、复选框、按钮样式统一。固件只改版本号，protocol 13 不变。
>
> v5.10.1（历史 · 修复 v5.10.0 编译失败 + pc-agent 助手开关）：v5.10.0 的 `gameGaugeStyleNameCn()` 等新增函数让 Arduino 预处理器把函数原型插到了 `struct AnimStoreHeader` 定义之前，导致 v5.10.0 无法编译、CI 构建失败且没有 Release；v5.10.1 在文件前部补上 `struct AnimStoreHeader;` 前向声明后编译通过。同时修复 pc-agent 串口读取单行上限 4096 字节导致 protocol 13 的 `INFO?`（约 4173 字节）读不到、一直提示「INFO? 没有返回 JSON」的问题（上限提到 65536 字节、`INFO?` 等待 3 秒）。新增 `pc-tool/pc-agent-switch.pyw`「MacroPad 助手开关」：随时启动 / 暂停 `pc-agent.py`，显示运行状态、可勾选开机自动启动、一键打开日志，`install-autostart.ps1` 会安装它并创建开始菜单 / 桌面快捷方式。固件 / 配置工具 / `pc-agent.py` / 网页烧录工具升到 v5.10.1，串口 protocol 13 不变；v5.10.0 全部功能保留。
>
> v5.10.0（历史 · 界面 / 动画重设计 + 多仪表板 + 离线 GIF 撕裂修复）：游戏中心三个游戏各 3 套仪表样式 + 参数独立显隐 + 三连击设置页；主机监控 / 网络信息各 4 套仪表板；音乐中心 9 套样式 + 6 项参数显隐；时钟中心长按进入模块大卡片菜单（秒表 / 倒计时）；代码编译与极光流带动画重做；配置工具布局重做（分组标签页 + 快速查找 + 页面样式面板）；修复离线 GIF 撕裂（保存节奏 ≤8fps + 40ms 空闲、固件接收缓冲与显示缓冲解耦）；protocol 13。
>
> v5.9.3（历史 · HID 锁定提示 + 输入 / pc-agent 稳定性加固）：HID 锁定（配置工具连接后自动 LOCK 1）期间被抑制的按键 / 旋钮 / 摇杆动作会在屏幕弹出“HID 已锁定，请在配置工具里解锁”提示（节流 2.5 秒、不蜂鸣），不再静默无反应；编码器正交解码表移入 DRAM；`pc-agent.py` 的 `--yield-port` 后台循环增加异常捕获、自动重启与 traceback 日志（意外退出后 ETS2 / CS2 遥测、音乐、情景切换不再停摆）；固件 / 配置工具 / `pc-agent.py` 升到 v5.9.3，串口 protocol 12 不变；v5.9.2 的 GIF / 离线动画流畅度修复、v5.9.1 的通知弹窗无频闪新卡片与 v5.9.0 全部功能保留。
>
> v5.9.2（历史 · 动态屏保 GIF / 离线动画流畅度修复）：离线动画（保存到设备的 GIF）整段缓存到 PSRAM 后按固定节拍直接推帧；保存模式改为先把帧缓存在 PSRAM、END 时一次写入 LittleFS；实时推流把 USB CDC RX 缓冲从默认 256B 扩到 24KB、4KB 批量读取，配置工具 / `pc-agent.py` 实时推流节奏限制为 ≤8fps 且帧间至少 40ms 空闲；固件 / 配置工具 / `pc-agent.py` 升到 v5.9.2，串口 protocol 12 不变，向后兼容 v5.9.1。
>
> v5.9.1（历史 · 桌面助手通知弹窗修复与重设计）：修复 v5.9.0 通知 / OTA 浮层在页面推帧后直接刷屏导致的频闪（浮层改为在 `uiPush()` 中先合成进离屏画布、随整帧一次推送，`assistantDisplayTick()` 只请求重绘）；重新设计通知弹窗（居中深蓝卡片 + 投影 / 高光 / 双层描边 / 左侧发光竖条、呼吸圆点 + “通知” + ASSISTANT 标题行、分隔线、最多 3 行自动换行正文、底部剩余时间进度条、滑入 220ms / 滑出 180ms 动画），OTA 进度浮层同步换新；固件 / 配置工具 / `pc-agent.py` 升到 v5.9.1，串口 protocol 12 不变，向后兼容 v5.9.0。
>
> v5.9.0（历史 · 补短板 + 桌面小助手）：自定义 8MB 分区（双 OTA 槽 + 2.625MB LittleFS）支持 OTA 无线升级 / 回滚、离线动画断电播放、情景配置 Profiles / Scenes（pc-agent 上报前台程序自动切换）、设备内置 HTTP 桌面助手（通知 / 转向 / 亮度 / 番茄钟 / 待办 / 快捷文本）与完整配置备份导入；需要 8MB / 16MB Flash 模组，从 v5.8.2 升级需整包烧录一次（分区表变化）。

## 目录约定

```
firmware/
├── ESP32-S3-MacroPad/            # 当前最新版固件（Arduino IDE 打开这个）
│   └── ESP32-S3-MacroPad.ino
└── archive/
    ├── v2.0-usb/
    │   └── ESP32-S3-MacroPad/    # 目录名必须与 .ino 同名，才能被 Arduino IDE 直接打开
    │       └── ESP32-S3-MacroPad.ino
    ├── v3.0.0/
    │   └── ESP32-S3-MacroPad/
    │       └── ESP32-S3-MacroPad.ino
    └── v4.0.0/
        └── ESP32-S3-MacroPad/
            └── ESP32-S3-MacroPad.ino

pc-tool/
├── config-tool.html              # 当前最新版配置工具（v5.8.2 界面：8 页屏幕 + 开机动画 4 风格 + 15 个内置动画 + 天气/音乐/时钟多界面 + 本地图片/GIF 推流与文件限制 + WiFi 十六进制凭据/异步天气 + 设备诊断）
├── flasher.html                  # v5.8.2 网页烧录工具（Web Serial + esptool-js，读取 Release 全量镜像或本地 .bin，从 0x0 一键烧录）
├── vendor/esptool-js.js          # 网页烧录器使用的 esptool-js 0.5.6 单文件包（本地引入，不依赖 CDN）
├── pc-agent.py                   # 当前最新版电脑端伴侣（v5.8.2：电脑状态 / 天气 / GIF + ETS2/CS2 游戏遥测桥 + SMTC 音乐/歌词 + WASAPI 音频频谱；--yield-port / --log-file / --game-udp-ip）
├── install-autostart.ps1         # v5.1.0+：安装 / 卸载 pc-agent 开机自启（默认共享串口）
└── archive/
    ├── v2.0-usb/config-tool.html
    ├── v3.0.0/config-tool.html
    └── v4.0.0/config-tool.html
```

> 归档目录里的 `.ino` 保持“父文件夹名 = 文件名”，所以 **旧版固件可以直接用 Arduino IDE 打开并烧录**，
> 不需要改名，也不需要挪位置。
>
> 归档目录里的旧固件保持发布时的原样；当前 `firmware/ESP32-S3-MacroPad/` 为 v5.12.0 固件。
> v4.0.0 已归档到 `firmware/archive/v4.0.0/` 与 `pc-tool/archive/v4.0.0/`；v5.0.0 ~ v5.8.1 是同大版本内的早期版本（git tag 可检出），
> 下一次大版本发布时会把 v5.x 也归档到 `archive/`。
>
> 仓库还包含 `.github/workflows/build.yml`：push / PR 时用 arduino-cli（`esp32:esp32@3.3.11` + `LovyanGFX@1.2.28`）编译验证并上传产物，推送 `v*` 标签时自动创建 Release（`.bin` / `-merged.bin` / `SHA256SUMS.txt`），并把各版本固件与 `manifest.json` / `latest.json` / `versions.json` 版本清单镜像到 `firmware-dist` 分支的 `firmware/<tag>/` 及 `main` 的 `pc-tool/firmware/`（Pages 同源）供网页烧录器下载（不依赖 `api.github.com`，网页可按版本选择）。

## 固件与配置工具的版本对应

在线工具只有一个固定链接：

```text
https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
```

页面标题下方的 **“界面版本”** 下拉框用于把界面切成与已烧录固件对应的版本，而不是写死为最新版：

| 界面版本 | 对应固件 | 实现方式 |
| --- | --- | --- |
| `v5.12.0`（默认） | 5.x（当前 `v5.12.0`：界面同 v5.11.3，「屏幕与动画」新增「终端输出（第 10 页）」卡片（发送一行文本 + 6 种行类型 / 清空 / 回到最新 / 状态；`TERM?` 同步行数 / 滚动 / 当前页），显示页面 / 副屏常驻下拉追加 `9 · 终端`（10 页），`INFO?` 同步 `terminal` 与 caps `terminal`，旧固件（无 `terminal`）自动隐藏该卡片并提示需要 v5.12.0+ 固件，演示模式 `5.12.0-demo`（protocol 17，caps `terminal`）；界面同 v5.11.3 保留电台地区下拉、电脑音量滑杆、本地时钟时间来源显示、收音机 FM、副屏颜色校准、RGB 灯、离线动画、游戏设置等全部面板） | 同一页面加 `?ui=v5.12.0`（默认） |
| `v5.11.3` | 5.x（`v5.11.3`：界面同 v5.11.2，新增「电台地区（全国 32 个地区）」下拉选择（`#radioRegionSel`，显示每地区台数，切换即发 `RADIO region=N` 并刷新当前地区电台表）与内嵌 32 地区 353 台目录；「收音机 FM」卡片音量滑杆标签改为「电脑音量（电脑系统输出音量）」并说明双向同步；`RADIO?` 同步 `region / regionName / regionCount`，`INFO?` 同步 `radioRegion / radioRegionName / radioRegions[] / radioStations`，配置导出新增 `radio.region`，演示模式 `5.11.3-demo`（protocol 16，caps `radio-region`）；界面同 v5.11.2 保留本地时钟时间来源显示、收音机 FM 卡片、副屏颜色校准、RGB 灯、离线动画、游戏设置等全部面板） | 同一页面加 `?ui=v5.11.3`（默认） |
| `v5.11.2` | 5.x（`v5.11.2`：界面同 v5.11.1，WiFi 状态栏时间显示区分「NTP 已校准 / 手动校准 / 本地时钟（断网走时）」（`WIFI?` 的 `timeSource / timeCalibrated`），新增「收音机 FM（WiFi 网络电台）」卡片（频率滑杆 875..1080 0.1MHz 步进 / 14 台北京 FM 电台 / 上一台下一台 / 4 套主题 / 音量 / 播放停止 / 状态文本；`RADIO?` / `RADIO ...` / `RADIOSTAT ...`，`INFO?` `radioStyles / radioStations / radioKeyActions / radioBand / radioStep`，caps `radio`，`DISP?` 追加 `radioOn / radioFreq / radioStation / radioStyle / radioStyleName / radioVolume / radioPcState`），「宏按键 / 键盘映射 / 编码器按键动作 / 高级触发」下拉新增 5 个收音机动作（收音机卡片提示：收音机页编码器单击切换「调频 / 音量」旋转模式）（`INFO?` `radioKeyActions` 38..42：收音机 播放/暂停 / 播放 / 暂停 / 上一台 / 下一台，自定义动作仍为 18..37），显示页面 / 副屏常驻下拉追加 `8 · 收音机 FM`，演示模式 `5.11.0-demo`；界面同 v5.10.12 保留「副屏颜色校准」卡片（RGB 增益 50–150% 三条滑杆 + 红蓝互换 + 反色 + 恢复默认；`DISP toneR2=..;toneG2=..;toneB2=..;swap2=0/1;inv2=0/1`，`DISP?` 追加 `secondToneR / secondToneG / secondToneB / secondSwap / secondInvert`，caps `second-tone`，NVS `dispTone / dispRgb2 / dispInv2`）、动态屏保离线 GIF / 图片与 15 个内置动画并存（动画下拉框追加「离线动图」、切内置不清除离线文件、`ANIM source=offline|builtin`、caps `anim-source / anim-ack`）+ 分块 `ANIMACK` 流控、时钟表盘 `任务时钟`（样式 19，共 20 套）、音乐样式 `STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX`（18..22，共 23 套）与 `RETRO MIX`（17）、板载 RGB 灯卡片、副屏背光比例、副屏常驻显示等） | 直接使用 `pc-tool/config-tool.html`（当前界面） |（RGB 增益 50–150% 三条滑杆 + 红蓝互换 + 反色 + 恢复默认，调整即实时应用保存；`DISP toneR2=..;toneG2=..;toneB2=..;swap2=0/1;inv2=0/1`，`DISP?` 追加 `secondToneR / secondToneG / secondToneB / secondSwap / secondInvert`，caps 追加 `second-tone`，NVS `dispTone / dispRgb2 / dispInv2`）；界面同 v5.10.11，动态屏保离线 GIF / 图片与 15 个内置动画并存（动画下拉框追加「离线动图」、切内置不再清除离线文件、`ANIM source=offline|builtin`、`DISP?` `animSource / animSourcePref`、`ANIMSTORE?` `selected / source`、`FS?` `animSelected / animSource`，caps `anim-source / anim-ack`）+ 分块 `ANIMACK` 流控修复 GIF 彩色斑点；界面同 v5.10.10，时钟表盘兜底列表追加 `任务时钟`（样式 19，共 20 套），保留「板载 RGB 灯」卡片；`v5.10.9`：界面同 v5.10.8，音乐样式兜底列表追加 `STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX`（样式 18..22，共 23 套）；`v5.10.8`：界面同 v5.10.7，音乐样式兜底列表追加 `RETRO MIX`（样式 17，共 18 套）；`v5.10.6`：板载 RGB 灯效与音乐律动 + 复位常白修复；界面在 v5.10.4 基础上新增「板载 RGB 灯」卡片：副屏背光独立缩放 `secondBright` / `DISP bright2=` / 「副屏背光比例」滑杆 + v5.10.3 副屏常驻显示 + 新增主题 / 表盘样式 + 编码器双击优化 + v5.10.2 界面精简与布局修复 + v5.10.0 页面样式面板 / 游戏三连击设置 / 音乐参数显隐 / 时钟中心 / 离线 GIF 撕裂修复 / 分组标签页 / 快速查找） | 直接使用 `pc-tool/config-tool.html`（当前界面） |
| `v5.11.3` / `v5.11.2` / `v5.11.1` / `v5.11.0` / `v5.10.12` / `v5.10.11` / `v5.10.10` / `v5.10.9` / `v5.10.8` / `v5.10.7` / `v5.10.6` / `v5.10.5` / `v5.10.4` / `v5.10.3` / `v5.10.2` / `v5.10.1` | 5.x（`v5.11.3`：电台地区下拉 / 电脑音量滑杆 / 32 地区 353 台目录，界面同 v5.11.2；`v5.11.2`：本地时钟时间来源显示「NTP 已校准 / 手动校准 / 本地时钟（断网走时）」，界面同 v5.11.1；`v5.11.1`：收音机 FM 卡片提示「收音机页编码器单击切换调频 / 音量」，界面同 v5.11.0；`v5.11.0`：收音机 FM 卡片与按键动作 38..42、`radio` 能力位，界面同 v5.10.12；`v5.10.12`：副屏颜色校准卡片与 `second-tone`、`DISP toneR2=`，界面同 v5.10.11；`v5.10.11`：动态屏保离线 GIF / 图片与 15 个内置动画并存 + GIF 彩色斑点修复（界面同 v5.10.10），时钟表盘兜底列表追加 `任务时钟`（样式 19，共 20 套），界面同 v5.10.9；`v5.10.9`：音乐样式兜底列表追加 `STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX`（样式 18..22，共 23 套），界面同 v5.10.8；`v5.10.8`：音乐样式兜底列表追加 `RETRO MIX`（样式 17，共 18 套），界面同 v5.10.7；`v5.10.7`：pc-agent SMTC 轮询重构，界面同 v5.10.6；`v5.10.6`：固件新增板载 RGB 灯卡片与 `RGB?`，界面同 v5.10.7；`v5.10.5`：音乐频谱自愈在 pc-agent，界面同 v5.10.4；`v5.10.4`：副屏背光比例；`v5.10.3`：副屏常驻 + 新增主题；`v5.10.2`：界面精简 + 布局修复；`v5.10.1`：修复 v5.10.0 编译失败 + pc-agent 助手开关） | 这些版本界面未单独归档，继续使用当前 `v5.12.0` 界面（按 caps 隐藏旧固件不支持的「终端输出」「收音机 FM」「副屏颜色校准」「板载 RGB 灯」卡片与「副屏背光比例」滑杆；旧固件的 `musicStyles` 由 `INFO?` 返回，下拉列表自动按实际套数显示，兼容 5.x 固件） |
| `v5.8.2` | 5.x（`v5.8.2`：异步天气 + 4 种开机动画风格 + 看门狗 / 重启诊断 / 安全模式 + WiFi 十六进制凭据 + USB 身份） | 同一页面加 `?ui=v5.8.2`，用 iframe 载入冻结的 `pc-tool/archive/v5.8.2/config-tool.html` |
| `v4.0.0` | 4.x（`v4.0.0`：带屏幕、无 WiFi、4 页） | 同一页面加 `?ui=v4.0.0`，用 iframe 载入冻结的 `pc-tool/archive/v4.0.0/config-tool.html` |
| `v3.0.0` | 3.x（`v3.0.0`，无屏幕） | 同一页面加 `?ui=v3.0.0`，用 iframe 载入冻结的 `pc-tool/archive/v3.0.0/config-tool.html` |
| `v2.0-usb` | 2.x（原始 `v2.0-usb`） | 同一页面加 `?ui=v2.0-usb`，用 iframe 载入冻结的 `pc-tool/archive/v2.0-usb/config-tool.html` |

- 切换后地址栏会带上 `?ui=v5.8.2` / `?ui=v4.0.0` / `?ui=v3.0.0` / `?ui=v2.0-usb`，刷新/收藏保持当前界面；切回 `v5.12.0` 会去掉该参数。
  `v5.8.2` 界面兼容 v5.0.0+ 固件（按 `caps` 隐藏 / 禁用旧固件不支持的功能：
  - 无 `boot-styles`（v5.8.1 及更早）：隐藏“开机动画样式”下拉，不发送 `BOOT` 命令；
  - 无 `wifi-hex`（v5.8.1 及更早）：`WIFI` 自动回退到明文 `ssid/pass/city/tz` 字段，并恢复禁止分号的校验；
  - 无 `reset-diag` / `usb-identity`：设备状态区对应项显示 `--`；无 `async-weather`：不显示后台获取状态提示）。
- `v4.0.0` / `v3.0.0` / `v2.0-usb` 归档文件本身没有改动，切换外壳只存在于当前最新版工具中。
- 用旧版界面（如 `v4.0.0`、`v3.0.0`）时会提示“当前界面来自归档，若设备固件是 v5.x 请切换回最新界面”；
  用 `v5.8.2` 界面连接旧固件时，工具会读取 `INFO?` 的固件版本；版本与当前界面不匹配会在页面顶部提示，
  并提供“切换到对应界面”按钮。
- 通过 `git checkout v5.2.0`、`git checkout v5.1.0`、`git checkout v5.0.0`、`git checkout v4.0.0`、`git checkout v3.0.0`、`git checkout v2.0-usb` 或直接打开
  `pc-tool/archive/<版本>/config-tool.html` 仍然可以单独使用旧版工具。
- `pc-agent.py` 只随当前最新版提供（v5.12.0），**没有历史版本**（v5.12.0 新增的终端伴侣 `pc-term.py` 同样只随最新版提供）；它只与 v4.0.0+ 固件通信
  （握手时检查 `INFO?` 的 `protocol>=3` 与 `caps` 含 `display`，旧固件会提示升级并以退出码 2 退出）。
  各版本 `protocol`：v4.0.0 = `3`，v5.0.0 = `4`，v5.1.0 / v5.2.0 = `5`，v5.3.0 / v5.3.1 = `6`，v5.4.0 = `7`，v5.5.0 = `8`，v5.6.0 = `9`，v5.6.1 ~ v5.8.1 = `10`，v5.8.2 = `11`，v5.9.0 ~ v5.9.1 = `12`，v5.9.2 ~ v5.10.12 = `13`，v5.11.0 ~ v5.11.1 = `14`，v5.11.2 = `15`，v5.11.3 = `16`，**v5.12.0 = `17`**；v5 固件保持 v4 命令兼容。`pc-agent.py` v5.8.2 会自动识别固件：
  连接 v4.0.0 固件（`protocol 3`、无 `aqi` 能力位）时 `WEA` 只发 v4 认识的字段（省略 `wind` / `aqi` / `pm25`，
  因为 v4 对未知字段返回 `ERR:unknown field`）；连接 v5.0.0 / v5.1.0 固件时才带上风速 / AQI / PM2.5。

配置工具通过 `INFO?` 读取设备固件版本，并在页面上显示。规则：

- **新网页 + 旧固件**：网页只显示旧固件 `caps` 里声明支持的功能，不会发送旧固件不认识的命令；
  - v5.8.2 界面连接 v5.8.1 及更早固件（无 `boot-styles` / `wifi-hex` / `usb-identity` / `reset-diag` / `async-weather`）时：
    隐藏开机动画样式行、WiFi 凭据自动回退明文、设备诊断与 USB 身份显示 `--`，其余配置照常可用；
  - 连接 v5.2.0 及更早固件（无 `game-hub` / `anim-presets` 能力位）时，隐藏“内置动画”切换行与多游戏状态，保留原游戏页 / GIF 推流功能；
    连接 v5.1.0 / v5.0.0 固件（无 `game-mode` / `enc-dblclick`）时屏幕页选项 5“游戏模式”置灰禁用。
  - 连接 v5.10.5 及更早固件（无 `rgb-led` 能力位）时，“屏幕与动画”页的「板载 RGB 灯」卡片自动隐藏，不会发送 `RGB?` / `RGB ...`；
  - 连接 v5.10.12 及更早固件（无 `radio` 能力位）时，「收音机 FM」卡片自动隐藏、按键动作下拉不显示收音机动作，不会发送 `RADIO?` / `RADIO ...`；连接 v5.10.11 及更早固件（无 `second-tone` 能力位）时「副屏颜色校准」卡片隐藏；
  - 连接 v4.0.0 固件时，“WiFi 与在线数据”卡片自动隐藏，不会发送 `WIFI` / `WIFI?`；
    “屏幕显示”卡片按 v4 范围显示（4 页、页名 `status|pc|weather|anim`、`pages:4`），游戏页选项禁用。
  - 连接 v3 及更早固件时，“屏幕显示”“本地 GIF 推流”与“WiFi 与在线数据”卡片都自动隐藏，
    并且不会发送 `DISP?` / `PC?` / `WEA?` / `WIFI?`。
- **旧网页 + 新固件**：新固件保持对旧版（`v2.0-usb` 起）全部文本命令的兼容，不会报错；
  - v5.8.1 及更早界面连接 v5.8.2 固件时仍可正常使用（`display.pages` 为 8，`protocol 11`；新功能可通过设备端菜单 / `BOOT` / `WIFI *_hex` 等命令使用）；
    如需在网页里切换开机动画风格 / 查看诊断与异步天气状态，请切回 v5.8.2 界面。
  - v5.2.0 及更早界面连接 v5.3.0+ 固件时仍可正常使用；如需在网页里切换内置动画 / 查看多游戏状态，请切回最新界面。
  - v4.0.0 界面连接 v5.x 固件时看不到“WiFi 与在线数据”卡片、网络信息页与游戏模式等新页面，屏幕页只显示 0–3；
    可用 `WIFI` / `DISP` / `DISP?` / `WIFI?` 串口命令直接设置与查看，或切回最新界面。
  - v3 / v2 界面连接 v5 固件时看不到屏幕与 WiFi 设置，其余配置照常可用。
- **配置文件 JSON**（`macropad-config-*.json`）导入时按 `version` 字段判断，高版本配置导入低版本固件会提示未支持项，不会写坏设备。
- **NVS 键与版本独立存放**：core 配置版本 `CONFIG_VERSION = 5` 在 v3 / v4 / v5 之间保持不变；
  - v4.0.0 新增屏幕键：`dispPage`（0–4）/ `dispAuto` / `dispBright`；v5.1.0 的「游戏模式」页**不写入 NVS**，
    进入手柄模式自动显示、离开时回到上次普通页，`dispPage` 始终保存普通页。
  - v5.0.0 新增网络与系统键：`wifiOn` / `wifiSsid` / `wifiPass` / `wxOn` / `wxCity` / `wxLat` / `wxLon` /
    `wxInterval`（5–120，默认 15）/ `tz`（默认 `CST-8`）/ `ledOn` / `bootAnim`；v5.1.0 / v5.2.0 没有新增 NVS 键。
  - v5.3.0 新增 `animPreset`（内置动画 0–4，默认 0 代码雨）与 `gameSel`（游戏中心当前游戏 0=DiRT / 1=欧卡2 / 2=CS2，默认 0）；`CONFIG_VERSION` 保持 5。
  - v5.4.0 ~ v5.8.1 陆续新增 `musicStyle` / `clockStyle` / `clockBeep` / `wxStyle` / `cdSec` / `cdStyle` / `cdAlarm` / `cdAlarmOn` / `clockInfo`（均为追加键）。
  - v5.8.2 新增 `bootStyle`（开机动画风格 0–3，默认 0 经典霓虹）、`bootCount`（启动次数）、`crashStreak`（连续异常重启次数）；移除 `bootAnim`（开机动画固定播放，旧键被忽略）。`CONFIG_VERSION` 保持 5。
  - v5.10.3 新增 `dispPage2`（副屏常驻页面：`-1` 跟随主屏镜像，`0..7` 固定显示对应页面，默认 `-1`）与 `swStyle`（秒表表盘样式，默认 `0` 经典秒表）；均为追加键，`FACTORY` 会清空并回到默认值。
  - v5.10.4 新增 `dispBright2`（副屏背光比例 0–100，默认 `50`，副屏占空比 = 主屏亮度对应占空比 × 该百分比）；追加键，`FACTORY` 会清空并回到默认 50%。
  - v5.10.5 未新增 NVS 键（固件仅版本号更新）；`dispPage2` / `dispBright2` 等全部设置保留。
  - v5.10.6 新增 `rgbMode`（灯效 0–6，默认 `3` 呼吸换色）、`rgbColor`（`0xRRGGBB`，默认 `0x00A8FF`）、`rgbBright`（0–100，默认 `30`）、`rgbMusic`（`0` / `1`，默认 `true`）；均为追加键，`FACTORY` 会清空并回到默认值，旧固件会忽略。
  - v5.10.7 未新增 NVS 键（固件仅版本号更新，修复在 `pc-agent.py`）；`dispPage2` / `dispBright2` / `rgb*` 等全部设置保留。
  - v5.10.8 未新增 NVS 键（仅新增音乐样式 17，`musicStyle` 取值范围扩展到 `0..17`）；全部设置保留。
  - v5.10.9 未新增 NVS 键（仅新增音乐样式 18..22，`musicStyle` 取值范围扩展到 `0..22`）；全部设置保留。
  - v5.10.10 未新增 NVS 键（仅新增时钟表盘 19，`clockStyle` 取值范围扩展到 `0..19`）；全部设置保留。
- v5.10.11 新增 `animSrc`（动画来源偏好：`1` 优先使用离线动图 / `0` 使用内置动画，默认 `1`；追加键，旧固件忽略，`FACTORY` 会清空并回到默认值）；`animPreset` 与已保存的 `/anim/custom.anim` 保留。
- v5.10.12 新增 `dispTone`（副屏 RGB 增益打包：`R | G<<8 | B<<16`，每通道 50–150，默认 `0x646464` = 100/100/100）、`dispRgb2`（副屏红蓝互换 0/1，默认 0）、`dispInv2`（副屏反色 0/1，默认 0）；均为追加键，旧固件忽略，`FACTORY` 会清空并回到默认值。
  - v5.11.0 新增 `radioOn`（电台开关 0/1，默认 `false`）、`radioFreq`（频率 ×10：`875..1080`，默认 `1061` = 106.1MHz 中国之声）、`radioStyle`（主题 0..3，默认 `0` 经典调频）、`radioVol`（电脑端电台音量 0–100，默认 `80`）；均为追加键，旧固件忽略，`FACTORY` 会清空并回到默认值。
  - v5.11.1 未新增 NVS 键（仅收音机页编码器交互：单击切换 调频段 ↔ 调音量，旋转模式不持久化；`radioVol` 沿用 v5.11.0 的键）。
  - v5.11.2 新增 `timeEpoch`（本地时钟：最近保存的 Unix 时间戳秒，uint32；NTP 校准 / 手动 `TIME epoch=` / 每 60 秒 / 重启前写入，启动恢复继续走时，断网也能显示时间）；追加键，旧固件忽略，`FACTORY` 会清空。
  - v5.11.3 新增 `radioRegion`（电台地区序号 0..31，uint8：`0` 北京、`1` 全国、`2..31` 各省 / 自治区 / 直辖市；`RADIO region=..` / 菜单「电台地区」/ 配置工具地区下拉写入，越界回退 0；旧版本无此键时默认 0 = 北京，保持原 14 台北京电台设置；`FACTORY` 会清空）。
  - v5.12.0 未新增 NVS 键（终端缓冲仅 RAM，重启清空；`dispPage` / `dispPage2` 沿用原键，可保存 9 = 终端页；`CONFIG_VERSION` 保持 5）。
  - 旧固件不认识这些键、读取时会忽略，不会因此报错或清空按键配置；再次烧回 v5.x 时设置仍然保留。
  - v5.x 的 `FACTORY` 恢复出厂（`prefs.clear()`）会把这些键连同 WiFi 账号密码 / 在线天气 / 开机动画样式 / LED 开关一起清除并重启
    （`dispPage` 回到第 0 页、亮度 80、不自动轮播；WiFi 需重新配置）。v4 及更早固件的 `FACTORY` 同样基于 `prefs.clear()`，
    也会清掉命名空间内的全部键（包括它不认识的 v5 键）。

## 回滚方法

```bash
# 回到 v5.1.0（双击切页 + 游戏模式 + 共享串口，无 v5.2 卡片 UI / 代码雨）的完整代码
git checkout v5.1.0

# 回到 v5.0.0（WiFi 在线数据 + 5 页屏幕，无双击切页 / 游戏模式）的完整代码
git checkout v5.0.0

# 回到 v4.0.0（带屏幕、离线、4 页）的完整代码
git checkout v4.0.0

# 回到 v3.0.0（无屏幕版）的完整代码
git checkout v3.0.0

# 回到 v2.0-usb 的完整代码
git checkout v2.0-usb

# 或者只烧回旧固件（不切分支）
# 用 Arduino IDE 打开 firmware/archive/v4.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino 直接上传
# 或 firmware/archive/v3.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
# 或 firmware/archive/v2.0-usb/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
```

- 设备内的配置存储在 NVS 里，版本升级会**自动迁移**，不会因为刷了新版而清空按键配置。
- **v5.x 编译要求**：ESP32-S3 3.3.x 开发板包、**LovyanGFX** 库、`PSRAM = OPI PSRAM`（命令行 `PSRAM=opi`），
  以及 **`Partition Scheme = Huge APP (3MB No OTA/1MB SPIFFS)`**（命令行 `PartitionScheme=huge_app`）。
  v5.8.2 固件编译 **1,482,271 字节**（占 3MB 分区的 47%），全局变量 95,660 字节（29%）；
  默认 1.25MB 应用分区上限 1,310,720 字节，会报 `Sketch too big`（约 113%）。
- **从 v5.2.0 回滚到 v5.1.0 / v5.0.0**：`git checkout v5.1.0`（或 `v5.0.0`）后重新烧录对应固件；`CONFIG_VERSION 5` 与 NVS 键完全兼容（v5.1 / v5.2 未新增键）。
  注意 v5.0.0 的 `pc-agent.py` 在部分 ESP32-S3 原生 USB 上需要 DTR=1 才能收到回复（v5.1.0 已修复），v5.2.0 的 pc-agent 可继续配合旧固件使用；
  v5.0.0 / v5.1.0 的配置工具没有“本地 GIF 推流”卡片，可用 v5.2.0 工具（向后兼容）或 pc-agent `--gif`。
- **从 v5.2.0 回滚到 v4.0.0**：直接烧录 `firmware/archive/v4.0.0/.../ESP32-S3-MacroPad.ino`（或 `git checkout v4.0.0`）。
  v4 固件需要安装 **LovyanGFX**（v1.2.28 验证）并在 N16R8 / N8R8 等 8MB Octal PSRAM 模组上选择 `PSRAM = OPI PSRAM`；
  v4 固件约 502KB，默认分区或 Huge APP 分区都能编译。v4 不连 WiFi、不显示在线天气 / 时间、NET 页与游戏模式，
  v5 写入的 WiFi / 系统键会被 v4 忽略但保留；再次烧回 v5.x 后已保存的 WiFi 凭据仍可自动重连。
- **从 v5.2.0 回滚到 v3.0.0 / v2.0-usb**：直接烧录对应归档 `.ino` 即可，不需要 LovyanGFX / PSRAM 设置：
  屏幕会被忽略（旧固件不初始化 TFT，也不占用这些 GPIO），WiFi 也不会启动；`pc-agent.py` 会识别出旧固件并拒绝推流。
  v3 / v2 的按键、映射、自定义快捷键与声音设置会自动迁移，无需重新配置。
- 注意：**回滚到旧固件后**，v3 / v2 不认识 `DISP` / `PC` / `WEA` / `ANIMSTREAM` / `ANIMCLEAR` / `WIFI` 命令，
  v4 不认识 `WIFI` 命令与第 5 / 6 页，v5.0.0 不认识第 6 页游戏模式与编码器双击切页；请把配置工具界面切到对应版本（见上表）。
  旧界面不显示的功能仍可用串口命令在当前固件上设置。
