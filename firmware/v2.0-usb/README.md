# v2.0-usb · 最原始基线版

纯 USB 的宏键盘固件：10 个按键 + 旋转编码器 + 2 颗 LED + 蜂鸣器，**没有屏幕，也没有 WiFi**。
启动最快、接线最少、功耗最低，适合只想做一个 USB 小键盘的用户。

## 文件

| 文件 | 说明 |
| --- | --- |
| `ESP32-S3-MacroPad-v2.0-usb-merged.bin` | 全量合并镜像（bootloader + 分区表 + 应用），从 `0x0` 烧录 |

## 硬件

- ESP32-S3 开发板（8MB Flash，原生 USB）
- 10 个按键、1 个 EC11 编码器、1 个三档拨动开关、2 颗 LED、1 个无源蜂鸣器
- 接线见 [docs/wiring.md](../../docs/wiring.md)（不需要接屏幕）

## 功能

- 三种模式：宏按键 / 键盘映射 / 手柄（拨动开关切换，LED 指示）
- 宏按键：组合键、媒体键、音量、打开程序、系统快捷键等内置动作
- 键盘映射：每个键映射任意按键或组合键
- 手柄模式：每个键映射为手柄按钮（1–15）
- 自定义快捷键（组合键 / 文本 / 宏）
- 双击 / 长按触发第二动作
- 按键音与提示音开关
- 旋转编码器：旋转 / 单击 / 双击 / 长按

## 烧录

用网页烧录器 <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html> 选择 `v2.0-usb` 烧录，或用 esptool：

```bash
esptool.py --chip esp32s3 write_flash 0x0 ESP32-S3-MacroPad-v2.0-usb-merged.bin
```

## 配置

在线配置工具：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>
连接后会自动识别为“基础版 · 仅 USB 按键”，只显示按键相关功能（无屏幕、无 WiFi、无 OTA）。
