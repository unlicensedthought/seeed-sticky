#include "board.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"

namespace {
constexpr char kTag[] = "board";

esp_err_t out(gpio_num_t pin, int level) {
  gpio_config_t cfg = {};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_OUTPUT;
  cfg.pull_up_en = GPIO_PULLUP_DISABLE;
  cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
  cfg.intr_type = GPIO_INTR_DISABLE;
  esp_err_t err = gpio_config(&cfg);
  if (err != ESP_OK) return err;
  return gpio_set_level(pin, level);
}
}  // namespace

esp_err_t board_power_latch() {
  // On a deep-sleep wake the holds survived; preload the levels so the latch
  // is never briefly released.
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) {
    gpio_set_direction(static_cast<gpio_num_t>(PIN_POWER_HOLD), GPIO_MODE_OUTPUT);
    gpio_set_level(static_cast<gpio_num_t>(PIN_POWER_HOLD), 1);
    gpio_set_direction(static_cast<gpio_num_t>(PIN_POWER_LOCK), GPIO_MODE_OUTPUT);
    gpio_set_level(static_cast<gpio_num_t>(PIN_POWER_LOCK), 1);
  }

  gpio_deep_sleep_hold_dis();
  const gpio_num_t held[] = {
      static_cast<gpio_num_t>(PIN_POWER_HOLD), static_cast<gpio_num_t>(PIN_POWER_LOCK),
      static_cast<gpio_num_t>(PIN_POWER_BTN),  static_cast<gpio_num_t>(PIN_EPD_EN),
      static_cast<gpio_num_t>(PIN_TOUCH_EN),   static_cast<gpio_num_t>(PIN_TOUCH_RST),
      static_cast<gpio_num_t>(PIN_MIC_EN),     static_cast<gpio_num_t>(PIN_SD_EN),
      static_cast<gpio_num_t>(PIN_BUZZER),
  };
  for (gpio_num_t pin : held) gpio_hold_dis(pin);

  esp_err_t err = out(static_cast<gpio_num_t>(PIN_POWER_HOLD), 1);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "power hold failed: %s", esp_err_to_name(err));
    return err;
  }
  err = out(static_cast<gpio_num_t>(PIN_POWER_LOCK), 1);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "power lock failed: %s", esp_err_to_name(err));
    return err;
  }
  vTaskDelay(pdMS_TO_TICKS(100));  // let the rails settle

  // SD and the panel share SPI2; keep SD deselected/powered off through display
  // bring-up so it cannot answer on the bus.
  err = out(static_cast<gpio_num_t>(PIN_SD_CS), 1);
  if (err != ESP_OK) return err;
  err = out(static_cast<gpio_num_t>(PIN_SD_EN), 1);
  if (err != ESP_OK) return err;

  const esp_err_t isr = gpio_install_isr_service(0);
  if (isr != ESP_OK && isr != ESP_ERR_INVALID_STATE) {
    ESP_LOGE(kTag, "gpio isr service: %s", esp_err_to_name(isr));
    return isr;
  }

  ESP_LOGI(kTag, "power latched");
  return ESP_OK;
}

esp_err_t board_power_idle() {
  // The panel is up; the card is not used, so remove its power (SD_EN is
  // active high) and keep it deselected.
  esp_err_t err = out(static_cast<gpio_num_t>(PIN_SD_EN), 0);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "sd rail off failed: %s", esp_err_to_name(err));
    return err;
  }
  err = out(static_cast<gpio_num_t>(PIN_SD_CS), 1);
  if (err != ESP_OK) return err;
  err = out(static_cast<gpio_num_t>(PIN_MIC_EN), 0);
  if (err != ESP_OK) return err;
  err = out(static_cast<gpio_num_t>(PIN_BUZZER), 0);
  if (err != ESP_OK) return err;
  ESP_LOGI(kTag, "rails idle: sd off, mic off, buzzer off");
  return ESP_OK;
}
