#pragma once

#include <cstdint>

// The screen's inputs, shared by firmware and the host simulator. Firmware
// fills this from real peripherals; the simulator fills it from simulated ones
// and from clicks on the on-screen buttons and touch area.
struct UiState {
  uint8_t hour = 12;
  uint8_t minute = 0;
  uint8_t second = 0;
  uint8_t day = 10;
  uint8_t month = 12;
  const char* weekday = "TUE";

  int battery = 72;
  bool charging = false;

  int temp_c = 23;
  int humidity = 41;
  int accel_x = 0;
  int accel_y = 0;
  int accel_z = 1000;
  int mic_db = -60;

  bool touch_active = false;
  int touch_x = 0;
  int touch_y = 0;

  int menu = 0;  // 0 LIBRARY · 1 READ · 2 SETTINGS
  int screen = 0;  // 0 home · 1 library · 2 reader · 3 settings

  bool wifi = false;
  bool bt = false;
};
