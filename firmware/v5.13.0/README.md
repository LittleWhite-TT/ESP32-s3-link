# v5.13.0 · 最新完整版

功能最完整的版本：在 v4.0.0 的单屏基础上，增加 WiFi（在线天气 / NTP 时钟）、10 页屏幕、
可选第二块副屏与板载 RGB 灯、游戏遥测、音乐中心、时钟中心、收音机 FM、终端页、情景方案、
桌面助手，以及 **OTA 升级（USB 本地上传 + 联网升级）**。

## 文件

| 文件 | 说明 |
| --- | --- |
| `ESP32-S3-MacroPad-v5.13.0-merged.bin` | 全量合并镜像（bootloader + 分区表 + 应用），USB 烧录用，从 `0x0` 写入 |

> 用于 OTA / 在线工具“本地上传”的应用固件（`ESP32-S3-MacroPad-v5.13.0.bin`）在
> `pc-tool/firmware/v5.13.0/`，也会随 Release 附件提供。**升级包是 `.bin`，不是 `.ino`。**

## 硬件

- ESP32-S3 开发板（8MB Flash，原生 USB，OPI PSRAM）；WiFi 使用模组内置天线，无需额外接线
- v4.0.0 的全部外设（10 键、编码器、三档开关、LED、蜂鸣器、主屏 ST7735S）
- 可选：第二块同规格 ST7735S 副屏（`CS→GPIO38`、`BLK→GPIO48`）、板载 WS2812 RGB 灯（默认 `GPIO48`）
- 接线见 [docs/wiring.md](../../docs/wiring.md)

## 功能

- 按键：宏按键 / 键盘映射 / 手柄（按钮 1–15 **或宏功能**）/ 自定义快捷键 / 双击长按 / 声音
- 屏幕 10 页：设备概览、主机监控、天气、动态屏保、网络信息、游戏中心、音乐中心、时钟中心、收音机 FM、终端
- 双屏：副屏跟随主屏或固定任意页面，独立亮度与颜色校准
- 板载 RGB 灯：常亮 / 呼吸 / 闪烁 / 彩虹 / 音乐律动
- 在线：WiFi、在线天气与空气质量、NTP 校准的本地时钟（断网继续走时）
- 游戏中心：DiRT 2.0 / 欧卡2 / CS2 遥测仪表（由 pc-agent 提供数据）
- 音乐中心：歌名歌词、进度、16 段频谱
- 时钟中心：多套表盘、秒表、倒计时、闹钟
- 收音机 FM：全国 32 个地区 353 个网络电台，4 套主题
- 终端页：8×26 字符终端输出（`pc-term.py`）
- 动态屏保：15 个内置动画 + 电脑推送 GIF + 离线保存动画（LittleFS）
- 情景配置：保存多套方案，按前台程序自动切换
- 桌面助手：设备内置 HTTP 页面（通知 / 番茄钟 / 待办 / 快捷文本）
- **OTA 升级**：
  - USB 本地上传：配置工具「网络与升级 → 固件升级（OTA）」选 `.bin` 上传（不需要设备联网，自动从 `-merged.bin` 提取应用部分）
  - 联网远程升级：设备连 WiFi 后「检查更新 → 从网络升级」
  - 升级后自动回滚保护

## 烧录

用网页烧录器 <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html> 选择 `v5.13.0`，或用 esptool：

```bash
esptool.py --chip esp32s3 write_flash 0x0 ESP32-S3-MacroPad-v5.13.0-merged.bin
```

## 配置与电脑伴侣

- 配置工具：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>（自动识别为“完整版”，开放全部功能）
- 电脑伴侣：Release 附件里的 `pc-agent.exe`
- 详细使用说明见 [docs/guide.md](../../docs/guide.md)
