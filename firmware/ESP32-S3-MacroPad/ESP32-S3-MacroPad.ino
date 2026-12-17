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
 */

#include <Preferences.h>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "USBHIDGamepad.h"
#include "USBHIDMouse.h"
#include <driver/gpio.h>
#include <stdarg.h>

#define FW_VERSION "3.0.0"
#define FW_BUILD   "2026-12-17"
#define FW_PROTOCOL 2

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

// ================= 全局对象 =================
USBHIDKeyboard Keyboard;
USBHIDConsumerControl Consumer;
USBHIDGamepad Gamepad;
USBHIDMouse Mouse;
Preferences prefs;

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
  j.reserve(320);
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
  // 能力位：网页据此隐藏固件不支持的功能，避免新旧搭配时刷 ERR。
  j += ",\"caps\":[\"lock\",\"mouse\",\"action-map\",\"neutral-advanced\",\"gamepad-map\",\"enc-extra\"]";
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
  if (line == "HELP?") {
    txLine("CMD: MODE? STATUS? BTN? MACRO?<macro|gamepad|neutral> ADV? MAPS? GMAPS? CUSTOMS? SOUND? LOCK? INFO? | LOCK 1|0 | SAVE ... | SETMAP idx=..;action=.. | SETMAP idx=..;mods=..;key=.. | CLEARMAP idx=.. | RESETMAPS | SETGMAP idx=..;btn=.. | RESETGMAP | RESETCOUNTS | ADVSAVE ... | CUSTOMSAVE ... | CUSTOMDEL ... | SOUND 1|0 | SOUNDTEST | FACTORY");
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
      if (rlen > 0) handleCommand(String(rbuf));
      rlen = 0;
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
    return;
  }

  if (!state.armedForPress) return;
  state.armedForPress = false;
  state.lastEventTime = now;

  beepKey();
  executeAction(encSwActionMode[mIdx]);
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

  bootAnimation();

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
  Serial.println("Config: USB serial, type HELP? for commands");
  Serial.println("====================================");
}

// ================= Loop 主循环 =================
void loop() {
  const uint32_t now = millis();

  serialPump();
  handleSerialInput();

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

  serialPump();
}


