// Smallest useful sketch for the ESP32-2424S012: draws on the round screen and follows the finger.
#include <Arduino.h>
#include "hardware.h"

static void draw(uint16_t ring, const char* text) {
  spr.fillScreen(TFT_BLACK);
  spr.fillArc(120, 120, 104, 116, 0, 360, ring);
  spr.setTextDatum(lgfx::middle_center);
  spr.setFont(&fonts::Font4);
  spr.setTextColor(TFT_WHITE);
  spr.drawString(text, 120, 120);
  spr.pushSprite(0, 0);
}

void setup() {
  initDisplay(200);
  initTouch();
}

void loop() {
  static bool was = false, first = true;
  bool down = isTouched();
  if (first || down != was) draw(down ? TFT_GREEN : TFT_SKYBLUE, down ? "Tocado" : "Hola");
  was = down;
  first = false;
  delay(20);
}
