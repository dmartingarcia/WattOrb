#pragma once
#include <Arduino.h>

// AP + captive portal to enter WiFi and Home Assistant settings (pattern from ha-display's portal.cpp).
// Saves to NVS and restarts. Never returns. Restarts after 5 min without visitors.
[[noreturn]] void runPortal(const char* apSsid, const char* apPass, bool wifiConnected = false);

// Draws "WiFi connected" and the device IP on the display.
void showIpScreen(const String& ssid, const String& ip);

// Web panel (wizard, settings, firmware upload) + ArduinoOTA. portalBegin once, portalTick often.
// With wifiConnected there is no setup AP and the panel asks for user "admin" + the admin password.
void portalBegin(const char* apSsid, const char* apPass, bool wifiConnected);
void portalTick();
