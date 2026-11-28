#include "hal_board.h"

#include <LittleFS.h>
#include <SD.h>

namespace {
constexpr uint32_t KEY_DEBOUNCE_MS = 25;
constexpr uint32_t KEY_LONG_MS = 650;
constexpr uint32_t KEY_REPEAT_DELAY_MS = 450;
constexpr uint32_t KEY_REPEAT_RATE_MS = 180;
} // namespace

bool HalBoard::begin(bool rotate180) {
  rot180_ = rotate180;

  // Buttons (PCB has hardware pull-up/down resistors; GPIO34-39 are input-only)
  pinMode(PIN_KEY_UP, INPUT);
  pinMode(PIN_KEY_OK, INPUT);
  pinMode(PIN_KEY_DOWN, INPUT);
  delay(5);
  int idleSum = digitalRead(PIN_KEY_UP) + digitalRead(PIN_KEY_OK) + digitalRead(PIN_KEY_DOWN);
  hw_.keysActiveLow = (idleSum >= 2);
  Serial.printf("[HAL] Dial active_%s (idle sum=%d)\n",
                hw_.keysActiveLow ? "LOW" : "HIGH", idleSum);

  // SD power off by default (active LOW)
  pinMode(PIN_SD_PWR, OUTPUT);
  digitalWrite(PIN_SD_PWR, HIGH);
  pinMode(PIN_SD_DET, INPUT_PULLUP);

  // Power & Charging
  pinMode(PIN_CHG_STAT, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);

  // Buzzer (Arduino-ESP32 v3.x LEDC API)
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  ledcAttach(PIN_BUZZER, 2000, 10);
  ledcWriteTone(PIN_BUZZER, 0);

  // I2C & AHT20
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  hw_.ahtReady = aht_.begin(&Wire);
  Serial.printf("[HAL] AHT20 %s\n", hw_.ahtReady ? "OK (0x38)" : "not found");

  // LittleFS custom image check
  hw_.hasCustomImage = LittleFS.exists("/custom.bin");

  // E-Paper Display (VSPI)
  epdSpi_.begin(PIN_EPD_SCK, PIN_EPD_MISO, PIN_EPD_MOSI, PIN_EPD_CS);
  display_.init(115200, true, 10, false, epdSpi_, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  display_.setRotation(rot180_ ? 3 : 1);

  u8g2_.begin(canvas_);
  u8g2_.setFontMode(1);
  u8g2_.setForegroundColor(1);
  u8g2_.setBackgroundColor(0);

  readSensorsNow();
  readPowerNow();
  return true;
}

void HalBoard::setRotation180(bool rot180) {
  rot180_ = rot180;
  display_.setRotation(rot180_ ? 3 : 1);
}

void HalBoard::flushScreen(bool partial, bool invertTheme, uint8_t fullEvery) {
  bool doFull = !firstDisplayDone_ || !partial;
  if (!doFull && fullEvery > 0 && partialCounter_ >= fullEvery) {
    doFull = true;
  }

  uint16_t fg = invertTheme ? GxEPD_WHITE : GxEPD_BLACK;
  uint16_t bg = invertTheme ? GxEPD_BLACK : GxEPD_WHITE;

  display_.setFullWindow();
  display_.fillScreen(bg);
  display_.drawBitmap(0, 0, canvas_.getBuffer(), SCREEN_W, SCREEN_H, fg, bg);

  if (doFull) {
    display_.display(false);
    partialCounter_ = 0;
    firstDisplayDone_ = true;
  } else {
    display_.display(true);
    display_.powerOff();
    partialCounter_++;
  }
}

void HalBoard::forceFullRefresh(bool invertTheme) {
  flushScreen(false, invertTheme, 0);
}

bool HalBoard::readKeyPressed(int pin) const {
  int val = digitalRead(pin);
  return hw_.keysActiveLow ? (val == LOW) : (val == HIGH);
}

DialEvent HalBoard::pollDial() {
  uint32_t now = millis();
  if (now - lastKeySampleMs_ < KEY_DEBOUNCE_MS) {
    return DialEvent::NONE;
  }
  lastKeySampleMs_ = now;

  bool k1 = readKeyPressed(PIN_KEY_UP);
  bool k2 = readKeyPressed(PIN_KEY_OK);
  bool k3 = readKeyPressed(PIN_KEY_DOWN);

  hw_.key1Raw = k1;
  hw_.key2Raw = k2;
  hw_.key3Raw = k3;

  DialEvent ev = DialEvent::NONE;

  // K1 (UP)
  if (k1 && !k1Prev_) {
    k1PressMs_ = now;
    k1RepeatMs_ = now;
    ev = DialEvent::UP_SHORT;
  } else if (k1 && k1Prev_) {
    if (now - k1PressMs_ >= KEY_REPEAT_DELAY_MS && now - k1RepeatMs_ >= KEY_REPEAT_RATE_MS) {
      k1RepeatMs_ = now;
      ev = DialEvent::UP_SHORT;
    }
  }

  // K3 (DOWN)
  if (ev == DialEvent::NONE) {
    if (k3 && !k3Prev_) {
      k3PressMs_ = now;
      k3RepeatMs_ = now;
      ev = DialEvent::DOWN_SHORT;
    } else if (k3 && k3Prev_) {
      if (now - k3PressMs_ >= KEY_REPEAT_DELAY_MS && now - k3RepeatMs_ >= KEY_REPEAT_RATE_MS) {
        k3RepeatMs_ = now;
        ev = DialEvent::DOWN_SHORT;
      }
    }
  }

  // K2 (OK: short on release, long on hold >= 650ms)
  if (k2 && !k2Prev_) {
    k2PressMs_ = now;
    k2LongHandled_ = false;
  } else if (k2 && k2Prev_) {
    if (!k2LongHandled_ && (now - k2PressMs_ >= KEY_LONG_MS)) {
      k2LongHandled_ = true;
      if (ev == DialEvent::NONE) ev = DialEvent::OK_LONG;
    }
  } else if (!k2 && k2Prev_) {
    if (!k2LongHandled_ && (now - k2PressMs_ >= KEY_DEBOUNCE_MS)) {
      if (ev == DialEvent::NONE) ev = DialEvent::OK_SHORT;
    }
  }

  k1Prev_ = k1;
  k2Prev_ = k2;
  k3Prev_ = k3;
  return ev;
}

void HalBoard::playSound(SoundPreset preset, bool allowSound) {
  if (!allowSound) return;

  toneCount_ = 0;
  toneIdx_ = 0;

  switch (preset) {
    case SoundPreset::CLICK:
      toneQueue_[toneCount_++] = {2200, 8};
      break;
    case SoundPreset::CONFIRM:
      toneQueue_[toneCount_++] = {1568, 22};
      toneQueue_[toneCount_++] = {2093, 28};
      break;
    case SoundPreset::WOODFISH:
      toneQueue_[toneCount_++] = {420, 20};
      toneQueue_[toneCount_++] = {260, 32};
      break;
    case SoundPreset::CHIME:
      toneQueue_[toneCount_++] = {1319, 55};
      toneQueue_[toneCount_++] = {0, 25};
      toneQueue_[toneCount_++] = {1760, 85};
      break;
    case SoundPreset::ALARM:
      toneQueue_[toneCount_++] = {1568, 80};
      toneQueue_[toneCount_++] = {0, 45};
      toneQueue_[toneCount_++] = {2093, 100};
      toneQueue_[toneCount_++] = {0, 65};
      toneQueue_[toneCount_++] = {1568, 80};
      toneQueue_[toneCount_++] = {0, 45};
      toneQueue_[toneCount_++] = {2093, 140};
      break;
  }

  if (toneCount_ > 0) {
    buzzerPlaying_ = true;
    toneStepStartMs_ = millis();
    setBuzzerTone(toneQueue_[0].freq);
  }
}

void HalBoard::setBuzzerTone(uint16_t freq) {
  if (freq == 0) {
    ledcWrite(PIN_BUZZER, 0);
  } else {
    ledcChangeFrequency(PIN_BUZZER, freq, 10);
    // Use low ~2.7% duty cycle (28/1023) to avoid harsh loud shriek from MLT-8530
    ledcWrite(PIN_BUZZER, 28);
  }
}

void HalBoard::stopSound() {
  buzzerPlaying_ = false;
  toneCount_ = 0;
  toneIdx_ = 0;
  ledcWrite(PIN_BUZZER, 0);
}

void HalBoard::updateBuzzer() {
  if (!buzzerPlaying_) return;
  uint32_t now = millis();
  if (now - toneStepStartMs_ >= toneQueue_[toneIdx_].durationMs) {
    toneIdx_++;
    if (toneIdx_ >= toneCount_) {
      stopSound();
    } else {
      toneStepStartMs_ = now;
      setBuzzerTone(toneQueue_[toneIdx_].freq);
    }
  }
}

void HalBoard::readSensorsNow() {
  lastSensorMs_ = millis();
  if (!hw_.ahtReady) {
    hw_.ahtReady = aht_.begin(&Wire);
  }
  if (hw_.ahtReady) {
    sensors_event_t hum, temp;
    if (aht_.getEvent(&hum, &temp)) {
      hw_.indoorTempC = temp.temperature;
      hw_.indoorHum = hum.relative_humidity;
    }
  }
}

void HalBoard::readPowerNow() {
  lastPowerMs_ = millis();
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(PIN_BAT_ADC);
  }
  uint16_t raw = static_cast<uint16_t>(sum / 8);
  hw_.batRaw = raw;
  // Matches stock firmware formula: (raw * 7230) >> 12
  hw_.batMv = static_cast<uint16_t>((static_cast<uint32_t>(raw) * 7230UL) >> 12);
  hw_.usbPlugged = (hw_.batMv > 4400);
  hw_.charging = (digitalRead(PIN_CHG_STAT) == LOW);

  if (hw_.batMv >= 4180) {
    hw_.batPct = 100;
  } else if (hw_.batMv <= 3300) {
    hw_.batPct = 0;
  } else {
    hw_.batPct = static_cast<uint8_t>((hw_.batMv - 3300) * 100 / (4180 - 3300));
  }
}

void HalBoard::update(bool allowSound) {
  if (!allowSound && buzzerPlaying_) {
    stopSound();
  }
  updateBuzzer();

  uint32_t now = millis();
  if (now - lastSensorMs_ >= 10000UL) {
    readSensorsNow();
  }
  if (now - lastPowerMs_ >= 5000UL) {
    readPowerNow();
  }
}

bool HalBoard::mountSdAndScan() {
  unmountSd();
  digitalWrite(PIN_SD_PWR, LOW);
  delay(40);
  sdSpi_.begin(PIN_SD_SCLK, PIN_SD_MISO, PIN_SD_MOSI, -1);

  if (!SD.begin(PIN_SD_CS, sdSpi_, 4000000)) {
    digitalWrite(PIN_SD_PWR, HIGH);
    hw_.sdMounted = false;
    hw_.sdSizeMb = 0;
    hw_.sdImages.clear();
    return false;
  }

  hw_.sdMounted = true;
  hw_.sdSizeMb = SD.cardSize() / (1024ULL * 1024ULL);
  hw_.sdImages.clear();

  auto scanDir = [&](const char* dirPath) {
    File dir = SD.open(dirPath);
    if (!dir || !dir.isDirectory()) return;
    File entry = dir.openNextFile();
    while (entry && hw_.sdImages.size() < 32) {
      if (!entry.isDirectory()) {
        String nm = entry.name();
        String low = nm;
        low.toLowerCase();
        if (low.endsWith(".bmp")) {
          if (!nm.startsWith("/")) {
            String p = String(dirPath);
            if (!p.endsWith("/")) p += "/";
            nm = p + nm;
          }
          hw_.sdImages.push_back(nm);
        }
      }
      entry.close();
      entry = dir.openNextFile();
    }
    dir.close();
  };

  scanDir("/");
  scanDir("/bmp");
  scanDir("/images");
  if (hw_.sdImageIndex >= static_cast<int>(hw_.sdImages.size())) {
    hw_.sdImageIndex = 0;
  }
  return true;
}

void HalBoard::unmountSd() {
  if (hw_.sdMounted) {
    SD.end();
    hw_.sdMounted = false;
  }
  digitalWrite(PIN_SD_PWR, HIGH);
}

bool HalBoard::loadSdBmpToBuffer(const String& path, uint8_t* outBuf, size_t bufLen) {
  if (!hw_.sdMounted || bufLen < SCREEN_BYTES) return false;
  File f = SD.open(path, FILE_READ);
  if (!f) return false;

  uint8_t hdr[54];
  if (f.read(hdr, 54) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
    f.close();
    return false;
  }

  uint32_t dataOff = hdr[10] | (hdr[11] << 8) | (hdr[12] << 16) | (hdr[13] << 24);
  int32_t w = static_cast<int32_t>(hdr[18] | (hdr[19] << 8) | (hdr[20] << 16) | (hdr[21] << 24));
  int32_t hSigned = static_cast<int32_t>(hdr[22] | (hdr[23] << 8) | (hdr[24] << 16) | (hdr[25] << 24));
  uint16_t bpp = hdr[28] | (hdr[29] << 8);
  uint32_t comp = hdr[30] | (hdr[31] << 8) | (hdr[32] << 16) | (hdr[33] << 24);

  if (comp != 0 || w <= 0 || hSigned == 0 || (bpp != 1 && bpp != 24)) {
    f.close();
    return false;
  }

  bool topDown = (hSigned < 0);
  int32_t h = topDown ? -hSigned : hSigned;
  bool invert1Bit = false;
  if (bpp == 1 && dataOff >= 62) {
    f.seek(54);
    uint8_t pal0[4];
    if (f.read(pal0, 4) == 4) {
      // If palette index 0 is white (high luma), bit 1 means ink
      uint16_t luma0 = (pal0[0] + pal0[1] + pal0[2]) / 3;
      invert1Bit = (luma0 > 127);
    }
  }

  memset(outBuf, 0, bufLen);
  uint32_t rowBytes = ((static_cast<uint32_t>(w) * bpp + 31) / 32) * 4;
  std::vector<uint8_t> rowBuf(rowBytes);

  int32_t ox = (static_cast<int32_t>(SCREEN_W) - w) / 2;
  int32_t oy = (static_cast<int32_t>(SCREEN_H) - h) / 2;

  for (int32_t r = 0; r < h; r++) {
    int32_t dy = topDown ? (oy + r) : (oy + (h - 1 - r));
    if (dy < 0 || dy >= static_cast<int32_t>(SCREEN_H)) continue;

    f.seek(dataOff + static_cast<uint32_t>(r) * rowBytes);
    if (f.read(rowBuf.data(), rowBytes) != rowBytes) break;

    for (int32_t x = 0; x < w; x++) {
      int32_t dx = ox + x;
      if (dx < 0 || dx >= static_cast<int32_t>(SCREEN_W)) continue;

      bool ink = false;
      if (bpp == 1) {
        bool bit = (rowBuf[x / 8] >> (7 - (x % 8))) & 1;
        ink = invert1Bit ? bit : !bit;
      } else {
        uint8_t b = rowBuf[x * 3];
        uint8_t g = rowBuf[x * 3 + 1];
        uint8_t red = rowBuf[x * 3 + 2];
        uint16_t lum = (static_cast<uint16_t>(red) * 30 + g * 59 + b * 11) / 100;
        ink = (lum < 128);
      }
      if (ink) {
        size_t idx = static_cast<size_t>(dy) * (SCREEN_W / 8) + static_cast<size_t>(dx / 8);
        outBuf[idx] |= (1 << (7 - (dx % 8)));
      }
    }
  }

  f.close();
  return true;
}

bool HalBoard::loadCustomImageToBuffer(uint8_t* outBuf, size_t bufLen) {
  if (bufLen < SCREEN_BYTES) return false;
  File f = LittleFS.open("/custom.bin", FILE_READ);
  if (!f || f.size() != SCREEN_BYTES) {
    if (f) f.close();
    hw_.hasCustomImage = false;
    return false;
  }
  size_t n = f.read(outBuf, SCREEN_BYTES);
  f.close();
  hw_.hasCustomImage = (n == SCREEN_BYTES);
  return hw_.hasCustomImage;
}

bool HalBoard::saveCustomImageBuffer(const uint8_t* buf, size_t len) {
  if (len != SCREEN_BYTES) return false;
  File f = LittleFS.open("/custom.bin", FILE_WRITE);
  if (!f) return false;
  size_t n = f.write(buf, SCREEN_BYTES);
  f.close();
  hw_.hasCustomImage = (n == SCREEN_BYTES);
  return hw_.hasCustomImage;
}
