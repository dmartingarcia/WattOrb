#include "autobright.h"
#include <WiFi.h>
#include <time.h>
#include "battery_view.h"
#include "ha_client.h"
#include "hardware.h"
#include "settings.h"

static constexpr uint32_t kLocPollMs = 60000;      // retry for the location until Home Assistant gives it
static constexpr uint32_t kSunEveryMs = 20000;     // recompute the sun's elevation
static constexpr uint32_t kStepMs = 60;            // 2 levels per step: a full fade takes ~8 s
static constexpr time_t kMinValidTime = 1700000000;  // NTP not synced yet while the clock is before 2023

static uint32_t lastLoc = 0, lastSun = 0, lastStep = 0;
static bool ntpStarted = false, haveSun = false;
static double elevation = 90.0;
static uint8_t current = 0;
static bool started = false;

void autoBrightTick() {
  uint32_t now = millis();
  if (!started) { current = gSettings.brightness; started = true; }

  if (gSettings.autoBright && WiFi.status() == WL_CONNECTED) {
    if (!ntpStarted) { configTime(0, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true; }  // UTC is enough

    if (!gSettings.hasLocation && (lastLoc == 0 || now - lastLoc >= kLocPollMs)) {
      lastLoc = now ? now : 1;
      double lat, lon;
      if (ha::location(gSettings.url, gSettings.token, lat, lon)) {
        gSettings.latitude = (float)lat;
        gSettings.longitude = (float)lon;
        gSettings.hasLocation = true;
        saveSettings();
      }
    }
  }

  time_t t = time(nullptr);
  if (gSettings.autoBright && gSettings.hasLocation && t > kMinValidTime && (lastSun == 0 || now - lastSun >= kSunEveryMs)) {
    lastSun = now ? now : 1;
    elevation = battery_view::solarElevation(gSettings.latitude, gSettings.longitude, (int64_t)t);
    haveSun = true;
  }

  uint8_t target = gSettings.brightness;
  if (gSettings.autoBright && haveSun)
    target = battery_view::brightnessFor((float)elevation, gSettings.brightness, gSettings.nightBright);
  if (current != target && now - lastStep >= kStepMs) {
    lastStep = now;
    current = battery_view::easeTowards(current, target, 2);
    setBrightness(current);
  }
}
