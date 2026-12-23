#pragma once
#include <Arduino.h>

enum { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
struct WiFiClass {
  int state = WL_CONNECTED;
  int status() { return state; }
};
inline WiFiClass WiFi;
