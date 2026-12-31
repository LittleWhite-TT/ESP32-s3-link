# ESP32-S3 MacroPad

一块基于 **ESP32-S3** 的 USB 小键盘：10 个机械按键 + 1 个旋转编码器 + 1.8 寸彩屏（可选）。
插上电脑即可当**宏键盘 / 键盘映射 / 游戏手柄**用，带屏版本还能当桌面状态屏、时钟、音乐频谱、天气站。

- **即插即用**：原生 USB HID，免驱动；配置用浏览器打开在线工具，插线即连。
- **一个在线工具适配所有固件**：连接后自动识别固件版本与能力，只显示这块固件真正支持的功能。
- **固件升级不用拆机**：支持网页烧录器（USB）和 OTA 升级（USB 本地上传 / 设备联网远程升级）。

---

## 三个正式版本

只有下面三个版本是正式发布版本，按需选择（其它 `v5.x` 标签只是开发过程中的测试版，保留在 git 历史里，不再提供下载）。

| 版本 | 定位 | 硬件 | 主要能力 | 固件 |
| --- | --- | --- | --- | --- |
| **v2.0-usb** | 最原始的基线版 | 10 键 + 编码器 + 2 颗 LED + 蜂鸣器，**无屏幕、无 WiFi** | 宏按键 / 键盘映射 / 手柄三种模式，自定义快捷键、双击 / 长按、声音反馈 | [firmware/v2.0-usb](firmware/v2.0-usb/) |
| **v4.0.0** | 单 TFT 完整版 | 在 v2.0 基础上增加 1.8 寸 ST7735S 屏幕（160×128），**无 WiFi** | v2.0 全部功能 + 4 页屏幕（设备状态 / 电脑状态 / 天气 / 动画）+ 电脑伴侣推送 | [firmware/v4.0.0](firmware/v4.0.0/) |
| **v5.13.0** | 最新完整版 | 单屏或双屏均可；WiFi 用模组内置天线，无需额外接线 | v4.0.0 全部功能 + WiFi、10 页屏幕（游戏 / 音乐 / 时钟 / 收音机 / 终端…）、离线 GIF、情景方案、桌面助手、OTA 升级 | [firmware/v5.13.0](firmware/v5.13.0/) |

> 每个版本目录只放两个文件：**固件镜像**（`*-merged.bin`，USB 全量烧录用）和 **该版本的说明**（`README.md`）。
> 各版本差异详见 [docs/versions.md](docs/versions.md)。

---

## 快速开始

### 1. 烧录固件

**网页一键烧录（推荐）**
打开 <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html> → 选择版本 → 连接设备 → 开始烧录。
需要 Chrome / Edge 浏览器，用**数据线**连接板子的原生 USB 口。

**本地烧录（可选）**
下载对应版本的 `*-merged.bin`，用 esptool 从 `0x0` 写入：

```bash
esptool.py --chip esp32s3 write_flash 0x0 ESP32-S3-MacroPad-v5.13.0-merged.bin
```

### 2. 接线

按 [docs/wiring.md](docs/wiring.md) 接按键、编码器、LED、蜂鸣器与屏幕（v4 / v5 才有屏幕）。
只用 v2.0-usb 的话不需要接屏幕。

### 3. 配置按键

打开在线配置工具：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
插上 USB → 点「连接设备」→ 工具自动识别固件版本，按固件能力显示可用功能。
菜单只有 5 页：**按键设置 / 屏幕与样式 / 网络与升级 / 设备 / 备份与重置**。

### 4. 电脑伴侣（可选）

下载 Release 附件里的 **`pc-agent.exe`**（或运行 `pc-tool/pc-agent.py`），双击即可把电脑状态、天气、GIF 动画推送到屏幕，并支持游戏遥测、音乐歌词频谱、收音机播放、情景自动切换。
不需要屏幕的话可以不装。

---

## 仓库结构

```
├─ firmware/
│  ├─ ESP32-S3-MacroPad/      最新版源码（Arduino 工程，用于自行编译）
│  ├─ v2.0-usb/               v2.0-usb 固件 + 说明
│  ├─ v4.0.0/                 v4.0.0 固件 + 说明
│  └─ v5.13.0/                v5.13.0 固件 + 说明
├─ pc-tool/
│  ├─ config-tool.html        在线配置工具（唯一一份，自动识别固件）
│  ├─ flasher.html            网页烧录器
│  ├─ firmware/               网页烧录器 / OTA 用的固件镜像清单（由 CI 发布）
│  ├─ pc-agent.py            电脑伴侣源码（打包为 pc-agent.exe）
│  ├─ pc-term.py             终端页交互命令行（PC 键盘输入 → 设备屏幕）
│  ├─ build-exe.bat/.ps1     一键打包 pc-agent.exe
│  └─ vendor/                 flasher.html 使用的 esptool-js
├─ docs/
│  ├─ guide.md               使用说明书（烧录 / 配置 / 屏幕 / OTA / 电脑伴侣 / 常见问题）
│  ├─ wiring.md              硬件接线指南
│  └─ versions.md            三个正式版本的差异说明
└─ CHANGELOG.md              版本更新摘要
```

---

## 文档

- [docs/guide.md](docs/guide.md) — 使用说明书
- [docs/wiring.md](docs/wiring.md) — 硬件接线指南
- [docs/versions.md](docs/versions.md) — 版本说明
- [CHANGELOG.md](CHANGELOG.md) — 更新记录

## 在线工具

- 配置工具：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
- 网页烧录器：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html>

## 许可

见 [LICENSE](LICENSE)。
