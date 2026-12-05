#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "icons.h"

namespace {

enum State : uint8_t { SET, RUN, PAUSED, DONE };

State    g_st = SET;
bool     g_inited = false;
uint32_t g_setSecs = 300;      // duration being edited / last used
uint32_t g_totalMs = 0;        // duration of the current run (for the progress bar)
uint32_t g_endAt = 0;          // millis() deadline while running
uint32_t g_remainMs = 0;       // frozen remaining time while paused
uint8_t  g_field = 1;          // 0 H, 1 M, 2 S
uint32_t g_lastSecs = 0xFFFFFFFFu;

uint32_t remaining(uint32_t now) {
  if (g_st == RUN) { int32_t d = (int32_t)(g_endAt - now); return d > 0 ? (uint32_t)d : 0; }
  if (g_st == PAUSED) return g_remainMs;
  return 0;
}

// Runs every loop, even when another app is on screen.
void background(uint32_t now) {
  if (g_st == RUN && (int32_t)(now - g_endAt) >= 0) {
    g_st = DONE;
    sys::raiseAlarm("TIMER", "TIME'S UP!");
    display::markDirty();
  } else if (g_st == DONE && !sys::alarmActive()) {      // alarm dismissed -> ready for the next run
    g_st = SET;
    display::markDirty();
  }
}

void enter() {
  if (!g_inited) { g_setSecs = settings.timerSecs; g_inited = true; }
  g_lastSecs = 0xFFFFFFFFu;
  display::markDirty();
}
void leave() {}

void adjust(int dir) {
  int h = g_setSecs / 3600, m = (g_setSecs / 60) % 60, s = g_setSecs % 60;
  if (g_field == 0) h = (h + dir + 24) % 24;
  if (g_field == 1) m = (m + dir + 60) % 60;
  if (g_field == 2) s = (s + dir + 60) % 60;
  g_setSecs = (uint32_t)h * 3600 + (uint32_t)m * 60 + (uint32_t)s;
}

void update(uint32_t now) {
  if (g_st == SET) {
    if (input::pressed(BTN_LEFT))  { g_field = (g_field + 2) % 3; display::markDirty(); }
    if (input::pressed(BTN_RIGHT)) { g_field = (g_field + 1) % 3; display::markDirty(); }
    if (input::pressed(BTN_UP))    { adjust(+1); display::markDirty(); }
    if (input::pressed(BTN_DOWN))  { adjust(-1); display::markDirty(); }
    if (input::pressed(BTN_A)) {
      if (g_setSecs == 0) { appmgr::toast("SET A TIME"); }
      else {
        g_totalMs = g_setSecs * 1000UL;
        g_endAt = now + g_totalMs;
        g_st = RUN;
        if (settings.timerSecs != g_setSecs) { settings.timerSecs = g_setSecs; storage::saveSettings(); }
        display::markDirty();
      }
    }
    if (input::pressed(BTN_B)) appmgr::back();
  } else if (g_st == RUN) {
    if (input::pressed(BTN_A)) { g_remainMs = remaining(now); g_st = PAUSED; display::markDirty(); }
    if (input::pressed(BTN_B)) { appmgr::back(); return; }               // keeps counting in background
    uint32_t secs = (remaining(now) + 999) / 1000;
    if (secs != g_lastSecs) { g_lastSecs = secs; display::markDirty(); } // redraw once per displayed second
  } else if (g_st == PAUSED) {
    if (input::pressed(BTN_A)) { g_endAt = now + g_remainMs; g_st = RUN; display::markDirty(); }
    if (input::pressed(BTN_B)) { g_st = SET; display::markDirty(); }     // reset
  }
}

void drawSet() {
  display::header("TIMER", "SET");
  unsigned v[3] = {(unsigned)(g_setSecs / 3600), (unsigned)((g_setSecs / 60) % 60), (unsigned)(g_setSecs % 60)};
  static const char* const lbl[3] = {"H", "M", "S"};
  const int x0 = 17, y = 16;
  for (int i = 0; i < 3; i++) {
    int x = x0 + i * 36;
    char b[4];
    snprintf(b, sizeof b, "%02u", v[i]);
    if (g_field == i) oled.fillRect(x - 2, y - 2, 26, 19, SSD1306_WHITE);
    display::text(x, y, b, 2, g_field != i);
    display::text(x + 9, 36, lbl[i]);
    if (i < 2) display::text(x + 24, y, ":", 2);
  }
  display::textCenter(46, G_UP G_DOWN ":SET  " G_LEFT G_RIGHT ":MOVE");
  display::hint("A:START", "B:BACK");
}

void drawRun() {
  display::header("TIMER", g_st == PAUSED ? "PAUSED" : "RUNNING");
  uint32_t rem = remaining(millis());
  uint32_t secs = (rem + 999) / 1000;
  unsigned h = secs / 3600, m = (secs / 60) % 60, s = secs % 60;
  char b[12];
  if (h) { snprintf(b, sizeof b, "%u:%02u:%02u", h, m, s); display::textCenter(18, b, 2); }
  else   { snprintf(b, sizeof b, "%02u:%02u", m, s);        display::textCenter(14, b, 3); }
  oled.drawRoundRect(10, 42, 108, 8, 3, SSD1306_WHITE);
  int w = g_totalMs ? (int)(104ULL * rem / g_totalMs) : 0;      // 0..104 px
  if (w > 0) oled.fillRoundRect(12, 44, w, 4, 1, SSD1306_WHITE);
  display::hint(g_st == PAUSED ? "A:RESUME" : "A:PAUSE", g_st == PAUSED ? "B:RESET" : "B:BACK");
}

void draw() {
  if (g_st == SET) drawSet();
  else if (g_st == DONE) { display::header("TIMER"); display::textCenter(26, "TIME'S UP!", 2); }
  else drawRun();
}

}  // namespace

namespace status {
bool timerRunning() { return g_st == RUN; }
uint32_t timerRemainingMs(uint32_t now) { return remaining(now); }
}

const App appTimer = {"Timer", ICON_TIMER, enter, leave, update, draw, background};
