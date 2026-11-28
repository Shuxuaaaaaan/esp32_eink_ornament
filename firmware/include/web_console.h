#pragma once

#include <DNSServer.h>
#include <WebServer.h>
#include <functional>

#include "app_types.h"
#include "hal_board.h"
#include "weather_net.h"

struct WebCallbacks {
  std::function<void()> onConfigChanged;
  std::function<void(bool full)> onRequestRender;
  std::function<void()> onSyncWeather;
  std::function<void()> onReboot;
  std::function<void()> onSaveTodos;
  std::function<void()> onSaveAlarms;
  std::function<void()> onBuzzerTest;
  std::function<void()> onPomoControl; // triggered after /api/pomodoro changes
};

class WebConsole {
public:
  void begin(AppConfig& cfg,
             PomodoroState& pomo,
             std::vector<TodoItem>& todos,
             std::vector<AlarmItem>& alarms,
             HalBoard& hal,
             NetWeatherService& net,
             WebCallbacks cb);
  void handleClient();

private:
  WebServer server_{80};
  DNSServer dnsServer_;
  bool dnsRunning_ = false;

  AppConfig* cfg_ = nullptr;
  PomodoroState* pomo_ = nullptr;
  std::vector<TodoItem>* todos_ = nullptr;
  std::vector<AlarmItem>* alarms_ = nullptr;
  HalBoard* hal_ = nullptr;
  NetWeatherService* net_ = nullptr;
  WebCallbacks cb_;
  bool otaSuccess_ = false;

  void setupRoutes();
  void sendJsonError(int code, const String& msg);
};
