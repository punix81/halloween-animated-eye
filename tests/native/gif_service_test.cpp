#include "app.h"
#include "Arduino.h"
#include "hardware.h"
#include "AnimatedGIF.h"
#include <cassert>
#include <cstdio>
uint32_t fakeMs = 0;
Adafruit_GC9A01A tft;
uint32_t infoCalledMs = 0;
int errors = 0, clockCalls = 0;
bool abortWeather = false, abortCrypto = false;
bool boutonTactilePresse() { return false; }
void afficherErreur(const char*, const char*) { errors++; }
bool afficherMeteoTransition() { infoCalledMs = millis(); return abortWeather; }
bool afficherHeureTransition() { clockCalls++; return false; }
bool afficherCryptoTransition(Crypto&, uint32_t) { return abortCrypto; }
int main() {
  // A bad first GIF must not prevent the rest of the SD card from playing.
  fakeFiles = {{"/a.gif", false, 0, 0}, {"/b.gif", true, -1, 0}, {"/c.gif", true, 0, 80}};
  initialiserGIFs();
  assert(activeFile == 1 && attemptedFiles.size() == 2 && errors == 0);
  jouerAnimations();
  assert(activeFile == 2 && errors == 0); // Decode error skips b.gif.
  config.bouclesParGif = 1;
  nombreCryptos = 0;
  drawTestRow = true;
  jouerAnimations();
  assert(infoCalledMs >= 80); // The last frame's requested duration was honored.
  assert(drawnPixels.size() == 2 && drawnPixels[0] == 20 && drawnPixels[1] == 20);
  // No transparency flag: palette index 1 must not be replaced by background 2.
  assert(activeFile == 1);
  // A press in one window skips all following information windows.
  jouerAnimations(); // b decode error -> c
  abortWeather = true; clockCalls = 0;
  jouerAnimations();
  assert(clockCalls == 0);
  jouerAnimations(); // b decode error -> c
  abortCrypto = true; nombreCryptos = 1; infoCalledMs = 0;
  jouerAnimations();
  assert(infoCalledMs == 0 && clockCalls == 0);
  puts("OK: real GIF service, unreadable first file, decode error, last-frame delay, opaque disposal");
}
