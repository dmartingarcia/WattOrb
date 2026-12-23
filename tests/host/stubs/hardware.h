// Replaces src/hardware.h: the same 240x240 sprite, without the SPI panel behind it.
#pragma once
#include <LovyanGFX.hpp>

extern LGFX_Sprite tft;  // stands for the panel: what was pushed
extern LGFX_Sprite spr;
void setBrightness(uint8_t value);
