#include "home.h"

#include <cstdio>

#include "home_layout.h"
#include "phosphene.h"

namespace {

using phosphene::Metrics;
using phosphene::Type;

const char* month_name(int m) {
  static const char* k[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                            "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  return (m >= 1 && m <= 12) ? k[m - 1] : "---";
}

// A radial dot field — the phosphene motif. Tone falls off with distance from
// the field's centre, so the eye reads a glow on a colourless panel.
void draw_field(Canvas& c, int cx, int cy, int radius, int step) {
  for (int y = cy - radius; y <= cy + radius; y += step) {
    for (int x = cx - radius; x <= cx + radius; x += step) {
      const int dx = x - cx;
      const int dy = y - cy;
      const int d2 = dx * dx + dy * dy;
      const int r2 = radius * radius;
      if (d2 > r2) continue;
      const int d = d2 * 100 / r2;  // 0 centre .. 100 edge
      uint8_t tone;
      if (d < 22) tone = phosphene::kInk;
      else if (d < 55) tone = phosphene::kAccent;
      else if (d < 85) tone = phosphene::kMuted;
      else continue;
      c.fill_rect(x, y, 3, 3, tone);
    }
  }
}

void draw_battery(Canvas& c, int x, int y, int w, int h, int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  c.frame(x, y, w, h, phosphene::kInk, Metrics::kRule);
  c.fill_rect(x + w, y + h / 4, 4, h / 2, phosphene::kInk);
  const int inner = w - 2 * (Metrics::kRule + 2);
  c.fill_rect(x + Metrics::kRule + 2, y + Metrics::kRule + 2, inner * percent / 100,
              h - 2 * (Metrics::kRule + 2), phosphene::kInk);
}

void draw_menu(Canvas& c, int selected, int w, int h) {
  const bool portrait = h > w;
  for (int i = 0; i < 3; ++i) {
    const bool on = (i == selected);
    const int x = portrait ? home_layout::kPortraitMenuX : home_layout::item_x(i);
    const int y = portrait ? home_layout::item_y(i) : home_layout::kMenuY;
    c.text(x, y, home_layout::kMenu[i], on ? phosphene::kInk : phosphene::kMuted,
           home_layout::kMenuScale);
    if (on) {
      int under = Canvas::text_width(home_layout::kMenu[i], home_layout::kMenuScale);
      if (portrait) under = 90;
      c.hline(x, y + 7 * home_layout::kMenuScale + 6, under, phosphene::kAccent, 2);
    }
  }
}

void draw_touch_marker(Canvas& c, int x, int y) {
  c.hline(x - 7, y, 15, phosphene::kAccent, 2);
  c.vline(x, y - 7, 15, phosphene::kAccent, 2);
  c.frame(x - 9, y - 9, 19, 19, phosphene::kMuted, 1);
}

}  // namespace

void draw_home(Canvas& c, const UiState& s) {
  c.clear(phosphene::kGround);
  const int w = c.width();
  const int h = c.height();
  const int m = Metrics::kMargin;
  const bool portrait = h > w;

  // Header.
  c.fill_rect(0, 0, w, Metrics::kRule, phosphene::kAccent);
  c.text(m, 18, "STICKY", phosphene::kInk, Type::kHeading);
  const char* brand = "PHOSPHENE INK";
  c.text(w - m - Canvas::text_width(brand, Type::kMeta), 24, brand, phosphene::kMuted,
         Type::kMeta);

  // Clock + date.
  char clock[8];
  std::snprintf(clock, sizeof(clock), "%02u:%02u", static_cast<unsigned>(s.hour),
                static_cast<unsigned>(s.minute));
  const int clock_y = portrait ? 82 : 100;
  c.text(m, clock_y, clock, phosphene::kInk, Type::kDisplay);
  char date[20];
  std::snprintf(date, sizeof(date), "%s %02u %s", s.weekday, static_cast<unsigned>(s.day),
                month_name(s.month));
  c.text(m, clock_y + 7 * Type::kDisplay + 12, date, phosphene::kMuted, Type::kBody);

  // Menu.
  draw_menu(c, s.menu, w, h);

  // Field.
  if (portrait) {
    draw_field(c, w / 2, 540, 110, 20);
  } else {
    draw_field(c, 620, 190, 120, 22);
  }

  // Touch feedback.
  if (s.touch_active && s.touch_x >= 0 && s.touch_x < w && s.touch_y >= 0 && s.touch_y < h) {
    draw_touch_marker(c, s.touch_x, s.touch_y);
  }

  const int bat_y = portrait ? 690 : 366;
  const int bar_w = portrait ? 160 : 180;
  const int bat_x = m;

  // Divider.
  c.hline(m, bat_y - 36, w - 2 * m, phosphene::kMuted, Metrics::kRule);

  c.text(m, bat_y + 4, "BATTERY", phosphene::kMuted, Type::kMeta);
  draw_battery(c, bat_x, bat_y + 22, bar_w, 26, s.battery);
  char pct[8];
  std::snprintf(pct, sizeof(pct), "%d%%", s.battery);
  c.text(bat_x + bar_w + 16, bat_y + 22, pct, phosphene::kInk, Type::kBody);
  if (s.charging) {
    c.text(bat_x + bar_w + 16 + Canvas::text_width(pct, Type::kBody) + 12, bat_y + 22, "CHG",
           phosphene::kAccent, Type::kBody);
  }

  const char* status = "READY";
  c.text(w - m - Canvas::text_width(status, Type::kHeading), bat_y + 24, status, phosphene::kInk,
         Type::kHeading);

  // Footer.
  const int foot_y = h - m + 4;
  c.text(m, foot_y, "STICKY INK 0.1", phosphene::kMuted, Type::kMeta);
  const char* foot_r = "E-READER";
  c.text(w - m - Canvas::text_width(foot_r, Type::kMeta), foot_y, foot_r, phosphene::kMuted,
         Type::kMeta);
}
