#include "board.h"
#include "display.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "home_layout.h"
#include "input.h"
#include <nav.h>
#include "screens.h"
#include "ui_state.h"

namespace {
constexpr char kTag[] = "sticky-ink";

void handle_touch(UiState& state, int w, int h) {
  if (state.screen != 0) {
    state.screen = nav::back(state.screen);
    return;
  }
  const int hit =
      (h > w) ? home_layout::item_hit_portrait(state.touch_x, state.touch_y)
              : home_layout::item_hit(state.touch_x, state.touch_y);
  if (hit >= 0) {
    state.menu = hit;
    state.screen = nav::activate(state.screen, state.menu);
  }
}
}  // namespace

extern "C" void app_main() {
  ESP_LOGI(kTag, "sticky-ink boot");

  const esp_err_t latched = board_power_latch();
  if (latched != ESP_OK) {
    ESP_LOGE(kTag, "power latch failed: %s", esp_err_to_name(latched));
    return;
  }

  Display display;
  const esp_err_t err = display.init();
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "display init failed: %s", esp_err_to_name(err));
    return;
  }

  const esp_err_t idled = board_power_idle();
  if (idled != ESP_OK) {
    ESP_LOGE(kTag, "rail idle failed: %s", esp_err_to_name(idled));
    return;
  }

  const esp_err_t input = input_init();
  if (input != ESP_OK) {
    // Input is degraded, not fatal: the screen still renders and the RTC keeps
    // the clock if it was found.
    ESP_LOGE(kTag, "input init failed: %s", esp_err_to_name(input));
  }

  UiState state;
  int orientation = 0;
  input_set_orientation(orientation, display.canvas().width(), display.canvas().height());
  input_poll_slow(state);
  screens::draw(state.screen, display.canvas(), state);
  const esp_err_t flushed = display.flush();
  if (flushed != ESP_OK) {
    ESP_LOGE(kTag, "first paint failed: %s", esp_err_to_name(flushed));
    return;
  }
  ESP_LOGI(kTag, "home painted");

  uint8_t last_hour = state.hour;
  uint8_t last_minute = state.minute;
  TickType_t last_slow = xTaskGetTickCount();

  while (true) {
    InputEvents events;
    input_poll_buttons(state, events);
    bool dirty = false;

    if (events.up) {
      state.menu = nav::up(state.menu);
      dirty = state.screen == 0;
    }
    if (events.down) {
      state.menu = nav::down(state.menu);
      dirty = state.screen == 0;
    }
    if (events.ok) {
      state.screen = nav::activate(state.screen, state.menu);
      dirty = true;
    }
    if (events.touch) {
      handle_touch(state, display.canvas().width(), display.canvas().height());
      dirty = true;
    }
    if (events.rotate) {
      orientation = (orientation + 90) % 360;
      const esp_err_t rotated = display.set_orientation(orientation);
      if (rotated != ESP_OK) {
        ESP_LOGE(kTag, "orientation failed: %s", esp_err_to_name(rotated));
      }
      input_set_orientation(orientation, display.canvas().width(), display.canvas().height());
      state.touch_active = false;
      dirty = true;
    }

    const TickType_t now = xTaskGetTickCount();
    if (now - last_slow >= pdMS_TO_TICKS(1000)) {
      input_poll_slow(state);
      last_slow = now;
      if (state.hour != last_hour || state.minute != last_minute) {
        last_hour = state.hour;
        last_minute = state.minute;
        dirty = true;
      }
    }

    if (dirty) {
      screens::draw(state.screen, display.canvas(), state);
      const esp_err_t painted = display.flush();
      if (painted != ESP_OK) {
        ESP_LOGE(kTag, "paint failed: %s", esp_err_to_name(painted));
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
