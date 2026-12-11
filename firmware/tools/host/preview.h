#pragma once

#include <cstdint>

#include "canvas.h"

// Host-side shared bits for previewing our ink pipeline on the Mac.
// The canvas is the same 2bpp/4-gray buffer the panel uses; these helpers only
// read it, so what you see is exactly what would be pushed to the panel.

namespace preview {

constexpr int kW = 800;
constexpr int kH = 480;
constexpr size_t kFbBytes = static_cast<size_t>(kW) * kH / 4;

// The panel's four gray levels, shown as neutral grays.
struct Rgb {
  uint8_t r, g, b;
};

inline Rgb tone_rgb(uint8_t tone) {
  static const Rgb kPalette[4] = {
      {12, 18, 24},     // 0 ink
      {84, 100, 110},   // 1 accent
      {170, 186, 196},  // 2 muted
      {240, 246, 250},  // 3 ground
  };
  return kPalette[tone & 0x03U];
}

inline uint8_t tone_at(const Canvas& c, int x, int y) {
  const uint8_t* row = c.data() + static_cast<size_t>(y) * c.stride();
  const uint8_t packed = row[x >> 2];
  const int shift = (3 - (x & 3)) * 2;
  return (packed >> shift) & 0x03U;
}

// Expand to packed RGB888 (3 bytes/px), for the BMP writer.
inline void to_rgb(const Canvas& c, uint8_t* out) {
  for (int y = 0; y < c.height(); ++y) {
    for (int x = 0; x < c.width(); ++x) {
      const Rgb rgb = tone_rgb(tone_at(c, x, y));
      uint8_t* p = out + (static_cast<size_t>(y) * c.width() + x) * 3;
      p[0] = rgb.r;
      p[1] = rgb.g;
      p[2] = rgb.b;
    }
  }
}

// Expand to RGBA8888 for SDL.
inline void to_rgba(const Canvas& c, uint8_t* out) {
  for (int y = 0; y < c.height(); ++y) {
    for (int x = 0; x < c.width(); ++x) {
      const Rgb rgb = tone_rgb(tone_at(c, x, y));
      uint8_t* p = out + (static_cast<size_t>(y) * c.width() + x) * 4;
      p[0] = rgb.r;
      p[1] = rgb.g;
      p[2] = rgb.b;
      p[3] = 255;
    }
  }
}

}  // namespace preview
