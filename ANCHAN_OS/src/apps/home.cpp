#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "icons.h"

// Home screen = status panel (left) + scrolling app launcher (right):
// 3 icons per row, 2 rows visible, any number of apps (APP_COUNT - 1).
namespace {

struct View {
  char time[8];
  char ampm[3];
  char date[12];
  char year[12];
  char status[14];
  int  bat;
  bool swRunning;
};

constexpr int GX = 66, GY = 12, PX = 20, PY = 22;   // launcher grid origin / pitch
constexpr int NAPPS = APP_COUNT - 1;                // launcher entries (everything except Home)

uint8_t  g_sel = 0;                  // 0..NAPPS-1 -> AppId g_sel+1
uint8_t  g_top = 0;                  // first visible row
View     g_view, g_shown;
uint32_t g_lastBuild = 0;

void buildView(View& v) {
  memset(&v, 0, sizeof v);
  struct tm t;
  sys::nowLocal(t);
  const bool h24 = settings.clock24;
  sys::fmtHM(v.time, sizeof v.time, t, h24);
  if (settings.animations && ((millis() / 500) & 1)) {        // blinking colon
    for (char* p = v.time; *p; p++) if (*p == ':') *p = ' ';
  }
  if (!h24) snprintf(v.ampm, sizeof v.ampm, "%s", t.tm_hour >= 12 ? "PM" : "AM");
  snprintf(v.date, sizeof v.date, "%s %02d %s", sys::weekdayShort(t.tm_wday), t.tm_mday, sys::monthShort(t.tm_mon));
  snprintf(v.year, sizeof v.year, "%d", t.tm_year + 1900);
  v.bat = sys::batteryPercent();

  uint32_t now = millis();
  v.swRunning = status::stopwatchRunning();
  if (status::timerRunning()) {
    uint32_t s = (status::timerRemainingMs(now) + 999) / 1000;
    if (s >= 3600) snprintf(v.status, sizeof v.status, "TM %uh%02um", (unsigned)(s / 3600), (unsigned)((s / 60) % 60));
    else           snprintf(v.status, sizeof v.status, "TM %02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  } else if (v.swRunning) {
    v.swRunning = false;
    uint32_t s = status::stopwatchElapsedMs(now) / 1000;
    snprintf(v.status, sizeof v.status, "SW %02u:%02u", (unsigned)((s / 60) % 100), (unsigned)(s % 60));
  } else if (sys::timeApprox()) {
    snprintf(v.status, sizeof v.status, "SET TIME?");
  } else {
    snprintf(v.status, sizeof v.status, "READY");
  }
}

void enter() {
  g_lastBuild = 0;
  buildView(g_view);
  display::markDirty();
}

void leave() {}

void update(uint32_t now) {
  uint8_t sel = g_sel;
  if (input::pressed(BTN_LEFT))  sel = (sel + NAPPS - 1) % NAPPS;
  if (input::pressed(BTN_RIGHT)) sel = (sel + 1) % NAPPS;
  if (input::pressed(BTN_DOWN))  sel = (sel + 3 < NAPPS) ? sel + 3 : sel % 3;          // wrap to the top row
  if (input::pressed(BTN_UP)) {
    if (sel >= 3) sel -= 3;
    else {                                                                              // wrap to the bottom row
      uint8_t last = ((NAPPS - 1) / 3) * 3 + sel;
      sel = last < NAPPS ? last : last - 3;
    }
  }
  if (sel != g_sel) {
    g_sel = sel;
    uint8_t row = g_sel / 3;
    if (row < g_top) g_top = row;
    if (row > g_top + 1) g_top = row - 1;
    display::markDirty();
  }

  if (input::pressed(BTN_A)) { appmgr::open((AppId)(g_sel + 1)); return; }

  if ((uint32_t)(now - g_lastBuild) >= 100) {     // rebuild text 10x/s, redraw only on change
    g_lastBuild = now;
    buildView(g_view);
    if (memcmp(&g_view, &g_shown, sizeof(View)) != 0) display::markDirty();
  }
}

void draw() {
  g_shown = g_view;
  const View& v = g_shown;

  // ---- left panel: clock + date + device status
  display::text(1, 4, v.time, 2);
  display::text(1, 24, v.date);
  display::text(1, 34, v.year);
  if (v.ampm[0]) display::textRight(62, 34, v.ampm);
  oled.drawFastHLine(1, 43, 60, SSD1306_WHITE);
  if (v.bat >= 0) {
    display::battery(1, 47, v.bat);
    char b[8];
    snprintf(b, sizeof b, "%d%%", v.bat);
    display::text(19, 47, b);
  } else {
    display::text(1, 47, "USB POWER");
  }
  display::text(1, 56, v.status);
  if (v.swRunning) display::textRight(62, 56, "SW");

  // ---- divider
  for (int y = 2; y < 62; y += 2) oled.drawPixel(63, y, SSD1306_WHITE);

  // ---- right panel: launcher
  display::text(68, 1, ANCHAN_OS_NAME);
  for (uint8_t r = 0; r < 2; r++) {
    for (uint8_t c = 0; c < 3; c++) {
      uint8_t i = (g_top + r) * 3 + c;
      if (i >= NAPPS) continue;
      int x = GX + c * PX, y = GY + r * PY;
      bool sel = (i == g_sel);
      if (sel) oled.fillRoundRect(x, y, 18, 18, 3, SSD1306_WHITE);
      const App& a = appmgr::app((AppId)(i + 1));
      if (a.icon) {
        display::icon16(x + 1, y + 1, a.icon, sel);
      } else {                                         // no icon yet: show the app's first letter
        char l[2] = {a.name[0], 0};
        display::text(x + 3, y + 2, l, 2, !sel);
      }
    }
  }
  display::scrollbar(126, GY, 40, (NAPPS + 2) / 3, g_top, 2);                // only drawn when there are >2 rows
  const char* nm = appmgr::app((AppId)(g_sel + 1)).name;       // centred under the grid (x 66..127)
  display::text(66 + (62 - (display::textWidth(nm) - 1)) / 2, 56, nm);
}

}  // namespace

const App appHome = {"Home", nullptr, enter, leave, update, draw, nullptr};
