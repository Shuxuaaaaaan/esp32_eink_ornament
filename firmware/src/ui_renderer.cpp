#include "ui_renderer.h"
#include "icons.h"
#include <ESP.h>
#include <time.h>

namespace {
const uint8_t* weatherIcon28(WeatherKind k) {
  switch (k) {
    case WeatherKind::SUNNY:         return ICON_SUN_28;
    case WeatherKind::PARTLY_CLOUDY: return ICON_PARTLY_28;
    case WeatherKind::CLOUDY:        return ICON_CLOUD_28;
    case WeatherKind::RAIN:          return ICON_RAIN_28;
    case WeatherKind::STORM:         return ICON_STORM_28;
    case WeatherKind::SNOW:          return ICON_SNOW_28;
    case WeatherKind::FOG:           return ICON_FOG_28;
  }
  return ICON_CLOUD_28;
}

const char* weekdayZh(int wday) {
  static const char* kDays[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
  return (wday >= 0 && wday < 7) ? kDays[wday] : "";
}

const char* pageTitleZh(PageId p) {
  switch (p) {
    case PageId::DASHBOARD: return "天气时钟";
    case PageId::MINIMAL:   return "极简看板";
    case PageId::POMODORO:  return "番茄专注";
    case PageId::TODOS:     return "待办清单";
    case PageId::FRAME:     return "图文相框";
    case PageId::WOODFISH:  return "木鱼·闹钟";
    case PageId::DIAG:      return "系统诊断";
    default:                return "摆件";
  }
}

inline void setFontT(U8G2_FOR_ADAFRUIT_GFX& u, const uint8_t* font) {
  u.setFont(font);
  u.setFontMode(1);
}

void drawPill(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, int x, int y, const char* txt, int padX = 5, int h = 15) {
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  int w = u.getUTF8Width(txt) + padX * 2;
  c.fillRoundRect(x, y, w, h, 3, 1);
  u.setForegroundColor(0);
  u.setCursor(x + padX, y + h - 3);
  u.print(txt);
  u.setForegroundColor(1);
}

void drawStatusBar(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  // Left page badge
  drawPill(c, u, 4, 2, pageTitleZh(ctx.cfg.page), 6, 15);

  // Page dots in center-left (x=78..126)
  int dotStartX = 80;
  for (int i = 0; i < static_cast<int>(PageId::COUNT); i++) {
    int dx = dotStartX + i * 8;
    if (i == static_cast<int>(ctx.cfg.page)) {
      c.fillCircle(dx, 9, 3, 1);
    } else {
      c.drawCircle(dx, 9, 2, 1);
    }
  }

  // Right status icons + battery
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  int rx = 292;

  // Battery icon (22x10)
  int bx = rx - 24;
  c.drawRect(bx, 4, 20, 10, 1);
  c.fillRect(bx + 20, 7, 2, 4, 1);
  int fillW = (ctx.hw.batPct * 16 + 50) / 100;
  if (ctx.hw.usbPlugged && ctx.hw.charging) fillW = 16;
  if (fillW > 0) c.fillRect(bx + 2, 6, fillW, 6, 1);
  rx = bx - 3;

  // Battery % or CHG/USB text
  char batBuf[12];
  if (ctx.hw.charging) snprintf(batBuf, sizeof(batBuf), "充");
  else if (ctx.hw.usbPlugged) snprintf(batBuf, sizeof(batBuf), "USB");
  else snprintf(batBuf, sizeof(batBuf), "%u%%", ctx.hw.batPct);
  int bw = u.getUTF8Width(batBuf);
  u.setCursor(rx - bw, 14);
  u.print(batBuf);
  rx -= (bw + 4);

  // Show bell only when buzzer and at least one alarm/chime are active
  bool anyAlarm = ctx.cfg.hourlyChime;
  for (const auto& a : ctx.alarms) {
    if (a.enabled) { anyAlarm = true; break; }
  }
  if (ctx.cfg.buzzerEnabled && anyAlarm) {
    rx -= 14;
    c.drawBitmap(rx, 3, ICON_BELL_12, 12, 12, 1);
  }

  // Wi-Fi / AP indicator
  if (ctx.apMode) {
    const char* ap = "AP";
    int aw = u.getUTF8Width(ap);
    u.setCursor(rx - aw - 3, 14);
    u.print(ap);
  } else if (ctx.wifiConnected) {
    rx -= 14;
    c.drawBitmap(rx, 3, ICON_WIFI_12, 12, 12, 1);
  } else {
    const char* nw = "离线";
    int nwW = u.getUTF8Width(nw);
    u.setCursor(rx - nwW - 3, 14);
    u.print(nw);
  }

  c.drawFastHLine(4, 19, SCREEN_W - 8, 1);
}

void formatTime(const AppConfig& cfg, char* timeBuf, size_t len, struct tm& outTm, bool& timeValid) {
  time_t now = time(nullptr);
  if (now > 1700000000L) {
    localtime_r(&now, &outTm);
    timeValid = true;
    int h = outTm.tm_hour;
    if (!cfg.use24h) {
      h = h % 12;
      if (h == 0) h = 12;
    }
    snprintf(timeBuf, len, "%02d:%02d", h, outTm.tm_min);
  } else {
    memset(&outTm, 0, sizeof(outTm));
    timeValid = false;
    snprintf(timeBuf, len, "--:--");
  }
}

void renderDashboard(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  drawStatusBar(c, u, ctx);

  struct tm tinfo;
  bool tValid = false;
  char tBuf[10];
  formatTime(ctx.cfg, tBuf, sizeof(tBuf), tinfo, tValid);

  // Left main clock area (x=6..172)
  setFontT(u, u8g2_font_logisoso42_tn);
  int tw = u.getUTF8Width(tBuf);
  int tx = 6 + (164 - tw) / 2;
  if (tx < 6) tx = 6;
  u.setCursor(tx, 69);
  u.print(tBuf);

  if (tValid && !ctx.cfg.use24h) {
    setFontT(u, u8g2_font_helvB10_tr);
    u.setCursor(150, 69);
    u.print(tinfo.tm_hour >= 12 ? "PM" : "AM");
  }

  // Clean divider line
  c.drawFastHLine(10, 76, 152, 1);

  // Date + Weekday
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  char dateBuf[36];
  if (tValid) {
    snprintf(dateBuf, sizeof(dateBuf), "%02d月%02d日 %s",
             tinfo.tm_mon + 1, tinfo.tm_mday, weekdayZh(tinfo.tm_wday));
  } else if (ctx.apMode) {
    snprintf(dateBuf, sizeof(dateBuf), "请连热点 %s", ctx.ip.c_str());
  } else {
    snprintf(dateBuf, sizeof(dateBuf), "等待网络对时...");
  }
  u.setCursor(10, 95);
  u.print(dateBuf);

  // Bottom badges (todo / pomodoro / IP when AP)
  int bx = 10;
  if (ctx.apMode) {
    char apBuf[28];
    snprintf(apBuf, sizeof(apBuf), "AP:EinkOrnament-Setup");
    u.setCursor(bx, 117);
    u.print(apBuf);
  } else {
    int undone = 0;
    for (const auto& t : ctx.todos) if (!t.done) undone++;
    char b1[20];
    if (undone > 0) {
      snprintf(b1, sizeof(b1), "待办 %d", undone);
      drawPill(c, u, bx, 105, b1, 5, 16);
      bx += u.getUTF8Width(b1) + 14;
    }
    if (ctx.pomo.completedToday > 0) {
      snprintf(b1, sizeof(b1), "番茄 %u", ctx.pomo.completedToday);
      c.drawRoundRect(bx, 105, u.getUTF8Width(b1) + 10, 16, 3, 1);
      u.setCursor(bx + 5, 118);
      u.print(b1);
    } else if (undone == 0) {
      u.setCursor(bx, 118);
      String motto = ctx.cfg.deskMotto;
      while (motto.length() > 3 && u.getUTF8Width(motto.c_str()) > 154) {
        size_t len = motto.length() - 1;
        while (len > 0 && (static_cast<uint8_t>(motto[len]) & 0xC0) == 0x80) len--;
        motto = motto.substring(0, len);
      }
      u.print(motto.c_str());
    }
  }

  // Right Weather & Indoor Card (x=176..291, y=23..123)
  c.drawRoundRect(176, 23, 115, 100, 6, 1);

  // Upper: Outdoor Weather
  if (ctx.weather.valid) {
    c.drawBitmap(181, 25, weatherIcon28(ctx.weather.kind), 28, 28, 1);
    setFontT(u, u8g2_font_helvB18_tf);
    char wt[12];
    snprintf(wt, sizeof(wt), "%.0f°", ctx.weather.tempC);
    u.setCursor(214, 44);
    u.print(wt);

    setFontT(u, u8g2_font_helvB10_tf);
    char mm[16];
    snprintf(mm, sizeof(mm), "%.0f~%.0f°", ctx.weather.tempMinC, ctx.weather.tempMaxC);
    u.setCursor(214, 57);
    u.print(mm);

    setFontT(u, u8g2_font_wqy14_t_gb2312);
    char wline[32];
    snprintf(wline, sizeof(wline), "%s %s", ctx.cfg.cityName.c_str(), ctx.weather.label.c_str());
    u.setCursor(183, 72);
    u.print(wline);
  } else {
    c.drawBitmap(181, 26, ICON_CLOUD_28, 28, 28, 1);
    setFontT(u, u8g2_font_wqy14_t_gb2312);
    u.setCursor(214, 43);
    u.print(ctx.cfg.cityName.c_str());
    u.setCursor(214, 61);
    u.print(ctx.wifiConnected ? "获取中..." : "待联网");
  }

  // Card divider
  c.drawFastHLine(182, 78, 103, 1);

  // Lower: Indoor AHT20 Temp & Humidity
  c.drawBitmap(182, 83, ICON_THERMO_12, 12, 12, 1);
  c.drawBitmap(182, 103, ICON_DROP_12, 12, 12, 1);
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  if (ctx.hw.ahtReady && !isnan(ctx.hw.indoorTempC)) {
    char ti[16], hi[16];
    snprintf(ti, sizeof(ti), "%.1f°C", ctx.hw.indoorTempC);
    snprintf(hi, sizeof(hi), "%.0f%%", ctx.hw.indoorHum);
    u.setCursor(197, 94);
    u.print(ti);
    u.setCursor(197, 114);
    u.print(hi);

    const char* comf = "舒适";
    if (ctx.hw.indoorHum < 35.0f) comf = "干燥";
    else if (ctx.hw.indoorHum > 68.0f) comf = "偏潮";
    else if (ctx.hw.indoorTempC < 18.0f) comf = "偏凉";
    else if (ctx.hw.indoorTempC > 28.0f) comf = "偏热";
    drawPill(c, u, 248, 99, comf, 5, 16);
  } else {
    u.setCursor(198, 94);
    u.print("室内 --.-°C");
    u.setCursor(198, 114);
    u.print("湿度 --%");
  }
}

void renderMinimal(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  // Clean single header line
  struct tm tinfo;
  bool tValid = false;
  char tBuf[10];
  formatTime(ctx.cfg, tBuf, sizeof(tBuf), tinfo, tValid);

  setFontT(u, u8g2_font_wqy14_t_gb2312);
  drawPill(c, u, 6, 3, ctx.cfg.deskBadge.isEmpty() ? "DESK STUDIO" : ctx.cfg.deskBadge.c_str(), 5, 15);
  int badgeEnd = 6 + u.getUTF8Width(ctx.cfg.deskBadge.isEmpty() ? "DESK STUDIO" : ctx.cfg.deskBadge.c_str()) + 16;

  char midInfo[24];
  if (tValid) {
    snprintf(midInfo, sizeof(midInfo), "%02d/%02d %s", tinfo.tm_mon + 1, tinfo.tm_mday, weekdayZh(tinfo.tm_wday));
    if (badgeEnd + u.getUTF8Width(midInfo) < 188) {
      u.setCursor(badgeEnd, 15);
      u.print(midInfo);
    }
  }

  if (ctx.hw.ahtReady && !isnan(ctx.hw.indoorTempC)) {
    char rightInfo[24];
    snprintf(rightInfo, sizeof(rightInfo), "%.1f°C %.0f%%", ctx.hw.indoorTempC, ctx.hw.indoorHum);
    int rw = u.getUTF8Width(rightInfo);
    u.setCursor(262 - rw, 15);
    u.print(rightInfo);
  }

  // Mini battery
  c.drawRect(268, 5, 20, 10, 1);
  c.fillRect(288, 8, 2, 4, 1);
  int fillW = (ctx.hw.batPct * 16 + 50) / 100;
  if (ctx.hw.usbPlugged && ctx.hw.charging) fillW = 16;
  if (fillW > 0) c.fillRect(270, 7, fillW, 6, 1);
  c.drawFastHLine(6, 21, SCREEN_W - 12, 1);

  // Huge centered clock
  setFontT(u, u8g2_font_logisoso50_tn);
  int tw = u.getUTF8Width(tBuf);
  u.setCursor((SCREEN_W - tw) / 2, 76);
  u.print(tBuf);

  // Bottom Desk Motto Sign (sleek framed card with left accent bar)
  c.drawRoundRect(12, 91, SCREEN_W - 24, 29, 6, 1);
  c.fillRoundRect(12, 91, 8, 29, 3, 1);
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  u.setForegroundColor(1);
  int mw = u.getUTF8Width(ctx.cfg.deskMotto.c_str());
  int mx = 14 + (SCREEN_W - 30 - mw) / 2;
  if (mx < 26) mx = 26;
  u.setCursor(mx, 111);
  u.print(ctx.cfg.deskMotto.c_str());
}

void renderPomodoro(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  drawStatusBar(c, u, ctx);

  uint32_t sec = ctx.pomo.remainSec;
  char pBuf[16];
  snprintf(pBuf, sizeof(pBuf), "%02lu:%02lu",
           static_cast<unsigned long>(sec / 60),
           static_cast<unsigned long>(sec % 60));

  setFontT(u, u8g2_font_logisoso42_tn);
  int tw = u.getUTF8Width(pBuf);
  u.setCursor(10 + (156 - tw) / 2, 70);
  u.print(pBuf);

  // Progress bar
  c.drawRoundRect(12, 82, 154, 14, 3, 1);
  if (ctx.pomo.totalSec > 0) {
    uint32_t elapsed = (ctx.pomo.totalSec > sec) ? (ctx.pomo.totalSec - sec) : 0;
    int pw = static_cast<int>((elapsed * 148UL) / ctx.pomo.totalSec);
    if (pw > 0) c.fillRoundRect(15, 85, pw, 8, 2, 1);
  }

  setFontT(u, u8g2_font_wqy14_t_gb2312);
  u.setCursor(12, 116);
  u.print("中键启停 · 长按进菜单");

  // Right status card
  c.drawRoundRect(176, 24, 115, 98, 6, 1);
  const char* ph = "准备就绪";
  if (ctx.pomo.phase == PomoPhase::FOCUS) ph = "专注中";
  else if (ctx.pomo.phase == PomoPhase::BREAK) ph = "休息中";
  else if (ctx.pomo.phase == PomoPhase::PAUSED) ph = "已暂停";

  int phW = u.getUTF8Width(ph) + 12;
  drawPill(c, u, 176 + (115 - phW) / 2, 31, ph, 6, 18);

  char line1[32], line2[32];
  snprintf(line1, sizeof(line1), "专注:%um 休:%um", ctx.pomo.focusMinutes, ctx.pomo.breakMinutes);
  snprintf(line2, sizeof(line2), "今日完成: %u 个", ctx.pomo.completedToday);
  u.setCursor(184, 72);
  u.print(line1);
  u.setCursor(184, 94);
  u.print(line2);

  if (ctx.hw.ahtReady && !isnan(ctx.hw.indoorTempC)) {
    char env[20];
    snprintf(env, sizeof(env), "室内 %.1f° %.0f%%", ctx.hw.indoorTempC, ctx.hw.indoorHum);
    u.setCursor(184, 114);
    u.print(env);
  }
}

void renderTodos(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  drawStatusBar(c, u, ctx);
  setFontT(u, u8g2_font_wqy14_t_gb2312);

  if (ctx.todos.empty()) {
    c.drawRoundRect(16, 36, SCREEN_W - 32, 68, 6, 1);
    u.setCursor(44, 65);
    u.print("暂无待办事项");
    u.setCursor(44, 88);
    u.print("请在网页控制台添加待办任务");
    return;
  }

  constexpr int ROWS = 4;
  int total = static_cast<int>(ctx.todos.size());
  int cursor = constrain(ctx.todoCursor, 0, total - 1);
  int start = 0;
  if (cursor >= ROWS) start = cursor - (ROWS - 1);

  for (int slot = 0; slot < ROWS && (start + slot) < total; slot++) {
    int idx = start + slot;
    const auto& item = ctx.todos[idx];
    int ry = 24 + slot * 25;
    bool sel = (idx == cursor);

    if (sel) {
      c.fillRoundRect(6, ry, SCREEN_W - 18, 22, 4, 1);
      u.setForegroundColor(0);
    } else {
      c.drawFastHLine(10, ry + 22, SCREEN_W - 26, 1);
      u.setForegroundColor(1);
    }

    int fg = sel ? 0 : 1;
    // Checkbox 11x11
    c.drawRect(13, ry + 5, 11, 11, fg);
    if (item.done) {
      c.drawLine(15, ry + 10, 17, ry + 13, fg);
      c.drawLine(17, ry + 13, 22, ry + 7, fg);
    }

    u.setCursor(30, ry + 16);
    u.print(item.text.c_str());
    if (item.done) {
      int tw = u.getUTF8Width(item.text.c_str());
      if (tw > SCREEN_W - 54) tw = SCREEN_W - 54;
      c.drawFastHLine(30, ry + 11, tw, fg);
    }
  }
  u.setForegroundColor(1);

  // Scrollbar if needed
  if (total > ROWS) {
    c.drawRect(SCREEN_W - 8, 25, 4, 96, 1);
    int barH = (94 * ROWS) / total;
    if (barH < 12) barH = 12;
    int barY = 26 + ((94 - barH) * start) / (total - ROWS);
    c.fillRect(SCREEN_W - 7, barY, 2, barH, 1);
  }
}

void renderFrame(HalBoard& hal, const UiContext& ctx) {
  auto& c = hal.canvas();
  auto& u = hal.u8g2();
  uint8_t* buf = c.getBuffer();

  if (ctx.hw.sdMounted && !ctx.hw.sdImages.empty()) {
    int idx = constrain(ctx.hw.sdImageIndex, 0, static_cast<int>(ctx.hw.sdImages.size()) - 1);
    if (hal.loadSdBmpToBuffer(ctx.hw.sdImages[idx], buf, SCREEN_BYTES)) {
      return;
    }
  }
  if (ctx.hw.hasCustomImage && hal.loadCustomImageToBuffer(buf, SCREEN_BYTES)) {
    return;
  }

  drawStatusBar(c, u, ctx);
  c.drawRoundRect(12, 26, SCREEN_W - 24, 92, 6, 1);
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  u.setCursor(24, 52);
  u.print("相框暂无图片");
  u.setCursor(24, 74);
  u.print("1. 网页控制台可直接上传图片抖动推送");
  u.setCursor(24, 96);
  u.print("2. 或在 TF 卡根目录放置 296x128 BMP");
}

void renderWoodfish(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  drawStatusBar(c, u, ctx);

  // Left Card: Woodfish
  c.drawRoundRect(6, 23, 134, 100, 6, 1);
  c.drawBitmap(54, 30, ICON_WOODFISH_36x32, 36, 32, 1);
  setFontT(u, u8g2_font_wqy14_t_gb2312);

  if (ctx.woodfishRipple) {
    c.drawCircle(72, 46, 22, 1);
    drawPill(c, u, 96, 27, "+1", 4, 15);
  }

  char meritBuf[28];
  snprintf(meritBuf, sizeof(meritBuf), "功德: %lu", static_cast<unsigned long>(ctx.cfg.meritCount));
  int mw = u.getUTF8Width(meritBuf);
  u.setCursor(6 + (134 - mw) / 2, 86);
  u.print(meritBuf);

  const char* tip = "按中键敲击";
  u.setCursor(6 + (134 - u.getUTF8Width(tip)) / 2, 110);
  u.print(tip);

  // Right Card: Alarms & Chime
  c.drawRoundRect(146, 23, 144, 100, 6, 1);
  u.setCursor(154, 41);
  u.print("闹钟");
  drawPill(c, u, 212, 27, ctx.cfg.hourlyChime ? "整点:开" : "整点:关", 4, 16);
  c.drawFastHLine(152, 47, 132, 1);

  for (size_t i = 0; i < ctx.alarms.size() && i < 3; i++) {
    const auto& a = ctx.alarms[i];
    char ab[32];
    snprintf(ab, sizeof(ab), "%s %02u:%02u %s",
             a.enabled ? "[开]" : "[关]", a.hour, a.minute, a.label.c_str());
    u.setCursor(154, 65 + static_cast<int>(i) * 19);
    u.print(ab);
  }
}

void renderDiag(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  drawStatusBar(c, u, ctx);
  setFontT(u, u8g2_font_wqy14_t_gb2312);

  char line[40];
  // Left col
  if (ctx.hw.ahtReady && !isnan(ctx.hw.indoorTempC)) {
    snprintf(line, sizeof(line), "AHT20: %.1fC %.0f%%", ctx.hw.indoorTempC, ctx.hw.indoorHum);
  } else {
    snprintf(line, sizeof(line), "AHT20: 未检测到");
  }
  u.setCursor(8, 38);
  u.print(line);

  if (ctx.hw.usbPlugged) {
    snprintf(line, sizeof(line), "供电: USB (%.2fV)", ctx.hw.batMv / 1000.0f);
  } else {
    snprintf(line, sizeof(line), "电池: %.2fV (%u%%)", ctx.hw.batMv / 1000.0f, ctx.hw.batPct);
  }
  u.setCursor(8, 59);
  u.print(line);

  const char* pwrState = ctx.hw.usbPlugged
                           ? (ctx.hw.charging ? "USB 充电中" : "USB供电")
                           : (ctx.hw.charging ? "电池充电" : "电池供电");
  snprintf(line, sizeof(line), "状态: %s", pwrState);
  u.setCursor(8, 80);
  u.print(line);

  snprintf(line, sizeof(line), "拨轮: %d/%d/%d  %s",
           ctx.hw.key1Raw ? 1 : 0,
           ctx.hw.key2Raw ? 1 : 0,
           ctx.hw.key3Raw ? 1 : 0,
           ctx.hw.keysActiveLow ? "低有效" : "高有效");
  u.setCursor(8, 101);
  u.print(line);

  if (ctx.hw.sdMounted) {
    snprintf(line, sizeof(line), "TF卡: %lluMB (%u图)",
             ctx.hw.sdSizeMb, static_cast<unsigned>(ctx.hw.sdImages.size()));
  } else {
    snprintf(line, sizeof(line), "TF卡: 未挂载");
  }
  u.setCursor(8, 121);
  u.print(line);

  // Divider
  c.drawFastVLine(152, 24, 98, 1);

  // Right col
  if (ctx.apMode) {
    snprintf(line, sizeof(line), "热点: AP配网中");
  } else if (ctx.wifiConnected) {
    snprintf(line, sizeof(line), "WiFi: %ddBm", ctx.rssi);
  } else {
    snprintf(line, sizeof(line), "WiFi: 未连接");
  }
  u.setCursor(160, 38);
  u.print(line);

  snprintf(line, sizeof(line), "IP: %s", ctx.ip.c_str());
  u.setCursor(160, 59);
  u.print(line);

  snprintf(line, sizeof(line), "内存: %uKB", static_cast<unsigned>(ESP.getFreeHeap() / 1024));
  u.setCursor(160, 80);
  u.print(line);

  snprintf(line, sizeof(line), "运行: %lus", static_cast<unsigned long>(millis() / 1000));
  u.setCursor(160, 101);
  u.print(line);

  u.setCursor(160, 121);
  u.print("中键:全刷  长按:菜单");
}

void renderQuickMenu(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const UiContext& ctx) {
  static const char* kItems[QUICK_MENU_ITEMS] = {
      "屏幕旋转 180°",
      "切换黑白主题",
      "蜂鸣器开关",
      "立即全刷去残影",
      "同步时间与天气",
      "开启配网 AP 热点",
      "退出快捷菜单",
  };

  int mx = 40, my = 12, mw = 216, mh = 104;
  // Shadow + white card + border
  c.fillRoundRect(mx + 3, my + 3, mw, mh, 6, 1);
  c.fillRoundRect(mx, my, mw, mh, 6, 0);
  c.drawRoundRect(mx, my, mw, mh, 6, 1);

  // Header
  c.fillRoundRect(mx, my, mw, 19, 6, 1);
  c.fillRect(mx, my + 12, mw, 7, 1);
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  u.setForegroundColor(0);
  u.setCursor(mx + 10, my + 15);
  u.print("快捷菜单 (中键确定)");
  u.setForegroundColor(1);

  constexpr int VIS = 4;
  int cur = constrain(ctx.menuCursor, 0, QUICK_MENU_ITEMS - 1);
  int start = (cur >= VIS) ? (cur - VIS + 1) : 0;

  for (int s = 0; s < VIS && (start + s) < QUICK_MENU_ITEMS; s++) {
    int idx = start + s;
    int ry = my + 22 + s * 20;
    bool sel = (idx == cur);
    if (sel) {
      c.fillRoundRect(mx + 6, ry, mw - 12, 18, 3, 1);
      u.setForegroundColor(0);
    } else {
      u.setForegroundColor(1);
    }

    char label[44];
    if (idx == 0) {
      snprintf(label, sizeof(label), "屏幕旋转 180°: %s", ctx.cfg.rotate180 ? "倒置" : "正向");
    } else if (idx == 1) {
      snprintf(label, sizeof(label), "主题: %s", ctx.cfg.invertTheme ? "黑底白字" : "白底黑字");
    } else if (idx == 2) {
      snprintf(label, sizeof(label), "蜂鸣器: %s", ctx.cfg.buzzerEnabled ? "开启" : "静音");
    } else {
      snprintf(label, sizeof(label), "%s", kItems[idx]);
    }
    u.setCursor(mx + 14, ry + 14);
    u.print(label);
  }
  u.setForegroundColor(1);
}

void renderToast(GFXcanvas1& c, U8G2_FOR_ADAFRUIT_GFX& u, const String& msg) {
  setFontT(u, u8g2_font_wqy14_t_gb2312);
  int tw = u.getUTF8Width(msg.c_str()) + 18;
  if (tw > SCREEN_W - 20) tw = SCREEN_W - 20;
  int tx = (SCREEN_W - tw) / 2;
  int ty = SCREEN_H - 28;
  c.fillRoundRect(tx + 2, ty + 2, tw, 22, 5, 1);
  c.fillRoundRect(tx, ty, tw, 22, 5, 0);
  c.drawRoundRect(tx, ty, tw, 22, 5, 1);
  u.setForegroundColor(1);
  u.setCursor(tx + 9, ty + 16);
  u.print(msg.c_str());
}
} // namespace

void renderScreen(HalBoard& hal, const UiContext& ctx) {
  auto& c = hal.canvas();
  auto& u = hal.u8g2();
  c.fillScreen(0);
  u.setFontMode(1);
  u.setForegroundColor(1);
  u.setBackgroundColor(0);

  switch (ctx.cfg.page) {
    case PageId::DASHBOARD: renderDashboard(c, u, ctx); break;
    case PageId::MINIMAL:   renderMinimal(c, u, ctx);   break;
    case PageId::POMODORO:  renderPomodoro(c, u, ctx);  break;
    case PageId::TODOS:     renderTodos(c, u, ctx);     break;
    case PageId::FRAME:     renderFrame(hal, ctx);      break;
    case PageId::WOODFISH:  renderWoodfish(c, u, ctx);  break;
    case PageId::DIAG:      renderDiag(c, u, ctx);      break;
    default:                renderDashboard(c, u, ctx); break;
  }

  if (ctx.menuOpen) {
    renderQuickMenu(c, u, ctx);
  } else if (!ctx.toastMsg.isEmpty() && millis() < ctx.toastUntilMs) {
    renderToast(c, u, ctx.toastMsg);
  }
}
