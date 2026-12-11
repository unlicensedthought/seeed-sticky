// Interactive device simulator: the real 2bpp display in the centre, peripheral
// status on the left, a data-I/O log on the right, and clickable hardware
// buttons underneath. OK opens the selected menu item, OK/Back/tap returns
// home, and `O` rotates the device 0/90/180/270 for orientation checks.
//
// All device behaviour lives in sim_model.h, shared with the browser SPA build
// (tools/web). This file is presentation only. Orientation swaps the canvas the
// way the firmware does — a real 480x800 portrait canvas, not a rotated image —
// so the portrait layout is exercised here too.

#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "canvas.h"
#include "home_layout.h"
#include "preview.h"
#include "screens.h"
#include "sim_model.h"
#include "ui_state.h"

namespace {

using sim::kPanelH;
using sim::kPanelW;

constexpr int kMargin = 16;
constexpr int kPanelW2 = 280;
constexpr int kGap = 16;
constexpr int kBarH = 74;
constexpr int kBtnW = 90;
constexpr int kBtnH = 50;
constexpr int kBtnGap = 20;

struct Layout {
  int devW, devH, devX, rightX, winW, barY, winH;
};

Layout make_layout(int rot) {
  const sim::Dims d = sim::canvas_dims(rot);
  Layout L{};
  L.devW = d.w;
  L.devH = d.h;
  L.devX = kMargin + kPanelW2 + kGap;
  L.rightX = L.devX + L.devW + kGap;
  L.winW = L.rightX + kPanelW2 + kMargin;
  L.barY = kMargin + L.devH + 12;
  L.winH = L.barY + kBarH + kMargin;
  return L;
}

void button_x(int dew, int i, int* x, int* w) {
  const int total = 3 * kBtnW + 2 * kBtnGap;
  *x = (dew - total) / 2 + i * (kBtnW + kBtnGap);
  *w = kBtnW;
}

struct Surface {
  int w = 0, h = 0;
  Canvas canvas;
  std::vector<uint8_t> fb;
  std::vector<uint8_t> rgba;
  SDL_Texture* tex = nullptr;

  void init(SDL_Renderer* ren, int W, int H) {
    if (tex != nullptr) SDL_DestroyTexture(tex);
    w = W;
    h = H;
    fb.assign(static_cast<size_t>(W) * H / 4, 0xFF);
    canvas.bind(W, H, fb.data(), fb.size());
    rgba.assign(static_cast<size_t>(W) * H * 4, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, W, H);
  }
  void upload() {
    preview::to_rgba(canvas, rgba.data());
    SDL_UpdateTexture(tex, nullptr, rgba.data(), w * 4);
  }
  void blit(SDL_Renderer* ren, int x, int y) const {
    const SDL_Rect dst = {x, y, w, h};
    SDL_RenderCopy(ren, tex, nullptr, &dst);
  }
};

void centered(Canvas& c, int bx, int by, int bw, int bh, const char* s, uint8_t tone, int scale) {
  const int tw = Canvas::text_width(s, scale);
  const int th = 7 * scale;
  c.text(bx + (bw - tw) / 2, by + (bh - th) / 2, s, tone, scale);
}

void draw_bar(Canvas& c, int dew) {
  c.clear(3);
  static const char* const kLabels[3] = {"UP", "DOWN", "OK"};
  for (int i = 0; i < 3; ++i) {
    int x, w;
    button_x(dew, i, &x, &w);
    c.frame(x, 12, w, kBtnH, 0, 2);
    centered(c, x, 12, w, kBtnH, kLabels[i], 0, 2);
  }
}

void row(Canvas& c, int y, const char* label, const char* value) {
  c.text(10, y, label, 2, 1);
  c.text(80, y, value, 0, 1);
}

void draw_left(Canvas& c, const UiState& s) {
  c.clear(3);
  c.text(10, 10, "PERIPHERALS", 0, 1);
  c.hline(10, 22, kPanelW2 - 20, 1, 1);

  char buf[48];
  int y = 36;
  std::snprintf(buf, sizeof(buf), "%02u:%02u:%02u", s.hour, s.minute, s.second);
  row(c, y, "RTC", buf); y += 24;
  std::snprintf(buf, sizeof(buf), "%s %02u/%02u", s.weekday, s.day, s.month);
  row(c, y, "DATE", buf); y += 24;

  std::snprintf(buf, sizeof(buf), "%d%%", s.battery);
  row(c, y, "BAT", buf);
  const int bx = 150, bw = 110, bh = 10;
  c.frame(bx, y, bw, bh, 0, 1);
  c.fill_rect(bx + 2, y + 2, (bw - 4) * (s.battery < 0 ? 0 : s.battery) / 100, bh - 4, 0);
  y += 24;
  row(c, y, "CHG", s.charging ? "ON" : "OFF"); y += 24;

  std::snprintf(buf, sizeof(buf), "%d C", s.temp_c);
  row(c, y, "TEMP", buf); y += 24;
  std::snprintf(buf, sizeof(buf), "%d %%", s.humidity);
  row(c, y, "HUM", buf); y += 24;
  std::snprintf(buf, sizeof(buf), "%+d %+d %+d", s.accel_x, s.accel_y, s.accel_z);
  row(c, y, "IMU", buf); y += 24;
  std::snprintf(buf, sizeof(buf), "%d DB", s.mic_db);
  row(c, y, "MIC", buf); y += 24;
  if (s.touch_active) std::snprintf(buf, sizeof(buf), "%d,%d", s.touch_x, s.touch_y);
  else std::snprintf(buf, sizeof(buf), "--");
  row(c, y, "TOUCH", buf); y += 24;
  row(c, y, "WIFI", s.wifi ? "ON" : "OFF"); y += 24;
  row(c, y, "BT", s.bt ? "ON" : "OFF"); y += 24;

  c.text(10, 458, "CLICK DEVICE TO TOUCH", 2, 1);
}

void draw_right(Canvas& c, const std::vector<std::string>& log) {
  c.clear(3);
  c.text(10, 10, "DATA I/O", 0, 1);
  c.hline(10, 22, kPanelW2 - 20, 1, 1);
  int y = 34;
  int first = static_cast<int>(log.size()) - 36;
  if (first < 0) first = 0;
  for (int i = first; i < static_cast<int>(log.size()); ++i) {
    c.text(10, y, log[i].c_str(), i == static_cast<int>(log.size()) - 1 ? 0 : 2, 1);
    y += 12;
  }
}

bool hit(int mx, int my, int x, int y, int w, int h) {
  return mx >= x && mx < x + w && my >= y && my < y + h;
}

}  // namespace

int main() {
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

  int rot = 0;
  if (const char* r = std::getenv("SIM_ROT")) rot = sim::normalise_rot(std::atoi(r));

  Layout L = make_layout(rot);
  SDL_Window* win = SDL_CreateWindow("sticky-ink simulator", SDL_WINDOWPOS_CENTERED,
                                     SDL_WINDOWPOS_CENTERED, L.winW, L.winH,
                                     SDL_WINDOW_RESIZABLE);
  SDL_Renderer* ren = SDL_CreateRenderer(win, -1, 0);
  if (win == nullptr || ren == nullptr) {
    std::fprintf(stderr, "window/renderer: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  sim::Model model;
  UiState& state = model.state;
  std::vector<std::string>& log = model.log;

  Surface dev, left, right, bar;
  dev.init(ren, L.devW, L.devH);
  left.init(ren, kPanelW2, kPanelH);
  right.init(ren, kPanelW2, kPanelH);
  bar.init(ren, kPanelW, kBarH);
  model.boot();

  bool dirty = true;
  bool running = true;
  const bool selftest = std::getenv("SIM_SELFTEST") != nullptr;
  Uint32 last = SDL_GetTicks();

  // One place that applies an orientation change, shared by `O` and by a
  // long DOWN press, so both behave exactly like the device.
  auto apply_rotation = [&](int next) {
    rot = sim::normalise_rot(next);
    L = make_layout(rot);
    SDL_SetWindowSize(win, L.winW, L.winH);
    dev.init(ren, L.devW, L.devH);
    bar.init(ren, L.devW, kBarH);
    state.touch_active = false;
    char b[32];
    std::snprintf(b, sizeof(b), "ORIENT %d", rot);
    model.push(b);
    dirty = true;
  };

  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) running = false;
      if (e.type == SDL_KEYDOWN) {
        switch (e.key.keysym.sym) {
          case SDLK_ESCAPE:
          case SDLK_q: running = false; break;
          case SDLK_UP: model.key_up(); dirty = true; break;
          case SDLK_DOWN: model.key_down(); dirty = true; break;
          case SDLK_RETURN: model.activate(); dirty = true; break;
          case SDLK_b:
          case SDLK_BACKSPACE: model.go_back(); dirty = true; break;
          case SDLK_o: apply_rotation(rot + 90); break;
          default: break;
        }
      }
      if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        const int mx = e.button.x, my = e.button.y;
        if (hit(mx, my, L.devX, kMargin, L.devW, L.devH)) {
          // The device is drawn 1:1, so screen pixels are canvas pixels.
          model.touch_canvas(mx - L.devX, my - kMargin, L.devW, L.devH);
          dirty = true;
        } else if (hit(mx, my, L.devX, L.barY, L.devW, kBarH)) {
          const int bx = mx - L.devX, by = my - L.barY;
          for (int i = 0; i < 3; ++i) {
            int x, w;
            button_x(L.devW, i, &x, &w);
            if (hit(bx, by, x, 12, w, kBtnH)) {
              if (i == 0) model.key_up();
              else if (i == 1) model.key_down();
              else model.activate();
              dirty = true;
              break;
            }
          }
        }
      }
    }

    const Uint32 now = SDL_GetTicks();
    if (now - last >= 1000) {
      last += 1000;
      model.tick();
      dirty = true;
    }

    if (dirty) {
      screens::draw(state.screen, dev.canvas, state);
      draw_left(left.canvas, state);
      draw_right(right.canvas, log);
      draw_bar(bar.canvas, L.devW);
      dev.upload();
      left.upload();
      right.upload();
      bar.upload();
      dirty = false;
    }

    SDL_SetRenderDrawColor(ren, 8, 12, 16, 255);
    SDL_RenderClear(ren);
    left.blit(ren, kMargin, kMargin);
    dev.blit(ren, L.devX, kMargin);
    right.blit(ren, L.rightX, kMargin);
    bar.blit(ren, L.devX, L.barY);
    SDL_RenderPresent(ren);

    if (selftest) {
      std::printf("SIM_SELFTEST OK: screen=%s rot=%d device=%dx%d menusel=%s\n",
                  screens::name(state.screen), rot, L.devW, L.devH,
                  home_layout::kMenu[state.menu]);
      running = false;
    }
    SDL_Delay(16);
  }

  SDL_DestroyTexture(dev.tex);
  SDL_DestroyTexture(left.tex);
  SDL_DestroyTexture(right.tex);
  SDL_DestroyTexture(bar.tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
