#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <time.h>

#include "app_types.h"
#include "board_pins.h"
#include "hal_board.h"
#include "ui_renderer.h"
#include "weather_net.h"
#include "web_console.h"

namespace {
HalBoard gHal;
NetWeatherService gNet;
WebConsole gWeb;

AppConfig gCfg;
PomodoroState gPomo;
std::vector<TodoItem> gTodos;
std::vector<AlarmItem> gAlarms;

int gTodoCursor = 0;
int gMenuCursor = 0;
bool gMenuOpen = false;
bool gWoodfishRipple = false;
uint32_t gWoodfishRippleUntilMs = 0;

String gToastMsg;
uint32_t gToastUntilMs = 0;

bool gNeedRender = true;
bool gNeedFullRefresh = false;
bool gConfigDirty = false;
uint32_t gConfigDirtyAtMs = 0;
bool gOtaStarted = false;
bool gOtaUiShown = false;

int gLastClockMinute = -1;
int gLastAlarmTriggerKey = -1;
int gLastChimeHour = -1;
uint32_t gLastSensorReadMs = 0;
uint32_t gLastPowerReadMs = 0;
uint32_t gLastDiagRenderMs = 0;
bool gLastNetState = false;
bool gLastApState = false;
uint32_t gLastWeatherTimestamp = 0;

void showToast(const String& msg, uint32_t durationMs = 2600) {
  gToastMsg = msg;
  gToastUntilMs = millis() + durationMs;
  gNeedRender = true;
}

bool isQuietNow() {
  if (!gCfg.quietNight) return false;
  time_t now = time(nullptr);
  if (now < 1700000000L) return false;
  struct tm tinfo;
  localtime_r(&now, &tinfo);
  uint8_t h = static_cast<uint8_t>(tinfo.tm_hour);
  uint8_t s = gCfg.quietStartHour % 24;
  uint8_t e = gCfg.quietEndHour % 24;
  if (s > e) return (h >= s || h < e);
  if (s < e) return (h >= s && h < e);
  return false;
}

bool allowSoundNow() {
  return gCfg.buzzerEnabled && !isQuietNow();
}

void syncPomoFromConfig() {
  gPomo.focusMinutes = gCfg.pomoFocusMin;
  gPomo.breakMinutes = gCfg.pomoBreakMin;
  if (gPomo.phase == PomoPhase::IDLE) {
    gPomo.totalSec = static_cast<uint32_t>(gPomo.focusMinutes) * 60UL;
    gPomo.remainSec = gPomo.totalSec;
  }
}

void loadConfig() {
  Preferences p;
  p.begin("eink_cfg", true);
  uint8_t pg = p.getUChar("page", 0);
  if (pg >= static_cast<uint8_t>(PageId::COUNT)) pg = 0;
  gCfg.page = static_cast<PageId>(pg);
  gCfg.rotate180 = p.getBool("rot180", false);
  gCfg.invertTheme = p.getBool("inv", false);
  gCfg.use24h = p.getBool("h24", true);
  gCfg.buzzerEnabled = p.getBool("buz2", false);
  gCfg.hourlyChime = p.getBool("chime", false);
  gCfg.quietNight = p.getBool("qnight", true);
  gCfg.quietStartHour = p.getUChar("qs", 23) % 24;
  gCfg.quietEndHour = p.getUChar("qe", 7) % 24;
  gCfg.fullRefreshEvery = constrain(p.getUChar("fullN", 12), 5, 60);

  gCfg.cityName = p.getString("city", "西安");
  gCfg.cityLat = p.getString("lat", "34.3416");
  gCfg.cityLon = p.getString("lon", "108.9398");
  gCfg.cnCityCode = p.getString("cncode", "101110101");

  gCfg.deskBadge = p.getString("badge", "DESK STUDIO");
  gCfg.deskMotto = p.getString("motto", "保持专注 · 稳步向前");
  gCfg.meritCount = p.getULong("merit", 0);
  gCfg.pomoFocusMin = constrain(p.getUShort("pFocus", 25), 5, 90);
  gCfg.pomoBreakMin = constrain(p.getUShort("pBreak", 5), 1, 30);
  p.end();
  syncPomoFromConfig();
}

void saveConfigNow() {
  Preferences p;
  p.begin("eink_cfg", false);
  p.putUChar("page", static_cast<uint8_t>(gCfg.page));
  p.putBool("rot180", gCfg.rotate180);
  p.putBool("inv", gCfg.invertTheme);
  p.putBool("h24", gCfg.use24h);
  p.putBool("buz2", gCfg.buzzerEnabled);
  p.putBool("chime", gCfg.hourlyChime);
  p.putBool("qnight", gCfg.quietNight);
  p.putUChar("qs", gCfg.quietStartHour);
  p.putUChar("qe", gCfg.quietEndHour);
  p.putUChar("fullN", gCfg.fullRefreshEvery);
  p.putString("city", gCfg.cityName);
  p.putString("lat", gCfg.cityLat);
  p.putString("lon", gCfg.cityLon);
  p.putString("cncode", gCfg.cnCityCode);
  p.putString("badge", gCfg.deskBadge);
  p.putString("motto", gCfg.deskMotto);
  p.putULong("merit", gCfg.meritCount);
  p.putUShort("pFocus", gCfg.pomoFocusMin);
  p.putUShort("pBreak", gCfg.pomoBreakMin);
  p.end();
  gConfigDirty = false;
  syncPomoFromConfig();
}

void markConfigDirty() {
  gConfigDirty = true;
  gConfigDirtyAtMs = millis();
}

void saveTodos() {
  JsonDocument doc;
  JsonArray arr = doc["todos"].to<JsonArray>();
  for (const auto& t : gTodos) {
    JsonObject o = arr.add<JsonObject>();
    o["text"] = t.text;
    o["done"] = t.done;
  }
  File f = LittleFS.open("/todos.json", FILE_WRITE);
  if (f) {
    serializeJson(doc, f);
    f.close();
  }
}

void loadTodos() {
  gTodos.clear();
  if (!LittleFS.exists("/todos.json")) {
    gTodos.push_back({"连接 Wi-Fi 查看网页控制台", false});
    gTodos.push_back({"长按中键打开快捷菜单", false});
    saveTodos();
    return;
  }
  File f = LittleFS.open("/todos.json", FILE_READ);
  if (!f) return;
  JsonDocument doc;
  if (!deserializeJson(doc, f) && doc["todos"].is<JsonArray>()) {
    for (JsonObject o : doc["todos"].as<JsonArray>()) {
      if (gTodos.size() >= MAX_TODOS) break;
      String txt = o["text"] | "";
      if (!txt.isEmpty()) gTodos.push_back({txt, o["done"] | false});
    }
  }
  f.close();
}

void saveAlarms() {
  JsonDocument doc;
  JsonArray arr = doc["alarms"].to<JsonArray>();
  for (const auto& a : gAlarms) {
    JsonObject o = arr.add<JsonObject>();
    o["enabled"] = a.enabled;
    o["hour"] = a.hour;
    o["minute"] = a.minute;
    o["label"] = a.label;
  }
  File f = LittleFS.open("/alarms.json", FILE_WRITE);
  if (f) {
    serializeJson(doc, f);
    f.close();
  }
}

void loadAlarms() {
  gAlarms.clear();
  if (LittleFS.exists("/alarms.json")) {
    File f = LittleFS.open("/alarms.json", FILE_READ);
    if (f) {
      JsonDocument doc;
      if (!deserializeJson(doc, f) && doc["alarms"].is<JsonArray>()) {
        for (JsonObject o : doc["alarms"].as<JsonArray>()) {
          if (gAlarms.size() >= MAX_ALARMS) break;
          AlarmItem item;
          item.enabled = o["enabled"] | false;
          item.hour = constrain(o["hour"] | 8, 0, 23);
          item.minute = constrain(o["minute"] | 0, 0, 59);
          item.label = o["label"] | "闹钟";
          gAlarms.push_back(item);
        }
      }
      f.close();
    }
  }
  static const uint8_t kDefH[MAX_ALARMS] = {8, 14, 18};
  static const uint8_t kDefM[MAX_ALARMS] = {30, 0, 30};
  static const char* kDefL[MAX_ALARMS] = {"晨间起床", "午后专注", "下班提醒"};
  while (gAlarms.size() < MAX_ALARMS) {
    size_t i = gAlarms.size();
    gAlarms.push_back({false, kDefH[i], kDefM[i], kDefL[i]});
  }
}

void switchPage(PageId nextPage) {
  if (gCfg.page == nextPage) return;
  gCfg.page = nextPage;
  markConfigDirty();
  if (nextPage == PageId::FRAME || nextPage == PageId::DIAG) {
    gHal.mountSdAndScan();
  }
  // Full refresh on page flip for crisp high-contrast text and zero ghosting
  gNeedFullRefresh = true;
  gNeedRender = true;
}

void stepPage(int delta) {
  int total = static_cast<int>(PageId::COUNT);
  int cur = static_cast<int>(gCfg.page);
  int next = (cur + delta + total) % total;
  switchPage(static_cast<PageId>(next));
}

void executeMenuSelection() {
  gHal.playSound(SoundPreset::CONFIRM, allowSoundNow());
  switch (gMenuCursor) {
    case 0: // 屏幕旋转 180 度
      gCfg.rotate180 = !gCfg.rotate180;
      gHal.setRotation180(gCfg.rotate180);
      saveConfigNow();
      gMenuOpen = false;
      gNeedFullRefresh = true;
      gNeedRender = true;
      break;
    case 1: // 切换黑白主题
      gCfg.invertTheme = !gCfg.invertTheme;
      saveConfigNow();
      gNeedFullRefresh = true;
      gNeedRender = true;
      break;
    case 2: // 蜂鸣器开关
      gCfg.buzzerEnabled = !gCfg.buzzerEnabled;
      saveConfigNow();
      gNeedRender = true;
      break;
    case 3: // 立即全刷去残影
      gMenuOpen = false;
      gNeedFullRefresh = true;
      gNeedRender = true;
      break;
    case 4: // 同步时间与天气
      gMenuOpen = false;
      gNet.triggerWeatherRefresh();
      gNeedFullRefresh = true;
      showToast("正在同步时间与天气...");
      break;
    case 5: // 开启配网 AP 热点
      gMenuOpen = false;
      gNet.startFallbackAp();
      gNeedFullRefresh = true;
      showToast("AP热点: EinkOrnament-Setup");
      break;
    default: // 退出快捷菜单
      gMenuOpen = false;
      gNeedFullRefresh = true;
      gNeedRender = true;
      break;
  }
}

void togglePomodoroByKey() {
  if (gPomo.phase == PomoPhase::IDLE) {
    gPomo.phase = PomoPhase::FOCUS;
    gPomo.resumePhase = PomoPhase::FOCUS;
    gPomo.totalSec = static_cast<uint32_t>(gPomo.focusMinutes) * 60UL;
    gPomo.remainSec = gPomo.totalSec;
    gPomo.lastTickMs = millis();
  } else if (gPomo.phase == PomoPhase::PAUSED) {
    gPomo.phase = gPomo.resumePhase;
    gPomo.lastTickMs = millis();
  } else {
    gPomo.resumePhase = gPomo.phase;
    gPomo.phase = PomoPhase::PAUSED;
  }
  gHal.playSound(SoundPreset::CONFIRM, allowSoundNow());
  gNeedRender = true;
}

void handleDialEvent(DialEvent ev) {
  if (ev == DialEvent::NONE) return;
  if (gCfg.rotate180) {
    if (ev == DialEvent::UP_SHORT) ev = DialEvent::DOWN_SHORT;
    else if (ev == DialEvent::DOWN_SHORT) ev = DialEvent::UP_SHORT;
  }

  if (gMenuOpen) {
    if (ev == DialEvent::UP_SHORT) {
      gHal.playSound(SoundPreset::CLICK, allowSoundNow());
      gMenuCursor = (gMenuCursor + QUICK_MENU_ITEMS - 1) % QUICK_MENU_ITEMS;
      gNeedRender = true;
    } else if (ev == DialEvent::DOWN_SHORT) {
      gHal.playSound(SoundPreset::CLICK, allowSoundNow());
      gMenuCursor = (gMenuCursor + 1) % QUICK_MENU_ITEMS;
      gNeedRender = true;
    } else if (ev == DialEvent::OK_SHORT) {
      executeMenuSelection();
    } else if (ev == DialEvent::OK_LONG) {
      gHal.playSound(SoundPreset::CLICK, allowSoundNow());
      gMenuOpen = false;
      gNeedFullRefresh = true;
      gNeedRender = true;
    }
    return;
  }

  if (ev == DialEvent::OK_LONG) {
    gHal.playSound(SoundPreset::CONFIRM, allowSoundNow());
    gMenuOpen = true;
    gMenuCursor = 0;
    gNeedRender = true;
    return;
  }

  if (ev == DialEvent::UP_SHORT || ev == DialEvent::DOWN_SHORT) {
    gHal.playSound(SoundPreset::CLICK, allowSoundNow());
    int dir = (ev == DialEvent::UP_SHORT) ? -1 : 1;

    if (gCfg.page == PageId::TODOS && !gTodos.empty()) {
      int nextCur = gTodoCursor + dir;
      if (nextCur >= 0 && nextCur < static_cast<int>(gTodos.size())) {
        gTodoCursor = nextCur;
        gNeedRender = true;
        return;
      }
      gTodoCursor = (dir > 0) ? static_cast<int>(gTodos.size()) - 1 : 0;
    } else if (gCfg.page == PageId::FRAME && gHal.state().sdMounted &&
               gHal.state().sdImages.size() > 1) {
      auto& hw = gHal.mutableState();
      int nextImg = hw.sdImageIndex + dir;
      if (nextImg >= 0 && nextImg < static_cast<int>(hw.sdImages.size())) {
        hw.sdImageIndex = nextImg;
        gNeedRender = true;
        return;
      }
      hw.sdImageIndex = 0;
    }

    stepPage(dir);
    return;
  }

  // ev == DialEvent::OK_SHORT
  switch (gCfg.page) {
    case PageId::DASHBOARD:
      gHal.playSound(SoundPreset::CONFIRM, allowSoundNow());
      gHal.readSensorsNow();
      gNet.triggerWeatherRefresh();
      showToast("正在刷新气象与室内传感器...");
      break;
    case PageId::MINIMAL:
      gHal.playSound(SoundPreset::CLICK, allowSoundNow());
      gCfg.use24h = !gCfg.use24h;
      markConfigDirty();
      gNeedRender = true;
      break;
    case PageId::POMODORO:
      togglePomodoroByKey();
      break;
    case PageId::TODOS:
      if (!gTodos.empty()) {
        int idx = constrain(gTodoCursor, 0, static_cast<int>(gTodos.size()) - 1);
        gTodos[idx].done = !gTodos[idx].done;
        saveTodos();
        gHal.playSound(SoundPreset::CONFIRM, allowSoundNow());
        gNeedRender = true;
      } else {
        gHal.playSound(SoundPreset::CLICK, allowSoundNow());
        showToast("可在网页控制台添加待办");
      }
      break;
    case PageId::FRAME:
      gHal.playSound(SoundPreset::CLICK, allowSoundNow());
      if (gHal.state().sdMounted && !gHal.state().sdImages.empty()) {
        auto& hw = gHal.mutableState();
        hw.sdImageIndex = (hw.sdImageIndex + 1) % static_cast<int>(hw.sdImages.size());
        gNeedRender = true;
      } else if (gHal.mountSdAndScan() && !gHal.state().sdImages.empty()) {
        gNeedRender = true;
      } else {
        gNeedFullRefresh = true;
        showToast("已刷新当前相框");
      }
      break;
    case PageId::WOODFISH:
      gCfg.meritCount++;
      markConfigDirty();
      gWoodfishRipple = true;
      gWoodfishRippleUntilMs = millis() + 900;
      gHal.playSound(SoundPreset::WOODFISH, allowSoundNow());
      gNeedRender = true;
      break;
    case PageId::DIAG:
      gHal.mountSdAndScan();
      gHal.readSensorsNow();
      gHal.readPowerNow();
      gHal.playSound(SoundPreset::CHIME, allowSoundNow());
      gNeedFullRefresh = true;
      gNeedRender = true;
      break;
    default:
      break;
  }
}

void tickPomodoro() {
  if (gPomo.phase != PomoPhase::FOCUS && gPomo.phase != PomoPhase::BREAK) return;
  uint32_t now = millis();
  if (now - gPomo.lastTickMs < 1000) return;

  uint32_t elapsed = (now - gPomo.lastTickMs) / 1000;
  gPomo.lastTickMs += elapsed * 1000;

  if (gPomo.remainSec > elapsed) {
    gPomo.remainSec -= elapsed;
    if (gCfg.page == PageId::POMODORO) gNeedRender = true;
    return;
  }

  // Phase completed
  if (gPomo.phase == PomoPhase::FOCUS) {
    gPomo.completedToday++;
    gPomo.phase = PomoPhase::BREAK;
    gPomo.totalSec = static_cast<uint32_t>(gPomo.breakMinutes) * 60UL;
    gPomo.remainSec = gPomo.totalSec;
    gHal.playSound(SoundPreset::ALARM, allowSoundNow());
    showToast("专注完成，休息一下!", 3500);
  } else {
    gPomo.phase = PomoPhase::IDLE;
    gPomo.totalSec = static_cast<uint32_t>(gPomo.focusMinutes) * 60UL;
    gPomo.remainSec = gPomo.totalSec;
    gHal.playSound(SoundPreset::CHIME, allowSoundNow());
    showToast("休息结束，准备下一轮!", 3500);
  }
  gNeedRender = true;
}

void tickClockAndAlarms() {
  time_t now = time(nullptr);
  if (now < 1700000000L) return;

  struct tm tinfo;
  localtime_r(&now, &tinfo);

  // Minute tick: update time-bearing screens
  if (tinfo.tm_min != gLastClockMinute) {
    gLastClockMinute = tinfo.tm_min;
    if (gCfg.page == PageId::DASHBOARD || gCfg.page == PageId::MINIMAL ||
        gCfg.page == PageId::WOODFISH) {
      // During quiet night hours, refresh every 5 minutes unless user interacts
      if (!isQuietNow() || (tinfo.tm_min % 5 == 0)) {
        gNeedRender = true;
      }
    }

    // Hourly chime
    if (gCfg.hourlyChime && tinfo.tm_min == 0 && tinfo.tm_hour != gLastChimeHour) {
      gLastChimeHour = tinfo.tm_hour;
      gHal.playSound(SoundPreset::CHIME, allowSoundNow());
    }

    // Alarms check once per minute key (yday*1440 + hour*60 + min)
    int key = tinfo.tm_yday * 1440 + tinfo.tm_hour * 60 + tinfo.tm_min;
    if (key != gLastAlarmTriggerKey) {
      for (const auto& a : gAlarms) {
        if (a.enabled && a.hour == tinfo.tm_hour && a.minute == tinfo.tm_min) {
          gLastAlarmTriggerKey = key;
          gHal.playSound(SoundPreset::ALARM, gCfg.buzzerEnabled);
          showToast(String("闹钟: ") + a.label, 5000);
          break;
        }
      }
    }
  }
}

void setupOtaService() {
  if (gOtaStarted) return;
  ArduinoOTA.setHostname("eink");
  ArduinoOTA.onStart([]() {
    gOtaUiShown = true;
    auto& c = gHal.canvas();
    auto& u = gHal.u8g2();
    c.fillScreen(0);
    c.drawRoundRect(16, 28, SCREEN_W - 32, 72, 6, 1);
    u.setFont(u8g2_font_wqy14_t_gb2312);
    u.setFontMode(1);
    u.setForegroundColor(1);
    u.setCursor(44, 62);
    u.print("正在接收无线固件升级 (OTA)...");
    u.setCursor(44, 86);
    u.print("升级期间请勿断开电源");
    gHal.flushScreen(true, gCfg.invertTheme, gCfg.fullRefreshEvery);
  });
  ArduinoOTA.onError([](ota_error_t err) {
    (void)err;
    gOtaUiShown = false;
    showToast("OTA 升级失败");
  });
  ArduinoOTA.begin();
  MDNS.addService("http", "tcp", 80);
  gOtaStarted = true;
}

void doRender() {
  WeatherInfo w = gNet.getWeatherSnapshot();
  UiContext ctx{gCfg, gHal.state(), w, gPomo, gTodos, gAlarms};
  ctx.wifiConnected = gNet.isConnected();
  ctx.apMode = gNet.isApMode();
  ctx.ssid = gNet.activeSsid();
  ctx.ip = gNet.currentIp();
  ctx.rssi = gNet.currentRssi();
  ctx.ntpSynced = gNet.isNtpSynced();
  ctx.todoCursor = gTodoCursor;
  ctx.menuCursor = gMenuCursor;
  ctx.menuOpen = gMenuOpen;
  ctx.woodfishRipple = gWoodfishRipple;
  if (!gToastMsg.isEmpty() && millis() < gToastUntilMs) {
    ctx.toastMsg = gToastMsg;
    ctx.toastUntilMs = gToastUntilMs;
  }

  renderScreen(gHal, ctx);
  if (gNeedFullRefresh) {
    gHal.forceFullRefresh(gCfg.invertTheme);
    gNeedFullRefresh = false;
  } else {
    gHal.flushScreen(true, gCfg.invertTheme, gCfg.fullRefreshEvery);
  }
  gNeedRender = false;
}
} // namespace

void setup() {
  Serial.begin(115200);
  delay(80);
  Serial.println("\n=== ESP32 E-Ink Desktop Ornament Boot ===");

  if (!LittleFS.begin(true)) {
    Serial.println("[FS] LittleFS mount failed!");
  }

  loadConfig();
  loadTodos();
  loadAlarms();

  gHal.begin(gCfg.rotate180);
  gHal.mountSdAndScan();
  gHal.readSensorsNow();
  gHal.readPowerNow();

  // Connect Wi-Fi before first full-screen render when credentials exist so first refresh already shows time & status
  gNet.begin(gCfg);
  if (gNet.isConnected()) {
    setupOtaService();
    Serial.printf("[NET] Ready: http://%s  (or http://eink.local)\n", gNet.currentIp().c_str());
  }
  doRender();

  WebCallbacks cbs;
  cbs.onConfigChanged = []() {
    gHal.setRotation180(gCfg.rotate180);
    saveConfigNow();
    gNeedRender = true;
  };
  cbs.onRequestRender = [](bool full) {
    if (full) gNeedFullRefresh = true;
    gNeedRender = true;
  };
  cbs.onSyncWeather = []() { gNet.triggerWeatherRefresh(); };
  cbs.onReboot = []() {
    saveConfigNow();
    delay(250);
    ESP.restart();
  };
  cbs.onSaveTodos = []() {
    saveTodos();
    if (gTodoCursor >= static_cast<int>(gTodos.size())) {
      gTodoCursor = gTodos.empty() ? 0 : static_cast<int>(gTodos.size()) - 1;
    }
    gNeedRender = true;
  };
  cbs.onSaveAlarms = []() {
    saveAlarms();
    gNeedRender = true;
  };
  cbs.onBuzzerTest = []() { gHal.playSound(SoundPreset::CHIME, true); };
  cbs.onPomoControl = []() { gNeedRender = true; };

  gWeb.begin(gCfg, gPomo, gTodos, gAlarms, gHal, gNet, cbs);
  gLastSensorReadMs = millis();
  gLastPowerReadMs = millis();
  gLastNetState = gNet.isConnected();
  gLastApState = gNet.isApMode();

  Serial.println("[SYS] Setup complete.");
}

static void pollSerialCli() {
  static String line;
  while (Serial.available() > 0) {
    char ch = static_cast<char>(Serial.read());
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (line.length() < 160) line += ch;
      continue;
    }
    line.trim();
    if (!line.isEmpty()) {
      if (line.equalsIgnoreCase("STATUS")) {
        const auto& hw = gHal.state();
        Serial.printf("[STATUS] page=%d wifi=%s ssid=%s ip=%s rssi=%d T=%.1fC H=%.0f%% bat=%umV usb=%d chg=%d\n",
                      static_cast<int>(gCfg.page), gNet.isConnected() ? "ON" : (gNet.isApMode() ? "AP" : "OFF"),
                      gNet.activeSsid().c_str(), gNet.currentIp().c_str(), gNet.currentRssi(),
                      hw.indoorTempC, hw.indoorHum, hw.batMv, hw.usbPlugged ? 1 : 0, hw.charging ? 1 : 0);
      } else if (line.startsWith("WIFI ")) {
        String rest = line.substring(5);
        int sep = rest.indexOf('|');
        String ssid = (sep >= 0) ? rest.substring(0, sep) : rest;
        String pass = (sep >= 0) ? rest.substring(sep + 1) : "";
        ssid.trim();
        if (!ssid.isEmpty()) {
          auto list = gNet.savedWifis();
          bool found = false;
          for (auto& w : list) {
            if (w.ssid == ssid) { w.pass = pass; found = true; break; }
          }
          if (!found) list.push_back({ssid, pass});
          gNet.saveWifis(list);
          if (!gNet.connectBestSavedWifi()) gNet.startFallbackAp();
          gNeedRender = true;
          Serial.printf("[CLI] Wi-Fi updated: %s -> ip=%s\n", ssid.c_str(), gNet.currentIp().c_str());
        }
      } else if (line.startsWith("PAGE ")) {
        int pg = line.substring(5).toInt();
        if (pg >= 0 && pg < static_cast<int>(PageId::COUNT)) switchPage(static_cast<PageId>(pg));
      } else if (line.equalsIgnoreCase("KEY UP")) {
        handleDialEvent(DialEvent::UP_SHORT);
      } else if (line.equalsIgnoreCase("KEY DOWN")) {
        handleDialEvent(DialEvent::DOWN_SHORT);
      } else if (line.equalsIgnoreCase("KEY OK")) {
        handleDialEvent(DialEvent::OK_SHORT);
      } else if (line.equalsIgnoreCase("KEY LONG")) {
        handleDialEvent(DialEvent::OK_LONG);
      } else if (line.equalsIgnoreCase("REBOOT")) {
        saveConfigNow();
        delay(100);
        ESP.restart();
      }
    }
    line = "";
  }
}

void loop() {
  uint32_t now = millis();

  pollSerialCli();
  gHal.update(allowSoundNow());
  gNet.updateLoop(gCfg);
  gWeb.handleClient();
  if (gNet.isConnected()) {
    if (!gOtaStarted) setupOtaService();
    ArduinoOTA.handle();
  }
  if (gOtaUiShown) {
    delay(5);
    return;
  }

  handleDialEvent(gHal.pollDial());
  tickPomodoro();
  tickClockAndAlarms();

  // Expire toast / woodfish ripple
  if (!gToastMsg.isEmpty() && now >= gToastUntilMs) {
    gToastMsg = "";
    gNeedFullRefresh = true;
    gNeedRender = true;
  }
  if (gWoodfishRipple && now >= gWoodfishRippleUntilMs) {
    gWoodfishRipple = false;
    if (gCfg.page == PageId::WOODFISH) gNeedRender = true;
  }

  // Periodic sensor & power polling
  if (now - gLastSensorReadMs >= 30000UL) {
    gLastSensorReadMs = now;
    float oldT = gHal.state().indoorTempC;
    float oldH = gHal.state().indoorHum;
    gHal.readSensorsNow();
    if (!isnan(oldT) && !isnan(gHal.state().indoorTempC)) {
      if (fabsf(oldT - gHal.state().indoorTempC) >= 0.3f ||
          fabsf(oldH - gHal.state().indoorHum) >= 2.0f) {
        if (gCfg.page == PageId::DASHBOARD || gCfg.page == PageId::MINIMAL ||
            gCfg.page == PageId::POMODORO) {
          gNeedRender = true;
        }
      }
    }
  }
  if (now - gLastPowerReadMs >= 20000UL) {
    gLastPowerReadMs = now;
    uint8_t oldPct = gHal.state().batPct;
    bool oldUsb = gHal.state().usbPlugged;
    bool oldChg = gHal.state().charging;
    gHal.readPowerNow();
    if (oldUsb != gHal.state().usbPlugged || oldChg != gHal.state().charging ||
        abs(static_cast<int>(oldPct) - static_cast<int>(gHal.state().batPct)) >= 3) {
      gNeedRender = true;
    }
  }

  // Periodic live refresh on DIAG page every 5s
  if (gCfg.page == PageId::DIAG && now - gLastDiagRenderMs >= 5000UL) {
    gLastDiagRenderMs = now;
    gHal.readPowerNow();
    gHal.readSensorsNow();
    gNeedRender = true;
  }

  // Monitor weather / Wi-Fi state transitions
  WeatherInfo w = gNet.getWeatherSnapshot();
  if (w.updatedMs != gLastWeatherTimestamp) {
    gLastWeatherTimestamp = w.updatedMs;
    if (gCfg.page == PageId::DASHBOARD) gNeedRender = true;
  }
  if (gNet.isConnected() != gLastNetState || gNet.isApMode() != gLastApState) {
    gLastNetState = gNet.isConnected();
    gLastApState = gNet.isApMode();
    if (gLastNetState) {
      setupOtaService();
    }
    gNeedRender = true;
  }

  // Debounced NVS save
  if (gConfigDirty && now - gConfigDirtyAtMs >= 2000UL) {
    saveConfigNow();
  }

  if (gNeedRender) {
    doRender();
  }

  delay(8);
}

