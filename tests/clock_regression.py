#!/usr/bin/env python3
"""Check the sketch's timezone logic against real DST boundaries.

Usage: python3 tests/clock_regression.py /path/to/ArduinoJson
Requires Python, g++ and ArduinoJson 7. No network or hardware is used.
"""
import argparse
from datetime import datetime, timezone
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

HARNESS = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "timezone_rules.h"
'''
TRANSITION_STUBS = r'''
struct ConfigurationTest {
  bool wifiConfiguree = true;
  uint32_t dureeHeureMs = 10000;
  char lieu[24] = "Maison";
} config; // Deliberately no weather display setting: clock must be independent.
uint32_t fakeMs = 0;
uint32_t millis() { return fakeMs; }
void delay(uint32_t ms) { fakeMs += ms; }
const uint32_t TOUCH_POLL_MS = 10;
bool ntpOK = true, wifiOK = true;
int networkCalls = 0, clockFrames = 0, errorFrames = 0;
bool heureSynchronisee() { return ntpOK; }
bool assurerWiFi(uint16_t) { return wifiOK; }
bool assurerHeure(uint16_t) { return ntpOK = true; }
bool boutonTactilePresse() { return false; }
bool recupererMeteo() {
  networkCalls++;
  JsonDocument data;
  data["timezone"] = "UTC"; data["utc_offset_seconds"] = 0;
  return memoriserFuseauHoraire(data.as<JsonObjectConst>(), time(nullptr), millis());
}
const uint16_t HUD_MAGENTA = 0, HUD_BLANC = 0, HUD_GRIS = 0, HUD_ROUGE = 0;
const int FreeSansBold9pt7b = 0, FreeSansBold18pt7b = 0;
void dessinerFondHorloge() { clockFrames++; }
void actualiserHorloge(const struct tm&) {}
void dessinerCadreHUD(const char*, uint16_t) { errorFrames++; }
template<class... Args> void texteHUD(Args...) {}
template<class... Args> void afficherTexteCentre(Args...) {}
struct Logger { template<class... Args> void printf(const char*, Args...) {} } Serial;
'''

TESTS = r'''
void checkTime(time_t utc, int hour, int minute, int second, int dst, int offset) {
  struct tm value;
  assert(localtime_r(&utc, &value));
  assert(value.tm_hour == hour && value.tm_min == minute && value.tm_sec == second);
  assert(value.tm_isdst == dst);
  assert(decalageHoraire(value) == offset);
}
int main() {
  JsonDocument doc;
  auto load = [&](const char* zone, int offset, time_t now) {
    doc.clear(); doc["timezone"] = zone; doc["utc_offset_seconds"] = offset;
    return memoriserFuseauHoraire(doc.as<JsonObjectConst>(), now, 2000);
  };
  // Coordinate lookup gives Europe/Zurich; POSIX rules must handle DST offline.
  assert(load("Europe/Zurich", 3600, WINTER));
  assert(fuseau.regleComplete && fuseauDisponible(UINT32_MAX));
  checkTime(WINTER, 13, 0, 0, 0, 3600);
  checkTime(SUMMER, 14, 0, 0, 1, 7200);
  checkTime(SPRING_BEFORE, 1, 59, 59, 0, 3600);
  checkTime(SPRING_AFTER, 3, 0, 0, 1, 7200);
  checkTime(AUTUMN_BEFORE, 2, 59, 59, 1, 7200);
  checkTime(AUTUMN_AFTER, 2, 0, 0, 0, 3600);
  assert(load("Europe/Zurich", 7200, SUMMER));
  assert(fuseau.regleComplete);
  assert(load("Asia/Kathmandu", 20700, WINTER));
  checkTime(WINTER, 17, 45, 0, 0, 20700);
  assert(load("Asia/Kolkata", 19800, WINTER));
  checkTime(WINTER, 17, 30, 0, 0, 19800);
  assert(load("America/St_Johns", -12600, WINTER));
  checkTime(WINTER, 8, 30, 0, 0, -12600);
  assert(load("America/New_York", -18000, WINTER));
  checkTime(WINTER, 7, 0, 0, 0, -18000);
  checkTime(SUMMER, 8, 0, 0, 1, -14400);
  assert(load("Australia/Sydney", 39600, WINTER));
  checkTime(WINTER, 23, 0, 0, 1, 39600);
  checkTime(SUMMER, 22, 0, 0, 0, 36000);
  assert(load("UTC", 0, WINTER));
  checkTime(WINTER, 12, 0, 0, 0, 0);

  // Unknown zones or exceptions use the API's offset for up to one hour.
  assert(load("Unknown/Zone", 20700, WINTER));
  assert(!fuseau.regleComplete);
  checkTime(WINTER, 17, 45, 0, 0, 20700);
  assert(fuseauDisponible(2000 + FUSEAU_OFFSET_MAX_MS));
  assert(!fuseauDisponible(2001 + FUSEAU_OFFSET_MAX_MS));
  assert(load("Europe/Zurich", 10800, WINTER));
  assert(!fuseau.regleComplete);
  checkTime(WINTER, 15, 0, 0, 0, 10800);
  // Before NTP, retain the authoritative offset rather than unchecked rules.
  assert(load("Europe/Zurich", 3600, 0));
  assert(!fuseau.regleComplete);
  checkTime(WINTER, 13, 0, 0, 0, 3600);

  const char* invalid[] = {
    "{}", R"({"timezone":"Europe/Zurich"})",
    R"({"timezone":"Europe/Zurich","utc_offset_seconds":"3600"})",
    R"({"timezone":"Europe/Zurich","utc_offset_seconds":null})",
    R"({"timezone":"Europe/Zurich","utc_offset_seconds":50401})",
    R"({"timezone":"Europe/Zurich","utc_offset_seconds":-43201})",
    R"({"timezone":"Europe/Zurich","utc_offset_seconds":1})",
    R"({"timezone":"","utc_offset_seconds":0})"
  };
  for (const char* json : invalid) {
    assert(!deserializeJson(doc, json));
    assert(!memoriserFuseauHoraire(doc.as<JsonObjectConst>(), WINTER, 3000));
    assert(fuseau.recuMs == 2000);
    checkTime(WINTER, 13, 0, 0, 0, 3600);
  }
  char longName[70]; memset(longName, 'x', sizeof(longName)-1); longName[69] = 0;
  assert(!load(longName, 0, WINTER));
  fuseau.recuMs = UINT32_MAX - 1000;
  assert(fuseauDisponible(2000));
  fuseau.valide = false; assert(!fuseauDisponible(2000));
  // Clock-only operation, including an old config without displayHeure.
  config.dureeHeureMs = 0; fakeMs = 0; networkCalls = 0;
  afficherHeureTransition(); assert(networkCalls == 0 && clockFrames == 0);
  config.dureeHeureMs = 10000; fuseauTentativeFaite = false; fuseau.valide = false;
  afficherHeureTransition();
  assert(networkCalls == 1 && clockFrames == 1 && fakeMs == 10000);
  wifiOK = false; // Offline clock keeps correct DST rules after initial lookup.
  afficherHeureTransition(); assert(networkCalls == 1 && clockFrames == 2);
  fuseau.valide = false; ntpOK = false;
  afficherHeureTransition(); assert(errorFrames == 1 && clockFrames == 2);
  puts("OK: clock-only/offline operation, Zurich DST boundaries, fractional/negative offsets, southern DST, UTC, fallback expiry, invalid metadata");
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('arduinojson', type=Path)
    args = parser.parse_args()
    include = args.arduinojson.resolve()
    if (include / 'src/ArduinoJson.h').exists():
        include /= 'src'
    source = (ROOT / 'halloween_Globe_eye.ino').read_text()
    constants = '\n'.join(re.findall(r'^const uint32_t FUSEAU_.*?;', source, re.M))
    declarations = source[source.index('struct FuseauHoraire {'):source.index('// Backoff en cas')]
    logic = source[source.index('int32_t decalageHoraire('):source.index('const char* libelleMeteo(')]
    dates = dict(WINTER='2026-01-15T12:00:00', SUMMER='2026-07-15T12:00:00',
                 SPRING_BEFORE='2026-03-29T00:59:59', SPRING_AFTER='2026-03-29T01:00:00',
                 AUTUMN_BEFORE='2026-10-25T00:59:59', AUTUMN_AFTER='2026-10-25T01:00:00')
    times = '\n'.join(f'constexpr time_t {name} = {int(datetime.fromisoformat(date).replace(tzinfo=timezone.utc).timestamp())};'
                      for name, date in dates.items())
    transition = source[source.index('void afficherHeureTransition()'):source.index('// Conserve les centimes')]
    with tempfile.TemporaryDirectory(prefix='buddy-eye-clock-') as directory:
        path = Path(directory)
        (path / 'test.cpp').write_text(HARNESS + constants + declarations + logic + TRANSITION_STUBS + transition + times + TESTS)
        subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-I', str(include), '-I', str(ROOT),
                        str(path / 'test.cpp'), '-o', str(path / 'test')], check=True)
        subprocess.run([str(path / 'test')], check=True)


if __name__ == '__main__':
    main()
