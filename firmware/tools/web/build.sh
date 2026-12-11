#!/bin/sh
# Build the browser SPA: compile the same canvas/home/screens sources the
# firmware uses to wasm with Emscripten's SDL2 port, plus the page.
#
# Orientation in the browser is the device's (a real 480x800 portrait canvas),
# not the desktop viewer's rotated image.
set -e
cd "$(dirname "$0")"

EMCXX="${EMCXX:-em++}"
command -v "$EMCXX" >/dev/null 2>&1 || {
  echo "web: em++ not found (brew install emscripten)" >&2
  exit 1
}

SRCS="sim_web.cpp ../../main/canvas.cpp ../../main/home.cpp ../../main/screens.cpp"
OUT="build/sticky.js"

mkdir -p build

# shellcheck disable=SC2086
"$EMCXX" -std=c++17 -O2 -Wall -Wextra \
  -I../../main -I../host \
  -sUSE_SDL=2 \
  -sALLOW_MEMORY_GROWTH=0 \
  -sINITIAL_MEMORY=67108864 \
  -sENVIRONMENT=web,node \
  -sMODULARIZE=1 \
  -sEXPORT_NAME=StickyModule \
  -sEXIT_RUNTIME=0 \
  -sEXPORTED_FUNCTIONS='["_sticky_init","_sticky_width","_sticky_height","_sticky_rot","_sticky_frame","_sticky_state_json","_sticky_key","_sticky_back","_sticky_touch","_sticky_rotate","_sticky_tick","_sticky_selftest","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["ccall","cwrap","HEAPU8","UTF8ToString"]' \
  -o "$OUT" $SRCS

cp index.html build/index.html
echo "web: built $(pwd)/build/index.html"
