#!/bin/sh
# Build (and optionally flash) sticky-ink. Sources ESP-IDF from a fixed
# tool-state location so no pre-exported shell is required.
set -e

IDF_PATH="${IDF_PATH:-$HOME/.cache/esp-idf}"
export IDF_TOOLS_PATH="${IDF_TOOLS_PATH:-$HOME/.cache/espressif}"

# export.sh derives the venv name from the first python3 on PATH; the venv was
# built with 3.15, so make that interpreter win over the system 3.9.
if command -v python3.15 >/dev/null 2>&1; then
  PATH="$(dirname "$(command -v python3.15)"):$PATH"
  export PATH
fi

if [ ! -f "$IDF_PATH/export.sh" ]; then
  echo "ESP-IDF not found at $IDF_PATH" >&2
  echo "Install with: IDF_TOOLS_PATH=$IDF_TOOLS_PATH git clone -b v5.4 --recursive https://github.com/espressif/esp-idf.git $IDF_PATH && (cd $IDF_PATH && ./install.sh esp32s3)" >&2
  exit 1
fi

. "$IDF_PATH/export.sh" >/dev/null

cd "$(dirname "$0")/.."

case "${1:-build}" in
  build|flash|monitor) ./tools/check_pins.sh ;;
esac

case "${1:-build}" in
  build)
    idf.py set-target esp32s3
    idf.py build
    ;;
  flash)
    idf.py -p "${PORT:-/dev/cu.usbmodem*}" flash monitor
    ;;
  monitor)
    idf.py -p "${PORT:-/dev/cu.usbmodem*}" monitor
    ;;
  clean)
    idf.py fullclean
    ;;
  *)
    echo "usage: $0 [build|flash|monitor|clean]" >&2
    exit 2
    ;;
esac
