// ===========================================================================
//  ANCHAN OS - app template.  Copy to src/apps/myapp.cpp, then follow README
//  section "Adding your own app" (3 small edits elsewhere).
//
//  Rules of thumb:
//   * never block: no while(...) waiting, no long delay(); use millis().
//   * call display::markDirty() whenever something visible changes -
//     draw() is only called when needed (saves power, keeps buttons snappy).
//   * input::pressed(BTN_x) is true for ONE frame per press.
//   * appmgr::back() returns to the launcher.
// ===========================================================================
#include "apps.h"
#include "display.h"
#include "input.h"
// #include "storage.h"   // storage::loadScore()/saveScore() for a high score, settings, ...
// #include "icons.h"     // if you added ICON_MYAPP with tools/icongen.py

namespace {

int g_count = 0;

void enter() {                       // app opened
  g_count = 0;
  display::markDirty();
}

void leave() {}                      // app closed (save anything here)

void update(uint32_t now) {          // runs every loop while the app is on screen
  (void)now;
  if (input::pressed(BTN_A)) { g_count++; display::markDirty(); }
  if (input::pressed(BTN_B)) appmgr::back();
}

void draw() {                        // draw into the framebuffer (already cleared)
  display::header("MY APP");
  char b[16];
  snprintf(b, sizeof b, "%d", g_count);
  display::textCenter(22, b, 3);
  display::hint("A:+1", "B:BACK");
}

}  // namespace

//                        name     icon     enter  exit   update  draw  background (or nullptr)
const App appMyApp = {"MyApp", nullptr, enter, leave, update, draw, nullptr};
