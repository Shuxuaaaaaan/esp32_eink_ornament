#pragma once

#include <Adafruit_AHTX0.h>
#include <Adafruit_GFX.h>
#include <GxEPD2_BW.h>
#include <SPI.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <Wire.h>

#include "app_types.h"
#include "board_pins.h"

enum class DialEvent : uint8_t {
  NONE = 0,
  UP_SHORT,
  DOWN_SHORT,
  OK_SHORT,
  OK_LONG
};

enum class SoundPreset : uint8_t {
  CLICK = 0,
  CONFIRM,
  WOODFISH,
  CHIME,
  ALARM
};

class HalBoard {
public:
  bool begin(bool rotate180);
  void update(bool allowSound);

  // Display & offscreen canvas (296x128 landscape)
  GFXcanvas1& canvas() { return canvas_; }
  U8G2_FOR_ADAFRUIT_GFX& u8g2() { return u8g2_; }
  void setRotation180(bool rot180);
  void flushScreen(bool partial, bool invertTheme, uint8_t fullEvery);
  void forceFullRefresh(bool invertTheme);
  uint16_t partialCount() const { return partialCounter_; }

  // Input & Buzzer
  DialEvent pollDial();
  void playSound(SoundPreset preset, bool allowSound);
  void stopSound();

  // Sensors & Power
  void readSensorsNow();
  void readPowerNow();

  // SD Card & Image helpers
  bool mountSdAndScan();
  void unmountSd();
  bool loadSdBmpToBuffer(const String& path, uint8_t* outBuf, size_t bufLen);
  bool loadCustomImageToBuffer(uint8_t* outBuf, size_t bufLen);
  bool saveCustomImageBuffer(const uint8_t* buf, size_t len);

  const HardwareState& state() const { return hw_; }
  HardwareState& mutableState() { return hw_; }

private:
  struct ToneStep {
    uint16_t freq;
    uint16_t durationMs;
  };

  SPIClass epdSpi_{VSPI};
  SPIClass sdSpi_{HSPI};
  GxEPD2_BW<GxEPD2_290, GxEPD2_290::HEIGHT> display_{
      GxEPD2_290(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY)};
  GFXcanvas1 canvas_{SCREEN_W, SCREEN_H};
  U8G2_FOR_ADAFRUIT_GFX u8g2_;
  Adafruit_AHTX0 aht_;

  HardwareState hw_;
  uint16_t partialCounter_ = 0;
  bool firstDisplayDone_ = false;
  bool rot180_ = false;

  // Debounce & repeat state
  bool k1Prev_ = false, k2Prev_ = false, k3Prev_ = false;
  uint32_t k1PressMs_ = 0, k2PressMs_ = 0, k3PressMs_ = 0;
  uint32_t k1RepeatMs_ = 0, k3RepeatMs_ = 0;
  bool k2LongHandled_ = false;
  uint32_t lastKeySampleMs_ = 0;

  // Sensor polling
  uint32_t lastSensorMs_ = 0;
  uint32_t lastPowerMs_ = 0;

  // Non-blocking buzzer queue
  static constexpr size_t MAX_TONE_STEPS = 10;
  ToneStep toneQueue_[MAX_TONE_STEPS]{};
  size_t toneCount_ = 0;
  size_t toneIdx_ = 0;
  uint32_t toneStepStartMs_ = 0;
  bool buzzerPlaying_ = false;

  void updateBuzzer();
  void setBuzzerTone(uint16_t freq);
  bool readKeyPressed(int pin) const;
};
