#include "logic.h"
#include "state.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <limits>
#include <string>
constexpr time_t WINTER = 1768478400;
constexpr time_t SUMMER = 1784116800;
constexpr time_t SPRING_BEFORE = 1774745999;
constexpr time_t SPRING_AFTER = 1774746000;
constexpr time_t AUTUMN_BEFORE = 1792889999;
constexpr time_t AUTUMN_AFTER = 1792890000;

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
  puts("OK: Zurich DST boundaries, fractional/negative offsets, southern DST, UTC, fallback expiry, invalid metadata");
}
