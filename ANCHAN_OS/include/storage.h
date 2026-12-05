#pragma once
#include <Arduino.h>
#include "config.h"

struct Settings {
  uint8_t  brightness;   // 0..4
  uint8_t  clock24;      // 1 = 24h, 0 = 12h
  uint8_t  timeoutIdx;   // index into sys::kTimeoutMs
  uint8_t  animations;   // 0/1
  uint32_t timerSecs;    // last countdown duration
};
extern Settings settings;

namespace storage {

void begin();                       // opens NVS, loads settings + notes into RAM
void loadSettings();
void saveSettings();                // writes only the fields that changed

uint8_t     noteCount();
const char* noteText(uint8_t i);
bool        noteAdd(const char* text);
bool        noteUpdate(uint8_t i, const char* text);
bool        noteDelete(uint8_t i);

uint32_t loadScore(const char* key);          // high scores etc. (max 15-char key)
void     saveScore(const char* key, uint32_t value);

bool loadTime(uint32_t& epoch);
void saveTime(uint32_t epoch);

}  // namespace storage
