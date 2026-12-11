#pragma once

#include "canvas.h"

// Single source of truth for the home menu geometry, shared by the screen
// renderer and the simulator's hit-testing so a tap can never drift from what
// is drawn.
namespace home_layout {

inline constexpr int kMenuX = 40;
inline constexpr int kMenuY = 250;
inline constexpr int kMenuScale = 2;
inline constexpr int kMenuGap = 36;
inline constexpr const char* kMenu[3] = {"LIBRARY", "READ", "SETTINGS"};

inline int item_x(int i) {
  int x = kMenuX;
  for (int j = 0; j < i; ++j) x += Canvas::text_width(kMenu[j], kMenuScale) + kMenuGap;
  return x;
}

// Returns the menu index under a point on the 800x480 canvas, or -1.
inline int item_hit(int px, int py) {
  for (int i = 0; i < 3; ++i) {
    const int x = item_x(i);
    const int w = Canvas::text_width(kMenu[i], kMenuScale);
    if (px >= x - 4 && px <= x + w + 4 && py >= kMenuY - 6 &&
        py <= kMenuY + 7 * kMenuScale + 8) {
      return i;
    }
  }
  return -1;
}

inline constexpr int kPortraitMenuX = 40;
inline constexpr int kPortraitMenuY = 262;
inline constexpr int kPortraitMenuGap = 44;

inline int item_y(int i) { return kPortraitMenuY + i * kPortraitMenuGap; }

// Returns the menu index under a point on a portrait canvas, or -1.
inline int item_hit_portrait(int px, int py) {
  for (int i = 0; i < 3; ++i) {
    const int y = item_y(i);
    const int w = Canvas::text_width(kMenu[i], kMenuScale);
    if (px >= kPortraitMenuX - 4 && px <= kPortraitMenuX + w + 4 && py >= y - 6 &&
        py <= y + 7 * kMenuScale + 8) {
      return i;
    }
  }
  return -1;
}

}  // namespace home_layout
