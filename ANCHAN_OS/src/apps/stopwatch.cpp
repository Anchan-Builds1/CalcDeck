#include "apps.h"
#include "display.h"
#include "input.h"
#include "icons.h"

namespace {

enum State : uint8_t { IDLE, RUN, PAUSED };

State    g_st = IDLE;
uint32_t g_accum = 0;          // ms accumulated before the current run segment
uint32_t g_startedAt = 0;      // millis() when the current segment began
uint32_t g_lastRedraw = 0;

uint32_t elapsed(uint32_t now) { return g_accum + (g_st == RUN ? (uint32_t)(now - g_startedAt) : 0); }

void fmt(char* out, size_t n, uint32_t ms) {
  unsigned h = ms / 3600000UL, m = (ms / 60000UL) % 60, s = (ms / 1000UL) % 60, cs = (ms % 1000UL) / 10;
  if (h) snprintf(out, n, "%u:%02u:%02u", h, m, s);
  else   snprintf(out, n, "%02u:%02u.%02u", m, s, cs);
}

void enter() { display::markDirty(); }
void leave() {}

void update(uint32_t now) {
  if (input::pressed(BTN_A)) {
    if (g_st == IDLE)        { g_accum = 0; g_startedAt = now; g_st = RUN; }
    else if (g_st == RUN)    { g_accum += (uint32_t)(now - g_startedAt); g_st = PAUSED; }
    else                     { g_startedAt = now; g_st = RUN; }
    display::markDirty();
  }
  if (input::pressed(BTN_B)) {
    if (g_st == PAUSED) { g_st = IDLE; g_accum = 0; display::markDirty(); }   // reset
    else appmgr::back();                                                     // keeps running in background
  }
  if (g_st == RUN && (uint32_t)(now - g_lastRedraw) >= 33) {                 // ~30 fps while running
    g_lastRedraw = now;
    display::markDirty();
  }
}

void draw() {
  display::header("STOPWATCH");
  char buf[16];
  fmt(buf, sizeof buf, elapsed(millis()));
  display::textCenter(20, buf, 2);
  display::textCenter(42, g_st == RUN ? "RUNNING" : g_st == PAUSED ? "PAUSED" : "READY");
  if (g_st == IDLE)        display::hint("A:START", "B:BACK");
  else if (g_st == RUN)    display::hint("A:PAUSE", "B:BACK");
  else                     display::hint("A:RESUME", "B:RESET");
}

}  // namespace

namespace status {
bool stopwatchRunning() { return g_st == RUN; }
uint32_t stopwatchElapsedMs(uint32_t now) { return elapsed(now); }
}

const App appStopwatch = {"Stopwatch", ICON_STOPWATCH, enter, leave, update, draw, nullptr};
