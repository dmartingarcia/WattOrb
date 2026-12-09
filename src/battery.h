#pragma once
#include <Arduino.h>

// Battery state read from Home Assistant (REST polling).
struct BatteryState {
    bool  valid       = false;   // false until first successful poll / after errors
    float percent     = 0.0f;    // 0..100
    bool  hasPower    = false;
    float powerWatts  = 0.0f;    // >0 charging (entering), <0 discharging (leaving)
    bool  hasSolar    = false;
    float solarWatts  = 0.0f;    // solar production, W
};

extern BatteryState gBattery;

// Poll HA if the refresh interval elapsed. Returns true if state changed.
bool batteryTick();

// True when neither WiFi nor Home Assistant has answered for 2 minutes: the caller should restart.
bool batteryNeedsRestart();

// Draw the battery screen into the sprite and push it.
void renderBattery();
