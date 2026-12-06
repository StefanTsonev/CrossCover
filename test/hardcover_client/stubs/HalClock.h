#pragma once
struct ClockStub {
  bool valid = true;
  bool ensureSystemTimeForTls() const { return valid; }
};
inline ClockStub halClock;
