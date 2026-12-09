#pragma once
#include <Arduino.h>

// Extra screens after the battery home screen (index 0, always first and the default). Edited in the panel,
// stored as one JSON array in NVS: [{"t":"gauge","n":"Salon","e":"sensor.temp","u":"C","min":0,"max":40,"c":"#00b4ff"}].
enum class ScreenType : uint8_t { Gauge, Number };

struct ScreenCfg {
  ScreenType type = ScreenType::Gauge;
  char name[20] = "";
  char entity[64] = "";
  char unit[8] = "";     // empty = the unit Home Assistant reports
  float minV = 0, maxV = 100;
  uint32_t color = 0x00B4FF;
};

constexpr int MAX_SCREENS = 6;

extern ScreenCfg gScreens[MAX_SCREENS];
extern int gScreenCount;

bool parseScreens(const String& json, String* err = nullptr);  // replaces gScreens on success
String screensJson();
void loadScreens();
void saveScreens();

// Screen navigation: 0 = battery (home), 1..gScreenCount = configured screens.
int  screenIndex();
void screenGo(int idx);
void screenNext(int dir);   // +1 / -1, wraps
void screenHome();
bool screenIsHome();

// Page dots at the bottom edge (nothing when there is only the home screen).
void drawPageDots();

// Poll the active configured screen's entity and draw it (call instead of renderBattery when not home).
void renderCurrentScreen();
