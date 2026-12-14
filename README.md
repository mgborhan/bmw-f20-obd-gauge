**English** | [Türkçe](README.tr.md)

# BMW F20 (N13) – Coolant and Oil Temperature Gauge

The BMW F20 dashboard has no oil temperature display. This project reads coolant temperature, oil temperature and battery voltage through a WiFi ELM327 OBD adapter (V-Gate / V-LINK) and shows them on a 1.28" round screen. It is built around an ESP32-C3, housed in a 3D-printed case and powered from the car's 12 V socket.

![Device running in the car](docs/arac_ici.jpg)

▶ **Demo video:** https://youtu.be/HbCTfbEP7pc (Turkish, no voice-over)

> **Warning:** this is an unofficial hobby project, provided as-is without any warranty. It talks to your car's diagnostic bus, takes power from the car's electrical system and has a display that can distract you while driving. It is **not** a safety device. Everything is at your own risk. Read [Disclaimer and limits](#disclaimer-and-limits) before building or using it.

## How it works

1. The ESP32-C3 joins the adapter's WiFi network (`V-LINK`) and talks to `192.168.0.10:35000` over TCP.
2. Coolant temperature is read with a standard OBD-II PID. Oil temperature uses a BMW-specific diagnostic request (ECU 18, DID `DA25`). Battery voltage is read as well.
3. Values are drawn on the round display as two arcs with large numbers. Optionally the ESP32 can also open its own WiFi network and serve a web gauge page to a phone (default: off).

The oil temperature request has been **tested on an F20 with the N13 engine only**. It is not verified on other engines or models.

## Hardware

| Part | Note |
|---|---|
| ESP32-C3 SuperMini | Main controller |
| GC9A01 1.28" round SPI display (240×240) | The module has no CS or backlight pin, CS is left unconnected |
| WiFi ELM327 OBD adapter (V-Gate / V-LINK) | Stays plugged into the car |
| 12 V → 5 V converter (MP1584 or a car USB charger) | Powered from the cigarette lighter socket. Use a protected (fused), good quality one |
| 3D-printed case | See `case/` and Releases |

### Display wiring

| Display | ESP32-C3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO4 |
| SDA | GPIO6 |
| DC | GPIO7 |
| RST | GPIO5 |
| CS | Not connected |

A push button between **GPIO3 and GND** changes the display: short press = next theme, long press = switch color theme (green ↔ orange).

![Gauge themes (computer-rendered preview)](docs/temalar_onizleme.png)

10 gauge themes, a short boot screen showing the text "BMW" (no logo or graphics), red alarm at coolant ≥ 118 °C or oil ≥ 120 °C.

> **Status:** the firmware (OBD readings, 10 themes, button) and the case were built, installed and have been in use in the author's F20 (N13) without problems. The boot screen shows the text "BMW" (it replaced an earlier logo animation). This is one car with one adapter, so results on other cars, engines or adapters are not guaranteed. Please report any problems you see.

## Software setup

1. Install the **ESP32 board package** (3.x) in the Arduino IDE and select ESP32C3 Dev Module. Tools → Partition Scheme: **"Huge APP (3MB No OTA/1MB SPIFFS)"** is recommended (the program is smaller since the boot animation was removed, so the default scheme may also fit, not tested).
2. Install the **GFX Library for Arduino**. No other libraries are needed (the font is embedded in `ekran_font.h`).
3. Open the `firmware/f20_obd_gauge/` folder and upload `f20_obd_gauge.ino`.
4. If needed, change the settings at the top of the `.ino` file: `OBD_SSID`, `AP_ENABLED`, `AP_PASS`.

If the display shows glitches, lower `DSP_SPI_HZ` in `ekran_gauge.h` to `10000000`. Use `firmware/ekran_testi/` for a first display test. Code comments are in Turkish.

### Heat management

An ESP32-C3 can run warm inside a closed case. The following keep it only lukewarm in the car:
- CPU at 80 MHz (`setCpuFrequencyMhz(80)`)
- WiFi TX power 7 dBm, `WiFi.setSleep(true)`
- Not broadcasting its own network (`AP_ENABLED = false`, station mode only)

## Case

The current case (v4) has two parts: the front shell and a back cover with the USB-A holder in one piece (horizontal USB-C slot, button pocket). Renders are in `case/images/`. STL files are in **Releases** (they exceed GitHub's file size limit). The parametric source of the shell is in `case/source/`. See [case/README.md](case/README.md).

## Lessons learned

- The first print had a display pocket that was too small, and forcing the display damaged it. The next print used a larger pocket and the display fit with about 0.1 mm tolerance.
- Heat was solved in software: lower clock speed, lower WiFi power and no access point.
- The back cover latch slots printed too narrow. The cover still closes but does not latch firmly. The v4 case is a redesign of v3. It was printed and has been in use in the author's car without problems (latch fit, button pin and USB-C slot included).

## Disclaimer and limits

**Please read this before building or using the project.** This is a personal hobby project shared as-is, with no warranty of any kind (see [LICENSE](LICENSE)). You build, install and use it entirely at your own risk and responsibility.

### Safety
- **Driving:** looking at a display while driving can distract you. Set it up while parked, glance only when it is safe, and follow your local traffic laws. Some places restrict displays in the driver's view.
- **Placement:** do not place the device where it can block your view, the pedals or the controls, or in an airbag deployment zone, and make sure it cannot come loose and fly around the cabin in a sudden stop or crash.
- **The car's own warnings come first.** This is an unofficial extra display, not a replacement for the instrument cluster or its warning lights. The values are informational and may be wrong, delayed or missing. The alarm limits (coolant ≥ 118 °C, oil ≥ 120 °C) are the author's own choice, not manufacturer specifications. Check your car's manual and do not rely on this device to protect your engine.

### Car and diagnostics
- The software talks to the car's diagnostic bus through the OBD adapter. A wrong or unsuitable command **can change the car's behaviour or cause faults**. The built-in test page (`/test`) includes a manual command box. Only send commands you understand. Do not use it while driving. Do not send coding, writing or reset commands.
- The oil temperature request (ECU 18, DID `DA25`) has been **tested on an F20 with the N13 engine only**. It is not verified on other engines or models, and may return wrong values or be ignored. Accuracy of the displayed values has not been checked against a reference instrument.
- Modifying or connecting devices to your car may affect your warranty, insurance or inspection status. Check this for your own situation.

### Security and privacy
- Most Wi-Fi ELM327 adapters (including V-Gate / V-LINK) create an **open network with no password**. Anyone in Wi-Fi range can connect to the adapter and send commands to the car. The ESP32 also serves a web page on its address in that network, and that page has no login either. Keep the adapter unplugged when you do not need it, change the adapter's Wi-Fi settings if it allows it, and do not expose it to strangers.
- If you set `AP_ENABLED = true` (the device opens its own Wi-Fi network), set your own strong password in `AP_PASS`. A default password is intentionally not provided.
- The code does not contact the internet and does not collect or send any data. Values stay in the device.

### Electrical and heat
- The device is powered from the car's 12 V socket through a 12 V → 5 V converter. Use a good quality, protected (fused) converter or car USB charger and never connect it to the car wiring in an unprotected way. A faulty converter, short circuit or poor soldering can cause heat or fire.
- Depending on your car, the 12 V socket may stay powered after the ignition is off. The device and the adapter then keep drawing current and can drain the battery. Unplug them if the car will stand for a long time.
- Electronics in a closed case warm up. In a hot car in the sun, **PLA can soften and deform**; PETG or ASA is the safer choice for the case. Do not cover the vent slots. The firmware limits heat (80 MHz, low Wi-Fi power) but this has been tested only by the author in one car.

### Project status
- Everything was tested only in the author's single F20 (N13) with one V-Gate adapter. It works there without problems, but other cars, engines, adapters or ESP32 boards are untested.
- The v4 case was printed and is in use in the author's car without problems. This is one printer, one car and one print setup, so measure and test-fit before relying on it for yours.

### Liability and trademarks
- The author is not responsible for any damage to your car, the adapter, the display, other equipment, data, warranty or insurance, or for injury or any other loss, caused by building, installing or using this project or by errors in the documentation or code.
- BMW is a registered trademark of Bayerische Motoren Werke AG. V-Gate, V-LINK, ELM327, ESP32, Arduino, Inter and other names belong to their owners. This is an independent project, not affiliated with, endorsed by or sponsored by any of them. The names are used only to say what the project works with.

## License

MIT, see [LICENSE](LICENSE). The display font is Inter (SIL Open Font License), see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
