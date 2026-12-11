#include "app.h"
#include "Arduino.h"
#include <cassert>
#include <cstdio>
uint32_t fakeMs = 0;
bool ntpOK = true, wifiOK = true, press = false;
int networkCalls = 0, clockFrames = 0, errorFrames = 0;
bool heureSynchronisee() { return ntpOK; }
bool assurerWiFi(uint16_t) { return wifiOK; }
bool assurerHeure(uint16_t) { return ntpOK = true; }
bool boutonTactilePresse() { return press; }
bool recupererMeteo() {
  networkCalls++;
  JsonDocument data;
  data["timezone"] = "UTC"; data["utc_offset_seconds"] = 0;
  return memoriserFuseauHoraire(data.as<JsonObjectConst>(), time(nullptr), millis());
}
void dessinerFondHorloge() { clockFrames++; }
void actualiserHorloge(const struct tm&) {}
void afficherAttenteHeure(bool) { errorFrames++; }
int main() {
  config.wifiConfiguree = true;
  config.dureeMeteoMs = 0;
  config.dureeHeureMs = 0;
  afficherHeureTransition();
  assert(networkCalls == 0 && clockFrames == 0);
  config.dureeHeureMs = 10000;
  afficherHeureTransition();
  assert(networkCalls == 1 && clockFrames == 1 && fakeMs == 10000);
  wifiOK = false;
  afficherHeureTransition();
  assert(networkCalls == 1 && clockFrames == 2);
  fuseau.valide = false; ntpOK = false;
  afficherHeureTransition();
  assert(errorFrames == 1 && clockFrames == 2);
  ntpOK = wifiOK = true; press = true;
  uint32_t avantAppui = fakeMs;
  assert(afficherHeureTransition());
  assert(fakeMs == avantAppui);
  puts("OK: real clock service, weather disabled, offline clock, missing NTP");
}
