#include "screens.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include "battery_view.h"
#include "ha_client.h"
#include "hardware.h"
#include "settings.h"

ScreenCfg gScreens[MAX_SCREENS];
int gScreenCount = 0;

static int cur = 0;
static uint32_t lastPoll = 0;
static bool valid = false;
static float value = 0;
static String unitFromHa;

// ── config ───────────────────────────────────────────────────────────────────
static uint32_t parseColor(const char* s, uint32_t def) {
  if (!s || s[0] != '#' || strlen(s) != 7) return def;
  return (uint32_t)strtoul(s + 1, nullptr, 16);
}

bool parseScreens(const String& json, String* err) {
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonArray>()) {
    if (err) *err = "JSON invalido";
    return false;
  }
  JsonArray arr = doc.as<JsonArray>();
  if ((int)arr.size() > MAX_SCREENS) {
    if (err) *err = "Maximo " + String(MAX_SCREENS) + " pantallas";
    return false;
  }
  ScreenCfg tmp[MAX_SCREENS];
  int n = 0;
  for (JsonObject o : arr) {
    ScreenCfg& s = tmp[n];
    String t = o["t"] | "gauge";
    s.type = t == "number" ? ScreenType::Number : ScreenType::Gauge;
    strlcpy(s.name, o["n"] | "", sizeof(s.name));
    strlcpy(s.entity, o["e"] | "", sizeof(s.entity));
    strlcpy(s.unit, o["u"] | "", sizeof(s.unit));
    s.minV = o["min"] | 0.0f;
    s.maxV = o["max"] | 100.0f;
    s.color = parseColor(o["c"] | "", 0x00B4FF);
    if (!s.entity[0]) {
      if (err) *err = "Falta la entidad en la pantalla " + String(n + 1);
      return false;
    }
    if (s.maxV <= s.minV) {
      if (err) *err = "El maximo debe ser mayor que el minimo (pantalla " + String(n + 1) + ")";
      return false;
    }
    n++;
  }
  for (int i = 0; i < n; i++) gScreens[i] = tmp[i];
  gScreenCount = n;
  if (cur > gScreenCount) cur = 0;
  return true;
}

String screensJson() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < gScreenCount; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["t"] = gScreens[i].type == ScreenType::Number ? "number" : "gauge";
    o["n"] = gScreens[i].name;
    o["e"] = gScreens[i].entity;
    o["u"] = gScreens[i].unit;
    o["min"] = gScreens[i].minV;
    o["max"] = gScreens[i].maxV;
    char c[8];
    snprintf(c, sizeof(c), "#%06lx", (unsigned long)(gScreens[i].color & 0xFFFFFF));
    o["c"] = c;
  }
  String s;
  serializeJson(doc, s);
  return s;
}

void loadScreens() {
  Preferences p;
  p.begin("battery", true);
  String j = p.getString("screens", "[]");
  p.end();
  if (!parseScreens(j)) gScreenCount = 0;
}

void saveScreens() {
  Preferences p;
  p.begin("battery", false);
  p.putString("screens", screensJson());
  p.end();
}

// ── navigation ───────────────────────────────────────────────────────────────
int screenIndex() { return cur; }
bool screenIsHome() { return cur == 0; }
void screenHome() { screenGo(0); }
void screenGo(int idx) {
  int total = gScreenCount + 1;
  idx = ((idx % total) + total) % total;
  if (idx != cur) { cur = idx; valid = false; lastPoll = 0; }
}
void screenNext(int dir) { screenGo(cur + dir); }

// ── drawing ──────────────────────────────────────────────────────────────────
static void poll(const ScreenCfg& s) {
  uint32_t now = millis();
  if (lastPoll != 0 && now - lastPoll < 4000) return;
  lastPoll = now ? now : 1;
  ha::Entity e;
  if (WiFi.status() == WL_CONNECTED && ha::state(gSettings.url, gSettings.token, s.entity, e)) {
    char* endp = nullptr;
    float v = strtof(e.state.c_str(), &endp);
    if (endp != e.state.c_str()) {
      value = v;
      unitFromHa = e.unit;
      valid = true;
      return;
    }
  }
  valid = false;
}

static void drawDots(int total);
void drawPageDots() { drawDots(gScreenCount + 1); }

static void drawDots(int total) {
  if (total < 2) return;
  const int gap = 12, y = 229;
  int x0 = 120 - (total - 1) * gap / 2;
  for (int i = 0; i < total; i++)
    spr.fillCircle(x0 + i * gap, y, i == cur ? 3 : 2, i == cur ? spr.color565(230, 230, 235) : spr.color565(80, 84, 95));
}

static void formatValue(float v, const ScreenCfg& s, char* out, size_t n) {
  float span = s.maxV - s.minV;
  if (fabsf(v) >= 1000.0f || span >= 200.0f) snprintf(out, n, "%.0f", v);
  else snprintf(out, n, "%.1f", v);
}

void renderCurrentScreen() {
  if (cur == 0 || cur > gScreenCount) return;
  const ScreenCfg& s = gScreens[cur - 1];
  poll(s);

  const uint16_t bg = spr.color565(14, 16, 22), grey = spr.color565(130, 135, 145);
  const uint16_t col = spr.color565((s.color >> 16) & 255, (s.color >> 8) & 255, s.color & 255);
  spr.fillScreen(bg);
  spr.setTextDatum(lgfx::middle_center);

  if (!valid) {
    spr.setFont(&fonts::Font4);
    spr.setTextColor(grey);
    spr.drawString("Sin datos", 120, 120);
    spr.setFont(&fonts::Font2);
    spr.drawString(s.name, 120, 150);
    drawDots(gScreenCount + 1);
    spr.pushSprite(0, 0);
    return;
  }

  char num[16];
  formatValue(value, s, num, sizeof(num));
  const char* unit = s.unit[0] ? s.unit : unitFromHa.c_str();
  float k = (value - s.minV) / (s.maxV - s.minV);
  k = k < 0 ? 0 : (k > 1 ? 1 : k);

  if (s.type == ScreenType::Gauge) {
    // 270 degree arc, open at the bottom: from 135 deg (bottom left) clockwise to 45 deg (bottom right)
    const int cx = 120, cy = 120, r0 = 98, r1 = 112;
    spr.fillArc(cx, cy, r0, r1, 135, 405, spr.color565(38, 42, 54));
    if (k > 0.002f) spr.fillArc(cx, cy, r0, r1, 135, 135 + 270 * k, col);
  }

  // value, shrinking the font until it fits inside the arc
  const lgfx::IFont* fl[] = {&fonts::Font8, &fonts::Font7, &fonts::FreeSansBold24pt7b, &fonts::FreeSansBold18pt7b};
  const int maxW = s.type == ScreenType::Gauge ? 150 : 200;
  const lgfx::IFont* use = fl[3];
  for (const lgfx::IFont* f : fl) {
    spr.setFont(f);
    if (spr.textWidth(num) <= maxW) { use = f; break; }
  }
  spr.setFont(use);
  spr.setTextColor(col);
  spr.drawString(num, 120, 108);
  spr.setFont(&fonts::FreeSansBold12pt7b);
  spr.setTextColor(grey);
  spr.drawString(unit, 120, 158);
  spr.setFont(&fonts::Font2);
  spr.drawString(s.name, 120, 188);
  drawDots(gScreenCount + 1);
  spr.pushSprite(0, 0);
}
