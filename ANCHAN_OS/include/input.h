#pragma once
#include <Arduino.h>

enum Button : uint8_t { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_A, BTN_B, BTN_COUNT };

namespace input {

void begin();
void update(uint32_t now);          // call once per loop(); builds this frame's events

// Events are valid for ONE frame only.
bool pressed(Button b);             // pressed this frame (D-pad also auto-repeats)
bool longPress(Button b);           // held for LONG_PRESS_MS (fires once)
bool any();                         // any press event this frame
bool down(Button b);                // currently held (debounced)
void consume();                     // swallow this frame's events (and held buttons)

uint32_t idleMs(uint32_t now);      // time since last button activity

bool configured(Button b);          // false while the pin in config.h is still -1
uint8_t unconfiguredMask();         // bit n set => Button n has no pin
const char* name(Button b);

}  // namespace input
