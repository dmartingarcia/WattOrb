// Fake TCP client: answers each request with whatever host::server returns for it.
#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>

namespace host {
inline std::function<std::string(const std::string& request)> server;  // empty answer = connection refused
inline std::vector<std::string> requests;
}

class WiFiClient : public Stream {
 public:
  void setTimeout(int) {}
  int connect(const char* host, int port, int) {
    peer_ = std::string(host) + ":" + std::to_string(port);
    return host::server ? 1 : 0;
  }
  void print(const String& s) { out_ += s.c_str(); }
  int available() override {
    answer();
    return (int)(in_.size() - pos_);
  }
  int read() override { return available() ? (unsigned char)in_[pos_++] : -1; }
  int peek() override { return available() ? (unsigned char)in_[pos_] : -1; }
  bool connected() { return false; }
  void stop() {}

 private:
  void answer() {
    if (answered_ || !host::server) return;
    answered_ = true;
    std::string req = peer_ + "\n" + out_;
    host::requests.push_back(req);
    in_ = host::server(req);
  }
  std::string peer_, out_, in_;
  size_t pos_ = 0;
  bool answered_ = false;
};
