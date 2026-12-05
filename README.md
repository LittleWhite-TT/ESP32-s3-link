# ESP32-S3 MacroPad

**一台完全离线、只用 USB 的 3 模式宏键盘 / 手柄。**
无需 WiFi、无需装驱动、无需上位机，插上线就能用；改键时用 Chrome/Edge 打开一个网页即可。

[![MCU](https://img.shields.io/badge/MCU-ESP32--S3-blue)](https://www.espressif.com/)
[![USB](https://img.shields.io/badge/USB-HID%20%2B%20CDC-success)]()
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)
[![Docs](https://img.shields.io/badge/Docs-%E4%B8%AD%E6%96%87-informational)](docs/usage.zh-CN.md)

> 这是“增高架按键项目”的 USB 免 WiFi 版本：
> 保留原来的 3 模式、10 键、旋转编码器、蜂鸣器、双击/长按和自定义宏，
> 但彻底移除 WiFi / WebServer，所有配置改走 USB 串口。

---

## 目录

- [功能特性](#功能特性)
- [三种模式](#三种模式)
- [仓库结构](#仓库结构)
- [快速开始](#快速开始)
  - [1. 准备硬件](#1-准备硬件)
  - [2. 烧录固件（关键）](#2-烧录固件关键)
  - [3. 连接配置工具](#3-连接配置工具)
- [硬件接线](#硬件接线)
- [配置工具](#配置工具)
- [串口协议](#串口协议)
- [常见问题](#常见问题)
- [文档](#文档)
- [许可证](#许可证)

---

## 功能特性

- **完全离线**：不连 WiFi、不开热点、不需要路由器，插 USB 即用。
- **USB HID**：原生 USB 键盘 + 多媒体键 + 游戏手柄。
- **10 个可编程按键**：每个按键可单独配置功能。
- **3 种工作模式**：宏按键 / 手柄 / 键盘映射，用三档开关切换。
- **旋转编码器**：支持旋转 + 按下，每个模式可独立配置。
- **双击 / 长按**：每个按键可配置额外动作。
- **自定义快捷键**：最多 20 组，可分配给任意按键。
- **蜂鸣器反馈**：按键、模式切换、编码器都有提示音，可关闭。
- **配置保存在 NVS**：断电不丢，刷固件通常也不会清空。
- **网页配置工具**：单文件 HTML，用 Chrome / Edge 的 Web Serial 直接读写设备。
- **开源**：MIT 许可证，欢迎修改和二次开发。

---

## 三种模式

| 模式 | 模式开关 | 行为 |
| --- | --- | --- |
| **MACRO** | GPIO8 接 GND | 每个按键执行预设宏 / 媒体键，编码器默认调音量 |
| **GAMEPAD** | GPIO9 接 GND | 10 个按键变成 USB HID 手柄按钮 |
| **NEUTRAL** | 两个都不接 | 每个按键执行自定义键盘映射 |
| **ERROR** | 两个都接 GND | 接线错误，两个 LED 同时亮 |

> 模式开关使用 **单刀三掷、中间断开**（`ON-OFF-ON`）开关，
> 公共端接 GND，两个档位分别接 GPIO8 / GPIO9。

---

## 仓库结构

```text
ESP32-s3-link/
├── firmware/
│   └── ESP32-S3-MacroPad/
│       └── ESP32-S3-MacroPad.ino   # 固件（Arduino IDE 打开这个）
├── pc-tool/
│   └── config-tool.html            # 电脑端配置工具（Chrome / Edge）
├── docs/
│   ├── usage.zh-CN.md              # 使用说明：烧录、连接、配置、排障
│   └── wiring.zh-CN.md             # 硬件接线：引脚表、BOM、接线图
├── LICENSE
└── README.md
```

> Arduino IDE 要求 **文件夹名与 `.ino` 文件名一致**，
> 所以固件放在 `firmware/ESP32-S3-MacroPad/` 目录下，直接打开即可。

---

## 快速开始

### 1. 准备硬件

- 一块 **ESP32-S3** 开发板（必须支持原生 USB，如 ESP32-S3-DevKitC-1、YD-ESP32-S3）
- 10 个轻触按键
- 1 个三档开关（`ON-OFF-ON`）
- 1 个带按键的旋转编码器（EC11 或 KY-040）
- 2 个 LED + 220–330Ω 电阻
- 1 个 3.3V 无源蜂鸣器
- 一根 **USB 数据线**（不是纯充电线）

完整 BOM 和接线图见 **[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**。

### 2. 烧录固件（关键）

用 Arduino IDE 打开：

```text
firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
```

安装 **ESP32 by Espressif Systems** 开发板包（本工程使用 3.3.x 构建），
然后选择开发板 **ESP32S3 Dev Module**，并务必设置：

| 选项 | 必须选择 |
| --- | --- |
| **USB Mode** | **USB-OTG (TinyUSB)** |
| **USB CDC On Boot** | **Enabled** |

> **这是最容易踩的坑。**
>
> 固件的 HID 基于 TinyUSB。如果 `USB Mode` 选成
> `Hardware CDC and JTAG`，会出现 **键盘/手柄能用，但设备管理器里没有 COM 口**，
> 配置工具就无法连接。
>
> 只有同时满足 `USB Mode = USB-OTG (TinyUSB)` 和
> `USB CDC On Boot = Enabled`，同一个 USB 口才会同时出现 HID 和 `COMx`。

上传前关闭配置工具页面、Arduino 串口监视器等占用串口的程序。
如果上传时找不到端口：按住 **BOOT** → 点一下 **RESET** → 松开 **BOOT**，再上传。

### 3. 连接配置工具

1. 确认设备管理器 → **端口 (COM 和 LPT)** 中出现 `USB 串行设备 (COMx)`。
2. 用 **Chrome 或 Edge** 打开 `pc-tool/config-tool.html`。
3. 点击右上角 **“连接设备”**，选择带 USB 标识的 `COMx`（不要选 `COM1`）。
4. 连接成功后即可改键、配置宏、备份/恢复、恢复出厂。

> 也可以直接双击打开 HTML；如果浏览器提示不支持 Web Serial，
> 在 `pc-tool` 目录执行 `python -m http.server 8000`，
> 然后访问 `http://localhost:8000/config-tool.html`。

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

所有按键、开关、编码器按键都使用 **内部上拉，按下为低电平**，
不需要外接上拉电阻。

> **不要使用 GPIO19 / GPIO20**（原生 USB D− / D+），
> **不要使用 GPIO26–GPIO32**（Flash / PSRAM）。
> GPIO3 是 strapping 引脚，本工程用于编码器 B 相，上电瞬间不要按住编码器。
>
> 详细说明、接线图、BOM、装配顺序和故障速查：
> **[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**

---

## 配置工具

`pc-tool/config-tool.html` 是一个**单文件网页**，不需要安装任何软件：

| 页面 | 功能 |
| --- | --- |
| 宏按键 | 给 10 个按键分配宏 / 媒体键；配置编码器旋转与按下 |
| 键盘映射 | 点“学习”后直接按电脑键盘组合键，或手动选择修饰键 + 按键 |
| 自定义快捷键 | 新建最多 20 组“名称 + 组合键”，再分配给按键 |
| 高级触发 | 为每个按键配置双击、长按动作 |
| 声音 | 开关蜂鸣器、测试提示音 |
| 设备 / 备份 | 查看状态、导出/导入 JSON、恢复出厂 |

> **COM 口是独占的**：使用配置工具时，请关闭 Arduino 串口监视器、
> Windows 辅助程序、串口调试助手以及其他配置工具标签页。
>
> 更新 HTML 后如果界面没变，按 **`Ctrl + F5`** 强制刷新。

---

## 串口协议

配置工具通过 USB 串口发送**一行一条**文本命令，波特率 `115200`。

常用命令：

| 命令 | 作用 |
| --- | --- |
| `PING` | 返回 `PONG`，用于测试连接 |
| `INFO?` | 读取固件版本、构建日期、配置版本 |
| `STATUS?` | 读取当前模式、运行时间、堆内存、按键状态 |
| `BTN?` | 读取 10 个按键的按下状态与计数 |
| `MACRO?` / `MACRO macro` | 读取 / 切换模式 |
| `MAPS?` | 读取 10 个键盘映射 |
| `CUSTOMS?` | 读取自定义快捷键 |
| `ADV?` | 读取双击/长按配置 |
| `SOUND?` / `SOUND 1` / `SOUND 0` | 读取 / 开关蜂鸣器 |
| `SAVE ...` | 保存宏按键 / 编码器配置 |
| `SETMAP ...` / `CLEARMAP ...` | 设置 / 清除键盘映射 |
| `CUSTOMSAVE ...` / `CUSTOMDEL ...` | 新建 / 删除自定义快捷键 |
| `ADVSAVE ...` | 保存双击/长按 |
| `FACTORY` | 恢复出厂并重启（会清空配置） |

返回约定：

- 成功：`OK`
- 失败：`ERR:原因`
- 数据：`JSON:{...}`（单行）
- 事件：`SOUND:...`、`BTN_ACTION ...`、`BRIGHTNESS:n`、`WHEEL:n`

完整协议见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 7 节。

---

## 常见问题

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 只有 HID 键盘/手柄，没有 `COMx` | `USB Mode` 选成了 `Hardware CDC and JTAG` | 改成 `USB-OTG (TinyUSB)`，`USB CDC On Boot = Enabled`，重新烧录 |
| 有 `COMx`，但提示“设备无响应” | 选错 COM 口 / 固件没跑起来 | 串口监视器发 `PING`，应返回 `PONG` |
| 提示“串口被占用” | 串口监视器 / 辅助程序 / 多个标签页 | 关闭占用程序，断开重连，必要时 F5 |
| 提示“选中的是电脑自带串口（COM1）” | ESP32 的 USB 串口还没出现 | 先解决“没有 COMx” |
| 上传时找不到端口 | 没进下载模式 | BOOT + RESET 后重试 |
| 页面还是旧功能 | 浏览器缓存 | `Ctrl + F5` |
| 某个按键乱跳 / 一直触发 | 按键接错或 GND 不良 | 万用表检查通断，确认接 GPIO 与 GND |
| 编码器方向相反 | A/B 接反 | 对调 GPIO2 / GPIO3 两根线 |

更多排障见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 9 节和
**[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)** 第 12 节。

---

## 文档

- **[使用说明 docs/usage.zh-CN.md](docs/usage.zh-CN.md)**：烧录设置、连接流程、配置、串口协议、完整 FAQ。
- **[硬件接线 docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**：引脚表、按键/模式开关/编码器/LED/蜂鸣器接法、BOM、装配顺序、GPIO 注意事项。

---

## 开发说明

- 固件基于 Arduino-ESP32 3.x，使用 `Preferences`（NVS）保存配置。
- HID 使用 TinyUSB：`USBHIDKeyboard`、`USBHIDConsumerControl`、`USBHIDGamepad`。
- 配置协议与旧 WiFi 版保持一致，仅把传输层从 HTTP 换成 USB 串口。
- 修改引脚后，请同步更新 `docs/wiring.zh-CN.md` 和本文的引脚表。

欢迎提交 Issue 或 PR：
<https://github.com/LittleWhite-TT/ESP32-s3-link>

---

## 许可证

本项目使用 **MIT License**，详见 [LICENSE](LICENSE)。

你可以自由使用、修改、分发，包括商业用途，但请保留版权声明。
