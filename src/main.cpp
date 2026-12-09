// Battery display: home/solar battery from Home Assistant on a round 1.28" GC9A01 screen (ESP32-2424S012).
// Big % in the centre filling like liquid (digits inverted over the fill), power in/out below with arrow.
// Settings panel + OTA at the device IP (user admin). Tap the screen to see address and password;
// serial "reset" erases settings.
#include <Arduino.h>
#include <WiFi.h>
#include "hardware.h"
#include "autobright.h"
#include "battery.h"
#include "portal.h"
#include "screens.h"
#include "settings.h"

static constexpr uint32_t kLongPressMs   = 5000;
static constexpr uint32_t kWifiTimeoutMs = 15000;

static String apName() { return "HADashboard"; }
static void showMessage(const char* l1, const char* l2 = "", const char* l3 = "") {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(lgfx::middle_center);
  tft.setFont(&fonts::Font4);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(l1, 120, 85);
  tft.setFont(&fonts::Font2);
  tft.setTextColor(tft.color565(150, 150, 150));
  tft.drawString(l2, 120, 125);
  tft.drawString(l3, 120, 150);
}

// Panel address and credentials (user admin; OTA uses the same password). Drawn while accessUntil is in the future.
static uint32_t accessUntil = 0;
static void drawAccess() {
  showMessage(WiFi.localIP().toString().c_str(), "usuario: admin",
              (String("clave: ") + (gSettings.adminPass.length() ? "(la tuya)" : deviceCode())).c_str());
}

// WiFi not working: setup AP. WiFi working but the dash not configured (or long press): wizard at the device IP.
[[noreturn]] static void openPortal() {
  bool online = WiFi.status() == WL_CONNECTED;
  String pass = deviceCode();
  if (!online) showMessage("Configura", ("WiFi: " + apName()).c_str(), ("Clave: " + pass).c_str());
  runPortal(apName().c_str(), pass.c_str(), online);
}

void setup() {
  Serial.begin(115200);
  loadSettings();
  loadScreens();
  initDisplay(gSettings.brightness);
  initTouch();

  if (!gSettings.ssid.length()) openPortal();  // nothing saved yet: setup AP

  showMessage("Conectando...", gSettings.ssid.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.begin(gSettings.ssid.c_str(), gSettings.pass.c_str());
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < kWifiTimeoutMs) delay(200);
  if (WiFi.status() != WL_CONNECTED) openPortal();

  if (!gSettings.configured()) openPortal();  // WiFi saved and working: continue the wizard where it stopped

  showIpScreen(gSettings.ssid, WiFi.localIP().toString());  // so we know where the device lives
  portalBegin(apName().c_str(), deviceCode().c_str(), true);  // settings panel + OTA stay available
  delay(4000);
}

// Tap = show address + credentials; swipe left/right = next/previous screen; 60 s idle = back to the battery.
static constexpr uint32_t kIdleHomeMs = 60000;

void loop() {
  static bool     wasDown = false;
  static uint32_t downMs  = 0, lastActivity = 0;
  bool down = isTouched();
  uint32_t now = millis();
  if (down && !wasDown) downMs = now;
  if (!down && wasDown && now - downMs >= 40) {
    delay(30);                                  // the gesture register is filled right after the lift
    uint8_t g = readGesture();
    lastActivity = millis();
    if (g == 3) screenNext(+1);                 // swipe left  -> next
    else if (g == 4) screenNext(-1);            // swipe right -> previous
    else if (millis() < accessUntil) accessUntil = 0;
    else { accessUntil = millis() + 6000; drawAccess(); }
  }
  wasDown = down;
  if (!screenIsHome() && millis() - lastActivity > kIdleHomeMs) screenHome();

  if (Serial.available() && Serial.readStringUntil('\n').startsWith("reset")) {
    clearSettings();
    ESP.restart();
  }

  if (batteryNeedsRestart()) {   // connected before but no data for 2 min: restart clean and reconnect
    showMessage("Sin conexion", "Reiniciando...");
    delay(1000);
    ESP.restart();
  }

  portalTick();
  autoBrightTick();
  if (millis() < accessUntil) { delay(20); return; }   // keep the address on screen

  if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
  batteryTick();                                       // always polled: feeds the watchdog
  if (screenIsHome()) renderBattery();
  else renderCurrentScreen();
  delay(50);
}
