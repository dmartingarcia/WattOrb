#pragma once
#include <unity.h>
#include <string>
#include <WiFi.h>
#include <WiFiClient.h>
#include <Preferences.h>
#include "hardware.h"
#include "settings.h"

namespace host {
inline int brightness = -1;

inline std::string ok(const std::string& body) { return "HTTP/1.0 200 OK\r\nServer: ha\r\n\r\n" + body; }
inline std::string status(int code) { return "HTTP/1.0 " + std::to_string(code) + " X\r\n\r\n"; }
inline std::string entity(const std::string& state, const std::string& unit) {
  return ok("{\"state\":\"" + state + "\",\"attributes\":{\"unit_of_measurement\":\"" + unit + "\"}}");
}
inline bool asks(const std::string& request, const std::string& path) {
  return request.find(" " + path + " HTTP") != std::string::npos;
}

inline void reset() {
  nvs.clear();
  requests.clear();
  server = nullptr;
  WiFi.state = WL_CONNECTED;
  gSettings = Settings();
  gSettings.url = "http://ha.local:8123";
  gSettings.token = "TOKEN";
  nowMs += 600000;  // every poll interval has elapsed
}
}
