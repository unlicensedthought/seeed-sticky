#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "home_layout.h"
#include "nav.h"
#include "screens.h"
#include "ui_state.h"

// Headless simulator model: device state, key handling, ticking and the I/O log.
// Both front-ends — the desktop SDL simulator and the browser SPA — drive this
// same object, so the two can never disagree about what the device does.
//
// Header-only and free of SDL, so it also compiles into a wasm build.

namespace sim {

constexpr int kPanelW = 800;
constexpr int kPanelH = 480;

struct Dims {
  int w;
  int h;
};

// Canvas dimensions for an orientation. Mirrors Display::set_orientation: the
// device swaps the drawing space, it does not rotate a landscape image.
inline Dims canvas_dims(int rot) {
  const bool swap = (rot == 90 || rot == 270);
  return swap ? Dims{kPanelH, kPanelW} : Dims{kPanelW, kPanelH};
}

inline int normalise_rot(int degrees) {
  const int v = ((degrees % 360) + 360) % 360;
  return (v / 90) * 90;
}

struct Model {
  UiState state;
  std::vector<std::string> log;
  unsigned ticks = 0;

  void push(const std::string& line) {
    log.push_back(line);
    if (log.size() > 200) log.erase(log.begin(), log.begin() + 100);
  }

  void boot() {
    push("BOOT DISPLAY SSD1677");
    push("RTC SYNCED");
    push("WIFI OFF");
    push("BT OFF");
  }

  void key_up() {
    state.menu = nav::up(state.menu);
    push(std::string("KEY UP > ") + home_layout::kMenu[state.menu]);
  }

  void key_down() {
    state.menu = nav::down(state.menu);
    push(std::string("KEY DOWN > ") + home_layout::kMenu[state.menu]);
  }

  void activate() {
    const int from = state.screen;
    state.screen = nav::activate(state.screen, state.menu);
    if (from == 0) {
      push(std::string("OPEN > ") + home_layout::kMenu[state.menu]);
    } else {
      push("BACK > HOME");
    }
  }

  void go_back() {
    if (state.screen != 0) {
      state.screen = nav::back(state.screen);
      push("BACK > HOME");
    }
  }

  // Menu index under a canvas point, or -1. Same rule as the firmware's
  // handle_touch: portrait canvases hit-test the stacked menu.
  static int hit_menu(int px, int py, int cw, int ch) {
    return (ch > cw) ? home_layout::item_hit_portrait(px, py)
                     : home_layout::item_hit(px, py);
  }

  // A tap in canvas coordinates. Returns true when the frame changed.
  bool touch_canvas(int px, int py, int cw, int ch) {
    state.touch_x = px;
    state.touch_y = py;
    state.touch_active = true;
    if (state.screen != 0) {
      go_back();
      return true;
    }
    const int idx = hit_menu(px, py, cw, ch);
    if (idx < 0) {
      char b[48];
      std::snprintf(b, sizeof(b), "TOUCH %d,%d", px, py);
      push(b);
    } else {
      state.menu = idx;
      activate();
    }
    return true;
  }

  void tick() {
    ++ticks;
    if (++state.second >= 60) {
      state.second = 0;
      if (++state.minute >= 60) {
        state.minute = 0;
        if (++state.hour >= 24) state.hour = 0;
      }
      char b[32];
      std::snprintf(b, sizeof(b), "RTC %02u:%02u", state.hour, state.minute);
      push(b);
    }
    if (state.second % 6 == 0) {
      if (!state.charging) {
        if (--state.battery <= 20) {
          state.charging = true;
          push("CHG ON");
        }
      } else {
        if (++state.battery >= 100) {
          state.charging = false;
          push("CHG OFF");
        }
      }
    }
    state.temp_c = 22 + static_cast<int>(state.second % 4);
    state.humidity = 40 + static_cast<int>(state.second % 6);
    state.accel_x = static_cast<int>((ticks * 7) % 11) - 5;
    state.accel_y = static_cast<int>((ticks * 5) % 9) - 4;
    state.accel_z = 1000 + static_cast<int>((ticks * 3) % 15);
    state.mic_db = -60 + static_cast<int>(state.second % 25);
  }
};

}  // namespace sim
