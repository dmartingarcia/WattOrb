#include "portal.h"
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <WiFi.h>
#include "ha_client.h"
#include "hardware.h"
#include "portal_html.h"
#include "screens.h"
#include "settings.h"
#include "url.h"

static const uint32_t WIFI_TIMEOUT_MS = 15000;

// Scan in plain STA mode (reliable, unlike scanning while the AP is up), retry, drop duplicates, strongest first.
static String scanNetworks(const String& current) {
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect();
  delay(100);
  JsonDocument doc;
  JsonArray nets = doc["nets"].to<JsonArray>();
  for (int attempt = 0; attempt < 3 && nets.size() == 0; attempt++) {
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n && nets.size() < 32; i++) {
      String name = WiFi.SSID(i);
      bool dup = !name.length();
      for (JsonVariant v : nets) dup |= (name == v.as<const char*>());
      if (!dup) nets.add(name);
    }
    WiFi.scanDelete();
  }
  bool has = false;
  for (JsonVariant v : nets) has |= (current == v.as<const char*>());
  if (current.length() && !has) nets.add(current);
  String out;
  serializeJson(doc, out);
  return out;
}

// Shows the address to continue the wizard (the AP stays up and so does the web server on the new IP).
void showIpScreen(const String& ssid, const String& ip) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(lgfx::middle_center);
  tft.setFont(&fonts::Font2);
  tft.setTextColor(tft.color565(40, 190, 90));
  tft.drawString("WiFi conectado", 120, 52);
  tft.setTextColor(tft.color565(150, 150, 150));
  tft.drawString(ssid.c_str(), 120, 74);
  tft.setTextColor(TFT_WHITE);
  tft.drawString("Abre en el navegador:", 120, 108);
  tft.setFont(&fonts::Font4);
  tft.setTextColor(tft.color565(0, 200, 255));
  tft.drawString(ip.c_str(), 120, 138);
}


static const uint32_t RETRY_AFTER_MS = 300000;

static DNSServer dns;
static WebServer server(80);
static uint32_t lastVisit = 0;
static Settings w;  // working copy: nothing is saved until the last step. The saved token is never sent back.
static bool wifiOk = false;
static uint32_t apOffAt = 0;  // when set, the setup AP is shut down at that time (after the page got its answer)
static bool apUp = false;
static bool upOk = false;
static bool otaStarted = false;

static String adminPassword() { return gSettings.adminPass.length() ? gSettings.adminPass : deviceCode(); }

// During the setup AP phase the AP's WPA2 password is the access control; on the home network the panel (token,
// settings, firmware upload) needs user "admin" and the admin password (default: the 8-digit device code).
static bool authOk() { return apUp || server.authenticate("admin", adminPassword().c_str()); }
static bool allowed() {
  if (authOk()) return true;
  server.requestAuthentication(BASIC_AUTH, "battery display");
  return false;
}

static void reply(const JsonDocument& d) {
  String s;
  serializeJson(d, s);
  server.send(200, "application/json", s);
}
static void fail(const String& m) {
  JsonDocument d;
  d["ok"] = false;
  d["msg"] = m;
  reply(d);
}
static bool body(JsonDocument& d) { return !deserializeJson(d, server.arg("plain")); }

static void otaBegin() {
  ArduinoOTA.setHostname("hadashboard");
  ArduinoOTA.setPassword(adminPassword().c_str());
  ArduinoOTA.onStart([]() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextDatum(lgfx::middle_center);
    tft.setFont(&fonts::Font4);
    tft.setTextColor(TFT_WHITE);
    tft.drawString("Actualizando", 120, 105);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    int pct = total ? (int)(done * 100ULL / total) : 0;
    tft.fillRect(60, 135, 120, 30, TFT_BLACK);
    tft.setFont(&fonts::Font4);
    tft.setTextColor(tft.color565(0, 200, 255));
    tft.drawString((String(pct) + " %").c_str(), 120, 150);
  });
  ArduinoOTA.begin();
  otaStarted = true;
}

// Starts the web panel. wifiConnected: the WiFi already works (normal run or wizard resume), no setup AP.
void portalBegin(const char* apSsid, const char* apPass, bool wifiConnected) {
  w = gSettings;
  wifiOk = wifiConnected;
  apUp = !wifiConnected;
  lastVisit = millis();
  if (wifiConnected) {
    WiFi.mode(WIFI_STA);
  } else {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(apSsid, apPass);
    dns.start(53, "*", WiFi.softAPIP());
  }
  server.on("/", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    server.send_P(200, "text/html", kWizardHtml);
  });
  server.on("/api/state", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    JsonDocument d;
    d["ssid"] = w.ssid;
    d["url"] = w.url;
    d["hasToken"] = w.token.length() > 0;
    d["soc"] = w.socEntity;
    d["power"] = w.powerEntity;
    d["solar"] = w.solarEntity;
    d["invert"] = w.invertPower;
    d["bright"] = w.brightness;
    d["autoBright"] = w.autoBright;
    d["nightBright"] = w.nightBright;
    d["configured"] = gSettings.configured();
    d["fw"] = String(__DATE__) + " " + __TIME__;
    d["wifiOk"] = wifiOk;
    d["ip"] = WiFi.localIP().toString();
    reply(d);
  });
  server.on("/api/wifis", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    server.send(200, "application/json", scanNetworks(w.ssid));
  });
  server.on("/api/wifi", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    JsonDocument in;
    if (!body(in)) return fail("Peticion invalida");
    String ssid = in["ssid"] | "";
    String pass = in["pass"] | "";
    if (!pass.length() && ssid == w.ssid) pass = w.pass;  // keep the old password only for the same network
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) {
      if (apUp) dns.processNextRequest();
      delay(100);
    }
    if (WiFi.status() != WL_CONNECTED) {
      WiFi.disconnect();
      wifiOk = false;
      return fail("No se pudo conectar: revisa la contrasena");
    }
    w.ssid = ssid;
    w.pass = pass;
    wifiOk = true;
    gSettings.ssid = ssid;  // saved at once: a restart must not send us back to step 1
    gSettings.pass = pass;
    saveSettings();
    showIpScreen(ssid, WiFi.localIP().toString());
    apOffAt = millis() + 2500;  // the next steps need the phone on the home WiFi, not on this AP
    JsonDocument d;
    d["ok"] = true;
    d["ip"] = WiFi.localIP().toString();
    reply(d);
  });
  server.on("/api/ha", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    if (!wifiOk) return fail("Primero conecta el WiFi");
    JsonDocument in;
    if (!body(in)) return fail("Peticion invalida");
    String url = String(normalizeHaUrl((const char*)(in["url"] | "")).c_str());
    String token = in["token"] | "";
    if (!url.length()) return fail("Falta la URL");
    if (url.startsWith("https://")) return fail("Solo http:// (por ejemplo http://192.168.0.2:8123)");
    if (!token.length()) {
      if (url != w.url || !w.token.length()) return fail("Falta el token");  // a new address never gets the saved token
      token = w.token;
    }
    String msg;
    if (!ha::ping(url, token, msg)) return fail(msg);
    w.url = url;
    w.token = token;
    if (url != gSettings.url) gSettings.hasLocation = false;  // another Home Assistant: read its location again
    gSettings.url = url;  // saved at once, like the WiFi
    gSettings.token = token;
    saveSettings();
    JsonDocument d;
    d["ok"] = true;
    d["msg"] = msg;
    d["url"] = url;
    reply(d);
  });
  server.on("/api/entities", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    String json;
    int n = 0;
    String why;
    if (!ha::listJson(w.url, w.token, server.arg("kind"), json, n, &why)) return fail("No se pudo leer la lista de entidades: " + why);
    server.send(200, "application/json", "{\"ok\":true,\"items\":" + json + "}");
  });
  server.on("/api/devices", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    String json, why;
    if (!ha::devicesJson(w.url, w.token, json, &why)) return fail("No se pudo leer los dispositivos: " + why);
    server.send(200, "application/json", "{\"ok\":true,\"items\":" + json + "}");
  });
  server.on("/api/devent", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    String json, why;
    if (!ha::deviceEntitiesJson(w.url, w.token, server.arg("id"), json, &why))
      return fail("No se pudo leer las entidades del dispositivo" + (why.length() ? ": " + why : String("")));
    server.send(200, "application/json", "{\"ok\":true,\"items\":" + json + "}");
  });
  server.on("/api/entity", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    ha::Entity e;
    if (!ha::state(w.url, w.token, server.arg("id"), e)) return fail("sin valor");
    JsonDocument d;
    d["ok"] = true;
    d["name"] = e.name;
    d["state"] = e.state;
    d["unit"] = e.unit;
    reply(d);
  });
  server.on("/api/restart", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    server.send(200, "application/json", "{\"ok\":true}");
    delay(500);
    ESP.restart();
  });
  server.on(
      "/update", HTTP_POST,
      [&]() {  // answer after the upload callback finished
        if (!allowed()) return;
        bool ok = upOk && !Update.hasError();
        server.send(200, "text/plain", ok ? "Firmware actualizado, reiniciando..." : "Error al actualizar el firmware");
        if (ok) {
          delay(800);
          ESP.restart();
        }
      },
      [&]() {
        HTTPUpload& u = server.upload();
        if (u.status == UPLOAD_FILE_START) {
          upOk = authOk() && Update.begin(UPDATE_SIZE_UNKNOWN);
          if (upOk) {
            tft.fillScreen(TFT_BLACK);
            tft.setTextDatum(lgfx::middle_center);
            tft.setFont(&fonts::Font4);
            tft.setTextColor(TFT_WHITE);
            tft.drawString("Actualizando", 120, 120);
          }
        } else if (u.status == UPLOAD_FILE_WRITE && upOk) {
          if (Update.write(u.buf, u.currentSize) != u.currentSize) upOk = false;
        } else if (u.status == UPLOAD_FILE_END && upOk) {
          if (!Update.end(true)) upOk = false;
        } else if (u.status == UPLOAD_FILE_ABORTED) {
          Update.abort();
          upOk = false;
        }
      });
  // Direct edit once configured: any subset of soc, power, solar, invert, bright, admin. Saved at once, no wizard.
  server.on("/api/set", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    JsonDocument in;
    if (!body(in)) return fail("Peticion invalida");
    Settings n = gSettings;
    if (in["soc"].is<const char*>()) n.socEntity = String((const char*)in["soc"]);
    if (in["power"].is<const char*>()) n.powerEntity = String((const char*)in["power"]);
    if (in["solar"].is<const char*>()) n.solarEntity = String((const char*)in["solar"]);
    if (in["invert"].is<bool>()) n.invertPower = in["invert"];
    if (in["bright"].is<int>()) n.brightness = (uint8_t)constrain((int)in["bright"], 30, 255);
    if (in["autoBright"].is<bool>()) n.autoBright = in["autoBright"];
    if (in["nightBright"].is<int>()) n.nightBright = (uint8_t)constrain((int)in["nightBright"], 1, 255);
    String adm = in["admin"] | "";
    if (adm.length() && adm.length() < 6) return fail("La clave necesita 6 caracteres o mas");
    if (adm.length()) n.adminPass = adm;
    if (!n.socEntity.length()) return fail("La entidad de nivel es obligatoria");
    gSettings = n;
    w = n;
    saveSettings();
    if (adm.length()) {  // OTA password changed: restart OTA with the new one
      ArduinoOTA.end();
      otaStarted = false;
    }
    JsonDocument d;
    d["ok"] = true;
    reply(d);
  });
  server.on("/api/screens", HTTP_GET, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    server.send(200, "application/json", screensJson());
  });
  server.on("/api/screens", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    String err;
    if (!parseScreens(server.arg("plain"), &err)) return fail(err);
    saveScreens();
    JsonDocument d;
    d["ok"] = true;
    reply(d);
  });
  server.on("/api/finish", HTTP_POST, [&]() {
    lastVisit = millis();
    if (!allowed()) return;
    JsonDocument in;
    if (!body(in)) return fail("Peticion invalida");
    w.socEntity = String((const char*)(in["soc"] | ""));
    w.powerEntity = String((const char*)(in["power"] | ""));
    w.solarEntity = String((const char*)(in["solar"] | ""));
    w.invertPower = in["invert"] | false;
    w.brightness = (uint8_t)constrain((int)(in["bright"] | 200), 30, 255);
    String adm = in["admin"] | "";
    if (adm.length() && adm.length() < 6) return fail("La contrasena de administracion necesita 6 caracteres o mas");
    if (adm.length()) w.adminPass = adm;
    if (!w.configured()) return fail("Faltan datos: WiFi, Home Assistant y entidad de nivel");
    gSettings = w;
    saveSettings();
    JsonDocument d;
    d["ok"] = true;
    reply(d);
    delay(800);
    ESP.restart();
  });
  server.onNotFound([&]() {  // captive portal redirect
    lastVisit = millis();
    if (!allowed()) return;
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
  if (wifiConnected) otaBegin();
}

void portalTick() {
  if (apUp) dns.processNextRequest();
  server.handleClient();
  if (WiFi.status() == WL_CONNECTED && !otaStarted) otaBegin();
  if (otaStarted) ArduinoOTA.handle();
  if (apUp && apOffAt && millis() > apOffAt) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apUp = false;
  }
  // A configured device that lost its WiFi opened the AP: try again after 5 min without visitors.
  if (apUp && gSettings.configured() && millis() - lastVisit > RETRY_AFTER_MS) ESP.restart();
}

[[noreturn]] void runPortal(const char* apSsid, const char* apPass, bool wifiConnected) {
  if (wifiConnected) showIpScreen(gSettings.ssid, WiFi.localIP().toString());
  portalBegin(apSsid, apPass, wifiConnected);
  for (;;) {
    portalTick();
    delay(2);
  }
}
