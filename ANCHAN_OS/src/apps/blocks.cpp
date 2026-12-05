#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "icons.h"

/*
 * BLOCKS - falling-block puzzle (Tetris-style) for the 128x64 OLED.
 *
 *   LEFT / RIGHT  move (hold to slide)       UP    rotate
 *   DOWN          soft drop (hold)           A     hard drop
 *   B             pause menu                 title: LEFT/RIGHT = start level
 *
 * Rules: 10x20 board, 7-bag randomizer (every piece appears once per 7),
 * wall kicks, 350 ms lock delay, ghost piece, level up every 10 lines (faster
 * gravity), classic scoring. The high score is saved to flash.
 */
namespace {

constexpr int BW = 10, BH = 20;          // board size in cells
constexpr int CELL = 3;                  // pixels per cell
constexpr int BX = 49, BY = 2;           // board origin on screen

constexpr uint32_t LOCK_MS = 350;        // time a grounded piece may still slide/rotate
constexpr uint8_t  MAX_LOCK_RESETS = 15;
constexpr uint32_t DAS_DELAY_MS = 160;   // sideways auto-repeat: first delay ...
constexpr uint32_t DAS_RATE_MS = 50;     // ... then repeat rate
constexpr uint32_t SOFT_MS = 45;         // soft-drop step time
constexpr const char* kHiKey = "hsb";    // flash key of the high score

// Pieces I O T S Z J L, four rotations each, as 4x4 bitmaps (bit 15 = top-left).
const uint16_t kShape[7][4] = {
  {0x0F00, 0x2222, 0x00F0, 0x4444},   // I
  {0x6600, 0x6600, 0x6600, 0x6600},   // O
  {0x4E00, 0x4640, 0x0E40, 0x4C40},   // T
  {0x6C00, 0x4620, 0x06C0, 0x8C40},   // S
  {0xC600, 0x2640, 0x0C60, 0x4C80},   // Z
  {0x8E00, 0x6440, 0x0E20, 0x44C0},   // J
  {0x2E00, 0x4460, 0x0E80, 0xC440},   // L
};

// Gravity: ms per row for levels 1..20 (after that it stays at the last value).
const uint16_t kGravityMs[20] = {800, 720, 630, 550, 470, 380, 300, 220, 160, 120,
                                 100, 90, 80, 70, 60, 50, 42, 35, 30, 25};
const uint16_t kLinePts[5] = {0, 40, 100, 300, 1200};

enum State : uint8_t { S_TITLE, S_PLAY, S_CLEAR, S_PAUSE, S_OVER };

State    g_st = S_TITLE;
uint16_t g_rows[BH];                     // bit x set = cell occupied
uint8_t  g_type, g_rot, g_next;
int8_t   g_px, g_py;
uint8_t  g_bag[7], g_bagPos = 7;

uint32_t g_score = 0, g_lines = 0, g_hi = 0;
uint8_t  g_startLevel = 0;
bool     g_newHi = false;

uint32_t g_fallAt = 0, g_lockAt = 0, g_lastNow = 0;
bool     g_grounded = false, g_softBlocked = false;
uint8_t  g_lockResets = 0;
uint32_t g_dasAt[2] = {0, 0};            // LEFT, RIGHT

uint32_t g_clearStart = 0;
uint8_t  g_clearRows[4], g_clearN = 0;

uint8_t  g_pauseSel = 0;
bool     g_prev[BTN_COUNT];

// ------------------------------------------------------------------ rules
inline uint16_t maskOf(uint8_t t, uint8_t r) { return kShape[t][r & 3]; }

bool fits(uint8_t t, uint8_t r, int px, int py) {
  uint16_t m = maskOf(t, r);
  for (int i = 0; i < 16; i++) {
    if (!(m & (0x8000 >> i))) continue;
    int x = px + (i & 3), y = py + (i >> 2);
    if (x < 0 || x >= BW || y >= BH) return false;
    if (y >= 0 && (g_rows[y] & (1u << x))) return false;
  }
  return true;
}

uint8_t level0() {                        // 0-based level used for speed + score multiplier
  uint32_t l = g_startLevel + g_lines / 10;
  return l > 19 ? 19 : (uint8_t)l;
}

uint32_t gravityMs() { return kGravityMs[level0()]; }

uint8_t drawFromBag() {                   // 7-bag: every piece once per 7 draws
  if (g_bagPos >= 7) {
    for (uint8_t i = 0; i < 7; i++) g_bag[i] = i;
    for (int i = 6; i > 0; i--) {
      int j = (int)random(i + 1);
      uint8_t t = g_bag[i]; g_bag[i] = g_bag[j]; g_bag[j] = t;
    }
    g_bagPos = 0;
  }
  return g_bag[g_bagPos++];
}

void saveHigh() {
  if (g_score > g_hi) { g_hi = g_score; g_newHi = true; storage::saveScore(kHiKey, g_hi); }
}

void gameOver() {
  saveHigh();
  g_st = S_OVER;
  display::markDirty();
}

void spawn(uint32_t now) {
  g_type = g_next;
  g_next = drawFromBag();
  g_rot = 0;
  uint16_t m = maskOf(g_type, 0);
  int top = (m & 0xF000) ? 0 : (m & 0x0F00) ? 1 : 2;      // first occupied row sits on board row 0
  g_px = 3;
  g_py = (int8_t)-top;
  g_grounded = false;
  g_lockResets = 0;
  g_fallAt = now + gravityMs();
  if (!fits(g_type, g_rot, g_px, g_py)) gameOver();
  display::markDirty();
}

void newGame(uint32_t now) {
  memset(g_rows, 0, sizeof g_rows);
  g_score = g_lines = 0;
  g_newHi = false;
  g_bagPos = 7;
  randomSeed(micros());
  g_next = drawFromBag();
  g_st = S_PLAY;
  g_softBlocked = input::down(BTN_DOWN);
  g_dasAt[0] = g_dasAt[1] = now + DAS_DELAY_MS;
  g_lastNow = now;
  spawn(now);
}

// After a successful move/rotate: refresh ground contact and extend the lock delay.
void touch(uint32_t now) {
  if (fits(g_type, g_rot, g_px, g_py + 1)) { g_grounded = false; return; }
  if (!g_grounded) { g_grounded = true; g_lockAt = now + LOCK_MS; }
  else if (g_lockResets < MAX_LOCK_RESETS) { g_lockAt = now + LOCK_MS; g_lockResets++; }
}

bool tryMove(int dx, uint32_t now) {
  if (!fits(g_type, g_rot, g_px + dx, g_py)) return false;
  g_px = (int8_t)(g_px + dx);
  touch(now);
  display::markDirty();
  return true;
}

void rotate(uint32_t now) {
  uint8_t nr = (g_rot + 1) & 3;
  static const int8_t kicks[5] = {0, -1, 1, -2, 2};       // wall kicks
  for (uint8_t k = 0; k < 5; k++) {
    if (fits(g_type, nr, g_px + kicks[k], g_py)) {
      g_px = (int8_t)(g_px + kicks[k]);
      g_rot = nr;
      touch(now);
      display::markDirty();
      return;
    }
  }
}

int dropDistance() {
  int d = 0;
  while (fits(g_type, g_rot, g_px, g_py + 1 + d)) d++;
  return d;
}

void collapse() {                         // remove the flagged rows and award points
  for (uint8_t i = 0; i < g_clearN; i++) {
    for (int y = g_clearRows[i]; y > 0; y--) g_rows[y] = g_rows[y - 1];
    g_rows[0] = 0;
  }
  g_score += (uint32_t)kLinePts[g_clearN] * (level0() + 1);
  g_lines += g_clearN;
  if (g_score > 999999) g_score = 999999;
  g_clearN = 0;
}

void lockPiece(uint32_t now) {
  uint16_t m = maskOf(g_type, g_rot);
  bool above = false;
  for (int i = 0; i < 16; i++) {
    if (!(m & (0x8000 >> i))) continue;
    int x = g_px + (i & 3), y = g_py + (i >> 2);
    if (y < 0) above = true; else g_rows[y] |= (1u << x);
  }
  g_softBlocked = input::down(BTN_DOWN);  // a still-held DOWN must not soft-drop the next piece
  if (above) { gameOver(); return; }

  g_clearN = 0;
  for (int y = 0; y < BH; y++) if (g_rows[y] == (1u << BW) - 1) g_clearRows[g_clearN++] = (uint8_t)y;
  if (g_clearN == 0) { spawn(now); return; }
  if (settings.animations) {
    g_st = S_CLEAR;
    g_clearStart = now;
    display::markDirty();
  } else {
    collapse();
    spawn(now);
  }
}

void hardDrop(uint32_t now) {
  int d = dropDistance();
  g_py = (int8_t)(g_py + d);
  g_score += 2u * (uint32_t)d;
  lockPiece(now);
}

// ------------------------------------------------------------------ app hooks
void enter() {
  g_hi = storage::loadScore(kHiKey);
  g_st = S_TITLE;
  for (uint8_t b = 0; b < BTN_COUNT; b++) g_prev[b] = input::down((Button)b);   // ignore buttons already held
  display::markDirty();
}

void leave() {
  if (g_st == S_PLAY || g_st == S_CLEAR || g_st == S_PAUSE) saveHigh();
}

void pauseGame() {
  g_st = S_PAUSE;
  g_pauseSel = 0;
  display::markDirty();
}

void resumeGame(uint32_t now) {
  g_st = S_PLAY;
  g_fallAt = now + gravityMs();
  if (g_grounded) g_lockAt = now + LOCK_MS;
  g_softBlocked = input::down(BTN_DOWN);
  g_dasAt[0] = g_dasAt[1] = now + DAS_DELAY_MS;
  display::markDirty();
}

void updatePlay(uint32_t now, const bool* e) {
  if (e[BTN_B]) { pauseGame(); return; }
  if (e[BTN_UP]) rotate(now);
  if (e[BTN_A])  { hardDrop(now); return; }

  // Sideways movement with delayed auto-repeat (DAS/ARR), driven by the held state.
  static const Button dirs[2] = {BTN_LEFT, BTN_RIGHT};
  for (uint8_t i = 0; i < 2; i++) {
    int dx = i == 0 ? -1 : +1;
    if (e[dirs[i]]) { tryMove(dx, now); g_dasAt[i] = now + DAS_DELAY_MS; }
    else if (input::down(dirs[i]) && (int32_t)(now - g_dasAt[i]) >= 0) { tryMove(dx, now); g_dasAt[i] = now + DAS_RATE_MS; }
  }

  // Gravity (soft drop = hold DOWN).
  if (!input::down(BTN_DOWN)) g_softBlocked = false;
  bool soft = input::down(BTN_DOWN) && !g_softBlocked;
  uint32_t iv = gravityMs();
  if (soft && iv > SOFT_MS) iv = SOFT_MS;
  if ((int32_t)(now - g_fallAt) >= 0) {
    g_fallAt = now + iv;
    if (fits(g_type, g_rot, g_px, g_py + 1)) {
      g_py++;
      if (soft) g_score++;
      if (!fits(g_type, g_rot, g_px, g_py + 1)) { g_grounded = true; g_lockAt = now + LOCK_MS; }
      display::markDirty();
    }
  }
  if (g_grounded && (int32_t)(now - g_lockAt) >= 0) lockPiece(now);
}

void update(uint32_t now) {
  bool e[BTN_COUNT];                      // edge-detected presses (no OS auto-repeat; the game does its own)
  for (uint8_t b = 0; b < BTN_COUNT; b++) {
    bool d = input::down((Button)b);
    e[b] = d && !g_prev[b];
    g_prev[b] = d;
  }
  bool gap = (uint32_t)(now - g_lastNow) > 1500;   // screen slept / alarm overlay / long stall

  switch (g_st) {
    case S_TITLE:
      if (e[BTN_LEFT]  && g_startLevel > 0) { g_startLevel--; display::markDirty(); }
      if (e[BTN_RIGHT] && g_startLevel < 9) { g_startLevel++; display::markDirty(); }
      if (e[BTN_A]) newGame(now);
      if (e[BTN_B]) appmgr::back();
      break;

    case S_PLAY:
      if (gap) { pauseGame(); break; }    // never punish the player for time they could not see
      updatePlay(now, e);
      break;

    case S_CLEAR:
      if ((uint32_t)(now - g_clearStart) >= 300) {
        g_st = S_PLAY;                                  // (spawn() may still flip this to game over)
        collapse();
        spawn(now);
        if (gap && g_st == S_PLAY) pauseGame();
      } else {
        static uint32_t lastFlash = 0;                  // redraw at the flash rate only
        if ((uint32_t)(now - lastFlash) >= 60) { lastFlash = now; display::markDirty(); }
      }
      break;

    case S_PAUSE:
      if (e[BTN_UP])   { g_pauseSel = (g_pauseSel + 2) % 3; display::markDirty(); }
      if (e[BTN_DOWN]) { g_pauseSel = (g_pauseSel + 1) % 3; display::markDirty(); }
      if (e[BTN_B]) resumeGame(now);
      if (e[BTN_A]) {
        if (g_pauseSel == 0) resumeGame(now);
        else if (g_pauseSel == 1) { saveHigh(); newGame(now); }
        else { saveHigh(); g_st = S_TITLE; display::markDirty(); }
      }
      break;

    case S_OVER:
      if (e[BTN_A]) newGame(now);
      if (e[BTN_B]) { g_st = S_TITLE; display::markDirty(); }
      break;
  }
  g_lastNow = now;
}

// ------------------------------------------------------------------ drawing
void cellPx(int x, int y, bool locked) {             // x,y in pixels
  oled.fillRect(x, y, CELL, CELL, SSD1306_WHITE);
  if (locked) oled.drawPixel(x + 1, y + 1, SSD1306_BLACK);   // little dimple on settled blocks
}

void ghostPx(int x, int y) {                         // corner dots only
  oled.drawPixel(x, y, SSD1306_WHITE);
  oled.drawPixel(x + 2, y, SSD1306_WHITE);
  oled.drawPixel(x, y + 2, SSD1306_WHITE);
  oled.drawPixel(x + 2, y + 2, SSD1306_WHITE);
}

void drawNext(uint8_t t) {
  uint16_t m = maskOf(t, 0);
  int minc = 4, maxc = -1, minr = 4, maxr = -1;
  for (int i = 0; i < 16; i++) if (m & (0x8000 >> i)) {
    int c = i & 3, r = i >> 2;
    if (c < minc) minc = c; if (c > maxc) maxc = c;
    if (r < minr) minr = r; if (r > maxr) maxr = r;
  }
  int ox = 89 + (16 - (maxc - minc + 1) * 4) / 2, oy = 15 + (16 - (maxr - minr + 1) * 4) / 2;
  for (int i = 0; i < 16; i++) if (m & (0x8000 >> i))
    oled.fillRect(ox + ((i & 3) - minc) * 4, oy + ((i >> 2) - minr) * 4, 3, 3, SSD1306_WHITE);
}

void num(int x, int y, uint32_t v) {
  char b[12];
  snprintf(b, sizeof b, "%lu", (unsigned long)v);
  display::text(x, y, b);
}

void drawBoard(bool flashOn) {
  oled.drawRect(BX - 1, BY - 1, BW * CELL + 2, BH * CELL + 2, SSD1306_WHITE);
  for (int y = 0; y < BH; y++) {
    bool clearing = false;
    for (uint8_t i = 0; i < g_clearN; i++) if (g_clearRows[i] == y) clearing = true;
    if (clearing && g_st == S_CLEAR) {                 // flashing rows
      if (flashOn) oled.fillRect(BX, BY + y * CELL, BW * CELL, CELL, SSD1306_WHITE);
      continue;
    }
    for (int x = 0; x < BW; x++)
      if (g_rows[y] & (1u << x)) cellPx(BX + x * CELL, BY + y * CELL, true);
  }
}

void drawPlay() {
  bool flash = ((millis() - g_clearStart) / 60) & 1;
  drawBoard(flash);

  if (g_st == S_PLAY || g_st == S_PAUSE) {
    uint16_t m = maskOf(g_type, g_rot);
    int gd = dropDistance();
    for (int i = 0; i < 16; i++) {
      if (!(m & (0x8000 >> i))) continue;
      int x = g_px + (i & 3), y = g_py + (i >> 2);
      if (gd > 0 && y + gd >= 0) ghostPx(BX + x * CELL, BY + (y + gd) * CELL);
    }
    for (int i = 0; i < 16; i++) {
      if (!(m & (0x8000 >> i))) continue;
      int x = g_px + (i & 3), y = g_py + (i >> 2);
      if (y >= 0) cellPx(BX + x * CELL, BY + y * CELL, false);
    }
  }

  // left: score / lines / level
  display::text(0, 2, "SCORE");  num(0, 11, g_score);
  display::text(0, 24, "LINES"); num(0, 33, g_lines);
  display::text(0, 46, "LEVEL"); num(0, 55, level0() + 1);
  // right: next piece + best
  display::text(89, 2, "NEXT");
  oled.drawRect(88, 14, 18, 18, SSD1306_WHITE);
  drawNext(g_next);
  display::text(89, 40, "BEST");  num(89, 49, g_score > g_hi ? g_score : g_hi);
}

void drawTitle() {
  display::textCenter(3, "BLOCKS", 2);
  // little decorative stack
  for (int i = 0; i < 4; i++) { cellPx(4 + i * 3, 12, true); cellPx(112 + i * 3, 12, true); }
  char b[24];
  snprintf(b, sizeof b, "BEST %lu", (unsigned long)g_hi);
  display::textCenter(23, b);
  snprintf(b, sizeof b, G_PTR_L " LEVEL %u " G_PTR_R, g_startLevel + 1);
  display::textCenter(34, b);
  display::textCenter(45, G_UP ":ROTATE  A:DROP");
  display::hint("A:PLAY", "B:BACK");
}

void drawMenu() {
  oled.fillRoundRect(26, 8, 76, 48, 4, SSD1306_BLACK);
  oled.drawRoundRect(26, 8, 76, 48, 4, SSD1306_WHITE);
  static const char* const items[3] = {"Resume", "Restart", "Quit"};
  display::textCenter(12, "PAUSED");
  for (uint8_t i = 0; i < 3; i++) {
    int y = 24 + i * 10;
    if (i == g_pauseSel) oled.fillRect(31, y - 1, 66, 10, SSD1306_WHITE);
    display::textCenter(y, items[i], 1, i != g_pauseSel);
  }
}

void drawOver() {
  oled.fillRoundRect(14, 10, 100, 44, 4, SSD1306_BLACK);
  oled.drawRoundRect(14, 10, 100, 44, 4, SSD1306_WHITE);
  display::textCenter(14, "GAME OVER");
  char b[24];
  snprintf(b, sizeof b, "SCORE %lu", (unsigned long)g_score);
  display::textCenter(26, b);
  if (g_newHi) display::textCenter(36, "NEW BEST!");
  else { snprintf(b, sizeof b, "BEST %lu", (unsigned long)g_hi); display::textCenter(36, b); }
  display::textCenter(45, "A:AGAIN  B:MENU");
}

void draw() {
  if (g_st == S_TITLE) { drawTitle(); return; }
  drawPlay();
  if (g_st == S_PAUSE) drawMenu();
  if (g_st == S_OVER) drawOver();
}

}  // namespace

namespace blocks {
uint32_t score() { return g_score; }
uint32_t lines() { return g_lines; }
uint8_t  state() { return (uint8_t)g_st; }
#ifdef ANCHAN_HOST_TEST
void debugSetRow(int y, uint16_t bits) { g_rows[y] = bits; }
void debugSetPiece(uint8_t type, uint8_t rot, int px, int py) { g_type = type; g_rot = rot; g_px = (int8_t)px; g_py = (int8_t)py; g_grounded = false; }
int  debugPieceX() { return g_px; }
uint8_t debugPieceRot() { return g_rot; }
uint8_t debugPieceType() { return g_type; }
#endif
}

const App appBlocks = {"Blocks", ICON_BLOCKS, enter, leave, update, draw, nullptr};
