// Build-time pin-map drift check: every constant in main/pin_config.h must
// equal Seeed's official value. A mismatch fails this translation unit.

#include <pin_reference.h>

#include "pin_config.h"

#define SAME(n, r) static_assert((n) == ref::r, #n " differs from the official pin map")

SAME(PIN_POWER_BTN, power_btn);
SAME(PIN_POWER_HOLD, power_hold);
SAME(PIN_POWER_LOCK, power_lock);
SAME(PIN_EXTERNAL_POWER, external_power);
SAME(PIN_BAT_CHG_EN, bat_chg_en);
SAME(PIN_CHARGE_STATE, charge_state);

SAME(PIN_SENSOR_SCL, sensor_scl);
SAME(PIN_SENSOR_SDA, sensor_sda);

SAME(PIN_BFG_INT, bfg_int);
SAME(PIN_BTN_UP, btn_up);
SAME(PIN_BTN_DOWN, btn_down);
SAME(PIN_BUZZER, buzzer);

SAME(PIN_MIC_CLK, mic_clk);
SAME(PIN_MIC_DATA, mic_data);
SAME(PIN_MIC_EN, mic_en);

SAME(PIN_TOUCH_SCL, touch_scl);
SAME(PIN_TOUCH_SDA, touch_sda);
SAME(PIN_TOUCH_EN, touch_en);
SAME(PIN_TOUCH_INT, touch_int);
SAME(PIN_TOUCH_RST, touch_rst);

SAME(PIN_EPD_MOSI, epd_mosi);
SAME(PIN_EPD_CLK, epd_clk);
SAME(PIN_EPD_MISO, epd_miso);
SAME(PIN_EPD_CS, epd_cs);
SAME(PIN_EPD_DC, epd_dc);
SAME(PIN_EPD_RST, epd_rst);
SAME(PIN_EPD_BUSY, epd_busy);
SAME(PIN_EPD_EN, epd_en);

SAME(PIN_SD_CS, sd_cs);
SAME(PIN_SD_DETECT, sd_detect);
SAME(PIN_SD_EN, sd_en);

SAME(BQ27220_I2C_ADDR, bq27220_addr);
SAME(PCF8563_I2C_ADDR, pcf8563_addr);
SAME(SHT40_I2C_ADDR, sht40_addr);
SAME(LSM6DS3_I2C_ADDR, lsm6ds3_addr);

static_assert(PIN_BTN_OK == PIN_POWER_BTN, "BTN_OK must alias the power button");

int main() { return 0; }
