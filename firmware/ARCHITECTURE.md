# Architecture

## Layers (bottom → top)

```
┌─────────────────────────────────────────────┐
│ apps/         home, library, reader, settings│  ours
├─────────────────────────────────────────────┤
│ ui/           activities, screens, input     │  ours
├─────────────────────────────────────────────┤
│ ink/          Canvas (2bpp), font, primitives│  ours
│ phosphene/    tone roles, metrics, type scale│  ours
├─────────────────────────────────────────────┤
│ display/      panel lifecycle, flush, rotate │  ours
├─────────────────────────────────────────────┤
│ components/   seeed_epaper, gt911, bq27220…  │  vendored (MIT/Apache)
├─────────────────────────────────────────────┤
│ ESP-IDF v5.4  drivers, FreeRTOS, PSRAM       │  Espressif
└─────────────────────────────────────────────┘
```

The rule: the vendored components are the *hardware API*. We do not reimplement
SSD1677 init sequences or GT911 register maps — that is reckless. We do own the
framebuffer, the ink system, the UI framework and every screen.

## Current modules

- `display.h/.cpp` — panel power + SPI2 + auto-detect, two PSRAM framebuffers
  (logical + 180° staging), gray4 write + commit. Mirrors Seeed's official
  lifecycle (`seeed_epaper`), which we verified against the dashboard example.
- `canvas.h/.cpp` — 2bpp canvas: pixel, rect, line, frame, text. Packing is
  4 px/byte, MSB-first, tone 0..3 — exactly the panel's gray4 format.
- `phosphene.h` — tone roles + spatial/type tokens.
- `home.h/.cpp` — first screen; exercises the whole pipeline.
- `app_main.cpp` — boot, paint, idle.

## Reading light, not dark

E-paper dark mode costs ghosting and slower refresh. Body text is black on
white; the phosphene "dark" look is used deliberately for the home hero and the
sleep screen, where a full refresh is acceptable.

## Refresh policy (next)

- Partial refresh for page turns, counted; a forced full refresh at a threshold
  and after any image page — event/count-driven, never a wall-clock timer.
- Wake-cause split: button/touch wake → interactive full; an edge push (later)
  → partial only.
- Battery-aware: at low charge, event-driven partials only.

## Roadmap

1. **Bring-up complete** — touch, buttons, RTC, battery gauge, sensors, deep
   sleep (`esp_sleep`), `rtc_gpio_isolate`.
2. **UI framework** — activity stack, input events, settings in NVS.
3. **Library + EPUB** — scan SD, container/OPF parse, XHTML flow into paginated
   ink. Fonts from the SD path.
4. **Reading** — pagination, hyphenation, position persistence, page-turn
   latency budget (pre-render next page in PSRAM).
5. **Connectivity** — Wi-Fi raised only for an explicit sync, torn down on exit
   (never persistent); the power levers from `main.cpp` teardown.
