#pragma once

#include "app_types.h"
#include "hal_board.h"

struct UiContext {
  const AppConfig& cfg;
  const HardwareState& hw;
  const WeatherInfo& weather;
  const PomodoroState& pomo;
  const std::vector<TodoItem>& todos;
  const std::vector<AlarmItem>& alarms;

  bool wifiConnected = false;
  bool apMode = false;
  String ssid;
  String ip;
  int rssi = 0;
  bool ntpSynced = false;

  // Interactive UI selection state
  int todoCursor = 0;
  int menuCursor = 0;
  bool menuOpen = false;
  bool woodfishRipple = false;
  String toastMsg;
  uint32_t toastUntilMs = 0;
};

constexpr int QUICK_MENU_ITEMS = 7;

void renderScreen(HalBoard& hal, const UiContext& ctx);
