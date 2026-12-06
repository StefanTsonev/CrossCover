#pragma once
#include "../../persistable_store_atomic/stubs/Arduino.h"
inline void delay(unsigned) {}
struct EspStub {
  unsigned free = 100000, largest = 80000;
  unsigned getFreeHeap() const { return free; }
  unsigned getMaxAllocHeap() const { return largest; }
};
inline EspStub ESP;
