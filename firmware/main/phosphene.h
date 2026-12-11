#pragma once

#include <cstdint>

// ── Phosphene ink system ────────────────────────────────────────────────────
// The panel has no colour: four tones and dither. Phosphene's colour tokens are
// translated to tone *roles*, not hues. The role survives; the hue cannot.
//   0 INK    — primary text, solid marks
//   1 ACCENT — the cyan/accent role: mid-dark, drawn as a 50% dither over ground
//              when a softer accent is wanted
//   2 MUTED  — meta/label/secondary rules
//   3 GROUND — paper
namespace phosphene {

enum Tone : uint8_t {
  kInk = 0,     // black
  kAccent = 1,  // dark gray
  kMuted = 2,   // light gray
  kGround = 3,  // white
};

// Spatial tokens (px) — phosphene's rhythm, scaled for 800x480.
struct Metrics {
  static constexpr int kScreenW = 800;
  static constexpr int kScreenH = 480;
  static constexpr int kMargin = 40;
  static constexpr int kGap = 16;
  static constexpr int kRule = 2;
  static constexpr int kHeaderH = 56;
  static constexpr int kFooterH = 44;
};

// Type scale — multiplier on a 5x7 base glyph.
struct Type {
  static constexpr int kDisplay = 8;  // big clock
  static constexpr int kTitle = 4;    // wordmark
  static constexpr int kHeading = 2;
  static constexpr int kBody = 2;
  static constexpr int kMeta = 1;
};

}  // namespace phosphene
