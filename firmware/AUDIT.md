# Audit — red team, mutations, unhooked / half-built

Session 2026-12-10. Scope: `main/` firmware and `tools/host/` simulator.

## Fixed this session

| Finding | Fix |
| --- | --- |
| Board never latched its own power — it would drop out shortly after boot | `board_power_latch()` drives `POWER_HOLD`/`POWER_LOCK` before anything else (matches Seeed `board_init`) |
| microSD rail left powered after boot with no SD driver to turn it off | `board_power_idle()` drops `SD_EN`, keeps `CS` high, idles mic/buzzer after panel bring-up |
| OK/Enter and touch did nothing; no way off Home | Real navigation: OK opens the selected item, OK/Back/tap returns home; menu hit-testing shares geometry with the renderer |
| Simulator had no orientation control | `O` cycles 0/90/180/270; window resizes; headless `SIM_ROT=` covers all four |
| Empty scaffolding dirs `main/ink`, `main/phosphene`, `main/ui` | Removed |
| Pin map could silently drift from Seeed's official values | `tools/check_pins.sh` static-asserts every pin/address against `pin_reference.h` at build time; it self-proves both ways (wrong reference blocked, wrong `pin_config.h` blocked, good map passes) |

## Tests and mutation testing

- `cd tools/host && make test` — canvas tone/packing, glyph metrics, menu hit-testing, rotation round-trip for all four angles, navigation math, every screen draws ink, menu selection and clock value change the frame, and an open/back flow.
- `make mutate` — 7 mutants (pixel shift, clear tone, text advance, menu bounds, 90° rotation, nav activate, fixed menu draw). **7/7 killed.** A surviving mutant is a tests hole and the target exits non-zero.
- `make web-test` — the wasm build loads, runs the scripted sequence through the exported entry points and **fails if any assertion in its report is false**. Proven both ways: 9/9 checks pass on the good build, and three mutants each fail it — `rebind()` removed from `sticky_rotate` (3 checks fail), `key_down` made a no-op (2 fail), and a touch hit-test that ignores the tapped point (1 fails).
- `make web-browser-test` — real Safari on the automation host. 12/12 checks pass, including three held button presses measured at 98/105/99 ms; the press-duration gate fails as it must when the hold drops to 5 ms (`durations=[13, 16, 18]`).
- `SIM_SELFTEST=1 SDL_VIDEODRIVER=dummy ./sim` and `SIM_ROT=0|90|180|270` — proves the simulator's draw/rotation pipeline runs headless, and that 90/270 give a real 480×800 canvas.

Three real bugs were found by running it rather than reading it, and all three are
fixed: the self-test entered rotation through the model instead of through
`sticky_rotate()` (so it passed when the entry point was broken — a test asserting
state it had created itself); the page left `frame` a 1×1 `ImageData` because the
canvas element already started at 800×480, so the frame copy overran it; and the
page still expected a global `Module` after the build moved to `MODULARIZE`.

## Unhooked / half-built — now built

| Row | Item | State |
| --- | --- | --- |
| `8bca549b` | GT911 touch, UP/DOWN/OK buttons, RTC, fuel gauge, SHT40, IMU | Built in `main/input.cpp`; polled in the app loop. Compile-proven only — no board attached |
| `8f9c15a6` | Device orientation 0/90/180/270 | Built: `Display::set_orientation`, portrait canvas and responsive home/screens; DOWN long-press cycles |
| `d2c9b8ee` | Font coverage | Lowercase maps to the uppercase face; `, ; ' " ! ? ( ) + = * _ < >` added |
| `bf8d39c3` | Library/Reader/Settings were host-only | Moved into `main/screens.cpp`; firmware draws them |
| `8fe665a2` | On-device validation | Still open: no Sticky board attached |

## Known deficiencies

- **Not verified on hardware.** Everything above the host harness is compile-and-link proof only. The simulator tests layout and logic, not the GT911 reset timing, panel orientation, or tone order on real glass.
- **Simulator is not silicon.** It models state (RTC, battery, sensors) and UI, not bus timing or refresh ghosting.
- Screens registry is host-only by design until the firmware gains input and screen state.
