#pragma once

#include "esp_err.h"
#include "ui_state.h"

// Device input and sensors. Buttons are active low; touch coordinates are
// mapped from the panel into the 800x480 canvas coordinate space.
struct InputEvents {
  bool up = false;
  bool down = false;
  bool ok = false;
  bool touch = false;
  bool rotate = false;  // DOWN held one second
};

// Power the touch panel, start both I2C buses, probe the RTC/fuel gauge and
// configure the IMU. Missing peripherals log and degrade; they do not abort
// boot.
esp_err_t input_init();

// Tell the touch mapper which canvas the UI is currently drawing into.
void input_set_orientation(int degrees, int canvas_width, int canvas_height);

// Fast path: buttons and touch. Call every ~20 ms.
void input_poll_buttons(UiState& state, InputEvents& events);

// Slow path: RTC, fuel gauge, temperature/humidity and the IMU. Call about
// once a second; each read is independent and logs its own failure.
void input_poll_slow(UiState& state);
