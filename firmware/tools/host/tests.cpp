// Host tests for the pieces that can be tested without a board: 2bpp canvas
// packing, text metrics, menu hit-testing, rotation math, navigation, and that
// every screen draws ink. Mutation-tested by mutate.sh.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "canvas.h"
#include "home.h"
#include "home_layout.h"
#include <nav.h>
#include "preview.h"
#include "rotate.h"
#include "screens.h"
#include "ui_state.h"

namespace {

int g_fail = 0;

#define CHECK(cond, msg)                                              \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));     \
      ++g_fail;                                                       \
    }                                                                 \
  } while (0)

struct Fixture {
  std::vector<uint8_t> fb;
  Canvas c;
  Fixture(int w, int h) : fb(static_cast<size_t>(w) * h / 4) {
    c.bind(w, h, fb.data(), fb.size());
  }
};

int ink_count(const Canvas& c);

void test_clear() {
  Fixture f(800, 480);
  for (uint8_t tone = 0; tone < 4; ++tone) {
    f.c.clear(tone);
    CHECK(preview::tone_at(f.c, 0, 0) == tone, "clear corner");
    CHECK(preview::tone_at(f.c, 799, 479) == tone, "clear far corner");
    CHECK(preview::tone_at(f.c, 123, 45) == tone, "clear interior");
  }
}

void test_pixel() {
  Fixture f(800, 480);
  f.c.clear(3);
  for (int x = 0; x < 8; ++x) f.c.pixel(x, 0, static_cast<uint8_t>(x % 4));
  for (int x = 0; x < 8; ++x) {
    CHECK(preview::tone_at(f.c, x, 0) == x % 4, "pixel packing per x");
  }
  CHECK(preview::tone_at(f.c, 0, 1) == 3, "row below untouched");

  // Writing one pixel must not disturb the three sharing its byte.
  f.c.clear(3);
  f.c.pixel(0, 5, 0);
  f.c.pixel(4, 5, 1);
  CHECK(preview::tone_at(f.c, 0, 5) == 0, "byte neighbour 0 kept");
  CHECK(preview::tone_at(f.c, 4, 5) == 1, "byte neighbour 4 set");

  // Out of bounds is a no-op, not a crash.
  f.c.pixel(-1, 0, 0);
  f.c.pixel(800, 0, 0);
  f.c.pixel(0, -1, 0);
  f.c.pixel(0, 480, 0);
  CHECK(preview::tone_at(f.c, 0, 0) == 3, "oob writes ignored");
}

void test_text() {
  CHECK(Canvas::text_width("A", 1) == 5, "one glyph width");
  CHECK(Canvas::text_width("AB", 1) == 11, "two glyph width");
  CHECK(Canvas::text_width("AB", 2) == 22, "scale doubles width");
  CHECK(Canvas::text_width("", 1) == 0, "empty width");
  CHECK(Canvas::text_width(nullptr, 1) == 0, "null width");

  Fixture f(800, 480);
  f.c.clear(3);
  f.c.text(0, 0, "I", 0, 1);
  // 'I' row 0 is ".###." so (1,0) is ink.
  CHECK(preview::tone_at(f.c, 1, 0) == 0, "glyph ink present");
  CHECK(preview::tone_at(f.c, 5, 0) == 3, "tracking column blank");

  // Lowercase renders as its capital (uppercase face).
  f.c.clear(3);
  f.c.text(0, 0, "a", 0, 1);
  CHECK(preview::tone_at(f.c, 1, 0) == 0, "lowercase maps to capital ink");

  // Punctuation is present.
  for (char p : {',', ';', '!', '?', '(', ')', '+', '=', '_', '<', '>'}) {
    f.c.clear(3);
    f.c.text(0, 0, &p, 0, 1);
    CHECK(ink_count(f.c) > 0, "punctuation draws ink");
  }

  // Unknown characters advance without drawing.
  f.c.clear(3);
  f.c.text(0, 0, "~", 0, 1);
  int ink = 0;
  for (int y = 0; y < 7; ++y)
    for (int x = 0; x < 6; ++x)
      if (preview::tone_at(f.c, x, y) != 3) ++ink;
  CHECK(ink == 0, "unknown glyph draws nothing");
}

void test_menu() {
  CHECK(home_layout::item_x(1) > home_layout::item_x(0), "menu x increases");
  CHECK(home_layout::item_x(2) > home_layout::item_x(1), "menu x increases 2");
  for (int i = 0; i < 3; ++i) {
    const int x = home_layout::item_x(i);
    CHECK(home_layout::item_hit(x + 1, home_layout::kMenuY + 2) == i, "hit item centre");
  }
  // The gap between item 0 and 1 is not any item.
  const int gap_x = home_layout::item_x(0) + Canvas::text_width(home_layout::kMenu[0], 2) + 18;
  CHECK(home_layout::item_hit(gap_x, home_layout::kMenuY + 2) == -1, "gap misses");
  CHECK(home_layout::item_hit(799, 10) == -1, "far point misses");
}

void test_rotate() {
  const int w = 800, h = 480;
  for (int rot : {0, 90, 180, 270}) {
    const int ow = (rot == 90 || rot == 270) ? h : w;
    const int oh = (rot == 90 || rot == 270) ? w : h;
    for (int sy = 0; sy < h; sy += 37) {
      for (int sx = 0; sx < w; sx += 53) {
        int dx, dy;
        rotate::to_display(rot, sx, sy, w, h, &dx, &dy);
        CHECK(dx >= 0 && dx < ow && dy >= 0 && dy < oh, "display in bounds");
        int rx, ry;
        rotate::from_display(rot, dx, dy, w, h, &rx, &ry);
        CHECK(rx == sx && ry == sy, "rotate round-trip");
      }
    }
  }
}

void test_nav() {
  CHECK(nav::up(0) == 2 && nav::up(2) == 1 && nav::up(1) == 0, "menu up cycle");
  CHECK(nav::down(0) == 1 && nav::down(1) == 2 && nav::down(2) == 0, "menu down cycle");
  CHECK(nav::activate(0, 0) == 1, "open library");
  CHECK(nav::activate(0, 1) == 2, "open reader");
  CHECK(nav::activate(0, 2) == 3, "open settings");
  CHECK(nav::activate(1, 0) == 0, "back from any screen");
  CHECK(nav::activate(3, 2) == 0, "back from settings");
  CHECK(nav::back(2) == 0, "back helper");
}

int ink_count(const Canvas& c) {
  int n = 0;
  for (int y = 0; y < c.height(); ++y)
    for (int x = 0; x < c.width(); ++x)
      if (preview::tone_at(c, x, y) != 3) ++n;
  return n;
}

void render(UiState& s, int screen, Fixture& f) {
  f.c.clear(3);
  screens::draw(screen, f.c, s);
}

void test_screens() {
  UiState s;
  for (int i = 0; i < screens::count(); ++i) {
    Fixture f(800, 480);
    render(s, i, f);
    CHECK(ink_count(f.c) > 0, "screen draws ink");
  }

  UiState a, b;
  Fixture fa(800, 480), fb(800, 480);
  a.menu = 0;
  b.menu = 1;
  render(a, 0, fa);
  render(b, 0, fb);
  int diff = 0;
  for (int y = 0; y < 480; ++y)
    for (int x = 0; x < 800; ++x)
      if (preview::tone_at(fa.c, x, y) != preview::tone_at(fb.c, x, y)) ++diff;
  CHECK(diff > 0, "selected menu changes the frame");

  UiState h1, h2;
  h1.hour = 12;
  h2.hour = 18;
  render(h1, 0, fa);
  render(h2, 0, fb);
  diff = 0;
  for (int y = 0; y < 480; ++y)
    for (int x = 0; x < 800; ++x)
      if (preview::tone_at(fa.c, x, y) != preview::tone_at(fb.c, x, y)) ++diff;
  CHECK(diff > 0, "clock value changes the frame");
}

void test_flow() {
  // Down to READ, open it, draw it, then OK returns home and home draws.
  UiState s;
  s.menu = nav::down(0);
  CHECK(s.menu == 1, "menu moved to READ");
  s.screen = nav::activate(s.screen, s.menu);
  CHECK(s.screen == 2, "opened reader");
  Fixture f(800, 480);
  render(s, s.screen, f);
  CHECK(ink_count(f.c) > 0, "reader screen draws");
  s.screen = nav::activate(s.screen, s.menu);
  CHECK(s.screen == 0, "returned home");
  render(s, s.screen, f);
  CHECK(ink_count(f.c) > 0, "home draws after back");
}

void test_portrait() {
  UiState s;
  Fixture f(480, 800);
  render(s, 0, f);
  CHECK(ink_count(f.c) > 0, "portrait home draws");
  CHECK(home_layout::item_hit_portrait(home_layout::kPortraitMenuX + 1,
                                       home_layout::item_y(1) + 2) == 1,
        "portrait hit item");
  CHECK(home_layout::item_hit_portrait(479, 10) == -1, "portrait far misses");
  for (int i = 0; i < screens::count(); ++i) {
    render(s, i, f);
    CHECK(ink_count(f.c) > 0, "portrait screen draws");
  }
}

}  // namespace

int main() {
  test_clear();
  test_pixel();
  test_text();
  test_menu();
  test_rotate();
  test_nav();
  test_screens();
  test_flow();
  test_portrait();
  if (g_fail != 0) {
    std::printf("TESTS FAILED: %d\n", g_fail);
    return 1;
  }
  std::printf("TESTS OK\n");
  return 0;
}
