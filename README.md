# ANCHAN OS

**A tiny handheld PDA operating system for the ESP32** - calculator, clock, stopwatch, timer, notes, a Tetris-style game and settings,
all driven by six buttons and a 128x64 OLED. If the OLED is missing or broken, your phone or laptop can be the screen over the
ESP32's own Wi-Fi.

![ANCHAN OS screens](docs/screenshots/overview.png)

Made by **Anchan** (AnchanVolts) as a self-built handheld computer project, with help from an AI assistant (see [Credits](#credits)).

---

## Features

- **Seven apps:** Calculator (correct operator precedence, `%`, decimals, negatives, divide-by-zero protection), Clock (12/24 h, set time and date),
  Stopwatch, Timer (rings from any screen), Notes (on-screen keyboard, saved to flash), **Blocks** (falling-block puzzle with levels, ghost piece, saved best score) and Settings.
- **Pixel-art UI:** black-and-white 128x64 interface, boot animation, scrolling app launcher with 16x16 icons.
- **Wi-Fi remote screen:** the ESP32 creates its own network (`AnchanOS`). Open `http://192.168.4.1` on a phone or laptop to see the live screen,
  press on-screen buttons or use the keyboard. Your browser also sets the clock. Works with **no OLED at all**.
- **Solid firmware basics:** non-blocking main loop (no `delay()` waits), button debouncing + long-press + auto-repeat, redraw only when something changed,
  no heap allocation, flash-friendly storage (writes only when a value changes).
- **Easy to extend:** one file = one app. A template and an icon generator are included ([how](docs/USER_GUIDE.md#5-adding-your-own-app)).
- **Tested without hardware:** 173 automated checks run on a PC against a simulated ESP32 and a simulated browser ([tests](tests/README.md)).

| Home | Calculator | Blocks |
|---|---|---|
| ![Home](docs/screenshots/home.png) | ![Calculator](docs/screenshots/calculator.png) | ![Blocks](docs/screenshots/blocks.png) |
| **Timer** | **Notes** | **Alarm** |
| ![Timer](docs/screenshots/timer.png) | ![Notes](docs/screenshots/notes.png) | ![Alarm](docs/screenshots/alarm.png) |

*(These are real frames rendered by the firmware's own drawing code, produced by the test suite.)*

---

## Hardware

ANCHAN OS runs on a custom PCB designed in KiCad (project name `calcDeck`): an ESP32 DevKit V1 plugs into two female headers,
eight tactile buttons sit around it, and a 4-pin header takes the SSD1306 OLED.

**3D view**

![PCB 3D view](docs/hardware/pcb-3d-view.png)

**PCB layout**

![PCB layout](docs/hardware/pcb-layout.png)

| Part | Details |
|---|---|
| Microcontroller | ESP32-DEVKIT-V1 module on headers J1 / J2 |
| Display | 0.96" SSD1306 OLED, 128x64, I2C, on header J3 (`OLED_SSD1306`) |
| Buttons | SW1 UP, SW2 DOWN, SW3 LEFT, SW4 RIGHT, SW5 A, SW6 B, SW7 START, SW8 SELECT |
| Power | 5 V input on J4 (`PWR_5V_IN`) |

> **START and SELECT** are on the PCB, but ANCHAN OS 1.0 only uses UP / DOWN / LEFT / RIGHT / A / B. They are free for future features.
>
> **Check the OLED pin order** on J3 against your OLED module before plugging it in. VCC/GND/SCL/SDA order differs between modules and swapping power pins can destroy the display.

### Pin mapping (`include/config.h`)

All GPIO numbers live in one file. Copy the numbers from your schematic into `include/config.h`:

| Signal | `config.h` name | PCB part | GPIO |
|---|---|---|---|
| Up | `BUTTON_UP_PIN` | SW1 | _fill in_ |
| Down | `BUTTON_DOWN_PIN` | SW2 | _fill in_ |
| Left | `BUTTON_LEFT_PIN` | SW3 | _fill in_ |
| Right | `BUTTON_RIGHT_PIN` | SW4 | _fill in_ |
| A | `BUTTON_A_PIN` | SW5 | _fill in_ |
| B | `BUTTON_B_PIN` | SW6 | _fill in_ |
| OLED SDA / SCL | `OLED_SDA_PIN` / `OLED_SCL_PIN` | J3 | 21 / 22 (default, change if your PCB differs) |

The button pins ship as `-1` placeholders on purpose: until you set them, the OS tells you so on screen instead of pretending to work.

---

## Quick start

Requires [PlatformIO](https://platformio.org/) (VS Code extension or `pip install platformio`).

```bash
git clone https://github.com/<your-username>/anchan-os.git
cd anchan-os
# 1. edit include/config.h: set the six BUTTON_*_PIN numbers (see the table above)
pio run -t upload          # compile + flash the ESP32
pio device monitor         # serial log, 115200 baud
```

No OLED? Join the Wi-Fi **`AnchanOS`** (password in `include/config.h`, default `anchan123` - **change it**) and open **http://192.168.4.1**.
Arrow keys / WASD = D-pad, **Z / Enter** = A, **X / Esc** = B.

Stuck? See the [troubleshooting table](docs/USER_GUIDE.md#6-troubleshooting).

## Controls

D-pad moves, **A** selects, **B** goes back (hold a direction to auto-repeat). In **Blocks**: left/right move, up rotates, down soft-drops,
**A** hard-drops, **B** pauses. Full per-app controls are in the [user guide](docs/USER_GUIDE.md#3-controls).

---

## Project structure

```
anchan-os/
+-- platformio.ini
+-- include/                config.h (ALL pins + options), display / input / storage / system / remote headers, icons, web page
+-- src/
|   +-- main.cpp            setup() + loop()
|   +-- display.cpp input.cpp storage.cpp system.cpp remote.cpp boot.cpp app_manager.cpp
|   +-- apps/               home, calculator, clock, stopwatch, timer, notes, blocks, settings
+-- tools/                  app_template.cpp (start a new app), icongen.py (ASCII art -> icons)
+-- tests/                  host-side tests (simulated ESP32 + simulated browser)
+-- docs/                   user guide, how it works, screenshots, PCB images
```

Every app is one constant `App` record (`enter / exit / update / draw / background`) and the app manager owns the only "current app" pointer.
Details: [How it works](docs/HOW_IT_WORKS.md).

## Testing

```bash
./tests/run_tests.sh            # needs g++, git (and node for the web-page test)
```

Runs the OS, apps and game on your PC (116 checks), the Wi-Fi time-sync variant (118), a dead-OLED / no-buttons / browser-only run (32),
and the web page's JavaScript in a simulated browser (25). See [tests/README.md](tests/README.md).

## Roadmap (ideas)

- Use the START and SELECT buttons (quick menu, pause).
- More games and apps: Snake, 2048, Minesweeper, unit converter, to-do list.
- Type notes from the laptop keyboard on the Wi-Fi screen.
- Battery gauge + low-battery warning on the PCB.

## Credits

- Written by **Anchan** together with an AI assistant (Claude by Anthropic): the AI wrote and refactored most of the C++ and the test suite from
  Anchan's requirements, hardware and bug reports; Anchan designed the hardware and PCB, tested on the real device and directed the features.
- Libraries (installed by PlatformIO, not included here): [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library),
  [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306), [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) (BSD licensed),
  and the Arduino-ESP32 core.

## License

[MIT](LICENSE) - use it, change it, learn from it.
