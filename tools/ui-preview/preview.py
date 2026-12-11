#!/usr/bin/env python3
"""Render Buddy Orb's real display module on the host (g++ and Pillow).

Usage: python3 tools/ui-preview/preview.py /path/to/Adafruit-GFX-Library \
    [--arduinojson /path/to/ArduinoJson] [--output /tmp/buddy-orb-preview]
Example values are fictional; no device or network access is used.
"""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / 'firmware/BuddyOrb'
sys.path.insert(0, str(ROOT / 'tests'))
from run import arduinojson_path

ARDUINO = r'''
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#define PROGMEM
using std::min;
using std::max;
using std::isfinite;
class __FlashStringHelper;
class String : public std::string {
public: using std::string::string;
};
inline uint32_t millis() { return 120000; }
inline float radians(float degrees) { return degrees * 0.017453293f; }
'''
PRINT = r'''
#pragma once
#include "Arduino.h"
class Print {
public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  size_t println(const char* s) { return print(s) + write(10); }
  size_t print(const char* s) {
    size_t n = 0;
    while (*s) n += write(static_cast<uint8_t>(*s++));
    return n;
  }
};
'''
HARNESS = r'''#include <cstdio>
#include <ctime>
#include "app.h"
#include "hardware.h"
void save(const char* name) {
  FILE* f = fopen(name, "wb");
  fprintf(f, "P6\n240 240\n255\n");
  for (int y = 0; y < 240; ++y) for (int x = 0; x < 240; ++x) {
    uint16_t c = tft.getPixel(x, y);
    unsigned char rgb[] = {
      (unsigned char)(((c >> 11) & 31) * 255 / 31),
      (unsigned char)(((c >> 5) & 63) * 255 / 63),
      (unsigned char)((c & 31) * 255 / 31)};
    if ((x-120)*(x-120)+(y-120)*(y-120) > 120*120) memset(rgb, 0, 3);
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}
'''
MAIN = r'''
int main() {
  Crypto c;
  c.sourceTimestamp = time(nullptr) - 42;
  c.variationValide = true;
  strcpy(c.nom, "BITCOIN"); strcpy(c.symbole, "B");
  c.chf = 86432; c.usd = 97381; c.variation24h = 3.42;
  afficherCrypto(c); save("bitcoin.ppm");
  strcpy(c.nom, "ETHEREUM"); strcpy(c.symbole, "ETH");
  c.couleur = 0x63FD; c.chf = 2847; c.usd = 3208; c.variation24h = -1.28;
  afficherCrypto(c); save("ethereum.ppm");
  strcpy(c.nom, "RIPPLE"); strcpy(c.symbole, "xrp");
  c.chf = 0.6651; c.usd = 0.7707; c.variation24h = -2.72;
  afficherCrypto(c); save("ripple.ppm");
  strcpy(c.nom, "CARDANO"); strcpy(c.symbole, "ADA");
  c.chf = 0.1080; c.usd = 0.1251;
  afficherCrypto(c); save("cardano.ppm");
  strcpy(config.lieu, "NEUCHATEL");
  meteo.temperature = 18.6; meteo.ressenti = 17.2; meteo.code = 2;
  afficherMeteo(); save("meteo.ppm");
  meteo.temperature = -12.8; meteo.ressenti = -18.4; meteo.code = 75;
  strcpy(config.lieu, "La Chaux-de-Fonds");
  afficherMeteo(); save("neige.ppm");
  const int codes[] = {0, 1, 2, 3, 45, 48, 51, 56, 61, 66, 71, 77, 80, 85, 95, 99, -1};
  for (int code : codes) {
    meteo.code = code;
    afficherMeteo();
    char path[40]; snprintf(path, sizeof(path), "code-%d.ppm", code); save(path);
  }
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  struct tm heure = {};
  heure.tm_year = 126; heure.tm_mon = 11; heure.tm_mday = 11;
  heure.tm_hour = 22; heure.tm_min = 14; heure.tm_sec = 36; heure.tm_isdst = -1;
  mktime(&heure);
  strcpy(config.lieu, "Maison");
  dessinerFondHorloge(); actualiserHorloge(heure); save("horloge.ppm");
  heure.tm_hour = 12; heure.tm_min = 0; heure.tm_sec = 0;
  actualiserHorloge(heure); save("horloge-midi.ppm");
  strcpy(config.lieu, "ABCDEFGHIJKLMNOPQRSTUVW");
  meteo.temperature = 99.9; afficherMeteo(); save("long-location.ppm");
  strcpy(c.nom, "ABCDEFGHIJKLMNOPQRS"); strcpy(c.symbole, "XYZ");
  c.chf = 123456789; afficherCrypto(c); save("long-crypto.ppm");
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('gfx', type=Path, help='Adafruit GFX library directory')
    parser.add_argument('--arduinojson', type=Path)
    parser.add_argument('--output', type=Path, default=ROOT / 'docs/ui-preview')
    args = parser.parse_args()
    gfx = args.gfx.resolve()
    if (gfx / 'src/Adafruit_GFX.cpp').exists():
        gfx /= 'src'
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='buddy-orb-preview-') as directory:
        tmp = Path(directory)
        (tmp / 'Arduino.h').write_text(ARDUINO)
        (tmp / 'Print.h').write_text(PRINT)
        (tmp / 'SPI.h').write_text('#pragma once\ninline int SPI;\n')
        (tmp / 'Adafruit_GC9A01A.h').write_text('''
#pragma once
#include <Adafruit_GFX.h>
#define GC9A01A_BLACK 0x0000
#define GC9A01A_RED 0xF800
class Adafruit_GC9A01A : public GFXcanvas16 {
 public: Adafruit_GC9A01A(void*, int, int, int) : GFXcanvas16(240, 240) {}
};
''')
        for name in ('Adafruit_I2CDevice.h', 'Adafruit_SPIDevice.h'):
            (tmp / name).write_text('#pragma once\n')
        (tmp / 'preview.cpp').write_text(HARNESS + MAIN)
        subprocess.run(['g++', '-std=c++17', '-DARDUINO=100',
                        '-DARDUINOJSON_ENABLE_PROGMEM=0', '-DARDUINOJSON_ENABLE_ARDUINO_STRING=0',
                        '-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0', '-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',
                        '-I', str(tmp),
                        '-I', str(gfx), '-I', str(FIRMWARE),
                        '-I', str(arduinojson_path(args.arduinojson)),
                        str(gfx / 'Adafruit_GFX.cpp'), str(FIRMWARE / 'render.cpp'),
                        str(FIRMWARE / 'logic.cpp'), str(FIRMWARE / 'state.cpp'),
                        str(tmp / 'preview.cpp'), '-o', str(tmp / 'preview')], check=True)
        subprocess.run([str(tmp / 'preview')], cwd=tmp, check=True)
        for path in tmp.glob('*.ppm'):
            Image.open(path).save(args.output / (path.stem + '.png'))
    names = ('bitcoin', 'ethereum', 'meteo', 'neige')
    board = Image.new('RGB', (1080, 342), '#060a15')
    draw = ImageDraw.Draw(board)
    draw.text((24, 15), 'BUDDY ORB / INTERFACE CYBERPUNK / 240 x 240', fill='#47e9ff')
    for i, name in enumerate(names):
        board.paste(Image.open(args.output / f'{name}.png'), (24 + i * 264, 50))
        draw.text((24 + i * 264, 310), name.upper() + ' / DEMO', fill='#9ba9c3')
    board.save(args.output / 'apercu.png')
    print(args.output / 'apercu.png')


if __name__ == '__main__':
    main()
