#pragma once

// Hardware pin mapping verified from PCB silkscreen + stock firmware disassembly
// Board: ESP32-WROOM-32 ("ESP32可编程墨水屏驱动板", ESP32-D0WD-V3, 4MB Flash)

// 2.9-inch E-Paper Display (24-pin FPC, GxEPD2_290 128x296)
constexpr int PIN_EPD_BUSY = 19;
constexpr int PIN_EPD_RST  = 18;
constexpr int PIN_EPD_DC   = 5;
constexpr int PIN_EPD_CS   = 17;
constexpr int PIN_EPD_SCK  = 16;
constexpr int PIN_EPD_MOSI = 4;
constexpr int PIN_EPD_MISO = -1;

// 3-Way Rotary Dial Switch (hardware pull-downs on PCB; GPIO34-39 are input-only)
// Note: Silkscreen order on PCB under dial is K1-K3-K2, where K3 (IO34) is physical Center click!
constexpr int PIN_KEY_UP   = 39; // K1 (Directional A)
constexpr int PIN_KEY_OK   = 34; // K3 (Physical Center Press / OK)
constexpr int PIN_KEY_DOWN = 35; // K2 (Directional B)

// I2C Sensor Bus (AHT20 @ 0x38 populated; DS3231MZ & BMP280 unpopulated)
constexpr int PIN_I2C_SDA = 23;
constexpr int PIN_I2C_SCL = 22;

// Passive/Active SMD Buzzer (MLT-8530)
constexpr int PIN_BUZZER      = 21;
constexpr int BUZZER_LEDC_CH  = 0;

// MicroSD / TF Card Slot (HSPI / custom SPI)
constexpr int PIN_SD_CS   = 14;
constexpr int PIN_SD_MOSI = 12;
constexpr int PIN_SD_SCLK = 13;
constexpr int PIN_SD_MISO = 15;
constexpr int PIN_SD_PWR  = 27; // Active LOW power enable
constexpr int PIN_SD_DET  = 2;  // INPUT_PULLUP (optional on PCB)

// Power / Battery ADC / Charger Status
constexpr int PIN_BAT_ADC  = 33; // ~1:1 resistor divider, stock formula: (raw * 7230) >> 12 mV
constexpr int PIN_CHG_STAT = 26; // INPUT, LOW = charging
