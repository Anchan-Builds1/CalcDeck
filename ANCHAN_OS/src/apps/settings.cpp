#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "remote.h"
#include "icons.h"

namespace {

enum Item : uint8_t { I_BRIGHT, I_CLOCK, I_TIMEOUT, I_ANIM, I_ABOUT, I_VERSION, I_COUNT };
constexpr int ROWS = 5;

uint8_t  g_sel = 0, g_top = 0;
bool     g_dirty = false;       // unsaved changes (flash is written once, when leaving the app)
bool     g_about = false;
uint32_t g_lastSec = 0xFFFFFFFFu;

void change(int dir) {
  switch (g_sel) {
    case I_BRIGHT:
      settings.brightness = (uint8_t)constrain((int)settings.brightness + dir, 0, 4);
      display::setBrightness(settings.brightness);                 // live preview
      break;
    case I_CLOCK:   settings.clock24 = !settings.clock24; break;
    case I_TIMEOUT: settings.timeoutIdx = (uint8_t)((settings.timeoutIdx + sys::kTimeoutCount + dir) % sys::kTimeoutCount); break;
    case I_ANIM:    settings.animations = !settings.animations; break;
    default: return;
  }
  g_dirty = true;
  display::markDirty();
}

void enter() { g_sel = 0; g_top = 0; g_about = false; g_dirty = false; display::markDirty(); }

void leave() {
  if (g_dirty) { storage::saveSettings(); g_dirty = false; }       // only writes fields that changed
}

void update(uint32_t now) {
  if (g_about) {
    if (input::pressed(BTN_B) || input::pressed(BTN_A)) { g_about = false; display::markDirty(); }
    uint32_t s = now / 1000;
    if (s != g_lastSec) { g_lastSec = s; display::markDirty(); }   // uptime ticks
    return;
  }
  if (input::pressed(BTN_UP))   { g_sel = (g_sel + I_COUNT - 1) % I_COUNT; display::markDirty(); }
  if (input::pressed(BTN_DOWN)) { g_sel = (g_sel + 1) % I_COUNT;           display::markDirty(); }
  if (g_sel < g_top) g_top = g_sel;
  if (g_sel > g_top + ROWS - 1) g_top = g_sel - (ROWS - 1);

  if (input::pressed(BTN_LEFT))  change(-1);
  if (input::pressed(BTN_RIGHT)) change(+1);
  if (input::pressed(BTN_A)) {
    if (g_sel == I_ABOUT || g_sel == I_VERSION) { g_about = true; g_lastSec = 0xFFFFFFFFu; display::markDirty(); }
    else if (g_sel == I_BRIGHT && settings.brightness == 4) change(-4);   // wrap around
    else change(+1);
  }
  if (input::pressed(BTN_B)) appmgr::back();
}

void drawAbout() {
  display::header("ABOUT");
  char b[28];
  snprintf(b, sizeof b, "%s %s", ANCHAN_OS_NAME, ANCHAN_OS_VERSION);          display::text(0, 11, b);
  snprintf(b, sizeof b, "Developer: %s", ANCHAN_OS_DEVELOPER);                display::text(0, 20, b);
#if REMOTE_ENABLED
  snprintf(b, sizeof b, "WiFi: %s", remote::ssid());                          display::text(0, 29, b);
  snprintf(b, sizeof b, "%s  (%u on)", remote::ip(), (unsigned)remote::stationCount()); display::text(0, 38, b);
#else
  snprintf(b, sizeof b, "Built: %s", __DATE__);                               display::text(0, 29, b);
  snprintf(b, sizeof b, "ESP32 @ %u MHz", (unsigned)ESP.getCpuFreqMHz());     display::text(0, 38, b);
#endif
  snprintf(b, sizeof b, "Heap: %u KB free", (unsigned)(ESP.getFreeHeap() / 1024)); display::text(0, 47, b);
  unsigned s = millis() / 1000;
  snprintf(b, sizeof b, "Uptime: %02u:%02u:%02u", s / 3600, (s / 60) % 60, s % 60);
  display::text(0, 56, b);
}

void draw() {
  if (g_about) { drawAbout(); return; }
  display::header("SETTINGS");
  static const char* const names[I_COUNT] = {"Brightness", "Clock format", "Screen timeout", "Animations", "About device", "Software"};
  for (int i = 0; i < ROWS; i++) {
    int idx = g_top + i;
    if (idx >= I_COUNT) break;
    char val[20] = "";
    switch (idx) {
      case I_BRIGHT:  snprintf(val, sizeof val, "%d/5", settings.brightness + 1); break;
      case I_CLOCK:   snprintf(val, sizeof val, "%s", settings.clock24 ? "24H" : "12H"); break;
      case I_TIMEOUT: snprintf(val, sizeof val, "%s", sys::kTimeoutLabel[settings.timeoutIdx]); break;
      case I_ANIM:    snprintf(val, sizeof val, "%s", settings.animations ? "ON" : "OFF"); break;
      case I_ABOUT:   snprintf(val, sizeof val, ">"); break;
      case I_VERSION: snprintf(val, sizeof val, "v%s", ANCHAN_OS_VERSION); break;
    }
    char shown[24];
    bool adjustable = idx <= I_ANIM;
    if (adjustable && idx == g_sel) snprintf(shown, sizeof shown, G_PTR_L " %s " G_PTR_R, val);
    else snprintf(shown, sizeof shown, "%s", val);
    display::listRow(11 + i * 10, names[idx], shown, idx == g_sel);
  }
  display::scrollbar(OLED_WIDTH - 2, 11, 50, I_COUNT, g_top, ROWS);
}

}  // namespace

const App appSettings = {"Settings", ICON_SETTINGS, enter, leave, update, draw, nullptr};
