#pragma once
#include <stdint.h>
#include <stdio.h>
extern uint32_t fakeMs;
inline uint32_t millis() { return fakeMs; }
inline void delay(uint32_t ms) { fakeMs += ms; }
struct FakeSerial {
  template<class... Args> void printf(const char*, Args...) {}
  void println(const char*) {}
};
inline FakeSerial Serial;
