# ANCHAN OS 1.0
A tiny handheld PDA operating system for **ESP32 + 0.96" SSD1306 OLED (128x64) + 6 buttons**.
Black-and-white pixel UI, seven apps (six tools + the **Blocks** game), saved notes, settings and high score. Written in modular C++ (Arduino framework, PlatformIO).

```
Home -> Calculator | Clock | Stopwatch | Timer | Notes | Blocks (game) | Settings
        (the launcher scrolls, so you can add as many apps as you like)
```

---------------------------------------------------------------------------
## 1. Do this first: set your GPIO pins

Open **`include/config.h`**. All hardware pins are in that one file.

```cpp
#define BUTTON_UP_PIN     -1     // <- replace -1 with the real GPIO number
#define BUTTON_DOWN_PIN   -1
#define BUTTON_LEFT_PIN   -1
#define BUTTON_RIGHT_PIN  -1
#define BUTTON_A_PIN      -1
#define BUTTON_B_PIN      -1
```

The `-1` values are **placeholders, not real pins**. Replace every one before you upload.
If any are still `-1`, the device shows a **SETUP NEEDED** screen listing the buttons you forgot
(and the compiler prints a warning), instead of pretending to work.

* Wire each button between its GPIO and **GND** (the internal pull-up is used).
  If your buttons go to 3V3 instead, set `BUTTON_ACTIVE_LOW 0`.
* Good pins on a classic ESP32: `4 13 14 16 17 18 19 23 25 26 27 32 33`.
  Avoid `0 2 12 15` (boot pins), `6-11` (flash) and `1 3` (USB serial).
  `34 35 36 39` are input-only with **no internal pull-up** (add a 10k resistor to 3V3).
* OLED defaults: `SDA = 21`, `SCL = 22`, address `0x3C` (try `0x3D` if the screen stays blank).

Optional extras in the same file (all `-1` = not fitted): battery sensing (`BATTERY_ADC_PIN`),
an *active* buzzer for the timer alarm (`BUZZER_PIN`), timezone (`TIMEZONE_POSIX`, default Nepal UTC+5:45),
and Wi-Fi time sync (`WIFI_SYNC_ENABLED`, `WIFI_SSID`, `WIFI_PASSWORD`).

---------------------------------------------------------------------------
## 1b. No OLED (or it died)? Use your phone or laptop as the screen

ANCHAN OS can run **without any OLED**. The ESP32 creates its own Wi-Fi network and serves the screen as a web page,
with on-screen buttons, and the laptop keyboard works too.

1. Upload the firmware (ANCHAN OS detects that no OLED answers and runs "headless"; set `OLED_ENABLED 0` in `config.h` to skip the OLED completely).
2. On your phone/laptop, join the Wi-Fi network **`AnchanOS`**, password **`anchan123`** (change both in `config.h`: `REMOTE_AP_SSID`, `REMOTE_AP_PASS`).
3. Open **http://192.168.4.1** in the browser. Phones often open it by themselves ("Sign in to network"). If the phone says
   *"no internet"*, choose **stay connected**.
4. Play. The page shows the live 128x64 screen. Tap the on-screen **D-pad / A / B**, or use the keyboard:

| Key | Button |
|---|---|
| arrows or W A S D | D-pad |
| Z, Enter or Space | A |
| X, Esc or Backspace | B |

* Your browser **sets the clock automatically** when it connects (no RTC battery needed).
* The physical buttons keep working at the same time, and the buttons' `-1` pins may stay `-1` if you only use the Wi-Fi screen.
* While a browser is open the screen never "sleeps". `Settings > About` shows the network name, address and how many devices are connected.
* Turn it all off with `REMOTE_ENABLED 0` (then you need the OLED and real button pins again).
* The network is private to the ESP32 (no internet, up to 4 devices). Keep a password on it.

---------------------------------------------------------------------------
## 2. Build and upload (PlatformIO)

1. Install **VS Code** + the **PlatformIO IDE** extension (or `pip install platformio`).
2. Open the `ANCHAN_OS` folder. PlatformIO downloads the ESP32 platform and these libraries automatically:
   * Adafruit GFX Library
   * Adafruit SSD1306
   * Adafruit BusIO
3. Plug in the ESP32 and run:
   ```
   pio run -t upload        # compile + flash
   pio device monitor       # serial log (115200 baud)
   ```
   In VS Code use the **Upload** (->) and **Serial Monitor** (plug) buttons in the bottom bar.
4. If the upload sits on "Connecting......", hold the board's **BOOT** button until it starts.

Not using the Arduino IDE: this project uses PlatformIO's folder layout (`src/apps/...`).

### Recommended test order (matches the 5 build stages)
| Stage | What to check | How |
|---|---|---|
| 1 | OLED + every button wired right | set `HW_TEST_MODE 1` in config.h, upload. Press each button: its box lights up. A cross over a button = that pin is still `-1`. Then set it back to `0`. |
| 2 | Boot screen, home screen, launcher | normal build. Any button skips the boot animation. |
| 3 | Calculator, Clock, Stopwatch, Timer | try each app |
| 4 | Notes, Settings | write a note, change a setting |
| 5 | Persistence | power-cycle: notes + settings must still be there |

---------------------------------------------------------------------------
## 3. Controls

**D-pad** moves, **A** selects, **B** goes back. Holding a D-pad direction auto-repeats.

| App | Controls |
|---|---|
| **Home** | D-pad = move over the app grid (it scrolls when you have more than 6 apps), **A** = open. The left panel shows time, date, battery and status (running timer/stopwatch, or `SET TIME?`). |
| **Calculator** | D-pad = move over keys, **A** = press key, **B** = delete (leaves the app when empty), **hold B** = clear all. Keys: `0-9 . + - x / % +/- C DEL =`. Correct operator precedence; `200+10%` = 220; `/0` shows `DIV BY ZERO`; typing a digit after `=` starts fresh, an operator continues from the result. |
| **Clock** | **A** = menu: *Set time & date* (<- -> field, ^ v value, **A** save, **B** cancel), *Time format* 12H/24H, *WiFi sync* (only if enabled). **B** = back. |
| **Stopwatch** | **A** = start / pause / resume. **B** = back while running (it keeps running), **reset** while paused. |
| **Timer** | Setup: <- -> pick H/M/S, ^ v change, **A** start. Running: **A** pause, **B** back (it keeps counting in the background). Paused: **A** resume, **B** reset. When it ends the screen wakes, flashes `TIME'S UP!` (and beeps if you fitted a buzzer): press any button. |
| **Notes** | List: **A** open / `+ New note`. Note view: ^ v scroll, **A** edit, **<-** delete (asks first), **B** back. Editor: D-pad = move over the on-screen keyboard, **A** = type the key, **B** = backspace (cancels when the note is empty), **hold B** = cancel editing. Keyboard keys: `abc/ABC` (case), `SPACE`, `DEL`, `SAVE`. Up to 16 notes x 160 characters. |
| **Blocks** | Falling-block puzzle (Tetris-style). **<- ->** move (hold to slide), **^** rotate, **v** soft drop (hold), **A** hard drop, **B** pause menu (Resume / Restart / Quit). On the title screen <- -> picks the start level. Every 7 pieces you get each shape once, walls "kick" a rotating piece inward, a ghost shows where it will land, speed goes up every 10 lines. Best score is saved. If the screen sleeps mid-game it pauses by itself. |
| **Settings** | ^ v choose, <- -> change (A also works), **B** back. Brightness, clock format, screen timeout, animations, About, software version. Saved when you leave the app. |

When the screen times out it turns off; the first button press only wakes it (it is not passed to the app).

---------------------------------------------------------------------------
## 4. Architecture

```
ANCHAN_OS/
+-- platformio.ini
+-- include/
|   +-- config.h        ALL pins + tunables (edit this)
|   +-- display.h       OLED + UI helpers (header, hint bar, list rows, toast-ready dialogs)
|   +-- input.h         6 buttons: debounce, long-press, D-pad auto-repeat
|   +-- storage.h       Settings struct + notes + clock anchor (ESP32 NVS / Preferences)
|   +-- system.h        clock/timezone, Wi-Fi NTP (optional), battery, screen timeout, alarm overlay
|   +-- apps.h          App record, app IDs, app manager API
|   +-- icons.h         pixel-art 16x16 icons (generated: tools/icongen.py)
|   +-- remote.h  web_page.h   Wi-Fi remote screen API + the page the browser loads
+-- src/
|   +-- main.cpp        setup()/loop(), "SETUP NEEDED" screen, HW test mode
|   +-- display.cpp  input.cpp  storage.cpp  system.cpp
|   +-- remote.cpp      Wi-Fi access point + tiny web server (phone/laptop screen)
|   +-- boot.cpp        ANCHAN OS -> WELCOME BACK -> loading bar
|   +-- app_manager.cpp app switching + redraw-on-change + toasts
|   +-- apps/           home, calculator, clock, stopwatch, timer, notes, blocks, settings
+-- tools/icongen.py    edit the ASCII-art icons, regenerate icons.h
+-- tools/app_template.cpp   copy this to start a new app
```

* **One loop, no blocking.** `loop()` = `input::update()` -> `sys::update()` -> `appmgr::update()`. Everything is timed with `millis()`; the only `delay(1)` is a cooperative yield.
* **App = one constant `App` record** (`enter / exit / update / draw / background`). Adding an app means writing one file and adding one line to the app manager.
* **Redraw only when something changed.** Apps call `display::markDirty()`; the manager clears, draws, pushes one frame. An idle home screen redraws ~2x/s (blinking colon) or about once a minute with animations off; a paused stopwatch never redraws.
* **Background services** (`background()`): the timer keeps counting and rings from any screen.
* **No heap allocation.** Fixed buffers only (no `String`, no `new`), so no leaks or fragmentation.

### Storage and flash wear
* Settings: written **once, when you leave Settings**, and only the fields that changed.
* Notes: written only on save/delete; unchanged text is never rewritten.
* Clock anchor: saved when you set the time/sync and every 30 min (about 48 writes/day, negligible for NVS wear-levelling).

### About the clock
The ESP32 has no battery-backed clock, so the time is lost at power-off. On boot it restores the **last saved time** and marks it
unverified (`~` in the Clock header, `SET TIME?` on Home) until you set it or sync it. Enable Wi-Fi sync in `config.h`
to fix it with one press.

---------------------------------------------------------------------------
## 5. Adding your own app

An app is one file with five small functions. Three tiny edits register it; the launcher scrolls automatically.

1. **Write the app.** Copy `tools/app_template.cpp` to `src/apps/myapp.cpp` and edit it. It already compiles and shows a counter.
   ```cpp
   void enter()  {...}   // app opened            void update(uint32_t now) {...}  // every loop: buttons + logic
   void leave()  {...}   // app closed            void draw() {...}                // paint the screen
   const App appMyApp = {"MyApp", nullptr /*icon*/, enter, leave, update, draw, nullptr /*background*/};
   ```
2. **Add an ID** in `include/apps.h` (put it where you want it in the launcher; keep `APP_SETTINGS` last if you like):
   ```cpp
   APP_BLOCKS, APP_MYAPP, APP_SETTINGS,                      // in enum AppId
   extern const App appHome, ..., appBlocks, appMyApp, appSettings;
   ```
3. **Register it** in `src/app_manager.cpp` (same order as the enum):
   ```cpp
   &appBlocks, &appMyApp, &appSettings
   ```
4. *(Optional)* **Icon.** With `nullptr` the launcher shows the app's first letter. For a pixel-art icon, add a 16x16 ASCII drawing to
   `tools/icongen.py`, run `python3 tools/icongen.py`, `#include "icons.h"` in your file and use `ICON_MYAPP`.

Handy building blocks: `display::header / hint / listRow / dialog / textCenter`, `appmgr::toast("SAVED")`, `storage::loadScore("key") / saveScore("key", n)`
for tiny saved numbers, `settings.*` for the user's settings, `sys::nowLocal()` for the clock, and `background()` if your app must keep running when it is not on screen (the Timer does).
Rules: never block (no `while` waits / long `delay()`), call `display::markDirty()` when something visible changes, use `millis()` for timing.

Ideas that fit the 6-button hardware well: Snake, 2048, Flappy-style tapper, Minesweeper, unit converter, tip calculator, coin flip / dice, countdown to an event, simple to-do checklist.

---------------------------------------------------------------------------
## 6. Troubleshooting

| Symptom | Fix |
|---|---|
| Screen shows `SETUP NEEDED` | A `BUTTON_*_PIN` in `config.h` is still `-1`. |
| OLED stays black | Check VCC=3V3, GND, SDA/SCL. Try `OLED_I2C_ADDR 0x3D`. The serial monitor says `OLED not used ... running headless` when nothing answers. Use the Wi-Fi screen (section 1b) in the meantime. |
| Can't see the `AnchanOS` Wi-Fi | Wait ~5 s after boot. Use a 2.4 GHz-capable phone/laptop. Check the serial monitor for `[remote] Wi-Fi ... is up`. Try another `REMOTE_AP_CHANNEL` (1, 6 or 11). |
| Joined the Wi-Fi but no page | Open `http://192.168.4.1` by hand (type `http://`, not https). Turn off mobile data / VPN. Choose "stay connected" if the phone warns about no internet. |
| Wi-Fi screen is laggy | Move closer, avoid a crowded channel, close other tabs using the page, keep to one device at a time. |
| Password rejected / build error about `REMOTE_AP_PASS` | It must be 8-63 characters (or `""` for an open network). |
| Buttons do nothing / wrong button reacts | Use `HW_TEST_MODE 1`. Check the pin numbers, that each button goes to GND, and avoid input-only pins 34-39 without resistors. If wired to 3V3 set `BUTTON_ACTIVE_LOW 0`. |
| One button triggers on its own | Loose wire or boot-strap pin (0, 2, 12, 15): move it. |
| Garbled/flipped image | Some modules are SH1106, not SSD1306. Use the U8g2 library or an SSD1306 module. |
| Upload fails | Hold BOOT while it says "Connecting", try another USB cable/port, install the CP210x / CH340 driver. |
| Time is wrong after power-off | Normal (no RTC battery). Set it in Clock, or enable Wi-Fi sync (2.4 GHz networks only). |
| Notes/settings not saved | Open the serial monitor; if flash was erased with an old sketch try `pio run -t erase` then upload again. |
| Build error about libraries | Run `pio pkg install`, check internet access. |

---------------------------------------------------------------------------
## 7. Honest status
* Everything above is implemented; nothing is left as a placeholder.
* The Wi-Fi remote screen was tested on a PC: the real request handlers against a fake web server (page, frame protocol, buttons, clock sync, captive portal, screen timeout, stuck-button protection, dead-OLED mode, driving the whole OS with no button pins at all) and the page's own JavaScript in a simulated browser (pixel-exact decoding of a real frame, touch + keyboard input, reconnecting). **Real Wi-Fi range, speed and phone behaviour are untested** - the first run on your device is the real test.
* Tested on a PC with the real Adafruit GFX library and simulated buttons/clock/flash (116 automated checks: calculator maths and key handling, stopwatch/timer timing, background alarm, notes save/delete/reload, settings persistence, screen timeout/wake, debounce, redraw rates, and the Blocks game: scoring, wall kicks, line clears, 7-bag fairness, pause, game over, saved high score; every screen was rendered and inspected; adding an app by the steps above was also verified).
* **Not yet run on real ESP32 hardware** (it needs your pins and wiring). If something differs on the device, the serial monitor and `HW_TEST_MODE` are the first tools to use.
* Wi-Fi/NTP sync is optional, off by default and only checked against a simulated radio.
