# 硬件接线指南

适用于 v2.0-usb / v4.0.0 / v5.13.0。所有引脚号都能在固件开头找到，改线时同步改固件即可。
**接线前先拔掉 USB。**

## 1. 引脚总表

| 功能 | 固件常量 | GPIO | 说明 |
| --- | --- | --- | --- |
| 按键 K1–K10 | `BTN_PINS[0..9]` | **4, 5, 6, 7, 15, 16, 17, 18, 12, 13** | 内部上拉，另一端接 GND，按下为低 |
| 模式：宏按键 | `MODE_MACRO_PIN` | **8** | 拉到 GND = 宏按键模式 |
| 模式：手柄 | `MODE_GAMEPAD_PIN` | **9** | 拉到 GND = 手柄模式 |
| LED：宏按键 | `LED_MACRO` | **10** | 高电平点亮，串 220–330Ω |
| LED：手柄 | `LED_GAMEPAD` | **11** | 高电平点亮，串 220–330Ω |
| 蜂鸣器 | `BUZZER_PIN` | **21** | `tone()` 驱动，建议无源蜂鸣器 |
| 编码器 A 相 / CLK | `ENC_CLK_PIN` | **2** | 内部上拉 |
| 编码器 B 相 / DT | `ENC_DT_PIN` | **3** | 内部上拉 |
| 编码器按键 | `ENC_SW_PIN` | **14** | 内部上拉，另一端接 GND |
| TFT SCL / SCK | `TFT_SCLK_PIN` | **39** | SPI 时钟（v4 / v5） |
| TFT SDA / MOSI | `TFT_MOSI_PIN` | **40** | SPI 数据 |
| TFT CS | `TFT_CS_PIN` | **41** | 片选 |
| TFT DC / RS | `TFT_DC_PIN` | **42** | 数据 / 命令选择 |
| TFT RES / RST | `TFT_RST_PIN` | **47** | 硬件复位 |
| TFT BLK / LED | `TFT_BL_PIN` | **1** | 背光 PWM；`-1` = 不占用（BLK 直接接 3V3） |
| 副屏 CS（v5.10.3+） | `TFT2_CS_PIN` | **38** | 第二块 ST7735S 片选，`TFT2_ENABLE 0` 可关闭 |
| 副屏 BLK（v5.10.3+） | `TFT2_BL_PIN` | **48** | 第二块背光 PWM，默认按主屏亮度 50% 缩放 |
| 板载 WS2812 RGB（v5.10.6+） | `RGB_LED_PIN` | **48**（默认，与副屏背光共用）；`38`（v1.1 板）；`-1` 关闭 | 单总线 WS2812 |
| TFT 电源 | — | **3V3 / GND** | 模块 `VCC` 接 **3.3V**，不要接 5V |

**不要使用**：GPIO19 / GPIO20（原生 USB）、GPIO26–32（Flash/PSRAM）、GPIO33–37（N8R8 / N16R8 的 Octal PSRAM）。

## 2. 供电与 USB

- 整板由 USB 5V 供电，逻辑电平 3.3V，不要给 GPIO 输入 5V。
- 固件使用**原生 USB**（HID 键盘 / 手柄 + 配置串口），请用板子上标 **USB** 的口，线材必须是**数据线**。
- 整机电流很小（LED + 蜂鸣器 + 屏幕合计 < 150mA），一般无需额外供电。

## 3. 按键 K1–K10

每个按键独立一对一接线，不需要矩阵，也不需要外部上拉：

```
GPIOx ──┬── 按键一端
        （按下导通）
GND  ───┴── 按键另一端
```

- 固件已开启 `INPUT_PULLUP` 与软件消抖，可选在每个按键两端并 100nF 电容。
- 固件只认 K1–K10 的顺序，面板上的物理摆位随意；配置工具里的“按键 1–10”就是 K1–K10。

## 4. 模式开关（3 档）

用单刀三掷、中间断开的 `ON-OFF-ON` 拨动开关（或 3 档旋钮开关）：

```
                 ┌── 档位 1 ── GPIO8   → 宏按键模式（LED10 亮）
开关公共端 ─ GND ─┼── 档位 2 ── 悬空    → 键盘映射模式
                 └── 档位 3 ── GPIO9   → 手柄模式（LED11 亮）
```

| GPIO8 | GPIO9 | 模式 | LED10 | LED11 |
| --- | --- | --- | --- | --- |
| 低 | 高 | 宏按键 | 亮 | 灭 |
| 高 | 高 | 键盘映射 | 灭 | 灭 |
| 高 | 低 | 手柄 | 灭 | 亮 |
| 低 | 低 | 接线错误（两个都接地） | 闪烁提示 | 闪烁提示 |

## 5. 旋转编码器

- **裸 EC11（5 脚）**：A 相接 GPIO2、B 相接 GPIO3、公共端（C）接 GND、按键一端接 GPIO14、另一端接 GND；A/B 对 GND 各并 100nF 电容更稳。
- **KY-040 模块**：CLK→GPIO2、DT→GPIO3、SW→GPIO14、GND→GND、+→3.3V（模块自带上拉电阻）。
- 编码器操作（v5.x）：旋转调节 / 翻页；单击执行配置的动作；双击切换屏幕页面；长按 ≥0.65s 打开屏幕系统菜单。

## 6. LED 与蜂鸣器

- LED：GPIO10 / GPIO11 → 220–330Ω 限流电阻 → LED 正极，负极接 GND（高电平点亮）。
- 蜂鸣器：GPIO21 → 无源蜂鸣器正极，负极接 GND（若用三极管驱动请按模块说明接线）。

## 7. 屏幕（v4.0.0 / v5.13.0）

**1.8 寸 ST7735S TFT（8 脚 SPI 模块，160×128 横屏）**

| 模块引脚 | 接到 |
| --- | --- |
| VCC | 3.3V（不要接 5V） |
| GND | GND |
| SCL / SCK | GPIO39 |
| SDA / MOSI | GPIO40 |
| CS | GPIO41 |
| DC / RS | GPIO42 |
| RES / RST | GPIO47 |
| BLK / LED | GPIO1（或直接接 3.3V） |

**第二块副屏（v5.13.0，可选）**：与主屏共用 SCL / SDA / DC / RES / 3V3 / GND，单独接 `CS→GPIO38`、`BLK→GPIO48`。不接副屏就是单屏；也可在固件里把 `TFT2_ENABLE` 改为 `0`。

**板载 WS2812 RGB 灯（v5.13.0，可选）**：默认 `RGB_LED_PIN 48`（与副屏背光共用，仅发帧瞬间切 GPIO）；v1.1 板若 RGB 在 GPIO38，把 `RGB_LED_PIN` 改为 `38`；设为 `-1` 关闭。

**编译设置（Arduino IDE / arduino-cli）**

- 开发板：`ESP32S3 Dev Module`（esp32 core 3.3.11）
- `USB Mode`: Hardware CDC and JTAG，`USB CDC On Boot`: Enabled
- `Flash Size`: 8MB，`PSRAM`: OPI PSRAM，`Partition Scheme`: Custom（使用草图目录的 `partitions.csv`）
- 依赖库：`LovyanGFX` 1.2.28
- FQBN：`esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,PSRAM=opi,PartitionScheme=custom,FlashSize=8M`

## 8. 物料清单（BOM）

| 物料 | 数量 | 备注 |
| --- | --- | --- |
| ESP32-S3 开发板（N8R8 / N16R8 等 8MB Flash） | 1 | 带原生 USB |
| 轻触按键 | 10 | 常开 |
| 旋转编码器 | 1 | EC11 或 KY-040 |
| 3 档拨动开关（ON-OFF-ON） | 1 | 模式切换 |
| LED（3mm/5mm） | 2 | 配 220–330Ω 电阻 |
| 无源蜂鸣器 | 1 | |
| 1.8" ST7735S TFT 模块 | 1（v4 / v5） | 160×128，8 脚 SPI |
| 第二块同规格 TFT | 0–1（v5 可选） | 副屏 |
| 杜邦线 / 洞洞板 / 外壳 | 若干 | |

## 9. 接线故障速查

| 现象 | 排查 |
| --- | --- |
| 电脑不识别设备 | 换**数据线**、换板子的 **USB** 口；确认 `USB CDC On Boot` 已开启 |
| 按键无反应 | 确认按键另一端接 GND、按下为低电平；串口监视器或配置工具看 `BTN?` 的 `pressed` |
| 模式切不过去 | 检查 GPIO8 / GPIO9 是否分别正确接地，不要同时接地 |
| 编码器方向反了 / 乱跳 | 对调 A/B 相（GPIO2 / GPIO3），或在 A/B 对 GND 并 100nF 电容 |
| 屏幕白屏 / 花屏 | VCC 必须 3.3V；检查 SCL/SDA/CS/DC/RES 引脚；确认 `TFT_WIDTH/TFT_HEIGHT` 与 `TFT_RGB_ORDER` |
| 屏幕不亮 | BLK 是否接到 GPIO1 或 3.3V；配置工具里把亮度调高 |
| 烧录失败 | 按住 BOOT 再点 RST 进入下载模式；或在配置工具“设备”页用 `BOOTLOADER` 命令重启进下载模式 |
