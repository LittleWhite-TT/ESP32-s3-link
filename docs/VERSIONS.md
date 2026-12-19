# 版本策略（不覆盖旧版）

本项目按**大版本**保留历史版本：每发布一个新大版本，上一大版本的代码都会**同时**保留在三处，任何一次更新都不会覆盖旧版：

| 保留方式 | 位置 | 用途 |
| --- | --- | --- |
| Git tag | `git tag`（`v2.0-usb` / `v3.0.0` / `v4.0.0`） | 完整可回溯，随时 `git checkout v3.0.0` |
| 文件归档 | `firmware/archive/<版本>/`、`pc-tool/archive/<版本>/` | 不装 git 也能直接拿到旧固件/旧网页 |
| 发布页 | GitHub Releases | 每个大版本可单独下载 `.ino` 与 `config-tool.html` |
| 变更记录 | `CHANGELOG.md` | 每个大版本改了什么、有没有破坏性变更 |

当前大版本：**v4.0.0**（带 ST7735S 彩色屏幕 + `pc-agent.py`；界面仍是最新的 `config-tool.html`）。
保留的旧大版本：**v3.0.0**（无屏幕）、**v2.0-usb**（原始基线）。

## 目录约定

```
firmware/
├── ESP32-S3-MacroPad/            # 当前最新版固件（Arduino IDE 打开这个）
│   └── ESP32-S3-MacroPad.ino
└── archive/
    ├── v2.0-usb/
    │   └── ESP32-S3-MacroPad/    # 目录名必须与 .ino 同名，才能被 Arduino IDE 直接打开
    │       └── ESP32-S3-MacroPad.ino
    └── v3.0.0/
        └── ESP32-S3-MacroPad/
            └── ESP32-S3-MacroPad.ino

pc-tool/
├── config-tool.html              # 当前最新版配置工具（v4.0.0 界面）
├── pc-agent.py                   # v4 新增：电脑端伴侣（推电脑状态 / 天气 / GIF）
└── archive/
    ├── v2.0-usb/config-tool.html
    └── v3.0.0/config-tool.html
```

> 归档目录里的 `.ino` 保持“父文件夹名 = 文件名”，所以 **旧版固件可以直接用 Arduino IDE 打开并烧录**，
> 不需要改名，也不需要挪位置。
>
> 归档目录里的旧固件保持发布时的原样；当前 `firmware/ESP32-S3-MacroPad/` 为 v4.0.0 固件。
> 下一次大版本发布时，v4.0.0 会以同样方式归档到 `firmware/archive/v4.0.0/` 与 `pc-tool/archive/v4.0.0/`。

## 固件与配置工具的版本对应

在线工具只有一个固定链接：

```text
https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
```

页面标题下方的 **“界面版本”** 下拉框用于把界面切成与已烧录固件对应的版本，而不是写死为最新版：

| 界面版本 | 对应固件 | 实现方式 |
| --- | --- | --- |
| `v4.0.0`（默认） | 4.x（当前 `v4.0.0`，带屏幕） | 直接使用 `pc-tool/config-tool.html` 本身 |
| `v3.0.0` | 3.x（`v3.0.0`，无屏幕） | 同一页面加 `?ui=v3.0.0`，用 iframe 载入冻结的 `pc-tool/archive/v3.0.0/config-tool.html` |
| `v2.0-usb` | 2.x（原始 `v2.0-usb`） | 同一页面加 `?ui=v2.0-usb`，用 iframe 载入冻结的 `pc-tool/archive/v2.0-usb/config-tool.html` |

- 切换后地址栏会带上 `?ui=v3.0.0` / `?ui=v2.0-usb`，刷新/收藏保持当前界面；切回 `v4.0.0` 会去掉该参数。
- `v3.0.0` / `v2.0-usb` 归档文件本身没有改动，切换外壳只存在于当前最新版工具中。
- 用旧版界面（如 `v3.0.0`）时会提示“当前界面来自归档，若设备固件是 v4.0.0 请切换回 v4.0.0 界面”；
  用 `v4.0.0` 界面连接旧固件时，工具会读取 `INFO?` 的固件版本；版本与当前界面不匹配会在页面顶部提示，
  并提供“切换到对应界面”按钮。
- 通过 `git checkout v3.0.0`、`git checkout v2.0-usb` 或直接打开 `pc-tool/archive/<版本>/config-tool.html` 仍然可以单独使用旧版工具。
- `pc-agent.py` 只随当前最新版提供，**没有历史版本**；它只与 v4.0.0+ 固件通信（握手时检查 `INFO?` 的 `protocol>=3` 与 `caps` 含 `display`，旧固件会提示升级并以退出码 2 退出）。

配置工具通过 `INFO?` 读取设备固件版本，并在页面上显示。规则：

- **新网页 + 旧固件**：网页只显示旧固件 `caps` 里声明支持的功能，不会发送旧固件不认识的命令；
  v4.0.0 界面连接 v3 及更早固件时，“屏幕显示”卡片自动隐藏，并且不会发送 `DISP?` / `PC?` / `WEA?`。
- **旧网页 + 新固件**：新固件保持对旧版（`v2.0-usb` 起）全部文本命令的兼容，不会报错；
  只是在旧界面里看不到屏幕设置（可用 `DISP` / `DISP?` 串口命令直接设置，或切回 v4.0.0 界面）。
- **配置文件 JSON**（`macropad-config-*.json`）导入时按 `version` 字段判断，高版本配置导入低版本固件会提示未支持项，不会写坏设备。
- **屏幕相关 NVS 键**（`dispPage` / `dispAuto` / `dispBright`）是 v4.0.0 新增，与 core 配置版本 `CONFIG_VERSION = 5` 独立存放：
  v3 及更早固件不认识这些键、读取时会忽略，不会因此报错或清空按键配置；再次烧回 v4.0.0 时设置仍然保留。
  v4 的 `FACTORY` 恢复出厂（`prefs.clear()`）会把这些键一起清除并回到默认值（第 0 页 / 亮度 80 / 不自动轮播）。

## 回滚方法

```bash
# 回到 v3.0.0（无屏幕版）的完整代码
git checkout v3.0.0

# 回到 v2.0-usb 的完整代码
git checkout v2.0-usb

# 或者只烧回旧固件（不切分支）
# 用 Arduino IDE 打开 firmware/archive/v3.0.0/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino 直接上传
# 或 firmware/archive/v2.0-usb/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino
```

- 设备内的配置存储在 NVS 里，版本升级会**自动迁移**，不会因为刷了新版而清空按键配置。
- 从 v4.0.0 回滚到 v3.0.0 / v2.0-usb 固件只需直接烧录对应归档 `.ino`：
  屏幕会被忽略（旧固件不初始化 TFT，也不占用这些 GPIO）；`pc-agent.py` 会识别出旧固件并拒绝推流。
- 重新烧回 v4.0.0 时：
  - 必须先安装 **LovyanGFX** 库（v1.2.28 验证通过），否则编译报找不到 `LovyanGFX.hpp`；
  - N16R8 / N8R8 等 8MB Octal PSRAM 模组需要在 Arduino IDE 选择 **`PSRAM = OPI PSRAM`**（命令行 FQBN `PSRAM=opi`）；
  - v3 / v2 的按键、映射、自定义快捷键与声音设置会自动迁移，无需重新配置。
- 注意：**回滚到 v3 / v2 固件后不需要 LovyanGFX / PSRAM 设置**也能像以前一样编译；
  但 v3 / v2 固件不认识 `DISP` / `PC` / `WEA` / `ANIMSTREAM` / `ANIMCLEAR` 命令，请把配置工具界面切到对应版本。
