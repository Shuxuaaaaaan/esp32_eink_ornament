#pragma once

#include <Arduino.h>
#include <vector>

constexpr uint16_t SCREEN_W = 296;
constexpr uint16_t SCREEN_H = 128;
constexpr size_t SCREEN_BYTES = (SCREEN_W / 8) * SCREEN_H; // 4736 bytes

constexpr size_t MAX_TODOS = 8;
constexpr size_t MAX_ALARMS = 3;
constexpr size_t MAX_SAVED_WIFI = 8;

enum class PageId : uint8_t {
  DASHBOARD = 0, // 天气时钟 + 室内外温湿度仪表盘
  MINIMAL   = 1, // 极简大时钟 + 自定义桌面状态牌
  POMODORO  = 2, // 番茄专注计时器
  TODOS     = 3, // 桌面待办清单
  FRAME     = 4, // 像素画/图片相框 (LittleFS /custom.bin 或 TF卡 BMP)
  WOODFISH  = 5, // 解压电子木鱼 & 闹钟
  DIAG      = 6, // 硬件状态 & 诊断页
  COUNT     = 7
};

enum class WeatherKind : uint8_t {
  SUNNY = 0,
  PARTLY_CLOUDY,
  CLOUDY,
  RAIN,
  STORM,
  SNOW,
  FOG
};

struct WeatherInfo {
  bool valid = false;
  float tempC = 0.0f;
  float tempMinC = 0.0f;
  float tempMaxC = 0.0f;
  float humidity = 0.0f;
  int wmoCode = -1;
  WeatherKind kind = WeatherKind::CLOUDY;
  String label = "未知";
  String source = "";
  uint32_t updatedMs = 0;
};

struct TodoItem {
  String text;
  bool done = false;
};

struct AlarmItem {
  bool enabled = false;
  uint8_t hour = 8;
  uint8_t minute = 0;
  String label = "闹钟";
};

enum class PomoPhase : uint8_t {
  IDLE = 0,
  FOCUS,
  BREAK,
  PAUSED
};

struct PomodoroState {
  PomoPhase phase = PomoPhase::IDLE;
  PomoPhase resumePhase = PomoPhase::FOCUS;
  uint16_t focusMinutes = 25;
  uint16_t breakMinutes = 5;
  uint32_t remainSec = 25 * 60;
  uint32_t totalSec = 25 * 60;
  uint32_t lastTickMs = 0;
  uint16_t completedToday = 0;
};

struct AppConfig {
  PageId page = PageId::DASHBOARD;
  bool rotate180 = false;
  bool invertTheme = false;     // false=白底黑字, true=黑底白字
  bool use24h = true;
  bool buzzerEnabled = false;
  bool hourlyChime = false;
  bool quietNight = true;       // 夜间免打扰 (静音+降低刷新频率)
  uint8_t quietStartHour = 23;
  uint8_t quietEndHour = 7;
  uint8_t fullRefreshEvery = 12;

  String cityName = "西安";
  String cityLat = "34.3416";
  String cityLon = "108.9398";
  String cnCityCode = "101110101";

  String deskBadge = "DESK STUDIO";
  String deskMotto = "保持专注 · 稳步向前";

  uint32_t meritCount = 0;
  uint16_t pomoFocusMin = 25;
  uint16_t pomoBreakMin = 5;
};

struct HardwareState {
  bool ahtReady = false;
  float indoorTempC = NAN;
  float indoorHum = NAN;

  uint16_t batRaw = 0;
  uint16_t batMv = 0;
  uint8_t batPct = 0;
  bool usbPlugged = false;
  bool charging = false;

  bool keysActiveLow = true;
  bool key1Raw = false;
  bool key2Raw = false;
  bool key3Raw = false;

  bool sdMounted = false;
  uint64_t sdSizeMb = 0;
  std::vector<String> sdImages;
  int sdImageIndex = 0;
  bool hasCustomImage = false;
};

struct WifiCred {
  String ssid;
  String pass;
};
