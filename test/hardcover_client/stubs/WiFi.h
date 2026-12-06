#pragma once
constexpr int WL_CONNECTED = 3, WIFI_OFF = 0;
struct WifiStub {
  int state = WL_CONNECTED, modeValue = 1;
  int status() const { return state; }
  int getMode() const { return modeValue; }
  void mode(int value) { modeValue = value; }
  void disconnect(bool) { state = 0; }
};
inline WifiStub WiFi;
