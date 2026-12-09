#include "hardware.h"
#include <Wire.h>

// ── LGFX ─────────────────────────────────────────────────────────────────────
LgfxDevice::LgfxDevice() {
    // SPI bus
    auto busCfg = bus_.config();
    busCfg.spi_host   = SPI2_HOST;
    busCfg.freq_write = 40000000;
    busCfg.pin_sclk   = 6;
    busCfg.pin_mosi   = 7;
    busCfg.pin_miso   = -1;
    busCfg.pin_dc     = 2;
    bus_.config(busCfg);
    panel_.setBus(&bus_);

    // Panel
    auto panelCfg = panel_.config();
    panelCfg.pin_cs       = 10;
    panelCfg.pin_rst      = -1;
    panelCfg.pin_busy     = -1;
    panelCfg.panel_width  = 240;
    panelCfg.panel_height = 240;
    panelCfg.invert       = true;
    panelCfg.rgb_order    = false;
    panel_.config(panelCfg);
    setPanel(&panel_);
}

LgfxDevice  tft;
LGFX_Sprite spr(&tft);

// ── Backlight ─────────────────────────────────────────────────────────────────
static constexpr int kBlPin     = 3;
static constexpr int kBlChannel = 0;
static constexpr int kBlFreqHz  = 5000;
static constexpr int kBlBits    = 8;

void initBacklight(uint8_t initialBrightness) {
    ledcSetup(kBlChannel, kBlFreqHz, kBlBits);
    ledcAttachPin(kBlPin, kBlChannel);
    setBrightness(initialBrightness);
}

void setBrightness(uint8_t value) {
    ledcWrite(kBlChannel, value);
}

// ── Touch CST816S ─────────────────────────────────────────────────────────────
static constexpr uint8_t kTouchAddr    = 0x15;
static constexpr int     kTouchSda     = 4;
static constexpr int     kTouchScl     = 5;
static constexpr int     kTouchRstPin  = 8;
static constexpr int     kFingerCountReg = 0x02;

void initTouch() {
    pinMode(kTouchRstPin, OUTPUT);
    digitalWrite(kTouchRstPin, LOW);
    delay(20);
    digitalWrite(kTouchRstPin, HIGH);
    delay(100);
    Wire.begin(kTouchSda, kTouchScl);
}

bool isTouched() {
    Wire.beginTransmission(kTouchAddr);
    Wire.write(kFingerCountReg);
    if (Wire.endTransmission(false) != 0) return false;
    Wire.requestFrom(kTouchAddr, (uint8_t)1);
    return Wire.available() && Wire.read() > 0;
}

uint8_t readGesture() {
    Wire.beginTransmission(kTouchAddr);
    Wire.write(0x01);
    if (Wire.endTransmission(false) != 0) return 0;
    Wire.requestFrom(kTouchAddr, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}

// ── Display init ──────────────────────────────────────────────────────────────
void initDisplay(uint8_t brightness) {
    initBacklight(brightness);
    tft.init();
    tft.setRotation(0);
    spr.createSprite(240, 240);
    spr.setColorDepth(16);
}
