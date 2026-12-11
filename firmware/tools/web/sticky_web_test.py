#!/usr/bin/env python3
"""Real-browser test for the sticky-ink SPA, over a W3C WebDriver session.

Driven by safari-run on the automation host (`safari-run page` is this-Mac only,
so a remote run needs its own WebDriver client — this is it). It talks to
$SAFARI_WEBDRIVER_URL, holds each button press the way a person does, and fails
if any press was under 60 ms: a press that short can pass where a real one does
not, because Safari does not focus a button on mouse press.

Usage: sticky_web_test.py <url>
"""

import json
import os
import sys
import time
import urllib.error
import urllib.request

HOLD_MS = 90
MIN_PRESS_MS = 60.0

BASE = os.environ.get("SAFARI_WEBDRIVER_URL")
if not BASE:
    sys.exit("FAIL: SAFARI_WEBDRIVER_URL is not set (run under safari-run)")

SESSION = None
FAILS = []


def call(method, path, body=None, timeout=30):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(
        BASE + path, data=data, method=method,
        headers={"Content-Type": "application/json"},
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            raw = r.read()
    except urllib.error.HTTPError as e:
        # WebDriver puts the reason in the body; the status alone says nothing.
        raise SystemExit(f"FAIL: {method} {path} -> {e.code}: {e.read().decode()[:600]}")
    return json.loads(raw) if raw else {}


def check(name, ok, detail=""):
    print(("PASS: " if ok else "FAIL: ") + name + (f" — {detail}" if detail else ""))
    if not ok:
        FAILS.append(name)
    return ok


def new_session(name=None):
    """Open a session. The name must match the driver's browser exactly: the
    automation host serves Safari Technology Preview, not 'safari'."""
    global SESSION
    name = name or os.environ.get("STICKY_BROWSER", "Safari Technology Preview")
    body = {"capabilities": {"alwaysMatch": {
        "browserName": name,
        "safari:automaticInspection": False,
    }}}
    SESSION = call("POST", "/session", body, timeout=60)["value"]["sessionId"]


def delete_session():
    if SESSION:
        try:
            call("DELETE", f"/session/{SESSION}")
        except Exception:
            pass


def navigate(url):
    call("POST", f"/session/{SESSION}/url", {"url": url})


def execute(script, args=()):
    return call("POST", f"/session/{SESSION}/execute/sync",
                {"script": script, "args": list(args)})["value"]


def find(css):
    return call("POST", f"/session/{SESSION}/element",
                {"using": "css selector", "value": css})["value"][
        "element-6066-11e4-a52e-4f735466cecf"]


def rect(el):
    return call("GET", f"/session/{SESSION}/element/{el}/rect")["value"]


ELEMENT_KEY = "element-6066-11e4-a52e-4f735466cecf"


def pointer(action, origin, x=0, y=0, button=0):
    """One pointer action at an element-relative point.

    The origin is the element itself, not a viewport coordinate: the footer
    buttons sit below the fold on a small window, and a viewport coordinate
    there is simply out of bounds. An element origin lets the driver put the
    element in view first. x/y are offsets from the element's centre.
    """
    call("POST", f"/session/{SESSION}/actions", {"actions": [{
        "type": "pointer", "id": "mouse", "parameters": {"pointerType": "mouse"},
        "actions": [
            {"type": "pointerMove", "duration": 0, "origin": origin, "x": int(x),
             "y": int(y)},
            {"type": action, "button": button},
        ],
    }]})


def press(css):
    """A held press on an element's centre: down, hold, up.

    A press that is not held behaves differently from a human one — Safari does
    not focus a button on mouse press — so the hold is real and the page
    measures both edges.
    """
    el = find(css)
    origin = {ELEMENT_KEY: el}
    pointer("pointerDown", origin)
    time.sleep(HOLD_MS / 1000.0)
    pointer("pointerUp", origin)


def tap_canvas(css, cx, cy, cw, ch):
    """Tap canvas pixel (cx, cy) of a cw x ch canvas, through the element."""
    el = find(css)
    r = rect(el)
    origin = {ELEMENT_KEY: el}
    off_x = (cx / float(cw) - 0.5) * r["width"]
    off_y = (cy / float(ch) - 0.5) * r["height"]
    pointer("pointerDown", origin, off_x, off_y)
    time.sleep(HOLD_MS / 1000.0)
    pointer("pointerUp", origin, off_x, off_y)


def text(css):
    return execute("return document.querySelector(arguments[0]).textContent.trim()", [css])


def rows():
    return execute(
        "return [...document.querySelectorAll('#periph dd')].map(e=>e.textContent)")


def last_io(n=3):
    return execute(
        "return [...document.querySelectorAll('#io .l')].slice(-%d).map(e=>e.textContent)" % n)


def wait_for(script, tries=80, delay=0.25):
    """Poll a script until it is truthy. A page that never finishes booting must
    fail here rather than let every later check pass against an empty page."""
    for _ in range(tries):
        try:
            if execute(script):
                return True
        except SystemExit:
            raise
        except Exception:
            pass
        time.sleep(delay)
    return False


def set_window(width, height):
    call("POST", f"/session/{SESSION}/window/rect",
         {"x": 0, "y": 0, "width": width, "height": height})


def window_rect():
    return call("GET", f"/session/{SESSION}/window/rect")["value"]


def main():
    url = sys.argv[1] if len(sys.argv) > 1 else None
    if not url:
        sys.exit("usage: sticky_web_test.py <url>")

    new_session()
    try:
        set_window(1440, 1200)
        navigate(url)

        # 1. the page loaded and the wasm module booted.
        check("page url is the one we asked for",
              execute("return location.href") == url, execute("return location.href"))
        ready = wait_for(
            "const c = document.getElementById('screen');"
            "return !!c && !!c.getContext && !document.getElementById('boot')"
            " && document.querySelectorAll('#periph dd').length > 0")
        if ready:
            check("wasm boots, overlay clears, panels populate", True)
        else:
            stuck = execute("const b = document.getElementById('boot');"
                            "return b ? 'STUCK: ' + b.textContent "
                            ": document.querySelectorAll('#periph dd').length "
                            "+ ' peripheral rows'")
            check("wasm boots, overlay clears, panels populate", False, stuck)
        if not ready:
            return

        canvas = execute(
            "const c = document.getElementById('screen');"
            "return [c.width, c.height, c.getContext('2d')"
            ".getImageData(0,0,c.width,c.height).data.some(v=>v!==0)]")
        check("canvas is 800x480", canvas[0] == 800 and canvas[1] == 480, str(canvas[:2]))
        check("canvas has drawn pixels", bool(canvas[2]), str(canvas[2]))

        check("peripheral panel populated", len(rows()) >= 10, f"{len(rows())} rows")

        # 2. a held press on OK opens the selected item.
        execute("window.__stickyResetPresses()")
        before = last_io(1)
        press("#b-ok")
        after = last_io(1)
        check("held OK press opens a screen",
              any("OPEN" in s for s in after) and after != before,
              f"{before} -> {after}")

        # 3. back returns home.
        press("#b-back")
        check("held BACK press returns home", any("BACK" in s for s in last_io(2)),
              str(last_io(2)))

        # 4. DOWN moves the menu selection.
        press("#b-down")
        check("held DOWN press moves the selection", any("KEY DOWN" in s for s in last_io(1)),
              str(last_io(1)))

        # 5. rotation gives a real portrait canvas plus portrait ink.
        press("#rot")
        canvas = execute(
            "const c = document.getElementById('screen');"
            "return [c.width, c.height]")
        check("rotate gives a 480x800 canvas", canvas == [480, 800], str(canvas))
        painted = execute(
            "const c = document.getElementById('screen');"
            "const d = c.getContext('2d').getImageData(0,0,c.width,c.height).data;"
            "let n = 0;"
            "for (let i = 0; i < d.length; i += 4) {"
            "  if (d[i] !== 240 || d[i+1] !== 246 || d[i+2] !== 250) n++;"
            "}"
            "return n")
        check("portrait canvas painted ink", painted > 1000, f"{painted} non-paper px")

        # 6. a tap on the portrait menu row 1 opens READ. Canvas row 1 is
        # item_y(1)=306 on a 480x800 canvas; tap_canvas maps it into the element.
        tap_canvas("#screen", 42, 308, 480, 800)
        check("portrait tap opens the tapped item",
              any("OPEN" in s for s in last_io(2)), str(last_io(2)))

        # 7. every press the page saw was a real hold.
        presses = execute("return window.__stickyPresses")
        bad = [p for p in presses if p < MIN_PRESS_MS]
        check(f"all {len(presses)} presses held >= {MIN_PRESS_MS:.0f} ms",
              presses and not bad, f"durations={presses}")
    finally:
        delete_session()

    if FAILS:
        print(f"FAILED: {len(FAILS)} — {', '.join(FAILS)}")
        sys.exit(1)
    print("STICKY_WEB_BROWSER OK")


if __name__ == "__main__":
    main()
