#pragma once

#include "esp_err.h"

// Drive the board's power latch before anything else in app_main(). Without
// this the Sticky drops its own power shortly after boot and looks dead.
esp_err_t board_power_latch();

// After panel bring-up: drop the microSD rail and idle the mic/buzzer, which
// otherwise stay powered and drain the battery.
esp_err_t board_power_idle();
