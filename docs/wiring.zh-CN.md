# ESP32-S3 MacroPad 硬件接线指南

本文对应固件 `ESP32-S3-MacroPad.ino`（`FW_VERSION "5.12.0"`，`FW_PROTOCOL 17`；v5.12.0 新增第 10 页「终端」（PC 键盘输入 + 设备屏幕输出：8 行 × 26 列、64 行 RAM 环形缓冲，PC 端 `pc-tool/pc-term.py` 经 HTTP `GET /term` 推送，串口 `TERM?` / `TERM add` / `TERM clear` / `TERM scroll` / `TERM bottom`，`DISP page=term`，**不需要新增硬件 / 接线**；接线与引脚表完全不变）；v5.11.3（历史）电台音量 = 电脑系统输出音量（Windows 默认播放设备主音量，设备 ↔ pc-agent 双向同步）+ 全国 32 个地区电台目录 353 台（串口 `RADIO region=0..31|next|prev`、NVS `radioRegion`；接线与引脚表完全不变）；v5.11.2 新增本地时钟（NTP 联网只做校准，时间保存在 NVS `timeEpoch`，断网 / 重启后继续走时；串口 `TIME?` / `TIME epoch=..`）+ 修复时钟页双击编码器切页（接线与引脚表完全不变）；v5.11.1 调整收音机页编码器交互：默认旋转调频段（87.5–108.0MHz），单击编码器按钮切换「调频段 ↔ 调音量」（旋转调音量 ±2%），再单击切回调频段，4 套主题显示「调频 / 音量」徽标（接线与引脚表完全不变）；v5.11.0 新增收音机 FM（WiFi 网络电台：第 9 页 + 4 套主题 + 手动调频 87.5–108.0MHz + 后台播放 + 播放/暂停按键动作 38..42，**不需要新增任何硬件 / 接线**，音频由电脑端 pc-agent 播放到电脑音响；接线与引脚表与 v5.10.12 完全相同）；v5.10.12 副屏颜色校准`TFT_RGB_ORDER 1` 修正红蓝通道；8 页屏幕含音乐中心 / 时钟中心；v5.10.12 新增副屏颜色校准（RGB 增益 50..150% / 红蓝互换 / 反色，`DISP toneR2=..;toneG2=..;toneB2=..;swap2=..;inv2=..`，NVS `dispTone / dispRgb2 / dispInv2`，接线 / 背光不变）；v5.10.11 动态屏保离线 GIF / 图片与 15 个内置动画并存切换（NVS `animSrc`）+ `ANIMSTREAM ack=1` 分块 `ANIMACK` 流控修复 GIF 彩色斑点（接线 / 协议 / NVS 其余不变）；v5.10.10 新增时钟中心表盘 19「任务时钟 MISSION CLOCK」（`CLOCK style=0..19`，接线 / 协议 / NVS 与 v5.10.9 完全相同）；v5.10.9 新增音乐中心 5 套样式 18..22：STARLIGHT / WAVE MODE / MUSIC MODE / RADIO MODE / DJ MIX（`MUSIC style=0..22`，接线 / 协议 / NVS 与 v5.10.8 完全相同）；v5.10.8 新增音乐中心样式 17「RETRO MIX 复古磁带播放器」（`MUSIC style=0..17`，接线 / 协议 / NVS 与 v5.10.7 完全相同）；v5.10.7 仅升级版本号（接线 / 协议 / NVS 与 v5.10.6 完全相同；修复 pc-agent 音乐模式 SMTC 轮询卡顿 / 设备一直等待电脑数据，详见 `usage.zh-CN.md` 5.5 与 `CHANGELOG.md`）；v5.10.6 修复板载 WS2812 RGB 灯复位后常白并新增 RGB 灯效 / 音乐律动：`RGB_LED_PIN 48`（默认，与副屏背光共用，副屏背光改 1kHz PWM 限幅 ≤70%，仅发帧 ~35µs 内临时切 GPIO）或 `38`（与副屏 CS 共用，v1.1 板）/ 独立 GPIO / `-1` 关闭，接线不变，新增 NVS 键 `rgbMode / rgbColor / rgbBright / rgbMusic`，串口 `RGB?` / `RGB ...`，见 8.5.1；v5.10.5 仅升级版本号（接线 / 协议 / NVS 与 v5.10.4 完全相同，音乐频谱无响应修复在电脑端 `pc-agent.py`）；v5.10.4 修复副屏背光过曝：副屏背光默认按主屏亮度的 50% 缩放（NVS `dispBright2` / `DISP bright2=0..100` / 配置工具「副屏背光比例」滑杆，`DISP?` 追加 `secondBright`，caps 追加 `second-bright`）；v5.10.3 新增第二块同规格 ST7735S 副屏常驻显示（共用 SPI，新增 `CS→GPIO38`、`BLK→GPIO48`，默认跟随主屏镜像，菜单「副屏常驻」或 `DISP second=...` 可固定显示任意页面，`TFT2_ENABLE 0` 可关闭恢复单屏，见 8.5）以及主机 / 音乐 / 时钟 / 倒计时 / 秒表新样式；v5.10.2 仅升级版本号并精简在线配置工具 / 修复其布局（固件功能与接线同 v5.10.1，protocol 13 不变）；v5.10.1 修复 v5.10.0 在 Arduino 下编译失败（`struct AnimStoreHeader;` 前向声明）；v5.10.0 新增游戏 3 套仪表 + 参数显隐 + 三连击设置页、主机 / 网络各 4 套仪表板、音乐 9 套样式 + 参数显隐、时钟中心模块菜单、代码编译与极光动画重做、离线 GIF 撕裂修复（接收 / 显示双缓冲）；v5.9.3 增加 HID 锁定屏幕提示并加固编码器解码表（DRAM）与 pc-agent 自动恢复；v5.9.2 修复动态屏保 GIF / 离线动画卡顿；v5.9.1 修复桌面助手通知弹窗频闪并重设计弹窗外观；v5.9.0 自定义 8MB 分区（双 OTA 槽 + LittleFS 2.625MB）支持 OTA 无线升级与回滚、离线动画保存、情景配置 Profiles / Scenes、设备内置 HTTP 桌面助手（通知 / 番茄钟 / 待办 / 快捷文本）；v5.8.2 开机动画固定播放且有 4 种风格、后台异步获取天气、任务看门狗与重启诊断）。
所有引脚号都能在固件开头的“引脚定义”中找到，改线时请同步改固件。

> **先看结论**
>
> - 所有按键、模式开关、编码器都是 **一端接 GPIO、另一端接 GND**，使用芯片内部上拉，**按下为低电平**。
> - 两个 LED 是 **高电平点亮**，必须串限流电阻。
> - 蜂鸣器接 **无源蜂鸣器**，由 `tone()` 驱动。
> - v4.0.0 / v5.x 的 **1.8 寸 ST7735S TFT（8 脚 SPI 模块）**：`VCC` 接 **3.3V**（不要接 5V）、`GND` 接 GND，
>   `SCL→GPIO39`、`SDA→GPIO40`、`CS→GPIO41`、`DC→GPIO42`、`RES→GPIO47`、`BLK→GPIO1`；横屏 160×128，8 页中文界面（设备状态 / 电脑状态 / 天气 / 动态屏保 / 网络信息 / 仅手柄模式的游戏模式 / 音乐中心 / 时钟中心，v5.4.0 起）。
> - **v5.10.3 可选第二块同规格 ST7735S 副屏**：与屏幕 1 共用 `SCL→GPIO39`、`SDA→GPIO40`、`DC→GPIO42`、`RES→GPIO47`、`3V3`、`GND`，第二块单独接 `CS→GPIO38`、`BLK→GPIO48`（见 8.5；不接副屏或把 `TFT2_ENABLE` 改为 `0` 即为单屏）。v5.10.4 起副屏背光默认按主屏亮度的 **50%** 缩放，避免不同批次模块副屏过曝（`DISP bright2=0..100` / NVS `dispBright2` 可调）。v5.10.6 起副屏背光在共用引脚上改用 1kHz PWM（占空比 ≤70%），并复用同一引脚（GPIO48）驱动板载 WS2812 RGB 灯（`RGB_LED_PIN`，见 8.5.1）；v1.1 板 RGB 若在 GPIO38（与副屏 CS 共用）把 `RGB_LED_PIN` 改为 `38`。
> - v5.0.0+ 的 **WiFi 使用 ESP32-S3 模组内置天线（2.4GHz）**，**不需要额外接线，也不占用任何 GPIO**；不配置 WiFi 也能离线使用
>   （v5.1.0 的 DiRT Rally 2.0 游戏仪表用 UDP 20778；v5.3.0 的欧卡2 / CS2 遥测用 UDP 20779，均由同一 WiFi 接收，不需要额外接线）。
> - **不要使用 GPIO19 / GPIO20**（原生 USB），不要使用 GPIO26–32（Flash/PSRAM）；
>   N16R8 / N8R8 等 8MB Octal PSRAM 模组也**不要使用 GPIO33–GPIO37**（被 Octal PSRAM 占用，v4 / v5 的 TFT 引脚已避开）。
> - v5.9.0 固件约 1.68MB（需要 8MB Flash 布局）：Arduino IDE 必须把 **`Flash Size` 设为 `8MB`**（16MB 模组也选 8MB）、**`Partition Scheme` 设为 `Custom`**（使用草图目录下的 `partitions.csv`：双 OTA 槽 + LittleFS 2.625MB，见 8.2）；也可直接用网页烧录工具把 Release 的 `-merged.bin` 写到 `0x0`。

---

## 1. 引脚总表

| 功能 | 固件常量 | GPIO | 方向 | 有效电平 | 说明 |
| --- | --- | --- | --- | --- | --- |
| 按键 K1 | `BTN_PINS[0]` | **GPIO4** | 输入 | 低 | 内部上拉，另一端接 GND |
| 按键 K2 | `BTN_PINS[1]` | **GPIO5** | 输入 | 低 | 同上 |
| 按键 K3 | `BTN_PINS[2]` | **GPIO6** | 输入 | 低 | 同上 |
| 按键 K4 | `BTN_PINS[3]` | **GPIO7** | 输入 | 低 | 同上 |
| 按键 K5 | `BTN_PINS[4]` | **GPIO15** | 输入 | 低 | 同上 |
| 按键 K6 | `BTN_PINS[5]` | **GPIO16** | 输入 | 低 | 同上 |
| 按键 K7 | `BTN_PINS[6]` | **GPIO17** | 输入 | 低 | 同上 |
| 按键 K8 | `BTN_PINS[7]` | **GPIO18** | 输入 | 低 | 同上 |
| 按键 K9 | `BTN_PINS[8]` | **GPIO12** | 输入 | 低 | 同上 |
| 按键 K10 | `BTN_PINS[9]` | **GPIO13** | 输入 | 低 | 同上 |
| 模式：宏按键 | `MODE_MACRO_PIN` | **GPIO8** | 输入 | 低 | 拉到 GND = 宏按键模式 |
| 模式：手柄 | `MODE_GAMEPAD_PIN` | **GPIO9** | 输入 | 低 | 拉到 GND = 手柄模式 |
| LED：宏按键 | `LED_MACRO` | **GPIO10** | 输出 | 高 | 串 220–330Ω |
| LED：手柄 | `LED_GAMEPAD` | **GPIO11** | 输出 | 高 | 串 220–330Ω |
| 蜂鸣器 | `BUZZER_PIN` | **GPIO21** | 输出 | — | `tone()`，建议无源蜂鸣器 |
| 编码器 A 相 / CLK | `ENC_CLK_PIN` | **GPIO2** | 输入 | 低 | 内部上拉 |
| 编码器 B 相 / DT | `ENC_DT_PIN` | **GPIO3** | 输入 | 低 | 内部上拉，见第 12 节注意事项 |
| 编码器按键 | `ENC_SW_PIN` | **GPIO14** | 输入 | 低 | 内部上拉，另一端接 GND；短按执行动作（延后约 0.32s 等双击判定），v5.1 双击切换显示页面，长按 ≥0.65s 打开屏幕系统菜单（v5.0.0 起；v4 长按为切页） |
| TFT SCL / SCK | `TFT_SCLK_PIN` | **GPIO39** | 输出 | — | SPI 时钟（SPI2），接模块 `SCL`/`SCK` |
| TFT SDA / MOSI | `TFT_MOSI_PIN` | **GPIO40** | 输出 | — | SPI 数据，接模块 `SDA`/`MOSI` |
| TFT CS | `TFT_CS_PIN` | **GPIO41** | 输出 | 低 | 片选，接模块 `CS` |
| TFT DC / RS | `TFT_DC_PIN` | **GPIO42** | 输出 | — | 数据 / 命令选择，接模块 `DC`/`RS` |
| TFT RES / RST | `TFT_RST_PIN` | **GPIO47** | 输出 | 低 | 硬件复位，接模块 `RES`/`RST` |
| TFT BLK / LED | `TFT_BL_PIN` | **GPIO1** | 输出 (PWM) | 高 | 背光 PWM 调光；`-1` = 不占用 GPIO（BLK 直接接 3V3） |
| 副屏 TFT CS（v5.10.3） | `TFT2_CS_PIN` | **GPIO38** | 输出 | 低 | 第二块 ST7735S 片选（`TFT2_ENABLE` 默认 1）；v1.1 板板载 WS2812 可能也接在 GPIO38，此时把 `RGB_LED_PIN` 设为 `38` 复用（见 8.5.1） |
| 副屏 TFT BLK / LED（v5.10.3） | `TFT2_BL_PIN` | **GPIO48** | 输出 (PWM) | 高 | 第二块背光 PWM（v5.10.6 起 1kHz / 占空比 ≤70%，与其他灯效共用时避免 WS2812 误锁存），随主屏亮度调光并按 `secondBright`（默认 50%，v5.10.4）缩放；`-1` = 不单独控制（接 3V3 或与屏幕 1 共用 GPIO1 时改 `TFT_BL_PIN`） |
| 板载 WS2812 RGB 灯（v5.10.6） | `RGB_LED_PIN` | **GPIO48**（默认，与 `TFT2_BL_PIN` 共用）；`38` = 与 `TFT2_CS_PIN` 共用（v1.1 板）；`-1` = 关闭 | 输出 | — | 单总线 WS2812（GRB，24bit，0.4µs / 0.8µs）；`RGB_LED_ENABLE 0` 也可关闭；见 8.5.1 |
| TFT 电源 | — | **3V3 / GND** | 电源 | — | 两块模块的 `VCC` 都接 **3.3V**（不要接 5V），`GND` 共地 |

---

## 2. 供电与 USB

- 整块板由 **USB 5V** 供电，ESP32-S3 开发板上的稳压器提供 3.3V。
- 逻辑电平全部是 **3.3V**，不要给 GPIO 输入 5V。TFT 模块的 `VCC` 也必须接 **3.3V**。
- 本固件同时使用 **原生 USB**（HID 键盘/手柄 + 配置串口），所以：
  - 只能用板子上标着 **USB** 的口（ESP32-S3 原生 USB）。
  - 若板子还有 `UART`/`COM` 口（CH340/CP2102），那个口只用于串口，不能替代原生 USB 的 HID 功能。
- USB 线必须是**数据线**，不能是只供电的充电线。
- 整机电流很小：10 个按键无功耗，2 个 LED 约 10mA，蜂鸣器约 20–30mA，
  TFT 模块约 20–40mA，合计仍远低于 USB 500mA，一般不需要额外供电。

> **接线时先拔掉 USB。** 带电插拔杜邦线容易短路 3.3V 和 GND。

---

## 3. 按键 K1–K10

每个按键都是**独立的一对一接线**，不需要矩阵，也不需要外部上拉电阻。

```
GPIOx ────────┬──── 按键一端
              │
             （按下时导通）
              │
GND  ─────────┴──── 按键另一端
```

- 固件里 `pinMode(pin, INPUT_PULLUP)`，所以**不要**再外接上拉到 3.3V。
- 按键用**常开轻触开关**（按下导通）。
- 建议使用两脚或四脚轻触开关：四脚开关通常同侧两脚内部相通，
  接线前用万用表确认，避免把同一侧当成开关两端。
- 可选：在每个按键两端并 **100nF** 电容到 GND 做硬件消抖；
  固件本身已有软件消抖，不接也能稳定工作。
- 按键与 GND 的线尽量短；长线建议用双绞线或加屏蔽，避免干扰。

### K 编号与物理位置

固件只认 K1–K10 的顺序，物理摆位由你决定。配置工具里显示的“按键 1–10”
就是这里的 K1–K10。建议在面板上按从左到右、从上到下依次编号，方便对照。

---

## 4. 模式开关（3 档）

固件通过两个引脚判断模式：

```cpp
macroOn   = digitalRead(GPIO8)  == LOW;
gamepadOn = digitalRead(GPIO9)  == LOW;
```

因此需要一个**单刀三掷、中间断开**的开关（`ON-OFF-ON` 拨动开关，
或 3 档旋钮开关）：

```
                 ┌── 档位 1 ── GPIO8   → 宏按键模式
开关公共端 ─ GND ─┼── 档位 2 ── 悬空    → 键盘映射（NEUTRAL）
                 └── 档位 3 ── GPIO9   → 手柄模式
```

### 模式真值表

| GPIO8 | GPIO9 | 模式 | LED10（宏） | LED11（手柄） |
| --- | --- | --- | --- | --- |
| **LOW** | HIGH | 宏按键 MACRO | 亮 | 灭 |
| HIGH | **LOW** | 手柄 GAMEPAD | 灭 | 亮 |
| HIGH | HIGH | 键盘映射 NEUTRAL | 亮 | 亮 |
| LOW | LOW | **ERROR（接线错误）** | 亮 | 亮 |

> **两个都低 = 错误状态**，两个 LED 同时亮。正常的三档开关不会出现这种情况；
> 如果出现，检查开关是否短路、是否把两个档位接在了一起。

如果手头只有两位开关，只能切换“宏按键 / 手柄”，无法进入 NEUTRAL；
不建议用两个独立开关分别拉低 GPIO8 和 GPIO9，因为同时闭合会进入错误状态。

---

## 5. 旋转编码器

### 5.1 裸编码器（EC11，5 脚）

常见 5 脚 EC11：一侧 3 脚是编码器（A、B、公共端 C），另一侧 2 脚是按键。

| 编码器引脚 | 接到 |
| --- | --- |
| A（CLK） | **GPIO2** |
| B（DT） | **GPIO3** |
| C（公共端） | **GND** |
| 按键脚 1 | **GPIO14** |
| 按键脚 2 | **GND** |

- A/B 使用内部上拉，公共端接 GND。
- 编码器每转一格（一个 detent）固件按 **4 次电平跳变**计算。
- 如果旋转方向相反，把 A/B 两根线对调，或对调固件里的
  `ENC_CLK_PIN` / `ENC_DT_PIN`。
- 编码器中间按键（v5.1.0；v5.3.0 游戏页专用手势）：
  - 普通页 **双击**（两次短按间隔 ≤ 0.32s）：切换到下一个可用显示页面（普通模式 5 页；**手柄模式 6 页，含「游戏模式」**），写入 NVS 并上报 `DISP:PAGE=n`；
  - **游戏页（手柄模式）双击**：切换当前游戏 `DiRT Rally 2.0 → 欧卡2 → CS2`，写入 NVS `gameSel` 并上报 `GAME:SEL=n`；
  - **单击**：执行配置的动作，但要等约 0.32s 双击判定结束才触发（长按会取消挂起的单击）；
  - 普通页 **长按约 0.65 秒（≥650ms）**：打开 TFT 屏幕的**中文系统菜单**（v5.0.0 起；v4.0.0 为长按直接切页），松手后不会再触发短按动作。
    **游戏页长按**：退出游戏页并自动回到最近一次普通页（`DISP:PAGE=n`），不打开系统菜单。
    菜单内：**旋转**移动光标 / 调值，**短按**确认（立即响应），**长按**返回 / 取消 / 退出；菜单里选“显示页面”切换可用页面（手柄模式额外有「游戏模式」），
    选“内置动画”循环切换 5 个内置动画（v5.3.0）。菜单打开期间自动轮播暂停、编码器不输出 HID（详见 `usage.zh-CN.md` 5.3）。
- **手柄模式自动显示游戏模式页**：模式开关拨到 GAMEPAD（GPIO9 低）时屏幕自动切到第 6 页「游戏模式」，其他模式不可见 / 不可切换；
  手柄模式下仍可用编码器双击 / 菜单切到其他页面。游戏中心数据来自 WiFi：DiRT Rally 2.0 UDP 20778，欧卡2 / CS2 由 `pc-agent.py` 桥接后发到 UDP 20779，不占额外引脚。

### 5.2 KY-040 模块（带板上电阻）

| 模块引脚 | 接到 |
| --- | --- |
| `VCC` / `+` | **3V3** |
| `GND` / `-` | **GND** |
| `CLK` / `A` | **GPIO2** |
| `DT` / `B` | **GPIO3** |
| `SW` | **GPIO14** |

- 模块自带 10k 上拉，固件再开内部上拉也不会冲突。
- 如果模块没有 `SW` 引脚，说明不带按键，`ENC_SW_PIN` 可以悬空，
  但配置里的“编码器按下”动作不会触发，也无法双击切页或用长按打开系统菜单（v4 则是无法长按切页）；屏幕仍会显示当前页，用配置工具或 `DISP` 命令可切页。

---

## 6. LED 指示灯

两个 LED 都是 **高电平点亮**，必须串限流电阻，否则可能烧 LED 或 GPIO。

```
GPIO10 ── 220Ω ──▶|── GND     宏按键 LED
GPIO11 ── 220Ω ──▶|── GND     手柄 LED
```

- 电阻取 **220Ω–330Ω** 均可；3.3V 下电流约 4–7mA，亮度足够。
- LED 长脚是正极（阳极），接电阻一侧；短脚是负极（阴极），接 GND。
- 如果没有 LED，悬空即可，不影响按键功能。
- 不要把 LED 直接接到 3.3V 而不串电阻。

---

## 7. 蜂鸣器

固件使用：

```cpp
tone(BUZZER_PIN, 2200, 28);   // 2200Hz，28ms
```

所以接 **无源蜂鸣器 / 无源压电片**：

```
GPIO21 ── 蜂鸣器 ── GND
```

- 3.3V 无源蜂鸣器或压电陶瓷片可以直接接；电流一般小于 30mA。
- **有源蜂鸣器**（内部自带振荡，通电就响）也能发出轻微“嗒”声，
  但音调和时长不可控，不推荐。
- 需要更大音量时，用 NPN 三极管（S8050 / 2N2222）驱动：

```
GPIO21 ── 1kΩ ── B  (NPN)
                  C ── 蜂鸣器 ── 3V3
                  E ── GND
```

  蜂鸣器两端可反向并一只二极管（如 1N4148）吸收反电动势。

- 配置工具里的“测试蜂鸣器”会立即响一声，可用来验证接线。

---

## 8. ST7735S 1.8 寸 TFT 屏幕（v4.0.0+ / v5.1.0）

v4.0.0 起支持一块 **1.8 寸 ST7735S SPI TFT 模块（128×160，8 脚）**，固件以横屏 **160×128** 显示。
v5.0.0 升级为 **5 页中文界面** + 编码器系统菜单 + 开机动画；v5.1.0 使用同一接线与初始化，新增编码器双击切页与
**第 6 页「游戏模式」**（仅手柄模式：等待游戏启动动画 / DiRT Rally 2.0 仪表）；v5.4.0 起共 **8 页**（新增第 7 页音乐中心、第 8 页时钟中心）；
v5.8.2 开机动画固定播放（4 种可选风格，经典霓虹默认约 5 秒）。
屏幕是可选的：不接屏幕时固件仍可作为宏键盘 / 手柄正常使用，`DISP?` 会返回 `present:false`。
v5 的 WiFi 使用模组内置天线，与 TFT 无关，不需要任何额外接线。

### 8.1 模块与接线

常见 8 脚模块丝印：`GND`、`VCC`、`SCL`、`SDA`、`RES`、`DC`、`CS`、`BLK`（有的标 `LED`）。

| 模块引脚 | 接到 ESP32-S3 | 说明 |
| --- | --- | --- |
| `GND` | **GND** | 与开发板共地 |
| `VCC` | **3V3** | 只接 3.3V，**不要接 5V** |
| `SCL` / `SCK` | **GPIO39** | 硬件 SPI2 时钟（`TFT_SCLK_PIN`） |
| `SDA` / `MOSI` | **GPIO40** | 硬件 SPI2 数据（`TFT_MOSI_PIN`） |
| `CS` | **GPIO41** | 片选（`TFT_CS_PIN`） |
| `DC` / `RS` | **GPIO42** | 数据 / 命令（`TFT_DC_PIN`） |
| `RES` / `RST` | **GPIO47** | 复位（`TFT_RST_PIN`） |
| `BLK` / `LED` | **GPIO1** | 背光 PWM 调光（`TFT_BL_PIN`，12kHz） |

```
ESP32-S3                                1.8" ST7735S TFT 模块（8 脚）
  GND  ───────────────────────────────  GND
  3V3  ───────────────────────────────  VCC   （3.3V，切勿接 5V）
  GPIO39 ─────────────────────────────  SCL / SCK
  GPIO40 ─────────────────────────────  SDA / MOSI
  GPIO41 ─────────────────────────────  CS
  GPIO42 ─────────────────────────────  DC / RS
  GPIO47 ─────────────────────────────  RES / RST
  GPIO1  ─────────────────────────────  BLK / LED
```

- 模块只有输入没有 SDO/MISO，固件使用 3 线 SPI（`spi_3wire = true`，`pin_miso = -1`），所以不需要接 MISO。
- 如果不想占用 GPIO1 调光：把 `BLK` 直接接 **3V3**（背光常亮最亮），并把固件里的 `TFT_BL_PIN` 改成 **`-1`**。
- 杜邦线尽量短（≤ 15cm）；SPI 时钟 27MHz，线太长容易出现花屏或颜色错乱。

### 8.2 编译要求

- **LovyanGFX 库必需**（`#include <LovyanGFX.hpp>`）：Arduino IDE 库管理器搜索安装 **LovyanGFX by lovyan03**（本项目在 **v1.2.28** 上验证）。
  v5.x 的中文 12px 字库也来自 LovyanGFX 内置的 `lgfx::fonts::efontCN_12`（约 213KB Flash；ASCII 约 6px、汉字约 12px）。
- **PSRAM 选项**：N16R8 / N8R8 等 8MB Octal PSRAM 模组在 Arduino IDE 选择 **`PSRAM = OPI PSRAM`**（命令行 FQBN `PSRAM=opi`）。
  离屏画布（160×128 RGB565，约 40KB）优先分配到 PSRAM；无 PSRAM 模组保持 `Disabled` 也能运行（回退内部 RAM，或直接绘制到屏幕）。
  选错常见表现为反复重启、白屏或黑屏。
- **分区选项（v5.9.0 必需）**：Arduino IDE 选择 **`Flash Size = 8MB`**（16MB 模组同样选 8MB）、**`Partition Scheme = Custom`**（启动目录使用 `firmware/ESP32-S3-MacroPad/partitions.csv`，命令行 FQBN `PartitionScheme=custom,FlashSize=8M`）。
  v5.9.0 固件含 LovyanGFX、中文字库、WiFi / HTTPS / NTP、异步天气、LittleFS、WebServer、OTA 与 UDP 游戏遥测代码，编译结果 **1,677,391 字节**，占 2.625MB OTA 应用槽约 **64%**，
  全局变量 **100,308 字节**（30%）；4MB Flash 模组无法容纳双 OTA（v5.8.2 及更早仍使用 4MB 默认 Flash + `Huge APP` 分区）。
- **TFT SPI 写时钟（v5.2.0）**：固件默认 40MHz（`TFT_SPI_WRITE_HZ` 宏，原 27000000），让 160×128 全屏推送从约 12ms 降到约 8ms；若杜邦线较长出现花屏 / 颜色错乱，把该宏改回 `27000000` 重新编译即可。
- 完整命令行编译参数：
  `arduino-cli compile -b "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=custom,FlashSize=8M" ...`
- 详细烧录步骤见 `usage.zh-CN.md` 第 3 节和根目录 `README.md`。

### 8.3 屏幕微调宏

不同批次 ST7735S 模块的方向、颜色顺序、反相和偏移可能不同。出现下列现象时，改固件开头（约第 80–92 行，TFT 引脚与宏）的宏后重新编译烧录：

| 宏 | 默认值 | 作用 | 何时修改 |
| --- | --- | --- | --- |
| `TFT_ROTATION` | `1` | 屏幕旋转（1 = 横屏 160×128） | 画面上下颠倒 / 竖屏显示时改成 `3`（或 `0`/`2`） |
| `TFT_INVERT_COLOR` | `0` | 颜色反相 | 黑底变白底、颜色像底片时改成 `1` |
| `TFT_RGB_ORDER` | `0` | RGB / BGR 顺序 | 红色和蓝色互换时改成 `1` |
| `TFT_OFFSET_X` | `0` | 水平显存偏移 | 边缘有花屏 / 错位时微调（常见 `0` 或 `2`） |
| `TFT_OFFSET_Y` | `0` | 垂直显存偏移 | 同上（常见 `0` 或 `1`） |

### 8.4 不要占用的引脚

- TFT 使用的 GPIO39、GPIO40、GPIO41、GPIO42、GPIO47、GPIO1 已避开
  GPIO26–37（Flash / Octal PSRAM）、GPIO19/20（USB）、GPIO0/3/45/46（Strapping）与 GPIO43/44（UART0）。
- v5.10.3 的第二块屏使用 **GPIO38（CS）** 与 **GPIO48（BLK）**，同样避开上述保留引脚；不接副屏时这两个引脚可作它用（或把 `TFT2_ENABLE` 设为 `0` 并删除接线）。部分开发板把板载 WS2812 RGB 灯接在 GPIO48（个别在 GPIO38）；v5.10.6 起固件直接复用该引脚驱动 RGB 灯（`RGB_LED_PIN 48` 默认与副屏背光共用，`38` 为与副屏 CS 共用，也可改独立 GPIO 或 `-1` 关闭），不再出现复位后常白或跟着 PWM 乱闪，详见 8.5.1。
- 如果要把 TFT 改到别的引脚，请同步检查第 12 节的 GPIO 注意事项，并避免与按键、编码器、蜂鸣器冲突。
- v5.x 的 WiFi（在线天气 / NTP / v5.1 游戏模式 UDP 20778）使用模组内置天线，不需要外接天线，也不占用任何 GPIO。

### 8.5 第二块屏幕 / 副屏常驻（v5.10.3）

v5.10.3 支持再挂一块**同规格 1.8 寸 ST7735S（128×160，横屏 160×128，8 脚 SPI）** 作为副屏，与主屏共用一条 SPI 总线，只多占 2 个 GPIO。

| 副屏模块引脚 | 接到 ESP32-S3 | 说明 |
| --- | --- | --- |
| `GND` | **GND** | 与开发板、主屏共地 |
| `VCC` | **3V3** | 只接 3.3V，**不要接 5V**（两块屏各接 3V3，总电流仍很小） |
| `SCL` / `SCK` | **GPIO39**（与主屏并联） | 共用硬件 SPI2 时钟（`TFT_SCLK_PIN`） |
| `SDA` / `MOSI` | **GPIO40**（与主屏并联） | 共用硬件 SPI2 数据（`TFT_MOSI_PIN`） |
| `DC` / `RS` | **GPIO42**（与主屏并联） | 数据 / 命令（`TFT_DC_PIN`） |
| `RES` / `RST` | **GPIO47**（与主屏并联） | 共用复位（`TFT_RST_PIN`）；第二块屏用 `init_without_reset()` 初始化（ST7735S 初始化指令自带 SWRESET，不会复位主屏） |
| `CS` | **GPIO38**（副屏独占） | 片选（`TFT2_CS_PIN`） |
| `BLK` / `LED` | **GPIO48**（副屏独占） | 背光 PWM（`TFT2_BL_PIN`），随主屏亮度调光，v5.10.4 起默认按 50% 比例缩放；v5.10.6 起使用 1kHz PWM 且占空比 ≤70%，同一引脚同时复用为板载 WS2812 数据线（`RGB_LED_PIN 48`，见 8.5.1） |

```
ESP32-S3                     主屏 ST7735S        副屏 ST7735S（v5.10.3）
  GND  ─────────────────────── GND ────────────── GND
  3V3  ─────────────────────── VCC ────────────── VCC   （均为 3.3V，切勿接 5V）
  GPIO39 ──┬────────────────── SCL / SCK ──────── SCL / SCK
  GPIO40 ──┼────────────────── SDA / MOSI ─────── SDA / MOSI
  GPIO42 ──┼────────────────── DC / RS ────────── DC / RS
  GPIO47 ──┼────────────────── RES / RST ──────── RES / RST
  GPIO41 ──┘────────────────── CS
  GPIO38 ──────────────────────────────────────── CS
  GPIO1  ────────────────────── BLK / LED
  GPIO48 ──────────────────────────────────────── BLK / LED
```

- **默认跟主屏镜像**：`secondPage = -1`（NVS `dispPage2` 默认 `-1`）时副屏与主屏显示完全相同的内容，包括开机动画、菜单 / 选择器、弹窗、通知 / OTA 浮层与自定义 / 离线动画。
- **副屏常驻页面**：在系统菜单（或各页面快捷菜单）选「副屏常驻」，或用 `DISP second=follow|mirror|main|status|pc|weather|anim|net|game|music|clock|-1..7`，可让副屏固定显示某一页面（`0..7`，对应主屏 8 页）；之后主屏切页、打开菜单、弹窗、通知 / OTA 浮层、秒表 / 倒计时全屏都不影响副屏，编码器双击只切主屏。`DISP second=follow`（或 `-1`）恢复镜像。
- **副屏动画页**：主屏不在动画页时，若有电脑推来的自定义帧则显示最新帧；否则若已保存离线 GIF（PSRAM 整段缓存可用）由副屏按设定帧率独立循环播放；都没有时播放内置动画。
- **编译开关**：固件开头 `#define TFT2_ENABLE 1` 默认启用副屏；改成 `0` 即恢复单屏（不再占用 / 初始化 GPIO38 / GPIO48，副屏相关逻辑不编译；`INFO?` 的 `display.second` 与 caps `second-screen` 仍随固件报告）。
- **背光选项**：`TFT2_BL_PIN = 48` 默认独立 PWM（v5.10.6 起为 1kHz / 占空比 ≤70%，给共用引脚上的 WS2812 留出 ≥280µs 复位低电平；主屏 `TFT_BL_PIN` 仍为 12kHz）；不想单独占 GPIO 时把副屏 `BLK` 接 3V3 并设 `TFT2_BL_PIN = -1`；想两块屏共用 GPIO1 调光则把 `TFT2_BL_PIN` 改成 `TFT_BL_PIN`（两块 `BLK` 并接 GPIO1，此时两块屏始终同占空比，不做副屏比例缩放）。
- **副屏背光比例（v5.10.4，解决副屏过曝）**：不同批次 1.8 寸 ST7735S 模块的背光 LED / 限流电阻差异明显，相同 PWM 占空比下有的副屏会明显更亮。v5.10.4 起副屏占空比 = 主屏亮度对应占空比 × `secondBright` 百分比（NVS `dispBright2`，默认 **50%**；主屏 80% 时副屏实际约 40%）。可用 `DISP bright2=0..100`（别名 `brightness2=` / `secondbright=`）实时调节并保存，或在配置工具「屏幕显示」拖动「副屏背光比例」滑杆；`DISP?` 的 `secondBright` 可查看当前比例。`TFT2_BL_PIN` 独立时生效；`TFT2_BL_PIN=-1` 或与 `TFT_BL_PIN` 共用同一引脚时不缩放。
- **注意**：SPI 时钟 40MHz 下并联两块屏，走线仍应尽量短（≤15cm）；若出现花屏，先缩短排线或把 `TFT_SPI_WRITE_HZ` 改回 `27000000`。

### 8.5.1 板载 WS2812 RGB 灯（v5.10.6）

很多 ESP32-S3 开发板板载一颗 WS2812 RGB 灯：默认接 **GPIO48**，少数 v1.1 板接 **GPIO38**。v5.10.3 起 GPIO48 被副屏背光（12kHz PWM）占用、GPIO38 被副屏 CS 占用，旧固件没有任何 RGB 代码，结果 12kHz PWM 的高电平脉冲被 WS2812 当成连续的“1”位，24 个周期后锁存成**常白**，之后每个 PWM 周期低电平只有约 40µs（< 280µs 复位时间）既不复位也不更新，只有断电才灭。v5.10.6 的处理：

- **共用背光（默认，`RGB_LED_PIN 48`）**：`rgbInit()` 在 `displayInit()` 末尾把 GPIO48 从 LovyanGFX 的 12kHz 定时器解绑，改挂到 **LEDC 通道 7 / 1kHz / 9bit**（独立定时器，主屏 12kHz 与 `tone()` 自动使用的通道 1 / 定时器 2 不受影响），并把副屏背光占空比限制在 **≤70%**（`RGB_BL_MAX_LEVEL = 178`，低电平 303µs > WS2812 复位 280µs）——平时每个 PWM 周期都会复位灯珠，不会累积出白色帧。只有主动发帧的约 **35µs** 内才把引脚临时切成 GPIO 精确位翻转（24bit GRB），发完拉低 320µs 锁存，再切回 LEDC 背光 PWM；开机先发一帧黑色清灯。
- **共用 CS（v1.1 板，`RGB_LED_PIN 38`）**：发帧前 CS 已为低（空闲低），位翻转前后各拉低 320µs，发完恢复 CS 空闲高；`tft2` 只在主循环访问，不会被打断。
- **独立 GPIO**：把 `RGB_LED_PIN` 改成任意空闲 GPIO（如 `21`、`2` 等，避开第 8.4 节保留引脚），灯数据线单独接该引脚，不需要共用任何副屏信号。
- **关闭**：`RGB_LED_PIN -1` 或 `RGB_LED_ENABLE 0`；此时副屏背光仍为 1kHz 限幅（无害）。
- **常态灯效**（NVS `rgbMode`，默认 `3` 呼吸换色）：`0` 熄灭 / `1` 常亮 / `2` 呼吸 / `3` 呼吸换色 / `4` 闪烁 / `5` 彩虹 / `6` 彩色闪烁；颜色 `rgbColor`（默认 `#00A8FF`）、亮度 `rgbBright` 0–100（默认 `30`，按百分比缩放 RGB 三通道）。
- **跟随主板音乐律动**（NVS `rgbMusic`，默认开）：主板音乐正在播放且 `pc-agent.py` 回环音频有效（`MUSIC?` 的 `audioActive:true` 且 flags 含 bit1）时自动接管——色相随电平加速旋转、节拍闪光跳色、亮度随电平 / 节拍 / 闪光变化；暂停 / 无音频 / 超时自动回到常态灯效。
- **测试**：串口发 `RGB?` 查看 `mode / color / bright / music / musicActive / pin / share / out`；`RGB mode=4;color=#FF6600;bright=55;music=0` 设成橙色闪烁；`RGB mode=0` 熄灭；屏幕菜单「RGB 灯效 / RGB 音乐律动 / RGB 亮度 / RGB 颜色」与配置工具「板载 RGB 灯」卡片同样可调，设置写入 NVS 并在 `FACTORY` 时恢复默认。
- **常见问题**：若灯仍常白，先确认烧的是 **v5.10.6** 且 `RGB?` 返回 `pin:48,share:"bl"`；灯不亮再对照开发板原理图确认 RGB 接的是 GPIO48 还是 GPIO38，后者把固件头部 `RGB_LED_PIN` 改为 `38` 重新编译。


---

## 9. 总体接线示意

```
                         ESP32-S3 开发板
                 ┌──────────────────────────┐
                 │                          │
   K1  ──────────┤ GPIO4                    │
   K2  ──────────┤ GPIO5                    │
   K3  ──────────┤ GPIO6                    │
   K4  ──────────┤ GPIO7                    │
   K5  ──────────┤ GPIO15                   │
   K6  ──────────┤ GPIO16                   │
   K7  ──────────┤ GPIO17                   │
   K8  ──────────┤ GPIO18                   │
   K9  ──────────┤ GPIO12                   │
   K10 ──────────┤ GPIO13                   │
                 │                          │
   模式开关公共端┤ GND                      │
   模式开关档位1 ┤ GPIO8                    │
   模式开关档位3 ┤ GPIO9                    │
                 │                          │
   编码器 A ─────┤ GPIO2                    │
   编码器 B ─────┤ GPIO3                    │
   编码器 C ─────┤ GND                      │
   编码器按键 1 ─┤ GPIO14                   │
   编码器按键 2 ─┤ GND                      │
                 │                          │
   LED 宏   ─────┤ GPIO10 ── 220Ω ──▶|── GND
   LED 手柄 ─────┤ GPIO11 ── 220Ω ──▶|── GND
                 │                          │
   蜂鸣器 + ─────┤ GPIO21                   │
   蜂鸣器 − ─────┤ GND                      │
                 │                          │
   TFT GND ──────┤ GND                      │
   TFT VCC ──────┤ 3V3   （3.3V）           │
   TFT SCL ──────┤ GPIO39                   │
   TFT SDA ──────┤ GPIO40                   │
   TFT CS  ──────┤ GPIO41                   │
   TFT DC  ──────┤ GPIO42                   │
   TFT RES ──────┤ GPIO47                   │
   TFT BLK ──────┤ GPIO1                    │
   TFT2 CS ──────┤ GPIO38   （v5.10.3 副屏） │
   TFT2 BLK ─────┤ GPIO48   （v5.10.3 副屏） │
                 │                          │
                 │  原生 USB 口 ── 电脑      │
                 └──────────────────────────┘

   所有按键 / 开关 / 编码器按键的另一端统一接 GND。
   v5.x 的 WiFi 使用模组内置天线（2.4GHz），无需额外接线；游戏模式仪表复用同一 WiFi 与 TFT。
```

---

## 10. 物料清单（BOM）

| 数量 | 物料 | 规格 / 备注 |
| --- | --- | --- |
| 1 | ESP32-S3 开发板 | 必须支持 **原生 USB**（如 ESP32-S3-DevKitC-1、YD-ESP32-S3）；推荐 N16R8 / N8R8（8MB Octal PSRAM） |
| 10 | 轻触按键 | 常开，6×6mm 或 12×12mm 均可 |
| 1 | 三档开关 | 单刀三掷 `ON-OFF-ON` 拨动或旋钮开关 |
| 1 | 旋转编码器 | EC11，带按键，5 脚；或 KY-040 模块 |
| 2 | LED | 3mm / 5mm，颜色自选 |
| 2 | 电阻 | 220Ω–330Ω，LED 限流 |
| 1 | 无源蜂鸣器 | 3.3V 无源压电式 |
| 1 | **1.8 寸 ST7735S SPI TFT 模块** | 128×160，8 脚（GND/VCC/SCL/SDA/RES/DC/CS/BLK），3.3V；v4.0.0 / v5.1.0 可选（不接也能用，但看不到屏幕界面与游戏仪表） |
| 可选 1 | 第二块 1.8 寸 ST7735S SPI TFT 模块（v5.10.3 副屏） | 同规格 8 脚，与主屏共用 SCL/SDA/DC/RES/3V3/GND，另接 `CS→GPIO38`、`BLK→GPIO48` |
| 8 | 杜邦线（母对母或按需） | 接 TFT 模块 8 个引脚，建议 ≤ 15cm |
| 1 | USB 数据线 | 能传数据，不是纯充电线 |
| — | 杜邦线 / 洞洞板 / PCB | 按需 |
| 可选 | 100nF 电容 ×10 | 按键硬件消抖 |
| 可选 | 1kΩ 电阻、NPN 三极管、1N4148 | 蜂鸣器扩流 |

---

## 11. 推荐装配顺序

1. **断电**，先不要插 USB。
2. 把 10 个按键的一端分别接到 GPIO4/5/6/7/15/16/17/18/12/13，
   另一端全部并到 GND。
3. 接模式开关：公共端接 GND，两个档位分别接 GPIO8、GPIO9，中间档悬空。
4. 接编码器：A→GPIO2，B→GPIO3，C→GND，按键→GPIO14 和 GND。
5. 接 LED：GPIO10/11 各串一个 220–330Ω 电阻后接 LED 正极，负极接 GND。
6. 接蜂鸣器：正极→GPIO21，负极→GND。
7. 接 TFT（可选）：`GND→GND`、`VCC→3V3`、`SCL→GPIO39`、`SDA→GPIO40`、`CS→GPIO41`、
   `DC→GPIO42`、`RES→GPIO47`、`BLK→GPIO1`；再次确认 `VCC` 没有接到 5V。
   如需 v5.10.3 副屏：再并一块同规格模块，`GND / VCC / SCL / SDA / DC / RES` 与主屏对应并联，`CS→GPIO38`、`BLK→GPIO48`（见 8.5）。
8. 用万用表检查 **3V3 与 GND 之间没有短路**，并检查 TFT 的 `VCC`/`GND` 没有接反。
9. 插 USB，确认电脑识别到 HID 键盘/手柄和 `COMx`。
10. 用配置工具或串口监视器发 `PING`，应返回 `PONG`；发 `INFO?` 应看到 `"version":"5.8.2"`、`"protocol":11`、`"wifi":true`、`"pages":8`、`"product":"ESP32-S3 MacroPad"`、`"resetReason":...`、`caps` 含 `game-mode` / `enc-dblclick` / `boot-styles` / `wifi-hex` / `usb-identity` / `reset-diag` / `async-weather` 等；发 `DISP?` 看 `present` 是否为 `true`、`pages` 是否为 8。
11. 逐个按 K1–K10，在配置工具里看按键计数/状态是否对应；若接了 TFT，确认开机动画（默认经典霓虹约 5 秒，LED + 蜂鸣器 + 进度条；`BOOT style=1/2/3` 可切其他风格）与各页面正常显示，
    编码器双击能切到下一页并上报 `DISP:PAGE=n`，长按 ≥0.65 秒能打开系统菜单（旋转选择 / 短按确认 / 长按返回）。
    把模式开关拨到手柄档位，屏幕应自动显示「游戏模式」（等待动画；收到 UDP 20778 / 20779 遥测后切为仪表盘）；页内双击编码器应依次切换 DiRT / 欧卡2 / CS2，长按应回到最近普通页。
12. （可选）在配置工具“设备 / 备份”页“WiFi 与在线数据”卡片填写 WiFi 与城市并点“保存并应用 WiFi”，发 `WIFI?` 确认 `state` 变为 `connected`；
    NET 页应显示 IP、NTP 时间与天气来源。WiFi 走模组内置天线，不需要接线。

---

## 12. GPIO 注意事项（重要）

ESP32-S3 的引脚不是全部都能随便用，下面这些务必避开：

| 引脚 | 用途 | 建议 |
| --- | --- | --- |
| **GPIO19 / GPIO20** | 原生 USB D− / D+ | **绝对不要接外设** |
| GPIO26–GPIO32 | 多数模组接 SPI Flash / PSRAM | 不要使用 |
| **GPIO33–GPIO37** | N16R8 / N8R8 等 8MB Octal PSRAM 模组被 Octal PSRAM 占用 | 不要使用（v4 / v5 的 TFT 已避开） |
| GPIO0 | BOOT 按键 / 启动模式 | 不要接外设，避免上电拉低 |
| GPIO45 / GPIO46 | 启动 strapping 引脚 | 不建议接外设 |
| GPIO43 / GPIO44 | UART0 TX / RX（调试串口） | 尽量留给调试 |
| GPIO1、GPIO39–42、GPIO47 | v4.0.0 / v5.x 主屏 TFT（BLK / SCL / MOSI / CS / DC / RST） | 接 TFT 后不要再接其他外设（SCL/MOSI/DC/RST 可与副屏并联） |
| GPIO38、GPIO48 | v5.10.3 副屏 TFT（CS / BLK） | 接副屏后不要再接其他外设；部分开发板 GPIO48（或 GPIO38）接板载 RGB 灯 |
| **GPIO3** | 启动 strapping（JTAG 信号源） | 本工程用于编码器 B 相，见下 |

### 关于 GPIO3（编码器 B 相）

- GPIO3 是 ESP32-S3 的 strapping 引脚之一。
- 正常使用时没有问题，但**上电/复位瞬间不要按住编码器**，
  也不要让 DT 被持续拉低，否则可能影响启动时的 JTAG 信号源选择。
- 如果遇到偶发启动异常，可以把编码器 B 相换到其他空闲 GPIO
  （例如 GPIO38 等；注意 GPIO39–42、47、1 已被主屏 TFT 占用，v5.10.3 起 GPIO38 / GPIO48 默认给副屏 TFT（`TFT2_ENABLE 0` 才释放），GPIO48 在部分开发板上接板载 RGB LED），
  并同步修改固件里的 `ENC_DT_PIN`。
- 绝大多数情况下不需要改，正常插拔 USB 即可。

### 其他

- 所有输入都是 **3.3V 逻辑**，不要输入 5V。
- 不要用引脚直接驱动电机、继电器、大功率 LED 或喇叭。
- 长线、多设备共地时，确保所有 GND 可靠连接。
- 如果使用带 PSRAM 的模组，确认 Arduino IDE 里 `PSRAM` 选项与实际板子一致：
  v4 / v5 的离屏画布优先使用 PSRAM，N16R8 / N8R8 请选 `OPI PSRAM`（`PSRAM=opi`）。
- v5.0.0+ 还必须把 Arduino IDE 的 `Partition Scheme` 选为 **`Huge APP (3MB No OTA/1MB SPIFFS)`**（`PartitionScheme=huge_app`），否则固件约 1.48MB 超出默认 1.25MB 应用分区上限，编译报 `Sketch too big`。
- v5.x 的 WiFi 只用芯片内置 2.4GHz 射频与模组自带天线，不需要外接天线，也不占用 GPIO；离路由器太远 / 金属遮挡会表现为信号弱或连接失败。
  游戏模式（UDP 20778）要求电脑与设备在同一局域网且路由器未开启客户端隔离（AP Isolation）。

---

## 13. 接线故障速查

| 现象 | 可能原因 | 处理 |
| --- | --- | --- |
| 某个按键一直触发 / 计数乱跳 | 按键接错成常闭、引脚接错、GND 不良 | 万用表测按下/松开通断，确认接的是 GPIO 与 GND |
| 所有按键都没反应 | 公共 GND 没接、固件没跑起来 | 检查 GND，串口发 `PING` 看是否 `PONG` |
| 模式开关无反应 | 开关公共端没接 GND、档位接错 | 用万用表测档位通断 |
| 两个 LED 同时亮且不随开关变化 | 处于 NEUTRAL 或 ERROR | NEUTRAL 正常；若开关在两端仍同时亮，检查是否两个引脚都被拉低 |
| LED 不亮 | 极性接反、没串电阻、GPIO 接错 | 交换 LED 极性，确认 GPIO10/11 |
| LED 很暗或板子发热 | 限流电阻过小 / 短路 | 立即断电，检查电阻与焊接 |
| 编码器方向相反 | A/B 接反 | 对调 GPIO2/GPIO3 两根线 |
| 编码器转很多格才动一次 | 编码器类型/跳变数不匹配 | 本固件按 4 次跳变一格；确认是 EC11 类编码器 |
| 编码器短按没动作 / 双击不切页 / 长按不打开系统菜单（v4 不切页） | 按键脚没接 GPIO14 与 GND、模块没有 SW、双击间隔过长或按住不足 0.65 秒 | 检查 GPIO14 接线；v5.1 双击间隔需 ≤0.32 秒（单击动作会延后约 0.32 秒）；长按需持续 ≥ 0.65 秒；菜单里也可选“显示页面”切页 |
| 蜂鸣器不响 | 接成了有源蜂鸣器、极性反、GPIO 错 | 换无源蜂鸣器，确认 GPIO21 |
| 蜂鸣器一直响 | 引脚短路到 GND / 固件未启动 | 断电检查接线 |
| 插 USB 电脑不识别 | 充电线、USB 口选错、GPIO19/20 被占用 | 换数据线，插原生 USB 口，检查 19/20 |
| 能打字但没有 COM 口 | Arduino USB Mode 选错 | 见 `usage.zh-CN.md` 第 3.1 节 |
| 编译报 `LovyanGFX.hpp: No such file or directory` | 没装 LovyanGFX 库 | 库管理器安装 **LovyanGFX by lovyan03**（v1.2.28 验证） |
| 编译报 `Sketch too big` / 固件超出默认分区 | 分区选成了默认 1.25MB（v5.8.2 固件约 1.48MB） | `Partition Scheme` 改为 `Huge APP (3MB No OTA/1MB SPIFFS)`（`PartitionScheme=huge_app`）后重新编译 |
| 屏幕完全不亮 / 白屏 | `VCC`/`GND` 接错或接了 5V、SPI 线接错、`BLK` 悬空 | 确认 3.3V 供电、GND 共地、SCL=39 / SDA=40 / CS=41 / DC=42 / RES=47 / BLK=1，`DISP?` 看 `present` |
| 屏幕亮但一直重启 / 花屏 | `PSRAM` 选项与模组不符（N16R8 / N8R8 必须 `OPI PSRAM`）、杜邦线过长 | 改 `PSRAM = OPI PSRAM`，缩短排线；检查是否误用了 GPIO33–37 |
| 画面上下颠倒或竖屏 | `TFT_ROTATION` 不匹配 | 改 `TFT_ROTATION`（默认 `1`，颠倒试 `3`）后重新编译 |
| 出现花屏 / 颜色错乱（换线后） | v5.2.0 默认 SPI 40MHz 对超长杜邦线偏快 | 把固件开头 `TFT_SPI_WRITE_HZ` 改回 `27000000` 后重新编译，并缩短排线 |
| 颜色反相（底片色） | 模块 LCD 反相设置不同 | 改 `TFT_INVERT_COLOR 1` |
| 红色和蓝色互换（红显示成蓝、黄显示成青） | 模块 RGB/BGR 顺序不同（v5.3.0 默认 0 时本批模块会出现；v5.3.1 已改为 1） | 在固件开头把 `TFT_RGB_ORDER` 在 `0` / `1` 之间切换（当前 v5.3.1 默认 `1`） |
| 屏幕边缘有花屏 / 画面偏移 | 模块显存偏移不同 | 微调 `TFT_OFFSET_X`（常见 0 或 2）、`TFT_OFFSET_Y`（常见 0 或 1） |
| 背光不能调 / 亮度 0 后全黑 | PWM 背光或亮度设为 0 | 用配置工具或 `DISP bright=80` 恢复；不用调光时 BLK 接 3V3 并设 `TFT_BL_PIN -1` |
| 副屏不亮 / 白屏（v5.10.3） | 副屏 `CS` 没接 GPIO38、`BLK` 没接 GPIO48（或悬空）、共用线没并联、固件 `TFT2_ENABLE` 为 0 | 检查副屏 `CS→GPIO38`、`BLK→GPIO48`，`SCL/SDA/DC/RES` 与主屏并联、`VCC` 接 3V3；`DISP?` 看 `present` 与 `secondPage`，`INFO?` 看 `display.second` 是否为 `true`、caps 是否含 `second-screen` |
| 副屏和主屏显示一样 / 不会常驻 | `secondPage = -1`（默认跟随主屏镜像） | 长按编码器 →「副屏常驻」选页面，或发 `DISP second=clock` 等；`DISP?` 确认 `secondPage` 为 0–7、`secondMirror:false`；`DISP second=follow` 恢复镜像 |
| 副屏画面花屏 / 颜色错乱 | 两块屏并联后杜邦线过长、40MHz SPI 偏快 | 缩短排线（≤15cm），或把 `TFT_SPI_WRITE_HZ` 改回 `27000000` 重新编译；主屏仍正常而仅副屏异常时优先检查副屏 `CS`/`BLK` 接线 |
| 副屏过曝 / 明显比主屏亮（v5.10.4） | 副屏模块背光效率 / 限流电阻与主屏不同（GPIO48 PWM 调光本身正常：亮度 0 时两块屏都熄灭） | 默认副屏背光比例 50%；仍偏亮用 `DISP bright2=40` 等调低，偏暗调高（0–100，写入 NVS `dispBright2`）；配置工具「屏幕显示」→「副屏背光比例」滑杆同样可调；`DISP?` 看 `secondBright`；若副屏 `BLK` 直接接 3V3 或与主屏共用 GPIO1，则无法单独缩放 |
| 接副屏后开发板板载 RGB 灯一直亮白色 / 不灭（或灯效不生效） | v5.10.5 及更早固件没有 RGB 代码，副屏背光在共用引脚 GPIO48 上用 12kHz PWM 调光，会被 WS2812 当成连续“1”位锁存为全白；v1.1 板的灯可能接在 GPIO38（与副屏 CS 共用） | 升级到 **v5.10.6** 固件：共用引脚改 1kHz PWM（≤70%）+ 仅发帧 ~35µs 临时切 GPIO，开机发黑帧清灯，`RGB?` 应返回 `pin:48,share:"bl"`；RGB 实际在 GPIO38 的板子把固件头部 `RGB_LED_PIN` 改为 `38` 重新编译；不想用灯设为 `-1` 或 `RGB_LED_ENABLE 0`。详见 8.5.1 |
| 电脑状态 / 动画页一直是等待提示 | 没运行 `pc-agent.py`，或串口被配置工具占用 | 关闭占用串口的程序后运行 `python pc-tool/pc-agent.py`（详见 `usage.zh-CN.md` 5.5）；想与配置工具共存用 `--yield-port` |
| 屏幕不显示 WiFi / 天气 / 时间，NET 页提示未配置 | 未在配置工具填写 WiFi，或连接失败 | 在“WiFi 与在线数据”卡片填写 SSID / 密码并点“保存并应用 WiFi”；发 `WIFI?` 看 `state` / `err`（详见 `usage.zh-CN.md` 5.2） |
| WiFi 一直“连接失败” | SSID / 密码错误、路由器为 5GHz-only、信号弱 | 仅支持 2.4GHz；重新扫描并核对密码；看 `WIFI?` 的 `failures` / `err`；单次超时 25 秒、失败后每 15 秒自动重试 |
| 在线天气不刷新 / AQI 显示 `--` | WiFi 未连接、在线天气开关关闭、正在推 GIF，或空气质量接口失败 | 确认 `WIFI?` 的 `state` 为 `connected` 且 `wx` 为 `true`；失败 30 秒后自动重试；v5.8.2 在后台任务获取（`WIFI?` 的 `wxFetching` 可看进行中），推流 / 手柄游戏页期间暂停发起新刷新；空气质量失败只影响 AQI / PM2.5 |
| 时间显示 `--` / 时间不对 | NTP 未同步，或 `tz` 不是合法 POSIX 规则 | 连上 WiFi 后等几秒；`WIFI?` 看 `timeSynced`；`tz` 用 `CST-8` 这类 POSIX 写法（不是 `UTC+8`） |
| 从键盘映射拨到手柄档位不切换（屏幕 / LED 仍键盘映射） | 模式开关公共端 / GPIO9 接线不通，GPIO9 未拉低；或旧固件偶发误判 | 发 `STATUS?` 看 `pin8`/`pin9`（v5.2.0+）：手柄档应为 `pin8=1,pin9=0`；若 `pin9` 恒为 `1` 请检查开关公共端 GND、GPIO9 导线 / 焊点 / 开关触点；v5.2.0 已把模式采样改为 3 次多数表决 |
| 看不到“游戏模式”页 | 当前不是手柄（GAMEPAD）模式 | 把模式开关拨到手柄档位（GPIO9 接 GND）；进入手柄模式自动显示游戏页，其他模式下列表 / 双击 / `DISP` 都会跳过并拒绝 |
| 游戏页一直“等待游戏启动…”（DiRT） | 没收到 DiRT Rally 2.0 UDP 遥测（端口 20778） | 确认 `WIFI?` 为 `connected` 且 NET 页有 IP；遥测发送端目标设为「设备 IP:20778」（或 SimHub UDP Forward 目标为设备当前 IP:20778）；同一局域网、关闭 AP 隔离、防火墙放行；`DISP?` 的 `gameDirt` 应为 `true`（详见 `usage.zh-CN.md` 5.4） |
| 欧卡2 一直“等待欧卡2数据…” | 没收到 UDP 20779 或 `pc-agent.py` 未运行 / 插件缺失 | 确认 `WIFI?` 的 `ip` 已自动填入 `pc-agent.py` 日志“游戏遥测目标设备 IP”；ETS2 目录 `bin\win_x64\plugins` 有遥测 DLL；进入驾驶后 `DISP?` 的 `gameEts2` 应为 `true`（详见 `usage.zh-CN.md` 5.4） |
| CS2 一直“等待 CS2 数据…” | GSI 未生效或 `pc-agent.py` 未运行 | 确认 `pc-agent.py` 日志“CS2 GSI 监听: http://127.0.0.1:3052”并写入了 `game\csgo\cfg\gamestate_integration_macropad.cfg`；**重启 CS2** 后进入对局；`DISP?` 的 `gameCs2` 应为 `true`（详见 `usage.zh-CN.md` 5.4） |
| 自定义图片 / GIF 颜色错乱 | v5.2 固件推帧字节序写反 | 升级到 v5.3.0 固件（`displayPushAnimFrame` 改为 `swapBytes=false`）；在线工具 `Ctrl+F5` 刷新到 v5.3.0 |

---

## 14. 与固件/文档的对应关系

- 引脚定义：`ESP32-S3-MacroPad.ino` 开头（约第 62–92 行：按键 / 模式 / LED / 蜂鸣器 / 编码器 / TFT 引脚与微调宏，v5.1.0 新增常量后行号略有下移）。
- 模式判断：`readModeFromPins()`（v5.2.0 每次连续读 3 次取多数）/ `updateMode()`（30ms 轮询 + 3 次稳定采样）；模式切换时 `displaySyncModeChange()` 负责进入手柄自动显示游戏页 / 离开手柄恢复普通页；`STATUS?` 的 `pin8`/`pin9` 返回两脚原始电平便于排查接线。
- 主题绘制辅助（v5.2.0）：`drawBackdrop()` / `backdropColorAt()` / `fillBackdropRect()`（深蓝渐变背景）、`drawCard()` / `drawCardGlow()`（圆角卡片）、`drawBar()`（圆角渐变进度条）、`drawHeader()` / `drawMenuHeader()`（图标顶栏 + 页码 / 信息胶囊）、`drawHintCenter()`（底部药丸提示）、`blend565()`（颜色插值）。
- 编码器：`encoderISR()` / `processEncoderRotation()`；
  中间按键：`scanEncoderSwitch()`（常态双击判定 / 单击挂起，菜单内调用 `menuShortPress()`）、`processEncoderSwitchPending()`（双击窗口结束后执行单击动作）、
  `processEncoderSwitchLong()`（长按打开菜单 / 菜单返回，阈值 `ENC_SW_LONG_PRESS_MS = 650`；双击窗口 `ENC_SW_DOUBLE_CLICK_MS = 320`）。
- 蜂鸣器：`beepKey()`，频率 `2200Hz`，时长 `28ms`；开机动画旋律在 `bootAnimation()` 内（`bootLedPattern()` 统一 LED 节奏，`bootDrawStyle()` 按 `bootStyle` 分派 4 种画面）。
- 开机动画（v5.8.2）：`bootAnimation()` 固定播放，`bootStyle` 0–3 对应 `bootDrawFrame()`（经典霓虹）/ `bootDrawMinimal()` / `bootDrawTerminal()` / `bootDrawPixel()`，时长 5000 / 3200 / 3600 / 3200ms，蜂鸣器音符 18 / 5 / 7 / 8 个；已移除 `bootAnimEnabled` 与“跳过开机动画”。
- 后台天气与看门狗（v5.8.2）：`weatherTaskMain()`（core 0 独立任务，`wxMutex` / `wxReqSnapshot` / `wxResult` 与配置代次 `wxConfigGeneration`）、`wxDecodeResult()`；`watchdogInit()` / `watchdogFeed()`（15 秒任务看门狗）；`resetDiagInit()` / `resetDiagBootSettled()`（`bootCount` / `crashStreak` / `safeMode`）；`initUsbIdentity()` 设置 USB 厂商名 / 产品名 / 序列号 `MP-xxxxxxxxxxxx`。
- TFT 驱动：`MacroPadDisplay` 类（LovyanGFX `Panel_ST7735S` + `Bus_SPI` + `Light_PWM`）；
  初始化与设置：`displayInit()` / `displayLoadSettings()` / `displaySaveSettings()` / `displayApplyBrightness()`；
  副屏常驻（v5.10.3）：`tft2`（`TFT2_CS_PIN=38` / `TFT2_BL_PIN=48`，`TFT2_ENABLE` 默认 1，`init_without_reset()` 初始化）、`canvas2` 独立离屏画布、`secondPage`（NVS `dispPage2`，`-1` 跟随主屏镜像 / `0..7` 固定页面）、`secondScreenTick()` 独立刷新、`displaySetSecondPage()`、`displayPushAnimFrameFrom()`；菜单选择器 `drawMenuSecondSelect()`（`UI_SECOND_SELECT`），串口 `DISP second=...` / `DISP?` 的 `secondPage/secondPageName/secondMirror`；v5.10.4 副屏背光缩放：`secondBrightPct`（NVS `dispBright2`，默认 `TFT2_BRIGHT_DEFAULT = 50`）、`displayApplyBrightness()` 内分别写 `tft` / `tft2`、串口 `DISP bright2=...` / `DISP?` 的 `secondBright` / caps `second-bright`；
   板载 RGB 灯（v5.10.6）：`RGB_LED_ENABLE` / `RGB_LED_PIN`（48 共用副屏背光 / 38 共用副屏 CS / -1 关闭）、`rgbShareTft2Bl()` / `rgbShareTft2Cs()`、`rgbInit()`（`displayInit()` 末尾改挂 LEDC 通道 7 / 1kHz 并发送黑帧）、`rgbTick()`（`loop()` 中 `musicTick()` 之后）、`rgbSendFrame()` / `rgbSendBit()`（GPIO 位翻转 + 320µs 锁存）、`rgbApplySettings()`、`cmdRgbQuery()` / `cmdRgb()`（`RGB?` / `RGB ...`）、`RGB_BL_MAX_LEVEL`（`displayApplyBrightness()` 限幅）；菜单 `MI_RGBMODE / MI_RGBMUSIC / MI_RGBBRIGHT / MI_RGBCOLOR`；NVS `rgbMode / rgbColor / rgbBright / rgbMusic`；
  页面管理与切页：`pageAllowedForCurrentMode()` / `nextAllowedPage()` / `displaySetPage()` / `cycleDisplayPage()`；
  页面绘制：`drawCurrentPage()`、`drawStatusPage()`、`drawPcPage()`、`drawWeatherPage()`、`drawAnimPage()`、`drawBuiltinAnim()`、`drawNetPage()`，
  以及游戏中心 `drawGamePage()`（分发 DiRT / 欧卡2 / CS2）、DiRT `drawGameWaiting()` / `drawGameDashboard()` / `gameDrawCarRear()`、`drawEts2Waiting()` / `drawEts2Dashboard()`、`drawCs2Waiting()` / `drawCs2Dashboard()`；内置动画 `drawAnimRain()` / `drawAnimCompile()` / `drawAnimWave()` / `drawAnimStars()` / `drawAnimBounce()`；
  刷新与启动画面：`displayTick()` / `drawSplashFrame()` / `displaySplashProgress()`；
  中文绘制与截断：`cnFont()`（`lgfx::fonts::efontCN_12`）/ `fitUtf8()`。
- 系统菜单：`menuOpen()` / `menuRotate()` / `menuShortPress()` / `menuLongPress()` / `menuActivate()` / `drawMenuScreen()`
  （UI 状态 `UI_NORMAL / UI_MENU / UI_PAGE_SELECT / UI_SECOND_SELECT / UI_EDIT / UI_CONFIRM`；页面选择子页面 `drawMenuPageSelect()` 只列出当前模式可用页；v5.10.3 副屏常驻子页面 `drawMenuSecondSelect()` 含「跟随主屏 / 镜像」与 8 页卡片）。
- 开机动画风格：`bootAnimation()`（`BOOT_STYLE_COUNT = 4`，NVS `bootStyle`，菜单第 8 项 / `BOOT style=0..3|next|prev` 切换；固定播放，不可关闭）。
- 游戏中心遥测：`gameTick()`（WiFi 已连接时监听 UDP `GAME_UDP_PORT = 20778` DiRT 原始包与 `PCGAME_UDP_PORT = 20779` pc-agent 的 ETS2/CS2 紧凑包 `PcGameEts2Packet` 48B / `PcGameCs2Packet` 36B）、
  `gameTelemetryFresh()` / `ets2TelemetryFresh()` / `cs2TelemetryFresh()` / `gameSelTelemetryFresh()`、`gameUdpStart()` / `gameUdpStop()`、`gameSelectSet()` / `gameCycleSel()` / `gameExitToNormalPage()`；
  数据刷新在 `loop()` 中 `wifiTick()` 之后、`weatherTick()` / `displayTick()` 之前。
- 内置动画预设：`animPreset`（NVS `animPreset`，0–4）、`drawBuiltinAnim()` 分发、`animPresetNameCn()` / `animPresetShortCn()` / `animPresetAccent()`；`cmdAnim()` 处理 `ANIM preset=...`。
- WiFi / 在线数据：`wifiTick()`（非阻塞状态机：25 秒连接超时 / 15 秒重试 / 2 秒掉线重连）、`startNtpSync()`、`weatherTick()`、
  `fetchWifiWeather()` / `fetchAirQuality()` / `resolveLocation()`、`loadSystemSettings()` / `saveNetSettings()`；
  串口命令：`cmdWifiQuery()` / `cmdWifi()` / `cmdWifiScan()` / `cmdWifiConnect()` / `cmdWifiReset()` / `cmdWifiRefresh()`，
  以及 `cmdDisp()` / `cmdDispQuery()` / `cmdWeather()` / `cmdWeatherQuery()` / `cmdInfo()`。
- 烧录与 USB 设置：`usage.zh-CN.md` 第 3 节。
- TFT 屏幕、系统菜单、开机动画、设备端 WiFi、游戏模式与 `pc-agent.py`：`usage.zh-CN.md` 第 5 节。
- 串口协议（`DISP?` / `WIFI?` / `WIFI ...` / `WEA` 等）：`usage.zh-CN.md` 第 8 节。
- 配置工具使用：`usage.zh-CN.md` 第 7 节。
