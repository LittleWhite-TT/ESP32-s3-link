/*
 * ESP32-S3 MacroPad / 3-Mode HID Controller
 * USB 配置版（无 WiFi）
 *
 * 模式：
 *   1. MACRO    - 预定义键盘/媒体宏 + 旋转编码器
 *   2. GAMEPAD  - USB HID 有线手柄
 *   3. NEUTRAL  - 可配置键盘映射
 *
 * 与旧版的区别：
 *   - 完全移除 WiFi / WiFiManager / WebServer / mDNS / DNS 服务器
 *   - 开机不再连 WiFi，启动快、功耗低、不占用无线资源
 *   - 所有设置改为通过 USB 串口（就是插着的那根 USB 线）完成
 *   - PC 端用 Chrome/Edge 打开“pc-tool/config-tool.html”即可，无需装软件
 *
 * 串口协议：每行一条命令，详见 docs/usage.zh-CN.md
 *
 * v3.0.0 变更要点（详见 CHANGELOG.md）：
 *   - 新增 USBHIDMouse：编码器“鼠标滚轮”改为原生 HID，不再依赖辅助程序
 *   - 新增 LOCK 命令：配置期间锁定 HID 输出，测试按键不会真的打到电脑
 *   - 键盘映射模式（NEUTRAL）也支持内置动作 / 自定义快捷键 / 双击 / 长按
 *   - 按下与释放之间 250us -> 5ms，修复偶发漏键与按键粘住
 *   - 手柄 10 键可重映射到 0-31 号 HID 按钮；编码器新增横滚 / 左摇杆 / 十字键
 *   - 配置版本迁移：升级固件不再清空已有配置
 *
 * v4.0.0 变更要点：
 *   - 新增 ST7735S 1.8 寸 128x160 SPI TFT（LovyanGFX，横屏 160x128）显示状态 / 电脑 / 天气 / 动画 4 页
 *   - 串口新增 PC / WEA / DISP / ANIMSTREAM / ANIMCLEAR 命令，固件保持离线（电脑端 pc-agent.py 走 USB 串口推送）
 *   - 编码器中间按键：短按执行原配置动作，长按 650ms 切换屏幕页面
 *   - 动画页：未收到自定义帧时播放内置动画；收到后全屏显示电脑推送的 GIF 帧，可 ANIMCLEAR 清除
 *   - 开机动画期间屏幕显示启动画面（版本号与自检进度条）
 */

#include <Preferences.h>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "USBHIDGamepad.h"
#include "USBHIDMouse.h"
#include <driver/gpio.h>
#include <stdarg.h>
#include <esp_heap_caps.h>
#include <LovyanGFX.hpp>

#define FW_VERSION "4.0.0"
#define FW_BUILD   "2026-12-19"
#define FW_PROTOCOL 3

// ================= 引脚定义 =================
const int MODE_MACRO_PIN   = 8;
const int MODE_GAMEPAD_PIN = 9;
const int LED_MACRO        = 10;
const int LED_GAMEPAD      = 11;
const int BTN_PINS[10]     = {4, 5, 6, 7, 15, 16, 17, 18, 12, 13};
const int BUZZER_PIN       = 21;

// 旋转编码器（5脚：一边3脚=编码器，一边2脚=按键）
const int ENC_CLK_PIN      = 2;   // 编码器 A 相 (CLK)
const int ENC_DT_PIN       = 3;   // 编码器 B 相 (DT)
const int ENC_SW_PIN       = 14;  // 编码器中间按键

// ================= ST7735S TFT（1.8 寸 128x160，8 脚 SPI 模块） =================
// 接线：GND->GND  VCC->3V3  SCL->GPIO39  SDA->GPIO40  RES->GPIO47  DC->GPIO42  CS->GPIO41  BLK->GPIO1
// 以上引脚避开了 GPIO26-37（Flash / Octal PSRAM，N16R8/N8R8 被占用）、GPIO19/20（USB）、
// GPIO0/3/45/46（Strapping）、GPIO43/44（UART0）。
// BLK 直接接 3V3（不需要 PWM 调光）时把 TFT_BL_PIN 改成 -1。
// 不同批次模块的方向/颜色/偏移可能不同，可用下面 5 个宏微调后重新编译。
const int TFT_SCLK_PIN = 39;
const int TFT_MOSI_PIN = 40;
const int TFT_CS_PIN   = 41;
const int TFT_DC_PIN   = 42;
const int TFT_RST_PIN  = 47;
const int TFT_BL_PIN   = 1;    // -1 = 背光不占用 GPIO
#define TFT_ROTATION     1    // 1 = 横屏 160x128；若画面上下颠倒改成 3
#define TFT_INVERT_COLOR 0    // 颜色反相（黑底变白底）时改为 1
#define TFT_RGB_ORDER    0    // 红蓝互换时改为 1
#define TFT_OFFSET_X     0    // 边缘有花屏/错位时微调（常见 0 或 2）
#define TFT_OFFSET_Y     0    // 常见 0 或 1
const int TFT_WIDTH  = 160;    // 横屏分辨率
const int TFT_HEIGHT = 128;

// ================= 全局对象 =================
USBHIDKeyboard Keyboard;
USBHIDConsumerControl Consumer;
USBHIDGamepad Gamepad;
USBHIDMouse Mouse;
Preferences prefs;

// ================= 屏幕驱动（LovyanGFX） =================
// 8 脚 ST7735S 模块按 4 线 SPI 接法：SCLK/MOSI/CS/DC/RST 由 ESP32-S3 的 SPI2_HOST 经 GPIO 矩阵驱动。
class MacroPadDisplay : public lgfx::LGFX_Device {
  lgfx::Panel_ST7735S _panel;
  lgfx::Bus_SPI       _bus;
  lgfx::Light_PWM     _light;
public:
  MacroPadDisplay() {
    {
      auto cfg = _bus.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 27000000;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = TFT_SCLK_PIN;
      cfg.pin_mosi    = TFT_MOSI_PIN;
      cfg.pin_miso    = -1;
      cfg.pin_dc      = TFT_DC_PIN;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs          = TFT_CS_PIN;
      cfg.pin_rst         = TFT_RST_PIN;
      cfg.pin_busy        = -1;
      cfg.panel_width     = 128;
      cfg.panel_height    = 160;
      cfg.memory_width    = 128;
      cfg.memory_height   = 160;
      cfg.offset_x        = TFT_OFFSET_X;
      cfg.offset_y        = TFT_OFFSET_Y;
      cfg.offset_rotation = 0;
      cfg.readable        = false;
      cfg.invert          = TFT_INVERT_COLOR ? true : false;
      cfg.rgb_order       = TFT_RGB_ORDER ? true : false;
      cfg.dlen_16bit      = false;
      cfg.bus_shared      = false;
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl      = TFT_BL_PIN;
      cfg.invert      = false;
      cfg.freq        = 12000;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
    setPanel(&_panel);
  }
};

MacroPadDisplay tft;
LGFX_Sprite canvas(&tft);

// ================= 设备锁定 =================
// 网页在连接设备后会自动发送 LOCK 1。
// 锁定期间：按键事件照常上报（网页能显示“哪个键被按下”），
// 但不产生任何 HID 输出，避免测试按键时真的往电脑里打字。
// 锁定状态不写入 NVS，重启后自动解锁。
bool hidLocked = false;


// ================= 数据结构 =================
struct KeyMap {
  uint8_t mods;   // bit0=Ctrl bit1=Shift bit2=Alt bit3=GUI
  uint8_t key;
  char name[64];
};

const uint8_t BUILTIN_ACTION_COUNT = 18;
const uint8_t CUSTOM_MACRO_MAX = 20;
const uint8_t CUSTOM_ACTION_BASE = BUILTIN_ACTION_COUNT;

struct CustomMacro {
  uint8_t mods;
  uint8_t key;
  bool enabled;
  char name[64];
};

// 串口命令 key=value 对
struct KvPair {
  String key;
  String value;
};

enum Mode {
  MODE_NONE,
  MODE_MACRO,
  MODE_GAMEPAD,
  MODE_NEUTRAL,
  MODE_ERROR
};

Mode currentMode = MODE_NONE;

int btnAction[10];
KeyMap neutralMap[10];

// NEUTRAL 模式每个按键可以绑定“内置动作 / 自定义快捷键”（与宏模式同一套动作 id）。
// 值为 NEUTRAL_USE_COMBO 时，回落到 neutralMap[].mods/.key 的普通组合键。
const int16_t NEUTRAL_USE_COMBO = -1;
int16_t neutralAction[10];

// 手柄模式：每个实体按键映射到哪个手柄按钮（0..31，-1 = 不映射）
// 默认 0..9，与 v2.0 行为完全一致（K1 -> 按钮 1）。
int16_t gamepadBtnMap[10];

// 编码器当作摇杆/十字键时，只能“点一下”再回中。
// 这里记录一个待复位的轴向脉冲，由 loop 里的定时处理复位，不用 delay。
enum AxisKind : uint8_t { AX_NONE = 0, AX_LEFT_X, AX_RIGHT_X, AX_HAT };
struct AxisPulse {
  AxisKind kind;
  int8_t value;
  uint32_t until;
};
AxisPulse axisPulse = {AX_NONE, 0, 0};

CustomMacro customMacros[CUSTOM_MACRO_MAX];

// 每个模式独立的编码器配置
// 下标: 0=MACRO, 1=GAMEPAD, 2=NEUTRAL
int encActionMode[3]   = {0, 0, 0};      // 0~6
int encSwActionMode[3] = {17, 17, 17};   // 0~17 与宏按键选项相同

unsigned long lastEncChange = 0;

// 编码器硬件状态
volatile int16_t encTransitionAccum = 0;
volatile uint8_t encPrevAB = 0;
const int8_t ENC_TRANSITIONS_PER_DETENT = 4;

uint32_t btnClickCounts[10] = {0};

struct ButtonState {
  bool rawState;
  bool candidateState;
  bool debouncedState;
  bool armedForPress;
  uint8_t stableSamples;
  uint32_t candidateSince;
  uint32_t lastEventTime;
  uint32_t pressGeneration;
  uint32_t dispatchedGeneration;
};

ButtonState btnStates[10];
ButtonState encSwState;

bool lastGamepadState[10] = {false};
// 记录“上一次真正按下的手柄按钮号”。映射可以在按住时被改掉，
// 松开时必须按旧的按钮号发 release，否则会留下卡住的按钮。
int16_t lastGamepadButton[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

// Product-grade button filter.
const uint32_t DEBOUNCE_DELAY = 28;
const uint32_t RELEASE_REARM_MS = 70;
const uint8_t STABLE_SAMPLE_COUNT = 3;
const unsigned long MODE_POLL_INTERVAL = 30;

unsigned long lastModePoll = 0;
Mode pendingMode = MODE_NONE;
uint8_t pendingModeStableReads = 0;
const uint8_t MODE_STABLE_READS_REQUIRED = 2;

// ================= 声音反馈 =================
bool keySoundEnabled = true;
const uint16_t BUZZER_FREQ = 2200;

// ================= 产品级输入引擎 =================
enum AdvancedFlags : uint8_t {
  ADV_DOUBLE = 0x01,
  ADV_LONG   = 0x02
};
const uint32_t DOUBLE_CLICK_WINDOW_MS = 450;
const uint32_t LONG_PRESS_MS = 520;
const uint32_t INPUT_REPEAT_GUARD_MS = 18;

// 按下与释放之间的保持时间。
// 原来是 250us，短于 USB 1ms 帧间隔，两个报文在某些主机上会被合并或丢弃，
// 表现为“偶尔按了没反应”或“按键粘住”。5ms 足够稳，人感觉不到延迟。
const uint32_t HID_HOLD_MS = 5;

int btnDoubleAction[10];
int btnLongAction[10];
uint8_t btnAdvancedFlags[10];

struct AdvancedButtonState {
  bool pressed;
  uint32_t pressTime;
  uint32_t lastReleaseTime;
  uint8_t clickCount;
  bool longTriggered;
  bool waitingDouble;
};
AdvancedButtonState advBtnStates[10];

uint32_t lastActionTime = 0;
uint32_t bootTime = 0;
uint32_t modeChangeCount = 0;
uint32_t lastNvsSaveTime = 0;
bool configDirty = false;

// 前向声明：Arduino IDE 会在第一个函数之前自动插入函数原型，
// 必须先让编译器知道 CoreState，否则 coreStateDefaults/coreStateApply 的原型会报错。
struct CoreState;

// ================= v4.0 屏幕显示状态 =================
enum DisplayPage : uint8_t {
  DPAGE_STATUS  = 0,   // 设备状态：模式 / 10 键 / 编码器 / 运行时间
  DPAGE_PC      = 1,   // 电脑状态：CPU / 内存 / GPU / 温度 / 网络
  DPAGE_WEATHER = 2,   // 天气：温度 / 描述 / 湿度 / 最高最低
  DPAGE_ANIM    = 3,   // 动画：电脑推流 GIF；没有自定义帧时播放内置动画
  DPAGE_COUNT   = 4
};

struct PcStats {
  bool valid;
  int8_t cpu;          // 0..100，-1 = 未知
  int8_t mem;          // 0..100，-1 = 未知
  int8_t gpu;          // 0..100，-1 = 未知（无独显或未安装 nvidia-smi）
  int16_t cpuTemp;     // 摄氏度，-999 = 未知
  int16_t gpuTemp;     // 摄氏度，-999 = 未知
  uint32_t netUp;      // 上行 KB/s
  uint32_t netDown;    // 下行 KB/s
  uint16_t cpuClock;   // MHz，0 = 未知
  uint32_t lastUpdate; // millis()
};
PcStats pcStats = {false, -1, -1, -1, -999, -999, 0, 0, 0, 0};

struct WeatherInfo {
  bool valid;
  char city[24];
  char desc[24];
  int16_t temp;
  int16_t tmin;
  int16_t tmax;
  int8_t humidity;     // 0..100，-1 = 未知
  uint16_t code;       // WMO 天气代码
  uint32_t lastUpdate; // millis()
};
WeatherInfo weatherInfo = {false, "", "", 0, 0, 0, -1, 0, 0};

struct DisplayState {
  DisplayPage page;
  bool autoRotate;
  uint8_t brightness;   // 0..100
  bool dirty;           // 需要尽快重绘当前页
  bool present;         // 屏幕驱动初始化完成
  bool canvasReady;     // 离屏画布分配成功（否则直接画到屏幕）
  uint32_t lastSwitch;  // 上次切页时间（自动轮播用）
  uint32_t lastDraw;    // 上次推屏时间
};
DisplayState disp = {DPAGE_STATUS, false, 80, true, false, false, 0, 0};

// 有离屏画布时画到 canvas 再一次性推屏，避免闪烁；分配失败则直接画到 tft
lgfx::LovyanGFX* ui = &tft;

// 二进制动画推帧协议：文本命令 ANIMSTREAM 收到 OK 后进入二进制模式，电脑发送
//   [0xA5][0x5A][0x01][160*128*2 字节 RGB565 大端像素，逐行]   一帧
//   [0xA5][0x5A][0x00]                                         结束并回到文本协议
const uint8_t  ANIM_SYNC0 = 0xA5;
const uint8_t  ANIM_SYNC1 = 0x5A;
const uint8_t  ANIM_OP_FRAME = 0x01;
const uint8_t  ANIM_OP_END   = 0x00;
const size_t   ANIM_FRAME_BYTES = (size_t)TFT_WIDTH * TFT_HEIGHT * 2;   // 40960
const uint32_t ANIM_STREAM_TIMEOUT_MS = 3000;   // 超过 3 秒没有新字节就退出推流模式
const uint32_t DISPLAY_AUTO_ROTATE_MS = 8000;   // 自动轮播间隔
const uint8_t  DISPLAY_ANIM_FPS = 15;           // 内置动画帧率
const uint32_t ENC_SW_LONG_PRESS_MS = 650;      // 编码器按键长按切页阈值

enum AnimParseState : uint8_t {
  ANIM_WAIT_SYNC0 = 0,
  ANIM_WAIT_SYNC1 = 1,
  ANIM_WAIT_OP    = 2,
  ANIM_PAYLOAD    = 3
};
uint8_t* animFrameBuf = nullptr;
bool animHasFrame = false;          // 缓冲里有完整的自定义帧（ANIMCLEAR 清除）
bool animFrameDirty = false;        // 刚收到新帧，等待推到屏幕
bool animStreamActive = false;      // 当前处于二进制推帧模式
AnimParseState animParseState = ANIM_WAIT_SYNC0;
uint32_t animPayloadRead = 0;
uint32_t animLastByteAt = 0;
uint32_t animFramesReceived = 0;
uint32_t animFramesDropped = 0;

// 编码器中间按键：短按松开时执行配置动作，长按切换屏幕页面
bool encSwHeld = false;
bool encSwLongFired = false;
uint32_t encSwPressAt = 0;

const int ACTION_NONE = BUILTIN_ACTION_COUNT - 1;

void initAdvancedStates() {
  for (int i = 0; i < 10; i++) {
    btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = ACTION_NONE;
    btnAdvancedFlags[i] = 0;
    neutralAction[i] = NEUTRAL_USE_COMBO;
    advBtnStates[i] = {false, 0, 0, 0, false, false};
  }
}

// Forward declarations
int modeIndex(Mode mode);
const char* modeName(Mode mode);
void updateMode(bool force = false);
void saveCoreConfigNVS();
void saveNeutralConfigNVS();
void saveCustomConfigNVS();

// ================= 串口发送队列 =================
// 不直接 Serial.print，避免大段 JSON 阻塞按键扫描，
// 同时保证事件日志和配置响应不会互相插行。
static const size_t TX_CAP = 6144;
static char txBuf[TX_CAP];
static size_t txHead = 0;
static size_t txTail = 0;

static size_t txUsed() { return (txHead + TX_CAP - txTail) % TX_CAP; }
static size_t txFree() { return TX_CAP - 1 - txUsed(); }

static void txPush(char c) {
  txBuf[txHead] = c;
  txHead = (txHead + 1) % TX_CAP;
}

// 配置响应：尽可能保证送达
static void txLine(const String& s) {
  if (s.length() + 1 > txFree()) return;
  for (size_t i = 0; i < s.length(); i++) txPush(s.charAt(i));
  txPush('\n');
}

// 事件日志（按键/模式提示）：低优先级，给配置响应留出空间
static void txEvent(const String& s) {
  if (s.length() + 1 + 3200 > txFree()) return;
  txLine(s);
}

static void txEventf(const char* fmt, ...) {
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  txEvent(String(buf));
}

static void txJson(const String& json) { txLine(String("JSON:") + json); }
static void txOk() { txLine("OK"); }
static void txErr(const char* msg) { txLine(String("ERR:") + msg); }

void serialPump() {
  if (txHead == txTail) return;
  int space = Serial.availableForWrite();
  if (space <= 0) return;
  if (space > 128) space = 128;
  while (space-- > 0 && txHead != txTail) {
    Serial.write((uint8_t)txBuf[txTail]);
    txTail = (txTail + 1) % TX_CAP;
  }
}

void serialDrain(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (txHead != txTail && (uint32_t)(millis() - start) < timeoutMs) {
    serialPump();
    delay(1);
  }
  Serial.flush();
}

bool advancedDoubleEnabled(int i) {
  return i >= 0 && i < 10 && (btnAdvancedFlags[i] & ADV_DOUBLE);
}
bool advancedLongEnabled(int i) {
  return i >= 0 && i < 10 && (btnAdvancedFlags[i] & ADV_LONG);
}

const uint16_t BUZZER_MS = 28;

void beepKey() {
  if (!keySoundEnabled) return;
  tone(BUZZER_PIN, BUZZER_FREQ, BUZZER_MS);
}

void announceMode(Mode mode) {
  switch (mode) {
    case MODE_MACRO:    txEvent("SOUND:MACRO"); break;
    case MODE_GAMEPAD:  txEvent("SOUND:GAMEPAD"); break;
    case MODE_NEUTRAL:  txEvent("SOUND:KEYBOARD"); break;
    default: break;
  }
}

// ================= 工具函数 =================
void resetHIDStates() {
  Keyboard.releaseAll();
  Consumer.release();

  for (int i = 0; i < 32; i++) Gamepad.releaseButton((uint8_t)i);
  for (int i = 0; i < 10; i++) {
    lastGamepadState[i] = false;
    lastGamepadButton[i] = -1;
  }
  // 摇杆/十字键回中，避免切模式后摇杆卡在偏转状态
  Gamepad.leftStick(0, 0);
  Gamepad.rightStick(0, 0);
  Gamepad.hat(HAT_CENTER);
  axisPulse.kind = AX_NONE;
}

String jsonEscape(const char* s) {
  String out;
  out.reserve(strlen(s) + 8);

  for (size_t i = 0; s[i]; i++) {
    switch (s[i]) {
      case '\"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default: out += s[i]; break;
    }
  }
  return out;
}

bool validAction(int value) {
  return value >= 0 && value < (BUILTIN_ACTION_COUNT + CUSTOM_MACRO_MAX);
}

bool validEncAction(int value) {
  return value >= 0 && value <= 9;
}

bool validMap(int mods, int key) {
  return mods >= 0 && mods <= 15 && key >= 0 && key <= 255;
}

// 手柄按钮位：0..31；-1 表示“这个键在手柄模式下不映射”
bool validGamepadButton(int value) {
  return value >= -1 && value <= 31;
}

// ================= 动作执行 =================
// 把常见 ASCII 字符转换成 HID 用法码。
// 需要 Shift 的符号会自动补上 Shift，避免“! @ # 冒号”等设置后打不出来。
static uint8_t asciiToHid(uint8_t key, uint8_t& extraMods) {
  if (key >= 'A' && key <= 'Z') {
    extraMods |= 0x02;
    return (uint8_t)(key - 'A' + 'a');
  }
  switch (key) {
    case '!': extraMods |= 0x02; return '1';
    case '@': extraMods |= 0x02; return '2';
    case '#': extraMods |= 0x02; return '3';
    case '$': extraMods |= 0x02; return '4';
    case '%': extraMods |= 0x02; return '5';
    case '^': extraMods |= 0x02; return '6';
    case '&': extraMods |= 0x02; return '7';
    case '*': extraMods |= 0x02; return '8';
    case '(': extraMods |= 0x02; return '9';
    case ')': extraMods |= 0x02; return '0';
    case '_': extraMods |= 0x02; return '-';
    case '+': extraMods |= 0x02; return '=';
    case '{': extraMods |= 0x02; return '[';
    case '}': extraMods |= 0x02; return ']';
    case '|': extraMods |= 0x02; return '\\';
    case ':': extraMods |= 0x02; return ';';
    case '"': extraMods |= 0x02; return '\'';
    case '<': extraMods |= 0x02; return ',';
    case '>': extraMods |= 0x02; return '.';
    case '?': extraMods |= 0x02; return '/';
    case '~': extraMods |= 0x02; return '`';
    default: return key;
  }
}

void executeKeyCombo(uint8_t mods, uint8_t key) {
  if (hidLocked) return;
  if (key != 0) {
    uint8_t extra = 0;
    key = asciiToHid(key, extra);
    mods |= extra;
  }
  if (mods & 0x01) Keyboard.press(KEY_LEFT_CTRL);
  if (mods & 0x02) Keyboard.press(KEY_LEFT_SHIFT);
  if (mods & 0x04) Keyboard.press(KEY_LEFT_ALT);
  if (mods & 0x08) Keyboard.press(KEY_LEFT_GUI);
  if (key != 0) Keyboard.press(key);
  delay(HID_HOLD_MS);
  Keyboard.releaseAll();
}

// 多媒体键：按下后同样保持 HID_HOLD_MS，避免 press/release 两个报文被合并。
void tapConsumer(uint16_t code) {
  if (hidLocked) return;
  Consumer.press(code);
  delay(HID_HOLD_MS);
  Consumer.release();
}

void executeCustomMacro(int index) {
  if (index < 0 || index >= CUSTOM_MACRO_MAX) return;
  if (!customMacros[index].enabled || customMacros[index].key == 0) return;
  executeKeyCombo(customMacros[index].mods, customMacros[index].key);
}

void executeAction(int action) {
  if (hidLocked) return;
  if (action >= CUSTOM_ACTION_BASE && action < CUSTOM_ACTION_BASE + CUSTOM_MACRO_MAX) {
    executeCustomMacro(action - CUSTOM_ACTION_BASE);
    return;
  }
  if (action < 0 || action >= BUILTIN_ACTION_COUNT) return;

  switch (action) {
    case 0:  executeKeyCombo(0x01, 'c'); break;
    case 1:  executeKeyCombo(0x01, 'v'); break;
    case 2:  executeKeyCombo(0x01, 'x'); break;
    case 3:  executeKeyCombo(0x01, 'a'); break;
    case 4:  tapConsumer(CONSUMER_CONTROL_VOLUME_INCREMENT); break;
    case 5:  tapConsumer(CONSUMER_CONTROL_VOLUME_DECREMENT); break;
    case 6:  tapConsumer(CONSUMER_CONTROL_MUTE); break;
    case 7:  tapConsumer(CONSUMER_CONTROL_PLAY_PAUSE); break;
    case 8:  tapConsumer(CONSUMER_CONTROL_SCAN_NEXT); break;
    case 9:  tapConsumer(CONSUMER_CONTROL_SCAN_PREVIOUS); break;
    case 10: executeKeyCombo(0x08, 'd'); break;
    case 11: executeKeyCombo(0x08, KEY_TAB); break;
    case 12: executeKeyCombo(0x04, KEY_TAB); break;
    case 13: executeKeyCombo(0x04, KEY_LEFT_ARROW); break;
    case 14: executeKeyCombo(0x04, KEY_RIGHT_ARROW); break;
    case 15: executeKeyCombo(0x01, 'z'); break;
    case 16: executeKeyCombo(0x01, 's'); break;
    default: break;
  }
}

// ================= NVS 配置读写 =================
// 使用少量二进制 Blob 保存配置，避免一次保存产生大量 NVS 写操作。
// 保留旧键读取逻辑，首次启动时自动迁移，不破坏已有配置。
// 迁移用的中间结构：任何版本的配置都先读进这里，
// 统一校验后再一次性写进全局变量，避免迁移分支各写一套赋值。
struct CoreState {
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  int16_t gamepadBtnMap[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
};

// ---------------- v5：当前版本 ----------------
struct CoreConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  int16_t gamepadBtnMap[10];      // v5 新增：按键 -> 手柄按钮
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

// ---------------- v4（旧版）：有 neutralAction，没有 gamepadBtnMap ----------------
struct CoreConfigBlobV4 {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  int16_t neutralAction[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

// ---------------- v3（v2.0-usb）原始布局 ----------------
// 字段顺序必须与 v2.0-usb 完全一致，否则迁移会读到错位数据。
struct CoreConfigBlobV3 {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  int16_t btnAction[10];
  int16_t encActionMode[3];
  int16_t encSwActionMode[3];
  int16_t btnDoubleAction[10];
  int16_t btnLongAction[10];
  uint8_t btnAdvancedFlags[10];
  uint8_t keySoundEnabled;
  uint32_t crc32;
};

struct NeutralConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  KeyMap maps[10];
  uint32_t crc32;
};

struct CustomConfigBlob {
  uint32_t magic;
  uint16_t version;
  uint16_t length;
  CustomMacro macros[CUSTOM_MACRO_MAX];
  uint32_t crc32;
};

const uint32_t NVS_CORE_MAGIC = 0x44564332UL;
const uint32_t NVS_NEUTRAL_MAGIC = 0x44564E32UL;
const uint32_t NVS_CUSTOM_MAGIC = 0x44564D32UL;

// 三个配置块各自独立版本号：改其中一个时，另外两个不会因为版本不匹配被清掉。
const uint16_t CONFIG_VERSION = 5;          // core
const uint16_t CONFIG_VERSION_NEUTRAL = 3;
const uint16_t CONFIG_VERSION_CUSTOM = 3;

uint32_t crc32Calc(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFUL;
  while (len--) {
    crc ^= *data++;
    for (uint8_t i = 0; i < 8; i++) {
      crc = (crc >> 1) ^ (0xEDB88320UL & (-(int32_t)(crc & 1)));
    }
  }
  return ~crc;
}

template<typename T>
uint32_t blobCrc(T blob) {
  blob.crc32 = 0;
  return crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob));
}

// 校验一个已读出的 Blob：魔数、版本、长度、CRC 全对才算有效。
template<typename T>
bool blobValid(T& blob, uint32_t magic, uint16_t version) {
  if (blob.magic != magic || blob.version != version || blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  blob.crc32 = saved;
  return true;
}

void saveCoreConfigNVS() {
  CoreConfigBlob blob{};
  blob.magic = NVS_CORE_MAGIC;
  blob.version = CONFIG_VERSION;
  blob.length = sizeof(blob);
  for (int i = 0; i < 10; i++) {
    blob.btnAction[i] = (int16_t)btnAction[i];
    blob.btnDoubleAction[i] = (int16_t)btnDoubleAction[i];
    blob.btnLongAction[i] = (int16_t)btnLongAction[i];
    blob.neutralAction[i] = (int16_t)neutralAction[i];
    blob.gamepadBtnMap[i] = (int16_t)gamepadBtnMap[i];
    blob.btnAdvancedFlags[i] = btnAdvancedFlags[i];
  }
  for (int i = 0; i < 3; i++) {
    blob.encActionMode[i] = (int16_t)encActionMode[i];
    blob.encSwActionMode[i] = (int16_t)encSwActionMode[i];
  }
  blob.keySoundEnabled = keySoundEnabled ? 1 : 0;
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("coreCfg", &blob, sizeof(blob));
  lastNvsSaveTime = millis();
  configDirty = false;
}

void saveNeutralConfigNVS() {
  NeutralConfigBlob blob{};
  blob.magic = NVS_NEUTRAL_MAGIC;
  blob.version = CONFIG_VERSION_NEUTRAL;
  blob.length = sizeof(blob);
  memcpy(blob.maps, neutralMap, sizeof(neutralMap));
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("neutralCfg", &blob, sizeof(blob));
}

void saveCustomConfigNVS() {
  CustomConfigBlob blob{};
  blob.magic = NVS_CUSTOM_MAGIC;
  blob.version = CONFIG_VERSION_CUSTOM;
  blob.length = sizeof(blob);
  memcpy(blob.macros, customMacros, sizeof(customMacros));
  blob.crc32 = blobCrc(blob);
  prefs.putBytes("customCfg", &blob, sizeof(blob));
}

bool loadCustomConfigBlob() {
  CustomConfigBlob blob{};
  if (prefs.getBytesLength("customCfg") != sizeof(blob)) return false;
  if (prefs.getBytes("customCfg", &blob, sizeof(blob)) != sizeof(blob)) return false;
  if (blob.magic != NVS_CUSTOM_MAGIC || blob.version != CONFIG_VERSION_CUSTOM ||
      blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  memcpy(customMacros, blob.macros, sizeof(customMacros));
  return true;
}

void loadCustomMacros() {
  bool customLoaded = loadCustomConfigBlob();
  if (!customLoaded) {
    char keyBuf[16];
    for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_m", i);
      customMacros[i].mods = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_k", i);
      customMacros[i].key = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_e", i);
      customMacros[i].enabled = prefs.getBool(keyBuf, false);
      snprintf(keyBuf, sizeof(keyBuf), "cm%d_n", i);
      String n = prefs.getString(keyBuf, "");
      strlcpy(customMacros[i].name, n.c_str(), sizeof(customMacros[i].name));
    }
  }
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    if (!validMap(customMacros[i].mods, customMacros[i].key) ||
        !customMacros[i].enabled || customMacros[i].key == 0 ||
        customMacros[i].name[0] == '\0') {
      customMacros[i].mods = 0;
      customMacros[i].key = 0;
      customMacros[i].enabled = false;
      customMacros[i].name[0] = '\0';
    }
  }
  if (!customLoaded) saveCustomConfigNVS();
}

// 默认值：与“恢复出厂设置”保持一致
static void coreStateDefaults(CoreState& s) {
  for (int i = 0; i < 10; i++) {
    s.btnAction[i] = (int16_t)(i % BUILTIN_ACTION_COUNT);
    s.btnDoubleAction[i] = (int16_t)ACTION_NONE;
    s.btnLongAction[i] = (int16_t)ACTION_NONE;
    s.neutralAction[i] = (int16_t)NEUTRAL_USE_COMBO;
    s.gamepadBtnMap[i] = (int16_t)i;      // 与 v2.0 一致：K1 -> 按钮 1
    s.btnAdvancedFlags[i] = 0;
  }
  for (int i = 0; i < 3; i++) {
    s.encActionMode[i] = 0;
    s.encSwActionMode[i] = (int16_t)ACTION_NONE;
  }
  s.keySoundEnabled = 1;
}

// 校验并写入全局变量
static void coreStateApply(const CoreState& s) {
  for (int i = 0; i < 10; i++) {
    btnAction[i] = s.btnAction[i];
    if (!validAction(btnAction[i])) btnAction[i] = ACTION_NONE;
    btnDoubleAction[i] = s.btnDoubleAction[i];
    if (!validAction(btnDoubleAction[i])) btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = s.btnLongAction[i];
    if (!validAction(btnLongAction[i])) btnLongAction[i] = ACTION_NONE;
    neutralAction[i] = s.neutralAction[i];
    if (neutralAction[i] != NEUTRAL_USE_COMBO && !validAction(neutralAction[i]))
      neutralAction[i] = NEUTRAL_USE_COMBO;
    gamepadBtnMap[i] = s.gamepadBtnMap[i];
    if (!validGamepadButton(gamepadBtnMap[i])) gamepadBtnMap[i] = (int16_t)i;
    btnAdvancedFlags[i] = s.btnAdvancedFlags[i] & (ADV_DOUBLE | ADV_LONG);
  }
  for (int i = 0; i < 3; i++) {
    encActionMode[i] = s.encActionMode[i];
    if (!validEncAction(encActionMode[i])) encActionMode[i] = 0;
    encSwActionMode[i] = s.encSwActionMode[i];
    if (!validAction(encSwActionMode[i])) encSwActionMode[i] = ACTION_NONE;
  }
  keySoundEnabled = s.keySoundEnabled != 0;
}

bool loadCoreConfigBlob() {
  CoreState st;
  coreStateDefaults(st);
  int foundVersion = 0;

  // ---------- v5：当前版本 ----------
  if (prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlob)) {
    CoreConfigBlob b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, CONFIG_VERSION)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.neutralAction[i] = b.neutralAction[i];
        st.gamepadBtnMap[i] = b.gamepadBtnMap[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 5;
    }
  }

  // ---------- v4（旧版）：没有手柄映射，沿用默认 1:1 ----------
  if (!foundVersion && prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlobV4)) {
    CoreConfigBlobV4 b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, 4)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.neutralAction[i] = b.neutralAction[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 4;
    }
  }

  // ---------- v3（v2.0-usb）：没有 neutralAction / gamepadBtnMap ----------
  if (!foundVersion && prefs.getBytesLength("coreCfg") == sizeof(CoreConfigBlobV3)) {
    CoreConfigBlobV3 b{};
    if (prefs.getBytes("coreCfg", &b, sizeof(b)) == sizeof(b) &&
        blobValid(b, NVS_CORE_MAGIC, 3)) {
      for (int i = 0; i < 10; i++) {
        st.btnAction[i] = b.btnAction[i];
        st.btnDoubleAction[i] = b.btnDoubleAction[i];
        st.btnLongAction[i] = b.btnLongAction[i];
        st.btnAdvancedFlags[i] = b.btnAdvancedFlags[i];
      }
      for (int i = 0; i < 3; i++) {
        st.encActionMode[i] = b.encActionMode[i];
        st.encSwActionMode[i] = b.encSwActionMode[i];
      }
      st.keySoundEnabled = b.keySoundEnabled;
      foundVersion = 3;
    }
  }

  if (!foundVersion) return false;

  coreStateApply(st);
  if (foundVersion < CONFIG_VERSION) saveCoreConfigNVS();   // 就地升级，下次启动走新分支
  return true;
}

bool loadNeutralConfigBlob() {
  NeutralConfigBlob blob{};
  if (prefs.getBytesLength("neutralCfg") != sizeof(blob)) return false;
  if (prefs.getBytes("neutralCfg", &blob, sizeof(blob)) != sizeof(blob)) return false;
  if (blob.magic != NVS_NEUTRAL_MAGIC || blob.version != CONFIG_VERSION_NEUTRAL ||
      blob.length != sizeof(blob)) return false;
  uint32_t saved = blob.crc32;
  blob.crc32 = 0;
  if (crc32Calc(reinterpret_cast<const uint8_t*>(&blob), sizeof(blob)) != saved) return false;
  memcpy(neutralMap, blob.maps, sizeof(neutralMap));
  return true;
}

void validateNeutralMaps() {
  for (int i = 0; i < 10; i++) {
    if (!validMap(neutralMap[i].mods, neutralMap[i].key)) {
      neutralMap[i].mods = 0;
      neutralMap[i].key = 0;
      strlcpy(neutralMap[i].name, "未映射", sizeof(neutralMap[i].name));
    }
  }
}

void loadConfig() {
  initAdvancedStates();
  // 旧配置没有手柄映射时，默认保持 K1->按钮1 的一一对应
  for (int i = 0; i < 10; i++) gamepadBtnMap[i] = (int16_t)i;
  bool coreLoaded = loadCoreConfigBlob();
  bool neutralLoaded = loadNeutralConfigBlob();

  if (!coreLoaded) {
    keySoundEnabled = prefs.getBool("keySound", true);
    char keyBuf[12];
    for (int i = 0; i < 10; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "btn%d", i);
      btnAction[i] = prefs.getInt(keyBuf, i % BUILTIN_ACTION_COUNT);
      if (!validAction(btnAction[i])) btnAction[i] = ACTION_NONE;
      btnDoubleAction[i] = ACTION_NONE;
      btnLongAction[i] = ACTION_NONE;
      btnAdvancedFlags[i] = 0;
    }
    int oldEnc = prefs.getInt("encAction", 0);
    int oldEncSw = prefs.getInt("encSwAction", ACTION_NONE);
    const char* encKeys[] = {"encM", "encG", "encN"};
    const char* encSwKeys[] = {"encSwM", "encSwG", "encSwN"};
    for (int i = 0; i < 3; i++) {
      encActionMode[i] = prefs.getInt(encKeys[i], i == 0 ? oldEnc : 0);
      if (!validEncAction(encActionMode[i])) encActionMode[i] = 0;
      encSwActionMode[i] = prefs.getInt(encSwKeys[i], i == 0 ? oldEncSw : ACTION_NONE);
      if (!validAction(encSwActionMode[i])) encSwActionMode[i] = ACTION_NONE;
    }
  }

  if (!neutralLoaded) {
    char keyBuf[12];
    for (int i = 0; i < 10; i++) {
      snprintf(keyBuf, sizeof(keyBuf), "nm%d", i);
      neutralMap[i].mods = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "nk%d", i);
      neutralMap[i].key = prefs.getUChar(keyBuf, 0);
      snprintf(keyBuf, sizeof(keyBuf), "nn%d", i);
      String n = prefs.getString(keyBuf, "未映射");
      strlcpy(neutralMap[i].name, n.c_str(), sizeof(neutralMap[i].name));
    }
  }

  validateNeutralMaps();
  loadCustomMacros();

  if (!coreLoaded) saveCoreConfigNVS();
  if (!neutralLoaded) saveNeutralConfigNVS();
  if (prefs.getBytesLength("customCfg") != sizeof(CustomConfigBlob)) saveCustomConfigNVS();
}

// ================= 旋转编码器硬件层 =================
static const int8_t ENC_QUAD_TABLE[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

static inline uint8_t IRAM_ATTR readEncoderABISR() {
  uint8_t a = gpio_get_level((gpio_num_t)ENC_CLK_PIN) ? 1 : 0;
  uint8_t b = gpio_get_level((gpio_num_t)ENC_DT_PIN) ? 1 : 0;
  return (uint8_t)((a << 1) | b);
}

void IRAM_ATTR encoderISR() {
  uint8_t currAB = readEncoderABISR();
  uint8_t index = (uint8_t)((encPrevAB << 2) | currAB);
  int8_t step = ENC_QUAD_TABLE[index & 0x0F];
  encPrevAB = currAB;

  if (step != 0) {
    encTransitionAccum += step;
    if (encTransitionAccum > 64) encTransitionAccum = 64;
    if (encTransitionAccum < -64) encTransitionAccum = -64;
  }
}

uint8_t readEncoderAB() {
  uint8_t a = digitalRead(ENC_CLK_PIN) ? 1 : 0;
  uint8_t b = digitalRead(ENC_DT_PIN) ? 1 : 0;
  return (uint8_t)((a << 1) | b);
}

void syncEncoderState() {
  noInterrupts();
  encTransitionAccum = 0;
  encPrevAB = readEncoderAB();
  interrupts();
}

void setupEncoderInterrupts() {
  syncEncoderState();
  attachInterrupt(digitalPinToInterrupt(ENC_CLK_PIN), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT_PIN), encoderISR, CHANGE);
}

// ---------- 摇杆 / 十字键脉冲 ----------
// 编码器只有“转一下”，而摇杆是绝对量：推一下再回中，靠定时复位实现，不阻塞主循环。
void applyAxis(AxisKind kind, int8_t value) {
  switch (kind) {
    case AX_LEFT_X:  Gamepad.leftStick(value, 0); break;
    case AX_RIGHT_X: Gamepad.rightStick(value, 0); break;
    case AX_HAT:     Gamepad.hat((uint8_t)value); break;
    default: break;
  }
}

void gamepadAxisPulse(AxisKind kind, int8_t value, uint32_t holdMs) {
  if (hidLocked) return;
  applyAxis(kind, value);
  axisPulse.kind = kind;
  axisPulse.value = value;
  axisPulse.until = millis() + holdMs;
}

void processAxisPulse(uint32_t now) {
  if (axisPulse.kind == AX_NONE) return;
  if ((int32_t)(now - axisPulse.until) < 0) return;
  applyAxis(axisPulse.kind, (int8_t)HAT_CENTER);
  axisPulse.kind = AX_NONE;
}

void executeNeutral(int idx) {
  if (idx < 0 || idx >= 10) return;
  // 绑定了动作（内置动作 / 自定义快捷键）时优先走动作通道，
  // 这样键盘映射模式也能用媒体键、也能被双击/长按复用。
  if (neutralAction[idx] != NEUTRAL_USE_COMBO) {
    executeAction(neutralAction[idx]);
    return;
  }
  if (neutralMap[idx].key == 0) return;
  executeKeyCombo(neutralMap[idx].mods, neutralMap[idx].key);
}

void executeEncAction(int action, int direction) {
  if (direction == 0) return;

  // 亮度是唯一需要系统级支持的一项：标准 HID 无法调节外部显示器亮度。
  // 保留事件输出，便于将来由上位机接管；网页端已禁用该选项。
  if (action == 1) {
    txEventf("BRIGHTNESS:%d", direction);
    return;
  }

  if (hidLocked) return;

  switch (action) {
    case 0:
      tapConsumer(direction > 0 ? CONSUMER_CONTROL_VOLUME_INCREMENT
                                : CONSUMER_CONTROL_VOLUME_DECREMENT);
      break;
    case 2:
      // 原生鼠标滚轮（v2.1 起不再依赖辅助程序）
      Mouse.move(0, 0, (int8_t)(direction > 0 ? 1 : -1));
      break;
    case 3:
      executeKeyCombo(0x01, direction > 0 ? '+' : '-');
      break;
    case 4:
      executeKeyCombo(0x09, direction > 0 ? KEY_RIGHT_ARROW : KEY_LEFT_ARROW);
      break;
    case 5:
      executeKeyCombo(direction > 0 ? 0x01 : 0x03, KEY_TAB);
      break;
    case 7:
      // 横向滚动：按住 Shift 再滚轮（浏览器 / 编辑器通用），
      // 不用 pan 参数，兼容 arduino-esp32 2.x 的 USBHIDMouse API。
      Keyboard.press(KEY_LEFT_SHIFT);
      delay(HID_HOLD_MS);
      Mouse.move(0, 0, (int8_t)(direction > 0 ? 1 : -1));
      delay(HID_HOLD_MS);
      Keyboard.releaseAll();
      break;
    case 8:
      // 手柄左摇杆 X：点一下再回中
      gamepadAxisPulse(AX_LEFT_X, (int8_t)(direction > 0 ? 100 : -100), 90);
      break;
    case 9:
      // 手柄十字键左右
      gamepadAxisPulse(AX_HAT, (int8_t)(direction > 0 ? HAT_RIGHT : HAT_LEFT), 90);
      break;
    default:
      break;
  }
}

void processEncoderRotation(uint32_t now) {
  const int mIdx = modeIndex(currentMode);
  if (mIdx < 0) {
    noInterrupts();
    encTransitionAccum = 0;
    interrupts();
    return;
  }

  int16_t detents = 0;
  noInterrupts();
  while (encTransitionAccum >= ENC_TRANSITIONS_PER_DETENT && detents < 8) {
    encTransitionAccum -= ENC_TRANSITIONS_PER_DETENT;
    detents++;
  }
  while (encTransitionAccum <= -ENC_TRANSITIONS_PER_DETENT && detents > -8) {
    encTransitionAccum += ENC_TRANSITIONS_PER_DETENT;
    detents--;
  }
  interrupts();

  if (!detents) return;

  static uint32_t lastDetentAt = 0;
  uint32_t interval = lastDetentAt ? now - lastDetentAt : 999;
  lastDetentAt = now;

  int multiplier = 1;
  if (interval < 35) multiplier = 4;
  else if (interval < 75) multiplier = 2;

  int sign = detents > 0 ? 1 : -1;
  int count = abs(detents) * multiplier;
  if (count > 12) count = 12;

  for (int i = 0; i < count; i++) {
    executeEncAction(encActionMode[mIdx], sign);
  }
  lastEncChange = now;
}

// ================= 模式管理 =================
const char* modeName(Mode mode) {
  switch (mode) {
    case MODE_MACRO: return "macro";
    case MODE_GAMEPAD: return "gamepad";
    case MODE_NEUTRAL: return "neutral";
    case MODE_ERROR: return "error";
    case MODE_NONE:
    default: return "none";
  }
}

int modeIndex(Mode mode) {
  switch (mode) {
    case MODE_MACRO:   return 0;
    case MODE_GAMEPAD: return 1;
    case MODE_NEUTRAL: return 2;
    default: return -1;
  }
}

Mode readModeFromPins() {
  bool macroOn = digitalRead(MODE_MACRO_PIN) == LOW;
  bool gamepadOn = digitalRead(MODE_GAMEPAD_PIN) == LOW;

  if (macroOn && !gamepadOn) return MODE_MACRO;
  if (gamepadOn && !macroOn) return MODE_GAMEPAD;
  if (!macroOn && !gamepadOn) return MODE_NEUTRAL;
  return MODE_ERROR;
}

void updateMode(bool force) {
  Mode sampledMode = readModeFromPins();

  if (!force) {
    if (sampledMode != pendingMode) {
      pendingMode = sampledMode;
      pendingModeStableReads = 1;
      return;
    }
    if (pendingModeStableReads < MODE_STABLE_READS_REQUIRED + 1) {
      pendingModeStableReads++;
      return;
    }
    if (sampledMode == currentMode) return;
  }

  pendingMode = sampledMode;
  pendingModeStableReads = MODE_STABLE_READS_REQUIRED + 1;

  Mode newMode = sampledMode;
  Mode oldMode = currentMode;

  if (oldMode == MODE_GAMEPAD || newMode != oldMode) resetHIDStates();

  currentMode = newMode;
  syncEncoderState();
  modeChangeCount++;
  disp.dirty = true;   // 状态页顶栏 / 键位提示随模式变化立即重绘

  for (int i = 0; i < 10; i++) {
    bool held = btnStates[i].debouncedState;
    advBtnStates[i] = {held, millis(), 0, 0, false, false};
    btnStates[i].armedForPress = !held;
    btnStates[i].candidateState = held;
    btnStates[i].rawState = held;
    btnStates[i].stableSamples = STABLE_SAMPLE_COUNT;
    btnStates[i].candidateSince = millis();
    btnStates[i].pressGeneration = 0;
    btnStates[i].dispatchedGeneration = 0;
  }

  if (currentMode == MODE_MACRO) {
    digitalWrite(LED_MACRO, HIGH);
    digitalWrite(LED_GAMEPAD, LOW);
  } else if (currentMode == MODE_GAMEPAD) {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, HIGH);
  } else if (currentMode == MODE_NEUTRAL || currentMode == MODE_ERROR) {
    digitalWrite(LED_MACRO, HIGH);
    digitalWrite(LED_GAMEPAD, HIGH);
  } else {
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, LOW);
  }

  if (oldMode != newMode && modeIndex(currentMode) >= 0) announceMode(currentMode);
}

// ================= 串口配置协议 =================
int parsePairs(const String& body, KvPair* out, int maxPairs) {
  int n = 0;
  int start = 0;
  while (start <= (int)body.length() && n < maxPairs) {
    int semi = body.indexOf(';', start);
    String token = (semi < 0) ? body.substring(start) : body.substring(start, semi);
    token.trim();
    if (token.length()) {
      int eq = token.indexOf('=');
      if (eq > 0) {
        out[n].key = token.substring(0, eq);
        out[n].key.trim();
        out[n].value = token.substring(eq + 1);
        out[n].value.trim();
        n++;
      }
    }
    if (semi < 0) break;
    start = semi + 1;
  }
  return n;
}

const String* pairValue(const KvPair* kv, int n, const char* key) {
  for (int i = 0; i < n; i++) {
    if (kv[i].key == key) return &kv[i].value;
  }
  return nullptr;
}

// 严格整数解析：整段必须是十进制整数（可带正负号），不接受 "12abc" 之类
bool parseIntStrict(const String& s, int& out) {
  int len = (int)s.length();
  if (len <= 0) return false;
  int i = 0;
  bool neg = false;
  if (s[0] == '-' || s[0] == '+') { neg = (s[0] == '-'); i = 1; }
  if (i >= len) return false;
  long v = 0;
  for (; i < len; i++) {
    char c = s[i];
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
    if (v > 100000000L) return false;
  }
  out = (int)(neg ? -v : v);
  return true;
}

int parseIntArg(const String& args, const char* key) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* v = pairValue(kv, n, key);
  if (v) return v->toInt();
  String t = args;
  t.trim();
  return t.toInt();
}

int modeIndexFromString(const String& s) {
  if (s == "macro" || s == "0") return 0;
  if (s == "gamepad" || s == "1") return 1;
  if (s == "neutral" || s == "2") return 2;
  return -1;
}

void cmdMode() {
  txJson(String("{\"mode\":\"") + modeName(currentMode) + "\"}");
}

void cmdStatus() {
  String j;
  j.reserve(420);
  j = "{\"mode\":\"";
  j += modeName(currentMode);
  j += "\",\"uptime\":";
  j += String((unsigned long)(millis() / 1000UL));
  j += ",\"heap\":";
  j += String((unsigned long)ESP.getFreeHeap());
  j += ",\"minHeap\":";
  j += String((unsigned long)ESP.getMinFreeHeap());
  j += ",\"modeChanges\":";
  j += String((unsigned long)modeChangeCount);
  j += ",\"sound\":";
  j += keySoundEnabled ? "true" : "false";
  j += ",\"pressed\":[";
  for (int i = 0; i < 10; i++) {
    j += btnStates[i].debouncedState ? "1" : "0";
    if (i < 9) j += ",";
  }
  j += "],\"counts\":[";
  for (int i = 0; i < 10; i++) {
    j += String((unsigned long)btnClickCounts[i]);
    if (i < 9) j += ",";
  }
  j += "],\"link\":\"usb\",\"lock\":";
  j += hidLocked ? "true" : "false";
  j += ",\"version\":\"";
  j += FW_VERSION;
  j += "\"}";
  txJson(j);
}

void cmdButtons() {
  String j;
  j.reserve(260);
  j = "{\"pressed\":[";
  for (int i = 0; i < 10; i++) {
    j += btnStates[i].debouncedState ? "1" : "0";
    if (i < 9) j += ",";
  }
  j += "],\"counts\":[";
  for (int i = 0; i < 10; i++) {
    j += String((unsigned long)btnClickCounts[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdMacro(const String& modeArg) {
  int idx = modeIndexFromString(modeArg);
  if (idx < 0) { txErr("bad mode"); return; }
  static const char* names[3] = {"macro", "gamepad", "neutral"};

  String j;
  j.reserve(300);
  if (idx == 0) {
    j = "{\"btn\":[";
    for (int i = 0; i < 10; i++) {
      j += String(btnAction[i]);
      if (i < 9) j += ",";
    }
    j += "],";
  } else {
    j = "{";
    if (idx == 1) {
      // 手柄模式下顺便带出按键映射，网页不用多发一条命令
      j += "\"btnMap\":[";
      for (int i = 0; i < 10; i++) {
        j += String((int)gamepadBtnMap[i]);
        if (i < 9) j += ",";
      }
      j += "],";
    }
  }
  j += "\"enc\":";
  j += String(encActionMode[idx]);
  j += ",\"encSw\":";
  j += String(encSwActionMode[idx]);
  j += ",\"mode\":\"";
  j += names[idx];
  j += "\"}";
  txJson(j);
}

void cmdAdvanced() {
  String j;
  j.reserve(520);
  j = "{\"flags\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnAdvancedFlags[i]);
    if (i < 9) j += ",";
  }
  j += "],\"double\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnDoubleAction[i]);
    if (i < 9) j += ",";
  }
  j += "],\"long\":[";
  for (int i = 0; i < 10; i++) {
    j += String(btnLongAction[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdMaps() {
  String j;
  j.reserve(1000);
  j = "[";
  for (int i = 0; i < 10; i++) {
    j += "{\"idx\":";
    j += String(i);
    j += ",\"mods\":";
    j += String(neutralMap[i].mods);
    j += ",\"key\":";
    j += String(neutralMap[i].key);
    j += ",\"action\":";
    j += String((int)neutralAction[i]);
    j += ",\"name\":\"";
    j += jsonEscape(neutralMap[i].name);
    j += "\"}";
    if (i < 9) j += ",";
  }
  j += "]";
  txJson(j);
}

// 手柄模式：读取 / 设置“实体按键 -> HID 手柄按钮号”
void cmdGameMaps() {
  String j;
  j.reserve(140);
  j = "{\"btn\":[";
  for (int i = 0; i < 10; i++) {
    j += String((int)gamepadBtnMap[i]);
    if (i < 9) j += ",";
  }
  j += "]}";
  txJson(j);
}

void cmdSetGamepadMap(const String& args) {
  KvPair kv[4];
  int n = parsePairs(args, kv, 4);
  const String* pIdx = pairValue(kv, n, "idx");
  const String* pBtn = pairValue(kv, n, "btn");
  if (!pIdx || !pBtn) { txErr("missing idx/btn"); return; }

  int idx = pIdx->toInt();
  int btn = pBtn->toInt();
  if (idx < 0 || idx > 9 || !validGamepadButton(btn)) { txErr("invalid"); return; }

  gamepadBtnMap[idx] = (int16_t)btn;
  saveCoreConfigNVS();
  txOk();
}

void cmdResetGamepadMap() {
  for (int i = 0; i < 10; i++) gamepadBtnMap[i] = (int16_t)i;
  saveCoreConfigNVS();
  txOk();
}

void cmdCustoms() {
  String j;
  j.reserve(2800);
  j = "[";
  bool first = true;
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    if (!customMacros[i].enabled) continue;
    if (!first) j += ",";
    first = false;
    j += "{\"id\":";
    j += String(i);
    j += ",\"action\":";
    j += String(CUSTOM_ACTION_BASE + i);
    j += ",\"mods\":";
    j += String(customMacros[i].mods);
    j += ",\"key\":";
    j += String(customMacros[i].key);
    j += ",\"name\":\"";
    j += jsonEscape(customMacros[i].name);
    j += "\"}";
  }
  j += "]";
  txJson(j);
}

void cmdSound() {
  txJson(String("{\"enabled\":") + (keySoundEnabled ? "true}" : "false}"));
}

void cmdInfo() {
  String j;
  j.reserve(480);
  j = "{\"version\":\"";
  j += FW_VERSION;
  j += "\",\"build\":\"";
  j += FW_BUILD;
  j += "\",\"protocol\":";
  j += String(FW_PROTOCOL);
  j += ",\"builtinActions\":";
  j += String(BUILTIN_ACTION_COUNT);
  j += ",\"customMax\":";
  j += String(CUSTOM_MACRO_MAX);
  j += ",\"buttons\":10,\"transport\":\"usb-serial\",\"wifi\":false";
  // 屏幕能力：网页 / 电脑端脚本据此判断是否支持显示相关命令
  j += ",\"display\":{\"driver\":\"ST7735S\",\"width\":160,\"height\":128,\"pages\":4}";
  // 能力位：网页据此隐藏固件不支持的功能，避免新旧搭配时刷 ERR。
  j += ",\"caps\":[\"lock\",\"mouse\",\"action-map\",\"neutral-advanced\",\"gamepad-map\",\"enc-extra\",\"display\",\"pc-stats\",\"weather\",\"anim-stream\"]";
  j += ",\"encActions\":10}";
  txJson(j);
}

void cmdLock() {
  txJson(String("{\"lock\":") + (hidLocked ? "true}" : "false}"));
}

void cmdSave(const String& args) {
  KvPair kv[16];
  int n = parsePairs(args, kv, 16);
  if (!n) { txErr("empty"); return; }

  String mode = "macro";
  if (const String* v = pairValue(kv, n, "mode")) mode = *v;
  int idx = modeIndexFromString(mode);
  if (idx < 0) { txErr("bad mode"); return; }

  int newEnc = encActionMode[idx];
  int newEncSw = encSwActionMode[idx];
  int newBtn[10];
  for (int i = 0; i < 10; i++) newBtn[i] = btnAction[i];

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    if (k == "mode") {
      continue;
    } else if (k == "enc") {
      int v = kv[i].value.toInt();
      if (!validEncAction(v)) { txErr("bad enc"); return; }
      newEnc = v;
    } else if (k == "encSw") {
      int v = kv[i].value.toInt();
      if (!validAction(v)) { txErr("bad encSw"); return; }
      newEncSw = v;
    } else if (k.startsWith("btn")) {
      int bi = k.substring(3).toInt();
      int v = kv[i].value.toInt();
      if (bi < 0 || bi > 9 || !validAction(v)) { txErr("bad btn"); return; }
      if (idx != 0) { txErr("btn only in macro mode"); return; }
      newBtn[bi] = v;
    } else {
      txErr("unknown field");
      return;
    }
  }

  encActionMode[idx] = newEnc;
  encSwActionMode[idx] = newEncSw;
  if (idx == 0) {
    for (int i = 0; i < 10; i++) btnAction[i] = newBtn[i];
  }
  saveCoreConfigNVS();
  txOk();
}

void cmdAdvSave(const String& args) {
  KvPair kv[12];
  int n = parsePairs(args, kv, 12);
  if (n <= 0) { txErr("empty"); return; }

  int d[10], l[10], f[10];
  for (int i = 0; i < 10; i++) {
    d[i] = btnDoubleAction[i];
    l[i] = btnLongAction[i];
    f[i] = btnAdvancedFlags[i];
  }

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    if (k.length() != 2 || k[0] != 'i') { txErr("bad key"); return; }
    int bidx = k[1] - '0';
    if (bidx < 0 || bidx > 9) { txErr("bad idx"); return; }
    int p1 = kv[i].value.indexOf(',');
    int p2 = (p1 >= 0) ? kv[i].value.indexOf(',', p1 + 1) : -1;
    if (p1 < 0 || p2 < 0) { txErr("bad value"); return; }
    int nd = kv[i].value.substring(0, p1).toInt();
    int nl = kv[i].value.substring(p1 + 1, p2).toInt();
    int nf = kv[i].value.substring(p2 + 1).toInt();
    if (!validAction(nd) || !validAction(nl) || nf < 0 || nf > 3) {
      txErr("bad action");
      return;
    }
    d[bidx] = nd;
    l[bidx] = nl;
    f[bidx] = nf;
  }

  for (int i = 0; i < 10; i++) {
    btnDoubleAction[i] = d[i];
    btnLongAction[i] = l[i];
    btnAdvancedFlags[i] = (uint8_t)f[i];
  }
  saveCoreConfigNVS();
  txOk();
}

void cmdSetMap(const String& args) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* pIdx = pairValue(kv, n, "idx");
  if (!pIdx) { txErr("missing idx"); return; }

  int idx = pIdx->toInt();
  if (idx < 0 || idx > 9) { txErr("bad idx"); return; }

  const String* pAction = pairValue(kv, n, "action");
  const String* pMods = pairValue(kv, n, "mods");
  const String* pKey = pairValue(kv, n, "key");
  const String* pName = pairValue(kv, n, "name");

  int newAction = neutralAction[idx];
  int newMods = neutralMap[idx].mods;
  int newKey = neutralMap[idx].key;

  if (pAction) {
    // 方式一：绑定动作（内置动作 / 自定义快捷键），与宏模式同一套 id
    int action = pAction->toInt();
    if (action != NEUTRAL_USE_COMBO && !validAction(action)) { txErr("bad action"); return; }
    newAction = action;
    if (action != NEUTRAL_USE_COMBO) { newMods = 0; newKey = 0; }
  } else {
    // 方式二：普通组合键
    if (!pMods || !pKey) { txErr("missing mods/key"); return; }
    int mods = pMods->toInt();
    int key = pKey->toInt();
    if (!validMap(mods, key)) { txErr("invalid"); return; }
    newMods = mods;
    newKey = key;
    newAction = NEUTRAL_USE_COMBO;
  }

  neutralAction[idx] = (int16_t)newAction;
  neutralMap[idx].mods = (uint8_t)newMods;
  neutralMap[idx].key = (uint8_t)newKey;

  bool empty = (newAction == NEUTRAL_USE_COMBO && newKey == 0);
  if (empty) {
    strlcpy(neutralMap[idx].name, "未映射", sizeof(neutralMap[idx].name));
  } else if (pName && pName->length()) {
    strlcpy(neutralMap[idx].name, pName->c_str(), sizeof(neutralMap[idx].name));
  } else if (neutralMap[idx].name[0] == '\0') {
    strlcpy(neutralMap[idx].name, "自定义", sizeof(neutralMap[idx].name));
  }

  saveNeutralConfigNVS();
  saveCoreConfigNVS();   // neutralAction 保存在 core 块
  txOk();
}

void cmdClearMap(const String& args) {
  int idx = parseIntArg(args, "idx");
  if (idx < 0 || idx > 9) { txErr("invalid"); return; }
  neutralMap[idx] = {0, 0, "未映射"};
  neutralAction[idx] = NEUTRAL_USE_COMBO;
  saveNeutralConfigNVS();
  saveCoreConfigNVS();
  txOk();
}

void cmdResetMaps() {
  for (int i = 0; i < 10; i++) {
    neutralMap[i] = {0, 0, "未映射"};
    neutralAction[i] = NEUTRAL_USE_COMBO;
  }
  saveNeutralConfigNVS();
  saveCoreConfigNVS();
  txOk();
}

void cmdResetCounts() {
  for (int i = 0; i < 10; i++) btnClickCounts[i] = 0;
  txOk();
}

void cmdCustomSave(const String& args) {
  KvPair kv[8];
  int n = parsePairs(args, kv, 8);
  const String* pMods = pairValue(kv, n, "mods");
  const String* pKey = pairValue(kv, n, "key");
  const String* pName = pairValue(kv, n, "name");
  if (!pMods || !pKey || !pName) { txErr("missing"); return; }

  int mods = pMods->toInt();
  int key = pKey->toInt();
  String name = *pName;
  name.trim();

  if (!validMap(mods, key) || key == 0 || name.length() == 0 || name.length() >= 64) {
    txErr("invalid");
    return;
  }

  int idx = -1;
  if (const String* pId = pairValue(kv, n, "id")) idx = pId->toInt();
  if (idx < 0 || idx >= CUSTOM_MACRO_MAX) {
    idx = -1;
    for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
      if (!customMacros[i].enabled) { idx = i; break; }
    }
  }
  if (idx < 0) { txErr("full"); return; }

  customMacros[idx].mods = (uint8_t)mods;
  customMacros[idx].key = (uint8_t)key;
  customMacros[idx].enabled = true;
  strlcpy(customMacros[idx].name, name.c_str(), sizeof(customMacros[idx].name));
  saveCustomConfigNVS();
  txOk();
}

void cmdCustomDel(const String& args) {
  int idx = parseIntArg(args, "id");
  if (idx < 0 || idx >= CUSTOM_MACRO_MAX) { txErr("invalid"); return; }

  int action = CUSTOM_ACTION_BASE + idx;
  bool coreChanged = false;

  for (int i = 0; i < 10; i++) {
    if (btnAction[i] == action) { btnAction[i] = ACTION_NONE; coreChanged = true; }
    if (btnDoubleAction[i] == action) { btnDoubleAction[i] = ACTION_NONE; coreChanged = true; }
    if (btnLongAction[i] == action) { btnLongAction[i] = ACTION_NONE; coreChanged = true; }
    if (neutralAction[i] == action) { neutralAction[i] = NEUTRAL_USE_COMBO; coreChanged = true; }
  }
  for (int i = 0; i < 3; i++) {
    if (encSwActionMode[i] == action) { encSwActionMode[i] = ACTION_NONE; coreChanged = true; }
  }
  if (coreChanged) saveCoreConfigNVS();

  customMacros[idx].mods = 0;
  customMacros[idx].key = 0;
  customMacros[idx].enabled = false;
  customMacros[idx].name[0] = '\0';
  saveCustomConfigNVS();
  txOk();
}

void cmdSetSound(const String& args) {
  String v = args;
  v.trim();
  if (v.startsWith("enabled=")) v = v.substring(8);
  v.toLowerCase();

  bool on;
  if (v == "1" || v == "true" || v == "on") on = true;
  else if (v == "0" || v == "false" || v == "off") on = false;
  else { txErr("bad value"); return; }

  keySoundEnabled = on;
  saveCoreConfigNVS();
  txOk();
}

// LOCK 1 / LOCK 0 / LOCK?
// 锁定期间不产生任何 HID 输出（键盘、媒体键、手柄、鼠标全部静默），
// 但按键事件与蜂鸣照常，网页依然能显示“哪个键被按下”。
void cmdSetLock(const String& args) {
  String v = args;
  v.trim();
  if (v.startsWith("lock=")) v = v.substring(5);
  if (v.startsWith("enabled=")) v = v.substring(8);
  v.toLowerCase();

  bool on;
  if (v == "1" || v == "true" || v == "on") on = true;
  else if (v == "0" || v == "false" || v == "off") on = false;
  else { txErr("bad value"); return; }

  // 无论加锁还是解锁，先把手里的按键全部松掉，避免残留按下状态。
  resetHIDStates();
  hidLocked = on;
  cmdLock();
}

void cmdFactory() {  prefs.clear();

  for (int i = 0; i < 10; i++) {
    btnAction[i] = i % BUILTIN_ACTION_COUNT;
    btnDoubleAction[i] = ACTION_NONE;
    btnLongAction[i] = ACTION_NONE;
    btnAdvancedFlags[i] = 0;
    neutralAction[i] = NEUTRAL_USE_COMBO;
    gamepadBtnMap[i] = (int16_t)i;
    neutralMap[i] = {0, 0, "未映射"};
    btnClickCounts[i] = 0;
  }
  for (int i = 0; i < 3; i++) {
    encActionMode[i] = 0;
    encSwActionMode[i] = ACTION_NONE;
  }
  for (int i = 0; i < CUSTOM_MACRO_MAX; i++) {
    customMacros[i] = {0, 0, false, ""};
  }
  keySoundEnabled = true;

  saveCoreConfigNVS();
  saveNeutralConfigNVS();
  saveCustomConfigNVS();

  txOk();
  serialDrain(400);
  delay(80);
  ESP.restart();
}

void handleCommand(const String& raw) {
  String line = raw;
  line.trim();
  if (!line.length()) return;

  // ---------- 兼容原有 Windows 辅助程序 ----------
  if (line == "PING") { txLine("PONG"); return; }
  if (line == "GETMODE") {
    String m;
    switch (currentMode) {
      case MODE_MACRO: m = "MACRO"; break;
      case MODE_GAMEPAD: m = "GAMEPAD"; break;
      case MODE_NEUTRAL: m = "KEYBOARD"; break;
      case MODE_ERROR: m = "ERROR"; break;
      default: m = "NONE"; break;
    }
    txLine(String("MODE:") + m);
    return;
  }

  // ---------- 读取 ----------
  if (line == "MODE?") { cmdMode(); return; }
  if (line == "STATUS?") { cmdStatus(); return; }
  if (line == "BTN?") { cmdButtons(); return; }
  if (line == "ADV?") { cmdAdvanced(); return; }
  if (line == "MAPS?") { cmdMaps(); return; }
  if (line == "GMAPS?") { cmdGameMaps(); return; }
  if (line == "CUSTOMS?") { cmdCustoms(); return; }
  if (line == "SOUND?") { cmdSound(); return; }
  if (line == "INFO?") { cmdInfo(); return; }
  if (line == "LOCK?") { cmdLock(); return; }
  if (line == "DISP?") { cmdDispQuery(); return; }
  if (line == "PC?") { cmdPcQuery(); return; }
  if (line == "WEA?") { cmdWeatherQuery(); return; }
  if (line == "HELP?") {
    txLine("CMD: MODE? STATUS? BTN? MACRO?<macro|gamepad|neutral> ADV? MAPS? GMAPS? CUSTOMS? SOUND? LOCK? INFO? DISP? PC? WEA? | LOCK 1|0 | SAVE ... | SETMAP idx=..;action=.. | SETMAP idx=..;mods=..;key=.. | CLEARMAP idx=.. | RESETMAPS | SETGMAP idx=..;btn=.. | RESETGMAP | RESETCOUNTS | ADVSAVE ... | CUSTOMSAVE ... | CUSTOMDEL ... | SOUND 1|0 | SOUNDTEST | FACTORY | PC cpu=..;mem=..;gpu=..;cputemp=..;gputemp=..;up=..;down=..;clock=.. | WEA city=..;temp=..;desc=..;hum=..;tmin=..;tmax=..;code=.. | DISP page=0..3|status|pc|weather|anim|next|prev;auto=0|1;bright=0..100 | ANIMSTREAM | ANIMCLEAR");
    return;
  }
  if (line.startsWith("MACRO?")) {
    String m = line.substring(6);
    m.trim();
    cmdMacro(m);
    return;
  }

  // ---------- 写入 ----------
  if (line.startsWith("SAVE ")) { cmdSave(line.substring(5)); return; }
  if (line.startsWith("ADVSAVE ")) { cmdAdvSave(line.substring(8)); return; }
  if (line.startsWith("SETMAP ")) { cmdSetMap(line.substring(7)); return; }
  if (line.startsWith("SETGMAP ")) { cmdSetGamepadMap(line.substring(8)); return; }
  if (line == "RESETGMAP") { cmdResetGamepadMap(); return; }
  if (line.startsWith("CLEARMAP ")) { cmdClearMap(line.substring(9)); return; }
  if (line == "RESETMAPS") { cmdResetMaps(); return; }
  if (line == "RESETCOUNTS") { cmdResetCounts(); return; }
  if (line.startsWith("CUSTOMSAVE ")) { cmdCustomSave(line.substring(11)); return; }
  if (line.startsWith("CUSTOMDEL ")) { cmdCustomDel(line.substring(10)); return; }
  if (line.startsWith("SOUND ")) { cmdSetSound(line.substring(6)); return; }
  if (line.startsWith("LOCK ")) { cmdSetLock(line.substring(5)); return; }
  if (line == "SOUNDTEST") {
    beepKey();
    txEvent("SOUND:TEST");
    txOk();
    return;
  }
  if (line == "FACTORY") { cmdFactory(); return; }

  // ---------- v4.0 屏幕 / 电脑信息 / 天气 / 动画推流 ----------
  if (line.startsWith("PC ")) { cmdPcStats(line.substring(3)); return; }
  if (line.startsWith("WEA ")) { cmdWeather(line.substring(4)); return; }
  if (line.startsWith("DISP ")) { cmdDisp(line.substring(5)); return; }
  if (line == "ANIMSTREAM") { cmdAnimStream(); return; }
  if (line == "ANIMCLEAR") { cmdAnimClear(); return; }

  txErr("unknown command");
}

// 逐行读取 USB 串口命令，不阻塞主循环
void handleSerialInput() {
  static char rbuf[512];
  static uint16_t rlen = 0;

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      rbuf[rlen] = '\0';
      rlen = 0;
      if (rbuf[0] != '\0') {
        handleCommand(String(rbuf));
        // ANIMSTREAM 之后串口进入二进制推帧模式，缓冲里剩下的字节不能再当文本行解析
        if (animStreamActive) break;
      }
      continue;
    }
    if (rlen < sizeof(rbuf) - 1) {
      rbuf[rlen++] = c;
    } else {
      rlen = 0;
      txErr("line too long");
    }
  }
}

// ================= 输入扫描 =================
// 高级触发（双击 / 长按）只在“宏”和“键盘映射”两种模式生效。
bool advancedSupportedMode() {
  return currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL;
}

// 当前模式下按一下键的“主要动作”：
// 宏模式 -> btnAction；键盘映射模式 -> neutralAction（无则回落到组合键）。
void triggerPrimary(int idx) {
  if (idx < 0 || idx >= 10) return;
  if (currentMode == MODE_NEUTRAL) executeNeutral(idx);
  else executeAction(btnAction[idx]);
}

void handleAdvancedButtonPress(int idx, uint32_t now) {
  AdvancedButtonState& s = advBtnStates[idx];
  s.pressed = true;
  s.pressTime = now;
  s.longTriggered = false;

  // 未启用双击/长按时，完全保持原始即时响应（按下立即执行）。
  if (!advancedDoubleEnabled(idx) && !advancedLongEnabled(idx)) {
    triggerPrimary(idx);
    return;
  }
}

void handleAdvancedButtonRelease(int idx, uint32_t now) {
  AdvancedButtonState& s = advBtnStates[idx];
  if (!s.pressed) return;
  s.pressed = false;

  if (!advancedDoubleEnabled(idx) && !advancedLongEnabled(idx)) {
    return;
  }

  if (s.longTriggered) {
    s.clickCount = 0;
    s.waitingDouble = false;
    return;
  }

  if (advancedDoubleEnabled(idx)) {
    if (s.clickCount == 1 && (uint32_t)(now - s.lastReleaseTime) <= DOUBLE_CLICK_WINDOW_MS) {
      executeAction(btnDoubleAction[idx]);
      s.clickCount = 0;
      s.waitingDouble = false;
    } else {
      s.clickCount = 1;
      s.lastReleaseTime = now;
      s.waitingDouble = true;
    }
  } else if (advancedLongEnabled(idx)) {
    triggerPrimary(idx);
  }
}

void processAdvancedButtonTimers(uint32_t now) {
  // 不在支持的模式时，必须把状态清干净。
  // 否则“宏模式按住 -> 切到别的档 -> 松开”会让长按动作在错误的模式里补发一次。
  if (!advancedSupportedMode()) {
    for (int i = 0; i < 10; i++) {
      advBtnStates[i].pressed = false;
      advBtnStates[i].waitingDouble = false;
      advBtnStates[i].clickCount = 0;
      advBtnStates[i].longTriggered = false;
    }
    return;
  }

  for (int i = 0; i < 10; i++) {
    AdvancedButtonState& s = advBtnStates[i];

    if (s.pressed && advancedLongEnabled(i) && !s.longTriggered &&
        (uint32_t)(now - s.pressTime) >= LONG_PRESS_MS) {
      executeAction(btnLongAction[i]);
      s.longTriggered = true;
      s.clickCount = 0;
      s.waitingDouble = false;
      // 长按不再额外蜂鸣：按下时已经响过一次，连响两声会让人以为触发了两次。
    }

    if (!s.pressed && s.waitingDouble &&
        (uint32_t)(now - s.lastReleaseTime) > DOUBLE_CLICK_WINDOW_MS) {
      triggerPrimary(i);
      s.clickCount = 0;
      s.waitingDouble = false;
    }
  }
}

void dispatchButtonActionOnce(int idx, uint32_t now) {
  if (idx < 0 || idx >= 10) return;

  ButtonState& state = btnStates[idx];

  // 一次“按下”只派发一次。之前还有一条 90ms 的时间守卫，
  // 但它比 70ms 的重武装窗口更长，快速连点时会白白吞掉一次按键，已移除。
  if (state.dispatchedGeneration == state.pressGeneration) return;

  state.dispatchedGeneration = state.pressGeneration;
  state.lastEventTime = now;
  btnClickCounts[idx]++;
  beepKey();
  if (disp.page == DPAGE_STATUS) disp.dirty = true;   // 立即高亮刚按下的键

  if (currentMode == MODE_GAMEPAD) return;

  // 两种模式统一走高级触发引擎，键盘映射模式也支持双击 / 长按。
  if (currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL) {
    handleAdvancedButtonPress(idx, now);
  }

  txEventf("BTN_ACTION K%d GEN=%lu MODE=%d%s",
           idx + 1,
           (unsigned long)state.pressGeneration,
           (int)currentMode,
           hidLocked ? " LOCK=1" : "");
}

void scanButton(int idx, uint32_t now) {
  if (idx < 0 || idx >= 10) return;

  ButtonState& state = btnStates[idx];
  const bool raw = (digitalRead(BTN_PINS[idx]) == LOW);

  if (raw != state.candidateState) {
    state.candidateState = raw;
    state.candidateSince = now;
    state.stableSamples = 1;
    return;
  }

  if (state.stableSamples < STABLE_SAMPLE_COUNT) {
    state.stableSamples++;
  }

  if (state.candidateState == state.debouncedState) {
    if (!raw && !state.armedForPress &&
        (uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    return;
  }

  if ((uint32_t)(now - state.candidateSince) < DEBOUNCE_DELAY) return;
  if (state.stableSamples < STABLE_SAMPLE_COUNT) return;

  state.debouncedState = state.candidateState;

  if (!state.debouncedState) {
    if ((uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }

    if (currentMode == MODE_MACRO || currentMode == MODE_NEUTRAL) {
      handleAdvancedButtonRelease(idx, now);
    }
    if (disp.page == DPAGE_STATUS) disp.dirty = true;   // 松开后取消高亮
    return;
  }

  if (!state.armedForPress) return;

  state.armedForPress = false;
  state.pressGeneration++;

  dispatchButtonActionOnce(idx, now);
}

void scanEncoderSwitch(int mIdx, uint32_t now) {
  if (mIdx < 0 || mIdx >= 3) return;

  ButtonState& state = encSwState;
  const bool raw = (digitalRead(ENC_SW_PIN) == LOW);

  if (raw != state.candidateState) {
    state.candidateState = raw;
    state.candidateSince = now;
    state.stableSamples = 1;
    return;
  }

  if (state.stableSamples < STABLE_SAMPLE_COUNT) {
    state.stableSamples++;
  }

  if (state.candidateState == state.debouncedState) {
    if (!raw && !state.armedForPress &&
        (uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    return;
  }

  if ((uint32_t)(now - state.candidateSince) < DEBOUNCE_DELAY) return;
  if (state.stableSamples < STABLE_SAMPLE_COUNT) return;

  state.debouncedState = state.candidateState;

  if (!state.debouncedState) {
    if ((uint32_t)(now - state.candidateSince) >= RELEASE_REARM_MS) {
      state.armedForPress = true;
    }
    // 松开：短按执行配置的动作；长按（已切过页面）不再执行动作
    if (encSwHeld) {
      const bool shortPress = !encSwLongFired;
      encSwHeld = false;
      encSwLongFired = false;
      if (shortPress) executeAction(encSwActionMode[mIdx]);
    }
    return;
  }

  if (!state.armedForPress) return;
  state.armedForPress = false;
  state.lastEventTime = now;

  beepKey();
  encSwHeld = true;
  encSwLongFired = false;
  encSwPressAt = now;
}

// 长按编码器中间按键：不松手超过 650ms 切到下一页。
// 必须在物理按键仍为按下时才算长按，避免“640ms 松手但因为消抖延迟到 660ms 才处理”被误判。
void processEncoderSwitchLong(uint32_t now) {
  if (!encSwHeld || encSwLongFired) return;
  if ((uint32_t)(now - encSwPressAt) < ENC_SW_LONG_PRESS_MS) return;
  if (digitalRead(ENC_SW_PIN) != LOW) return;

  encSwLongFired = true;
  cycleDisplayPage(1, true, true);
  if (keySoundEnabled) tone(BUZZER_PIN, 1500, 40);   // 与短按提示音区分
}

// ================= v4.0 屏幕显示实现 =================
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (uint16_t)(b >> 3));
}

static const uint16_t C_BG      = rgb565(8, 10, 22);
static const uint16_t C_PANEL2  = rgb565(32, 40, 62);
static const uint16_t C_LINE    = rgb565(52, 64, 92);
static const uint16_t C_TEXT    = rgb565(232, 238, 250);
static const uint16_t C_DIM     = rgb565(130, 142, 168);
static const uint16_t C_HINT    = rgb565(92, 104, 132);
static const uint16_t C_GREEN   = rgb565(64, 220, 130);
static const uint16_t C_YELLOW  = rgb565(255, 204, 64);
static const uint16_t C_ORANGE  = rgb565(255, 140, 50);
static const uint16_t C_RED     = rgb565(255, 84, 84);
static const uint16_t C_CYAN    = rgb565(64, 210, 255);
static const uint16_t C_PURPLE  = rgb565(180, 92, 255);
static const uint16_t C_SKY     = rgb565(18, 92, 150);
static const uint16_t C_NAVY    = rgb565(20, 60, 120);
static const uint16_t C_SUN     = rgb565(255, 200, 60);
static const uint16_t C_CLOUD   = rgb565(210, 222, 240);
static const uint16_t C_CLOUD_D = rgb565(140, 158, 188);
static const uint16_t C_RAIN    = rgb565(90, 170, 255);

// 只保留可打印 ASCII（LovyanGFX 内置字体没有中文，非 ASCII 字节会显示成乱码方块）
static void copyAscii(const char* src, char* dst, size_t dstSize) {
  if (!dstSize) return;
  size_t j = 0;
  for (size_t i = 0; src && src[i] && j + 1 < dstSize; i++) {
    unsigned char c = (unsigned char)src[i];
    dst[j++] = (c >= 0x20 && c <= 0x7E) ? (char)c : '?';
  }
  dst[j] = '\0';
}

// 截断到 maxChars 个字符以内，超出时末尾显示 ".."
static void fitText(char* dst, size_t dstSize, const char* src, size_t maxChars) {
  if (!dstSize) return;
  size_t len = src ? strlen(src) : 0;
  if (len <= maxChars) {
    strlcpy(dst, src ? src : "", dstSize);
    return;
  }
  size_t keep = maxChars > 2 ? maxChars - 2 : 0;
  if (keep > dstSize - 1) keep = dstSize - 1;
  if (maxChars >= 2 && keep + 2 < dstSize) {
    memcpy(dst, src, keep);
    dst[keep] = '\0';
    strlcat(dst, "..", dstSize);
  } else {
    memcpy(dst, src, keep);
    dst[keep] = '\0';
  }
}

static void uiPush() {
  if (disp.canvasReady) canvas.pushSprite(0, 0);
}

static void drawHeader(const char* title, uint16_t barColor) {
  ui->fillRect(0, 0, TFT_WIDTH, 16, barColor);
  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextDatum(lgfx::textdatum_t::middle_left);
  ui->setTextColor(C_TEXT, barColor);
  ui->drawString(title, 5, 8);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::middle_right);
  ui->setTextColor(rgb565(214, 224, 244), barColor);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d/%d", (int)disp.page + 1, (int)DPAGE_COUNT);
  ui->drawString(buf, TFT_WIDTH - 4, 8);
}

static uint16_t levelColor(int pct) {
  if (pct < 0) return C_LINE;
  if (pct < 50) return C_GREEN;
  if (pct < 80) return C_YELLOW;
  return C_RED;
}

static void formatRate(uint32_t kb, char* out, size_t n) {
  if (kb < 1000UL) {
    snprintf(out, n, "%luK", (unsigned long)kb);
  } else if (kb < 102400UL) {
    snprintf(out, n, "%lu.%luM", (unsigned long)(kb / 1024UL), (unsigned long)(((kb % 1024UL) * 10UL) / 1024UL));
  } else {
    snprintf(out, n, "%luM", (unsigned long)(kb / 1024UL));
  }
}

static void formatAge(uint32_t ageMs, char* out, size_t n) {
  uint32_t s = ageMs / 1000UL;
  if (s < 60UL) snprintf(out, n, "%lus", (unsigned long)s);
  else if (s < 3600UL) snprintf(out, n, "%lum", (unsigned long)(s / 60UL));
  else if (s < 86400UL) snprintf(out, n, "%luh", (unsigned long)(s / 3600UL));
  else snprintf(out, n, "%lud", (unsigned long)(s / 86400UL));
}

static const char* encActionShortName(int action) {
  switch (action) {
    case 0: return "VOLUME";
    case 1: return "BRIGHT";
    case 2: return "WHEEL";
    case 3: return "ZOOM";
    case 4: return "TAB";
    case 5: return "WIN";
    case 7: return "HSCROLL";
    case 8: return "LSTICK";
    case 9: return "HAT";
    default: return "OFF";
  }
}

static const char* actionShortName(int action) {
  if (action >= CUSTOM_ACTION_BASE) return "CUSTOM";
  if (action < 0 || action >= BUILTIN_ACTION_COUNT) return "OFF";
  static const char* names[18] = {
    "COPY", "PASTE", "CUT", "SELALL", "VOL+", "VOL-", "MUTE", "PLAY",
    "NEXT", "PREV", "DESKTOP", "ALT+TAB", "CTRL+TAB", "ALT+L", "ALT+R", "UNDO", "SAVE", "OFF"
  };
  return names[action];
}

// ---------- 第 1 页：设备状态 ----------
void drawStatusPage(uint32_t now) {
  uint16_t modeCol = rgb565(70, 78, 96);
  const char* title = "NONE";
  switch (currentMode) {
    case MODE_MACRO:   modeCol = rgb565(30, 110, 220); title = "MACRO"; break;
    case MODE_GAMEPAD: modeCol = rgb565(125, 60, 210); title = "GAMEPAD"; break;
    case MODE_NEUTRAL: modeCol = rgb565(0, 140, 115);  title = "NEUTRAL"; break;
    case MODE_ERROR:   modeCol = rgb565(200, 50, 50);  title = "MODE ERROR"; break;
    default: break;
  }

  ui->fillScreen(C_BG);
  drawHeader(title, modeCol);

  // 5×2 按键指示，按下高亮
  const int gridX = 4, gridY = 18, cellW = 29, cellH = 20, gap = 2;
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  for (int i = 0; i < 10; i++) {
    const int col = i % 5;
    const int row = i / 5;
    const int x = gridX + col * (cellW + gap);
    const int y = gridY + row * (cellH + gap);
    const bool pressed = btnStates[i].debouncedState;
    if (pressed) {
      ui->fillRoundRect(x, y, cellW, cellH, 4, C_YELLOW);
      ui->drawRoundRect(x, y, cellW, cellH, 4, hidLocked ? C_ORANGE : C_TEXT);
      ui->setTextColor(rgb565(20, 20, 20), C_YELLOW);
    } else {
      ui->fillRoundRect(x, y, cellW, cellH, 4, C_PANEL2);
      ui->drawRoundRect(x, y, cellW, cellH, 4, C_LINE);
      ui->setTextColor(C_TEXT, C_PANEL2);
    }
    char kb[4];
    snprintf(kb, sizeof(kb), "K%d", i + 1);
    ui->drawString(kb, x + cellW / 2, y + cellH / 2);
  }

  const int mIdx = modeIndex(currentMode);
  char line[44];
  char sw[16];

  // 编码器旋转 / 按下动作
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString("ENC", 5, 66);
  ui->setTextColor(C_TEXT, C_BG);
  ui->drawString(mIdx >= 0 ? encActionShortName(encActionMode[mIdx]) : "OFF", 28, 66);
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString("SW", 90, 66);
  fitText(sw, sizeof(sw), mIdx >= 0 ? actionShortName(encSwActionMode[mIdx]) : "OFF", 8);
  ui->setTextColor(C_TEXT, C_BG);
  ui->drawString(sw, 106, 66);

  // 运行时间
  const uint32_t up = now / 1000UL;
  snprintf(line, sizeof(line), "UPTIME %02lu:%02lu:%02lu",
           (unsigned long)(up / 3600UL),
           (unsigned long)((up % 3600UL) / 60UL),
           (unsigned long)(up % 60UL));
  ui->setTextColor(C_TEXT, C_BG);
  ui->drawString(line, 5, 78);

  snprintf(line, sizeof(line), "HEAP %luK  MIN %luK",
           (unsigned long)(ESP.getFreeHeap() / 1024UL),
           (unsigned long)(ESP.getMinFreeHeap() / 1024UL));
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString(line, 5, 89);

  snprintf(line, sizeof(line), "LOCK %s   LINK USB", hidLocked ? "ON" : "OFF");
  ui->setTextColor(hidLocked ? C_ORANGE : C_DIM, C_BG);
  ui->drawString(line, 5, 100);

  // 底部操作提示
  ui->setTextColor(C_HINT, C_BG);
  ui->setTextDatum(lgfx::textdatum_t::bottom_left);
  ui->drawString("HOLD KNOB: NEXT PAGE", 5, 125);
}

// ---------- 第 2 页：电脑状态 ----------
void drawPcPage(uint32_t now) {
  ui->fillScreen(C_BG);
  drawHeader("PC STATUS", C_NAVY);

  if (!pcStats.valid) {
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextDatum(lgfx::textdatum_t::middle_center);
    ui->setTextColor(C_TEXT, C_BG);
    ui->drawString("WAITING FOR PC", TFT_WIDTH / 2, 46);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextColor(C_DIM, C_BG);
    ui->drawString("Run pc-agent.py on your PC", TFT_WIDTH / 2, 68);
    ui->drawString("and keep the USB cable connected.", TFT_WIDTH / 2, 82);
    ui->setTextColor(C_HINT, C_BG);
    ui->drawString("HOLD KNOB: NEXT PAGE", TFT_WIDTH / 2, 118);
    return;
  }

  const int barX = 6, barW = 148, barH = 5;
  const int rowY[3] = {18, 43, 68};
  const char* labels[3] = {"CPU", "RAM", "GPU"};
  const int vals[3] = {(int)pcStats.cpu, (int)pcStats.mem, (int)pcStats.gpu};

  for (int i = 0; i < 3; i++) {
    const int y = rowY[i];
    const int v = vals[i];
    char pct[8];
    if (v < 0) strlcpy(pct, "N/A", sizeof(pct));
    else snprintf(pct, sizeof(pct), "%d%%", v);
    const uint16_t col = levelColor(v);

    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(C_DIM, C_BG);
    ui->drawString(labels[i], barX, y + 5);

    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextDatum(lgfx::textdatum_t::top_right);
    ui->setTextColor(col, C_BG);
    ui->drawString(pct, barX + barW, y - 1);

    const int by = y + 17;
    ui->fillRoundRect(barX, by, barW, barH, 2, C_PANEL2);
    if (v > 0) {
      int fw = (int)((int32_t)barW * (v > 100 ? 100 : v) / 100);
      if (fw < 3) fw = 3;
      ui->fillRoundRect(barX, by, fw, barH, 2, col);
    }
  }

  char t1[10], t2[10], line[52];
  if (pcStats.cpuTemp > -100) snprintf(t1, sizeof(t1), "%dC", (int)pcStats.cpuTemp);
  else strlcpy(t1, "--", sizeof(t1));
  if (pcStats.gpuTemp > -100) snprintf(t2, sizeof(t2), "%dC", (int)pcStats.gpuTemp);
  else strlcpy(t2, "--", sizeof(t2));

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_TEXT, C_BG);
  snprintf(line, sizeof(line), "TEMP  CPU %s  GPU %s", t1, t2);
  ui->drawString(line, 6, 93);

  char up[10], dn[10];
  formatRate(pcStats.netUp, up, sizeof(up));
  formatRate(pcStats.netDown, dn, sizeof(dn));
  snprintf(line, sizeof(line), "NET  U:%s/s  D:%s/s", up, dn);
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString(line, 6, 104);

  char freq[16];
  if (pcStats.cpuClock > 0) {
    snprintf(freq, sizeof(freq), "%lu.%02luG",
             (unsigned long)(pcStats.cpuClock / 1000U),
             (unsigned long)((pcStats.cpuClock % 1000U) / 10U));
  } else {
    strlcpy(freq, "--", sizeof(freq));
  }
  const uint32_t ageMs = (uint32_t)(now - pcStats.lastUpdate);
  char age[10];
  formatAge(ageMs, age, sizeof(age));
  snprintf(line, sizeof(line), "CLK %s  UPD %s", freq, age);
  uint16_t ageCol = C_DIM;
  if (ageMs > 60000UL) ageCol = C_RED;
  else if (ageMs > 10000UL) ageCol = C_ORANGE;
  ui->setTextColor(ageCol, C_BG);
  ui->drawString(line, 6, 115);
}

// ---------- 第 3 页：天气 ----------
static void drawSunIcon(int cx, int cy) {
  ui->fillCircle(cx, cy, 11, C_SUN);
  for (int i = 0; i < 8; i++) {
    const float a = (float)i * 0.785398f;
    const int x1 = cx + (int)(15.0f * cosf(a));
    const int y1 = cy + (int)(15.0f * sinf(a));
    const int x2 = cx + (int)(20.0f * cosf(a));
    const int y2 = cy + (int)(20.0f * sinf(a));
    ui->drawLine(x1, y1, x2, y2, C_SUN);
  }
}

static void drawCloudShape(int cx, int cy, uint16_t col) {
  ui->fillCircle(cx - 10, cy + 2, 8, col);
  ui->fillCircle(cx + 8, cy + 2, 9, col);
  ui->fillCircle(cx, cy - 5, 10, col);
  ui->fillRoundRect(cx - 18, cy + 2, 38, 12, 6, col);
}

void drawWeatherIcon(int cx, int cy, int code) {
  if (code == 0 || code == 1) {
    drawSunIcon(cx, cy);
  } else if (code == 2) {
    drawSunIcon(cx + 10, cy - 8);
    drawCloudShape(cx - 4, cy + 6, C_CLOUD);
  } else if (code == 45 || code == 48) {
    drawCloudShape(cx, cy - 10, C_CLOUD_D);
    ui->drawLine(cx - 20, cy + 12, cx + 20, cy + 12, C_CLOUD);
    ui->drawLine(cx - 14, cy + 18, cx + 14, cy + 18, C_CLOUD);
    ui->drawLine(cx - 20, cy + 24, cx + 20, cy + 24, C_CLOUD);
  } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    drawCloudShape(cx, cy - 6, C_CLOUD);
    for (int i = 0; i < 3; i++) {
      const int rx = cx - 12 + i * 12;
      ui->drawLine(rx, cy + 11, rx - 3, cy + 21, C_RAIN);
      ui->drawLine(rx + 1, cy + 11, rx - 2, cy + 21, C_RAIN);
    }
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    drawCloudShape(cx, cy - 6, C_CLOUD);
    for (int i = 0; i < 3; i++) {
      const int sx = cx - 12 + i * 12;
      ui->fillCircle(sx, cy + 15, 2, C_TEXT);
      ui->fillCircle(sx + 6, cy + 22, 2, C_TEXT);
    }
  } else if (code >= 95) {
    drawCloudShape(cx, cy - 8, C_CLOUD);
    ui->fillTriangle(cx + 4, cy + 4, cx - 6, cy + 18, cx + 3, cy + 18, C_SUN);
    ui->fillTriangle(cx + 1, cy + 13, cx + 9, cy + 13, cx - 3, cy + 26, C_SUN);
  } else {
    drawCloudShape(cx, cy, C_CLOUD);
  }
}

void drawWeatherPage(uint32_t now) {
  ui->fillScreen(C_BG);

  // 顶栏用城市名当标题（全大写，缺省 WEATHER）
  char cityUp[24];
  copyAscii(weatherInfo.city[0] ? weatherInfo.city : "Weather", cityUp, sizeof(cityUp));
  for (char* p = cityUp; *p; ++p) {
    if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 'a' + 'A');
  }
  char title[16];
  fitText(title, sizeof(title), cityUp, 12);
  drawHeader(title, C_SKY);

  if (!weatherInfo.valid) {
    ui->setFont(&lgfx::fonts::Font2);
    ui->setTextDatum(lgfx::textdatum_t::middle_center);
    ui->setTextColor(C_TEXT, C_BG);
    ui->drawString("NO WEATHER DATA", TFT_WIDTH / 2, 46);
    ui->setFont(&lgfx::fonts::Font0);
    ui->setTextColor(C_DIM, C_BG);
    ui->drawString("Start pc-agent.py with --city <name>", TFT_WIDTH / 2, 68);
    ui->drawString("or --lat <lat> --lon <lon>.", TFT_WIDTH / 2, 82);
    ui->setTextColor(C_HINT, C_BG);
    ui->drawString("HOLD KNOB: NEXT PAGE", TFT_WIDTH / 2, 118);
    return;
  }

  // 左侧大号温度
  char big[8];
  snprintf(big, sizeof(big), "%d", (int)weatherInfo.temp);
  const int tlen = (int)strlen(big);
  if (tlen >= 3) {
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(C_TEXT, C_BG);
    ui->drawString(big, 5, 30);
    const int tw = ui->textWidth(big);
    ui->setTextColor(C_CYAN, C_BG);
    ui->drawString("C", 5 + tw + 2, 30);
  } else {
    ui->setFont(&lgfx::fonts::Font6);
    ui->setTextDatum(lgfx::textdatum_t::top_left);
    ui->setTextColor(C_TEXT, C_BG);
    ui->drawString(big, 5, 20);
    const int tw = ui->textWidth(big);
    ui->setFont(&lgfx::fonts::Font4);
    ui->setTextColor(C_CYAN, C_BG);
    ui->drawString("C", 5 + tw + 2, 40);
  }

  // 右侧天气图标
  drawWeatherIcon(118, 46, (int)weatherInfo.code);

  // 分隔线 + 描述 + 湿度 / 最低最高
  ui->drawFastHLine(5, 86, 150, C_LINE);

  char desc[24];
  fitText(desc, sizeof(desc), weatherInfo.desc[0] ? weatherInfo.desc : "--", 24);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_left);
  ui->setTextColor(C_TEXT, C_BG);
  ui->drawString(desc, 5, 92);

  char hum[8];
  if (weatherInfo.humidity >= 0) snprintf(hum, sizeof(hum), "%d%%", (int)weatherInfo.humidity);
  else strlcpy(hum, "--", sizeof(hum));
  char line[48];
  snprintf(line, sizeof(line), "HUM %s   L:%dC  H:%dC", hum, (int)weatherInfo.tmin, (int)weatherInfo.tmax);
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString(line, 5, 108);
}

// ---------- 第 4 页：动画（自定义推帧 / 内置动画） ----------
void drawBuiltinAnim(uint32_t now) {
  const float t = (float)now * 0.001f;
  ui->fillScreen(rgb565(4, 6, 18));

  // 闪烁星点
  for (int i = 0; i < 26; i++) {
    const int sx = (i * 37 + 11) % TFT_WIDTH;
    const int sy = (i * 53 + 7) % 92 + 4;
    const float tw = 0.5f + 0.5f * sinf(t * (1.2f + (float)(i % 5) * 0.35f) + (float)i * 1.7f);
    const uint8_t b = (uint8_t)(40.0f + tw * 170.0f);
    ui->drawPixel(sx, sy, rgb565((uint8_t)(b / 2), (uint8_t)((b * 3) / 4), b));
  }

  // 标题与页码
  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextDatum(lgfx::textdatum_t::top_center);
  ui->setTextColor(C_CYAN, rgb565(4, 6, 18));
  ui->drawString("MACROPAD", TFT_WIDTH / 2, 8);
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::top_right);
  ui->setTextColor(C_HINT, rgb565(4, 6, 18));
  ui->drawString("4/4", TFT_WIDTH - 4, 3);

  // 两条霓虹正弦波
  int prevY1 = 0, prevY2 = 0;
  for (int x = 0; x < TFT_WIDTH; x++) {
    const float fx = (float)x;
    const int y1 = 80 + (int)(20.0f * sinf(fx * 0.065f + t * 2.1f));
    const int y2 = 88 + (int)(14.0f * sinf(fx * 0.090f - t * 1.6f + 1.7f));
    if (x > 0) {
      ui->drawLine(x - 1, prevY1, x, y1, rgb565(40, 200, 255));
      ui->drawLine(x - 1, prevY2, x, y2, rgb565(200, 80, 255));
    }
    prevY1 = y1;
    prevY2 = y2;
  }

  // 沿波移动的亮点 + 三个环绕光点
  const int hx = 80 + (int)(70.0f * sinf(t * 0.9f));
  const int hy1 = 80 + (int)(20.0f * sinf((float)hx * 0.065f + t * 2.1f));
  ui->fillCircle(hx, hy1, 3, C_TEXT);
  static const uint16_t dotCols[3] = {rgb565(64, 210, 255), rgb565(180, 92, 255), rgb565(64, 220, 130)};
  for (int i = 0; i < 3; i++) {
    const float a = t * (1.3f + (float)i * 0.35f) + (float)i * 2.094f;
    const int ox = 80 + (int)(46.0f * cosf(a));
    const int oy = 84 + (int)(24.0f * sinf(a * 1.3f));
    ui->fillCircle(ox, oy, (i % 2) ? 2 : 3, dotCols[i]);
  }

  // 底部提示
  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextDatum(lgfx::textdatum_t::bottom_center);
  ui->setTextColor(rgb565(110, 124, 154), rgb565(4, 6, 18));
  ui->drawString("pc-agent.py --gif <file>", TFT_WIDTH / 2, 126);
}

void displayPushAnimFrame() {
  if (!animFrameBuf) return;
  tft.setSwapBytes(true);   // 电脑发来的是大端 RGB565 字节流
  tft.pushImage(0, 0, TFT_WIDTH, TFT_HEIGHT, reinterpret_cast<const uint16_t*>(animFrameBuf));
  tft.setSwapBytes(false);
}

void drawAnimPage(uint32_t now) {
  if (animHasFrame && animFrameBuf) {
    displayPushAnimFrame();
    return;
  }
  drawBuiltinAnim(now);
  uiPush();
}

void drawCurrentPage(uint32_t now) {
  switch (disp.page) {
    case DPAGE_PC:      drawPcPage(now); break;
    case DPAGE_WEATHER: drawWeatherPage(now); break;
    case DPAGE_ANIM:    drawAnimPage(now); return;
    case DPAGE_STATUS:
    default:            drawStatusPage(now); break;
  }
  uiPush();
}

void displayApplyBrightness() {
  if (TFT_BL_PIN < 0) return;
  int b = disp.brightness;
  if (b < 0) b = 0;
  if (b > 100) b = 100;
  tft.setBrightness((uint8_t)((b * 255 + 50) / 100));
}

void cycleDisplayPage(int delta, bool persist, bool announce) {
  int p = ((int)disp.page + delta) % (int)DPAGE_COUNT;
  if (p < 0) p += (int)DPAGE_COUNT;
  disp.page = (DisplayPage)p;
  disp.lastSwitch = millis();
  disp.dirty = true;
  if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  if (persist) displaySaveSettings();
  if (announce) txEventf("DISP:PAGE=%d", p);
}

void displaySaveSettings() {
  prefs.putInt("dispPage", (int)disp.page);
  prefs.putBool("dispAuto", disp.autoRotate);
  prefs.putInt("dispBright", (int)disp.brightness);
}

void displayLoadSettings() {
  int page = prefs.getInt("dispPage", 0);
  if (page < 0 || page >= (int)DPAGE_COUNT) page = 0;
  disp.page = (DisplayPage)page;
  disp.autoRotate = prefs.getBool("dispAuto", false);
  int bright = prefs.getInt("dispBright", 80);
  if (bright < 0 || bright > 100) bright = 80;
  disp.brightness = (uint8_t)bright;
  displayApplyBrightness();
  disp.lastSwitch = millis();
  disp.lastDraw = 0;
  disp.dirty = true;
}

void displayInit() {
  disp.present = false;
  disp.canvasReady = false;
  ui = reinterpret_cast<lgfx::LovyanGFX*>(&tft);

  tft.init();
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(rgb565(0, 0, 0));

  // 离屏画布：优先 PSRAM，失败则用内部 RAM，再失败就直接画 tft
  canvas.setColorDepth(16);
  bool ok = false;
  if (psramFound()) {
    canvas.setPsram(true);
    ok = (canvas.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
  }
  if (!ok) {
    canvas.setPsram(false);
    ok = (canvas.createSprite(TFT_WIDTH, TFT_HEIGHT) != nullptr);
  }
  disp.canvasReady = ok;
  if (ok) ui = reinterpret_cast<lgfx::LovyanGFX*>(&canvas);

  // 动画帧缓冲：优先 PSRAM，失败退回内部 RAM；都失败则只有内置动画，ANIMSTREAM 报错
  animFrameBuf = nullptr;
  if (psramFound()) {
    animFrameBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!animFrameBuf) {
    animFrameBuf = reinterpret_cast<uint8_t*>(heap_caps_malloc(ANIM_FRAME_BYTES, MALLOC_CAP_8BIT));
  }
  if (!animFrameBuf) {
    animFrameBuf = reinterpret_cast<uint8_t*>(malloc(ANIM_FRAME_BYTES));
  }

  animHasFrame = false;
  animFrameDirty = false;
  animStreamActive = false;
  animParseState = ANIM_WAIT_SYNC0;
  animPayloadRead = 0;
  animFramesReceived = 0;
  animFramesDropped = 0;

  disp.brightness = 80;
  disp.dirty = true;
  disp.lastDraw = 0;
  disp.lastSwitch = millis();
  disp.present = true;   // 写屏 SPI 无法回读探测，初始化流程完成即视为可用
}

void displaySplash() {
  ui->fillScreen(C_BG);
  ui->fillRect(0, 0, TFT_WIDTH, 3, C_CYAN);
  ui->fillRect(0, TFT_HEIGHT - 3, TFT_WIDTH, 3, C_PURPLE);

  ui->setFont(&lgfx::fonts::Font4);
  ui->setTextDatum(lgfx::textdatum_t::middle_center);
  ui->setTextColor(C_TEXT, C_BG);
  ui->drawString("MACROPAD", TFT_WIDTH / 2, 38);

  ui->setFont(&lgfx::fonts::Font2);
  ui->setTextColor(C_CYAN, C_BG);
  ui->drawString("V" FW_VERSION, TFT_WIDTH / 2, 66);

  ui->setFont(&lgfx::fonts::Font0);
  ui->setTextColor(C_DIM, C_BG);
  ui->drawString("ESP32-S3  ST7735S 160X128", TFT_WIDTH / 2, 88);

  ui->fillRoundRect(22, 104, 116, 6, 3, C_PANEL2);
  ui->fillRoundRect(22, 104, 78, 6, 3, C_CYAN);
  uiPush();
}

// 屏幕主循环：切页、按需重绘当前页、推送动画帧
void displayTick(uint32_t now) {
  if (!disp.present) return;

  // 自动轮播：推流期间暂停；不写 NVS，避免频繁磨 Flash
  if (disp.autoRotate && !animStreamActive &&
      (uint32_t)(now - disp.lastSwitch) >= DISPLAY_AUTO_ROTATE_MS) {
    cycleDisplayPage(1, false, false);
  }

  if (disp.page == DPAGE_ANIM) {
    if (animFrameDirty && animHasFrame && animFrameBuf) {
      animFrameDirty = false;
      disp.dirty = false;
      disp.lastDraw = now;
      displayPushAnimFrame();
      return;
    }
    if (animHasFrame) return;           // 保持最后一帧自定义画面
    if (animStreamActive) return;       // 正在收流：先不抢 SPI，等第一帧
    if ((uint32_t)(now - disp.lastDraw) >= (1000UL / DISPLAY_ANIM_FPS)) {
      disp.lastDraw = now;
      disp.dirty = false;
      drawAnimPage(now);
    }
    return;
  }

  uint32_t interval = 100;                         // 状态页实时刷新
  if (disp.page == DPAGE_PC) interval = 500;       // 电脑页：数据更新时由 dirty 立即重绘
  else if (disp.page == DPAGE_WEATHER) interval = 1000;

  const bool due = (uint32_t)(now - disp.lastDraw) >= interval;
  const bool urgent = disp.dirty && (uint32_t)(now - disp.lastDraw) >= 35;
  if (!due && !urgent) return;

  disp.lastDraw = now;
  disp.dirty = false;
  drawCurrentPage(now);
}

// ---------- 屏幕相关串口命令实现 ----------
void cmdPcQuery() {
  String j;
  j.reserve(220);
  j = "{\"valid\":";
  j += pcStats.valid ? "true" : "false";
  j += ",\"cpu\":";     j += String((int)pcStats.cpu);
  j += ",\"mem\":";     j += String((int)pcStats.mem);
  j += ",\"gpu\":";     j += String((int)pcStats.gpu);
  j += ",\"cpuTemp\":"; j += String((int)pcStats.cpuTemp);
  j += ",\"gpuTemp\":"; j += String((int)pcStats.gpuTemp);
  j += ",\"up\":";      j += String((unsigned long)pcStats.netUp);
  j += ",\"down\":";    j += String((unsigned long)pcStats.netDown);
  j += ",\"clock\":";   j += String((int)pcStats.cpuClock);
  j += ",\"age\":";
  j += pcStats.valid ? String((unsigned long)((millis() - pcStats.lastUpdate) / 1000UL)) : String(0);
  j += "}";
  txJson(j);
}

void cmdWeatherQuery() {
  String j;
  j.reserve(260);
  j = "{\"valid\":";
  j += weatherInfo.valid ? "true" : "false";
  j += ",\"city\":\""; j += jsonEscape(weatherInfo.city);
  j += "\",\"desc\":\""; j += jsonEscape(weatherInfo.desc);
  j += "\",\"temp\":"; j += String((int)weatherInfo.temp);
  j += ",\"tmin\":";   j += String((int)weatherInfo.tmin);
  j += ",\"tmax\":";   j += String((int)weatherInfo.tmax);
  j += ",\"hum\":";    j += String((int)weatherInfo.humidity);
  j += ",\"code\":";   j += String((int)weatherInfo.code);
  j += ",\"age\":";
  j += weatherInfo.valid ? String((unsigned long)((millis() - weatherInfo.lastUpdate) / 1000UL)) : String(0);
  j += "}";
  txJson(j);
}

void cmdDispQuery() {
  const char* pn = "status";
  switch (disp.page) {
    case DPAGE_PC:      pn = "pc"; break;
    case DPAGE_WEATHER: pn = "weather"; break;
    case DPAGE_ANIM:    pn = "anim"; break;
    default: break;
  }
  String j;
  j.reserve(300);
  j = "{\"present\":"; j += disp.present ? "true" : "false";
  j += ",\"page\":";   j += String((int)disp.page);
  j += ",\"pageName\":\""; j += pn;
  j += "\",\"auto\":"; j += disp.autoRotate ? "true" : "false";
  j += ",\"bright\":"; j += String((int)disp.brightness);
  j += ",\"width\":160,\"height\":128,\"pages\":4";
  j += ",\"sprite\":"; j += disp.canvasReady ? "true" : "false";
  j += ",\"psram\":";  j += psramFound() ? "true" : "false";
  j += ",\"pc\":";     j += pcStats.valid ? "true" : "false";
  j += ",\"weather\":"; j += weatherInfo.valid ? "true" : "false";
  j += ",\"anim\":";   j += animHasFrame ? "true" : "false";
  j += ",\"stream\":"; j += animStreamActive ? "true" : "false";
  j += ",\"frames\":"; j += String((unsigned long)animFramesReceived);
  j += ",\"dropped\":"; j += String((unsigned long)animFramesDropped);
  j += "}";
  txJson(j);
}

// PC cpu=<0-100>;mem=<0-100>;gpu=<0-100|-1>;cputemp=<C|-999>;gputemp=<C|-999>;up=<KB/s>;down=<KB/s>;clock=<MHz>
void cmdPcStats(const String& args) {
  KvPair kv[12];
  const int n = parsePairs(args, kv, 12);
  if (!n) { txErr("empty"); return; }

  int cpu = -2, mem = -2;
  int gpu = (int)pcStats.gpu;
  int cpuTemp = (int)pcStats.cpuTemp;
  int gpuTemp = (int)pcStats.gpuTemp;
  uint32_t up = pcStats.netUp, down = pcStats.netDown;
  int clock = (int)pcStats.cpuClock;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    int v = 0;
    if (!parseIntStrict(kv[i].value, v)) { txErr("bad value"); return; }
    if (k == "cpu") {
      if (v < 0 || v > 100) { txErr("bad cpu"); return; }
      cpu = v;
    } else if (k == "mem") {
      if (v < 0 || v > 100) { txErr("bad mem"); return; }
      mem = v;
    } else if (k == "gpu") {
      if (v < -1 || v > 100) { txErr("bad gpu"); return; }
      gpu = v;
    } else if (k == "cputemp") {
      if (v != -999 && (v < -100 || v > 200)) { txErr("bad cputemp"); return; }
      cpuTemp = v;
    } else if (k == "gputemp") {
      if (v != -999 && (v < -100 || v > 200)) { txErr("bad gputemp"); return; }
      gpuTemp = v;
    } else if (k == "up") {
      if (v < 0 || v > 1000000) { txErr("bad up"); return; }
      up = (uint32_t)v;
    } else if (k == "down") {
      if (v < 0 || v > 1000000) { txErr("bad down"); return; }
      down = (uint32_t)v;
    } else if (k == "clock") {
      if (v < 0 || v > 10000) { txErr("bad clock"); return; }
      clock = v;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (cpu == -2 || mem == -2) { txErr("missing cpu/mem"); return; }

  pcStats.cpu = (int8_t)cpu;
  pcStats.mem = (int8_t)mem;
  pcStats.gpu = (int8_t)gpu;
  pcStats.cpuTemp = (int16_t)cpuTemp;
  pcStats.gpuTemp = (int16_t)gpuTemp;
  pcStats.netUp = up;
  pcStats.netDown = down;
  pcStats.cpuClock = (uint16_t)clock;
  pcStats.valid = true;
  pcStats.lastUpdate = millis();
  if (disp.page == DPAGE_PC) disp.dirty = true;
  txOk();
}

// WEA city=..;temp=<C>;desc=..;hum=<0-100>;tmin=<C>;tmax=<C>;code=<WMO>
void cmdWeather(const String& args) {
  KvPair kv[10];
  const int n = parsePairs(args, kv, 10);
  if (!n) { txErr("empty"); return; }

  char city[24], desc[24];
  city[0] = '\0';
  desc[0] = '\0';
  bool hasTemp = false, hasTmin = false, hasTmax = false, hasHum = false, hasCode = false;
  int temp = 0, tmin = 0, tmax = 0, hum = -1, code = 0;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    const String& val = kv[i].value;
    if (k == "city") {
      copyAscii(val.c_str(), city, sizeof(city));
    } else if (k == "desc") {
      copyAscii(val.c_str(), desc, sizeof(desc));
    } else if (k == "temp" || k == "tmin" || k == "tmax") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -90 || v > 70) { txErr("bad temp"); return; }
      if (k == "temp") { temp = v; hasTemp = true; }
      else if (k == "tmin") { tmin = v; hasTmin = true; }
      else { tmax = v; hasTmax = true; }
    } else if (k == "hum") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < -1 || v > 100) { txErr("bad hum"); return; }
      hum = v;
      hasHum = true;
    } else if (k == "code") {
      int v = 0;
      if (!parseIntStrict(val, v) || v < 0 || v > 99) { txErr("bad code"); return; }
      code = v;
      hasCode = true;
    } else {
      txErr("unknown field");
      return;
    }
  }
  if (!hasTemp) { txErr("missing temp"); return; }
  if (!hasTmin) tmin = temp;
  if (!hasTmax) tmax = temp;

  strlcpy(weatherInfo.city, city, sizeof(weatherInfo.city));
  strlcpy(weatherInfo.desc, desc, sizeof(weatherInfo.desc));
  weatherInfo.temp = (int16_t)temp;
  weatherInfo.tmin = (int16_t)tmin;
  weatherInfo.tmax = (int16_t)tmax;
  weatherInfo.humidity = hasHum ? (int8_t)hum : -1;
  weatherInfo.code = hasCode ? (uint16_t)code : 0;
  weatherInfo.valid = true;
  weatherInfo.lastUpdate = millis();
  if (disp.page == DPAGE_WEATHER) disp.dirty = true;
  txOk();
}

// DISP page=<0-3|status|pc|weather|anim|next|prev>;auto=<0|1>;bright=<0-100>
void cmdDisp(const String& args) {
  KvPair kv[8];
  const int n = parsePairs(args, kv, 8);
  if (!n) { txErr("empty"); return; }

  int newPage = (int)disp.page;
  bool newAuto = disp.autoRotate;
  int newBright = (int)disp.brightness;
  bool pageChanged = false;

  for (int i = 0; i < n; i++) {
    const String& k = kv[i].key;
    String v = kv[i].value;
    v.trim();
    if (k == "page") {
      String lv = v;
      lv.toLowerCase();
      if (lv == "next") newPage = (newPage + 1) % (int)DPAGE_COUNT;
      else if (lv == "prev") newPage = (newPage + (int)DPAGE_COUNT - 1) % (int)DPAGE_COUNT;
      else if (lv == "status") newPage = (int)DPAGE_STATUS;
      else if (lv == "pc") newPage = (int)DPAGE_PC;
      else if (lv == "weather") newPage = (int)DPAGE_WEATHER;
      else if (lv == "anim") newPage = (int)DPAGE_ANIM;
      else {
        int pv = 0;
        if (!parseIntStrict(v, pv) || pv < 0 || pv >= (int)DPAGE_COUNT) { txErr("bad page"); return; }
        newPage = pv;
      }
      pageChanged = true;
    } else if (k == "auto") {
      if (v == "1" || v == "true" || v == "on") newAuto = true;
      else if (v == "0" || v == "false" || v == "off") newAuto = false;
      else { txErr("bad auto"); return; }
    } else if (k == "bright" || k == "brightness") {
      int bv = 0;
      if (!parseIntStrict(v, bv) || bv < 0 || bv > 100) { txErr("bad bright"); return; }
      newBright = bv;
    } else {
      txErr("unknown field");
      return;
    }
  }

  disp.page = (DisplayPage)newPage;
  disp.autoRotate = newAuto;
  disp.brightness = (uint8_t)newBright;
  displayApplyBrightness();
  if (pageChanged) {
    disp.lastSwitch = millis();
    if (disp.page == DPAGE_ANIM && animHasFrame) animFrameDirty = true;
  }
  disp.dirty = true;
  displaySaveSettings();
  txOk();
}

void cmdAnimStream() {
  if (!disp.present) { txErr("no display"); return; }
  if (!animFrameBuf) { txErr("no anim buffer"); return; }

  // 自动切到动画页并记住，电脑推流时用户直接看到动图
  disp.page = DPAGE_ANIM;
  disp.lastSwitch = millis();
  disp.dirty = true;
  displaySaveSettings();

  animStreamActive = true;
  animParseState = ANIM_WAIT_SYNC0;
  animPayloadRead = 0;
  animLastByteAt = millis();
  animFramesReceived = 0;
  animFramesDropped = 0;
  txOk();
}

void cmdAnimClear() {
  animHasFrame = false;
  animFrameDirty = false;
  disp.dirty = true;
  txOk();
}

// 二进制推帧解析：不阻塞主循环，每次最多消化约 4KB
void handleAnimStream(uint32_t now) {
  if (!animStreamActive) return;

  if ((uint32_t)(now - animLastByteAt) > ANIM_STREAM_TIMEOUT_MS) {
    animStreamActive = false;
    animParseState = ANIM_WAIT_SYNC0;
    animPayloadRead = 0;
    txErr("anim timeout");
    return;
  }

  uint8_t chunk[256];
  int budget = 4096;
  while (budget > 0) {
    // 像素负载：按串口当前可用字节批量搬运
    if (animParseState == ANIM_PAYLOAD) {
      int avail = Serial.available();
      if (avail <= 0) break;
      int want = (int)(ANIM_FRAME_BYTES - animPayloadRead);
      if (want > avail) want = avail;
      if (want > (int)sizeof(chunk)) want = (int)sizeof(chunk);
      if (want > budget) want = budget;
      int got = 0;
      while (got < want) {
        int c = Serial.read();
        if (c < 0) break;
        chunk[got++] = (uint8_t)c;
      }
      if (got <= 0) break;
      memcpy(animFrameBuf + animPayloadRead, chunk, (size_t)got);
      animPayloadRead += (uint32_t)got;
      budget -= got;
      animLastByteAt = now;
      if (animPayloadRead >= ANIM_FRAME_BYTES) {
        animParseState = ANIM_WAIT_SYNC0;
        if (animFrameDirty) animFramesDropped++;
        animHasFrame = true;
        animFrameDirty = true;
        animFramesReceived++;
      }
      continue;
    }

    // 包头 / 操作码
    if (Serial.available() <= 0) break;
    int c = Serial.read();
    if (c < 0) break;
    budget--;
    animLastByteAt = now;
    const uint8_t b = (uint8_t)c;

    if (animParseState == ANIM_WAIT_SYNC0) {
      if (b == ANIM_SYNC0) animParseState = ANIM_WAIT_SYNC1;
    } else if (animParseState == ANIM_WAIT_SYNC1) {
      if (b == ANIM_SYNC1) animParseState = ANIM_WAIT_OP;
      else if (b != ANIM_SYNC0) animParseState = ANIM_WAIT_SYNC0;
    } else {  // ANIM_WAIT_OP
      if (b == ANIM_OP_FRAME) {
        animPayloadRead = 0;
        animParseState = ANIM_PAYLOAD;
      } else if (b == ANIM_OP_END) {
        animStreamActive = false;
        animParseState = ANIM_WAIT_SYNC0;
        animPayloadRead = 0;
        txOk();
        return;   // 结束包之后的字节留给文本协议
      } else {
        animParseState = ANIM_WAIT_SYNC0;   // 未知操作码：重新找同步头
      }
    }
  }
}

// ================= 开机效果 =================
// 上电自检动画：两颗 LED 交替闪烁，随后蜂鸣器规律响几声。
// 时长可通过下面的常量调整；不依赖按键声音开关，开机时始终执行。
const uint16_t BOOT_LED_STEP_MS = 150;   // LED 每步持续时间
const uint8_t  BOOT_LED_ROUNDS  = 3;     // LED 交替轮数（每轮亮两颗各一次）
const uint16_t BOOT_BEEP_FREQ   = 2000;  // 蜂鸣器频率
const uint16_t BOOT_BEEP_MS     = 70;    // 每声持续时间
const uint16_t BOOT_BEEP_GAP_MS = 140;   // 每声之间的间隔
const uint8_t  BOOT_BEEP_COUNT  = 3;     // 蜂鸣器响声次数

void bootAnimation() {
  // 1. 两颗 LED 交替闪烁
  for (uint8_t i = 0; i < BOOT_LED_ROUNDS; i++) {
    digitalWrite(LED_MACRO, HIGH);
    digitalWrite(LED_GAMEPAD, LOW);
    delay(BOOT_LED_STEP_MS);
    digitalWrite(LED_MACRO, LOW);
    digitalWrite(LED_GAMEPAD, HIGH);
    delay(BOOT_LED_STEP_MS);
  }
  digitalWrite(LED_MACRO, LOW);
  digitalWrite(LED_GAMEPAD, LOW);
  delay(80);

  // 2. 蜂鸣器规律响几声
  for (uint8_t i = 0; i < BOOT_BEEP_COUNT; i++) {
    tone(BUZZER_PIN, BOOT_BEEP_FREQ, BOOT_BEEP_MS);
    delay(BOOT_BEEP_GAP_MS);
  }
  noTone(BUZZER_PIN);

  // 3. 两颗同时亮一下表示自检完成，随后熄灭交给模式指示
  digitalWrite(LED_MACRO, HIGH);
  digitalWrite(LED_GAMEPAD, HIGH);
  delay(120);
  digitalWrite(LED_MACRO, LOW);
  digitalWrite(LED_GAMEPAD, LOW);
}

// ================= Setup =================
void setup() {
  Serial.begin(115200);
  bootTime = millis();
  delayMicroseconds(500);

  pinMode(MODE_MACRO_PIN, INPUT_PULLUP);
  pinMode(MODE_GAMEPAD_PIN, INPUT_PULLUP);
  pinMode(LED_MACRO, OUTPUT);
  pinMode(LED_GAMEPAD, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  digitalWrite(LED_MACRO, LOW);
  digitalWrite(LED_GAMEPAD, LOW);

  for (int i = 0; i < 10; i++) {
    pinMode(BTN_PINS[i], INPUT_PULLUP);
    bool initial = (digitalRead(BTN_PINS[i]) == LOW);
    btnStates[i] = {initial, initial, initial, !initial, 0, millis(), 0, 0, 0};
  }

  pinMode(ENC_CLK_PIN, INPUT_PULLUP);
  pinMode(ENC_DT_PIN, INPUT_PULLUP);
  pinMode(ENC_SW_PIN, INPUT_PULLUP);
  {
    bool initial = (digitalRead(ENC_SW_PIN) == LOW);
    encSwState = {initial, initial, initial, !initial, 0, millis(), 0, 0, 0};
  }
  setupEncoderInterrupts();

  prefs.begin("macropad", false);
  loadConfig();

  // 屏幕：先初始化并显示启动画面，再执行 LED/蜂鸣器开机动画
  displayInit();
  displayLoadSettings();
  displaySplash();
  bootAnimation();

  Keyboard.begin();
  Consumer.begin();
  Gamepad.begin();
  Mouse.begin();
  USB.begin();

  hidLocked = false;   // 上电默认解锁；网页连接后会自动 LOCK 1

  updateMode(true);

  Serial.println();
  Serial.println("====================================");
  Serial.println("ESP32-S3 MacroPad ready (USB HID)");
  Serial.printf("Firmware: %s (%s)\n", FW_VERSION, FW_BUILD);
  Serial.println("WiFi: disabled");
  Serial.printf("Display: ST7735S 160x128, pages=4, hold knob to switch\n");
  Serial.println("Config: USB serial, type HELP? for commands");
  Serial.println("====================================");
}

// ================= Loop 主循环 =================
void loop() {
  const uint32_t now = millis();

  serialPump();
  if (animStreamActive) {
    handleAnimStream(now);   // 二进制推帧模式：不按文本行解析
  } else {
    handleSerialInput();
  }

  processAdvancedButtonTimers(now);

  if ((uint32_t)(now - lastModePoll) >= MODE_POLL_INTERVAL) {
    lastModePoll = now;
    updateMode();
  }

  for (int i = 0; i < 10; i++) {
    scanButton(i, now);
  }

  processAxisPulse(now);

  if (currentMode == MODE_GAMEPAD) {
    for (int i = 0; i < 10; i++) {
      // 锁定时按“全部松开”处理：既不会把手柄按键发给电脑，
      // 解锁时也能立刻恢复真实状态。
      const int16_t target = gamepadBtnMap[i];
      bool pressed = hidLocked ? false : (target >= 0 && btnStates[i].debouncedState);

      if (pressed) {
        // 按钮号可能刚被改掉：先松开旧按钮，再按新按钮。
        if (!lastGamepadState[i] || lastGamepadButton[i] != target) {
          if (lastGamepadState[i] && lastGamepadButton[i] >= 0)
            Gamepad.releaseButton((uint8_t)lastGamepadButton[i]);
          Gamepad.pressButton((uint8_t)target);
          lastGamepadButton[i] = target;
        }
      } else if (lastGamepadState[i]) {
        if (lastGamepadButton[i] >= 0)
          Gamepad.releaseButton((uint8_t)lastGamepadButton[i]);
        lastGamepadButton[i] = -1;
      }
      lastGamepadState[i] = pressed;
    }
  } else {
    bool anyPressed = false;
    for (int i = 0; i < 10; i++) {
      if (lastGamepadState[i]) {
        anyPressed = true;
        break;
      }
    }
    if (anyPressed) resetHIDStates();
  }

  int mIdx = modeIndex(currentMode);
  if (mIdx >= 0) {
    processEncoderRotation(now);
    scanEncoderSwitch(mIdx, now);
  }
  processEncoderSwitchLong(now);

  displayTick(now);

  serialPump();
}


