#pragma once
#include <Arduino.h>
class WiFiClient {
 public:
  void setConnectionTimeout(uint32_t) {}
  bool connect(const char*, uint16_t) {
    open = true;
    return true;
  }
  size_t write(const uint8_t*, size_t size) { return size; }
  int available() const { return 0; }
  bool connected() const { return open; }
  int read(uint8_t*, size_t) { return 0; }
  void stop() { open = false; }

 private:
  bool open = false;
};
