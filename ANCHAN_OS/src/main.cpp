/*
 * ANCHAN OS 1.0 - handheld PDA firmware for ESP32 + SSD1306 OLED + 6 buttons.
 * Edit include/config.h first (button GPIOs!). See README.md.
 */
#include <Arduino.h>
#include "config.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "apps.h"
#include "remote.h"

#if (BUTTON_UP_PIN < 0) || (BUTTON_DOWN_PIN < 0) || (BUTTON_LEFT_PIN < 0) || \
    (BUTTON_RIGHT_PIN < 0) || (BUTTON_A_PIN < 0) || (BUTTON_B_PIN < 0)
#pragma message("ANCHAN OS: some BUTTON_*_PIN values in include/config.h are still -1 (placeholders). Set real GPIO numbers before using the device.")
#endif

// Shown (forever) while any button pin is still a -1 placeholder.
static void setupNeededScreen() {
  char list[48] = "";
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    if (input::configured((Button)i)) continue;
    if (*list) strncat(list, " ", sizeof list - strlen(list) - 1);
    strncat(list, input::name((Button)i), sizeof list - strlen(list) - 1);
  }
  uint32_t lastPrint = 0;
  for (;;) {
    display::clear();
    display::header("SETUP NEEDED");
    display::text(0, 12, "Edit include/config.h");
    display::text(0, 21, "Set a GPIO for:");
    oled.setTextWrap(true);
    display::text(0, 30, list);
    oled.setTextWrap(false);
    display::text(0, 54, "then upload again");
    display::flush();
    if (millis() - lastPrint > 3000) {
      lastPrint = millis();
      Serial.print("[ANCHAN OS] SETUP NEEDED: still -1 in config.h: ");
      Serial.println(list);
    }
    delay(250);            // halted state: nothing else can run without buttons
  }
}

#if HW_TEST_MODE
// Stage-1 bring-up: live view of all six buttons. Never returns.
static void hardwareTest() {
  const int bx[BTN_COUNT] = {26, 26, 12, 40, 84, 106};
  const int by[BTN_COUNT] = {14, 42, 28, 28, 40, 30};
  bool last[BTN_COUNT] = {};
  for (;;) {
    uint32_t now = millis();
    remote::update(now);
    input::update(now);
    display::clear();
    display::header("HW TEST", "ANCHAN OS");
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
      bool on = input::down((Button)i);
      if (i >= BTN_A) {
        if (on) oled.fillCircle(bx[i] + 6, by[i] + 6, 7, SSD1306_WHITE);
        else    oled.drawCircle(bx[i] + 6, by[i] + 6, 7, SSD1306_WHITE);
        display::text(bx[i] + 3, by[i] + 3, input::name((Button)i), 1, !on);
      } else {
        if (on) oled.fillRect(bx[i], by[i], 12, 12, SSD1306_WHITE);
        else    oled.drawRect(bx[i], by[i], 12, 12, SSD1306_WHITE);
      }
      if (!input::configured((Button)i)) {          // pin still -1: cross it out
        oled.drawLine(bx[i], by[i], bx[i] + 12, by[i] + 12, SSD1306_WHITE);
        oled.drawLine(bx[i] + 12, by[i], bx[i], by[i] + 12, SSD1306_WHITE);
      }
      if (on != last[i]) {
        last[i] = on;
        Serial.printf("[HW TEST] %s %s\n", input::name((Button)i), on ? "DOWN" : "up");
      }
    }
    display::text(0, 56, "X = pin not set");
    display::flush();
  }
}
#endif

void setup() {
  Serial.begin(115200);
  Serial.printf("\n%s %s by %s\n", ANCHAN_OS_NAME, ANCHAN_OS_VERSION, ANCHAN_OS_DEVELOPER);

  if (!display::begin()) {                       // only fails if RAM for the framebuffer is missing
    Serial.println("Could not allocate the framebuffer.");
    for (;;) delay(1000);
  }
  if (!display::oledPresent())
    Serial.printf("OLED not used (OLED_ENABLED=%d, nothing answered at 0x%02X): running headless - use the Wi-Fi screen.\n",
                  OLED_ENABLED, OLED_I2C_ADDR);
  input::begin();
  remote::begin();                               // Wi-Fi remote screen (no-op if REMOTE_ENABLED is 0)

#if HW_TEST_MODE
  hardwareTest();
#endif
  if (input::unconfiguredMask()) {
    if (REMOTE_ENABLED) Serial.println("Some BUTTON_*_PIN are still -1: only the Wi-Fi screen buttons will work.");
    else setupNeededScreen();                     // nothing can be pressed: explain on the OLED
  }

  storage::begin();
  display::setBrightness(settings.brightness);
  sys::begin();
  bootScreen();
  appmgr::begin();
}

void loop() {
  uint32_t now = millis();
  remote::update(now);
  input::update(now);
  sys::update(now);
  appmgr::update(now);
  delay(1);                // 1 ms cooperative yield only (never blocks the UI)
}
