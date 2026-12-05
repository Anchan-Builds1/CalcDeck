#pragma once
/*
 * ANCHAN OS 1.0 - hardware & build configuration
 *
 * EVERY hardware pin lives in this file. Nothing else in the project
 * hardcodes a GPIO number.
 *
 * ============================  READ ME FIRST  ============================
 *  The six BUTTON_*_PIN values below are -1 PLACEHOLDERS. They are NOT real
 *  pins. Replace each -1 with the GPIO number your button is wired to
 *  before you upload. Until you do, ANCHAN OS shows a "SETUP NEEDED"
 *  screen listing the buttons that are still unconfigured.
 *
 *  Buttons are wired between the GPIO and GND (internal pull-up is used).
 *  Pin tips for classic ESP32:
 *    good:   4 13 14 16 17 18 19 23 25 26 27 32 33
 *    avoid:  0 2 12 15 (boot strapping), 6-11 (flash), 1 3 (USB serial)
 *    careful: 34 35 36 39 are input-only and have NO internal pull-up
 *             (you must add an external 10k resistor to 3V3).
 * =========================================================================
 */

// ---------------------------------------------------------------- identity
#define ANCHAN_OS_NAME       "ANCHAN OS"
#define ANCHAN_OS_VERSION    "1.0"
#define ANCHAN_OS_DEVELOPER  "Anchan"

// ------------------------------------------------- OLED (I2C, SSD1306 128x64)
#define OLED_SDA_PIN     21
#define OLED_SCL_PIN     22
#define OLED_I2C_ADDR    0x3C        // most 0.96" modules are 0x3C, some 0x3D
#define OLED_WIDTH       128
#define OLED_HEIGHT      64
#define OLED_I2C_CLOCK   400000UL
#define OLED_ENABLED     1           // 0 = OLED dead / not fitted: never talk to it (no wasted I2C time).
                                     // With 1 the OS auto-detects a missing OLED and runs "headless" anyway.

// ------------------------------------------------------------------ buttons
//  >>> REPLACE EVERY -1 WITH A REAL GPIO NUMBER <<<
#define BUTTON_UP_PIN     -1
#define BUTTON_DOWN_PIN   -1
#define BUTTON_LEFT_PIN   -1
#define BUTTON_RIGHT_PIN  -1
#define BUTTON_A_PIN      -1
#define BUTTON_B_PIN      -1

#define BUTTON_ACTIVE_LOW 1          // 1 = button connects GPIO to GND (pull-up)
                                     // 0 = button connects GPIO to 3V3 (pull-down)

// ------------------------------------------- optional hardware (-1 = not fitted)
#define BATTERY_ADC_PIN        -1    // ADC1 pin (32-39) fed by a 2:1 divider from the battery
#define BATTERY_DIVIDER_RATIO  2.0f  // Vbat / Vpin
#define BATTERY_EMPTY_MV       3300
#define BATTERY_FULL_MV        4150

#define BUZZER_PIN             -1    // ACTIVE buzzer (beeps when driven). Used for timer alarm.
#define BUZZER_ACTIVE_HIGH     1

// ---------------------------------------------------------------- date/time
// POSIX timezone string. Nepal = UTC+5:45. Examples: "UTC0", "EST5EDT,M3.2.0,M11.1.0", "IST-5:30"
#define TIMEZONE_POSIX   "NPT-5:45"

// Optional Wi-Fi time sync (NTP). Off by default - the OS works fully without it.
// To enable: set WIFI_SYNC_ENABLED to 1 and fill in SSID + password (2.4 GHz only).
#define WIFI_SYNC_ENABLED  0
#define WIFI_SSID          ""
#define WIFI_PASSWORD      ""
#define NTP_SERVER_1       "pool.ntp.org"
#define NTP_SERVER_2       "time.google.com"

// ------------------------------------------- Wi-Fi "remote screen" (use a phone/laptop as the display)
// The ESP32 creates its own Wi-Fi network. Connect your phone/laptop to it and open
//   http://192.168.4.1
// You get the live screen, on-screen buttons and keyboard control (arrows, Z/X).
// Your browser also sets the clock automatically. The physical buttons keep working too.
#define REMOTE_ENABLED     1
#define REMOTE_AP_SSID     "AnchanOS"
#define REMOTE_AP_PASS     "anchan123"   // 8-63 characters, or "" for an open network
#define REMOTE_AP_CHANNEL  6

// ---------------------------------------------------------------- behaviour
#define DEBOUNCE_MS          25
#define LONG_PRESS_MS        600
#define REPEAT_DELAY_MS      380     // D-pad auto-repeat: delay before repeating
#define REPEAT_INTERVAL_MS   110     // ... and repeat period

#define NOTES_MAX_COUNT      16
#define NOTE_MAX_LEN         160

// Set to 1 for a standalone hardware check (shows live button states on the
// OLED and on the serial monitor). Great for verifying wiring first.
#define HW_TEST_MODE         0

// The Wi-Fi remote screen owns the radio, so station-mode NTP sync is switched off when it is on
// (the browser sets the clock instead).
#if REMOTE_ENABLED && WIFI_SYNC_ENABLED
#undef WIFI_SYNC_ENABLED
#define WIFI_SYNC_ENABLED 0
#endif
