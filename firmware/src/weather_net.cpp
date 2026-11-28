#include "weather_net.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <sys/time.h>
#include <time.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#define DEFAULT_WIFI_SSID ""
#define DEFAULT_WIFI_PASS ""
#endif

namespace {
constexpr char WIFI_PREFS_NS[] = "einkwifi";
constexpr char TZ_SHANGHAI[] = "CST-8";
constexpr char AP_SSID[] = "EinkOrnament-Setup";
constexpr char AP_PASS[] = "12345678";
constexpr uint32_t WEATHER_REFRESH_MS = 15UL * 60UL * 1000UL;

WeatherKind mapWmoCode(int code, String& outLabel) {
  if (code == 0) { outLabel = "晴"; return WeatherKind::SUNNY; }
  if (code == 1 || code == 2) { outLabel = "多云"; return WeatherKind::PARTLY_CLOUDY; }
  if (code == 3) { outLabel = "阴天"; return WeatherKind::CLOUDY; }
  if (code == 45 || code == 48) { outLabel = "雾霾"; return WeatherKind::FOG; }
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) { outLabel = "有雨"; return WeatherKind::RAIN; }
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) { outLabel = "降雪"; return WeatherKind::SNOW; }
  if (code >= 95) { outLabel = "雷雨"; return WeatherKind::STORM; }
  outLabel = "多云";
  return WeatherKind::CLOUDY;
}

WeatherKind mapCnWeatherType(const String& t, String& outLabel) {
  if (t.indexOf("雷") >= 0) { outLabel = t; return WeatherKind::STORM; }
  if (t.indexOf("雪") >= 0) { outLabel = t; return WeatherKind::SNOW; }
  if (t.indexOf("雨") >= 0) { outLabel = t; return WeatherKind::RAIN; }
  if (t.indexOf("雾") >= 0 || t.indexOf("霾") >= 0) { outLabel = t; return WeatherKind::FOG; }
  if (t.indexOf("晴") >= 0) { outLabel = t; return WeatherKind::SUNNY; }
  if (t.indexOf("多云") >= 0) { outLabel = t; return WeatherKind::PARTLY_CLOUDY; }
  outLabel = t.isEmpty() ? "阴天" : t;
  return WeatherKind::CLOUDY;
}
} // namespace

void NetWeatherService::begin(const AppConfig& cfg) {
  if (!weatherMutex_) weatherMutex_ = xSemaphoreCreateMutex();
  weatherCfgSnapshot_ = cfg;
  loadSavedWifis(savedWifis_);

  setenv("TZ", TZ_SHANGHAI, 1);
  tzset();

  if (!connectBestSavedWifi()) {
    startFallbackAp();
  }

  xTaskCreatePinnedToCore(weatherTaskEntry, "weather_task", 8192, this, 1, nullptr, 0);
}

void NetWeatherService::loadSavedWifis(std::vector<WifiCred>& out) {
  out.clear();
  Preferences p;
  p.begin(WIFI_PREFS_NS, true);
  bool inited = p.getBool("init", false);
  String json = p.getString("list", "");
  p.end();

  if (!json.isEmpty()) {
    JsonDocument doc;
    if (deserializeJson(doc, json) == DeserializationError::Ok && doc.is<JsonArray>()) {
      for (JsonObject o : doc.as<JsonArray>()) {
        String s = o["s"] | "";
        String pw = o["p"] | "";
        if (!s.isEmpty() && out.size() < MAX_SAVED_WIFI) {
          out.push_back({s, pw});
        }
      }
    }
  }

  if (!inited || out.empty()) {
    String seedSsid = DEFAULT_WIFI_SSID;
    String seedPass = DEFAULT_WIFI_PASS;
    if (!seedSsid.isEmpty()) {
      out.push_back({seedSsid, seedPass});
      saveWifis(out);
    } else if (!inited) {
      saveWifis(out);
    }
  }
}

void NetWeatherService::saveWifis(const std::vector<WifiCred>& list) {
  savedWifis_ = list;
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (const auto& w : savedWifis_) {
    JsonObject o = arr.add<JsonObject>();
    o["s"] = w.ssid;
    o["p"] = w.pass;
  }
  String json;
  serializeJson(doc, json);

  Preferences p;
  p.begin(WIFI_PREFS_NS, false);
  p.putBool("init", true);
  p.putString("list", json);
  p.end();
}

void NetWeatherService::startFallbackAp() {
  apMode_ = true;
  activeSsid_ = AP_SSID;
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  lastApRetryMs_ = millis();
  Serial.printf("[WIFI] Fallback AP started: %s / %s -> %s\n",
                AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
}

bool NetWeatherService::connectBestSavedWifi() {
  if (savedWifis_.empty()) {
    Serial.println("[WIFI] No saved Wi-Fi networks.");
    return false;
  }

  wifiBusy_ = true;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("eink");
  WiFi.setAutoReconnect(true);

  int n = WiFi.scanNetworks(false, false);
  struct Cand { size_t idx; int32_t rssi; };
  std::vector<Cand> cands;
  if (n > 0) {
    for (size_t i = 0; i < savedWifis_.size(); i++) {
      int32_t best = -999;
      for (int k = 0; k < n; k++) {
        if (WiFi.SSID(k) == savedWifis_[i].ssid && WiFi.RSSI(k) > best) {
          best = WiFi.RSSI(k);
        }
      }
      if (best > -999) cands.push_back({i, best});
    }
  }
  WiFi.scanDelete();

  std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
    return a.rssi > b.rssi;
  });

  if (cands.empty()) {
    for (size_t i = 0; i < savedWifis_.size(); i++) cands.push_back({i, -100});
  }

  for (const auto& c : cands) {
    const auto& cred = savedWifis_[c.idx];
    Serial.printf("[WIFI] Connecting to '%s' (rssi=%d)...\n", cred.ssid.c_str(),
                  static_cast<int>(c.rssi));
    WiFi.disconnect(true);
    delay(60);
    if (cred.pass.isEmpty()) WiFi.begin(cred.ssid.c_str());
    else WiFi.begin(cred.ssid.c_str(), cred.pass.c_str());

    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
      delay(150);
    }
    if (WiFi.status() == WL_CONNECTED) {
      apMode_ = false;
      activeSsid_ = cred.ssid;
      MDNS.end();
      if (MDNS.begin("eink")) {
        MDNS.addService("http", "tcp", 80);
      }
      configTzTime(TZ_SHANGHAI, "ntp.aliyun.com", "cn.pool.ntp.org", "pool.ntp.org");
      lastNtpAttemptMs_ = millis();
      forceWeatherNow_ = true;
      Serial.printf("[WIFI] Connected! IP=%s\n", WiFi.localIP().toString().c_str());
      wifiBusy_ = false;
      return true;
    }
  }

  wifiBusy_ = false;
  return false;
}

void NetWeatherService::updateLoop(const AppConfig& cfg) {
  if (xSemaphoreTake(weatherMutex_, 0) == pdTRUE) {
    weatherCfgSnapshot_ = cfg;
    xSemaphoreGive(weatherMutex_);
  }

  uint32_t now = millis();
  if (!ntpSynced_) {
    time_t t = time(nullptr);
    if (t > 1700000000L) {
      ntpSynced_ = true;
      Serial.println("[NTP] Time synced.");
    } else if (!apMode_ && WiFi.status() == WL_CONNECTED && now - lastNtpAttemptMs_ > 30000UL) {
      lastNtpAttemptMs_ = now;
      configTzTime(TZ_SHANGHAI, "ntp.aliyun.com", "cn.pool.ntp.org", "pool.ntp.org");
    }
  }

  if (apMode_) {
    if (!savedWifis_.empty() && WiFi.softAPgetStationNum() == 0 && now - lastApRetryMs_ > 90000UL) {
      lastApRetryMs_ = now;
      if (!connectBestSavedWifi()) {
        startFallbackAp();
      }
    }
  } else {
    if (now - lastWifiCheckMs_ > 15000UL) {
      lastWifiCheckMs_ = now;
      if (WiFi.status() != WL_CONNECTED) {
        if (!connectBestSavedWifi()) {
          startFallbackAp();
        }
      }
    }
  }
}

void NetWeatherService::triggerWeatherRefresh() {
  forceWeatherNow_ = true;
}

void NetWeatherService::updateWeatherLocation(const AppConfig& cfg) {
  if (weatherMutex_ && xSemaphoreTake(weatherMutex_, portMAX_DELAY) == pdTRUE) {
    weatherCfgSnapshot_ = cfg;
    xSemaphoreGive(weatherMutex_);
  }
  forceWeatherNow_ = true;
}

String NetWeatherService::currentIp() const {
  return apMode_ ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

int NetWeatherService::currentRssi() const {
  return apMode_ ? 0 : WiFi.RSSI();
}

WeatherInfo NetWeatherService::getWeatherSnapshot() {
  WeatherInfo copy;
  if (!weatherMutex_) return copy;
  if (xSemaphoreTake(weatherMutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
    copy = weather_;
    xSemaphoreGive(weatherMutex_);
  }
  return copy;
}

void NetWeatherService::weatherTaskEntry(void* param) {
  static_cast<NetWeatherService*>(param)->weatherTaskLoop();
}

void NetWeatherService::weatherTaskLoop() {
  uint32_t lastAttemptMs = 0;
  for (;;) {
    bool connected = (!apMode_ && !wifiBusy_ && WiFi.status() == WL_CONNECTED);
    AppConfig c;
    bool valid = false;
    uint32_t age = 0;

    if (xSemaphoreTake(weatherMutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
      c = weatherCfgSnapshot_;
      valid = weather_.valid;
      age = millis() - weather_.updatedMs;
      xSemaphoreGive(weatherMutex_);
    }

    bool need = false;
    if (connected) {
      if (forceWeatherNow_) {
        forceWeatherNow_ = false;
        need = true;
      } else if (!valid && (lastAttemptMs == 0 || millis() - lastAttemptMs > 25000UL)) {
        need = true;
      } else if (valid && age >= WEATHER_REFRESH_MS) {
        need = true;
      }
    }

    if (need) {
      lastAttemptMs = millis();
      fetchWeatherOnce(c);
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

bool NetWeatherService::fetchWeatherOnce(const AppConfig& c) {
  WeatherInfo next;
  bool ok = false;

  // 1) Primary: Open-Meteo (current + daily min/max)
  if (!c.cityLat.isEmpty() && !c.cityLon.isEmpty()) {
    String url = "https://api.open-meteo.com/v1/forecast?latitude=" + c.cityLat +
                 "&longitude=" + c.cityLon +
                 "&current=temperature_2m,relative_humidity_2m,weather_code" +
                 "&daily=temperature_2m_max,temperature_2m_min&forecast_days=1&timezone=Asia%2FShanghai";
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(7000);
    if (http.begin(client, url)) {
      if (http.GET() == HTTP_CODE_OK) {
        JsonDocument doc;
        if (deserializeJson(doc, http.getString()) == DeserializationError::Ok &&
            doc["current"].is<JsonObject>()) {
          next.tempC = doc["current"]["temperature_2m"] | 0.0f;
          next.humidity = doc["current"]["relative_humidity_2m"] | 0.0f;
          next.wmoCode = doc["current"]["weather_code"] | 3;
          next.kind = mapWmoCode(next.wmoCode, next.label);
          if (doc["daily"]["temperature_2m_min"].is<JsonArray>()) {
            next.tempMinC = doc["daily"]["temperature_2m_min"][0] | next.tempC;
            next.tempMaxC = doc["daily"]["temperature_2m_max"][0] | next.tempC;
          }
          next.source = "Open-Meteo";
          next.valid = true;
          next.updatedMs = millis();
          ok = true;
        }
      }
      http.end();
    }
  }

  // 2) Fallback: domestic HTTP weather API
  if (!ok && !c.cnCityCode.isEmpty()) {
    String url = "http://t.weather.itboy.net/api/weather/city/" + c.cnCityCode;
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(7000);
    if (http.begin(client, url)) {
      if (http.GET() == HTTP_CODE_OK) {
        JsonDocument doc;
        if (deserializeJson(doc, http.getString()) == DeserializationError::Ok &&
            doc["data"].is<JsonObject>()) {
          String wendu = doc["data"]["wendu"] | "";
          String shidu = doc["data"]["shidu"] | "";
          String wtype = doc["data"]["forecast"][0]["type"] | "";
          String low = doc["data"]["forecast"][0]["low"] | "";
          String high = doc["data"]["forecast"][0]["high"] | "";
          if (!wendu.isEmpty()) {
            next.tempC = wendu.toFloat();
            next.humidity = shidu.toFloat();
            next.kind = mapCnWeatherType(wtype, next.label);
            // Parse "低温 4℃" / "高温 16℃"
            auto extractNum = [](const String& s, float fallback) -> float {
              for (int i = 0; i < (int)s.length(); i++) {
                if (s[i] == '-' || isDigit(s[i])) return s.substring(i).toFloat();
              }
              return fallback;
            };
            next.tempMinC = extractNum(low, next.tempC);
            next.tempMaxC = extractNum(high, next.tempC);
            next.source = "CN-Weather";
            next.valid = true;
            next.updatedMs = millis();
            ok = true;
          }
        }
      }
      http.end();
    }
  }

  if (ok) {
    if (xSemaphoreTake(weatherMutex_, portMAX_DELAY) == pdTRUE) {
      weather_ = next;
      xSemaphoreGive(weatherMutex_);
    }
    Serial.printf("[WEATHER] %s: %.1fC (%s, %s)\n",
                  c.cityName.c_str(), next.tempC, next.label.c_str(), next.source.c_str());
  }
  return ok;
}
