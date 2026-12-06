#pragma once
#include <Client.h>

struct TestNetwork {
  int hostByName(const char*, IPAddress&) const { return 1; }
};
inline TestNetwork Network;
