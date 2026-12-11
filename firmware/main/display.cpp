#include "display.h"

#include <cstring>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "epaper_panel.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"
#include "rotate.h"

namespace {

constexpr int kNativeW = 800;
constexpr int kNativeH = 480;
constexpr size_t kStride = kNativeW / 4;
constexpr size_t kFbBytes = kStride * kNativeH;
constexpr char kTag[] = "ink.display";

inline uint8_t get_tone(const uint8_t* fb, int x, int y) {
  const uint8_t b = fb[static_cast<size_t>(y) * kStride + (x >> 2)];
  return static_cast<uint8_t>((b >> ((3 - (x & 3)) * 2)) & 0x03U);
}

inline void put_tone(uint8_t* fb, int x, int y, uint8_t tone) {
  uint8_t* row = fb + static_cast<size_t>(y) * kStride;
  const int byte = x >> 2;
  const int shift = (3 - (x & 3)) * 2;
  row[byte] = static_cast<uint8_t>((row[byte] & ~(0x03U << shift)) | ((tone & 0x03U) << shift));
}

}  // namespace

esp_err_t Display::init() {
  if (panel_ != nullptr) return ESP_OK;

  gpio_config_t power = {};
  power.pin_bit_mask = 1ULL << PIN_EPD_EN;
  power.mode = GPIO_MODE_OUTPUT;
  power.pull_up_en = GPIO_PULLUP_DISABLE;
  power.pull_down_en = GPIO_PULLDOWN_DISABLE;
  power.intr_type = GPIO_INTR_DISABLE;
  esp_err_t err = gpio_config(&power);
  if (err != ESP_OK) return err;
  gpio_set_level(static_cast<gpio_num_t>(PIN_EPD_EN), 1);
  vTaskDelay(pdMS_TO_TICKS(100));

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_EPD_MOSI;
  bus.miso_io_num = PIN_EPD_MISO;
  bus.sclk_io_num = PIN_EPD_CLK;
  // Every unused data pin must be -1: a zero here would claim GPIO0, which is
  // the sensor I2C clock.
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.data4_io_num = -1;
  bus.data5_io_num = -1;
  bus.data6_io_num = -1;
  bus.data7_io_num = -1;
  bus.max_transfer_sz = kFbBytes;
  err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "spi_bus_initialize: %s", esp_err_to_name(err));
    return err;
  }

  spi_device_handle_t spi = nullptr;
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = 10 * 1000 * 1000;
  dev.mode = 0;
  dev.spics_io_num = PIN_EPD_CS;
  dev.flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE;
  dev.queue_size = 4;
  err = spi_bus_add_device(SPI2_HOST, &dev, &spi);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "spi_bus_add_device: %s", esp_err_to_name(err));
    return err;
  }

  seeed_epaper_panel_config_t cfg = {};
  cfg.spi_handle = spi;
  cfg.pin_cs = static_cast<gpio_num_t>(PIN_EPD_CS);
  cfg.pin_dc = static_cast<gpio_num_t>(PIN_EPD_DC);
  cfg.pin_rst = static_cast<gpio_num_t>(PIN_EPD_RST);
  cfg.pin_busy = static_cast<gpio_num_t>(PIN_EPD_BUSY);
  cfg.pin_enable = GPIO_NUM_NC;
  cfg.busy_timeout_ms = 30000;
  cfg.reset_low_ms = 20;
  cfg.reset_high_ms = 10;
  cfg.busy_level = 0;
  cfg.busy_level_valid = true;
  cfg.enable_level = 1;
  cfg.enable_level_valid = true;
  cfg.manual_cs = false;
  cfg.mirror_x = true;

  seeed_epaper_panel_handle_t panel = nullptr;
  err = seeed_epaper_new_panel(SEEED_EPAPER_PANEL_SSD1677, &cfg, &panel);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "new_panel: %s", esp_err_to_name(err));
    return err;
  }
  panel_ = panel;

  seeed_epaper_panel_model_t model;
  if (seeed_epaper_panel_get_model(panel, &model) == ESP_OK) {
    ESP_LOGI(kTag, "panel detected: %s",
             model == SEEED_EPAPER_PANEL_SSD2677 ? "SSD2677" : "SSD1677");
  }

  fb_ = static_cast<uint8_t*>(heap_caps_malloc(kFbBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  rot_ = static_cast<uint8_t*>(heap_caps_malloc(kFbBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (fb_ == nullptr || rot_ == nullptr) {
    ESP_LOGE(kTag, "framebuffer alloc failed");
    if (fb_) heap_caps_free(fb_);
    if (rot_) heap_caps_free(rot_);
    fb_ = rot_ = nullptr;
    return ESP_ERR_NO_MEM;
  }

  canvas_.bind(kNativeW, kNativeH, fb_, kFbBytes);
  canvas_.clear(3);
  orientation_ = 0;
  cw_ = kNativeW;
  ch_ = kNativeH;
  return ESP_OK;
}

esp_err_t Display::set_orientation(int degrees) {
  if (fb_ == nullptr) return ESP_ERR_INVALID_STATE;
  int rot = ((degrees % 360) + 360) % 360;
  rot = (rot / 90) * 90;
  const bool portrait = rot == 90 || rot == 270;
  cw_ = portrait ? kNativeH : kNativeW;
  ch_ = portrait ? kNativeW : kNativeH;
  canvas_.bind(cw_, ch_, fb_, kFbBytes);
  canvas_.clear(3);
  orientation_ = rot;
  ESP_LOGI(kTag, "orientation %d (%dx%d canvas)", rot, cw_, ch_);
  return ESP_OK;
}

esp_err_t Display::flush() {
  if (panel_ == nullptr || fb_ == nullptr || rot_ == nullptr) return ESP_ERR_INVALID_STATE;

  // Rotate the canvas into the panel's native 800x480 surface. The panel itself
  // is mounted 180 degrees from the canvas, so the final write is flipped.
  for (int sy = 0; sy < ch_; ++sy) {
    for (int sx = 0; sx < cw_; ++sx) {
      int dx = 0;
      int dy = 0;
      rotate::to_display(orientation_, sx, sy, cw_, ch_, &dx, &dy);
      const int px = kNativeW - 1 - dx;
      const int py = kNativeH - 1 - dy;
      put_tone(rot_, px, py, get_tone(fb_, sx, sy));
    }
  }

  const seeed_epaper_area_t full = {0, 0, static_cast<uint16_t>(kNativeW),
                                    static_cast<uint16_t>(kNativeH)};
  esp_err_t err = seeed_epaper_panel_write_bitmap_gray4(
      static_cast<seeed_epaper_panel_handle_t>(panel_), &full, rot_, kStride);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "write_bitmap_gray4: %s", esp_err_to_name(err));
    return err;
  }
  err = seeed_epaper_panel_commit(static_cast<seeed_epaper_panel_handle_t>(panel_), &full,
                                  SEEED_EPAPER_REFRESH_GRAY4);
  if (err != ESP_OK) {
    ESP_LOGE(kTag, "commit gray4: %s", esp_err_to_name(err));
  }
  return err;
}
