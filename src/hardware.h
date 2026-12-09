#pragma once
#include <LovyanGFX.hpp>

// ─────────────────────────────────────────────────────────────────────────────
// LGFX device – ESP32-2424S012 / GC9A01 round display
// ─────────────────────────────────────────────────────────────────────────────
class LgfxDevice : public lgfx::LGFX_Device {
    lgfx::Panel_GC9A01 panel_;
    lgfx::Bus_SPI      bus_;

public:
    LgfxDevice();
};

extern LgfxDevice   tft;
extern LGFX_Sprite  spr;   // 240×240 16-bit double-buffer sprite

// ─────────────────────────────────────────────────────────────────────────────
// Backlight (GPIO 3, LEDC channel 0, 5 kHz, 8-bit)
// ─────────────────────────────────────────────────────────────────────────────
void initBacklight(uint8_t initialBrightness = 255);
void setBrightness(uint8_t value);

// ─────────────────────────────────────────────────────────────────────────────
// Capacitive touch – CST816S on I2C (SDA=4 SCL=5 RST=8)
// ─────────────────────────────────────────────────────────────────────────────
void initTouch();
bool isTouched();
// CST816S gesture register after a touch: 0 none, 1 up, 2 down, 3 left, 4 right, 5 click.
uint8_t readGesture();

// ─────────────────────────────────────────────────────────────────────────────
// Initialise display + sprite (call once in setup)
// ─────────────────────────────────────────────────────────────────────────────
void initDisplay(uint8_t brightness);
