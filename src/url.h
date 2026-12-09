#pragma once
#include <string>

// Trim, default to http://, drop trailing slashes. Empty input stays empty.
// (Same helper as ha-display/bridge/src/url.h.)
inline std::string normalizeHaUrl(std::string url) {
  const char* ws = " \t\r\n";
  size_t first = url.find_first_not_of(ws);
  if (first == std::string::npos) return "";
  url = url.substr(first, url.find_last_not_of(ws) - first + 1);
  if (url.find("://") == std::string::npos) url = "http://" + url;
  while (!url.empty() && url.back() == '/') url.pop_back();
  return url;
}
