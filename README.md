# ESP32-S3 MacroPad

**一台完全离线、只用 USB 的 3 模式宏键盘 / 手柄。**
无需 WiFi、无需上位机，插上线就能用；改键时用 Chrome/Edge 打开一个网页即可。
原生 USB 板免驱；CH340 / CP2102 板需要先装一次 USB 转串口驱动。

[![MCU](https://img.shields.io/badge/MCU-ESP32--S3-blue)](https://www.espressif.com/)
[![USB](https://img.shields.io/badge/USB-HID%20%2B%20CDC-success)]()
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)
[![Version](https://img.shields.io/badge/version-v3.0.0-blue)](CHANGELOG.md)
[![Docs](https://img.shields.io/badge/Docs-%E4%B8%AD%E6%96%87-informational)](docs/usage.zh-CN.md)

> **当前版本 v3.0.0** · 更新记录见 [CHANGELOG.md](CHANGELOG.md) · 旧版本全部保留，见 [docs/VERSIONS.md](docs/VERSIONS.md)
>
> 每个版本都会同时打 git tag 并归档到 `firmware/archive/`、`pc-tool/archive/`，**升级不会覆盖上一版**。

> 这是“增高架按键项目”的 USB 免 WiFi 版本：
> 保留原来的 3 模式、10 键、旋转编码器、蜂鸣器、双击/长按和自定义宏，
> 但彻底移除 WiFi / WebServer，所有配置改走 USB 串口。

> **在线使用（GitHub Pages）：**
> <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
>
> 用 Chrome / Edge 打开后点“连接设备”即可，不需要下载 HTML。
>
> 只想看看界面？打开 **`?demo=1`**（[演示模式](https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html?demo=1)），不会连接设备。
>
> 烧录的是旧固件？在线工具标题下方有 **“界面版本”** 下拉框，可以在同一链接内切到对应的 `v2.0-usb` 界面；
> 用 v3.0.0 界面连接旧固件时，页面顶部也会自动提示一键切换。

---

## 目录

- [功能特性](#功能特性)
- [三种模式](#三种模式)
- [仓库结构](#仓库结构)
- [第一次使用：环境准备](#第一次使用环境准备)
  - [1. 安装 Arduino IDE](#1-安装-arduino-ide)
  - [2. 安装 ESP32 开发板包](#2-安装-esp32-开发板包)
  - [3. 安装 USB 转串口驱动](#3-安装-usb-转串口驱动)
  - [4. 选择开发板和端口](#4-选择开发板和端口)
  - [5. 首次上传](#5-首次上传)
  - [6. 首次检查清单](#6-首次检查清单)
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
- **双击 / 长按**：每个按键可配置额外动作，宏模式与键盘映射模式都生效。
- **自定义快捷键**：最多 20 组，可分配给任意按键（两种模式通用）；支持可视化键盘与直接按键录制。
- **手柄按键可重映射**：10 个实体按键可映射成任意 HID 手柄按钮（含 Start / Select / L3 / R3），也可设为不发送。
- **原生鼠标滚轮**：编码器可直接输出滚轮、横向滚动，不需要任何上位机程序。
- **编码器可当手柄用**：旋转编码器可输出左摇杆左右或十字键左右，适合当菜单翻页。
- **改键时自动锁定**：网页连接设备后按键不会发到电脑，可以放心按。
- **布局总览**：网页里一眼看到当前模式下每个键、编码器的作用，按实体键会实时高亮。
- **预设模板**：办公 / 媒体 / 游戏三套布局一键应用，也可导出 JSON 分享给别人。
- **演示模式**：打开 `?demo=1` 就能不接设备预览整套界面。
- **蜂鸣器反馈**：按键、模式切换、编码器都有提示音，可关闭。
- **配置保存在 NVS**：断电不丢，升级固件会自动迁移，不会清空。
- **网页配置工具**：单文件 HTML，用 Chrome / Edge 的 Web Serial 直接读写设备。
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
│   │   └── ESP32-S3-MacroPad.ino   # 当前版本固件（Arduino IDE 打开这个）
│   └── archive/                    # 冻结的历史大版本，原样保留，可直接打开烧录
│       ├── v2.0-usb/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
│       └── v3.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
├── pc-tool/
│   ├── config-tool.html            # 电脑端配置工具（Chrome / Edge）
│   └── archive/                    # 冻结的历史大版本配置工具
│       ├── v2.0-usb/config-tool.html
│       └── v3.0.0/config-tool.html
├── docs/
│   ├── usage.zh-CN.md              # 使用说明：烧录、连接、配置、排障
│   ├── wiring.zh-CN.md             # 硬件接线：引脚表、BOM、接线图
│   └── VERSIONS.md                 # 版本保留策略与回滚方法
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
- [ ] CH340 / CP2102 板已安装对应驱动
- [ ] 使用的是 **USB 数据线**，不是纯充电线
- [ ] 设备管理器能看到 `COMx`
- [ ] Board 选的是 `ESP32S3 Dev Module`
- [ ] Port 选的是设备的 `COMx`
- [ ] `USB Mode = USB-OTG (TinyUSB)`
- [ ] `USB CDC On Boot = Enabled`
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
- 一根 **USB 数据线**（不是纯充电线）

完整 BOM 和接线图见 **[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)**。

### 2. 烧录固件（关键）

> 第一次使用先完成上一节 **环境准备**，否则会出现“找不到开发板”或“没有 COM 口”。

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
2. 用 **Chrome 或 Edge** 打开在线配置工具：

   ```text
   https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
   ```

   也可以本地打开 `pc-tool/config-tool.html`。
3. 点击右上角 **“连接设备”**，选择带 USB 标识的 `COMx`（不要选 `COM1`）。
4. 连接成功后即可改键、配置宏、备份/恢复、恢复出厂。
5. 如果烧录的是旧固件（如 `v2.0-usb`），在标题下方 **“界面版本”** 切到 `v2.0-usb` 即可使用对应版本的界面；
   用 `v3.0.0` 界面连接旧固件时，页面顶部也会显示不匹配提示和“切换到 v2.0-usb 界面”按钮。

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

`pc-tool/config-tool.html` 是一个**单文件网页**，不需要安装任何软件。

**在线打开：** <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
（Chrome / Edge）

> **版本切换（同一链接）**：在线工具只有一个固定链接，标题下方的 **“界面版本”** 下拉框用于选择与已烧录固件对应的界面：
> - `v3.0.0`：当前最新固件（3.x）的界面
> - `v2.0-usb`：原始固件（2.x）的界面，页面会在下方 iframe 中载入冻结的 `pc-tool/archive/v2.0-usb/config-tool.html`
>
> 切换后地址栏会出现 `?ui=v2.0-usb`，刷新或收藏都仍然有效；连接设备后若固件版本与当前界面不匹配，页面顶部会给出切换提示。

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
| 设备 / 备份 | 按键布局总览（可切换预览模式）、设备状态、导出/导入 JSON、预设模板、恢复出厂 |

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
| `GMAPS?` | 读取 10 个按键的手柄按钮映射 |
| `CUSTOMS?` | 读取自定义快捷键 |
| `ADV?` | 读取双击/长按配置 |
| `SOUND?` / `SOUND 1` / `SOUND 0` | 读取 / 开关蜂鸣器 |
| `LOCK?` / `LOCK 1` / `LOCK 0` | 读取 / 锁定 / 解锁 HID 输出（锁定期间不往电脑发任何按键） |
| `SAVE ...` | 保存宏按键 / 编码器配置 |
| `SETMAP ...` / `CLEARMAP ...` | 设置 / 清除键盘映射（支持 `action=` 直接绑内置动作或自定义快捷键） |
| `SETGMAP idx=..;btn=..` / `RESETGMAP` | 设置 / 重置手柄按键映射（`btn=-1` 表示不发送） |
| `CUSTOMSAVE ...` / `CUSTOMDEL ...` | 新建 / 删除自定义快捷键 |
| `ADVSAVE ...` | 保存双击/长按 |
| `FACTORY` | 恢复出厂并重启（会清空配置） |

返回约定：

- 成功：`OK`
- 失败：`ERR:原因`
- 数据：`JSON:{...}`（单行）
- 事件：`SOUND:...`、`BTN_ACTION ...`、`BRIGHTNESS:n`、`WHEEL:n`

> 从 **v3.0.0** 起，`INFO?` 会返回 `caps` 能力位
> （`lock` / `mouse` / `action-map` / `neutral-advanced` / `gamepad-map` / `enc-extra`），
> 配置工具据此决定显示哪些功能，新旧固件搭配不会互相报错。

完整协议见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 7 节。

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

更多排障见 **[docs/usage.zh-CN.md](docs/usage.zh-CN.md)** 第 9 节和
**[docs/wiring.zh-CN.md](docs/wiring.zh-CN.md)** 第 12 节。

---

## 文档

- **在线配置工具**：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
- **[使用说明 docs/usage.zh-CN.md](docs/usage.zh-CN.md)**：Arduino IDE 环境准备、烧录、连接、配置、串口协议、完整 FAQ。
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
