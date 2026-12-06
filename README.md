# CalcDeck

**An ESP32 cyberdeck with a D-pad and 4 buttons that can (oddly enough) be fitted inside a calculator.**
It runs **ANCHAN OS**, a tiny handheld operating system with a calculator, clock, stopwatch, timer, notes, a Tetris-style game and settings.
If the OLED is missing or broken, your phone or laptop can be the screen over the ESP32's own Wi-Fi.

![CalcDeck running ANCHAN OS](docs/screenshots/overview.png)

Made by **Anchan** (AnchanVolts): custom PCB, hardware and firmware, built with help from an AI assistant (see [Credits](#credits)).

**Contents:** [What is it](#what-is-calcdeck) · [Features](#features) · [Hardware](#hardware) · [Quick start](#quick-start) · [Controls](#controls) · [How it works](#how-it-works) · [Repository layout](#repository-layout) · [Roadmap](#roadmap-ideas) · [Credits](#credits) · [License](#license)

---

## What is CalcDeck?

CalcDeck is a pocket computer made of three things:

1. **A custom PCB** (designed in KiCad) that holds an ESP32 DevKit V1, eight buttons and a small OLED.
2. **ANCHAN OS**, the firmware in [`ANCHAN_OS/`](ANCHAN_OS/): seven apps, a pixel-art interface, saved notes and settings.
3. **A Wi-Fi remote screen**, so a phone or laptop browser can show the screen and press the buttons, even with no OLED fitted.

## Features

- **Seven apps:** Calculator (correct operator precedence, `%`, decimals, negatives, divide-by-zero protection), Clock (12/24 h, set time and date),
  Stopwatch, Timer (rings from any screen), Notes (on-screen keyboard, saved to flash), **Blocks** (falling-block puzzle with levels, ghost piece, saved best score) and Settings.
- **Pixel-art UI:** black-and-white 128x64 interface, boot animation, scrolling app launcher with 16x16 icons.
- **Wi-Fi remote screen:** the ESP32 creates its own network (`AnchanOS`). Open `http://192.168.4.1` on a phone or laptop to see the live screen,
  press on-screen buttons or use the keyboard. Your browser also sets the clock. Works with **no OLED at all**.
- **Solid firmware basics:** non-blocking main loop (no `delay()` waits), button debouncing + long-press + auto-repeat, redraw only when something changed,
  no heap allocation, flash-friendly storage (writes only when a value changes).
- **Easy to extend:** one file = one app; a template and an icon generator are in `ANCHAN_OS/tools/`.
- **Tested without hardware:** during development 173 automated checks ran on a PC against a simulated ESP32 and a simulated browser.

| Home | Calculator | Blocks |
|---|---|---|
| ![Home](docs/screenshots/home.png) | ![Calculator](docs/screenshots/calculator.png) | ![Blocks](docs/screenshots/blocks.png) |
| **Timer** | **Notes** | **Alarm** |
| ![Timer](docs/screenshots/timer.png) | ![Notes](docs/screenshots/notes.png) | ![Alarm](docs/screenshots/alarm.png) |

*(Real frames rendered by the firmware's own drawing code.)*

---

## Hardware

An ESP32 DevKit V1 plugs into two female headers, eight tactile buttons (a D-pad plus A, B, START and SELECT) sit around it,
a 4-pin header takes the SSD1306 OLED, and a 2-pin header brings in 5 V. The KiCad project is in [`calcDeck/`](calcDeck/).

**3D view**

![PCB 3D view](docs/hardware/pcb-3d-view.png)

**PCB layout**

![PCB layout](docs/hardware/pcb-layout.png)

### At a glance

| | |
|---|---|
| Brain | ESP32-DEVKIT-V1: dual-core 240 MHz ESP32, 520 KB RAM, typically 4 MB flash, built-in Wi-Fi |
| Display | 0.96" monochrome OLED, 128x64 pixels, SSD1306 controller, I2C (usually address `0x3C`, 3.3 V logic) |
| Input | 8 tactile buttons: D-pad (UP / DOWN / LEFT / RIGHT) + A, B, START, SELECT |
| Power | a battery (or other low-voltage source) through an **MT3608 boost module set to 5 V**, into header J4 and the DevKit's `VIN` pin. USB on the DevKit is for programming |
| Storage | the ESP32's internal flash (settings, notes, best score, last known time). No SD card |
| Wireless | built-in Wi-Fi: creates the `AnchanOS` network for the remote screen |
| Optional extras | battery gauge (`BATTERY_ADC_PIN`) and an active buzzer for the timer alarm (`BUZZER_PIN`); both are off unless you set a pin in `config.h` |
| PCB | KiCad 10 project `calcDeck`. Board size: _fill in_ mm |
| Enclosure | a calculator case _(add a photo)_ |

### How the parts connect

```mermaid
flowchart LR
  BAT["Battery"] --> BOOST["MT3608 boost module (set to 5 V)"]
  BOOST -- "J4: IN+ to VIN, IN- to GND" --> ESP["ESP32 DevKit V1 (U1)"]
  USB["USB (programming)"] --> ESP
  BTN["8 buttons SW1-SW8 (6 used)"] -- "each: GPIO to GND" --> ESP
  ESP -- "I2C: SDA GPIO21, SCL GPIO22, plus 3V3 and GND" --> OLED["SSD1306 OLED (J3)"]
  ESP -. "Wi-Fi network AnchanOS" .-> PHONE["Phone or laptop browser (remote screen)"]
```

### Board overview

| Reference | What it is | Notes |
|---|---|---|
| U1, J1, J2 | ESP32-DEVKIT-V1 and its two female header rows | match the board outline on the silkscreen when inserting it |
| J3 | 4-pin OLED header (`OLED_SSD1306`) | **check the pin order against your OLED module** |
| J4 | 2-pin 5 V power input (`PWR_5V_IN`) | from the MT3608 5 V output: IN+ goes to the ESP32 `VIN` pin, IN- to GND. See [Power](#power) |
| SW1 | `BTN_UP` | firmware: Up |
| SW2 | `BTN_DOWN` | firmware: Down |
| SW3 | `BTN_LEFT` | firmware: Left |
| SW4 | `BTN_RIGHT` | firmware: Right |
| SW5 | `BTN_A` | firmware: A (select / hard drop) |
| SW6 | `BTN_B` | firmware: B (back / pause) |
| SW7 | `BTN_START` | GPIO 32. **Not used by ANCHAN OS 1.0** (free for future features) |
| SW8 | `BTN_SELECT` | GPIO 4. **Not used by ANCHAN OS 1.0** (free for future features) |

### Pin mapping

Every GPIO number lives in one file, `ANCHAN_OS/include/config.h`. This is how the PCB is wired:

| Component | Function | `config.h` name | PCB part | ESP32 pin | Notes |
|---|---|---|---|---|---|
| OLED | SDA | `OLED_SDA_PIN` | J3 | GPIO 21 | default I2C data |
| | SCL | `OLED_SCL_PIN` | J3 | GPIO 22 | default I2C clock |
| | VCC | | J3 | 3V3 | **do not use 5 V** |
| | GND | | J3 | GND | |
| D-pad | UP | `BUTTON_UP_PIN` | SW1 | GPIO 13 | wire to GND |
| | DOWN | `BUTTON_DOWN_PIN` | SW2 | GPIO 14 | wire to GND |
| | LEFT | `BUTTON_LEFT_PIN` | SW3 | GPIO 27 | wire to GND |
| | RIGHT | `BUTTON_RIGHT_PIN` | SW4 | GPIO 26 | wire to GND |
| Actions | A (select) | `BUTTON_A_PIN` | SW5 | GPIO 25 | wire to GND |
| | B (back) | `BUTTON_B_PIN` | SW6 | GPIO 33 | wire to GND |
| | START | _not used yet_ | SW7 | GPIO 32 | wire to GND |
| | SELECT | _not used yet_ | SW8 | GPIO 4 | wire to GND |
| Power | IN+ | | J4 | VIN | from the MT3608 5 V output |
| | IN- | | J4 | GND | |

The six pins ANCHAN OS uses go into `ANCHAN_OS/include/config.h` like this (the file ships with `-1` placeholders on purpose, so the OS tells you on screen
if you forgot to set them):

```cpp
#define BUTTON_UP_PIN     13
#define BUTTON_DOWN_PIN   14
#define BUTTON_LEFT_PIN   27
#define BUTTON_RIGHT_PIN  26
#define BUTTON_A_PIN      25
#define BUTTON_B_PIN      33
```

`OLED_SDA_PIN 21` and `OLED_SCL_PIN 22` are already the defaults, and `BUTTON_ACTIVE_LOW 1` already matches buttons wired to GND.

**How the firmware reads the buttons:** each button connects its GPIO to GND. The ESP32 switches on an internal pull-up, so the pin reads HIGH
normally and LOW while pressed, and no external resistor is needed. Bouncing contacts are filtered in software (25 ms), so no capacitor is
needed either.

**Pin choice:** none of these pins are boot-strapping pins (`0 2 12 15`), flash pins (`6-11`), USB-serial pins (`1 3`) or input-only pins (`34-39`),
so every button works with the internal pull-up and cannot disturb booting.

### Power

The power path is **battery, then the MT3608 boost module (set to 5 V), then J4, then the ESP32's `VIN` pin and GND**. The DevKit's on-board regulator
turns that 5 V into the 3.3 V for the ESP32 and the OLED.

- **Set the MT3608 to 5.0 V before you connect anything else.** These modules arrive with the output trimmer at an unknown setting that can be far above 5 V. Power the module on its own, measure OUT+ to OUT- with a multimeter, turn the trimmer until it reads **5.0 V**, and only then connect it to J4. Too much voltage destroys the ESP32 and the OLED.
- Power the OLED from **3V3**, never from 5 V.
- Use a supply that can give **at least 500 mA**. The ESP32 draws short current bursts while its Wi-Fi is on; the OLED adds about 20 mA.
- **Programming over USB:** the safest way is to disconnect the battery/boost module (or unplug J4) while the USB cable is in, so two 5 V sources never meet at `VIN`.
- Battery gauge (optional): connect the battery through a 2:1 resistor divider to an ADC1 pin (`32-39`), then set `BATTERY_ADC_PIN` in `config.h`. The PCB above does not use one.

### Parts list

The full list, with prices, AliExpress links and Nepal import duty/VAT estimates, is in [`bom.csv`](bom.csv). In short:

| Qty | Ref | Part | Notes |
|---|---|---|---|
| 1 | U1 | ESP32-DEVKIT-V1 board | the pin count (30 or 38) must match your PCB's header footprint |
| 2 | J1, J2 | Female pin header rows for the DevKit | |
| 1 | | 0.96" SSD1306 I2C OLED, 128x64, 4-pin | **I2C** version (4 pins), not SPI; powered from 3V3 |
| 1 | J3 | 4-pin header | OLED connector |
| 8 | SW1-SW8 | Tactile push buttons | UP, DOWN, LEFT, RIGHT, A, B, START, SELECT |
| 1 | | MT3608 boost converter module | set to 5.0 V **before** connecting; feeds J4 |
| 1 | J4 | 2-pin header or screw terminal | 5 V input from the MT3608 |
| 1 | | Battery | the power source for the MT3608 input |
| 1 | | PCB (5 ordered) | see [PCB fabrication](#pcb-fabrication) |
| optional | | Active buzzer, resistor divider | timer sound / battery gauge |

### PCB fabrication

The board was ordered as a prototype run with these options:

| Setting | Value |
|---|---|
| Design name | `fabricate_Y3` |
| Quantity | 5 boards |
| Solder mask | Green |
| Thickness | 1.6 mm |
| Surface finish | HASL (with lead) |
| Lead time at order | 3-4 days |
| Cart price | US$33.30 for 5 boards (about US$6.66 each; shipping and import costs may be extra) |

HASL with lead is easy to hand-solder but is not lead-free (not RoHS), so wash your hands after soldering.
The KiCad project is in [`calcDeck/`](calcDeck/) and the fabrication files are in [`fabricate/`](fabricate/).

### Assembly and first power-up

1. **Solder the low parts first:** buttons, then the headers. Solder the ESP32 *headers*, not the ESP32 itself, so you can swap the board.
2. **Check for shorts before plugging anything in.** With a multimeter in continuity mode, make sure 5 V is not connected to GND, and 3.3 V is not connected to GND.
3. **Set the MT3608 to 5.0 V on its own** (see [Power](#power)), then connect it to J4 with the right polarity: IN+ to the `VIN` side, IN- to GND.
4. **Check the OLED pin order** (VCC, GND, SCL, SDA) against the silkscreen on J3 and make sure VCC goes to 3V3. Swapped or 5 V power can destroy the display.
5. Plug in the ESP32 (match the outline on the PCB), then the OLED.
6. **Wiring test:** in `ANCHAN_OS/include/config.h` set your six button pins and `HW_TEST_MODE 1`, upload (battery/boost disconnected, USB only), and press every button: its box on the screen lights up. A cross over a button means its pin is still `-1`. Then set `HW_TEST_MODE` back to `0` and upload again.
7. Boot normally. No picture on the OLED? Use the Wi-Fi remote screen below; the OS runs without the OLED.

### No OLED, or a broken one

ANCHAN OS detects that no OLED answers and keeps running "headless". Join the Wi-Fi **`AnchanOS`** (the password is `REMOTE_AP_PASS` in `config.h`: **change it
before you flash**) and open **http://192.168.4.1** on your phone or laptop: you get the live screen, on-screen buttons and keyboard
control (arrows / WASD, **Z** or **Enter** = A, **X** or **Esc** = B). Set `OLED_ENABLED 0` in `config.h` to stop the firmware from talking to the OLED at all.

### Hardware troubleshooting

| Symptom | Check |
|---|---|
| OLED stays black | VCC / GND order on J3, solder joints on SDA/SCL, `OLED_I2C_ADDR` (try `0x3D`), and that it is an I2C module. The serial monitor prints `OLED not used ... running headless` when nothing answers |
| A button does nothing | its GPIO in `config.h` (still `-1`?), solder joints, and `HW_TEST_MODE 1` to see it live |
| A button triggers by itself | loose joint, or the pin is a boot-strapping pin (`0 2 12 15`); move it to a good pin |
| ESP32 resets or Wi-Fi drops | weak 5 V supply or a thin cable; use a supply that gives 500 mA or more |
| Can't upload | hold the DevKit's BOOT button while it says "Connecting", try another USB cable, install the CP210x / CH340 driver |

---

## Quick start

Requires [PlatformIO](https://platformio.org/) (VS Code extension or `pip install platformio`).

```bash
git clone https://github.com/Anchan-Builds1/CalcDeck.git
cd CalcDeck/ANCHAN_OS          # the firmware (platformio.ini lives here)
# 1. edit include/config.h: set the six BUTTON_*_PIN numbers (13, 14, 27, 26, 25, 33, see the pin table above)
pio run -t upload              # compile + flash the ESP32
pio device monitor             # serial log, 115200 baud
```

In VS Code, open the **`ANCHAN_OS`** folder (not the whole repo) so PlatformIO finds `platformio.ini`.
PlatformIO downloads the ESP32 platform and the Adafruit GFX / SSD1306 / BusIO libraries by itself.

## Controls

**D-pad** moves, **A** selects, **B** goes back. Holding a direction auto-repeats. On the Wi-Fi screen: arrows / WASD, **Z** / **Enter** = A, **X** / **Esc** = B.

| App | Controls |
|---|---|
| **Home** | D-pad moves over the app grid (it scrolls), **A** opens. The left panel shows time, date, battery and status |
| **Calculator** | D-pad over the keys, **A** presses a key, **B** deletes (leaves when empty), **hold B** clears all. `200+10%` = 220, `/0` shows `DIV BY ZERO` |
| **Clock** | **A** menu: set time and date, 12/24 h. **B** back |
| **Stopwatch** | **A** start / pause / resume. **B** back (it keeps running) or reset while paused |
| **Timer** | left/right pick H/M/S, up/down change, **A** start. Running: **A** pause, **B** back (keeps counting). Rings with a flashing alarm from any screen: press any button |
| **Notes** | **A** open / new note. Editor: D-pad over the on-screen keyboard, **A** types, **B** backspace, **hold B** cancel. Up to 16 notes of 160 characters |
| **Blocks** | left/right move, up rotate, down soft drop, **A** hard drop, **B** pause menu. Best score is saved |
| **Settings** | up/down choose, left/right change. Brightness, clock format, screen timeout, animations, About |

## How it works

- **One loop, no waiting.** The firmware checks the buttons, the clock and the screen hundreds of times a second and never blocks on `delay()`, so the buttons always respond.
- **Draw on hidden paper first.** Each frame is drawn into a memory copy of the 128x64 screen (the framebuffer) and only sent when something changed. The same framebuffer feeds the Wi-Fi remote screen.
- **Apps are rooms.** Every app is one small record (`enter`, `exit`, `update`, `draw`, `background`); the app manager keeps only one on screen, and the Timer still rings from anywhere.
- **Gentle on flash.** Notes, settings and the best score are written only when a value really changed.
- **No clock battery.** The ESP32 forgets the time without power, so the OS saves it every 30 minutes and the browser sets it when you connect.

## Repository layout

```
CalcDeck/
+-- ANCHAN_OS/    firmware (PlatformIO project): platformio.ini, include/, src/, tools/
+-- calcDeck/     KiCad project (schematic + PCB)
+-- fabricate/    fabrication files for ordering the PCB
+-- docs/         screenshots and PCB images used in this README
+-- bom.csv       parts list with prices, AliExpress links and Nepal duty/VAT estimates
+-- LICENSE       MIT
```

## Roadmap (ideas)

- Use the START (GPIO 32) and SELECT (GPIO 4) buttons: quick menu, pause.
- More games and apps: Snake, 2048, Minesweeper, unit converter, to-do list.
- Type notes from the laptop keyboard on the Wi-Fi screen.
- Battery gauge + low-battery warning on the PCB.
- Add the automated test suite and photos of the finished build to the repo.

## Credits

- Firmware written by **Anchan** together with an AI assistant (Claude by Anthropic): the AI wrote and refactored most of the C++ and the test suite from
  Anchan's requirements, hardware and bug reports; Anchan designed the hardware and PCB, tested on the real device and directed the features.
- Libraries (installed by PlatformIO, not included here): [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library),
  [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306), [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) (BSD licensed),
  and the Arduino-ESP32 core.

## License

[MIT](LICENSE) - use it, change it, learn from it.
