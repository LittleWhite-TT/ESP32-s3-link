# v4.0.0 · 单 TFT 完整版

在 v2.0-usb 的基础上增加一块 **1.8 寸 ST7735S 彩屏（160×128）**，配合电脑伴侣 `pc-agent.exe`
可以把电脑状态、天气、GIF 动画显示在屏幕上。**没有 WiFi**，所以不需要联网，也不需要配网。

## 文件

| 文件 | 说明 |
| --- | --- |
| `ESP32-S3-MacroPad-v4.0.0-merged.bin` | 全量合并镜像（bootloader + 分区表 + 应用），从 `0x0` 烧录 |

## 硬件

- ESP32-S3 开发板（8MB Flash，原生 USB，PSRAM 建议 OPI）
- v2.0-usb 的全部外设：10 键、编码器、三档开关、2 颗 LED、蜂鸣器
- 1.8 寸 ST7735S TFT 模块（8 脚 SPI）：`SCL→GPIO39`、`SDA→GPIO40`、`CS→GPIO41`、`DC→GPIO42`、`RES→GPIO47`、`BLK→GPIO1`、`VCC→3.3V`
- 接线见 [docs/wiring.md](../../docs/wiring.md)

## 功能

- v2.0-usb 的全部按键功能（宏按键 / 键盘映射 / 手柄 / 自定义快捷键 / 双击长按 / 声音）
- 屏幕 4 页：设备状态、电脑状态、天气、动画
- 编码器双击切页、长按切页
- 电脑伴侣推送：CPU / 内存 / GPU / 温度 / 网速、天气、GIF 动画
- 屏幕亮度、背光调节

## 烧录

用网页烧录器 <https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/flasher.html> 选择 `v4.0.0` 烧录，或用 esptool：

```bash
esptool.py --chip esp32s3 write_flash 0x0 ESP32-S3-MacroPad-v4.0.0-merged.bin
```

## 配置与电脑伴侣

- 配置工具：<https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html>（自动识别为“单屏版”，只显示按键 + 屏幕相关功能）
- 电脑伴侣：Release 附件里的 `pc-agent.exe`，双击运行即可推送电脑状态；加 `--city Beijing` 推天气，`--gif cat.gif` 推动画
- 想用 WiFi、时钟、音乐、收音机、OTA 等更多功能，请升级到 [v5.13.0](../v5.13.0/README.md)（硬件上只需多接可选副屏 / RGB 灯，主屏接线完全相同）
