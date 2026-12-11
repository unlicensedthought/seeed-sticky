// Interactive preview: the real 2bpp canvas, shown in an SDL2 window with
// nearest-neighbour INTEGER scaling. What you see is the exact panel frame.
//
// Keys: 1/2/3 integer scale · left/right cycle screens · R redraw · Q/Esc quit.
// Edit a screen, re-run `make run` (or tools/host/dev.sh) to see it.

#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "canvas.h"
#include "preview.h"
#include "screens.h"
#include "ui_state.h"

namespace {

struct State {
  int scale = 2;
  int screen = 0;
};

void size_window(SDL_Window* win, int scale) {
  SDL_SetWindowSize(win, preview::kW * scale, preview::kH * scale);
}

}  // namespace

int main(int argc, char** argv) {
  State st;
  if (argc > 1) st.scale = std::atoi(argv[1]);
  if (st.scale < 1) st.scale = 1;

  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");  // nearest

  SDL_Window* win = SDL_CreateWindow("sticky-ink preview", SDL_WINDOWPOS_CENTERED,
                                     SDL_WINDOWPOS_CENTERED, preview::kW * st.scale,
                                     preview::kH * st.scale, SDL_WINDOW_RESIZABLE);
  if (win == nullptr) {
    std::fprintf(stderr, "CreateWindow: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                       preview::kW, preview::kH);
  if (ren == nullptr || tex == nullptr) {
    std::fprintf(stderr, "renderer/texture: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  std::vector<uint8_t> fb(preview::kFbBytes);
  std::vector<uint8_t> rgba(static_cast<size_t>(preview::kW) * preview::kH * 4);
  Canvas canvas;
  canvas.bind(preview::kW, preview::kH, fb.data(), fb.size());
  UiState state;

  bool dirty = true;
  bool running = true;
  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) running = false;
      if (e.type == SDL_KEYDOWN) {
        switch (e.key.keysym.sym) {
          case SDLK_ESCAPE:
          case SDLK_q:
            running = false;
            break;
          case SDLK_1: st.scale = 1; size_window(win, st.scale); break;
          case SDLK_2: st.scale = 2; size_window(win, st.scale); break;
          case SDLK_3: st.scale = 3; size_window(win, st.scale); break;
          case SDLK_r: dirty = true; break;
          case SDLK_LEFT:
            st.screen = (st.screen + screens::count() - 1) % screens::count();
            dirty = true;
            break;
          case SDLK_RIGHT:
            st.screen = (st.screen + 1) % screens::count();
            dirty = true;
            break;
          default: break;
        }
      }
    }

    if (dirty) {
      screens::draw(st.screen, canvas, state);
      preview::to_rgba(canvas, rgba.data());
      SDL_UpdateTexture(tex, nullptr, rgba.data(), preview::kW * 4);
      dirty = false;
      char title[64];
      std::snprintf(title, sizeof(title), "sticky-ink — %s", screens::name(st.screen));
      SDL_SetWindowTitle(win, title);
    }

    // Integer scale that fits the window, centred (letterboxed), never smooth.
    int ww = 0, wh = 0;
    SDL_GetWindowSize(win, &ww, &wh);
    int scl = ww / preview::kW;
    if (wh / preview::kH < scl) scl = wh / preview::kH;
    if (scl < 1) scl = 1;
    const int dw = preview::kW * scl;
    const int dh = preview::kH * scl;
    const SDL_Rect dst = {(ww - dw) / 2, (wh - dh) / 2, dw, dh};

    SDL_SetRenderDrawColor(ren, 18, 22, 26, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, nullptr, &dst);
    SDL_RenderPresent(ren);
    SDL_Delay(16);
  }

  SDL_DestroyTexture(tex);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
