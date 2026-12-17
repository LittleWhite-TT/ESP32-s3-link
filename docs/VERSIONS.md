# 版本策略（不覆盖旧版）

本项目按**大版本**保留历史版本：每发布一个新大版本，上一大版本的代码都会**同时**保留在三处，任何一次更新都不会覆盖旧版：

| 保留方式 | 位置 | 用途 |
| --- | --- | --- |
| Git tag | `git tag`（`v2.0-usb` / `v3.0.0`） | 完整可回溯，随时 `git checkout v2.0-usb` |
| 文件归档 | `firmware/archive/<版本>/`、`pc-tool/archive/<版本>/` | 不装 git 也能直接拿到旧固件/旧网页 |
| 发布页 | GitHub Releases | 每个大版本可单独下载 `.ino` 与 `config-tool.html` |
| 变更记录 | `CHANGELOG.md` | 每个大版本改了什么、有没有破坏性变更 |

当前大版本：**v3.0.0**；保留的旧大版本：**v2.0-usb**（原始基线）。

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
├── config-tool.html              # 当前最新版配置工具
└── archive/
    ├── v2.0-usb/config-tool.html
    └── v3.0.0/config-tool.html
```

> 归档目录里的 `.ino` 保持“父文件夹名 = 文件名”，所以 **旧版固件可以直接用 Arduino IDE 打开并烧录**，
> 不需要改名，也不需要挪位置。

## 固件与配置工具的版本对应

在线工具只有一个固定链接：

```text
https://littlewhite-tt.github.io/ESP32-s3-link/pc-tool/config-tool.html
```

页面标题下方的 **“界面版本”** 下拉框用于把界面切成与已烧录固件对应的版本，而不是写死为最新版：

| 界面版本 | 对应固件 | 实现方式 |
| --- | --- | --- |
| `v3.0.0`（默认） | 3.x（当前 `v3.0.0`） | 直接使用 `pc-tool/config-tool.html` 本身 |
| `v2.0-usb` | 2.x（原始 `v2.0-usb`） | 同一页面加 `?ui=v2.0-usb`，用 iframe 载入冻结的 `pc-tool/archive/v2.0-usb/config-tool.html` |

- 切换后地址栏会带上 `?ui=v2.0-usb`，刷新/收藏保持当前界面；切回 `v3.0.0` 会去掉该参数。
- `v2.0-usb` 归档文件本身没有改动，切换外壳只存在于当前最新版工具中。
- 用 `v3.0.0` 界面连接旧固件时，工具会读取 `INFO?` 的固件版本；版本与当前界面不匹配会在页面顶部提示，
  并提供“切换到对应界面”按钮。
- 通过 `git checkout v2.0-usb` 或直接打开 `pc-tool/archive/v2.0-usb/config-tool.html` 仍然可以单独使用旧版工具。

配置工具通过 `INFO?` 读取设备固件版本，并在页面上显示。规则：

- **新网页 + 旧固件**：网页只显示旧固件 `caps` 里声明支持的功能，不会发送旧固件不认识的命令。
- **旧网页 + 新固件**：新固件保持对 `v2.0-usb` 全部命令的兼容，不会报错。
- **配置文件 JSON**（`macropad-config-*.json`）导入时按 `version` 字段判断，高版本配置导入低版本固件会提示未支持项，不会写坏设备。

## 回滚方法

```bash
# 回到 v2.0-usb 的完整代码
git checkout v2.0-usb

# 或者只烧回旧固件（不切分支）
# 用 Arduino IDE 打开 firmware/archive/v2.0-usb/ESP32-S3-MacroPad/ESP32-S3-MacroPad.ino 直接上传
```

设备内的配置存储在 NVS 里，版本升级会**自动迁移**，不会因为刷了新版而清空按键配置。
