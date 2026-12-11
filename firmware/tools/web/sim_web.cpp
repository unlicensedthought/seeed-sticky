// Browser (wasm) front-end for the sticky-ink simulator. Compiles the same
// canvas/home/screens sources the firmware uses and exposes a small C API the
// page drives: boot, keys, touch, orientation, tick, and the 2bpp frame.
//
// Orientation follows the firmware, not the desktop viewer: a portrait
// orientation is a real 480x800 canvas with the stacked menu, so the portrait
// layout is what the browser exercises.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "canvas.h"
#include "home_layout.h"
#include "preview.h"
#include "screens.h"
#include "sim_model.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define STICKY_EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define STICKY_EXPORT extern "C"
#endif

namespace {

sim::Model g_model;
int g_rot = 0;

constexpr size_t kMaxPx = static_cast<size_t>(sim::kPanelW) * sim::kPanelH;
std::vector<uint8_t> g_fb;
std::vector<uint8_t> g_rgba;
Canvas g_canvas;
char g_json[24576];

void ensure_buffers() {
  if (g_fb.size() != kMaxPx / 4) g_fb.assign(kMaxPx / 4, 0xFF);
  if (g_rgba.size() != kMaxPx * 4) g_rgba.assign(kMaxPx * 4, 0);
}

void rebind() {
  ensure_buffers();
  const sim::Dims d = sim::canvas_dims(g_rot);
  g_canvas.bind(d.w, d.h, g_fb.data(), g_fb.size());
}

void draw_frame() {
  screens::draw(g_model.state.screen, g_canvas, g_model.state);
  preview::to_rgba(g_canvas, g_rgba.data());
}

// A JSON blob of everything the page's panels show. One call per frame keeps
// the JS side free of per-field bindings that could drift from the model.
void build_json() {
  const UiState& s = g_model.state;
  const sim::Dims d = sim::canvas_dims(g_rot);
  int n = std::snprintf(g_json, sizeof(g_json),
                        "{\"screen\":\"%s\",\"menu\":\"%s\",\"rot\":%d,"
                        "\"cw\":%d,\"ch\":%d,\"hour\":%u,\"minute\":%u,\"second\":%u,"
                        "\"weekday\":\"%s\",\"day\":%u,\"month\":%u,"
                        "\"battery\":%d,\"charging\":%s,\"temp\":%d,\"humidity\":%d,"
                        "\"ax\":%d,\"ay\":%d,\"az\":%d,\"mic\":%d,"
                        "\"touch\":%s,\"tx\":%d,\"ty\":%d,\"wifi\":%s,\"bt\":%s,\"log\":[",
                        screens::name(s.screen), home_layout::kMenu[s.menu], g_rot, d.w, d.h,
                        static_cast<unsigned>(s.hour), static_cast<unsigned>(s.minute),
                        static_cast<unsigned>(s.second),
                        s.weekday ? s.weekday : "---", static_cast<unsigned>(s.day),
                        static_cast<unsigned>(s.month), s.battery,
                        s.charging ? "true" : "false", s.temp_c, s.humidity, s.accel_x,
                        s.accel_y, s.accel_z, s.mic_db, s.touch_active ? "true" : "false",
                        s.touch_x, s.touch_y, s.wifi ? "true" : "false",
                        s.bt ? "true" : "false");
  if (n < 0) return;

  const size_t count = g_model.log.size();
  const size_t first = count > 60 ? count - 60 : 0;
  for (size_t i = first; i < count; ++i) {
    if (static_cast<size_t>(n) + g_model.log[i].size() + 8 >= sizeof(g_json)) break;
    // The log holds no quotes or backslashes (it is built from fixed labels and
    // numbers), so the strings need no escaping.
    g_json[n++] = (i == first) ? ' ' : ',';
    n += std::snprintf(g_json + n, sizeof(g_json) - static_cast<size_t>(n), "\"%s\"",
                       g_model.log[i].c_str());
  }
  std::snprintf(g_json + n, sizeof(g_json) - static_cast<size_t>(n), "]}");
}

}  // namespace

STICKY_EXPORT int sticky_init() {
  rebind();
  g_model.boot();
  draw_frame();
  build_json();
  return 0;
}

STICKY_EXPORT int sticky_width() { return g_canvas.width(); }
STICKY_EXPORT int sticky_height() { return g_canvas.height(); }
STICKY_EXPORT int sticky_rot() { return g_rot; }

// The RGBA frame for the current canvas, width*height*4 bytes.
STICKY_EXPORT uint8_t* sticky_frame() { return g_rgba.data(); }

// Freed by the page after each copy.
STICKY_EXPORT const char* sticky_state_json() {
  build_json();
  return g_json;
}

STICKY_EXPORT void sticky_key(int which) {
  if (which == 0) g_model.key_up();
  else if (which == 1) g_model.key_down();
  else g_model.activate();
  draw_frame();
}

STICKY_EXPORT void sticky_back() {
  g_model.go_back();
  draw_frame();
}

// Canvas-space point, already mapped by the page from the displayed pixels.
STICKY_EXPORT void sticky_touch(int x, int y) {
  g_model.touch_canvas(x, y, g_canvas.width(), g_canvas.height());
  draw_frame();
}

// Cycles 0/90/180/270 the way the device's DOWN long-press does: the canvas
// becomes portrait/landscape and the layout follows it.
STICKY_EXPORT int sticky_rotate() {
  g_rot = sim::normalise_rot(g_rot + 90);
  rebind();
  g_model.state.touch_active = false;
  char b[32];
  std::snprintf(b, sizeof(b), "ORIENT %d", g_rot);
  g_model.push(b);
  draw_frame();
  return g_rot;
}

STICKY_EXPORT void sticky_tick() {
  g_model.tick();
  draw_frame();
}

// Test hook: drive a scripted sequence through the real exported entry points
// and report the resulting state, so the wasm build can be proven headless
// (mirrors the desktop SIM_SELFTEST).
//
// It must go through sticky_init/sticky_key/sticky_rotate and not touch the
// model or g_rot directly: a self-test that sets up its own state passes even
// when the entry point the page actually calls is broken.
STICKY_EXPORT const char* sticky_selftest() {
  static char out[256];
  g_model = sim::Model{};
  g_rot = 0;
  sticky_init();
  sticky_key(1);        // DOWN: LIBRARY -> READ
  sticky_key(2);        // OK: open the reader
  const bool opened = (g_model.state.screen != 0);
  sticky_key(2);        // OK: back home
  const bool back = (g_model.state.screen == 0);

  const int ink = [&] {
    int n = 0;
    for (int y = 0; y < g_canvas.height(); ++y)
      for (int x = 0; x < g_canvas.width(); ++x)
        if (preview::tone_at(g_canvas, x, y) != 3) ++n;
    return n;
  }();

  // Rotation must give a real portrait canvas and portrait ink, not a rotated
  // landscape image: the canvas dimensions and the layout both have to follow.
  sticky_rotate();
  const bool portrait = (g_canvas.width() == sim::kPanelH && g_canvas.height() == sim::kPanelW);
  const int portrait_ink = [&] {
    int n = 0;
    for (int y = 0; y < g_canvas.height(); ++y)
      for (int x = 0; x < g_canvas.width(); ++x)
        if (preview::tone_at(g_canvas, x, y) != 3) ++n;
    return n;
  }();
  // A tap on the SECOND portrait menu row must open a screen. This exercises
  // the portrait hit-test through the same path the page's click takes.
  const int tx = home_layout::kPortraitMenuX + 2;
  const int ty = home_layout::item_y(1) + 2;
  sticky_touch(tx, ty);
  const bool portrait_tap = (g_model.state.screen == 2);
  sticky_touch(4, 4);   // tap off-menu on a non-home screen returns home
  const bool portrait_back = (g_model.state.screen == 0);

  std::snprintf(out, sizeof(out),
                "STICKY_WEB_SELFTEST OK open=%d back=%d ink=%d portrait=%d pink=%d "
                "ptap=%d pback=%d rot=%d canvas=%dx%d",
                opened ? 1 : 0, back ? 1 : 0, ink, portrait ? 1 : 0, portrait_ink,
                portrait_tap ? 1 : 0, portrait_back ? 1 : 0, g_rot, g_canvas.width(),
                g_canvas.height());
  return out;
}
