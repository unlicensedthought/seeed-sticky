#!/bin/sh
# Pin-map drift check. Proves itself both ways: the real map must compile, and
# a deliberately wrong reference value must fail to compile.
set -e
cd "$(dirname "$0")"

CXX=${CXX:-clang++}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

$CXX -std=c++17 -I. -I../main check_pins.cpp -o "$tmp/check"
"$tmp/check"

# Negative proof: mutate the reference and require the build to fail.
cp pin_reference.h "$tmp/pin_reference.h"
FROM='power_hold = 45' TO='power_hold = 99' \
  perl -0pi -e 's/\Q$ENV{FROM}\E/$ENV{TO}/' "$tmp/pin_reference.h"
if $CXX -std=c++17 -I"$tmp" -I. -I../main check_pins.cpp -o "$tmp/bad" 2>/dev/null; then
  echo "pin check SELF-TEST FAILED: a wrong pin compiled" >&2
  exit 1
fi

echo "pin map OK (drift check blocks a wrong pin)"
