#include "web_console.h"
#include "web_ui_html.h"

#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <time.h>

void WebConsole::begin(AppConfig& cfg,
                       PomodoroState& pomo,
                       std::vector<TodoItem>& todos,
                       std::vector<AlarmItem>& alarms,
                       HalBoard& hal,
                       NetWeatherService& net,
                       WebCallbacks cb) {
  cfg_ = &cfg;
  pomo_ = &pomo;
  todos_ = &todos;
  alarms_ = &alarms;
  hal_ = &hal;
  net_ = &net;
  cb_ = cb;

  setupRoutes();
  server_.begin();
}

void WebConsole::handleClient() {
  bool ap = net_->isApMode();
  if (ap && !dnsRunning_) {
    dnsServer_.start(53, "*", WiFi.softAPIP());
    dnsRunning_ = true;
  } else if (!ap && dnsRunning_) {
    dnsServer_.stop();
    dnsRunning_ = false;
  }
  if (dnsRunning_) dnsServer_.processNextRequest();
  server_.handleClient();
}

void WebConsole::sendJsonError(int code, const String& msg) {
  JsonDocument doc;
  doc["error"] = msg;
  String out;
  serializeJson(doc, out);
  server_.send(code, "application/json", out);
}

void WebConsole::setupRoutes() {
  server_.on("/", HTTP_GET, [this]() {
    server_.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
  });

  // Captive portal probe catch-all
  server_.onNotFound([this]() {
    if (net_->isApMode()) {
      server_.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
      server_.send(302, "text/plain", "");
    } else {
      server_.send(404, "text/plain", "Not Found");
    }
  });

  server_.on("/api/screen.bin", HTTP_GET, [this]() {
    const uint8_t* buf = hal_->canvas().getBuffer();
    server_.send_P(200, "application/octet-stream",
                   reinterpret_cast<const char*>(buf), SCREEN_BYTES);
  });

  server_.on("/api/status", HTTP_GET, [this]() {
    WeatherInfo w = net_->getWeatherSnapshot();
    const HardwareState& hw = hal_->state();

    char tStr[24] = "--:--:--";
    time_t now = time(nullptr);
    if (now > 1700000000L) {
      struct tm ti;
      localtime_r(&now, &ti);
      snprintf(tStr, sizeof(tStr), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
    }

    JsonDocument doc;
    doc["page"] = static_cast<uint8_t>(cfg_->page);
    doc["rotate180"] = cfg_->rotate180;
    doc["invertTheme"] = cfg_->invertTheme;
    doc["use24h"] = cfg_->use24h;
    doc["buzzerEnabled"] = cfg_->buzzerEnabled;
    doc["hourlyChime"] = cfg_->hourlyChime;
    doc["quietNight"] = cfg_->quietNight;
    doc["quietStartHour"] = cfg_->quietStartHour;
    doc["quietEndHour"] = cfg_->quietEndHour;
    doc["fullRefreshEvery"] = cfg_->fullRefreshEvery;
    doc["cityName"] = cfg_->cityName;
    doc["cityLat"] = cfg_->cityLat;
    doc["cityLon"] = cfg_->cityLon;
    doc["cnCityCode"] = cfg_->cnCityCode;
    doc["deskBadge"] = cfg_->deskBadge;
    doc["deskMotto"] = cfg_->deskMotto;
    doc["meritCount"] = cfg_->meritCount;
    doc["pomoFocusMin"] = cfg_->pomoFocusMin;
    doc["pomoBreakMin"] = cfg_->pomoBreakMin;

    doc["apMode"] = net_->isApMode();
    doc["ssid"] = net_->activeSsid();
    doc["ip"] = net_->currentIp();
    doc["rssi"] = net_->currentRssi();
    doc["ntpSynced"] = net_->isNtpSynced();
    doc["time"] = tStr;

    doc["ahtReady"] = hw.ahtReady;
    doc["indoorTemp"] = isnan(hw.indoorTempC) ? 0.0f : hw.indoorTempC;
    doc["indoorHum"] = isnan(hw.indoorHum) ? 0.0f : hw.indoorHum;
    doc["batMv"] = hw.batMv;
    doc["batPct"] = hw.batPct;
    doc["usbPlugged"] = hw.usbPlugged;
    doc["charging"] = hw.charging;
    doc["sdMounted"] = hw.sdMounted;

    doc["weatherValid"] = w.valid;
    doc["weatherTemp"] = w.tempC;
    doc["weatherLabel"] = w.label;
    doc["pomoPhase"] = static_cast<uint8_t>(pomo_->phase);
    doc["pomoRemainSec"] = pomo_->remainSec;

    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
  });

  server_.on("/api/config", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }

    bool locChanged = false;
    bool rotChanged = false;
    bool fullNeeded = false;

    if (doc["page"].is<int>()) {
      int p = constrain(doc["page"].as<int>(), 0, static_cast<int>(PageId::COUNT) - 1);
      if (p != static_cast<int>(cfg_->page)) {
        cfg_->page = static_cast<PageId>(p);
        fullNeeded = true;
      }
    }
    if (doc["rotate180"].is<bool>()) {
      bool r = doc["rotate180"].as<bool>();
      if (r != cfg_->rotate180) { cfg_->rotate180 = r; rotChanged = true; fullNeeded = true; }
    }
    if (doc["invertTheme"].is<bool>()) {
      bool inv = doc["invertTheme"].as<bool>();
      if (inv != cfg_->invertTheme) { cfg_->invertTheme = inv; fullNeeded = true; }
    }
    if (doc["use24h"].is<bool>()) cfg_->use24h = doc["use24h"].as<bool>();
    if (doc["buzzerEnabled"].is<bool>()) cfg_->buzzerEnabled = doc["buzzerEnabled"].as<bool>();
    if (doc["hourlyChime"].is<bool>()) cfg_->hourlyChime = doc["hourlyChime"].as<bool>();
    if (doc["quietNight"].is<bool>()) cfg_->quietNight = doc["quietNight"].as<bool>();
    if (doc["quietStartHour"].is<int>()) cfg_->quietStartHour = constrain(doc["quietStartHour"].as<int>(), 0, 23);
    if (doc["quietEndHour"].is<int>()) cfg_->quietEndHour = constrain(doc["quietEndHour"].as<int>(), 0, 23);
    if (doc["fullRefreshEvery"].is<int>()) cfg_->fullRefreshEvery = constrain(doc["fullRefreshEvery"].as<int>(), 0, 100);
    if (doc["deskBadge"].is<const char*>()) cfg_->deskBadge = doc["deskBadge"].as<String>();
    if (doc["deskMotto"].is<const char*>()) cfg_->deskMotto = doc["deskMotto"].as<String>();
    if (doc["pomoFocusMin"].is<int>()) {
      cfg_->pomoFocusMin = constrain(doc["pomoFocusMin"].as<int>(), 5, 90);
      pomo_->focusMinutes = cfg_->pomoFocusMin;
      if (pomo_->phase == PomoPhase::IDLE) {
        pomo_->remainSec = pomo_->focusMinutes * 60UL;
        pomo_->totalSec = pomo_->remainSec;
      }
    }
    if (doc["pomoBreakMin"].is<int>()) {
      cfg_->pomoBreakMin = constrain(doc["pomoBreakMin"].as<int>(), 1, 30);
      pomo_->breakMinutes = cfg_->pomoBreakMin;
    }

    auto updateStr = [&](const char* key, String& target) {
      if (doc[key].is<const char*>()) {
        String v = doc[key].as<String>();
        v.trim();
        if (v != target) { target = v; locChanged = true; }
      }
    };
    updateStr("cityName", cfg_->cityName);
    updateStr("cityLat", cfg_->cityLat);
    updateStr("cityLon", cfg_->cityLon);
    updateStr("cnCityCode", cfg_->cnCityCode);

    if (rotChanged) hal_->setRotation180(cfg_->rotate180);
    if (cb_.onConfigChanged) cb_.onConfigChanged();
    if (locChanged) net_->updateWeatherLocation(*cfg_);
    if (cb_.onRequestRender) cb_.onRequestRender(fullNeeded);

    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/action", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }
    String act = doc["action"] | "";
    if (act == "full_refresh" && cb_.onRequestRender) cb_.onRequestRender(true);
    else if (act == "sync_weather" && cb_.onSyncWeather) cb_.onSyncWeather();
    else if (act == "beep" && cb_.onBuzzerTest) cb_.onBuzzerTest();
    else if (act == "reboot") {
      server_.send(200, "application/json", "{\"ok\":true}");
      delay(250);
      if (cb_.onReboot) cb_.onReboot();
      return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/pomodoro", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }
    String cmd = doc["cmd"] | "";
    if (cmd == "start") {
      if (pomo_->phase == PomoPhase::IDLE) {
        pomo_->phase = PomoPhase::FOCUS;
        pomo_->totalSec = pomo_->focusMinutes * 60UL;
        pomo_->remainSec = pomo_->totalSec;
      } else if (pomo_->phase == PomoPhase::PAUSED) {
        pomo_->phase = pomo_->resumePhase;
      }
      pomo_->lastTickMs = millis();
    } else if (cmd == "pause") {
      if (pomo_->phase == PomoPhase::FOCUS || pomo_->phase == PomoPhase::BREAK) {
        pomo_->resumePhase = pomo_->phase;
        pomo_->phase = PomoPhase::PAUSED;
      }
    } else if (cmd == "reset") {
      pomo_->phase = PomoPhase::IDLE;
      pomo_->totalSec = pomo_->focusMinutes * 60UL;
      pomo_->remainSec = pomo_->totalSec;
    }
    if (cb_.onPomoControl) cb_.onPomoControl();
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/todos", HTTP_GET, [this]() {
    JsonDocument doc;
    JsonArray arr = doc["items"].to<JsonArray>();
    for (const auto& t : *todos_) {
      JsonObject o = arr.add<JsonObject>();
      o["text"] = t.text;
      o["done"] = t.done;
    }
    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
  });

  server_.on("/api/todos", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }
    String op = doc["op"] | "";
    if (op == "add") {
      String text = doc["text"] | "";
      text.trim();
      if (!text.isEmpty() && todos_->size() < MAX_TODOS) {
        todos_->push_back({text, false});
      }
    } else if (op == "toggle") {
      int idx = doc["idx"] | -1;
      if (idx >= 0 && idx < static_cast<int>(todos_->size())) {
        (*todos_)[idx].done = !(*todos_)[idx].done;
      }
    } else if (op == "del") {
      int idx = doc["idx"] | -1;
      if (idx >= 0 && idx < static_cast<int>(todos_->size())) {
        todos_->erase(todos_->begin() + idx);
      }
    } else if (op == "clear_done") {
      todos_->erase(std::remove_if(todos_->begin(), todos_->end(),
                                   [](const TodoItem& t) { return t.done; }),
                    todos_->end());
    }
    if (cb_.onSaveTodos) cb_.onSaveTodos();
    if (cb_.onRequestRender) cb_.onRequestRender(false);
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/alarms", HTTP_GET, [this]() {
    JsonDocument doc;
    JsonArray arr = doc["alarms"].to<JsonArray>();
    for (const auto& a : *alarms_) {
      JsonObject o = arr.add<JsonObject>();
      o["enabled"] = a.enabled;
      o["hour"] = a.hour;
      o["minute"] = a.minute;
      o["label"] = a.label;
    }
    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
  });

  server_.on("/api/alarms", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok ||
        !doc["alarms"].is<JsonArray>()) {
      return sendJsonError(400, "JSON invalid");
    }
    JsonArray arr = doc["alarms"].as<JsonArray>();
    size_t i = 0;
    for (JsonObject o : arr) {
      if (i >= alarms_->size()) break;
      (*alarms_)[i].enabled = o["enabled"] | false;
      (*alarms_)[i].hour = constrain(o["hour"] | 8, 0, 23);
      (*alarms_)[i].minute = constrain(o["minute"] | 0, 0, 59);
      (*alarms_)[i].label = o["label"] | "闹钟";
      i++;
    }
    if (cb_.onSaveAlarms) cb_.onSaveAlarms();
    if (cb_.onRequestRender) cb_.onRequestRender(false);
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/image", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok ||
        !doc["hex"].is<const char*>()) {
      return sendJsonError(400, "Expected hex string");
    }
    const char* hex = doc["hex"].as<const char*>();
    if (strlen(hex) != SCREEN_BYTES * 2) {
      return sendJsonError(400, "Invalid hex length");
    }
    uint8_t buf[SCREEN_BYTES];
    auto hexNib = [](char c) -> int {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      if (c >= 'A' && c <= 'F') return c - 'A' + 10;
      return -1;
    };
    for (size_t i = 0; i < SCREEN_BYTES; i++) {
      int hi = hexNib(hex[i * 2]);
      int lo = hexNib(hex[i * 2 + 1]);
      if (hi < 0 || lo < 0) return sendJsonError(400, "Bad hex char");
      buf[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    if (!hal_->saveCustomImageBuffer(buf, SCREEN_BYTES)) {
      return sendJsonError(500, "Failed saving image");
    }
    cfg_->page = PageId::FRAME;
    if (cb_.onConfigChanged) cb_.onConfigChanged();
    if (cb_.onRequestRender) cb_.onRequestRender(true);
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  // Wi-Fi endpoints
  server_.on("/api/wifi/list", HTTP_GET, [this]() {
    JsonDocument doc;
    JsonArray arr = doc["networks"].to<JsonArray>();
    for (const auto& w : net_->savedWifis()) {
      JsonObject o = arr.add<JsonObject>();
      o["ssid"] = w.ssid;
    }
    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
  });

  server_.on("/api/wifi/scan", HTTP_GET, [this]() {
    int n = WiFi.scanNetworks(false, false);
    JsonDocument doc;
    JsonArray arr = doc["results"].to<JsonArray>();
    for (int i = 0; i < n && i < 20; i++) {
      String s = WiFi.SSID(i);
      if (s.isEmpty()) continue;
      JsonObject o = arr.add<JsonObject>();
      o["ssid"] = s;
      o["rssi"] = WiFi.RSSI(i);
    }
    WiFi.scanDelete();
    String out;
    serializeJson(doc, out);
    server_.send(200, "application/json", out);
  });

  server_.on("/api/wifi/add", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }
    String ssid = doc["ssid"] | "";
    String pass = doc["pass"] | "";
    bool connectNow = doc["connectNow"] | false;
    ssid.trim();
    if (ssid.isEmpty()) return sendJsonError(400, "SSID empty");

    auto list = net_->savedWifis();
    bool found = false;
    for (auto& w : list) {
      if (w.ssid == ssid) { w.pass = pass; found = true; break; }
    }
    if (!found) {
      if (list.size() >= MAX_SAVED_WIFI) return sendJsonError(400, "Max 8 Wi-Fi");
      list.push_back({ssid, pass});
    }
    net_->saveWifis(list);
    server_.send(200, "application/json", "{\"ok\":true}");
    if (connectNow) {
      delay(150);
      if (!net_->connectBestSavedWifi()) net_->startFallbackAp();
      if (cb_.onRequestRender) cb_.onRequestRender(false);
    }
  });

  server_.on("/api/wifi/delete", HTTP_POST, [this]() {
    JsonDocument doc;
    if (deserializeJson(doc, server_.arg("plain")) != DeserializationError::Ok) {
      return sendJsonError(400, "JSON invalid");
    }
    String ssid = doc["ssid"] | "";
    auto list = net_->savedWifis();
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const WifiCred& w) { return w.ssid == ssid; }),
               list.end());
    net_->saveWifis(list);
    server_.send(200, "application/json", "{\"ok\":true}");
  });

  server_.on("/api/wifi/connect", HTTP_POST, [this]() {
    server_.send(200, "application/json", "{\"ok\":true}");
    delay(150);
    if (!net_->connectBestSavedWifi()) net_->startFallbackAp();
    if (cb_.onRequestRender) cb_.onRequestRender(false);
  });

  // Web OTA upload
  server_.on(
      "/api/ota", HTTP_POST,
      [this]() {
        if (otaSuccess_) {
          server_.send(200, "text/plain", "OK");
          delay(400);
          ESP.restart();
        } else {
          server_.send(500, "text/plain", Update.errorString());
        }
      },
      [this]() {
        HTTPUpload& up = server_.upload();
        if (up.status == UPLOAD_FILE_START) {
          otaSuccess_ = false;
          Serial.printf("[OTA] Web upload start: %s\n", up.filename.c_str());
          if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(Serial);
          }
        } else if (up.status == UPLOAD_FILE_WRITE) {
          if (Update.write(up.buf, up.currentSize) != up.currentSize) {
            Update.printError(Serial);
          }
        } else if (up.status == UPLOAD_FILE_END) {
          if (Update.end(true)) {
            otaSuccess_ = true;
            Serial.printf("[OTA] Web upload done: %u bytes\n", up.totalSize);
          } else {
            Update.printError(Serial);
          }
        }
      });
}
