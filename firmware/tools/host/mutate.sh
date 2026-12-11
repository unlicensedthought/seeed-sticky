#!/bin/sh
# Mutation testing: each mutant must make tests.cpp fail. A mutant that
# survives is a hole in the tests, and the script exits non-zero.
set -u
cd "$(dirname "$0")"

CXX=${CXX:-clang++}
SRC=../../main

make -s tests || { echo "baseline build failed"; exit 1; }
if ! ./tests >/dev/null; then echo "baseline tests failed"; exit 1; fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
good=0
bad=0

mutate() {
  name=$1
  path=$2       # rotate.h, nav.h, home_layout.h, canvas.cpp, home.cpp
  from=$3
  to=$4

  rm -rf "$tmp/src"
  cp -R "$SRC" "$tmp/src"
  file="$tmp/src/$path"

  FROM="$from" TO="$to" perl -0pi -e 's/\Q$ENV{FROM}\E/$ENV{TO}/' "$file"

  if ! $CXX -std=c++17 -O1 -I"$tmp/src" -I. \
      tests.cpp screens.cpp "$tmp/src/canvas.cpp" "$tmp/src/home.cpp" \
      -o "$tmp/t" 2>"$tmp/err"; then
    echo "  $name: KILLED (build)"
    good=$((good + 1))
    return
  fi
  if "$tmp/t" >/dev/null 2>&1; then
    echo "  $name: SURVIVED"
    bad=$((bad + 1))
  else
    echo "  $name: killed"
    good=$((good + 1))
  fi
}

echo "mutation testing:"
mutate "pixel shift"       canvas.cpp    'const int shift = (3 - (x & 3)) * 2;' 'const int shift = (x & 3) * 2;'
mutate "clear white"       canvas.cpp    'if (tone == 3) pattern = 0xFF;' 'if (tone == 3) pattern = 0x00;'
mutate "text advance"      canvas.cpp    'const int advance = 6 * scale;' 'const int advance = 5 * scale;'
mutate "menu hit bound"    home_layout.h 'py <= kMenuY + 7 * kMenuScale + 8' 'py <= kMenuY - 1'
mutate "rotate 90"         rotate.h      '*dx = h - 1 - sy;' '*dx = sy;'
mutate "nav activate"      nav.h         'return screen == 0 ? menu + 1 : 0;' 'return screen == 0 ? menu : 0;'
mutate "home menu fixed"   home.cpp      'draw_menu(c, s.menu);' 'draw_menu(c, 0);'

echo "killed=$good survived=$bad"
[ "$bad" -eq 0 ]
