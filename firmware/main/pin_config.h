#pragma once

// reTerminal Sticky pin map — hardware fact, mirrored from Seeed's official
// ESP-IDF example (OSHW-reTerminal-Sticky/examples/esp-idf/.../pin_config.h).

// Power
#define PIN_POWER_BTN 4
#define PIN_POWER_HOLD 45
#define PIN_POWER_LOCK 46
#define PIN_EXTERNAL_POWER 9
#define PIN_BAT_CHG_EN 39   // EN_BAT_CHGn, active low
#define PIN_CHARGE_STATE 40

// I2C1 - sensor bus (BQ27220 + RTC + SHT40 + IMU)
#define PIN_SENSOR_SCL 0
#define PIN_SENSOR_SDA 1

// BQ27220 fuel gauge
#define BQ27220_I2C_ADDR 0x55
#define PIN_BFG_INT 7

// PCF8563 RTC
#define PCF8563_I2C_ADDR 0x51

// Buttons
#define PIN_BTN_UP 5
#define PIN_BTN_DOWN 6
#define PIN_BTN_OK PIN_POWER_BTN

// Buzzer
#define PIN_BUZZER 48

// SHT40
#define SHT40_I2C_ADDR 0x44

// LSM6DS3TR-C IMU
#define LSM6DS3_I2C_ADDR 0x6A

// PDM microphone
#define PIN_MIC_CLK 19
#define PIN_MIC_DATA 20
#define PIN_MIC_EN 38

// I2C0 - touch (GT911)
#define PIN_TOUCH_SCL 2
#define PIN_TOUCH_SDA 3
#define PIN_TOUCH_EN 42
#define PIN_TOUCH_INT 21
#define PIN_TOUCH_RST 41

// E-paper SSD1677 / SSD2677 (auto-detected, SPI2)
#define PIN_EPD_MOSI 14
#define PIN_EPD_CLK 13
#define PIN_EPD_MISO 12
#define PIN_EPD_CS 15
#define PIN_EPD_DC 16
#define PIN_EPD_RST 17
#define PIN_EPD_BUSY 18
#define PIN_EPD_EN 47

// MicroSD (shares SPI2 signal lines with the panel)
#define PIN_SD_CS 8
#define PIN_SD_DETECT 11
#define PIN_SD_EN 10
