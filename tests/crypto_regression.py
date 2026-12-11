#!/usr/bin/env python3
"""Exercise real sketch code with ArduinoJson on the host, without a device.

Usage: python3 tests/crypto_regression.py /path/to/ArduinoJson
Requires g++ and the same ArduinoJson major version as the firmware.
"""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r'''
#include <ArduinoJson.h>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <limits>
#include <string>
using std::isfinite;
#define GC9A01A_ORANGE 0xFD20
struct Logger { template<class... Args> void printf(const char*, Args...) {} } Serial;
'''
TESTS = r'''
int main() {
  char out[48];
  auto format = [&](double value, const char* expected) {
    formaterMontant(value, out, sizeof(out));
    assert(std::string(out) == expected);
  };
  format(40159.66270475169, "40 159.66");
  format(1240.0232953428374, "1 240.02");
  format(48.46018528338784, "48.46");
  format(0.6650928582474391, "0.6651");
  format(0.10798428023984917, "0.1080");
  format(0.00001345, "0.00001345");
  format(0.00123456, "0.001235");
  format(1.2345e-10, "1.234e-10");
  format(-1, "--");
  format(std::numeric_limits<double>::quiet_NaN(), "--");
  format(std::numeric_limits<double>::infinity(), "--");
  char guard[] = "ab";
  formaterMontant(1.0, guard, 0); assert(std::string(guard) == "ab");
  formaterMontant(1.0, guard, 1); assert(guard[0] == '\0' && guard[1] == 'b');

  constexpr time_t now = 1700001000;
  JsonDocument doc;
  auto read = [&](const char* json) {
    assert(!deserializeJson(doc, json));
    return doc.as<JsonObjectConst>();
  };
  Crypto c;
  assert(appliquerCoursCrypto(c, read(R"({"chf":0.10798428023984917,"usd":0.12512938319597902,"chf_24h_change":-1.0996,"last_updated_at":1700000970})"), now, 100));
  assert(c.valide && c.variationValide);
  assert(std::abs(c.chf - 0.10798428023984917) < 1e-15);
  assert(ageCoursCrypto(c, now) == 30);
  // Null/missing changes must stay unavailable, not become a false 0%.
  assert(appliquerCoursCrypto(c, read(R"({"chf":2,"usd":3,"chf_24h_change":null,"last_updated_at":1700000980})"), now, 200));
  assert(!c.variationValide && c.chf == 2 && c.usd == 3);
  const char* invalid[] = {
    "{}",
    R"({"chf":"2","usd":3,"last_updated_at":1700000990})",
    R"({"chf":null,"usd":3,"last_updated_at":1700000990})",
    R"({"chf":false,"usd":3,"last_updated_at":1700000990})",
    R"({"chf":0,"usd":3,"last_updated_at":1700000990})",
    R"({"chf":-1,"usd":3,"last_updated_at":1700000990})",
    R"({"chf":2,"usd":0,"last_updated_at":1700000990})",
    R"({"chf":2,"usd":3})",
    R"({"chf":2,"usd":3,"last_updated_at":0})",
    R"({"chf":2,"usd":3,"last_updated_at":"1700000990"})",
    R"({"chf":2,"usd":3,"last_updated_at":1700002000})",
    R"({"chf":2,"usd":3,"last_updated_at":1699999000})",
    R"({"chf":2,"usd":3,"last_updated_at":1700000970})"
  };
  for (const char* json : invalid) {
    assert(!appliquerCoursCrypto(c, read(json), now, 300));
    assert(c.chf == 2 && c.usd == 3 && c.recuMs == 200 && c.sourceTimestamp == 1700000980);
  }
  assert(ageCoursCrypto(c, now + 900) > CRYPTO_MAX_AGE_MS / 1000);
  assert(ageCoursCrypto(Crypto(), now) == UINT32_MAX);
  assert(ageCoursCrypto(c, 0) == UINT32_MAX);
  c.sourceTimestamp = time(nullptr) - 30;
  assert(cryptoDisponible(c));
  c.sourceTimestamp = time(nullptr) - 901;
  assert(!cryptoDisponible(c));

  // Shared budget: 10-second windows must not generate five requests.
  cryptoTentativeFaite = false;
  assert(requeteCryptoAutorisee(0));
  cryptoTentativeFaite = true;
  cryptoDerniereTentativeMs = 0;
  cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
  for (uint32_t ms = 0; ms < 60000; ms += 10000) assert(!requeteCryptoAutorisee(ms));
  assert(requeteCryptoAutorisee(60000));
  cryptoDerniereTentativeMs = UINT32_MAX - 20000;
  assert(!requeteCryptoAutorisee(10000));
  assert(requeteCryptoAutorisee(40000));
  cryptoEchecs = 0;
  signalerEchecCrypto(0); assert(cryptoDelaiTentativeMs == CRYPTO_ERROR_RETRY_MS);
  signalerEchecCrypto(0); signalerEchecCrypto(0);
  assert(cryptoErreurReseau && cryptoDelaiTentativeMs == CRYPTO_RETRY_DELAY_MS);
  signalerEchecCrypto(120000); assert(cryptoDelaiTentativeMs == 120000);
  puts("OK: decimals, invalid/partial responses, source age, shared refresh, backoff, millis wrap");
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
    constants = '\n'.join(re.findall(r'^const uint(?:8|32)_t CRYPTO_.*?;', source, re.M))
    declaration = source[source.index('struct Crypto {'):source.index('// Cryptomonnaies creees')]
    globals_ = source[source.index('bool cryptoTentativeFaite'):source.index('// Valeurs par defaut des cryptos')]
    logic = source[source.index('void formaterMontant('):source.index('// Une seule requete pour toutes les fenetres')]
    with tempfile.TemporaryDirectory(prefix='buddy-eye-regression-') as directory:
        path = Path(directory)
        (path / 'test.cpp').write_text(HARNESS + constants + declaration + globals_ + logic + TESTS)
        subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-I', str(include),
                        str(path / 'test.cpp'), '-o', str(path / 'test')], check=True)
        subprocess.run([str(path / 'test')], check=True)


if __name__ == '__main__':
    main()
