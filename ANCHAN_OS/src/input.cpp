#include "input.h"
#include "config.h"
#include "remote.h"

namespace input {
namespace {

struct Btn {
  int8_t   pin;
  bool     raw, stable;
  uint32_t rawSince, pressedAt, nextRepeat;
  bool     longFired, suppress;
};

Btn      g_b[BTN_COUNT];
uint8_t  g_press, g_long;
uint32_t g_lastActivity;

const int8_t kPins[BTN_COUNT] = {
  BUTTON_UP_PIN, BUTTON_DOWN_PIN, BUTTON_LEFT_PIN, BUTTON_RIGHT_PIN, BUTTON_A_PIN, BUTTON_B_PIN
};
const char* const kNames[BTN_COUNT] = {"UP", "DOWN", "LEFT", "RIGHT", "A", "B"};

inline bool isActive(int level) { return BUTTON_ACTIVE_LOW ? (level == LOW) : (level == HIGH); }
inline uint8_t maskOf(uint8_t i) { return (uint8_t)(1u << i); }

}  // namespace

void begin() {
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    Btn& x = g_b[i];
    memset(&x, 0, sizeof x);
    x.pin = kPins[i];
    if (x.pin < 0) continue;                        // placeholder: never touch the pin
    pinMode(x.pin, BUTTON_ACTIVE_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
  }
  for (uint8_t i = 0; i < BTN_COUNT; i++) {          // a button held during boot is ignored until released
    Btn& x = g_b[i];
    if (x.pin < 0) continue;
    x.raw = x.stable = isActive(digitalRead(x.pin));
    x.suppress = x.stable;
  }
  g_press = g_long = 0;
  g_lastActivity = millis();
}

void update(uint32_t now) {
  g_press = 0;
  g_long = 0;
  const uint8_t remoteHeld = remote::buttons(now);     // buttons held in a phone/laptop browser
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    Btn& x = g_b[i];

    bool raw = (x.pin >= 0 && isActive(digitalRead(x.pin))) || (remoteHeld & maskOf(i));
    if (raw != x.raw) { x.raw = raw; x.rawSince = now; }

    // Debounce: accept a new level only after it has been stable for DEBOUNCE_MS.
    if (x.raw != x.stable && (uint32_t)(now - x.rawSince) >= DEBOUNCE_MS) {
      x.stable = x.raw;
      g_lastActivity = now;
      if (x.stable) {
        g_press |= maskOf(i);
        x.pressedAt = now;
        x.nextRepeat = now + REPEAT_DELAY_MS;
        x.longFired = false;
        x.suppress = false;
      }
    }

    if (x.stable && !x.suppress) {
      if (!x.longFired && (uint32_t)(now - x.pressedAt) >= LONG_PRESS_MS) {
        g_long |= maskOf(i);
        x.longFired = true;
        g_lastActivity = now;
      }
      if (i <= BTN_RIGHT && (int32_t)(now - x.nextRepeat) >= 0) {   // D-pad auto-repeat
        g_press |= maskOf(i);
        x.nextRepeat = now + REPEAT_INTERVAL_MS;
        g_lastActivity = now;
      }
    }
  }
}

bool pressed(Button b)   { return g_press & maskOf(b); }
bool longPress(Button b) { return g_long & maskOf(b); }
bool any()               { return g_press != 0; }
bool down(Button b)      { return g_b[b].stable; }

void consume() {
  g_press = g_long = 0;
  for (uint8_t i = 0; i < BTN_COUNT; i++)
    if (g_b[i].stable) g_b[i].suppress = true;       // no long/repeat events until released
}

uint32_t idleMs(uint32_t now) { return (uint32_t)(now - g_lastActivity); }

bool configured(Button b) { return kPins[b] >= 0; }

uint8_t unconfiguredMask() {
  uint8_t m = 0;
  for (uint8_t i = 0; i < BTN_COUNT; i++) if (kPins[i] < 0) m |= maskOf(i);
  return m;
}

const char* name(Button b) { return kNames[b]; }

}  // namespace input
