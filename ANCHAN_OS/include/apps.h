#pragma once
#include <Arduino.h>
#include "config.h"

// Every application is one constant App record. The app manager owns the
// only "current app" pointer, so switching is always enter() -> exit().
struct App {
  const char* name;
  const uint8_t* icon;               // 16x16 or nullptr
  void (*enter)();                   // called when the app becomes active
  void (*exit)();                    // called when it is left (save things here)
  void (*update)(uint32_t now);      // foreground only: input + logic
  void (*draw)();                    // foreground only: render into the framebuffer
  void (*background)(uint32_t now);  // optional: runs every loop even when not visible
};

enum AppId : uint8_t {
  APP_HOME = 0,
  APP_CALCULATOR, APP_CLOCK, APP_STOPWATCH, APP_TIMER, APP_NOTES, APP_BLOCKS, APP_SETTINGS,
  APP_COUNT
};

extern const App appHome, appCalculator, appClock, appStopwatch, appTimer, appNotes, appBlocks, appSettings;

namespace appmgr {
void begin();
void update(uint32_t now);
void open(AppId id);
void back();                         // always returns to the launcher
AppId current();
const App& app(AppId id);
void toast(const char* msg, uint16_t ms = 900);
}

// Small read-only views other screens need (home-screen status line).
namespace status {
bool     stopwatchRunning();
uint32_t stopwatchElapsedMs(uint32_t now);
bool     timerRunning();
uint32_t timerRemainingMs(uint32_t now);
}

// Calculator engine is exposed so it can be unit-tested on a PC.
namespace calc {
bool evaluate(const char* expr, double& out, const char*& err);
void format(double v, char* out, size_t n);
const char* expression();
const char* resultLine();
}

// Blocks (game) read-outs, used by tests.
namespace blocks {
uint32_t score();
uint32_t lines();
uint8_t  state();                    // 0 title, 1 play, 2 line-clear, 3 pause, 4 game over
#ifdef ANCHAN_HOST_TEST
void debugSetRow(int y, uint16_t bits);
void debugSetPiece(uint8_t type, uint8_t rot, int px, int py);
int  debugPieceX();
uint8_t debugPieceRot();
uint8_t debugPieceType();
#endif
}

void bootScreen();                   // blocking splash: ANCHAN OS -> WELCOME BACK -> loading
