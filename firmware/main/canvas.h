#pragma once

#include <cstddef>
#include <cstdint>

// A 2-bit-per-pixel canvas: four tones, four pixels per byte, MSB-first
// (pixel 0 in bits 7-6), matching the panel's gray4 packing.
class Canvas {
 public:
  Canvas() = default;

  void bind(int width, int height, uint8_t* buffer, size_t length);
  void clear(uint8_t tone);

  int width() const { return width_; }
  int height() const { return height_; }
  size_t stride() const { return stride_; }
  uint8_t* data() { return buffer_; }
  const uint8_t* data() const { return buffer_; }

  void pixel(int x, int y, uint8_t tone);
  void fill_rect(int x, int y, int w, int h, uint8_t tone);
  void hline(int x, int y, int w, uint8_t tone, int thickness = 1);
  void vline(int x, int y, int h, uint8_t tone, int thickness = 1);
  void frame(int x, int y, int w, int h, uint8_t tone, int thickness = 1);

  // Text: 5x7 glyphs, `scale` integer multiplier, 1px tracking.
  void text(int x, int y, const char* s, uint8_t tone, int scale);
  static int text_width(const char* s, int scale);

 private:
  int width_ = 0;
  int height_ = 0;
  size_t stride_ = 0;
  uint8_t* buffer_ = nullptr;
  size_t length_ = 0;
};
