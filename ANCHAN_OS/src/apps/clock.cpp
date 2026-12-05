#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "icons.h"

namespace {

enum Mode : uint8_t { M_VIEW, M_MENU, M_EDIT };

Mode     g_mode = M_VIEW;
uint8_t  g_menuSel = 0;
uint32_t g_lastKey = 0xFFFFFFFFu;
uint8_t  g_lastSync = 255;

struct Edit { int y, mo, d, h, mi; uint8_t field; } g_ed;   // fields: 0 Y, 1 Mo, 2 D, 3 H, 4 Mi

uint8_t menuCount() { return sys::wifiSyncAvailable() ? 3 : 2; }

void beginEdit() {
  struct tm t;
  sys::nowLocal(t);
  g_ed = {t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, 3};
}

void adjust(int dir) {
  Edit& e = g_ed;
  switch (e.field) {
    case 0: e.y += dir;  if (e.y < 2024) e.y = 2099; if (e.y > 2099) e.y = 2024; break;
    case 1: e.mo += dir; if (e.mo < 1) e.mo = 12;     if (e.mo > 12) e.mo = 1;    break;
    case 2: {
      int dim = sys::daysInMonth(e.y, e.mo);
      e.d += dir; if (e.d < 1) e.d = dim; if (e.d > dim) e.d = 1;
      break;
    }
    case 3: e.h = (e.h + dir + 24) % 24;  break;
    case 4: e.mi = (e.mi + dir + 60) % 60; break;
  }
  int dim = sys::daysInMonth(e.y, e.mo);
  if (e.d > dim) e.d = dim;
}

void saveEdit() {
  struct tm t;
  memset(&t, 0, sizeof t);
  t.tm_year = g_ed.y - 1900; t.tm_mon = g_ed.mo - 1; t.tm_mday = g_ed.d;
  t.tm_hour = g_ed.h; t.tm_min = g_ed.mi; t.tm_sec = 0;
  sys::setLocal(t);
}

void enter() { g_mode = M_VIEW; g_menuSel = 0; g_lastKey = 0xFFFFFFFFu; display::markDirty(); }
void leave() {}

void toggleFormat() { settings.clock24 = !settings.clock24; storage::saveSettings(); display::markDirty(); }

void update(uint32_t now) {
  if (g_mode == M_VIEW) {
    if (input::pressed(BTN_A)) { g_mode = M_MENU; g_menuSel = 0; display::markDirty(); }
    if (input::pressed(BTN_B)) { appmgr::back(); return; }
    // Redraw once per second (twice when the colon blinks).
    uint32_t key = (uint32_t)time(nullptr) * 2 + (settings.animations ? ((now / 500) & 1) : 0);
    if (key != g_lastKey) { g_lastKey = key; display::markDirty(); }
    return;
  }

  if (g_mode == M_MENU) {
    uint8_t n = menuCount();
    if (input::pressed(BTN_UP))   { g_menuSel = (g_menuSel + n - 1) % n; display::markDirty(); }
    if (input::pressed(BTN_DOWN)) { g_menuSel = (g_menuSel + 1) % n;     display::markDirty(); }
    bool act = input::pressed(BTN_A);
    if (g_menuSel == 1 && (input::pressed(BTN_LEFT) || input::pressed(BTN_RIGHT))) act = true;
    if (act) {
      if (g_menuSel == 0) { beginEdit(); g_mode = M_EDIT; display::markDirty(); }
      else if (g_menuSel == 1) toggleFormat();
      else sys::startSync();
    }
    if (input::pressed(BTN_B)) { g_mode = M_VIEW; display::markDirty(); }
    if ((uint8_t)sys::syncState() != g_lastSync) {          // sync progress / result
      g_lastSync = (uint8_t)sys::syncState();
      display::markDirty();
      if (g_lastSync == sys::SYNC_OK) appmgr::toast("TIME SYNCED");
      if (g_lastSync == sys::SYNC_FAIL) appmgr::toast("SYNC FAILED");
    }
    return;
  }

  // M_EDIT
  if (input::pressed(BTN_LEFT))  { g_ed.field = (g_ed.field + 4) % 5; display::markDirty(); }
  if (input::pressed(BTN_RIGHT)) { g_ed.field = (g_ed.field + 1) % 5; display::markDirty(); }
  if (input::pressed(BTN_UP))    { adjust(+1); display::markDirty(); }
  if (input::pressed(BTN_DOWN))  { adjust(-1); display::markDirty(); }
  if (input::pressed(BTN_A)) { saveEdit(); g_mode = M_VIEW; appmgr::toast("TIME SET"); }
  if (input::pressed(BTN_B)) { g_mode = M_MENU; display::markDirty(); }
}

// Draw a 2-char (or n-char) number at size 2, inverted when selected.
void field(int x, int y, const char* s, bool sel) {
  int w = (int)strlen(s) * 12;
  if (sel) oled.fillRect(x - 2, y - 2, w + 2, 19, SSD1306_WHITE);
  display::text(x, y, s, 2, !sel);
}

void drawView() {
  struct tm t;
  sys::nowLocal(t);
  const bool h24 = settings.clock24;
  char hdr[8];
  snprintf(hdr, sizeof hdr, "%s%s", sys::timeApprox() ? "~" : "", h24 ? "24H" : "12H");
  display::header("CLOCK", hdr);

  char hm[8];
  sys::fmtHM(hm, sizeof hm, t, h24);
  char sec[4];
  snprintf(sec, sizeof sec, "%02d", t.tm_sec);
  if (settings.animations && ((millis() / 500) & 1)) for (char* p = hm; *p; p++) if (*p == ':') *p = ' ';

  int tw = display::textWidth(hm, 3) - 3;
  int total = tw + 4 + 11;
  int x0 = (OLED_WIDTH - total) / 2;
  display::text(x0, 16, hm, 3);
  display::text(x0 + tw + 4, 32, sec);                       // seconds, bottom-aligned with the digits
  if (!h24) display::text(x0 + tw + 4, 16, t.tm_hour >= 12 ? "PM" : "AM");

  char date[24];
  snprintf(date, sizeof date, "%s %02d %s %d", sys::weekdayShort(t.tm_wday), t.tm_mday, sys::monthShort(t.tm_mon), t.tm_year + 1900);
  display::textCenter(45, date);
  display::hint("A:MENU", "B:BACK");
}

void drawMenu() {
  display::header("CLOCK MENU");
  display::listRow(12, "Set time & date", ">", g_menuSel == 0);
  display::listRow(22, "Time format", settings.clock24 ? "24H" : "12H", g_menuSel == 1);
  if (sys::wifiSyncAvailable()) {
    static const char* const lbl[] = {"idle", "joining", "syncing", "OK", "FAILED"};
    display::listRow(32, "WiFi sync", lbl[sys::syncState()], g_menuSel == 2);
  }
  display::hint("A:SELECT", "B:BACK");
}

void drawEdit() {
  display::header("SET TIME", "24H");
  char b[8];
  const int dx = 5, dy = 13, tx = 35, ty = 31;
  snprintf(b, sizeof b, "%04d", g_ed.y);  field(dx, dy, b, g_ed.field == 0);
  display::text(dx + 48, dy, "-", 2);
  snprintf(b, sizeof b, "%02d", g_ed.mo); field(dx + 60, dy, b, g_ed.field == 1);
  display::text(dx + 84, dy, "-", 2);
  snprintf(b, sizeof b, "%02d", g_ed.d);  field(dx + 96, dy, b, g_ed.field == 2);
  snprintf(b, sizeof b, "%02d", g_ed.h);  field(tx, ty, b, g_ed.field == 3);
  display::text(tx + 24, ty, ":", 2);
  snprintf(b, sizeof b, "%02d", g_ed.mi); field(tx + 36, ty, b, g_ed.field == 4);
  display::textCenter(48, G_LEFT G_RIGHT ":FIELD  " G_UP G_DOWN ":VALUE");
  display::hint("A:SAVE", "B:CANCEL");
}

void draw() {
  if (g_mode == M_VIEW) drawView();
  else if (g_mode == M_MENU) drawMenu();
  else drawEdit();
}

}  // namespace

const App appClock = {"Clock", ICON_CLOCK, enter, leave, update, draw, nullptr};
