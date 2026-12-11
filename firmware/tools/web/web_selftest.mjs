// Headless proof for the wasm simulator.
//
// The self-test hook is only reachable once the emscripten runtime is up, so a
// build that fails to load produces no output at all. This harness turns that
// silence into a failure, then checks every claim in the report is actually
// true — a report that prints "portrait=0" must not pass.

const path = process.argv[2];
if (!path) {
  console.error("usage: web_selftest.mjs <sticky.js>");
  process.exit(2);
}

const factory = (await import(path)).default;
if (typeof factory !== "function") {
  console.error("SELFTEST FAIL: sticky.js did not export the module factory");
  process.exit(3);
}

const withTimeout = (p, ms, what) =>
  Promise.race([
    p,
    new Promise((_, rej) => setTimeout(() => rej(new Error(`timeout: ${what}`)), ms)),
  ]);

let mod;
try {
  mod = await withTimeout(factory(), 20000, "runtime init");
} catch (err) {
  console.error(`SELFTEST FAIL: runtime never started (${err.message})`);
  process.exit(4);
}

const read = (p) => (typeof p === "number" ? mod.UTF8ToString(p) : String(p));
const line = read(mod._sticky_selftest());
console.log(line);

const checks = {
  "report is OK": /STICKY_WEB_SELFTEST OK/.test(line),
  "opened a screen": /open=1/.test(line),
  "returned home": /back=1/.test(line),
  "landscape canvas drew ink": /(^|\s)ink=\d+/.test(line) && !/\sink=0(\s|$)/.test(line),
  "rotation gave a real portrait canvas": /portrait=1/.test(line),
  "portrait canvas drew ink": /(^|\s)pink=\d+/.test(line) && !/\spink=0(\s|$)/.test(line),
  "portrait tap opened a screen": /ptap=1/.test(line),
  "tap off-menu on a screen went home": /pback=1/.test(line),
  "canvas is 480x800 after rotate": /canvas=480x800/.test(line),
};

let bad = 0;
for (const [name, pass] of Object.entries(checks)) {
  if (!pass) {
    console.error(`SELFTEST FAIL: ${name}`);
    ++bad;
  }
}
if (bad) {
  console.error(`SELFTEST FAILED: ${bad} check(s)`);
  process.exit(1);
}
console.log(`SELFTEST OK: ${Object.keys(checks).length} checks`);
