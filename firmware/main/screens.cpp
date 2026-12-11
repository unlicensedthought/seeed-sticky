#include "screens.h"

#include "home.h"
#include "phosphene.h"

namespace {

void chrome(Canvas& c, const char* title) {
  const int m = phosphene::Metrics::kMargin;
  const int w = c.width();
  const int h = c.height();
  c.clear(phosphene::kGround);
  c.fill_rect(0, 0, w, phosphene::Metrics::kRule, phosphene::kAccent);
  c.text(m, 18, title, phosphene::kInk, phosphene::Type::kHeading);
  const char* back = "OK / TAP = BACK";
  c.text(w - m - Canvas::text_width(back, phosphene::Type::kMeta), h - m + 4, back,
         phosphene::kMuted, phosphene::Type::kMeta);
}

void draw_library(Canvas& c) {
  chrome(c, "LIBRARY");
  c.text(phosphene::Metrics::kMargin, 110, "NO BOOKS ON SD", phosphene::kMuted,
         phosphene::Type::kHeading);
  c.text(phosphene::Metrics::kMargin, 150, "DROP AN EPUB ON THE CARD", phosphene::kMuted,
         phosphene::Type::kBody);
}

void draw_reader(Canvas& c) {
  chrome(c, "READER");
  static const char* const kLines[] = {
      "THE PANEL HAS NO COLOUR, SO THE INK",
      "SYSTEM SPEAKS IN FOUR TONES: BLACK",
      "FOR BODY, DARK GRAY FOR ACCENT, AND",
      "TWO LIGHTER STEPS FOR META AND PAPER.",
      "",
      "THIS PAGE IS A PLACEHOLDER WHILE THE",
      "EPUB ENGINE IS BUILT. IT SHOWS BODY",
      "TYPE AT READING SIZE ON WHITE GROUND.",
  };
  int y = 110;
  for (const char* line : kLines) {
    if (*line) c.text(phosphene::Metrics::kMargin, y, line, phosphene::kInk,
                      phosphene::Type::kBody);
    y += 26;
  }
}

void draw_settings(Canvas& c) {
  chrome(c, "SETTINGS");
  static const char* const kRows[][2] = {
      {"THEME", "PHOSPHENE"}, {"REFRESH", "PARTIAL"}, {"ORIENTATION", "AUTO"}, {"SLEEP", "15 MIN"}};
  int y = 110;
  for (const auto& r : kRows) {
    c.text(phosphene::Metrics::kMargin, y, r[0], phosphene::kMuted, phosphene::Type::kBody);
    c.text(phosphene::Metrics::kMargin + 220, y, r[1], phosphene::kInk, phosphene::Type::kBody);
    c.hline(phosphene::Metrics::kMargin, y + 22, c.width() - 2 * 40, phosphene::kMuted, 1);
    y += 40;
  }
}

}  // namespace

void screens::draw(int index, Canvas& c, const UiState& s) {
  switch (index) {
    case 1:
      draw_library(c);
      break;
    case 2:
      draw_reader(c);
      break;
    case 3:
      draw_settings(c);
      break;
    case 0:
    default:
      draw_home(c, s);
      break;
  }
}
