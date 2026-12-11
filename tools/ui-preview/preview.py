#!/usr/bin/env python3
"""Render the sketch's actual GFX functions on the host (g++ and Pillow).

Usage: python3 tools/ui-preview/preview.py /path/to/Adafruit-GFX-Library
Example values are fictional; no device or network access is used.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]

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
  size_t print(const char* s) {
    size_t n = 0;
    while (*s) n += write(static_cast<uint8_t>(*s++));
    return n;
  }
};
'''
HARNESS = r'''
#include <cstdio>
#include <ctime>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#define GC9A01A_ORANGE 0xFD20
const int GIF_LOOPS_PER_FILE = 5, METEO_DUREE_MS = 30000, HEURE_DUREE_MS = 10000;
const int CRYPTO_ID_MAX = 32, CRYPTO_NOM_MAX = 20, CRYPTO_SYMBOLE_MAX = 4;
const int CRYPTO_DUREE_MS = 30000;
const uint32_t CRYPTO_MAX_AGE_MS = 900000;
bool cryptoErreurReseau = false;
char cryptoEtat[24] = "TEST";
GFXcanvas16 tft(240, 240);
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
    parser.add_argument('--output', type=Path, default=ROOT / 'docs/ui-preview')
    args = parser.parse_args()
    gfx = args.gfx.resolve()
    if (gfx / 'src/Adafruit_GFX.cpp').exists():
        gfx /= 'src'
    source = (ROOT / 'halloween_Globe_eye.ino').read_text()
    # Extract unchanged declarations and drawing code from the firmware.
    declarations = source[source.index('struct Configuration {'):source.index('// Cryptomonnaies creees')]
    declarations = declarations.replace('uint32_t meteoProchaineTentativeMs = 0;', '')
    drawing = source[source.index('const char* libelleMeteo('):source.index('bool recupererMeteo()')]
    clock = source[source.index('int32_t decalageHoraire('):source.index('bool memoriserFuseauHoraire(')]
    money = source[source.index('void formaterMontant('):source.index('bool appliquerCoursCrypto(')]
    crypto = source[source.index('void afficherStatutCrypto('):source.index('void afficherCryptoTransition(')]
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='buddy-eye-preview-') as directory:
        tmp = Path(directory)
        (tmp / 'Arduino.h').write_text(ARDUINO)
        (tmp / 'Print.h').write_text(PRINT)
        for name in ('Adafruit_I2CDevice.h', 'Adafruit_SPIDevice.h'):
            (tmp / name).write_text('#pragma once\n')
        (tmp / 'preview.cpp').write_text(HARNESS + declarations + clock + drawing + money + crypto + MAIN)
        subprocess.run(['g++', '-std=c++17', '-DARDUINO=100', '-I', str(tmp),
                        '-I', str(gfx), str(gfx / 'Adafruit_GFX.cpp'),
                        str(tmp / 'preview.cpp'), '-o', str(tmp / 'preview')], check=True)
        subprocess.run([str(tmp / 'preview')], cwd=tmp, check=True)
        for path in tmp.glob('*.ppm'):
            Image.open(path).save(args.output / (path.stem + '.png'))
    names = ('bitcoin', 'ethereum', 'meteo', 'neige')
    board = Image.new('RGB', (1080, 342), '#060a15')
    draw = ImageDraw.Draw(board)
    draw.text((24, 15), 'BUDDY EYE / INTERFACE CYBERPUNK / 240 x 240', fill='#47e9ff')
    for i, name in enumerate(names):
        board.paste(Image.open(args.output / f'{name}.png'), (24 + i * 264, 50))
        draw.text((24 + i * 264, 310), name.upper() + ' / DEMO', fill='#9ba9c3')
    board.save(args.output / 'apercu.png')
    print(args.output / 'apercu.png')


if __name__ == '__main__':
    main()
