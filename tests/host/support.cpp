#include "support.h"

LGFX_Sprite tft;
LGFX_Sprite spr(&tft);
void setBrightness(uint8_t value) { host::brightness = value; }
