#pragma once
#include <cstdint>
#include <vector>
#define GC9A01A_BLACK 0
inline std::vector<uint16_t> drawnPixels;
class Adafruit_GC9A01A {
 public:
  int16_t width() const { return 240; }
  int16_t height() const { return 240; }
  void fillScreen(uint16_t) {}
  void drawRGBBitmap(int16_t, int16_t, const uint16_t* pixels, int16_t count, int16_t) {
    drawnPixels.assign(pixels, pixels + count);
  }
};
