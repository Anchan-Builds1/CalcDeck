#include "apps.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "system.h"
#include "icons.h"
#include <ctype.h>

// Notes: list -> view -> edit (on-screen keyboard). Saved in NVS (see storage.cpp).
namespace {

enum Mode : uint8_t { M_LIST, M_VIEW, M_EDIT, M_CONFIRM_DEL, M_CONFIRM_DISCARD };

constexpr int COLS = 21;                      // text columns at size 1
constexpr int LIST_ROWS = 4;
constexpr int VIEW_ROWS = 5;

Mode    g_mode = M_LIST;
uint8_t g_sel = 0, g_top = 0;                 // list: 0 = "+ New note", 1..n = notes
int     g_cur = -1;                           // note index being viewed/edited (-1 = new)
uint8_t g_viewTop = 0;

char    g_draft[NOTE_MAX_LEN + 1];
uint8_t g_draftLen = 0;
bool    g_changed = false;

// ---- keyboard: 4 character rows of 13 keys + 1 row of 4 wide special keys
const char* const kRows[4] = {
  "abcdefghijklm",
  "nopqrstuvwxyz",
  "0123456789.,?",
  "!'-:;/()@#+=_",
};
struct Special { uint8_t c0, w; };            // first cell and width in cells
const Special kSpecial[4] = {{0, 3}, {3, 4}, {7, 3}, {10, 3}};   // CAPS, SPACE, DEL, SAVE
constexpr int CELL_W = 9, CELL_H = 9, KB_X = 5, KB_Y = 19;
uint8_t g_kr = 0, g_kc = 0;                   // keyboard cursor (row, col or special index)
bool    g_caps = false;

int keyCenter2(uint8_t r, uint8_t c) {        // key centre in half-cell units
  return r < 4 ? c * 2 + 1 : kSpecial[c].c0 * 2 + kSpecial[c].w;
}

void moveV(int dir) {
  int cx2 = keyCenter2(g_kr, g_kc);
  g_kr = (g_kr + 5 + dir) % 5;
  if (g_kr < 4) {
    int c = cx2 / 2;
    g_kc = c > 12 ? 12 : c;
  } else {
    uint8_t best = 0; int bestD = 1000;
    for (uint8_t i = 0; i < 4; i++) {
      int d = abs(keyCenter2(4, i) - cx2);
      if (d < bestD) { bestD = d; best = i; }
    }
    g_kc = best;
  }
}

void moveH(int dir) {
  uint8_t n = g_kr < 4 ? 13 : 4;
  g_kc = (g_kc + n + dir) % n;
}

void addChar(char c) {
  if (g_draftLen >= NOTE_MAX_LEN) { appmgr::toast("NOTE FULL"); return; }
  g_draft[g_draftLen++] = c;
  g_draft[g_draftLen] = 0;
  g_changed = true;
}

void backspace() {
  if (!g_draftLen) return;
  g_draft[--g_draftLen] = 0;
  g_changed = true;
}

void startEdit(int index) {
  g_cur = index;
  g_draftLen = 0; g_draft[0] = 0; g_changed = false;
  if (index >= 0) {
    snprintf(g_draft, sizeof g_draft, "%s", storage::noteText((uint8_t)index));
    g_draftLen = (uint8_t)strlen(g_draft);
  }
  g_kr = g_kc = 0;
  g_caps = false;
  g_mode = M_EDIT;
}

void saveDraft() {
  while (g_draftLen && g_draft[g_draftLen - 1] == ' ') g_draft[--g_draftLen] = 0;   // trim
  if (!g_draftLen) { appmgr::toast("EMPTY NOTE"); return; }
  bool ok = (g_cur < 0) ? storage::noteAdd(g_draft) : storage::noteUpdate((uint8_t)g_cur, g_draft);
  if (!ok) { appmgr::toast("SAVE FAILED"); return; }
  g_sel = (g_cur < 0) ? storage::noteCount() : (uint8_t)(g_cur + 1);
  g_mode = M_LIST;
  appmgr::toast("SAVED");
}

void pressKey() {
  if (g_kr < 4) {
    char c = kRows[g_kr][g_kc];
    addChar(g_caps && isalpha((unsigned char)c) ? (char)toupper((unsigned char)c) : c);
    return;
  }
  switch (g_kc) {
    case 0: g_caps = !g_caps; break;
    case 1: addChar(' '); break;
    case 2: backspace(); break;
    case 3: saveDraft(); break;
  }
}

void enter() { g_mode = M_LIST; g_sel = 0; g_top = 0; display::markDirty(); }
void leave() {}

void fixScroll() {
  if (g_sel < g_top) g_top = g_sel;
  if (g_sel > g_top + LIST_ROWS - 1) g_top = g_sel - (LIST_ROWS - 1);
}

int viewLines() {
  int len = (int)strlen(storage::noteText((uint8_t)g_cur));
  return len ? (len + COLS - 1) / COLS : 1;
}

void update(uint32_t now) {
  (void)now;
  switch (g_mode) {
    case M_LIST: {
      uint8_t items = storage::noteCount() + 1;
      if (input::pressed(BTN_UP))   { g_sel = (g_sel + items - 1) % items; fixScroll(); display::markDirty(); }
      if (input::pressed(BTN_DOWN)) { g_sel = (g_sel + 1) % items;         fixScroll(); display::markDirty(); }
      if (input::pressed(BTN_A)) {
        if (g_sel == 0) {
          if (storage::noteCount() >= NOTES_MAX_COUNT) appmgr::toast("NOTES FULL");
          else startEdit(-1);
        } else { g_cur = g_sel - 1; g_viewTop = 0; g_mode = M_VIEW; }
        display::markDirty();
      }
      if (input::pressed(BTN_B)) appmgr::back();
      break;
    }
    case M_VIEW: {
      int lines = viewLines();
      if (input::pressed(BTN_UP)   && g_viewTop > 0)                    { g_viewTop--; display::markDirty(); }
      if (input::pressed(BTN_DOWN) && g_viewTop + VIEW_ROWS < lines)    { g_viewTop++; display::markDirty(); }
      if (input::pressed(BTN_A))    { startEdit(g_cur); display::markDirty(); }
      if (input::pressed(BTN_LEFT)) { g_mode = M_CONFIRM_DEL; display::markDirty(); }
      if (input::pressed(BTN_B))    { g_mode = M_LIST; display::markDirty(); }
      break;
    }
    case M_EDIT: {
      if (input::pressed(BTN_LEFT))  { moveH(-1); display::markDirty(); }
      if (input::pressed(BTN_RIGHT)) { moveH(+1); display::markDirty(); }
      if (input::pressed(BTN_UP))    { moveV(-1); display::markDirty(); }
      if (input::pressed(BTN_DOWN))  { moveV(+1); display::markDirty(); }
      if (input::pressed(BTN_A))     { pressKey(); display::markDirty(); }
      if (input::pressed(BTN_B)) {                       // B = backspace; cancel when already empty
        if (g_draftLen) backspace();
        else { g_mode = g_cur >= 0 ? M_VIEW : M_LIST; }
        display::markDirty();
      }
      if (input::longPress(BTN_B)) {                     // hold B = cancel editing
        if (g_changed && g_draftLen) g_mode = M_CONFIRM_DISCARD;
        else g_mode = g_cur >= 0 ? M_VIEW : M_LIST;
        display::markDirty();
      }
      if (settings.animations) {                         // blinking text cursor
        static uint32_t lastPhase = 0;
        uint32_t ph = now / 500;
        if (ph != lastPhase) { lastPhase = ph; display::markDirty(); }
      }
      break;
    }
    case M_CONFIRM_DEL:
      if (input::pressed(BTN_A)) {
        storage::noteDelete((uint8_t)g_cur);
        g_sel = g_cur < storage::noteCount() ? (uint8_t)(g_cur + 1) : storage::noteCount();
        fixScroll();
        g_mode = M_LIST;
        appmgr::toast("DELETED");
      }
      if (input::pressed(BTN_B)) { g_mode = M_VIEW; display::markDirty(); }
      break;
    case M_CONFIRM_DISCARD:
      if (input::pressed(BTN_A)) { g_mode = g_cur >= 0 ? M_VIEW : M_LIST; display::markDirty(); }
      if (input::pressed(BTN_B)) { g_mode = M_EDIT; display::markDirty(); }
      break;
  }
}

// ------------------------------------------------------------------ drawing
void drawList() {
  char t[32];
  snprintf(t, sizeof t, "NOTES %u/%u", storage::noteCount(), (unsigned)NOTES_MAX_COUNT);
  display::header(t);
  for (int i = 0; i < LIST_ROWS; i++) {
    int idx = g_top + i;
    if (idx > storage::noteCount()) break;
    int y = 11 + i * 10;
    if (idx == 0) {
      display::listRow(y, "+ New note", nullptr, g_sel == 0);
    } else {
      char row[24];
      snprintf(row, sizeof row, "%d %.17s", idx, storage::noteText((uint8_t)(idx - 1)));
      display::listRow(y, row, nullptr, g_sel == idx);
    }
  }
  display::scrollbar(OLED_WIDTH - 2, 11, 40, storage::noteCount() + 1, g_top, LIST_ROWS);
  display::hint("A:OPEN", "B:BACK");
}

void drawWrapped(const char* s, int firstLine, int rows, int y0) {
  int len = (int)strlen(s);
  char line[COLS + 1];
  for (int r = 0; r < rows; r++) {
    int start = (firstLine + r) * COLS;
    if (start >= len) break;
    int n = len - start < COLS ? len - start : COLS;
    memcpy(line, s + start, n);
    line[n] = 0;
    display::text(0, y0 + r * 8, line);
  }
}

void drawView() {
  char t[32];
  snprintf(t, sizeof t, "NOTE %d/%u", g_cur + 1, storage::noteCount());
  display::header(t);
  drawWrapped(storage::noteText((uint8_t)g_cur), g_viewTop, VIEW_ROWS, 11);
  display::scrollbar(OLED_WIDTH - 2, 11, 40, viewLines(), g_viewTop, VIEW_ROWS);
  display::hint("A:EDIT " G_LEFT ":DEL", "B:BACK");
}

void drawKeyboard() {
  for (uint8_t r = 0; r < 4; r++) {
    for (uint8_t c = 0; c < 13; c++) {
      int x = KB_X + c * CELL_W, y = KB_Y + r * CELL_H;
      bool sel = (g_kr == r && g_kc == c);
      char ch = kRows[r][c];
      if (g_caps && isalpha((unsigned char)ch)) ch = (char)toupper((unsigned char)ch);
      if (sel) oled.fillRect(x, y, CELL_W, CELL_H, SSD1306_WHITE);
      char s[2] = {ch, 0};
      display::text(x + 2, y + 1, s, 1, !sel);
    }
  }
  static const char* const lbl[4] = {"abc", "SPACE", "DEL", "SAVE"};
  for (uint8_t i = 0; i < 4; i++) {
    int x = KB_X + kSpecial[i].c0 * CELL_W, w = kSpecial[i].w * CELL_W, y = KB_Y + 4 * CELL_H;
    bool sel = (g_kr == 4 && g_kc == i);
    const char* txt = (i == 0 && g_caps) ? "ABC" : lbl[i];
    if (sel) oled.fillRect(x, y, w, CELL_H, SSD1306_WHITE);
    else oled.drawRect(x, y, w, CELL_H, SSD1306_WHITE);
    display::text(x + (w - (display::textWidth(txt) - 1)) / 2, y + 1, txt, 1, !sel);
  }
}

void drawEdit() {
  // Newest two lines of the draft + blinking cursor.
  int total = g_draftLen + 1;
  int lines = (total + COLS - 1) / COLS;
  int first = lines > 2 ? lines - 2 : 0;
  drawWrapped(g_draft, first, 2, 0);
  bool cursorOn = !settings.animations || ((millis() / 500) & 1) == 0;
  if (cursorOn) {
    int line = g_draftLen / COLS, col = g_draftLen % COLS;
    display::text(col * 6, (line - first) * 9, "_");
  }
  oled.drawFastHLine(0, 17, OLED_WIDTH, SSD1306_WHITE);
  drawKeyboard();
}

void draw() {
  switch (g_mode) {
    case M_LIST: drawList(); break;
    case M_VIEW: drawView(); break;
    case M_EDIT: drawEdit(); break;
    case M_CONFIRM_DEL:
      drawView();
      display::dialog("DELETE THIS NOTE?", "", "A:YES      B:NO");
      break;
    case M_CONFIRM_DISCARD:
      drawEdit();
      display::dialog("DISCARD CHANGES?", "", "A:YES      B:NO");
      break;
  }
}

}  // namespace

const App appNotes = {"Notes", ICON_NOTES, enter, leave, update, draw, nullptr};
