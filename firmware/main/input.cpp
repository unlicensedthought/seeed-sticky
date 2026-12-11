#include "input.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>

#include "bq27220.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gt911.h"
#include "pcf8563.h"
#include "pin_config.h"
#include "rotate.h"

namespace {

constexpr char kTag[] = "ink.input";
constexpr int kNativeW = 800;
constexpr int kNativeH = 480;
constexpr int kButtonCount = 3;  // UP, DOWN, OK(power)
constexpr TickType_t kDebounce = pdMS_TO_TICKS(40);

i2c_master_bus_handle_t s_sensor_bus = nullptr;
i2c_master_bus_handle_t s_touch_bus = nullptr;
i2c_master_dev_handle_t s_rtc = nullptr;
i2c_master_dev_handle_t s_gauge = nullptr;
i2c_master_dev_handle_t s_sht = nullptr;
i2c_master_dev_handle_t s_imu = nullptr;
GT911 s_touch;

bool s_touch_ready = false;
bool s_rtc_ready = false;
bool s_gauge_ready = false;
bool s_sht_ready = false;
bool s_imu_ready = false;

bool s_level[kButtonCount] = {false, false, false};
bool s_stable[kButtonCount] = {false, false, false};
TickType_t s_changed_at[kButtonCount] = {0, 0, 0};
bool s_touch_down = false;
int s_orientation = 0;
int s_canvas_w = kNativeW;
int s_canvas_h = kNativeH;
TickType_t s_pressed_at[kButtonCount] = {0, 0, 0};
bool s_rotate_fired = false;

const gpio_num_t kButtons[kButtonCount] = {
    static_cast<gpio_num_t>(PIN_BTN_UP),
    static_cast<gpio_num_t>(PIN_BTN_DOWN),
    static_cast<gpio_num_t>(PIN_POWER_BTN),
};

const char* const kWeekdays[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

esp_err_t add_device(i2c_master_bus_handle_t bus, uint8_t address,
                     i2c_master_dev_handle_t* out) {
  i2c_device_config_t cfg = {};
  cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  cfg.device_address = address;
  cfg.scl_speed_hz = 400000;
  return i2c_master_bus_add_device(bus, &cfg, out);
}

esp_err_t new_bus(i2c_port_num_t port, int sda, int scl, i2c_master_bus_handle_t* out) {
  i2c_master_bus_config_t cfg = {};
  cfg.i2c_port = port;
  cfg.sda_io_num = static_cast<gpio_num_t>(sda);
  cfg.scl_io_num = static_cast<gpio_num_t>(scl);
  cfg.clk_source = I2C_CLK_SRC_DEFAULT;
  cfg.glitch_ignore_cnt = 7;
  cfg.flags.enable_internal_pullup = true;
  return i2c_new_master_bus(&cfg, out);
}

esp_err_t out_pin(int pin, int level) {
  gpio_config_t cfg = {};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_OUTPUT;
  esp_err_t err = gpio_config(&cfg);
  if (err != ESP_OK) return err;
  return gpio_set_level(static_cast<gpio_num_t>(pin), level);
}

esp_err_t buttons_init() {
  gpio_config_t cfg = {};
  for (gpio_num_t b : kButtons) cfg.pin_bit_mask |= 1ULL << b;
  cfg.mode = GPIO_MODE_INPUT;
  cfg.pull_up_en = GPIO_PULLUP_ENABLE;
  cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
  cfg.intr_type = GPIO_INTR_DISABLE;
  esp_err_t err = gpio_config(&cfg);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "button gpio config: %s", esp_err_to_name(err));
    return err;
  }
  const TickType_t now = xTaskGetTickCount();
  for (int i = 0; i < kButtonCount; ++i) {
    s_level[i] = gpio_get_level(kButtons[i]) == 0;
    s_stable[i] = s_level[i];
    s_changed_at[i] = now;
  }
  return ESP_OK;
}

uint8_t sht40_crc8(const uint8_t* data, size_t length) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

esp_err_t imu_write(uint8_t reg, uint8_t value) {
  const uint8_t data[] = {reg, value};
  return i2c_master_transmit(s_imu, data, sizeof(data), 100);
}

esp_err_t imu_read(uint8_t reg, uint8_t* data, size_t length) {
  return i2c_master_transmit_receive(s_imu, &reg, 1, data, length, 100);
}

void read_touch(UiState& state, InputEvents& events) {
  if (!s_touch_ready) return;
  GTPoint points[GT911::kMaxTouchPoints] = {};
  const int8_t count = s_touch.read_points(points, GT911::kMaxTouchPoints);
  if (count == GT911::kNoUpdate) return;
  if (count < 0) {
    ESP_LOGW(kTag, "touch read failed: %d", static_cast<int>(count));
    return;
  }
  if (count == 0) {
    s_touch_down = false;
    state.touch_active = false;
    return;
  }
  // Panel coordinates first undo the flush's 180-degree flip, then the canvas
  // orientation, so the point lands in whatever space the UI drew into.
  const int dx = kNativeW - 1 - static_cast<int>(points[0].x);
  const int dy = kNativeH - 1 - static_cast<int>(points[0].y);
  int sx = 0;
  int sy = 0;
  rotate::from_display(s_orientation, dx, dy, s_canvas_w, s_canvas_h, &sx, &sy);
  state.touch_active = true;
  state.touch_x = std::clamp(sx, 0, s_canvas_w - 1);
  state.touch_y = std::clamp(sy, 0, s_canvas_h - 1);
  if (!s_touch_down) events.touch = true;
  s_touch_down = true;
}

}  // namespace

esp_err_t input_init() {
  esp_err_t err = buttons_init();
  if (err != ESP_OK) return err;

  if (out_pin(PIN_TOUCH_EN, 1) != ESP_OK) {
    ESP_LOGW(kTag, "touch rail did not come up");
  }
  vTaskDelay(pdMS_TO_TICKS(250));

  if (new_bus(I2C_NUM_1, PIN_SENSOR_SDA, PIN_SENSOR_SCL, &s_sensor_bus) != ESP_OK) {
    ESP_LOGE(kTag, "sensor I2C bus unavailable");
    s_sensor_bus = nullptr;
  }
  if (new_bus(I2C_NUM_0, PIN_TOUCH_SDA, PIN_TOUCH_SCL, &s_touch_bus) != ESP_OK) {
    ESP_LOGE(kTag, "touch I2C bus unavailable");
    s_touch_bus = nullptr;
  }

  if (s_sensor_bus != nullptr) {
    if (add_device(s_sensor_bus, PCF8563_I2C_ADDR, &s_rtc) == ESP_OK) {
      s_rtc_ready = pcf8563_probe(s_rtc);
      if (s_rtc_ready) pcf8563_disable_clkout(s_rtc);
    }
    if (!s_rtc_ready) ESP_LOGW(kTag, "RTC not found at 0x%02X", PCF8563_I2C_ADDR);

    if (add_device(s_sensor_bus, BQ27220_I2C_ADDR, &s_gauge) == ESP_OK) {
      s_gauge_ready = bq27220_probe(s_gauge);
    }
    if (!s_gauge_ready) ESP_LOGW(kTag, "fuel gauge not found at 0x%02X", BQ27220_I2C_ADDR);

    s_sht_ready = add_device(s_sensor_bus, SHT40_I2C_ADDR, &s_sht) == ESP_OK;
    if (!s_sht_ready) ESP_LOGW(kTag, "SHT40 device add failed");

    if (add_device(s_sensor_bus, LSM6DS3_I2C_ADDR, &s_imu) == ESP_OK) {
      uint8_t who = 0;
      s_imu_ready = imu_read(0x0F, &who, 1) == ESP_OK && who == 0x6A;
      if (s_imu_ready) {
        // 104 Hz accel (+/-2 g), gyro off: enough for orientation sensing.
        imu_write(0x12, 0x44);
        imu_write(0x10, 0x40);
        imu_write(0x11, 0x00);
      }
    }
    if (!s_imu_ready) ESP_LOGW(kTag, "IMU not found at 0x%02X", LSM6DS3_I2C_ADDR);
  }

  if (s_touch_bus != nullptr) {
    s_touch_ready = s_touch.begin(PIN_TOUCH_INT, PIN_TOUCH_RST, kNativeW, kNativeH, s_touch_bus);
    if (!s_touch_ready) ESP_LOGW(kTag, "GT911 touch did not start");
  }

  ESP_LOGI(kTag, "input: rtc=%d gauge=%d sht=%d imu=%d touch=%d",
           s_rtc_ready, s_gauge_ready, s_sht_ready, s_imu_ready, s_touch_ready);
  return ESP_OK;
}

void input_set_orientation(int degrees, int canvas_width, int canvas_height) {
  int rot = ((degrees % 360) + 360) % 360;
  s_orientation = (rot / 90) * 90;
  s_canvas_w = canvas_width;
  s_canvas_h = canvas_height;
}

void input_poll_buttons(UiState& state, InputEvents& events) {
  const TickType_t now = xTaskGetTickCount();
  static const char* const kNames[kButtonCount] = {"UP", "DOWN", "OK"};
  for (int i = 0; i < kButtonCount; ++i) {
    const bool level = gpio_get_level(kButtons[i]) == 0;
    if (level != s_level[i]) {
      s_level[i] = level;
      s_changed_at[i] = now;
    } else if (level != s_stable[i] && now - s_changed_at[i] >= kDebounce) {
      s_stable[i] = level;
      if (level) {
        s_pressed_at[i] = now;
        if (i == 1) s_rotate_fired = false;
        if (i == 0) events.up = true;
        else if (i == 1) events.down = true;
        else events.ok = true;
        ESP_LOGD(kTag, "button %s press", kNames[i]);
      }
    }
    // Holding DOWN for a second cycles orientation.
    if (i == 1 && s_stable[1] && !s_rotate_fired &&
        now - s_pressed_at[1] >= pdMS_TO_TICKS(1000)) {
      events.rotate = true;
      s_rotate_fired = true;
    }
  }
  read_touch(state, events);
}

void input_poll_slow(UiState& state) {
  if (s_rtc_ready) {
    std::tm t = {};
    if (pcf8563_get_time(s_rtc, t)) {
      state.hour = static_cast<uint8_t>(t.tm_hour);
      state.minute = static_cast<uint8_t>(t.tm_min);
      state.second = static_cast<uint8_t>(t.tm_sec);
      state.day = static_cast<uint8_t>(t.tm_mday);
      state.month = static_cast<uint8_t>(t.tm_mon + 1);
      if (t.tm_wday >= 0 && t.tm_wday < 7) state.weekday = kWeekdays[t.tm_wday];
    }
  }

  if (s_gauge_ready) {
    uint16_t percent = 0;
    if (bq27220_read_state_of_charge(s_gauge, percent)) {
      state.battery = std::clamp<int>(percent, 0, 100);
    }
    int16_t current_ma = 0;
    if (bq27220_read_current_ma(s_gauge, current_ma)) {
      state.charging = current_ma > 5;
    }
  }

  if (s_sht_ready) {
    constexpr uint8_t kMeasure = 0xFD;
    esp_err_t err = i2c_master_transmit(s_sht, &kMeasure, 1, 100);
    if (err != ESP_OK) {
      vTaskDelay(pdMS_TO_TICKS(20));
      err = i2c_master_transmit(s_sht, &kMeasure, 1, 100);
    }
    uint8_t data[6] = {};
    if (err == ESP_OK) {
      vTaskDelay(pdMS_TO_TICKS(10));
      err = i2c_master_receive(s_sht, data, sizeof(data), 100);
    }
    if (err == ESP_OK && sht40_crc8(data, 2) == data[2] &&
        sht40_crc8(data + 3, 2) == data[5]) {
      const uint16_t raw_t = (static_cast<uint16_t>(data[0]) << 8) | data[1];
      const uint16_t raw_h = (static_cast<uint16_t>(data[3]) << 8) | data[4];
      state.temp_c = static_cast<int>(std::lround(-45.0f + 175.0f * raw_t / 65535.0f));
      state.humidity = std::clamp<int>(
          static_cast<int>(std::lround(-6.0f + 125.0f * raw_h / 65535.0f)), 0, 100);
    } else {
      ESP_LOGW(kTag, "SHT40 read failed: %s", esp_err_to_name(err));
    }
  }

  if (s_imu_ready) {
    uint8_t data[6] = {};
    if (imu_read(0x28, data, sizeof(data)) == ESP_OK) {
      auto axis = [&](int i) {
        const int16_t raw =
            static_cast<int16_t>((static_cast<uint16_t>(data[i + 1]) << 8) | data[i]);
        return static_cast<int>(std::lround(raw * 0.061f));
      };
      state.accel_x = axis(0);
      state.accel_y = axis(2);
      state.accel_z = axis(4);
    } else {
      ESP_LOGW(kTag, "IMU read failed");
    }
  }
}
