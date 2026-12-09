# HADashboard

Home/solar battery from Home Assistant on a round 1.28" display (ESP32-2424S012: ESP32-C3, GC9A01 240x240, CST816S touch). One chip does WiFi, Home Assistant and drawing.

- **Centre:** huge percentage. A liquid with two drifting waves rises from the bottom with the level (green >40 %, amber <=40 %, red <=15 %); digits invert where the liquid covers them. Bubbles rise while charging and sink while discharging.
- **Bottom:** charge/discharge power in W or kW with a green up / red down arrow. Hidden below 150 W. The pill grows with its text and the font shrinks if needed, so values never spill out.
- **Top:** solar production (sun + W/kW), only above 100 W.
- **Home Assistant:** REST every 5 s (plain http, LAN; own minimal client, no TLS). Entities: battery level (%), power (W/kW, optional, invert checkbox), solar (optional).
- **Brightness by sun:** day brightness by day, night brightness (default 25) after sunset, faded through twilight. The sun position is computed on the board from the date and time (NTP, UTC) and the home latitude/longitude read once from Home Assistant; no polling. Toggle and night level in the panel.
- **Extra screens:** the battery is always the first and the default one. Add up to 6 more in the panel ("Pantallas adicionales"): arc gauge or big number for any numeric entity, with name, unit, min/max and colour. Swipe left/right to change screen (page dots at the bottom); 60 s without touching returns to the battery. Stored as one JSON array in NVS (`GET/POST /api/screens`).
- **Watchdog:** if WiFi/HA do not answer for 2 minutes the board restarts and reconnects. A wrong entity (HA answers) does not trigger it.

## Setup

1. First boot (nothing saved): AP `HADashboard`, password = 8 digits derived from the MAC, shown on the screen. Open the page and follow the wizard: WiFi (connects and saves at once, AP turns off, the screen shows the IP), Home Assistant URL + token (tested), then pick each entity by browsing devices, with a live sample value and an OK.
2. Afterwards the panel stays at `http://<ip>/` (user `admin`, password = the 8-digit code unless changed): change any entity, brightness, password, upload a firmware `.bin`, restart. Tap the screen to see IP and credentials.
3. Serial `reset` erases settings. NVS namespace `battery`.

## Build / flash

```
pio run -e hadashboard -t upload --upload-port /dev/cu.usbmodemXXXX     # first time, USB
OTA_PASS=<admin password> pio run -e hadashboard_ota -t upload --upload-port <ip>   # afterwards, WiFi
```

LovyanGFX and ArduinoJson come from GitHub tags (the PlatformIO registry download failed on the dev machine). The `tests/` folder is not named `test/` on purpose: PlatformIO would then try to download Unity for every build.

## Tests

Pure logic is `src/battery_view.h` (units, formatting, colours, fill line, flow, waves, bubbles, link watchdog). With a Unity checkout:

```
c++ -std=c++17 -I<unity>/src -Isrc tests/test_battery_view/test_battery_view.cpp <unity>/src/unity.c -o /tmp/t && /tmp/t
```

## Files

`main.cpp` loop, tap, watchdog; `battery.cpp` HA polling + rendering; `ha_client.*` REST client (states, devices via /api/template); `portal.cpp` + `portal_html.h` wizard, panel, firmware upload, ArduinoOTA; `settings.*` NVS; `hardware.*` display/touch driver; `url.h` URL normalizer. Portal, settings and URL helper follow the `ha-display` project.
