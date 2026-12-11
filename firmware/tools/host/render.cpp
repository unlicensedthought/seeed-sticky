// Headless render: draw a screen into the 2bpp canvas and write it to a BMP
// (no image library). Convert with `sips -s format png in.bmp --out out.png`.

#include <cstdint>
#include <cstdio>
#include <vector>

#include "canvas.h"
#include "preview.h"
#include "screens.h"
#include "ui_state.h"

namespace {

void put_u16(FILE* f, uint16_t v) {
  uint8_t b[2] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>(v >> 8)};
  std::fwrite(b, 1, 2, f);
}

void put_u32(FILE* f, uint32_t v) {
  uint8_t b[4] = {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                  static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 24) & 0xFF)};
  std::fwrite(b, 1, 4, f);
}

bool write_bmp(const char* path, const Canvas& c) {
  const int w = preview::kW;
  const int h = preview::kH;
  const int row_stride = ((w * 3) + 3) & ~3;  // BMP rows pad to 4 bytes
  const uint32_t image_size = static_cast<uint32_t>(row_stride) * h;

  std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3);
  preview::to_rgb(c, rgb.data());

  FILE* f = std::fopen(path, "wb");
  if (f == nullptr) return false;

  // BITMAPFILEHEADER
  std::fputc('B', f);
  std::fputc('M', f);
  put_u32(f, 54 + image_size);
  put_u16(f, 0);
  put_u16(f, 0);
  put_u32(f, 54);
  // BITMAPINFOHEADER
  put_u32(f, 40);
  put_u32(f, w);
  put_u32(f, h);
  put_u16(f, 1);
  put_u16(f, 24);
  put_u32(f, 0);  // BI_RGB
  put_u32(f, image_size);
  put_u32(f, 2835);
  put_u32(f, 2835);
  put_u32(f, 0);
  put_u32(f, 0);

  // Bottom-up rows, BGR order.
  std::vector<uint8_t> row(row_stride, 0);
  for (int y = h - 1; y >= 0; --y) {
    for (int x = 0; x < w; ++x) {
      const uint8_t* p = rgb.data() + (static_cast<size_t>(y) * w + x) * 3;
      row[x * 3 + 0] = p[2];
      row[x * 3 + 1] = p[1];
      row[x * 3 + 2] = p[0];
    }
    std::fwrite(row.data(), 1, row_stride, f);
  }
  std::fclose(f);
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  const char* path = (argc > 1) ? argv[1] : "build/home.bmp";
  const int screen = (argc > 2) ? std::atoi(argv[2]) : 0;

  std::vector<uint8_t> fb(preview::kFbBytes);
  Canvas canvas;
  canvas.bind(preview::kW, preview::kH, fb.data(), fb.size());
  screens::draw(screen, canvas, UiState{});

  if (!write_bmp(path, canvas)) {
    std::fprintf(stderr, "failed to write %s\n", path);
    return 1;
  }
  std::printf("wrote %s (screen=%s %dx%d)\n", path, screens::name(screen), preview::kW,
              preview::kH);
  return 0;
}
