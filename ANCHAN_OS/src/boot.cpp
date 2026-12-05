#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "remote.h"

// Boot sequence: ANCHAN OS -> WELCOME BACK -> loading bar -> home.
// Runs on millis() at ~30 fps; any button skips it. Static (fast) when
// Settings > Animations is OFF.
void bootScreen() {
  const bool anim = settings.animations;
  const uint32_t T_LOGO = anim ? 1100 : 350;
  const uint32_t T_WELCOME = anim ? 550 : 250;
  const uint32_t T_LOAD = anim ? 750 : 300;
  const uint32_t T_TOTAL = T_LOGO + T_WELCOME + T_LOAD;
  const char* name = ANCHAN_OS_NAME;
  const int nameLen = (int)strlen(name);

  uint32_t t0 = millis();
  uint32_t lastDraw = t0 - 33;                       // so the first frame draws immediately
  for (;;) {
    uint32_t now = millis();
    uint32_t t = now - t0;
    remote::update(now);
    input::update(now);
    if (t > 250 && input::any()) { input::consume(); break; }
    if (t >= T_TOTAL) break;
    if ((uint32_t)(now - lastDraw) < 33) { yield(); continue; }   // ~30 fps pacing without blocking
    lastDraw = now;

    display::clear();
    if (t < T_LOGO) {
      // Typewriter reveal, growing underline, then version line.
      int shown = anim ? (int)((uint32_t)nameLen * t / (T_LOGO * 6 / 10)) : nameLen;
      if (shown > nameLen) shown = nameLen;
      char buf[16];
      snprintf(buf, sizeof buf, "%.*s", shown, name);
      int fullW = display::textWidth(name, 2) - 2;
      display::text((OLED_WIDTH - fullW) / 2, 16, buf, 2);
      if (shown < nameLen && ((t / 120) & 1))            // blinking block cursor
        oled.fillRect((OLED_WIDTH - fullW) / 2 + shown * 12, 16, 10, 14, SSD1306_WHITE);
      if (shown >= nameLen || !anim) {
        uint32_t tt = anim ? t - (T_LOGO * 6 / 10) : T_LOGO;
        int half = anim ? (int)(fullW / 2 * tt / (T_LOGO * 3 / 10)) : fullW / 2;
        if (half > fullW / 2) half = fullW / 2;
        oled.drawFastHLine(64 - half, 36, half * 2, SSD1306_WHITE);
        if (!anim || half >= fullW / 2) {
          char v[24];
          snprintf(v, sizeof v, "v%s  by %s", ANCHAN_OS_VERSION, ANCHAN_OS_DEVELOPER);
          display::textCenter(44, v);
        }
      }
    } else if (t < T_LOGO + T_WELCOME) {
      // WELCOME BACK slides in from the right and settles.
      uint32_t tt = t - T_LOGO;
      int target = (OLED_WIDTH - (display::textWidth("WELCOME BACK") - 1)) / 2;
      int x = target;
      if (anim && tt < 250) { int d = (int)(250 - tt); x = target + d * d / 250; }
      display::text(x, 28, "WELCOME BACK");
    } else {
      // Loading bar under the greeting.
      uint32_t tt = t - T_LOGO - T_WELCOME;
      display::textCenter(22, "WELCOME BACK");
      oled.drawRoundRect(24, 38, 80, 8, 3, SSD1306_WHITE);
      int w = (int)(76u * tt / T_LOAD);
      if (w > 0) oled.fillRoundRect(26, 40, w, 4, 1, SSD1306_WHITE);
      static const char* const kLoading[4] = {"LOADING   ", "LOADING.  ", "LOADING.. ", "LOADING..."};
      display::textCenter(50, kLoading[anim ? (tt / 150) % 4 : 3]);   // fixed width: no jitter
    }
    display::flush();
  }
  display::markDirty();
}
