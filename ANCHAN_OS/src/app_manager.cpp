#include "apps.h"
#include "display.h"
#include "input.h"
#include "system.h"

namespace appmgr {
namespace {

const App* const kApps[APP_COUNT] = {
  &appHome, &appCalculator, &appClock, &appStopwatch, &appTimer, &appNotes, &appBlocks, &appSettings
};

AppId    g_cur = APP_HOME;
char     g_toast[20];
uint32_t g_toastUntil = 0;

void drawToast() {
  if (!g_toastUntil) return;
  int w = display::textWidth(g_toast) + 10;
  int x = (OLED_WIDTH - w) / 2;
  oled.fillRoundRect(x, 42, w, 13, 3, SSD1306_BLACK);
  oled.drawRoundRect(x, 42, w, 13, 3, SSD1306_WHITE);
  display::text(x + 5, 45, g_toast);
}

}  // namespace

void begin() {
  g_cur = APP_HOME;
  kApps[g_cur]->enter();
  display::markDirty();
}

void open(AppId id) {
  if (id >= APP_COUNT || id == g_cur) return;
  kApps[g_cur]->exit();
  g_toastUntil = 0;                       // a toast belongs to the screen that raised it
  g_cur = id;
  kApps[g_cur]->enter();
  display::markDirty();
}

void back() { open(APP_HOME); }
AppId current() { return g_cur; }
const App& app(AppId id) { return *kApps[id < APP_COUNT ? id : APP_HOME]; }

void toast(const char* msg, uint16_t ms) {
  snprintf(g_toast, sizeof g_toast, "%s", msg);
  g_toastUntil = millis() + ms;
  if (g_toastUntil == 0) g_toastUntil = 1;
  display::markDirty();
}

void update(uint32_t now) {
  // 1. Background services (timer keeps counting even when it is not on screen).
  for (uint8_t i = 0; i < APP_COUNT; i++)
    if (kApps[i]->background) kApps[i]->background(now);

  // 2. Alarm overlay owns the screen and the buttons while it is active.
  if (sys::alarmUpdate(now)) return;

  // 3. Screen asleep: the first press only wakes it up and is swallowed.
  if (display::asleep()) {
    if (input::any()) { display::wake(); input::consume(); }
    return;
  }

  if (g_toastUntil && (int32_t)(now - g_toastUntil) >= 0) {
    g_toastUntil = 0;
    display::markDirty();
  }

  // 4. Foreground app.
  kApps[g_cur]->update(now);

  // 5. Draw only when something changed.
  if (display::isDirty()) {
    display::clear();
    kApps[g_cur]->draw();
    drawToast();
    display::flush();
  }
}

}  // namespace appmgr
