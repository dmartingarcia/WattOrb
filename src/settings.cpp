#include "settings.h"
#include <Preferences.h>

Settings gSettings;
static const char* NS = "battery";

void loadSettings() {
  Preferences p;
  p.begin(NS, true);
  gSettings.ssid        = p.getString("ssid", "");
  gSettings.pass        = p.getString("pass", "");
  gSettings.url         = p.getString("url", "");
  gSettings.token       = p.getString("token", "");
  gSettings.socEntity   = p.getString("soc", gSettings.socEntity);
  gSettings.powerEntity = p.getString("power", "");
  gSettings.solarEntity = p.getString("solar", "");
  gSettings.adminPass   = p.getString("adm", "");
  gSettings.invertPower = p.getBool("invert", false);
  gSettings.brightness  = p.getUChar("bright", 200);
  gSettings.autoBright  = p.getBool("autob", true);
  gSettings.nightBright = p.getUChar("nightb", 25);
  gSettings.hasLocation = p.getBool("hasloc", false);
  gSettings.latitude    = p.getFloat("lat", 0);
  gSettings.longitude   = p.getFloat("lon", 0);
  p.end();
}

void saveSettings() {
  Preferences p;
  p.begin(NS, false);
  p.putString("ssid", gSettings.ssid);
  p.putString("pass", gSettings.pass);
  p.putString("url", gSettings.url);
  p.putString("token", gSettings.token);
  p.putString("soc", gSettings.socEntity);
  p.putString("power", gSettings.powerEntity);
  p.putString("solar", gSettings.solarEntity);
  p.putString("adm", gSettings.adminPass);
  p.putBool("invert", gSettings.invertPower);
  p.putUChar("bright", gSettings.brightness);
  p.putBool("autob", gSettings.autoBright);
  p.putUChar("nightb", gSettings.nightBright);
  p.putBool("hasloc", gSettings.hasLocation);
  p.putFloat("lat", gSettings.latitude);
  p.putFloat("lon", gSettings.longitude);
  p.end();
}

void clearSettings() {
  Preferences p;
  p.begin(NS, false);
  p.clear();
  p.end();
}

String deviceCode() {
  uint64_t mac = ESP.getEfuseMac();  // 48-bit MAC
  char b[12];
  snprintf(b, sizeof(b), "%08lu", (unsigned long)(mac % 100000000ULL));
  return String(b);
}
