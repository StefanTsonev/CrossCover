#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
inline uint32_t testTicks = 0;
inline uint32_t millis() { return testTicks; }
inline void delay(uint32_t n) { testTicks += n; }
struct SerialStub {
  operator bool() const { return false; }
  template <class... Args>
  void printf(const char*, Args...) {}
  void println(const char*) {}
};
inline SerialStub Serial;
struct EspStub {
  unsigned getFreeHeap() const { return 100000; }
  unsigned getMaxAllocHeap() const { return 80000; }
};
inline EspStub ESP;
