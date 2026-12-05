#include "storage.h"
#include <Preferences.h>

Settings settings;

namespace storage {
namespace {

Preferences g_sys;        // namespace "anchan": settings + clock anchor
Preferences g_notes;      // namespace "notes":  n0..n15 + count
bool g_sysOk = false, g_notesOk = false;
Settings g_saved;         // what is currently in flash (to avoid redundant writes)

char    g_notes_ram[NOTES_MAX_COUNT][NOTE_MAX_LEN + 1];
uint8_t g_count = 0;

void defaults(Settings& s) {
  s.brightness = 3;
  s.clock24 = 1;
  s.timeoutIdx = 2;       // 30 s
  s.animations = 1;
  s.timerSecs = 300;      // 5 min
}

void noteKey(uint8_t i, char* key, size_t n) { snprintf(key, n, "n%u", (unsigned)i); }

void writeNote(uint8_t i) {
  if (!g_notesOk) return;
  char key[8];
  noteKey(i, key, sizeof key);
  g_notes.putString(key, g_notes_ram[i]);
}

// Write notes [from, g_count), drop keys [g_count, oldCount), then the count.
void persistFrom(uint8_t from, uint8_t oldCount) {
  if (!g_notesOk) return;
  for (uint8_t i = from; i < g_count; i++) writeNote(i);
  for (uint8_t i = g_count; i < oldCount; i++) {
    char key[8];
    noteKey(i, key, sizeof key);
    g_notes.remove(key);
  }
  g_notes.putUChar("cnt", g_count);
}

void loadNotes() {
  g_count = 0;
  if (!g_notesOk) return;
  uint8_t stored = g_notes.getUChar("cnt", 0);
  if (stored > NOTES_MAX_COUNT) stored = NOTES_MAX_COUNT;
  for (uint8_t i = 0; i < stored; i++) {
    char key[8];
    noteKey(i, key, sizeof key);
    size_t n = g_notes.getString(key, g_notes_ram[g_count], NOTE_MAX_LEN + 1);
    g_notes_ram[g_count][n] = 0;
    if (n > 0) g_count++;                  // silently skip damaged/empty slots
  }
  if (g_count != stored) persistFrom(0, stored);   // heal the flash copy
}

}  // namespace

void begin() {
  g_sysOk = g_sys.begin("anchan", false);
  g_notesOk = g_notes.begin("notes", false);
  loadSettings();
  loadNotes();
}

void loadSettings() {
  defaults(settings);
  if (g_sysOk) {
    settings.brightness = g_sys.getUChar("bri", settings.brightness);
    settings.clock24    = g_sys.getUChar("c24", settings.clock24);
    settings.timeoutIdx = g_sys.getUChar("tmo", settings.timeoutIdx);
    settings.animations = g_sys.getUChar("anim", settings.animations);
    settings.timerSecs  = g_sys.getUInt("tmr", settings.timerSecs);
  }
  if (settings.brightness > 4) settings.brightness = 3;
  settings.clock24 = settings.clock24 ? 1 : 0;
  if (settings.timeoutIdx > 4) settings.timeoutIdx = 2;
  settings.animations = settings.animations ? 1 : 0;
  if (settings.timerSecs == 0 || settings.timerSecs > 99u * 3600u) settings.timerSecs = 300;
  g_saved = settings;
}

void saveSettings() {
  if (!g_sysOk) return;
  if (settings.brightness != g_saved.brightness) g_sys.putUChar("bri", settings.brightness);
  if (settings.clock24    != g_saved.clock24)    g_sys.putUChar("c24", settings.clock24);
  if (settings.timeoutIdx != g_saved.timeoutIdx) g_sys.putUChar("tmo", settings.timeoutIdx);
  if (settings.animations != g_saved.animations) g_sys.putUChar("anim", settings.animations);
  if (settings.timerSecs  != g_saved.timerSecs)  g_sys.putUInt("tmr", settings.timerSecs);
  g_saved = settings;
}

uint8_t noteCount() { return g_count; }

const char* noteText(uint8_t i) { return i < g_count ? g_notes_ram[i] : ""; }

bool noteAdd(const char* text) {
  if (g_count >= NOTES_MAX_COUNT || !text || !*text) return false;
  snprintf(g_notes_ram[g_count], NOTE_MAX_LEN + 1, "%s", text);
  g_count++;
  persistFrom(g_count - 1, g_count - 1);
  return true;
}

bool noteUpdate(uint8_t i, const char* text) {
  if (i >= g_count || !text || !*text) return false;
  if (strcmp(g_notes_ram[i], text) == 0) return true;      // nothing to write
  snprintf(g_notes_ram[i], NOTE_MAX_LEN + 1, "%s", text);
  writeNote(i);
  return true;
}

bool noteDelete(uint8_t i) {
  if (i >= g_count) return false;
  uint8_t old = g_count;
  for (uint8_t j = i; j + 1 < g_count; j++)
    memcpy(g_notes_ram[j], g_notes_ram[j + 1], NOTE_MAX_LEN + 1);
  g_count--;
  persistFrom(i, old);
  return true;
}

uint32_t loadScore(const char* key) { return g_sysOk ? g_sys.getUInt(key, 0) : 0; }

void saveScore(const char* key, uint32_t value) {
  if (g_sysOk && g_sys.getUInt(key, 0) != value) g_sys.putUInt(key, value);   // write only when it changes
}

bool loadTime(uint32_t& epoch) {
  if (!g_sysOk || !g_sys.isKey("clk")) return false;
  epoch = g_sys.getUInt("clk", 0);
  return epoch != 0;
}

void saveTime(uint32_t epoch) {
  if (g_sysOk) g_sys.putUInt("clk", epoch);
}

}  // namespace storage
