#!/bin/sh
# Hot-reload preview: rebuild and relaunch the SDL viewer whenever the UI
# sources change. Operator-run dev loop, not a standing job.
set -e
cd "$(dirname "$0")"

watch_paths="../../main ../../main/canvas.cpp ../../main/home.cpp"

while true; do
  make -s viewer
  ./viewer 2 &
  pid=$!
  # Wait for either a source change or the viewer to exit.
  while kill -0 "$pid" 2>/dev/null; do
    sleep 0.5
    changed=0
    for p in $watch_paths; do
      if find "$p" -newer viewer -type f 2>/dev/null | grep -q .; then changed=1; fi
    done
    [ "$changed" = "1" ] && break
  done
  kill "$pid" 2>/dev/null || true
  wait "$pid" 2>/dev/null || true
done
