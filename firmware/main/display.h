#pragma once

#include <cstdint>

#include "canvas.h"
#include "esp_err.h"

// Owns the panel, the PSRAM framebuffer and its 180-degree-rotated staging
// copy. Bring-up follows Seeed's official lifecycle: enable panel power, SPI2
// half-duplex/3-wire, auto-detected SSD1677/SSD2677, gray4 write + commit.
class Display {
 public:
  Display() = default;

  esp_err_t init();
  Canvas& canvas() { return canvas_; }

  // 0/180 keep the 800x480 canvas; 90/270 switch it to 480x800. The flush
  // rotates the canvas into the panel's fixed 800x480 surface.
  esp_err_t set_orientation(int degrees);
  int orientation() const { return orientation_; }

  // Push the whole framebuffer as a 4-gray full refresh.
  esp_err_t flush();

 private:
  Canvas canvas_;
  void* panel_ = nullptr;  // seeed_epaper_panel_handle_t
  uint8_t* fb_ = nullptr;
  uint8_t* rot_ = nullptr;
  int orientation_ = 0;
  int cw_ = 800;
  int ch_ = 480;
};
