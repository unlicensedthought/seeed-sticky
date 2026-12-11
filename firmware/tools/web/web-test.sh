#!/bin/sh
# One-command real-browser test of the SPA.
#
# Safari's automation host is the mini, and the SPA is served from the mini's own
# loopback: the SPA is a plain static site, and serving it there means the test
# needs no inbound port on this Mac (the macOS firewall blocks that, and nobody
# is there to answer its prompt).
set -e
cd "$(dirname "$0")"

MINI_PORT="${MINI_PORT:-8931}"
MINI_DIR="sticky-web"

./build.sh

echo "web: serving build/ from the mini's loopback on :$MINI_PORT"
ssh mini "mkdir -p ~/$MINI_DIR"
rsync -a --delete build/ "mini:~/$MINI_DIR/"
# Start it only if it is not already listening, so repeat runs reuse one server.
ssh mini "curl -s -o /dev/null -m 2 http://127.0.0.1:$MINI_PORT/index.html || \
  (cd ~/$MINI_DIR && nohup python3 -m http.server $MINI_PORT --bind 127.0.0.1 \
   >/tmp/sticky-web.log 2>&1 & sleep 1.5)"

# The test itself is copied over by --sync, so it runs from the mini's tree.
exec safari-run --host mini --sync . -- \
  python3 sticky_web_test.py "http://127.0.0.1:$MINI_PORT/index.html"
