#pragma once

#include <WiFi.h>
#include <functional>
#include <vector>
#include "app_types.h"

class NetWeatherService {
public:
  void begin(const AppConfig& cfg);
  void loadSavedWifis(std::vector<WifiCred>& out);
  void saveWifis(const std::vector<WifiCred>& list);

  bool connectBestSavedWifi();
  void startFallbackAp();
  void updateLoop(const AppConfig& cfg);
  void triggerWeatherRefresh();
  void updateWeatherLocation(const AppConfig& cfg);

  bool isApMode() const { return apMode_; }
  bool isConnected() const { return !apMode_ && WiFi.status() == WL_CONNECTED; }
  bool isNtpSynced() const { return ntpSynced_; }
  bool isBusy() const { return wifiBusy_; }
  String activeSsid() const { return activeSsid_; }
  String currentIp() const;
  int currentRssi() const;

  WeatherInfo getWeatherSnapshot();
  const std::vector<WifiCred>& savedWifis() const { return savedWifis_; }
  std::vector<WifiCred>& mutableSavedWifis() { return savedWifis_; }

private:
  std::vector<WifiCred> savedWifis_;
  bool apMode_ = false;
  bool ntpSynced_ = false;
  volatile bool wifiBusy_ = false;
  String activeSsid_;

  uint32_t lastWifiCheckMs_ = 0;
  uint32_t lastApRetryMs_ = 0;
  uint32_t lastNtpAttemptMs_ = 0;

  SemaphoreHandle_t weatherMutex_ = nullptr;
  WeatherInfo weather_;
  AppConfig weatherCfgSnapshot_;
  volatile bool forceWeatherNow_ = false;

  static void weatherTaskEntry(void* param);
  void weatherTaskLoop();
  bool fetchWeatherOnce(const AppConfig& c);
};
