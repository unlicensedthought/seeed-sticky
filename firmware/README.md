# sticky-ink

A from-scratch e-reader firmware for the **Seeed reTerminal Sticky** (ESP32-S3),
built to be *ours* — not a fork. CrossPoint, the factory firmware, and the
official Seeed/Espressif docs are **reference and inspiration**; the application
architecture, the ink/UI system and everything above the hardware driver line are
written here.

## Status — session 1 foundation

- [x] ESP-IDF v5.4 project, `esp32s3`, 32 MB flash, 8 MB octal PSRAM
- [x] Power latch (`POWER_HOLD`/`POWER_LOCK`) at boot — without it the board drops its own power
- [x] Hardware bring-up: panel power, SPI2, auto-detected SSD1677/SSD2677
- [x] 2bpp / 4-gray framebuffer in PSRAM + 180° rotation + gray4 full refresh
- [x] Phosphene ink system (tone roles, spatial + type tokens)
- [x] Built-in 5x7 bitmap font + text renderer
- [x] First home screen (wordmark, clock, phosphene field, battery)
- [x] Interactive simulator: display + peripheral/I-O panels + clickable buttons, OK/touch navigation, 0/90/180/270 orientation
- [x] Browser SPA: the same simulator as a wasm page, with the device's portrait canvas and held-press browser test
- [x] Host tests + mutation testing (`make test`, `make mutate`)
- [x] Web tests: headless (`make web-test`) and real Safari (`make web-browser-test`)
- [x] SD/mic/buzzer rails idled after panel bring-up
- [x] Build-time pin-map drift check (`tools/check_pins.sh`, self-proving)
- [x] Touch (GT911), UP/DOWN/OK buttons, RTC, fuel gauge, SHT40 and IMU wired into the app loop (compile-proven; no board attached)
- [x] Device-side orientation 0/90/180/270: portrait canvas, responsive home/screens, DOWN long-press cycles
- [x] Font: lowercase renders as capitals (uppercase face); punctuation added
- [ ] On-device validation of input mapping, panel rotation and tone order
- [ ] Activity/screen framework, settings persistence
- [ ] EPUB engine: container, OPF, XHTML → layout → paginated ink
- [ ] Library, sync (Wi-Fi only on demand, torn down on exit), sleep/partial refresh

## Hardware layer

`components/` vendors Seeed's official driver components unchanged
(`seeed_epaper`, `gt911`, `bq27220`, `pcf8563`, `debug_logging`) — these are the
hardware API (MIT/Apache). Everything above them in `main/` is ours.

## Build

The toolchain lives outside the repo. This project expects:

- ESP-IDF **v5.4**
- `IDF_TOOLS_PATH=~/.cache/espressif`

```sh
./tools/build.sh            # build
./tools/build.sh flash      # build + flash + monitor (set PORT to override)
```

`tools/build.sh` sources ESP-IDF itself, so no pre-exported shell is needed.

## Preview on the Mac (no board)

`tools/host/` builds the **same** canvas/home sources natively and shows the
exact 2bpp frame the panel would get.

```sh
cd tools/host
make          # build both the SDL viewer and the headless renderer
make run      # SDL window, nearest-neighbour INTEGER scaling (keys 1/2/3)
make run-sim  # interactive simulator: display + peripheral/I-O panels + clickable buttons
make test     # host tests
make mutate   # mutation testing (every mutant must be killed)
make png      # build/screen0.png (BMP via us, then sips)
./dev.sh      # hot-reload: rebuild + relaunch on any UI source change
```

- **Viewer** (`viewer.cpp`): SDL2, texture filtered nearest, integer scale that
  fits the window and letterboxes the rest; `1/2/3` set scale, `←/→` cycle
  screens, `R` redraw, `Q/Esc` quit.
- **Simulator** (`sim.cpp`, `make run-sim`): device display centre, peripheral
  status and data-I/O log sides, clickable UP/DOWN/OK. `Enter`/OK opens the
  selected item, `B`/tapping the screen goes back, `O` cycles orientation,
  arrows move the menu, `Q/Esc` quits.
- **Browser viewport** (`viewer.html`): open it and the PNG shows at `image-rendering: pixelated`
  in 1x/2x/3x — handy for screenshots or sharing.
- Screens live in `screens.cpp`; add one and both front-ends pick it up.

Device behaviour — buttons, touch hit-testing, ticking, the I/O log — lives once
in `sim_model.h`, and every front-end drives that same object, so the desktop
simulator and the browser SPA cannot disagree about what the device does.

This is where layout, packing and (later) pagination bugs are caught — QEMU and
Wokwi cannot see any of it.

## Browser SPA

The same simulator runs as a web page: the identical sources compiled to wasm
with Emscripten's SDL2 port, with the display, the peripheral/data-I/O panels and
the clickable UP/DOWN/OK/ROTATE buttons.

```sh
cd tools/web
./build.sh              # -> build/index.html + build/sticky.js + build/sticky.wasm
cd ../host && make web-test          # headless: drives the scripted sequence, checks every claim
cd ../host && make web-browser-test  # real Safari on the automation host, held presses measured
```

Orientation here follows the **device**, not the desktop viewer: 90/270 give a
real 480×800 canvas with the stacked portrait menu, so the portrait layout is
what the browser exercises. Clicking the screen sends a real tap mapped back
through the integer scale, and holding DOWN for a second rotates, exactly as on
the glass.

`web-test` loads the wasm, runs the self-test and fails if any assertion in its
report is false. `web-browser-test` additionally proves it in a real browser: it
serves the build from the automation host's own loopback (no inbound port on
this Mac) and drives the page through `safari-run`, holding every button press
and **failing if any press was under 60 ms** — a press that short can pass where
a real one does not, because Safari does not focus a button on mouse press. The
gate is proven both ways: with the hold at 5 ms the run fails with
`durations=[13, 16, 18]`; at 90 ms it passes with `[98, 105, 99]`.

Requires `emscripten` (`brew install emscripten`) for the build and `node` for
the headless test.


## Phosphene → 4-gray

The panel has no colour. Phosphene's tokens become **tone roles**, not hues:

| Phosphene role | Tone | Use |
| --- | --- | --- |
| `ink` | 0 (black) | primary text, solid marks |
| `accent` (cyan) | 1 (dark gray) | rules, active state, field core |
| `muted` (meta) | 2 (light gray) | labels, secondary rules, field rim |
| `ground` | 3 (white) | paper |

The hierarchy survives; the hue cannot. Dark treatment is reserved for the home
hero/sleep screen; reading body stays light (white paper, black ink) to avoid
ghosting and slow refresh.

See `ARCHITECTURE.md` for the layer map and roadmap.
