// Just enough of the Arduino core to compile the firmware sources on a PC. Time is controlled by the tests.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <ctime>
#include <string>

#if !defined(__APPLE__) && !defined(HOST_HAS_STRLCPY)
inline size_t strlcpy(char* dst, const char* src, size_t n) {
  size_t len = strlen(src);
  if (n) {
    size_t c = len < n - 1 ? len : n - 1;
    memcpy(dst, src, c);
    dst[c] = 0;
  }
  return len;
}
#endif

namespace host {
inline uint32_t nowMs = 1000;
}
inline uint32_t millis() { return host::nowMs; }
inline void delay(uint32_t ms) { host::nowMs += ms; }
inline void configTime(long, int, const char*, const char* = nullptr) {}

template <class T>
T constrain(T v, T lo, T hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

class String {
 public:
  String() = default;
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  explicit String(char c) : s_(1, c) {}
  explicit String(int v) : s_(std::to_string(v)) {}
  explicit String(unsigned v) : s_(std::to_string(v)) {}
  explicit String(long v) : s_(std::to_string(v)) {}
  explicit String(unsigned long v) : s_(std::to_string(v)) {}

  const char* c_str() const { return s_.c_str(); }
  size_t length() const { return s_.size(); }
  const char* begin() const { return s_.data(); }
  const char* end() const { return s_.data() + s_.size(); }
  bool isEmpty() const { return s_.empty(); }
  bool concat(const char* s) { s_ += s; return true; }
  bool concat(const char* s, unsigned n) { s_.append(s, n); return true; }
  bool concat(char c) { s_ += c; return true; }
  String& operator+=(const String& o) { s_ += o.s_; return *this; }
  String& operator+=(const char* o) { s_ += o; return *this; }
  String& operator+=(char c) { s_ += c; return *this; }
  char operator[](unsigned i) const { return i < s_.size() ? s_[i] : 0; }
  bool startsWith(const char* p) const { return s_.rfind(p, 0) == 0; }
  int indexOf(char c, unsigned from = 0) const {
    auto p = s_.find(c, from);
    return p == std::string::npos ? -1 : (int)p;
  }
  String substring(unsigned a) const { return a > s_.size() ? String() : String(s_.substr(a)); }
  String substring(unsigned a, unsigned b) const { return a > s_.size() ? String() : String(s_.substr(a, b - a)); }
  long toInt() const { return atol(s_.c_str()); }
  void trim() {
    const char* ws = " \t\r\n";
    auto a = s_.find_first_not_of(ws);
    s_ = a == std::string::npos ? "" : s_.substr(a, s_.find_last_not_of(ws) - a + 1);
  }
  friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
  friend bool operator==(const String& a, const String& b) { return a.s_ == b.s_; }
  friend bool operator!=(const String& a, const String& b) { return a.s_ != b.s_; }

 private:
  std::string s_;
};

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t* buf, size_t n) {
    size_t i = 0;
    while (i < n) write(buf[i++]);
    return n;
  }
};

class Printable {
 public:
  virtual ~Printable() = default;
  virtual size_t printTo(Print& p) const = 0;
};

class Stream {
 public:
  virtual ~Stream() = default;
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  size_t readBytes(char* buf, size_t n) {
    size_t i = 0;
    for (int c; i < n && (c = read()) != -1; i++) buf[i] = (char)c;
    return i;
  }
  String readStringUntil(char end) {
    String s;
    for (int c; (c = read()) != -1 && c != end;) s += (char)c;
    return s;
  }
};

struct EspClass {
  uint64_t mac = 0x1122334455ULL;
  uint64_t getEfuseMac() { return mac; }
};
inline EspClass ESP;
