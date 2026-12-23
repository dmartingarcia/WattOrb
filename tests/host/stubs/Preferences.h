// In-memory NVS.
#pragma once
#include <Arduino.h>
#include <map>

namespace host {
inline std::map<std::string, std::string> nvs;
}

class Preferences {
 public:
  void begin(const char* ns, bool) { ns_ = std::string(ns) + "/"; }
  void end() {}
  void clear() {
    for (auto it = host::nvs.begin(); it != host::nvs.end();)
      it = it->first.rfind(ns_, 0) == 0 ? host::nvs.erase(it) : std::next(it);
  }
  String getString(const char* k, const String& d) { return has(k) ? String(host::nvs[ns_ + k]) : d; }
  bool getBool(const char* k, bool d) { return has(k) ? host::nvs[ns_ + k] == "1" : d; }
  uint8_t getUChar(const char* k, uint8_t d) { return has(k) ? (uint8_t)std::stoi(host::nvs[ns_ + k]) : d; }
  float getFloat(const char* k, float d) { return has(k) ? std::stof(host::nvs[ns_ + k]) : d; }
  void putString(const char* k, const String& v) { host::nvs[ns_ + k] = v.c_str(); }
  void putBool(const char* k, bool v) { host::nvs[ns_ + k] = v ? "1" : "0"; }
  void putUChar(const char* k, uint8_t v) { host::nvs[ns_ + k] = std::to_string(v); }
  void putFloat(const char* k, float v) { host::nvs[ns_ + k] = std::to_string(v); }

 private:
  bool has(const char* k) { return host::nvs.count(ns_ + k); }
  std::string ns_;
};
