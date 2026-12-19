# 更新日志

版本号规则：`vMAJOR.MINOR.PATCH`。每个大版本都会同时打 git tag 并归档到 `firmware/archive/` 与 `pc-tool/archive/`，旧的大版本全部保留，详见 [`docs/VERSIONS.md`](docs/VERSIONS.md)。

---

## v2.0-usb — 2026-12-05（原始基线，已冻结）

完全离线的 USB 三模式宏键盘 / 手柄。

- 移除 WiFi / WiFiManager / WebServer / mDNS，配置改走 USB 串口
- USB HID 键盘 + 多媒体键 + 游戏手柄（TinyUSB）
- 3 种模式（宏按键 / 手柄 / 键盘映射）+ 旋转编码器 + 蜂鸣器
- 双击 / 长按、20 组自定义快捷键
- 单文件网页配置工具（Web Serial），MIT 许可

> 本版代码同时保留在 `firmware/archive/v2.0-usb/` 和 `pc-tool/archive/v2.0-usb/`，不会被后续版本覆盖。

---

## v3.0.0 — 2026-12-17（大版本更新）

> 这是把原先拆成数个小版本的改动合并后的**新大版本**：固件与配置工具一起升级。
> 旧版 `v2.0-usb` 原样保留；v3 固件会自动迁移旧版 NVS 配置，升级不清空按键设置。

### 修复（原本会让用户以为“项目有 bug”的问题）

- **编码器的「鼠标滚轮」不再是死选项**：新增 `USBHIDMouse`，滚轮改为原生 HID 输出，Windows / macOS / Linux 都能用，不再依赖仓库里并不存在的“Windows 辅助程序”。
- **新增设备锁定 `LOCK`**：网页连接设备时自动锁定，测试按键时不会真的往电脑里打字或执行 Ctrl+C；解锁后才正常输出 HID。
- **长按动作不再跨模式误触发**：此前在宏模式按住按键、切到键盘映射档后，长按动作仍会触发。
- **按键报文不再被合并**：按下与释放之间由 250µs 改为 5ms，避免 USB 1ms 帧内两个报文中被丢弃，表现为“偶尔漏键 / 按键粘住”。
- **快速连点不再丢事件**：去掉与重武装时间窗冲突的 90ms 重复守卫，改由按键“代号”判断。
- **长按不再响两次**：去掉长按触发时多余的蜂鸣。

### 新增

- **键盘映射模式支持内置动作与自定义快捷键**：原先该模式只能填“修饰键 + 键码”，媒体键和自定义快捷键够不着。现在 `SETMAP` 支持 `action=`，三种模式共用同一套“按键做什么”的模型。
- **键盘映射模式支持双击 / 长按**：与宏模式统一到同一套高级触发引擎。
- **`INFO?` 返回 `proto` 与 `caps`**：网页据此隐藏设备不支持的功能，避免新旧搭配时刷 `ERR`。
- **`MAPS?` 返回每个按键的 `action`**：网页无需再猜。
- **串口行缓冲 256 → 512 字节**：为后续序列宏留出空间。
- **手柄按键可重映射**：每个实体按键都能映射到 0–31 号 HID 手柄按钮
  （A/B/C/X/Y/Z、TL/TR、Select/Start/Mode、L3/R3 等），也可以设为“不映射”。
  默认仍是按键 1–10 → 按钮 1–10，和旧版行为一致。
- **编码器新增 3 种动作**（总数为 10）：
  - `7` 鼠标横向滚动（Shift + 滚轮）
  - `8` 手柄左摇杆左右（点一下自动回中）
  - `9` 手柄十字键左右（点一下自动回中）
- **新命令**：`GMAPS?`、`SETGMAP idx=..;btn=..`、`RESETGMAP`；
  `MACRO?gamepad` 现在同时返回 `btnMap`。
- **`INFO?` 能力位扩展**：`gamepad-map`、`enc-extra`，`encActions` 变为 10。
- **布局总览**：设备页新增 5×2 键位示意图，按当前模式显示每个键的作用；
  设备上报 `BTN_ACTION` 时对应格子会亮，编码器动作也一并显示。
- **预设模板**：办公 / 媒体 / 游戏三套布局，一键写入宏按键、键盘映射、
  手柄按钮和编码器；应用前会二次确认。
- **演示模式**：`config-tool.html?demo=1` 使用本地模拟设备，
  不访问 Web Serial，可完整体验改键、预设、导入导出；页面顶部有提示条和退出按钮。
- **配置分享**：导出 JSON 现在包含手柄映射（`version: 2`），
  发给别人后用“从文件导入配置”即可复现同一套布局。
- **界面版本切换（同一链接）**：在线工具标题下方新增“界面版本”下拉框，
  默认 `v3.0.0` 界面；烧录了 `v2.0-usb` 旧固件时可一键切到对应版本的旧界面
  （地址栏 `?ui=v2.0-usb`，载入冻结的归档页面，支持本地/在线与刷新保持）。
  用 `v3.0.0` 界面连接旧固件时，工具会根据 `INFO?` 返回的固件版本在页面顶部提示不匹配，
  并提供“切换到 v2.0-usb 界面”按钮；旧归档文件保持原样未改动。

- **配置工具界面重做（v3.0.0 体验升级）**：更清晰的顶栏 / 状态总览条 / 标签导航 /
  卡片层级与响应式布局；按键卡片带键帽编号和当前功能预览，未保存的页签会亮起提示点；
  自定义快捷键页改为“表单 + 已保存列表”双栏布局。
- **自定义快捷键可视化键盘选择器**：点“最后一个按键”弹出完整虚拟键盘（功能键区、主键区、
  方向 / 导航键区），支持**直接按下真实键盘组合键自动识别**并同步 Ctrl / Shift / Alt / Win；
  也可以点击虚拟键盘选择或点修饰键切换。Esc 关闭，部分浏览器保留快捷键（如 Ctrl+T）可直接点键盘。
- **自定义快捷键显示优化**：动作下拉里不再出现“自定义 · ”前缀，统一显示为
  `名称 (快捷键)`（例如 `打开浏览器 (Ctrl+T)`）；名称已含同样快捷键时不重复追加。
  保存时会检测重复组合键，已保存列表会统计每个快捷键被绑定到的按键 / 编码器 / 高级触发位置。
- **布局总览增强**：可在“宏按键 / 手柄 / 键盘映射”之间切换预览，并提示设备当前实际模式。
- **键盘映射学习识别改进**：按物理键位（`e.code`）识别字母、数字和符号键，
  带 Shift 的符号组合更准确。
- **macOS 适配**：自动识别 macOS，把修饰键文案显示为 **Command ⌘ / Option ⌥**
  （底层仍是同一组 HID 修饰位，固件无需改动）；虚拟键盘与组合键显示同步切换。
  自定义快捷键页新增“一键创建 ⌘C / ⌘V / ⌘X / ⌘A / ⌘Z / ⌘S”，
  解决内置 Windows 键位动作在 macOS 不适用的问题；⌘T / ⌘W 等保留快捷键会提示改用虚拟键盘。
  固件是标准 USB HID，macOS 免驱；配置网页需 Chrome / Edge（Safari 不支持 Web Serial）。

### 变更

- core 配置版本 4 → 5（新增 `gamepadBtnMap[10]`），v3 / v4 配置自动迁移；升级不再清空配置。
- 配置版本 `CONFIG_VERSION` 拆分为 core / neutral / custom 三个独立版本号。
- 编码器的「屏幕亮度」标记为**暂不支持**（外部显示器无法通过标准 HID 调节亮度），网页中禁用该项，避免“选了没反应”。
- `SAVE` 在非宏模式下传 `btnN=` 会明确返回错误，不再静默忽略。
- 手柄按钮的按下 / 松开按“实际映射到的按钮号”处理；
  按住时修改映射会先松开旧按钮，避免卡键。
- 切换模式、锁定、恢复出厂都会把手柄摇杆 / 十字键回中，并释放全部 32 个按钮位。
- 导入与预设共用同一套写入流程，避免两条路径行为不一致。
- 未保存修改的离开提醒在演示模式下自动关闭；页面标题显示工具版本。

### 已知限制

- 编码器动作 `8` / `9` 的摇杆脉冲固定约 90ms，节奏由编码器决定，不能像真摇杆一样持续推住。
- 「屏幕亮度」仍然只发事件，网页保持禁用。
- 界面目前只有简体中文，多语言（i18n）留待后续版本。
- 预设会覆盖全部配置，页面已提示先导出备份。

---

## v4.0.0 — 2026-12-19（大版本更新：彩色屏幕 + 电脑端伴侣）

> 固件、配置工具与新增的电脑端伴侣 `pc-tool/pc-agent.py` 一起升级。
> 旧版 v2.0-usb / v3.0.0 原样保留；v4 沿用配置版本 5，升级不会清空已有按键设置。

### 新增

- **1.8 寸 ST7735S SPI TFT 彩色屏幕（128×160 模块，横屏 160×128）**
  - 驱动使用 **LovyanGFX v1.2.28**（`Panel_ST7735S` + `Bus_SPI` + `Light_PWM`，SPI2 27MHz DMA），固件仍完全离线、不连 WiFi。
  - 引脚：`SCLK=GPIO39`、`MOSI=GPIO40`、`CS=GPIO41`、`DC=GPIO42`、`RST=GPIO47`、`BLK=GPIO1`（PWM 背光调光，可改 `-1` 并把 BLK 接 3V3），VCC 接 3.3V；已避开 GPIO33–37（Octal PSRAM）、GPIO26–32（Flash）、GPIO19/20（USB）。
  - 4 个页面：
    1. **STATUS 设备状态**：当前模式与锁定状态、运行时间、堆内存 / 最低内存、编码器动作
    2. **PC 电脑状态**：CPU / 内存 / GPU 占用、CPU / GPU 温度、网络上下行、CPU 频率、数据年龄
    3. **WEATHER 天气**：城市、天气描述与图标、当前温度、最低 / 最高温、湿度、数据年龄
    4. **ANIM 动画**：未收到自定义帧时播放内置动画（15 fps）；收到电脑推送的帧后全屏显示自定义动画
  - 未接屏幕或初始化失败时固件仍可正常作为键盘 / 手柄使用（`DISP?` 返回 `present:false`）。
  - 离屏画布 `LGFX_Sprite` 160×128 RGB565（约 40KB）优先分配到 PSRAM，失败时回退内部 RAM，再失败则直接绘制到屏幕。
  - 开机启动画面（splash）：显示 `MACROPAD`、版本号 `V4.0.0`、分辨率与自检进度条。
  - 屏幕微调宏：`TFT_ROTATION=1`、`TFT_INVERT_COLOR=0`、`TFT_RGB_ORDER=0`、`TFT_OFFSET_X=0`、`TFT_OFFSET_Y=0`，用于适配不同批次模块的颜色反相 / 红蓝互换 / 方向 / 偏移。
- **编码器中间按键切页**：短按仍执行原配置动作；按住 ≥650ms 长按切换屏幕页面并上报事件 `DISP:PAGE=n`，长按松手后不会再误触发原短按动作。
- **屏幕设置持久化**：NVS `"macropad"` 命名空间新增 `dispPage` / `dispAuto` / `dispBright`（默认第 0 页 STATUS、亮度 80、不自动轮播）；`FACTORY` 恢复出厂会一并清除并回到默认值。
- **8 秒自动轮播（可选，默认关闭）**：开启后每 8 秒切到下一页；正在二进制推流时暂停；自动切页不写回 NVS。
- **串口命令**
  - `DISP?`：读取屏幕状态（`present/page/pageName/auto/bright/width/height/pages/sprite/psram/pc/weather/anim/stream/frames/dropped`）。
  - `DISP page=0..3|status|pc|weather|anim|next|prev;auto=0|1;bright=0..100`：设置当前页 / 自动轮播 / 亮度（写入 NVS）；未知字段返回 `ERR:unknown field`。
  - `PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..`：写入电脑状态（`cpu`/`mem` 必填）。
  - `WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..`：写入天气（`temp` 必填）。
  - `PC?` / `WEA?`：读回最近一次电脑状态 / 天气 JSON。
  - `ANIMSTREAM`：自动切到 ANIM 页并持久化，回复 `OK` 后进入**二进制推帧模式**；每帧 `[0xA5 0x5A 0x01]` + 160×128×2 = 40960 字节 RGB565 大端像素（逐行，无填充）；`[0xA5 0x5A 0x00]` 结束推流回到文本协议并回复 `OK`（屏幕保持最后一帧）。推流期间超过 3 秒未收到任何字节 → 退出推流并报 `ERR:anim timeout`。
  - `ANIMCLEAR`：清除自定义动画帧回到内置动画。
  - 事件 `DISP:PAGE=n`：长按编码器切页时主动上报（`DISP` 命令与自动轮播不上报）。
  - `INFO?`：`protocol` 升为 `3`，新增 `display` 字段 `{"driver":"ST7735S","width":160,"height":128,"pages":4}`，`caps` 追加 `display` / `pc-stats` / `weather` / `anim-stream`。
- **电脑端伴侣 `pc-tool/pc-agent.py`（Python 3，新增）**
  - 依赖：`pyserial`、`psutil` 必需；`Pillow` 仅在推 GIF / 图片（`--gif`）时需要。
  - 通过现有 USB 串口推送：CPU / 内存 / 网络速率 / CPU 频率（psutil），GPU 占用与温度（`nvidia-smi`，可选），天气（Open-Meteo，免费无 Key，`--city` 或 `--lat/--lon`，可用 `--city-label` 覆盖显示地名），GIF / 静态图片（缩放居中 / 黑边填充到 160×128，1–15 fps，默认 10）。
  - 自动探测串口：ESP32 原生 USB（VID `0x303A`）→ CH340/CP210x → FTDI → 其他 USB 串口；跳过 `COM1` 与蓝牙；也可 `--port COMx` 或环境变量 `MACROPAD_PORT`；`--list-ports` 列出候选端口。
  - 启动握手：`PING`→`PONG` + `INFO?`，要求 `protocol>=3` 且 `caps` 含 `display`，否则提示固件过旧并以退出码 2 退出。
  - 推流 GIF 期间每 `--telemetry-every` 秒（默认 3 秒）暂停推流刷新一次电脑状态；`--interval` 控制状态推送间隔（默认 1.0 秒），`--weather-interval` 控制天气更新间隔（默认 600 秒）。
  - 支持 `--once`（推一轮状态/天气与一遍 GIF 后退出）、`--no-stats`（只推天气 / GIF）、常驻自动重连、`Ctrl+C` 先发结束帧并保留最后一帧。
- **配置工具 v4.0.0（`pc-tool/config-tool.html`）**
  - 设备 / 备份页新增 **“屏幕显示”** 卡片：设置当前页（0–3）、背光亮度滑杆（0–100）、8 秒自动轮播开关；实时显示屏幕是否就绪、当前页、离屏画布 / PSRAM、电脑状态 / 天气 / 自定义动画是否收到、收帧数与丢帧数；监听 `DISP:PAGE=n` 事件同步页面。
  - 连接旧固件（v3 及更早，`INFO?` 无 `display` 能力位）时该卡片自动隐藏，并提示需要 v4.0.0+ 固件。
  - **界面版本** 下拉框：`v4.0.0`（默认，带屏幕）/ `v3.0.0`（归档 iframe `pc-tool/archive/v3.0.0/config-tool.html`）/ `v2.0-usb`（归档 iframe）；地址栏 `?ui=...` 切换，切回 v4 去掉参数。
  - 演示模式（`?demo=1`）升级为 v4：模拟屏幕状态、`DISP?`、`PC`/`WEA` 写入与读取、`ANIMCLEAR`、`DISP:PAGE` 事件，以及 v4 的 `INFO?`（`protocol:3`、`display`、新 `caps`）与 `STATUS?`。

### 变更

- **编译环境要求**：v4 固件必须安装 LovyanGFX 库；N16R8 / N8R8 等 8MB Octal PSRAM 模组在 Arduino IDE 选择 `PSRAM = OPI PSRAM`（命令行 FQBN 选项 `PSRAM=opi`）。README / docs 已补充“2.1 安装 LovyanGFX 图形库”。
- `CONFIG_VERSION` 保持 5，NVS 存储格式不变，仅追加显示相关键；v2/v3 升级到 v4 自动迁入已有配置。
- 固件体积增大（编译约 502KB Flash / 67KB 全局变量，含 LovyanGFX 与屏幕绘制代码）。
- `HELP?` 文本新增屏幕与电脑端命令说明。
- 配置工具版本号 `TOOL_VERSION = 4.0.0`；旧界面版本提示文案改为引用当前最新界面 ID。

### 已知限制

- 自定义动画目前只能由电脑经 USB 推流（需运行 `pc-agent.py --gif ...`）；自定义帧不写入 Flash，断电或重启后回到内置动画。**Phase 2（规划中）**：利用 LittleFS 分区在设备本地存储自定义动画，并通过配置工具网页上传后离线循环播放。
- 电脑状态 / 天气页面在不运行 `pc-agent.py` 时显示等待数据提示；固件本身保持完全离线，不连 WiFi。
- Windows 上 psutil 通常拿不到 CPU 温度（屏幕对应项显示 `--`）；GPU 数据仅支持带 `nvidia-smi` 的 NVIDIA 显卡；天气需要电脑联网访问 Open-Meteo。
- 串口独占：`pc-agent.py` 与配置工具 / Arduino 串口监视器不能同时打开同一个 COM 口。
- 亮度调到 0 时背光 PWM 占空比为 0，屏幕可能完全不可见（可将 `TFT_BL_PIN` 改为 `-1` 并把 BLK 直接接 3V3 固定最亮）。
- 界面目前只有简体中文。

---

## v5.0.0 — 2026-12-19（大版本更新：设备端 WiFi 在线数据 + 中文界面与系统菜单）

> 固件、配置工具与 `pc-tool/pc-agent.py` 一起升级；v4 的 4 页屏幕 / 电脑端伴侣功能全部保留并在此基础上扩展。
> 旧版 v2.0-usb / v3.0.0 / v4.0.0 原样保留（v4.0.0 固件与配置工具已归档）；v5 沿用配置版本 5，升级不会清空已有按键设置。
> **编译要求变更**：除 LovyanGFX 与 `PSRAM=opi` 外，还必须选择 **`Partition Scheme = Huge APP (3MB No OTA/1MB SPIFFS)`**（固件约 1.36MB，默认 1.25MB 应用分区放不下）。

### 新增

- **设备端 WiFi（可选、NVS 持久化、上电自动重连）**
  - WiFi 账号密码由配置工具经 USB 串口写入 NVS `"macropad"` 命名空间（`wifiOn` / `wifiSsid` / `wifiPass`），之后每次上电自动连接，不需要重新配置；不配置 WiFi 时设备照常作为离线键盘 / 手柄使用。
  - 非阻塞连接状态机：单次连接超时 25 秒，失败后每 15 秒自动重试，连接期间掉线 2 秒后重连；`WIFI?` 返回连接状态 / IP / RSSI / 连接 / 失败 / 掉线次数，**永不回传密码**。
  - 仅使用模组内置天线（2.4GHz），不占用额外 GPIO。
- **在线天气 + 空气质量 + NTP 校时**
  - 连接 WiFi 后自动用 `configTzTime()` 校时（`ntp.aliyun.com` / `ntp.tencent.com` / `pool.ntp.org`，POSIX 时区规则默认 `CST-8` 北京时间，可在配置工具修改）。
  - 通过明文 HTTP 访问 Open-Meteo 免费接口（无需 TLS / API Key）：`api.open-meteo.com` 获取当前温度 / 湿度 / 天气代码 / 风速与今日最高最低温，`air-quality-api.open-meteo.com` 获取欧洲 AQI 与 PM2.5，`geocoding-api.open-meteo.com` 按城市名解析经纬度（也可直接填经纬度跳过地理编码）。
  - 默认每 15 分钟刷新一次（`wxInterval` 5–120 分钟可调，`WIFI refresh` / 菜单“立即刷新天气”立即刷新）；失败 30 秒后重试；空气质量单独请求失败只把 AQI / PM2.5 标为 -1，不影响天气主体；二进制推流（`ANIMSTREAM`）期间暂停天气刷新以免阻塞推流。
  - 天气数据来源区分 `wifi`（设备在线获取）与 `pc`（`pc-agent.py` 推送），天气页显示“WiFi 在线”/“电脑推送”，NET 页同时显示时区与本地时间。
- **第 5 页“网络信息（NET）”**：WiFi 状态、SSID、IP 地址、信号强度与质量、NTP 本地时间、天气来源、AQI / PM2.5 与编码器长按提示。
- **全中文 12px 界面**：使用 LovyanGFX 内置 `efontCN_12` 中文字库（约 213KB Flash；ASCII 约 6px、汉字约 12px），所有页面 / 启动画面 / 系统菜单中文化；新增 UTF-8 安全截断 `fitUtf8()`，不会把汉字截成半个。
- **屏幕系统菜单（编码器驱动）**
  - 正常模式下短按编码器仍执行原配置动作；按住 **≥650ms** 打开系统菜单（不再用于直接切页）。菜单内：旋转移动光标 / 调整数值，短按确认，长按返回 / 取消 / 退出；菜单打开期间暂停自动轮播且不产生任何 HID 输出。
  - 12 个菜单项：显示页面、自动轮播、背光亮度、WiFi 开关、在线天气、立即刷新天气、开机动画、按键声音、LED 指示灯、清除自定义动画、恢复出厂设置、退出菜单（6 行滚动窗口）。
  - “显示页面”子页面切换 5 个页面，确认时写入 NVS 并上报事件 `DISP:PAGE=n`（0–4）；“背光亮度”进入编辑模式（旋转 ±5 实时预览，短按保存，长按取消并恢复旧值）；“恢复出厂设置”需在确认框中选择“确定”（默认“取消”）。
  - 菜单操作带中文 toast 反馈；恢复出厂执行 `prefs.clear()` 清除全部 NVS 配置并重启。
- **约 5 秒开机动画**：两颗 LED 节奏 + 18 音蜂鸣器旋律 + 屏幕中文进度条同步（阶段：`LED 指示灯自检` → `蜂鸣器自检` → `加载配置` → `准备就绪`），LED 遵守“LED 指示灯”开关；可在系统菜单把“开机动画”设为关（`bootAnim=false`，关闭后显示“跳过开机动画”），默认开启。
- **串口命令（protocol 4）**
  - `INFO?`：`protocol` 升为 `4`，新增 `"wifi":true`，`display.pages` 改为 `5`，`caps` 追加 `wifi` / `ntp` / `aqi` / `screen-menu` / `utf8`。
  - `WIFI?`：读取 WiFi / 在线天气 / NTP / 开关状态（`enabled/configured/state/ssid/ip/rssi/city/lat/lon/wx/wxInterval/tz/timeSynced/time/weather/source/weatherAge/err/led/bootAnim/connects/failures/disconnects/wxFetches/wxFails`，不含密码）。
  - `WIFI on=0|1;ssid=..[;pass=..];city=..;lat=..;lon=..;wx=0|1;wxinterval=5..120;tz=..;refresh=0|1`：保存并应用配置（写入 NVS）；字段别名 `enabled|wifi`、`password`、`weather`、`interval`；SSID ≤32 / 密码 ≤64 / 城市 ≤32 / 时区 1–40 字节，纬度 -90..90、经度 -180..180，未知字段返回 `ERR:unknown field`。
  - **密码语义**：出现 `pass` 键（即使为空 `pass=`）才更新密码，空密码 = 开放网络；省略 `pass` 保留已保存密码。
  - `WIFI scan`（阻塞约 2–4 秒，按信号强度排序、去重，最多返回 24 个 `{ssid,rssi,enc}`，跳过隐藏网络）、`WIFI connect`（强制重连已保存网络，无 SSID 返回 `ERR:no ssid`）、`WIFI refresh`（立即刷新在线天气）、`WIFI reset`（清除已保存 SSID / 密码并关闭射频）。
  - `DISP?` 新增 `wifi` / `wx` / `menu` / `tz` / `time` 字段，`pages` 为 5；`WEA?` 新增 `wind` / `aqi` / `pm25` / `source`；`WEA` 新增可选 `wind`（-1..300）、`aqi`（-1..500）、`pm25`（-1..2000）与 `source=pc`（`pc-agent.py` 推送会覆盖在线天气，直到下一次 WiFi 刷新）。
  - `DISP page=0..4|status|pc|weather|anim|net|next|prev;auto=0|1;bright=0..100`（`bright` / `brightness`）。
- **配置工具 v5.0.0（`pc-tool/config-tool.html`）**
  - “设备 / 备份”页“屏幕显示”卡片支持 5 页（新增第 4 页网络信息），显示 WiFi / NTP / 菜单状态；“WiFi 与在线数据”卡片：SSID、扫描附近 WiFi、密码（含“清除密码（开放网络 / 不再使用已保存密码）”勾选）、城市标签、纬度 / 经度、刷新间隔、时区、WiFi 总开关、在线天气开关、“保存并应用 WiFi”“重新连接”“立即刷新天气”“清除 WiFi 配置”，以及连接状态 / IP / RSSI / 时间同步 / 天气来源 / 错误信息。
  - 校验与防误操作：SSID / 密码 / 城市 / 时区拒绝 `;` 与回车换行并限制字节长度；经纬度必须成对填写并校验范围；刷新间隔 5–120 的整数；已保存过网络且 SSID 改变但未填密码、也未勾选清除密码时拒绝提交并提示（避免误把空密码发给新网络）；未配置过或勾选清除时发送 `pass=`，同 SSID 且留空则省略 `pass` 保留已保存密码。
  - **界面版本** 下拉框：`v5.0.0`（默认）/ `v4.0.0`（归档 iframe `pc-tool/archive/v4.0.0/config-tool.html`）/ `v3.0.0` / `v2.0-usb`；地址栏 `?ui=...` 切换，切回 v5 去掉参数。
  - 连接旧固件时自动隐藏不支持的功能：v4.0.0 固件隐藏“WiFi 与在线数据”卡片、屏幕卡片按 4 页显示；v3 及更早隐藏两张卡片并且不发送 `WIFI?` / `DISP?` 等命令。
  - 演示模式升级为 v5（`5.0.0-demo`）：模拟 `WIFI?`、`WIFI scan`、`WIFI connect/reset/refresh`、`WIFI ...` 校验、扩展 `WEA?` / `WEA`、5 页 `DISP` 与 v5 `INFO?`。
  - 每 5 秒轮询（表单有未保存修改时暂停刷新 WiFi 卡片，避免覆盖正在填写的内容）；`WIFI refresh` 后不立即发 `WIFI?`，避免阻塞期间超时。
- **电脑端伴侣 `pc-tool/pc-agent.py` v5.0.0**
  - 天气追加风速与空气质量：Open-Meteo 预报增加 `wind_speed_10m`，并单独请求空气质量接口（`european_aqi` / `pm2_5`，失败时这两项为 -1，不影响天气主体）；`WEA` 行追加 `;wind=..;aqi=..;pm25=..`，控制台摘要同步显示。
  - 自动适配固件版本：连接 v4.0.0 固件（`protocol 3` / 无 `aqi` 能力位）时 `WEA` 只发 v4 认识的字段（省略 `wind` / `aqi` / `pm25`，否则 v4 返回 `ERR:unknown field`）。
  - `--version` 显示 `pc-agent.py 5.0.0`；仍支持 v4.0.0+ 固件（`protocol>=3` 且含 `display` 能力位），v5.0.0 固件为 `protocol 4`。
- **归档**：发布前已把 v4.0.0 固件与配置工具原样归档到 `firmware/archive/v4.0.0/` 与 `pc-tool/archive/v4.0.0/`（SHA256 校验一致）。

### 变更

- 固件版本号 `FW_VERSION "5.0.0"`、构建日期 `2026-12-19`、`FW_PROTOCOL 4`；`CONFIG_VERSION` 保持 5，NVS 仅追加网络 / 系统相关键。
- 编码器中间按键长按行为变更：v4 为“长按切页并上报 `DISP:PAGE`”，v5 改为“长按打开屏幕系统菜单”；页面切换移入菜单“显示页面”，`DISP:PAGE=n` 仅在菜单确认切换页面时上报（`DISP` 命令与自动轮播仍不上报）。
- 天气页扩展显示风速、湿度、最高 / 最低温、AQI 等级与 PM2.5、数据来源；电脑状态页保持原字段并中文化。
- `HELP?` 文本追加 `WIFI?` 与 `WIFI ...` 命令说明。
- **编译要求与体积**：LovyanGFX + `PSRAM=opi` + `PartitionScheme=huge_app`。v5 编译结果：Flash **1,363,879 字节（43%）** / 全局变量 91,660 字节（27%）（3MB 应用分区）；默认 1.25MB 分区上限 1,310,720 字节，编译会溢出（约 104%）并报 `Sketch too big`。
- 串口启动横幅更新为 `ESP32-S3 MacroPad ready (USB HID + WiFi)`，并打印协议、WiFi 状态与屏幕提示；启动画面更新为 `ESP32-S3 宏键盘` / `V5.0.0`。
- 文档（README、`docs/usage.zh-CN.md`、`docs/wiring.zh-CN.md`、`docs/VERSIONS.md`）全面更新为 v5.0.0。

### 已知限制

- WiFi 仅支持 **2.4GHz**；不支持 5GHz-only 网络与企业级认证（802.1X）；SSID 最长 32 字节、密码最长 64 字节。
- 在线天气 / 空气质量走 **明文 HTTP** 访问 Open-Meteo，不校验 TLS（不传输账号密码；WiFi 密码只保存在设备 NVS 中）。
- 天气刷新在主循环内同步执行，最多依次阻塞约 3 个 HTTP 请求（地理编码 + 天气 + 空气质量，超时 6s / 6s / 5s）；期间按键扫描与串口会有短暂延迟；二进制推流期间跳过天气刷新。`WIFI scan` 阻塞约 2–4 秒。
- 电脑端 `pc-agent.py --city/--lat/--lon` 推送的 `WEA` 会把天气来源改为 `pc` 并覆盖在线天气显示，直到下一次设备端 WiFi 天气刷新（按间隔或“立即刷新天气”/`WIFI refresh`）。
- 配置工具填写 WiFi 时密码只写不读（`WIFI?` 不返回密码）；再次修改网络若留空密码且未勾选“清除密码”则保留旧密码。
- 自定义动画帧仍只保存在内存中，断电或重启后回到内置动画（Phase 2 规划中）。
- Windows 上 psutil 通常拿不到 CPU 温度（屏幕对应项显示 `--`）；GPU 数据仅支持带 `nvidia-smi` 的 NVIDIA 显卡。
- 串口独占：`pc-agent.py` 与配置工具 / Arduino 串口监视器不能同时打开同一个 COM 口。
- 亮度调到 0 时背光 PWM 占空比为 0，屏幕可能完全不可见（可将 `TFT_BL_PIN` 改为 `-1` 并把 BLK 直接接 3V3 固定最亮）。
- 界面目前只有简体中文。

---

## v5.1.0 — 2026-12-19（编码器双击切页 + 手柄模式游戏仪表 + pc-agent 共享串口 / 开机自启）

> 同大版本内的功能更新：固件、配置工具与 `pc-agent.py` 一起升级到 v5.1.0。
> 旧版 v4.0.0 / v3.0.0 / v2.0-usb 归档保持不变，v5.0.0 由 git tag `v5.0.0` 保留；`CONFIG_VERSION` 仍为 5，不新增 NVS 键，升级不清空配置。
> 编译仍要求 LovyanGFX + `PSRAM=opi` + `PartitionScheme=huge_app`。

### 新增

- **编码器双击切换显示页面（常态）**
  - 两次短按间隔 ≤ 0.32 秒（`ENC_SW_DOUBLE_CLICK_MS = 320`）判定为双击：切到下一个可用页面，写入 NVS 并主动上报事件 `DISP:PAGE=n`（手柄模式 n 可为 0–5，其他模式 0–4）；双击带 1900Hz / 30ms 提示音。
  - 长按 ≥ 0.65 秒仍打开屏幕系统菜单（优先于单击 / 双击）；单击执行原配置动作改为在双击窗口（约 0.32 秒）结束后执行；菜单内短按 / 长按立即响应，不做双击判定。
- **第 6 页「游戏模式」（仅手柄模式，DiRT Rally 2.0 UDP 遥测仪表）**
  - 模式开关拨到 GAMEPAD 时屏幕自动显示游戏模式页（不写入 NVS）；离开手柄模式时回到上次普通页；其他模式下菜单“显示页面”/ `DISP page=next|prev` / 自动轮播都会跳过游戏页，`DISP page=game`（或 `page=5`）返回 `ERR:game only in gamepad`。
  - 手柄模式下仍可用编码器双击 / 系统菜单切换到其他页面并切回游戏模式。
  - 监听 **DiRT Rally 2.0 UDP 遥测**（端口 `20778`，WiFi 已连接时由 `gameTick()` 非阻塞接收，数据结构与桌面项目「尘埃拉力显示档位和速度」一致，包长 ≥ 60 字节）：
    - **等待游戏启动动画**：2.5D 透视公路（星空、滚动车道虚线、红白护栏）+ 固定在屏幕下方的宽体赛车车尾（带引擎震动）+ “等待游戏启动…” / `UDP 20778`；WiFi 未连接时显示“WiFi 未连接 / 无法接收游戏数据”。
    - **仪表盘**：顶部 RPM 条（`rpm * 10` 映射 0–8000，绿 / 黄 >5500 / 红 >7000）、大字档位（`<0` 显示 `R`，`0` 显示 `N`，正数直出）、大字时速（`speed * 3.6` km/h，上限 999）、底部刹车（红）与油门（绿）条。
    - **切换 / 换档效果**：超过 2.5 秒没有遥测包自动回到等待动画；数据恢复时以 420ms 黑色幕布从左到右擦除 + 青色扫描线划入仪表盘（期间 RPM 条从 0 扫到当前值）；档位变化时档位文字短暂变黄约 160ms。
    - 停留在游戏模式页时跳过会阻塞主循环的在线天气 HTTP 刷新，保证游戏仪表刷新流畅（约 25 fps 重绘）。
  - 无需额外接线：复用设备端 WiFi（2.4GHz）与现有 TFT；在游戏侧把 UDP 遥测目标设为「设备 IP:20778」。
- **`pc-agent.py` v5.1.0：共享串口与日志**
  - `--yield-port`：每次推送后关闭串口并休眠到下次推送，配置工具可以随时连接设备；配置工具占用串口期间本脚本自动等待（提示每 10 秒最多一次），断开后自动恢复推送。不能与 `--gif` 同时使用（推流需持续占用串口）。
  - `--log-file PATH`：日志追加写入 UTF-8 文件（启动时超过 2MB 自动轮换为 `.old`），适配 `pythonw.exe` 无控制台隐藏运行。
  - 修复：ESP32-S3 原生 USB（TinyUSB CDC）只有主机 DTR=1 时固件才会发送串口回复；`open_serial()` 仅对原生 USB（VID `0x303A`）置 `DTR=True`，CH340 / CP2102 等 UART 桥仍保持 `DTR/RTS=False` 避免自动复位。
- **开机自启脚本 `pc-tool/install-autostart.ps1`**
  - 一键把 `pc-agent.py` 复制到 `%LOCALAPPDATA%\ESP32-S3-MacroPad\`，在“启动”文件夹生成 `MacroPadPC-Agent.vbs`（`pythonw.exe` 隐藏运行，默认 `--yield-port --log-file pc-agent.log`），并立即启动。
  - 参数：`-Exclusive`（不加 `--yield-port`，独占串口）、`-Remove`（停止并移除自启）、`-Interval 1.0`、`-NoStart`。日志位于 `%LOCALAPPDATA%\ESP32-S3-MacroPad\pc-agent.log`。
- **串口协议（protocol 5）**
  - `INFO?`：`protocol` 升为 `5`，`display.pages` 改为 `6`，`caps` 追加 `game-mode` / `enc-dblclick`。
  - `DISP?`：`pages` 为 `6`，`pageName` 新增 `game`，新增 `game` 字段（当前是否收到游戏遥测）。
  - `DISP page=0..5|status|pc|weather|anim|net|game|next|prev;auto=0|1;bright=0..100`：`game` / `5` 仅手柄模式可用（其他模式 `ERR:game only in gamepad`）；`next`/`prev` 自动跳过不可用页；`game` 页不写入 NVS `dispPage`。
  - `DISP:PAGE=n` 在编码器双击切页时也会上报（手柄模式 `n` 可为 5）。
- **配置工具 v5.1.0（`pc-tool/config-tool.html`）**
  - 工具版本 / 默认界面版本升为 `v5.1.0`（`界面版本` 下拉：`v5.1.0` 默认 / `v4.0.0` / `v3.0.0` / `v2.0-usb`）；演示模式升级为 `5.1.0-demo`（`protocol 5`、6 页、新 caps；在演示中选择游戏页会模拟进入手柄模式）。
  - “屏幕显示”卡片新增第 5 页「游戏模式」选项：旧固件（无 `game-mode`）自动置灰；真实设备当前不是手柄模式时拒绝应用并提示；状态行显示“游戏遥测：已收到 / 等待游戏启动动画”；监听 `DISP:PAGE=0..5`。
  - 编码器说明更新为：双击切页、长按菜单、短按执行原动作（延后约 0.3 秒）。

### 变更

- 固件 `FW_VERSION "5.1.0"`、`FW_BUILD "2026-12-19"`、`FW_PROTOCOL 5`；编译体积约 1,375,475 字节（43%）+ 92,796 字节全局变量（28%）（Huge APP 3MB 分区）。
- `DISP?` 的 `pages` 在非手柄模式仍返回 6（总页数），普通页面页码显示为 `n/6`。
- `pageTitleCn()` 新增 `游戏模式`；状态页 / 网络信息页底部提示改为“双击切页 长按菜单”；内置动画页页码改为动态 `4/6`。
- 修复 v5.0.0 的 `pc-agent.py` 在 ESP32-S3 原生 USB（TinyUSB CDC）上因 DTR=0 导致设备收不到回复 / 连接超时的问题（`open_serial()` 对 VID `0x303A` 置 `DTR=True`）。
- 文档（README、`docs/usage.zh-CN.md`、`docs/wiring.zh-CN.md`、`docs/VERSIONS.md`）更新到 v5.1.0。

### 已知限制

- 游戏模式目前只适配 **DiRT Rally 2.0 UDP 遥测（端口 20778，原始结构）**，仅使用其中的速度 / 档位 / RPM / 油门 / 刹车字段；不解析其他游戏或其它遥测格式。
- 设备与运行遥测发送端的电脑必须在同一局域网且设备 WiFi 已连接；跨网段 / 客户端隔离（AP Isolation）会收不到 UDP 包。
- 编码器单击配置动作因双击判定会延后约 0.32 秒执行；两次短按间隔超过 0.32 秒会被当作两次独立单击。
- 游戏模式页只在手柄模式下存在；自动轮播开启时在手柄模式也会轮播到其他页面（可用菜单“自动轮播”关闭）。
- `pc-agent.py --yield-port` 每次推送需要重新连接 / 握手，不能与 `--gif` 推流同时使用；配置工具占用串口期间 PC 状态页停止更新（配置工具断开后自动恢复）。
- 开机自启脚本为当前用户级（启动文件夹 + VBS 隐藏运行），依赖安装时找到的 `pythonw.exe` 与 `pyserial` / `psutil`；移动 Python 或重装依赖后需重新运行脚本。
- 其余继承 v5.0.0：WiFi 仅 2.4GHz、在线天气明文 HTTP、自定义 GIF 不持久化、除 `--yield-port` 共享模式外串口同一时间只允许一个独占程序、Windows psutil CPU 温度限制等。

---

## v5.2.0 — 2026-12-19（全屏 UI 重设计 + 代码雨内置动画 + 40MHz 流畅动画 + 在线工具直接推 GIF + 模式采样加固）

> 同大版本内的体验更新：固件、配置工具与 `pc-agent.py` 版本号一起升到 v5.2.0；`FW_PROTOCOL` 保持 5（未改串口线协议，仅 `STATUS?` 追加诊断字段）。`CONFIG_VERSION` 仍为 5，未新增 NVS 键。

### 新增

- **屏幕 UI 全面重设计（深色霓虹卡片风）**
  - 全屏深蓝渐变背景（16 条色带）；统一的圆角卡片 / 主题色竖条卡片 / 圆角渐变进度条 / 药丸页码与底部提示。
  - 顶栏改为深色顶栏 + 左侧主题色图标徽章 + 底部渐隐彩线 + 右侧页码胶囊（`n/6`）。
  - 设备状态页：5×2 立体键帽（按下时黄色点亮 + 高光）、编码器动作卡片、三行运行信息卡片（运行时间 / 内存、本地时间 / 锁定、WiFi 状态 / 在线天气）。
  - 电脑状态页：CPU / 内存 / 显卡三张统计卡片（大字百分比 + 圆角渐变条）+ 温度 / 网速 / 频率与更新时间信息卡；无数据时显示显示器呼吸图标卡片。
  - 天气页：天空蓝主卡片（大号温度 + 天气图标圆形衬底 + AQI 等级胶囊）、描述 / 湿度 / 今日温度范围与风速卡片；无数据时显示云朵呼吸卡片与 WiFi 状态。
  - 网络信息页：WiFi 状态 / 信号 / 名称 / IP 卡片 + 时间 / 天气来源 / 空气质量卡片。
  - 启动画面：渐变背景 + 霓虹顶/底线 + 品牌卡片（徽标 / 版本胶囊）+ 药丸状态栏 + 圆角渐变进度条。
  - 系统菜单：圆角渐变背景、选中行发光描边 + 主题色竖条、页面选择卡片带每页主题色圆点、亮度编辑大数字卡片 + 渐变滑条、恢复出厂确认框警告图标 + 双按钮卡片。
  - 游戏模式：HUD 状态胶囊（`UDP 20778 READY` / `NO WIFI CONNECTION`）、夜空渐变 + 地平线霓虹光带 + 路面霓虹边线；仪表盘改为 RPM 圆角条（带 5500 / 7000 刻度）+ 档位 / 时速 / 刹车 / 油门圆角卡片，换档时档位卡片边框与文字一起闪烁。
- **更流畅的动画**
  - ST7735S SPI 写时钟 **27MHz → 40MHz**（新增宏 `TFT_SPI_WRITE_HZ`，默认 `40000000`；个别模块线太长出现花屏时可改回 `27000000`），整屏 40KB 推送从约 12ms 降到约 8ms。
  - 内置动画帧率 15 → **30 fps**；游戏模式页重绘 25 → **30 fps**（33ms）。
- **内置动画改为“黑客代码雨 01”**
  - 20 列 × 13 行 `0/1` 字符按各自速度（9–23 行/秒）与拖尾长度（5–12 行）快速下落，带近白亮绿头部 / 亮绿次行 / 渐暗绿色拖尾；字符随列相位缓慢变化；深色代码雨背景 + 绿色主题顶栏。
- **配置工具 v5.2.0：动画页直接读取本地 GIF / 图片推流（无需 pc-agent.py）**
  - “设备 / 备份”页新增 **“动画页 · 本地 GIF / 图片推流”** 卡片：选择本地 GIF / PNG / JPG / WebP、设置 1–15 fps、点击“开始推流到动画页 / 停止推流”。
  - 浏览器使用 WebCodecs `ImageDecoder` 在页面内解码 GIF 各帧（最多取前 160 帧），等比缩放居中并黑边填充到 160×128，转换 RGB565 大端像素，直接通过现有 `ANIMSTREAM` 二进制协议（`[A5 5A 01] + 40960 字节/帧`，结束 `[A5 5A 00]`）经 USB 串口推送到设备。
  - 推流期间自动暂停配置工具轮询并阻止其他文本命令；点“停止推流”或“断开设备”会先发结束帧并等待设备 `OK`；演示模式（`?demo=1`）可解析本地 GIF 并模拟推流用于预览；连接无 `anim-stream` 能力位的旧固件时该卡片自动隐藏。
  - 自定义帧仍只保存在设备内存，重启后回到代码雨内置动画；系统菜单“清除自定义动画”可立即恢复。
- **模式开关诊断与加固**
  - `readModeFromPins()` 每次采样连续读取 3 次取多数（每次间隔 40µs），降低触点抖动 / 长线干扰造成的偶发误判。
  - `STATUS?` 新增 `pin8` / `pin9` 字段：模式开关两脚原始电平（`0` = 被开关拉到 GND / 对应档位激活，`1` = 内部上拉释放）。正常值：宏模式 `pin8=0,pin9=1`；键盘映射 `pin8=1,pin9=1`；手柄模式 `pin8=1,pin9=0`。
- **配置工具界面版本 / 演示模式**：默认 `v5.2.0`（标签含代码雨），演示模式 `5.2.0-demo`（`protocol 5`），`STATUS?` 演示带 `pin8`/`pin9`。

### 变更

- 固件 `FW_VERSION "5.2.0"`、`FW_BUILD "2026-12-19"`、`FW_PROTOCOL 5`；编译体积约 1,378,427 字节（43%）+ 92,796 字节全局变量（28%）（Huge APP 3MB 分区）。
- `pc-agent.py` / `config-tool.html` 版本号升到 v5.2.0；`pc-agent.py --version` 显示 `pc-agent.py 5.2.0`（功能与 v5.1.0 相同：`--yield-port`、`--log-file`、DTR 修复、v4 `WEA` 字段适配）。
- 文档（README、`docs/usage.zh-CN.md`、`docs/wiring.zh-CN.md`、`docs/VERSIONS.md`）更新到 v5.2.0。

### 已知限制

- 在线工具解析 GIF 依赖 Chrome / Edge 的 WebCodecs `ImageDecoder`；单个动画最多取前 160 帧（约 6.5MB 内存），超出部分提示截断；帧间隔按用户设置的 fps 固定，未逐帧采用 GIF 原始时长。
- 在线工具推流期间串口被该标签页独占，其他命令 / 轮询暂停；请保持标签页在前台（后台标签计时器可能被浏览器节流，超过 3 秒无字节设备会报 `ERR:anim timeout` 并退出推流）。
- 自定义 GIF 帧只在内存中，重启后回到“黑客代码雨 01”内置动画；离线保存多套动画仍未实现。
- TFT 写时钟 40MHz 对少数超长杜邦线 / 劣质模块可能出现花屏，可在固件开头把 `TFT_SPI_WRITE_HZ` 改回 `27000000`。
- 模式切换若在 `STATUS?` 中看到 `pin9` 始终为 `1`（手柄档位不拉低），说明是开关 / 接线 / GPIO9 硬件问题而非固件误判，请检查模式开关公共端是否接 GND、GPIO9 是否接对。

---

## v5.3.0 — 2026-12-19（欧卡2 + CS2 游戏中心 + 5 个内置动画 + 动画图片色彩修复 + 文件限制）

> 固件、配置工具与 `pc-agent.py` 版本号一起升到 v5.3.0；`FW_PROTOCOL` 升到 6（新增 `ANIM preset=`、`DISP ...;game=`，`INFO?`/`DISP?` 追加多游戏与内置动画字段）。`CONFIG_VERSION` 仍为 5；新增 NVS 键 `animPreset`、`gameSel`。

### 新增

- **游戏中心（第 6 页，手柄模式）**：在原有 DiRT Rally 2.0 基础上新增 **欧卡2（Euro Truck Simulator 2）** 与 **CS2（Counter-Strike 2）**。
  - 手柄模式下自动进入游戏页；**页内双击编码器**在 `DiRT Rally 2.0 → 欧卡2 → CS2` 之间切换当前游戏（写入 NVS `gameSel` 并上报 `GAME:SEL=n`）；
  - **页内长按编码器**退出游戏页，自动回到最近一次普通页（`lastNormalPage`，上报 `DISP:PAGE=n`），不会打开系统菜单；
  - 普通页上的双击切页 / 长按菜单 / 单击配置动作保持不变。
  - 欧卡2 仪表：车速大字 + 档位胶囊 + 定速 `CC`、RPM 圆角条、油量百分比与进度条、限速、定速、导航剩余距离/时间、疲劳休息倒计时；等待界面为夜间高速 + 厢式货车尾部双闪动画。
  - CS2 面板：CT/T 比分与回合计时（炸弹安放 / 拆弹时闪红并显示炸弹倒计时）、大号生命 + 护甲、当前武器 + 弹夹/备弹、击杀/死亡/助攻/金钱、拆弹器与 C4 状态；等待界面为雷达扫描 + 准星动画。
  - 设备新增 WiFi UDP 端口 `20779` 接收 `pc-agent.py` 转发的小端紧凑遥测包（magic `MP`，type 1=ETS2 48 字节 / type 2=CS2 36 字节，带 active 心跳），仅在 WiFi 已连接时监听。
- **`pc-agent.py` v5.3.0 后台游戏遥测桥（默认开启，`--no-game-bridge` 关闭）**：
  - ETS2：读取游戏目录 `ets2-telemetry-server.dll` 创建的共享内存 `Local\Ets2TelemetryServer`（检测 `eurotrucks2.exe` 进程），每 0.1s 通过 UDP 20779 发送车速 / 档位 / RPM / 油量 / 导航 / 定速 / 休息时间；`pc-agent.py` 通过串口 `WIFI?` 自动获取设备当前 IP，也支持 `--game-udp-ip` / 环境变量 `MACROPAD_IP`。
  - CS2：内置本机 HTTP GSI 服务（默认 `127.0.0.1:3052`），自动向所有 Steam 库中的 `Counter-Strike Global Offensive/game/csgo/cfg/` 写入 `gamestate_integration_macropad.cfg`（token `MACROPAD_GSI`）；解析 `map/round/phase_countdowns/bomb/player.state/player.weapons/player.match_stats` 后 3Hz 发送；超过 8 秒无 GSI 自动标记为未连接。
  - 游戏遥测桥是独立守护线程，即使串口被配置工具占用 / `--yield-port` 正在等待也能继续通过 WiFi 发送；不占用 HID；串口连接后自动刷新设备 IP。
  - 图片限制同步到 `--gif` 与在线工具：静态图片 ≤ 1MB、≤ 1000×1000 像素面积；GIF ≤ 4MB、≤ 1000×1000、最多 160 帧。
- **内置动画扩展为 5 个**（`ANIM preset=0..4|next|prev`，系统菜单新增“内置动画”循环切换，配置工具新增内置动画选择 + “应用内置动画”按钮；自定义帧仍优先，选择内置动画会清除自定义帧）：
  - `0` 黑客代码雨 01（原有）；
  - `1` **代码编译 02**：终端逐行打字滚动编译日志（`gcc -O2 -Wall`、`warn` 黄色警告、`[ OK ] build finished` 绿色）、进度条与百分比、成功后闪烁“编译成功”；
  - `2` 霓虹波形 03：示波器网格 + 双频正弦波 + 扫描光带；
  - `3` 星际穿越 04：74 颗星从中心加速飞行 + 拖尾光线 + 星云带；
  - `4` 霓虹弹球 05：6 颗彩色霓虹球带残影弹跳。
- **配置工具 v5.3.0**：内置动画选择器；静态图片只推 1 帧并保持显示（按钮变“显示图片到动画页”，不再循环推流）；文件解析前校验大小 / 尺寸 / 帧数并给出明确拒绝提示；`DISP?` 状态显示当前游戏、各游戏遥测状态、内置动画名；编码器 / 游戏中心说明更新。
- **协议升级为 `FW_PROTOCOL 6`**：`INFO?` 增加 `caps: game-hub / game-ets2 / game-cs2 / anim-presets`、`games[]`、`animPresets[]`；`DISP?` 增加 `gameSel/gameName/gameDirt/gameEts2/gameCs2/animPreset/animName`；`DISP ...;game=dirt|ets2|cs2|next|0..2`；新增 `ANIM preset=<0..4|next|prev>`。

### 修复

- **自定义图片 / GIF 颜色错乱（v5.2 回归）**：`displayPushAnimFrame()` 原先使用 `tft.setSwapBytes(true)`，而电脑端发送的已经是 ST7735S 需要的大端 RGB565 字节流，`setSwapBytes(true)` 再次交换高低字节导致整张图片偏色 / 花屏。v5.3 改为 `setSwapBytes(false)` 原样推送；静态图片 1:1（160×128 时不再重采样）正确显示。
- 静态图片不再按 GIF 方式循环推帧；只发送 1 帧后自动结束二进制流并保持显示。
- 修复 v5.2 在线工具中大图片 / 大 GIF 无大小限制可能导致浏览器卡顿或设备内存风险的问题：静态图片 > 1MB、任意图片尺寸 > 1000×1000（总面积 > 1,000,000）、GIF > 4MB 或超过 160 帧直接拒绝解析。
- `pc-agent.py --yield-port` 的 `WIFI?` IP 刷新与游戏桥线程异常均做兜底，避免配置工具释放串口的瞬间退出；`--log-file` 仍记录未捕获异常堆栈。

### 变更

- 固件 `FW_VERSION "5.3.0"`、`FW_BUILD "2026-12-19"`、`FW_PROTOCOL 6`；编译体积约 1,391,435 字节（44%）+ 93,108 字节全局变量（28%）（Huge APP 3MB 分区）。
- `pc-agent.py` / `config-tool.html` 版本号升到 v5.3.0；`pc-agent.py --version` 显示 `pc-agent.py 5.3.0`；演示模式 `5.3.0-demo`（`protocol 6`）。
- 文档（README、`docs/usage.zh-CN.md`、`docs/wiring.zh-CN.md`、`docs/VERSIONS.md`）更新到 v5.3.0。

### 已知限制

- ETS2 遥测依赖游戏目录已安装的 SCS 遥测插件（本机已有 `ets2-telemetry-server.dll` / `SHETS2Telemetry_x64.dll`）；若插件未安装或被游戏更新覆盖，需要重新安装对应 DLL；游戏内必须进入驾驶（或至少载入存档）后共享内存 `timeAbsolute` 才非 0。
- CS2 GSI 需要重启游戏后读取 `gamestate_integration_macropad.cfg`；CS2 主菜单 / 未进入对局时 player 状态缺失，设备显示等待动画；比分取 `map.team_ct/team_t.score`，不同模式可能不提供比分则显示 0。
- ETS2 / CS2 遥测走设备 WiFi UDP 20779；设备 WiFi 未连接时只能显示等待界面。设备 IP 变化后凭 `pc-agent.py` 串口自动刷新或 `--game-udp-ip` 指定。
- 内置动画预设与游戏选择保存在 NVS；自定义图片帧仍只保存在内存，重启回到所选内置动画。
- 设备端未实现 HTTP 服务器（按要求），所有 PC 侧数据均由 `pc-agent.py` 或游戏 UDP 主动推送。

---

## v5.3.1 — 2026-12-19（红蓝通道修正）

### 修复

- **上传图片 / GIF 及界面红蓝通道互换**：v5.3.0 修复了 RGB565 字节序后，8 色测试图确认红色显示为蓝色、黄色显示为青色（典型 R/B 互换）。原因是本批 ST7735S 模块需要 MADCTL RGB 顺序：固件 `TFT_RGB_ORDER` 由 `0`（MAD_BGR）改为 `1`（MAD_RGB）。修复后：
  - 上传的静态图片与 GIF 色彩恢复正常（与配置工具 / `pc-agent.py` 的 RGB565 数据一致）；
  - 界面主题色也恢复设计值（深蓝背景 + 青色 / 绿色 / 黄色点缀）。
- 配置工具与 `pc-agent.py` 升为 v5.3.1，演示模式 `5.3.1-demo`，协议保持 6。
- 若其他批次模块颜色相反，可在固件开头把 `TFT_RGB_ORDER` 在 `0` / `1` 之间切换。

---

## v5.4.0 — 2026-12-19（音乐模式 + 时钟模式 + 全新开机动画 + GIF 流畅度 / 帧数限制 + 编码器锁定修复）

> 固件、配置工具、`pc-agent.py` 升到 v5.4.0；`FW_PROTOCOL` 升到 **7**（新增 `CLOCK` / `CLOCK?`，`DISP?` 追加音乐 / 时钟字段，页面总数 8）；`CONFIG_VERSION` 仍为 5，新增 NVS 键 `clockStyle` / `clockBeep` / `cdMin`。

### 新增

- **第 7 页：音乐模式（`DPAGE_MUSIC = 6`）**
  - `pc-agent.py` 后台音乐桥：通过 Windows SMTC（`winsdk`）读取当前媒体会话的歌名 / 歌手 / 播放状态 / 进度；按“歌名 + 歌手”从网易云音乐搜索并下载 LRC 同步歌词（后台线程 + 缓存），2Hz 通过 **UDP 20780** 发送 308 字节 `MusicPacket`（magic `MU`，type 1：flags、progressSec、durationSec、title[48]、artist[32]、lyricPrev/Cur/Next[72]）。
  - 设备端显示：歌名 / 歌手卡片 + 三行歌词（上一行 / 高亮当前行 / 下一行）+ 进度条（设备端按播放状态插值）+ 已播放 / 总时长；暂停时显示“已暂停”；无数据时为双音符呼吸等待界面（区分 PC-AGENT MUSIC 在线 / 离线 / WiFi 未连接）。
  - `winsdk` 为可选依赖（`pip install winsdk`）；未安装时其他功能照常，仅音乐页显示等待。
- **第 8 页：时钟模式（`DPAGE_CLOCK = 7`）**
  - 4 种时钟样式，系统菜单“时钟样式”短按循环切换（NVS `clockStyle`）：`0` 极简数字（HH:MM + 秒卡片）、`1` 霓虹卡片（时 / 分 / 秒三卡片）、`2` 模拟表盘 + 数字时间、`3` 大字秒数（时:分 + 渐变大秒）。
  - 所有样式常显：日期（YYYY-MM-DD）、星期、秒级时间、农历（月 / 日 + 干支生肖，2020–2045 年表，闰月支持）与节假日（公历固定节日 + 清明 + 农历春节 / 元宵 / 龙抬头 / 端午 / 七夕 / 中元 / 中秋 / 重阳 / 腊八 / 小年 / 除夕，同日多个节日用 `·` 连接）。未校时显示“等待校时”。
  - **秒表**：开始 / 暂停 / 归零（累计毫秒，显示 `mm:ss.d`，≥1 小时显示 `H:MM:SS`）。
  - **倒计时**：时长 1–180 分钟可调（NVS `cdMin`，默认 5 分钟）、开始 / 暂停 / 归零，显示剩余 `mm:ss`；结束长鸣。
  - **计时蜂鸣**（NVS `clockBeep`，默认开）：秒表每秒短促 1600Hz 滴答（整分 2400Hz）；倒计时每秒 1300Hz 滴答，最后 3 秒 2500Hz 提醒，结束时 3000Hz 长鸣；可在菜单或 `CLOCK beep=0` 关闭。
  - 系统菜单新增 6 项（共 19 项）：时钟样式、计时蜂鸣、秒表、秒表归零、倒计时、倒计时时长；有秒表 / 倒计时活动时在时钟页底部信息卡追加计时行。
  - 新增串口命令：`CLOCK style=0..3|next|prev;beep=0|1;sw=start|pause|reset;cd=start|pause|reset;min=1..180` 与 `CLOCK?`。
- **全新开机动画（v5.4.0）**：约 5 秒、30fps：渐变深空背景 + 向外扩散的彩色粒子 + 双圈反向旋转霓虹弧 + 呼吸光晕 + `ESP32 S3` 徽标卡片 + `MacroPad` 标题与渐变下划线 + 阶段文字（点亮屏幕 / 自检外设 / 加载配置 / 连接网络 / 准备就绪）+ 百分比 + 流光渐变进度条；与原有 LED 节奏、18 音蜂鸣旋律同步。
- **配置工具 v5.4.0**：GIF 帧数上限从 160 降为 **10 帧**（超出提示“原 N 帧，仅取前 10 帧”），页面选择新增第 7 页「音乐」与第 8 页「时钟」，`DISP?` 状态显示音乐页 / 时钟样式 / 计时运行状态；演示模式 `5.4.0-demo`（`protocol 7`）。
- **页面提示精简**：移除所有页面底部的“双击切页 · 长按菜单”以及游戏等待页的“双击换游戏 · 长按退出”提示（底部空间不再被占用）；系统菜单内操作提示保留。

### 修复与优化

- **GIF 开始播放卡顿**：`handleAnimStream()` 每次主循环预算从 4KB 提升到 **32KB**、搬运块从 256B 提升到 **768B**，整帧 40960B 只需 1–2 轮循环即可收完；配合帧数上限 10，显著减少起始卡顿与积压丢帧。
- **从 GIF 切走后编码器双击 / 单击失效**：根因是配置工具连接时自动 `LOCK 1`，断开 / 页面异常关闭时没有恢复 `LOCK 0`，且锁定只存 RAM，导致设备的 HID 动作（含编码器配置的单击动作）一直被抑制。
  - 配置工具 `disconnect()` 现在先发 `LOCK 0` 再释放串口；
  - 固件监听 USB CDC 线路状态事件，配置工具异常关闭 / 刷新导致 DTR 掉线时自动解除 `hidLocked`。
- `pc-agent.py` 的 `MACROPAD_CS2_CFG_DIR` 环境变量改为“只写指定目录”（不再同时改写 Steam 库里的真实 CS2 cfg，便于测试 / 特殊安装）；正常运行时仍自动写入所有检测到的 CS2 cfg 目录（端口 3052）。
- 固件 `INFO?` 的 `display.pages` 改为 **8**，`caps` 追加 `music-mode` / `clock-mode` / `lunar` / `clock-tools`，新增 `clockStyles[]`；`DISP?` 的 `pages=8`、`pageName` 可为 `music`/`clock`，新增 `music/musicBridge/musicTitle/clockStyle/clockStyleName/clockBeep/swRunning/swMs/cdRunning/cdRemainSec/cdSetMin`。
- 固件编译体积约 1,407,075 字节（44%）+ 94,636 字节全局变量（28%）。

### 已知限制

- 音乐模式依赖播放器把媒体信息暴露给 Windows SMTC（网易云音乐 / QQ 音乐桌面版 / Spotify / 浏览器媒体控件等通常支持；部分老版本播放器不支持）。歌词来自网易云公开搜索接口，冷门歌曲 / 版权下架歌曲可能搜不到或匹配到翻唱版本，此时显示“纯音乐 / 暂无歌词”。
- 农历转换表覆盖 2020–2045 年；超出范围时只显示公历 / 节假日（农历行留空）。节假日为公历固定节日、清明与常见农历节日，不含每年调休放假安排。
- 倒计时时长以整分钟设置（1–180 分钟）。
- GIF 最多取前 10 帧；超出会自动截断并在在线工具 / 日志中提示。
