# ESP32-S3 按键项目 · USB 免 WiFi 配置版

本目录是“增高架按键项目”的新版本：**功能与原来一致，但完全不再依赖 WiFi。**
插上 USB 线就能直接用键盘/手柄，需要改键时也用同一根 USB 线。

> 开源仓库：<https://github.com/LittleWhite-TT/ESP32-s3-link>
>
> 在线配置工具：
> <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
>
> 在线工具只有一个链接；默认展示 **v4.0.0** 界面（对应 4.x 带屏幕固件）。烧录了旧固件时，在页面标题下方 **“界面版本”** 里切到 `v3.0.0`（3.x，无屏幕）或 `v2.0-usb`（原始 2.x 固件）即可使用对应版本的界面。

---

## 1. 目录内容

| 文件 | 作用 |
| --- | --- |
| `firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino` | 当前最新固件 v4.0.0（离线 USB，无 WiFi；支持 ST7735S 彩色屏幕） |
| `pc-tool/config-tool.html` | 电脑端配置界面（v4.0.0），用 Chrome/Edge 打开，通过 USB 串口读写设备 |
| `pc-tool/pc-agent.py` | **v4.0.0 新增**：电脑端伴侣（Python 3），经 USB 串口向屏幕推送电脑状态 / 天气 / GIF 动画 |
| `pc-tool/archive/`、`firmware/archive/` | 冻结的历史大版本（`v3.0.0` 无屏幕版、`v2.0-usb` 原始版） |
| `docs/usage.zh-CN.md` | 本文件（烧录、连接、配置、屏幕与 `pc-agent.py`、协议、排障） |
| `docs/wiring.zh-CN.md` | 完整引脚表、按键/开关/编码器/LED/蜂鸣器/TFT 接法、微调宏、BOM 与故障速查 |
| `docs/VERSIONS.md` | 版本策略：归档位置、界面版本对应关系、回滚方法 |
| `CHANGELOG.md` | 每个大版本的更新记录 |

> 原来的 WiFi 版固件 `可用代码（2026-8-28）.ino` **没有改动**，
> 仍保留在作者本地，方便随时对照或回退；本仓库只收录 USB 免 WiFi 版本。

---

## 2. 这一版改了什么

### v4.0.0 新增

1. **1.8 寸 ST7735S 彩色屏幕（可选，横屏 160×128）**
   - 4 个页面：**设备状态 / 电脑状态 / 天气 / 动画**；开机显示版本号与自检进度启动画面。
   - 编码器中间按键：**短按**执行原配置动作；**长按约 0.65 秒**切换下一页（写入 NVS）；可开启每 8 秒自动轮播；背光亮度 0–100 可调。
   - 电脑状态 / 天气 / 自定义 GIF 动画由电脑端伴侣 `pc-agent.py` 经同一根 USB 串口推送；
     未收到自定义帧时动画页播放内置动画。**固件本身仍然完全离线，不连 WiFi。**
   - 需要安装 **LovyanGFX** 库（驱动）；N16R8 / N8R8 等 8MB Octal PSRAM 模组在 Arduino IDE 选 `PSRAM = OPI PSRAM`。
   - 不接屏幕也能照常当键盘 / 手柄使用（`DISP?` 返回 `present:false`）。
2. **电脑端伴侣 `pc-tool/pc-agent.py`**
   - Python 3 + `pyserial` + `psutil`；推 GIF/图片另需 `Pillow`；天气走 Open-Meteo 免费接口（可选 `--city` 或 `--lat/--lon`）；GPU 数据可选（NVIDIA + `nvidia-smi`）。
   - 自动探测 ESP32 串口（原生 USB 优先）；只支持 v4.0.0+ 固件；详见第 5 节。
3. **配置工具 v4.0.0**
   - “设备 / 备份”页新增 **“屏幕显示”** 卡片：当前页 0–3、背光亮度、8 秒自动轮播开关、屏幕与数据接收状态；连接 v3 及更早固件时自动隐藏。
   - 演示模式（`?demo=1`）同步支持屏幕状态、`DISP?`、`PC`/`WEA` 与 `ANIMCLEAR`。
   - **界面版本** 下拉框：`v4.0.0`（默认，带屏幕）/ `v3.0.0`（归档无屏幕界面）/ `v2.0-usb`（归档原始界面）。
4. **串口协议（protocol 3）**
   - 新增 `DISP?` / `DISP ...`、`PC?` / `PC ...`、`WEA?` / `WEA ...`、`ANIMSTREAM`（二进制 RGB565 推帧）、`ANIMCLEAR` 与事件 `DISP:PAGE=n`；
     `INFO?` 新增 `display` 字段与 `display` / `pc-stats` / `weather` / `anim-stream` 能力位。详见第 8 节。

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

> **v4.0.0 还必须安装 LovyanGFX 库：**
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
- [ ] 已安装 **LovyanGFX** 库（v4.0.0 必需；v1.2.28 验证）
- [ ] CH340 / CP2102 板已安装对应驱动
- [ ] 使用的是 **USB 数据线**，不是纯充电线
- [ ] 设备管理器能看到 `COMx`
- [ ] Board 选的是 `ESP32S3 Dev Module`
- [ ] Port 选的是设备的 `COMx`
- [ ] `USB Mode = USB-OTG (TinyUSB)`
- [ ] `USB CDC On Boot = Enabled`
- [ ] `PSRAM = OPI PSRAM`（N16R8 / N8R8 等 8MB Octal PSRAM 模组；无 PSRAM 模组保持 `Disabled`）
- [ ] 上传成功
- [ ] 串口监视器发 `PING` 能返回 `PONG`（接了屏幕再发 `DISP?` 看 `present` 是否为 `true`）

### 3.1 必选的板子设置

Arduino IDE → **Tools** 菜单：

| 选项 | 必须选择 | 说明 |
| --- | --- | --- |
| Board | **ESP32S3 Dev Module** | 按你的实际板型选择对应的 S3 型号 |
| **USB Mode** | **USB-OTG (TinyUSB)** | 这套固件的 HID 基于 TinyUSB；选错会没有 COM 口 |
| **USB CDC On Boot** | **Enabled** | 让同一个 USB 口额外出现配置串口 |
| Upload Speed | 921600（不稳定就改 115200） | 上传失败时优先降到 115200 |
| Flash Size | 4MB（按板子实际容量） | 不要选超过实际 Flash 的容量 |
| Partition Scheme | 默认即可；本工程当前使用 Huge APP | 固件约 502KB（v4.0.0，含 LovyanGFX 与屏幕绘制代码），默认分区也放得下 |
| **PSRAM** | **OPI PSRAM**（N16R8 / N8R8 等 8MB Octal PSRAM 模组）；无 PSRAM 模组保持 `Disabled` | v4.0.0 屏幕离屏画布约 40KB 优先放 PSRAM；选错可能反复重启或屏幕不亮 |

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

> **v4.0.0 额外要求**
>
> - 已安装 **LovyanGFX by lovyan03** 库（本项目在 v1.2.28 验证），否则编译报 `LovyanGFX.hpp: No such file or directory`。
> - N16R8 / N8R8 等 8MB Octal PSRAM 模组必须选 **`PSRAM = OPI PSRAM`**（命令行对应的 FQBN 选项是 `PSRAM=opi`）。
> - 命令行编译等价于：
>   `arduino-cli compile -b "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi" ...`
> - 不接屏幕、或模组没有 PSRAM 也能运行：离屏画布会回退内部 RAM，再不行就直接绘制到屏幕。

> **这些选项不会自动跟着固件走**：换电脑、重新选开发板、或打开另一个
> Arduino 项目后，都要重新检查一遍 USB Mode、USB CDC On Boot 和 PSRAM。
>
> 想核对上次编译到底用了什么：打开 Arduino 构建目录里的
> `build.options.json`，看 `USBMode=default`（TinyUSB）还是
> `USBMode=hwcdc`（Hardware CDC and JTAG），以及 `PSRAM=opi`（N16R8 / N8R8）。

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

v4.0.0 新增的屏幕设置也保存在同一个 `"macropad"` 命名空间里（`dispPage` / `dispAuto` / `dispBright`），
升级 / 重刷固件会保留；执行 `FACTORY` 恢复出厂会一并清除并回到默认值（第 0 页设备状态、亮度 80、不自动轮播）。
从 v3 / v2 升级到 v4 时已有按键配置自动保留；回滚到 v3 / v2 固件时这些屏幕键会被旧固件忽略（不会被清掉）。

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
> TFT 屏幕（v4.0.0，可选）的接线细节与微调宏见 4.6；不接屏幕固件照常工作。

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
- **GPIO33–GPIO37**：N16R8 / N8R8 等 8MB Octal PSRAM 模组被 Octal PSRAM 占用，不要接外设（v4.0.0 的 TFT 引脚已避开）。
- **GPIO0**：BOOT 启动模式，不要接外设。
- **GPIO45 / GPIO46**：启动 strapping 引脚，不建议接外设。
- **GPIO3**：本工程用作编码器 B 相，同时是 strapping 引脚；
  正常使用没问题，但**上电/复位瞬间不要按住编码器或让 DT 持续拉低**。
- **GPIO1、GPIO39–GPIO42、GPIO47**：v4.0.0 用于 TFT 屏幕（BLK / SCL / MOSI / CS / DC / RST），接屏幕后不要再接其他外设。

> 接线前先拔掉 USB，接完用万用表确认 3V3 与 GND 没有短路，再上电。

### 4.6 ST7735S TFT 接线与微调宏（v4.0.0）

1.8 寸 ST7735S SPI TFT 模块（128×160，8 脚：`GND` / `VCC` / `SCL` / `SDA` / `RES` / `DC` / `CS` / `BLK`）按 4.1 节表格接线：

```
GND → GND       VCC → 3V3（切勿接 5V）    SCL → GPIO39    SDA → GPIO40
CS  → GPIO41    DC  → GPIO42              RES → GPIO47    BLK → GPIO1
```

- 固件默认横屏 **160×128**（`TFT_ROTATION 1`），使用 SPI2 + DMA，3 线 SPI（模块没有 MISO，不需要接）。
- `BLK` 不想占用 GPIO1 时可直接接 **3V3**（背光常亮最亮），并把固件里的 `TFT_BL_PIN` 改成 **`-1`**。
- 杜邦线尽量短（≤ 15cm）；线太长可能出现花屏、颜色错乱或偶发不亮。
- 不接屏幕固件照常工作：`DISP?` 返回 `"present":false`，其余功能不受影响。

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

## 5. 屏幕显示与电脑端 pc-agent.py（v4.0.0）

### 5.1 屏幕 4 个页面

| 页 | 名称 | 显示内容 | 数据来源 |
| --- | --- | --- | --- |
| 0 | 设备状态（STATUS） | 当前模式与锁定状态、运行时间、堆内存 / 最低内存、编码器动作 | 固件自身（离线即可用） |
| 1 | 电脑状态（PC） | CPU / 内存 / GPU 占用、CPU / GPU 温度、网络上下行、CPU 频率、数据年龄 | `pc-agent.py` 发送的 `PC ...` 命令 |
| 2 | 天气（WEATHER） | 城市、天气图标与描述、当前温度、最低 / 最高温、湿度、数据年龄 | `pc-agent.py --city/--lat/--lon` 发送的 `WEA ...` 命令 |
| 3 | 动画（ANIM） | 未收到自定义帧：内置动画（15 fps）；收到帧后：全屏显示电脑推送的 GIF / 图片 | 固件内置 / `pc-agent.py --gif` 的 `ANIMSTREAM` 二进制帧 |

- 开机时显示启动画面（`MACROPAD`、`V4.0.0`、分辨率与自检进度条）；未接屏幕或初始化失败时其余功能不受影响。
- **不运行 `pc-agent.py` 时**：电脑状态页与天气页显示等待提示（`WAITING FOR PC` / `NO WEATHER DATA`），
  动画页播放内置动画；固件仍然完全离线，不连 WiFi。
- **切页方式**：
  - 长按编码器中间按键 **≥ 0.65 秒**切换到下一页，并写入 NVS；短按仍是原来的配置动作（长按松手不会补发短按）。
    长按切页时固件主动上报事件 `DISP:PAGE=n`，配置工具“屏幕显示”卡片会同步当前页。
  - 串口命令：`DISP page=next` / `DISP page=prev`，或直接 `DISP page=0..3` / `status|pc|weather|anim`（`DISP` 命令不上报 `DISP:PAGE` 事件，配置工具通过 `DISP?` 刷新）。
- **8 秒自动轮播**：默认关闭；在配置工具“屏幕显示”卡片勾选，或发 `DISP auto=1` 开启。开启后每 8 秒自动切到下一页，
  正在二进制推流动画时暂停；自动切页不写回 NVS（固定切页才持久化）。
- **背光亮度 0–100**：默认 80，可用卡片滑杆或 `DISP bright=60` 调整；调到 0 时背光 PWM 占空比为 0，屏幕可能完全看不见。
  `BLK` 直接接 3V3 且 `TFT_BL_PIN=-1` 时不可调光。
- **设置保存**：NVS `"macropad"` 命名空间的 `dispPage`（0–3）、`dispAuto`（bool）、`dispBright`（0–100）；
  `FACTORY` 恢复出厂会清除并回到默认值（第 0 页、亮度 80、不自动轮播）。
- **状态查看**：串口发 `DISP?`，返回是否检测到屏幕（`present`）、当前页 / 页名、自动轮播、亮度、离屏画布与 PSRAM、
  是否收到电脑状态 / 天气 / 自定义动画、推流状态、收帧数与丢帧数。完整字段见第 8 节。

### 5.2 电脑端伴侣 pc-agent.py

`pc-tool/pc-agent.py` 是一个 Python 3 脚本：只通过**现有的 USB 串口**把电脑状态、天气与 GIF 帧推给固件，
不需要额外接线，也不会发送键盘 / 手柄按键（不占用 HID，固件仍可正常当键盘 / 手柄使用）。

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
| `--once` | — | 只推一轮状态 / 天气并完整推一遍 GIF 后退出，适合脚本 / 开机自启 |
| `--no-stats` | — | 不推送电脑状态（只推天气 / GIF；此时至少要有 `--gif` 或天气参数） |
| `--version` | — | 显示 `pc-agent.py 4.0.0` |

**自动探测串口顺序**：ESP32 原生 USB（VID `0x303A`，优先）→ CH340 / CP210x（`0x1A86` / `0x10C4`）→ FTDI（`0x0403`）→ 其他 USB 串口；
自动跳过 `COM1` 与蓝牙串口。也可先 `--list-ports` 看候选名称再 `--port COMx` 指定。

**握手与固件要求**：启动时先发 `PING` 等 `PONG`，再发 `INFO?`；要求 `protocol >= 3` 且 `caps` 含 `display`
（即 **v4.0.0+ 固件**）。旧固件会明确提示需要升级并以**退出码 2** 退出。本脚本只随 v4.0.0+ 提供，没有旧版本。

**运行行为：**

- 常驻运行时如果 USB 断开 / 设备复位，会每隔 2 秒尝试重新连接；`Ctrl+C` 退出时若正在推流，会先发结束帧让屏幕停留在最后一帧。
- 推 GIF 时：进入 `ANIMSTREAM` → 按 `--fps` 发帧 → 每 `--telemetry-every` 秒发结束帧、回文本模式刷新一次电脑状态 / 天气 → 再继续推流。
- 单帧图片（PNG/JPG）每轮刷新一次；多帧 GIF 按设定帧率循环；`--once` 时完整推一遍后发结束帧并退出。
- 控制台会打印连接到的固件版本、推送的状态摘要（CPU / 内存 / GPU / 网络）、天气摘要与推流帧数。

**数据来源与限制：**

- CPU / 内存 / 网络速率 / CPU 频率来自 `psutil`；GPU 占用与温度来自 `nvidia-smi`（仅 NVIDIA 显卡，没有则显示 `--`）；
- Windows 上 `psutil` 通常拿不到 CPU 温度（屏幕对应项显示 `--`），Linux 可读取 `sensors_temperatures()`；
- 天气来自 Open-Meteo 免费接口（无需 API Key，电脑需能联网）；失败时只提示警告，约 30–60 秒后重试，不影响电脑状态推送；
- **GIF 带宽**：每帧 `160×128×2 = 40960` 字节；ESP32 原生 USB 口不受 115200 波特率限制，可流畅推流；
  CH340 / CP2102 等 UART 桥接口在 115200 下实际约 11KB/s，一帧需要数秒，动画会非常慢（电脑状态 / 天气不受影响）；
- **自定义动画帧不写入 Flash**：断电或重启后动画页回到内置动画。**Phase 2（规划中）**：使用 LittleFS 分区在设备本地保存自定义动画，
  并通过配置工具网页上传后离线播放。
- 本脚本是**可选**的：不运行它时屏幕显示设备状态页与内置动画，按键 / 手柄 / 配置功能完全不受影响。

**注意事项：**

- **串口是独占的**：运行 `pc-agent.py` 时请关闭配置工具网页和 Arduino 串口监视器；用配置工具时先停掉 `pc-agent.py`。
- 报 `PermissionError` / 串口被占用：通常是配置工具、串口监视器或其他程序还占着 COM 口，关闭后重试。
- 自动探测不到时：用 `--list-ports` 确认端口名（Windows 设备管理器里应为 `USB 串行设备 (COMx)`），再用 `--port COMx` 指定。

---

## 6. 日常使用（不配置时）

和以前完全一样：

- 插 USB → 设备作为键盘/手柄工作。
- 三个模式由模式开关决定：宏按键 / 手柄 / 键盘映射。
- 蜂鸣器、编码器、双击/长按都照常工作。

**不需要打开任何网页，也不需要连 WiFi。**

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
   - **选择界面版本**：在线工具默认是 `v4.0.0` 界面（对应 4.x 带屏幕固件）。
     如果设备烧录的是 `v3.0.0`（无屏幕）或 `v2.0-usb` 原始固件，在标题下方的 **“界面版本”** 下拉框切到对应版本，
     页面会在同一链接内载入归档的旧版界面（地址栏出现 `?ui=v3.0.0` / `?ui=v2.0-usb`，刷新后保持）；
     切回 `v4.0.0` 即可回到最新界面（地址栏的 `ui` 参数会被去掉）。
   - 也可以用 `v4.0.0` 界面直接连接旧固件：连接后页面顶部会提示“固件版本与当前界面不匹配”，
     点 **“切换到对应界面”** 按钮即可。旧固件下“屏幕显示”卡片自动隐藏。
2. 点击右上角 **“连接设备”**。
3. 在弹窗里选择带 USB 标识的 `COMx`，**不要选 `COM1`**。
4. 连接成功后右上角会显示“已连接 USB”。

> **正在运行 `pc-agent.py`？** 先停掉它（`Ctrl+C`），否则 `pc-agent.py` 独占了串口，配置工具会连不上。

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
3. 发送 `PING`，正常应返回 `PONG`；接了屏幕可再发 `DISP?`，看返回 JSON 里 `"present":true`。
4. 如果返回 `PONG`，说明固件和串口正常；关闭串口监视器后再打开配置工具连接（或改跑 `pc-agent.py`）。
5. 如果没有返回，检查烧录设置（3.1）、是否烧录了 `ESP32-S3-MacroPad.ino`、按一下复位。

### 7.4 各页面功能

- **布局总览**：在“设备”页用 5×2 网格显示当前模式下每个键的作用，
  可用上方按钮在宏按键 / 手柄 / 键盘映射之间切换预览；按下实体键时对应格子实时高亮；
  下面同时显示编码器旋转 / 按下的动作。
- **预设模板**：办公 / 媒体 / 游戏三套布局，一键写入按键、键盘映射、手柄按钮和编码器。
- **演示模式**：在网址后加 `?demo=1`，不连接设备也能预览和操作整套界面（v4 演示模式包含屏幕状态与 `PC` / `WEA` 示例数据）；
  页面顶部会显示“演示模式”提示条。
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
- **设备 / 备份**：查看设备状态、**屏幕显示**（v4.0.0：当前页 0–3、背光亮度滑杆 0–100、8 秒自动轮播开关；
  显示屏幕是否就绪、离屏画布 / PSRAM、是否已收到电脑状态 / 天气 / 自定义动画、已收帧数 / 丢帧数；
  长按编码器切页时自动同步页面。连接 v3 及更早固件时该卡片自动隐藏）、导出 / 导入配置 JSON、恢复出厂。
  每 5 秒自动刷新状态与屏幕状态，也可点卡片上的“刷新”。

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

> 固件 `INFO?` 返回的 `protocol` 当前为 **3**（v4.0.0+）；v3.0.0 及更早为 2。
> 每条文本命令回 `OK` / `ERR:原因` / `JSON:{...}` 之一；设备也可能主动上报事件行（见下文）。

### 读取命令

| 命令 | 返回 |
| --- | --- |
| `PING` | `PONG`（兼容旧辅助程序） |
| `GETMODE` | `MODE:MACRO` / `MODE:GAMEPAD` / `MODE:KEYBOARD` |
| `MODE?` | `JSON:{"mode":"macro"}` |
| `STATUS?` | 模式、运行时间、内存、按键状态/计数、版本 |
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
| `INFO?` | 固件版本、构建日期、`protocol`（v4 为 3）、动作数量、能力位 `caps`；v4.0.0+ 另有 `display` 对象 |
| `HELP?` | 一行命令帮助 |
| `DISP?` | 屏幕状态 JSON（v4.0.0+）：`present/page/pageName/auto/bright/width/height/pages/sprite/psram/pc/weather/anim/stream/frames/dropped` |
| `PC?` | 最近一次电脑状态 JSON（v4.0.0+）：`valid/cpu/mem/gpu/cpuTemp/gpuTemp/up/down/clock/age` |
| `WEA?` | 最近一次天气 JSON（v4.0.0+）：`valid/city/desc/temp/tmin/tmax/hum/code/age` |

`DISP?` 字段说明：

| 字段 | 含义 |
| --- | --- |
| `present` | 屏幕驱动是否初始化成功（没接屏幕 / 初始化失败为 `false`，其余功能仍正常） |
| `page` / `pageName` | 当前页 0–3 / `status`、`pc`、`weather`、`anim` |
| `auto` / `bright` | 是否开启 8 秒自动轮播 / 背光亮度 0–100 |
| `width` / `height` / `pages` | 固定为 `160` / `128` / `4` |
| `sprite` / `psram` | 是否成功分配离屏画布 / 画布是否位于 PSRAM |
| `pc` / `weather` / `anim` | 是否已收到电脑状态 / 天气 / 自定义动画帧 |
| `stream` | 当前是否处于二进制推帧模式 |
| `frames` / `dropped` | 已收到的自定义动画帧数 / 因处理不过来丢弃的帧数 |

`PC?` / `WEA?` 的 `age` 为距上次写入的秒数（未收到数据时 `valid:false`、`age:0`）。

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
| `LOCK 1` / `LOCK 0` | 锁定 / 解锁 HID 输出：锁定期间不往电脑发送任何按键，但事件与蜂鸣照常（v3.0.0+） |
| `DISP page=0..3\|status\|pc\|weather\|anim\|next\|prev;auto=0\|1;bright=0..100` | 设置屏幕当前页 / 8 秒自动轮播 / 背光亮度（`bright` 也可写作 `brightness`）；可只传其中部分字段，设置写入 NVS；未知字段返回 `ERR:unknown field`（v4.0.0+） |
| `PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=..` | 写入电脑状态并显示到 PC 页；`cpu`/`mem` 必填（0–100），`gpu` 为 -1 或 0–100，温度 -999 或 -100–200，`up`/`down` 0–1000000，`clock` 0–10000（v4.0.0+） |
| `WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=..` | 写入天气并显示到 WEATHER 页；`temp` 必填（-90–70），`hum` 为 -1 或 0–100，`code` 为 WMO 天气代码 0–99（v4.0.0+） |
| `ANIMSTREAM` | 自动切到动画页并持久化；回复 `OK` 后进入二进制推帧模式（见 8.1；固件无屏幕 / 画布时返回 `ERR:no display` / `ERR:no anim buffer`）（v4.0.0+） |
| `ANIMCLEAR` | 清除已收到的自定义动画帧，动画页回到内置动画（v4.0.0+） |
| `FACTORY` | 恢复出厂并重启（清空全部配置：按键、映射、自定义、声音以及 v4 的 `dispPage` / `dispAuto` / `dispBright`） |

返回约定：

- 成功：`OK`
- 失败：`ERR:原因`
- 数据：`JSON:{...}`（单行）
- 事件：
  - `SOUND:...`、`BTN_ACTION ...`、`BRIGHTNESS:n`、`WHEEL:n`（旧辅助程序使用的这几类输出保持原样）
  - `DISP:PAGE=n`（v4.0.0+）：长按编码器按键切页后主动上报，`n` 为 0–3（`DISP` 命令与自动轮播不上报）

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

---

## 9. 关于“让改键更简单”的几种方案

这次采用的是最省事、改造成本最低的一种。顺便把其他思路列出来，方便以后升级：

| 方案 | 体验 | 成本 | 说明 |
| --- | --- | --- | --- |
| **USB 串口 + 电脑网页（本方案）** | 插线 → 打开网页 → 点“学习”按键 | 低 | 不用装软件、不用 WiFi，界面和原来网页几乎一样 |
| 合并进现有 Windows 辅助程序 | 最好（一个程序全搞定） | 中 | 你已有辅助程序，把本文第 8 节的协议接进去即可 |
| 设备上直接改（编码器 + 蜂鸣器/LED/小屏） | 不用电脑 | 中 | v4 的状态屏能显示当前页，但没有按键编辑器，仍要靠蜂鸣器“滴滴”和 LED 提示，容易按错 |
| 自定义动画离线存储（v4 Phase 2 规划） | 不接电脑也能播自定义动画 | 中 | 用 LittleFS 分区存帧，配置工具网页上传，断电不丢 |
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
| 编译报 `LovyanGFX.hpp: No such file or directory` | 没装 LovyanGFX 库（v4.0.0 必需） | 库管理器安装 **LovyanGFX by lovyan03**（v1.2.28 验证），重新打开工程编译 |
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
| 长按编码器不切页 | 按住时间不足 / 编码器按键没接 | 持续按住 ≥ 0.65 秒；检查按键接 GPIO14 与 GND |
| 电脑状态 / 天气 / 动画页一直显示等待提示 | 没运行 `pc-agent.py`，或数据未推送 | 运行 `python pc-tool/pc-agent.py`（天气加 `--city`，GIF 加 `--gif`，见第 5 节） |
| `pc-agent.py` 提示固件过旧并退出（退出码 2） | 固件不是 v4.0.0+ | 烧录 v4.0.0 固件；`INFO?` 需含 `protocol>=3` 与 `display` |
| `pc-agent.py` 报串口占用 / `PermissionError` | 配置工具或串口监视器占着 COM 口 | 关闭占用程序；用 `--list-ports` 确认端口，`--port COMx` 指定 |
| 电脑状态页 CPU / GPU 温度显示 `--` | Windows 上 psutil 无 CPU 温度；GPU 非 NVIDIA 或缺 `nvidia-smi` | 正常现象，其余数据不受影响 |
| 推 GIF 很慢 / 几乎不动 | 板子走 CH340/CP2102 等 UART 口，115200 带宽不足 | 改用板子的原生 USB 口（VID `0x303A`，`pc-agent.py` 自动优先） |
| 串口监视器打不开 | 配置工具或 `pc-agent.py` 正占用串口 | 先关闭占用程序 |

### 10.2 详细说明

**Q：v4.0.0 必须接屏幕才能用吗？**

A：不必须。不接屏幕时固件照常作为 3 模式键盘 / 手柄与 USB 串口配置工具工作，
只是 `DISP?` 返回 `"present":false`，屏幕相关页面看不到；配置工具“屏幕显示”卡片会提示未检测到屏幕。
不接屏幕但仍想少占引脚时，可把 `TFT_BL_PIN` 设为 `-1`，并把 TFT 相关引脚留空。

**Q：编译报 `LovyanGFX.hpp: No such file or directory`？**

A：v4.0.0 的 ST7735S 驱动使用 LovyanGFX。用 Arduino IDE 库管理器搜索安装 **LovyanGFX by lovyan03**
（本项目在 v1.2.28 验证），或从 <https://github.com/lovyan03/LovyanGFX> 下载 ZIP 用
**Sketch → Include Library → Add .ZIP Library…** 导入；装完重新打开 `ESP32-S3-MacroPad.ino` 编译。
旧版 v3 / v2 固件不需要这个库。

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

A：屏幕的这三页需要电脑运行 `pc-agent.py` 经 USB 串口推送（固件不联网）：

1. 确认固件是 v4.0.0+（发 `INFO?`，应有 `"protocol":3` 和 `"display"`）。
2. 关闭配置工具网页和 Arduino 串口监视器（串口独占）。
3. 电脑状态：`python pc-tool/pc-agent.py`（自动探测串口；必要时 `--list-ports` 后再 `--port COMx`）。
4. 天气：追加 `--city Beijing`（建议英文/拼音）或 `--lat 39.90 --lon 116.40 --city-label Beijing`；电脑需能联网。
5. 动画：追加 `--gif cat.gif`（需要 `pip install Pillow`）；未推流时显示内置动画。
6. 用配置工具“屏幕显示”卡片或 `DISP?` 查看 `pc` / `weather` / `anim` 是否已收到。

**Q：`pc-agent.py` 报错“固件过旧”或直接退出（退出码 2）？**

A：`pc-agent.py` 启动时会发 `PING` + `INFO?`，要求 `protocol >= 3` 且 `caps` 含 `display`，即 **v4.0.0+ 固件**。
请烧录 `firmware/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino`（v4.0.0），并确认已安装 LovyanGFX 库。
旧固件无法接收 `DISP` / `PC` / `WEA` / `ANIMSTREAM` 命令，配置工具请切到对应的旧界面版本。

**Q：`pc-agent.py` 报 `PermissionError` / 串口被占用？**

A：Windows 的 COM 口独占。关闭配置工具网页、Arduino 串口监视器、串口调试助手或其他 `pc-agent.py` 后重试；
用 `python pc-tool/pc-agent.py --list-ports` 看候选端口（ESP32 原生 USB 标“优先”），必要时 `--port COMx` 指定。
常驻模式下设备拔掉后脚本会每 2 秒自动重连，重新插上即可恢复。

**Q：为什么 CPU 温度 / GPU 温度显示 `--`？**

A：CPU 温度：`pc-agent.py` 使用 `psutil.sensors_temperatures()`，Windows 上 psutil 通常不支持，Linux 可用；
GPU 占用与温度：仅当电脑有 NVIDIA 显卡且 `nvidia-smi` 可用时读取，其他显卡显示 `--`。
CPU / 内存占用、网络速率、CPU 频率在各平台一般都有数据。这些缺失不影响其他页面。

**Q：为什么推 GIF 很慢？**

A：一帧 160×128 RGB565 为 40960 字节，默认 10 fps 约 400KB/s。
ESP32-S3 **原生 USB 口**（VID `0x303A`）的 CDC 吞吐不受 115200 波特率限制，可正常推流；
如果板子通过 CH340 / CP2102 等 UART 桥接（115200 实际约 11KB/s），一帧需要数秒，动画会非常慢。
优先使用原生 USB 口（`pc-agent.py` 自动探测时也会优先选它）；电脑状态 / 天气推送数据量小，不受影响。

**Q：重刷固件 / 从 v3 升级到 v4，原来的按键配置还在吗？**

A：在。NVS 里的按键、映射、自定义快捷键、声音配置会保留并自动迁移；
v4 新增的 `dispPage` / `dispAuto` / `dispBright` 也存在同一个命名空间，恢复出厂才会清除。
从 v4 回滚到 v3 / v2 只需烧录 `firmware/archive/v3.0.0/...` 或 `v2.0-usb/...` 的 `.ino`，
旧固件会忽略屏幕键；详见 `docs/VERSIONS.md`。

**Q：自定义 GIF 动画断电后还在吗？**

A：目前不在。v4.0.0 的自定义动画由电脑经 USB 推流并只保存在内存，断电或重启后动画页回到内置动画；
需要看自定义动画时重新运行 `python pc-tool/pc-agent.py --gif ...`。
**Phase 2（规划中）**：用 LittleFS 分区在设备本地保存自定义动画，并通过配置工具网页上传后离线播放。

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

A：不能。COM 口同一时间只能被一个程序占用。用配置工具前先关闭串口监视器和 `pc-agent.py`；
运行 `pc-agent.py` 前先关闭配置工具页面和串口监视器。

**Q：改完配置需要重启吗？**

A：不需要，保存后立即生效；配置在 NVS 中，断电不丢。

**Q：刷固件会清掉原来的按键配置吗？**

A：正常烧录 `ESP32-S3-MacroPad.ino` 不会清空 NVS 里的配置；
只有执行“恢复出厂”或整片擦除 Flash 才会重置。

**Q：原来 WiFi 版的网页还能用吗？**

A：不能了。本固件不再启动 HTTP 服务，配置只能用 USB 串口 + `config-tool.html`。
原版 WiFi 固件仍保留在作者本地，需要时可以刷回去；本仓库的历史版本归档见 `docs/VERSIONS.md`。

**Q：恢复出厂后连不上？**

A：设备会重启并重新枚举 USB，等 2 秒后再点“连接设备”即可；
按键配置、映射、自定义快捷键以及屏幕设置（当前页 / 亮度 / 自动轮播）都会回到默认值。
