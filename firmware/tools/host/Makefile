# Host preview harness — no ESP-IDF. Builds the same canvas/home sources the
# firmware uses, natively on the Mac.
CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -I../../main -I.
SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs)

DEVICE_SRCS := ../../main/canvas.cpp ../../main/home.cpp
HOST_SRCS := ../../main/screens.cpp

.PHONY: all viewer render sim tests test mutate web web-test web-browser-test run run-sim png clean

all: viewer render sim

tests: tests.cpp preview.h ../../main/screens.h ../../main/screens.cpp ../../main/nav.h ../../main/home_layout.h ../../main/rotate.h $(DEVICE_SRCS)
	$(CXX) $(CXXFLAGS) tests.cpp $(HOST_SRCS) $(DEVICE_SRCS) -o tests

test: tests
	./tests

mutate: tests
	sh ./mutate.sh

viewer: viewer.cpp preview.h ../../main/screens.h ../../main/screens.cpp $(DEVICE_SRCS)
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) viewer.cpp $(HOST_SRCS) $(DEVICE_SRCS) $(SDL_LIBS) -o viewer

sim: sim.cpp preview.h ../../main/screens.h ../../main/screens.cpp $(DEVICE_SRCS)
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) sim.cpp $(HOST_SRCS) $(DEVICE_SRCS) $(SDL_LIBS) -o sim

render: render.cpp preview.h ../../main/screens.h ../../main/screens.cpp $(DEVICE_SRCS)
	$(CXX) $(CXXFLAGS) render.cpp $(HOST_SRCS) $(DEVICE_SRCS) -o render

# Render every screen to PNG (BMP via us, then sips).
png: render
	@mkdir -p build
	@for i in 0; do ./render build/screen$$i.bmp $$i; sips -s format png build/screen$$i.bmp --out build/screen$$i.png >/dev/null; done
	@ls -l build/*.png

run: viewer
	./viewer 2

run-sim: sim
	./sim

# Browser SPA (wasm + SDL2 port). Needs emscripten: brew install emscripten
web:
	cd ../web && ./build.sh

# Headless proof of the wasm build: loads it, drives the scripted sequence and
# fails if any assertion in the report is false. Needs node.
web-test: web
	cd ../web && node web_selftest.mjs "$$(pwd)/build/sticky.js"

# Real-browser proof: builds, serves from the automation host's loopback and
# drives the page in Safari through safari-run. Needs the mini reachable.
web-browser-test: web
	cd ../web && ./web-test.sh

clean:
	rm -f viewer render sim tests
	rm -rf ../web/build
