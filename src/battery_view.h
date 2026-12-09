#pragma once
// Pure logic of the battery view (no hardware, no heap): shared by the single-board round display (round/)
// and, later, by the two-board display renderer. Covered by bridge/test/test_battery_view.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace battery_view {

constexpr float IDLE_WATTS = 150.0f;       // charge/discharge below this is not shown at all
constexpr float SOLAR_MIN_WATTS = 100.0f;  // solar production is shown on top only above this

struct Rgb {
  uint8_t r, g, b;
};

// Value + HA unit_of_measurement ("W", "kW", "MW") to watts. Unknown unit: taken as W.
inline float toWatts(float value, const char* unit) {
  if (!unit) return value;
  if (strcasecmp(unit, "kW") == 0) return value * 1000.0f;
  if (strcasecmp(unit, "MW") == 0) return value * 1000000.0f;
  return value;
}

// Units an entity can have to be offered as the battery level or as the battery power.
inline bool isPercentUnit(const char* unit) { return unit && strcmp(unit, "%") == 0; }
inline bool isPowerUnit(const char* unit) {
  return unit && (strcasecmp(unit, "W") == 0 || strcasecmp(unit, "kW") == 0 || strcasecmp(unit, "MW") == 0);
}

// Magnitude only: "850 W" under 1 kW, "1.25 kW" from 1 kW up.
inline void formatPower(float watts, char* out, size_t outLen) {
  float a = fabsf(watts);
  if (a >= 1000.0f)
    snprintf(out, outLen, "%.2f kW", a / 1000.0f);
  else
    snprintf(out, outLen, "%.0f W", a);
}

// Liquid colour: continuous gradient by level, red (0 %) -> amber (40 %) -> green (75 %), green above.
inline Rgb levelColor(float pct) {
  struct Stop {
    float at;
    Rgb c;
  };
  static const Stop stops[] = {{0.0f, {220, 50, 47}}, {40.0f, {235, 160, 30}}, {75.0f, {40, 190, 90}}};
  if (pct <= stops[0].at) return stops[0].c;
  for (int i = 1; i < 3; i++) {
    if (pct <= stops[i].at) {
      float k = (pct - stops[i - 1].at) / (stops[i].at - stops[i - 1].at);
      auto lerp = [k](uint8_t a, uint8_t b) { return (uint8_t)lroundf((float)a + ((float)b - (float)a) * k); };
      return {lerp(stops[i - 1].c.r, stops[i].c.r), lerp(stops[i - 1].c.g, stops[i].c.g),
              lerp(stops[i - 1].c.b, stops[i].c.b)};
    }
  }
  return stops[2].c;
}

// First pixel row (from the top) covered by the liquid on a screen `height` px tall; height = empty.
inline int fillTop(float pct, int height) {
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  return height - (int)lroundf((float)height * pct / 100.0f);
}

// Solar production (W, >= 0) worth showing: strictly above 100 W.
inline bool showSolar(float watts) { return watts > SOLAR_MIN_WATTS; }

enum class Flow : uint8_t { Idle, Charging, Discharging };

// Positive watts = charging (entering), unless `invert` (sensor positive = discharging).
inline Flow flowOf(float watts, bool invert) {
  if (invert) watts = -watts;
  if (fabsf(watts) < IDLE_WATTS) return Flow::Idle;
  return watts > 0 ? Flow::Charging : Flow::Discharging;
}

// ── Animation ────────────────────────────────────────────────────────────────

// Surface of the liquid at column x: `top` plus a sine of amplitude `amp`, moving with `timeMs`.
// Clamped to the screen; a full (top <= 0) or empty (top >= height) battery stays flat.
inline int waveTop(int x, int top, int height, float amp, float speedRadPerSec, float timeMs, float phase = 0.0f) {
  if (top <= 0 || top >= height) return top;
  float v = (float)top + amp * sinf((float)x * 0.045f + phase + timeMs * 0.001f * speedRadPerSec);
  int t = (int)lroundf(v);
  return t < 0 ? 0 : (t > height ? height : t);
}

// Vertical position of bubble `i` inside the liquid [top, height): rises when charging (dir > 0), sinks when
// discharging (dir < 0), loops forever. Always returns a value within the liquid.
inline int bubbleY(int i, uint32_t timeMs, int top, int height, int dir) {
  int span = height - top;
  if (span <= 8) return height - 1;
  int travel = (int)(((timeMs / 18) + (uint32_t)i * 53u) % (uint32_t)span);
  return dir >= 0 ? height - 1 - travel : top + travel;
}

// Horizontal position of bubble `i` (spread over the width, small sway).
inline int bubbleX(int i, uint32_t timeMs, int width) {
  int base = 28 + (i * 37) % (width - 56);
  return base + (int)lroundf(4.0f * sinf((float)timeMs * 0.003f + (float)i));
}

// ── Brightness by sun ────────────────────────────────────────────────────────

// Solar elevation in degrees (NOAA algorithm, no refraction) at a place and a UTC instant: computed from the day of
// the year and the time of day, no network needed. lon is positive east.
inline double solarElevation(double latDeg, double lonDeg, int64_t unixSec) {
  const double D2R = 0.017453292519943295, R2D = 57.29577951308232;
  double jd = (double)unixSec / 86400.0 + 2440587.5;
  double T = (jd - 2451545.0) / 36525.0;
  double L0 = fmod(280.46646 + T * (36000.76983 + 0.0003032 * T), 360.0);
  double M = 357.52911 + T * (35999.05029 - 0.0001537 * T);
  double e = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
  double Mr = M * D2R;
  double C = sin(Mr) * (1.914602 - T * (0.004817 + 0.000014 * T)) + sin(2 * Mr) * (0.019993 - 0.000101 * T) +
             sin(3 * Mr) * 0.000289;
  double trueLong = L0 + C;
  double omega = 125.04 - 1934.136 * T;
  double app = trueLong - 0.00569 - 0.00478 * sin(omega * D2R);
  double eps0 = 23.0 + (26.0 + (21.448 - T * (46.815 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
  double eps = eps0 + 0.00256 * cos(omega * D2R);
  double decl = asin(sin(eps * D2R) * sin(app * D2R));
  double y = tan(eps * D2R / 2.0);
  y *= y;
  double L0r = L0 * D2R;
  double eot = 4.0 * R2D * (y * sin(2 * L0r) - 2 * e * sin(Mr) + 4 * e * y * sin(Mr) * cos(2 * L0r) -
                            0.5 * y * y * sin(4 * L0r) - 1.25 * e * e * sin(2 * Mr));
  double minutes = fmod((double)unixSec, 86400.0) / 60.0;
  double tst = fmod(minutes + eot + 4.0 * lonDeg + 1440.0 * 4, 1440.0);
  double ha = (tst / 4.0 - 180.0) * D2R;
  double lat = latDeg * D2R;
  double cz = sin(lat) * sin(decl) + cos(lat) * cos(decl) * cos(ha);
  if (cz > 1.0) cz = 1.0;
  if (cz < -1.0) cz = -1.0;
  return 90.0 - acos(cz) * R2D;
}

// Backlight from the sun's elevation (degrees): full `day` from +4 deg up, `night` from
// -6 deg down (civil twilight), linear in between so it fades with the sunset instead of jumping.
inline uint8_t brightnessFor(float elevationDeg, uint8_t day, uint8_t night) {
  const float hi = 4.0f, lo = -6.0f;
  if (elevationDeg >= hi) return day;
  if (elevationDeg <= lo) return night;
  float k = (elevationDeg - lo) / (hi - lo);
  return (uint8_t)lroundf((float)night + ((float)day - (float)night) * k);
}

// One step of `current` towards `target`, at most `maxStep` (smooth fades, no jumps).
inline uint8_t easeTowards(uint8_t current, uint8_t target, uint8_t maxStep) {
  if (current < target) return (uint8_t)(target - current > maxStep ? current + maxStep : target);
  return (uint8_t)(current - target > maxStep ? current - maxStep : target);
}

// ── Link watchdog ────────────────────────────────────────────────────────────

constexpr uint32_t LINK_DEAD_MS = 120000;  // WiFi/HA unreachable this long: restart to clean up and reconnect

// True when nothing reached Home Assistant for `limitMs` (millis() wrap-safe).
inline bool linkDead(uint32_t nowMs, uint32_t lastOkMs, uint32_t limitMs = LINK_DEAD_MS) {
  return (uint32_t)(nowMs - lastOkMs) > limitMs;
}

}  // namespace battery_view
