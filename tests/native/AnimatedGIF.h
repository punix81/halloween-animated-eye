#pragma once
#include "SD.h"
#define LITTLE_ENDIAN_PIXELS 0
struct GIFFILE { void* fHandle; int32_t iSize, iPos; };
struct GIFDRAW {
  uint8_t* pPixels;
  uint16_t* pPalette;
  int16_t iX, iY, y, iWidth;
  uint8_t ucDisposalMethod, ucHasTransparency, ucTransparent, ucBackground;
};
inline int activeFile = -1;
inline bool drawTestRow = false;
class AnimatedGIF {
 public:
  using Open = void*(*)(const char*, int32_t*);
  using Close = void(*)(void*);
  using Read = int32_t(*)(GIFFILE*, uint8_t*, int32_t);
  using Seek = int32_t(*)(GIFFILE*, int32_t);
  using Draw = void(*)(GIFDRAW*);
  Close close_ = nullptr;
  Draw draw_ = nullptr;
  void* handle_ = nullptr;
  void begin(int) {}
  bool open(const char* path, Open open, Close close, Read, Seek, Draw draw) {
    attemptedFiles.emplace_back(path);
    int32_t size = 0;
    handle_ = open(path, &size); close_ = close; draw_ = draw;
    if (!handle_) return false;
    activeFile = static_cast<File*>(handle_)->index;
    return fakeFiles[activeFile].decodable;
  }
  void close() { if (close_ && handle_) close_(handle_); handle_ = nullptr; }
  int getCanvasWidth() const { return 240; }
  int getCanvasHeight() const { return 240; }
  int playFrame(bool, int* delay) {
    *delay = fakeFiles[activeFile].delayMs;
    if (drawTestRow) {
      uint8_t pixels[] = {1, 1}; uint16_t palette[] = {10, 20, 30};
      GIFDRAW row{pixels, palette, 0, 0, 0, 2, 2, 0, 1, 2};
      draw_(&row);
    }
    return fakeFiles[activeFile].frameResult;
  }
};
