#pragma once

// Snapshot of Seeed's official reTerminal Sticky pin map, for the build-time
// drift check. Source: OSHW-reTerminal-Sticky, examples/esp-idf,
// peripherals/main/pin_config.h. Change this only from that source, never to
// match a value that drifted in main/pin_config.h.
namespace ref {

constexpr int power_btn = 4;
constexpr int power_hold = 45;
constexpr int power_lock = 46;
constexpr int external_power = 9;
constexpr int bat_chg_en = 39;
constexpr int charge_state = 40;

constexpr int sensor_scl = 0;
constexpr int sensor_sda = 1;

constexpr int bfg_int = 7;
constexpr int btn_up = 5;
constexpr int btn_down = 6;
constexpr int buzzer = 48;

constexpr int mic_clk = 19;
constexpr int mic_data = 20;
constexpr int mic_en = 38;

constexpr int touch_scl = 2;
constexpr int touch_sda = 3;
constexpr int touch_en = 42;
constexpr int touch_int = 21;
constexpr int touch_rst = 41;

constexpr int epd_mosi = 14;
constexpr int epd_clk = 13;
constexpr int epd_miso = 12;
constexpr int epd_cs = 15;
constexpr int epd_dc = 16;
constexpr int epd_rst = 17;
constexpr int epd_busy = 18;
constexpr int epd_en = 47;

constexpr int sd_cs = 8;
constexpr int sd_detect = 11;
constexpr int sd_en = 10;

constexpr int bq27220_addr = 0x55;
constexpr int pcf8563_addr = 0x51;
constexpr int sht40_addr = 0x44;
constexpr int lsm6ds3_addr = 0x6A;

}  // namespace ref
