#pragma once
#include <Arduino.h>

// Persisted in NVS (namespace "battery"). Same shape as ha-display's Settings.
struct Settings {
  String ssid, pass, url, token;
  String adminPass;                            // web panel + OTA password (user "admin"); empty = deviceCode()
  String socEntity   = "sensor.battery_soc";   // battery level, 0..100 %
  String powerEntity;                          // optional, W or kW
  String solarEntity;                          // optional, solar production W or kW (shown on top above 100 W)
  bool   invertPower = false;                  // sensor positive = discharging
  uint8_t brightness = 200;                    // day brightness (also the fixed one without auto)
  bool   autoBright  = true;                   // dim with the sun (HA sun.sun elevation)
  uint8_t nightBright = 25;
  bool   hasLocation = false;                  // home latitude/longitude taken from Home Assistant
  float  latitude = 0, longitude = 0;
  bool configured() const { return ssid.length() && url.length() && token.length() && socEntity.length(); }
};

extern Settings gSettings;

void loadSettings();
void saveSettings();
void clearSettings();

// 8 digits derived from the MAC: setup AP password and default admin password.
String deviceCode();
