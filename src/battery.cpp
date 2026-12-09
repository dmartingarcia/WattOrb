#include "battery.h"
#include "settings.h"
#include "hardware.h"
#include "battery_view.h"
#include "screens.h"
#include <WiFi.h>
#include "ha_client.h"
#include <ArduinoJson.h>
#include <math.h>

BatteryState gBattery;

static constexpr uint32_t kPollMs        = 5000;
static constexpr uint32_t kStaleMs       = 30000;
static uint32_t lastPollMs = 0;
static uint32_t lastOkMs   = 0;
static uint32_t lastLinkOkMs = 0;   // last time Home Assistant answered at all (data or ping)
static bool     linkInit   = false;

using namespace battery_view;

// ── HA REST ──────────────────────────────────────────────────────────────────
static bool fetchEntity(const String& entity, float& value, String& unit) {
    if (entity.isEmpty() || gSettings.url.isEmpty()) return false;
    ha::Entity e;
    if (!ha::state(gSettings.url, gSettings.token, entity, e)) return false;
    char* endp = nullptr;
    float v = strtof(e.state.c_str(), &endp);
    if (endp == e.state.c_str()) return false;
    value = v;
    unit  = e.unit;
    return true;
}

bool batteryNeedsRestart() { return linkInit && linkDead(millis(), lastLinkOkMs); }

bool batteryTick() {
    uint32_t now = millis();
    if (!linkInit) { linkInit = true; lastLinkOkMs = now; }
    if (lastPollMs != 0 && now - lastPollMs < kPollMs) return false;
    lastPollMs = now ? now : 1;

    float soc; String u;
    if (WiFi.status() == WL_CONNECTED && fetchEntity(gSettings.socEntity, soc, u)) {
        gBattery.percent = constrain(soc, 0.0f, 100.0f);
        gBattery.valid   = true;
        lastOkMs         = now;
        lastLinkOkMs     = now;

        float p; String pu;
        if (!gSettings.powerEntity.isEmpty() && fetchEntity(gSettings.powerEntity, p, pu)) {
            float w = toWatts(p, pu.c_str());
            gBattery.powerWatts = gSettings.invertPower ? -w : w;
            gBattery.hasPower   = true;
        } else {
            gBattery.hasPower = false;
        }

        float sv; String su;
        if (!gSettings.solarEntity.isEmpty() && fetchEntity(gSettings.solarEntity, sv, su)) {
            gBattery.solarWatts = toWatts(sv, su.c_str());
            gBattery.hasSolar   = true;
        } else {
            gBattery.hasSolar = false;
        }
    } else {
        // No value. HA answering at all (e.g. a wrong entity) is not a dead link: only silence is.
        String msg;
        if (WiFi.status() == WL_CONNECTED && ha::ping(gSettings.url, gSettings.token, msg)) lastLinkOkMs = now;
        if (now - lastOkMs > kStaleMs) gBattery.valid = false;
    }
    return true;
}

// ── Rendering ────────────────────────────────────────────────────────────────
static uint16_t levelColor565(float pct) {
    Rgb c = levelColor(pct);
    return spr.color565(c.r, c.g, c.b);
}

// Arrow centred on (cx, cy), 28 px tall: head 14 px + stem 14 px.
static void drawArrow(int cx, int cy, bool up, uint16_t col) {
    if (up) {
        spr.fillTriangle(cx, cy - 14, cx - 13, cy, cx + 13, cy, col);
        spr.fillRect(cx - 4, cy, 8, 14, col);
    } else {
        spr.fillTriangle(cx, cy + 14, cx - 13, cy, cx + 13, cy, col);
        spr.fillRect(cx - 4, cy - 14, 8, 14, col);
    }
}

// Biggest font whose text (plus `extra` px of icon) fits in maxW; the last one is the fallback.
static const lgfx::IFont* fitFont(const char* txt, int extra, int maxW, const lgfx::IFont* const* fonts, int n) {
    for (int i = 0; i < n; i++) {
        spr.setFont(fonts[i]);
        if (extra + spr.textWidth(txt) <= maxW) return fonts[i];
    }
    spr.setFont(fonts[n - 1]);
    return fonts[n - 1];
}

static uint16_t mix565(uint8_t r, uint8_t g, uint8_t b, uint8_t toR, uint8_t toG, uint8_t toB, int pct) {
    return spr.color565(r + (toR - r) * pct / 100, g + (toG - g) * pct / 100, b + (toB - b) * pct / 100);
}

void renderBattery() {
    const uint16_t bg   = spr.color565(14, 16, 22);
    const uint16_t grey = spr.color565(130, 135, 145);
    const uint32_t now  = millis();

    spr.fillScreen(bg);

    if (!gBattery.valid) {
        spr.setTextDatum(lgfx::middle_center);
        spr.setFont(&fonts::Font4);
        spr.setTextColor(grey);
        spr.drawString("Sin datos", 120, 120);
        drawPageDots();
        spr.pushSprite(0, 0);
        return;
    }

    const float pct = gBattery.percent;
    const Rgb lc = levelColor(pct);
    const uint16_t fill = spr.color565(lc.r, lc.g, lc.b);
    const uint16_t back = mix565(lc.r, lc.g, lc.b, 0, 0, 0, 35);       // back wave: darker
    const uint16_t foam = mix565(lc.r, lc.g, lc.b, 255, 255, 255, 30); // bubbles: lighter
    const int fillTop = battery_view::fillTop(pct, 240);
    const Flow flow = flowOf(gBattery.hasPower ? gBattery.powerWatts : 0.0f, false);

    // Liquid: two waves drifting at different speeds, 2 px columns
    for (int x = 0; x < 240; x += 2) {
        int tb = waveTop(x, fillTop, 240, 4.0f, 1.3f, (float)now, 1.7f);
        if (tb < 240) spr.fillRect(x, tb, 2, 240 - tb, back);
        int tf = waveTop(x, fillTop, 240, 3.0f, -2.0f, (float)now);
        if (tf < 240) spr.fillRect(x, tf, 2, 240 - tf, fill);
    }
    // Bubbles rise while charging, sink while discharging
    if (flow != Flow::Idle && fillTop < 230) {
        for (int i = 0; i < 7; i++) {
            int by = bubbleY(i, now, fillTop + 6, 240, flow == Flow::Charging ? 1 : -1);
            spr.fillCircle(bubbleX(i, now, 240), by, 2 + (i % 3), foam);
        }
    }

    // Big percentage, colours inverted across the fill line:
    //   above the line: fill colour on dark;  below: dark on fill colour.
    char num[8];
    snprintf(num, sizeof(num), "%.0f", pct);
    spr.setTextDatum(lgfx::middle_center);
    spr.setFont(&fonts::Font8);               // 75 px digits
    const int numW = spr.textWidth(num);
    const int pctW = 30;                      // room for the % sign
    const int numX = 120 - pctW / 2;
    const int numY = 100;

    auto drawNumber = [&](uint16_t col) {
        spr.setTextDatum(lgfx::middle_center);
        spr.setFont(&fonts::Font8);
        spr.setTextColor(col);
        spr.drawString(num, numX, numY);
        spr.setFont(&fonts::FreeSansBold18pt7b);
        spr.setTextDatum(lgfx::bottom_left);
        spr.drawString("%", numX + numW / 2 + 2, numY + 36);
    };

    spr.setClipRect(0, 0, 240, fillTop);                       // over the dark area
    drawNumber(fill);
    spr.setClipRect(0, fillTop, 240, 240 - fillTop);           // over the liquid
    drawNumber(bg);
    spr.clearClipRect();

    // Solar production on top (only above 100 W): sun + power on a dark pill sized to its text
    if (gBattery.hasSolar && showSolar(gBattery.solarWatts)) {
        const uint16_t sun = spr.color565(255, 200, 40);
        char txt[16];
        formatPower(gBattery.solarWatts, txt, sizeof(txt));
        const lgfx::IFont* fl[] = {&fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
        fitFont(txt, 30, 150, fl, 2);
        const int tw = spr.textWidth(txt);
        const int total = 30 + tw;
        spr.fillRoundRect(120 - total / 2 - 12, 14, total + 24, 36, 18, bg);
        const int sx = 120 - total / 2 + 11, sy = 32;
        spr.fillCircle(sx, sy, 7, sun);
        for (int i = 0; i < 8; i++) {   // rays
            float a = i * 0.7853982f;
            spr.drawLine(sx + (int)lroundf(cosf(a) * 10), sy + (int)lroundf(sinf(a) * 10),
                         sx + (int)lroundf(cosf(a) * 14), sy + (int)lroundf(sinf(a) * 14), sun);
        }
        spr.setTextDatum(lgfx::middle_left);
        spr.setTextColor(sun);
        spr.drawString(txt, 120 - total / 2 + 30, 33);
    }

    // Charge / discharge at the bottom, with arrow. Below 150 W nothing is shown.
    if (flow != Flow::Idle) {
        const float w = gBattery.powerWatts;
        char txt[16];
        formatPower(w, txt, sizeof(txt));
        const uint16_t col = (w > 0) ? spr.color565(0, 230, 100) : spr.color565(255, 60, 60);
        const lgfx::IFont* fl[] = {&fonts::FreeSansBold18pt7b, &fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
        fitFont(txt, 34, 170, fl, 3);                       // arrow 34 px + text must fit the pill
        const int total = 34 + spr.textWidth(txt);
        const int pillW = total + 30;                       // pill grows with its content
        spr.fillRoundRect(120 - pillW / 2, 172, pillW, 44, 22, bg);
        spr.setTextDatum(lgfx::middle_left);
        const int x = 120 - total / 2;
        // arrow nudges 2 px in its direction, so it reads as moving
        const int bob = (int)((now / 350) % 2) * (w > 0 ? -2 : 2);
        drawArrow(x + 13, 194 + bob, w > 0, col);
        spr.setTextColor(col);
        spr.drawString(txt, x + 34, 194);
    }

    drawPageDots();
    spr.pushSprite(0, 0);
}
