<div align="center">

# HADashboard

### Your home battery on a tiny round screen

A cheap ESP32 module, one USB cable, and Home Assistant.<br>
No soldering, no YAML, no code to edit: everything is set up from your phone.

![ESP32-C3](https://img.shields.io/badge/ESP32--C3-Arduino-00979d)
![Display](https://img.shields.io/badge/GC9A01-240%C3%97240-444)
![Home Assistant](https://img.shields.io/badge/Home%20Assistant-REST-41bdf5)
![License](https://img.shields.io/badge/license-MIT-green)

<img src="docs/img/charging.png" width="240" alt="Charging at 1.25 kW with 2.40 kW of solar">&nbsp;
<img src="docs/img/discharging.png" width="240" alt="Discharging at 850 W">&nbsp;
<img src="docs/img/low.png" width="240" alt="Battery low">

<sub>Live rendering from the firmware itself: waves, bubbles and arrows move like this on the device.</sub>

[Board](#-the-board) · [Quick start](#-quick-start) · [Screens](#-screens) · [Basic code](#-basic-code) · [Development](#-development)

</div>

---

## ✨ What it does

- 🔋 **Battery level** in huge digits over a liquid with waves. Red to amber to green, digits inverted where the liquid covers them.
- ⚡ **Charge and discharge power** with an arrow, and bubbles that rise or sink with it.
- ☀️ **Solar production** on top when there is any worth showing.
- 📊 **Up to 6 extra screens** for any numeric entity: swipe between them.
- 🌙 **Brightness follows the sun**, computed on the board from the time and your home location.
- 🔄 **Looks after itself**: web panel, updates over WiFi, restarts if it loses the network.

```mermaid
flowchart LR
    HA[Home Assistant] -- REST over your LAN, every 5 s --> ESP[ESP32-C3]
    ESP --> LCD((Round screen))
    Phone[Your phone] -- web panel --> ESP
```

## 🔌 The board

**ESP32-2424S012**: microcontroller, round screen and touch in one module. Search for that name in the usual shops and get the variant **with capacitive touch**.

| | |
| --- | --- |
| MCU | ESP32-C3 (RISC-V, WiFi), 4 MB flash |
| Screen | 1.28" round IPS, 240×240, **GC9A01** over SPI |
| Touch | **CST816S** capacitive over I²C |
| Power and flashing | USB-C |

<details>
<summary><b>Pinout</b> (already set in <code>src/hardware.cpp</code>)</summary>

| Screen | GPIO | Touch | GPIO |
| --- | --- | --- | --- |
| SCLK | 6 | SDA | 4 |
| MOSI | 7 | SCL | 5 |
| DC | 2 | RST | 8 |
| CS | 10 | I²C address | `0x15` |
| Backlight (PWM) | 3 | | |

The screen reset line is not wired.

</details>

## 🚀 Quick start

You need [PlatformIO](https://platformio.org/) and a USB-C data cable.

```sh
pip install platformio
git clone https://github.com/dmartingarcia/HADashboard.git && cd HADashboard
make flash PORT=/dev/cu.usbmodemXXXX     # /dev/ttyACM0 on Linux
```

Then, on your phone:

1. **Join the WiFi `HADashboard`**. The password is on the screen (8 digits, derived from the board's MAC).
2. **Pick your WiFi**. The board connects and shows its IP address.
3. **Open that address** and enter your Home Assistant URL (`http://homeassistant.local:8123`) and a [long-lived access token](https://www.home-assistant.io/docs/authentication/#your-account-profile).
4. **Choose the entities** by browsing your devices, with a live value to confirm each one.

| Entity | What it is | Needed |
| --- | --- | --- |
| Battery level | a `%` sensor | yes |
| Charge / discharge | `W` or `kW`, positive = charging (there is an *invert* switch) | no |
| Solar production | `W` or `kW` | no |

The panel stays at `http://<ip>/` (user `admin`, password = those 8 digits until you change it). Tap the screen any time to see the address.

## 📱 Screens

Rendered by the firmware's own drawing code with made-up values. The device UI is in Spanish.

| | | |
| :---: | :---: | :---: |
| <img src="docs/img/idle.png" width="190" alt="idle"><br>**Idle**: under 150 W no arrow | <img src="docs/img/gauge.png" width="190" alt="gauge"><br>**Gauge** screen | <img src="docs/img/number.png" width="190" alt="number"><br>**Big number** screen |

| Gesture | Does |
| --- | --- |
| Swipe left / right | next / previous screen |
| Tap | show IP address and credentials |
| 60 s untouched | back to the battery |

Extra screens are added in the panel (*Pantallas adicionales*): type, name, entity, unit, range and colour.

## 🧩 Basic code

Want to make your own thing with this board? [`examples/hello`](examples/hello/main.cpp) is the minimum: screen, backlight and touch.

```cpp
void setup() {
  initDisplay(200);   // brightness 0-255
  initTouch();
}

void loop() {
  spr.fillScreen(TFT_BLACK);
  spr.drawString(isTouched() ? "Tocado" : "Hola", 90, 110);
  spr.pushSprite(0, 0);
}
```

```sh
make example PORT=/dev/cu.usbmodemXXXX
```

The driver is [`hardware.h`](src/hardware.h) / [`hardware.cpp`](src/hardware.cpp), drawing is [LovyanGFX](https://github.com/lovyan03/LovyanGFX).

## 🛠 Development

| Command | What |
| --- | --- |
| `make build` / `make flash` | compile / flash over USB |
| `OTA_PASS=… make ota HOST=<ip>` | flash over WiFi (or upload the `.bin` in the panel) |
| `make monitor` | serial monitor |
| `make test` | the real firmware sources, compiled for your PC and tested in Docker |
| `make lint` | cppcheck |
| `make check` | lint + test, what CI and the pre-commit hook run |
| `make screenshots` | regenerate the pictures above |
| `make hooks` | enable the pre-commit hook |

```
src/             firmware
  battery_view.h   pure logic: units, colours, waves, sun position
  battery.cpp      home screen
  screens.cpp      extra screens
  ha_client.cpp    Home Assistant REST client
  portal.cpp       setup wizard, web panel, OTA
examples/hello   minimal sketch for the board
tests/unit       tests
tests/host       fake Arduino, WiFi and flash to run the firmware on a PC
```

The tests cover the Home Assistant client, settings, extra screens, drawing, polling, watchdog, auto brightness and the pure logic. They do **not** cover the web panel, `main.cpp` or the hardware drivers: try those on the board.

## ❓ Troubleshooting

| Symptom | Look at |
| --- | --- |
| *Sin datos* | the entity exists and is not `unavailable`; the token is valid |
| Cannot connect to Home Assistant | use `http://`, not `https://` (TLS does not fit next to the update slot) |
| Arrow points the wrong way | tick *invert* in the panel |
| Start from scratch | type `reset` in the serial monitor |

## 🔒 Security

Meant for your home network. Home Assistant is read over plain HTTP, and the token is stored unencrypted in the board's flash. Change the default panel password.

## License

[MIT](LICENSE)

---

<sub><b>Keywords:</b> ESP32-2424S012 · ESP32-C3 round display · GC9A01 240x240 · CST816S touch · Home Assistant display · home battery monitor · solar dashboard · LovyanGFX · Arduino · PlatformIO · smart home</sub>
