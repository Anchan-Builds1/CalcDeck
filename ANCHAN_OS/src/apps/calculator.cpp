#include "apps.h"
#include "display.h"
#include "input.h"
#include "icons.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>

// ============================================================ expression engine
// expr   := term { (+|-) term }
// term   := unary { (*|/) unary }
// unary  := (-|+) unary | number { % }
// "%" divides by 100; in "a + b%" / "a - b%" it means b% OF a (phone-calculator behaviour).
namespace calc {
namespace {

struct Parser { const char* s; bool err; bool div0; };

bool isOp(char c) { return c == '+' || c == '-' || c == '*' || c == '/'; }

double parseNumber(Parser& p, bool* pct) {
  *pct = false;
  if (!(isdigit((unsigned char)*p.s) || *p.s == '.')) { p.err = true; return 0; }
  char* end = nullptr;
  double v = strtod(p.s, &end);
  if (end == p.s) { p.err = true; return 0; }
  p.s = end;
  while (*p.s == '%') { v /= 100.0; p.s++; *pct = true; }
  return v;
}

double parseUnary(Parser& p, bool* pct) {
  if (*p.s == '-') { p.s++; return -parseUnary(p, pct); }
  if (*p.s == '+') { p.s++; return parseUnary(p, pct); }
  return parseNumber(p, pct);
}

double parseTerm(Parser& p, bool* pure) {
  bool pct = false;
  double v = parseUnary(p, &pct);
  *pure = pct;
  while (!p.err && (*p.s == '*' || *p.s == '/')) {
    char op = *p.s++;
    bool dummy = false;
    double r = parseUnary(p, &dummy);
    if (p.err) break;
    if (op == '*') {
      v *= r;
    } else {
      if (r == 0.0) { p.div0 = true; return 0; }
      v /= r;
    }
    *pure = false;
  }
  return v;
}

double parseExpr(Parser& p) {
  bool pure = false;
  double v = parseTerm(p, &pure);
  while (!p.err && !p.div0 && (*p.s == '+' || *p.s == '-')) {
    char op = *p.s++;
    double r = parseTerm(p, &pure);
    if (p.err || p.div0) break;
    if (pure) r = v * r;                       // "200+10%" -> 200 + 10% of 200
    v = (op == '+') ? v + r : v - r;
  }
  return v;
}

}  // namespace

bool evaluate(const char* s, double& out, const char*& err) {
  char buf[64];
  size_t n = strlen(s);
  if (n >= sizeof buf) { err = "TOO LONG"; return false; }
  memcpy(buf, s, n + 1);
  while (n && isOp(buf[n - 1])) buf[--n] = 0;          // ignore dangling operators ("5+" -> 5)
  if (n == 0) { err = "SYNTAX"; return false; }
  Parser p = {buf, false, false};
  double v = parseExpr(p);
  if (p.div0) { err = "DIV BY ZERO"; return false; }
  if (p.err || *p.s != 0) { err = "SYNTAX"; return false; }
  if (!isfinite(v)) { err = "OVERFLOW"; return false; }
  out = v;
  return true;
}

void format(double v, char* out, size_t n) {
  if (fabs(v) < 1e-12) v = 0.0;
  v += 0.0;                                            // -0 -> +0
  snprintf(out, n, "%.10g", v);
}

}  // namespace calc

// ============================================================ calculator app
namespace {

constexpr uint8_t EXPR_MAX = 40;

char        g_expr[EXPR_MAX + 1];
uint8_t     g_len = 0;
char        g_last[EXPR_MAX + 1];          // expression shown above a final result
char        g_result[24];
const char* g_err = nullptr;
bool        g_evaluated = false;
uint8_t     g_selR = 0, g_selC = 0;

const char* const kLabel[4][5] = {
  {"7", "8", "9", G_DIV, "C"},
  {"4", "5", "6", "x",   "DEL"},
  {"1", "2", "3", "-",   "%"},
  {"0", ".", "+/-", "+", "="},
};
const char kCode[4][5] = {
  {'7', '8', '9', '/', 'C'},
  {'4', '5', '6', '*', 'D'},
  {'1', '2', '3', '-', '%'},
  {'0', '.', 'N', '+', '='},
};

bool isOp(char c) { return c == '+' || c == '-' || c == '*' || c == '/'; }
bool isNumCh(char c) { return isdigit((unsigned char)c) || c == '.'; }

void append(char c) {
  if (g_len >= EXPR_MAX) return;
  g_expr[g_len++] = c;
  g_expr[g_len] = 0;
}

void clearAll() {
  g_len = 0; g_expr[0] = 0; g_last[0] = 0; g_result[0] = 0;
  g_err = nullptr; g_evaluated = false;
}

int segStart() {                                // start of the number being typed
  int i = g_len;
  while (i > 0 && (isNumCh(g_expr[i - 1]) || g_expr[i - 1] == '%')) i--;
  return i;
}

void updatePreview() {
  if (g_evaluated) return;
  g_result[0] = 0;
  if (g_len == 0 || isOp(g_expr[g_len - 1])) return;
  bool compound = false;
  for (int i = 1; i < g_len; i++) if (isOp(g_expr[i]) || g_expr[i] == '%') compound = true;
  if (g_expr[g_len - 1] == '%') compound = true;
  if (!compound) return;
  double v; const char* e;
  if (calc::evaluate(g_expr, v, e)) calc::format(v, g_result, sizeof g_result);
}

void pressOp(char op) {
  if (g_len == 0) { if (op == '-') append('-'); return; }          // only a leading minus is allowed
  char last = g_expr[g_len - 1];
  if (isOp(last)) {
    if (op == '-' && (last == '*' || last == '/')) { append('-'); return; }   // 5*-3
    if (g_len == 1) return;                                        // lone "-": nothing can follow
    if (last == '-' && g_len >= 2 && isOp(g_expr[g_len - 2])) g_len -= 2;     // 5*- then + -> 5+
    else g_len--;                                                  // replace operator
    g_expr[g_len] = 0;
  }
  append(op);
}

void pressNum(char c) {
  if (g_len && g_expr[g_len - 1] == '%') return;                   // nothing right after a percent
  int s = segStart();
  if (c == '.') {
    for (int i = s; i < g_len; i++) if (g_expr[i] == '.') return;  // one decimal point per number
    if (s == g_len) append('0');
    append('.');
    return;
  }
  if (g_len - s == 1 && g_expr[s] == '0') { g_expr[s] = c; return; }   // no leading zeros
  append(c);
}

void negate() {
  if (g_len == 0) { append('-'); return; }
  if (isOp(g_expr[g_len - 1])) { pressOp('-'); return; }
  int s = segStart();
  bool neg = (s > 0 && g_expr[s - 1] == '-' && (s == 1 || isOp(g_expr[s - 2])));
  if (neg) {
    memmove(&g_expr[s - 1], &g_expr[s], g_len - s + 1);
    g_len--;
  } else {
    if (g_len >= EXPR_MAX) return;
    memmove(&g_expr[s + 1], &g_expr[s], g_len - s + 1);
    g_expr[s] = '-';
    g_len++;
  }
}

void equals() {
  if (g_len == 0) return;
  double v; const char* e = "SYNTAX";
  if (!calc::evaluate(g_expr, v, e)) { g_err = e; g_result[0] = 0; return; }
  strncpy(g_last, g_expr, sizeof g_last - 1);
  g_last[sizeof g_last - 1] = 0;
  int n = (int)strlen(g_last);
  while (n && isOp(g_last[n - 1])) g_last[--n] = 0;
  calc::format(v, g_result, sizeof g_result);
  strncpy(g_expr, g_result, EXPR_MAX);
  g_expr[EXPR_MAX] = 0;
  g_len = (uint8_t)strlen(g_expr);
  g_evaluated = true;
}

void press(char k) {
  g_err = nullptr;                                  // any key dismisses an error banner (expression is kept)
  if (g_evaluated) {
    if (isNumCh(k)) { g_len = 0; g_expr[0] = 0; }   // typing a digit starts a new calculation
    g_evaluated = false;
    g_last[0] = 0;
    g_result[0] = 0;
  }
  switch (k) {
    case 'C': clearAll(); break;
    case 'D': if (g_len) g_expr[--g_len] = 0; break;
    case '=': equals(); break;
    case 'N': negate(); break;
    case '%': if (g_len && (isdigit((unsigned char)g_expr[g_len - 1]) || g_expr[g_len - 1] == '.')) append('%'); break;
    case '+': case '-': case '*': case '/': pressOp(k); break;
    default:  pressNum(k); break;
  }
  updatePreview();
  display::markDirty();
}

void enter() { clearAll(); g_selR = g_selC = 0; display::markDirty(); }
void leave() {}

void update(uint32_t) {
  bool moved = false;
  if (input::pressed(BTN_LEFT))  { g_selC = (g_selC + 4) % 5; moved = true; }
  if (input::pressed(BTN_RIGHT)) { g_selC = (g_selC + 1) % 5; moved = true; }
  if (input::pressed(BTN_UP))    { g_selR = (g_selR + 3) % 4; moved = true; }
  if (input::pressed(BTN_DOWN))  { g_selR = (g_selR + 1) % 4; moved = true; }
  if (moved) display::markDirty();

  if (input::pressed(BTN_A)) press(kCode[g_selR][g_selC]);

  if (input::pressed(BTN_B)) {                       // B = delete; back when there is nothing to delete
    if (g_len == 0) { appmgr::back(); return; }
    press('D');
  }
  if (input::longPress(BTN_B)) press('C');           // hold B = clear all
}

// Internal '*' and '/' are shown as 'x' and the division sign.
void showable(const char* src, bool eq, char* out, size_t n) {
  size_t j = 0;
  for (size_t i = 0; src[i] && j + 2 < n; i++)
    out[j++] = src[i] == '*' ? 'x' : src[i] == '/' ? (char)0xF6 : src[i];
  if (eq && j + 1 < n) out[j++] = '=';
  out[j] = 0;
}

void draw() {
  char disp[EXPR_MAX + 4];
  showable(g_evaluated ? g_last : g_expr, g_evaluated, disp, sizeof disp);
  int len = (int)strlen(disp);
  if (len > 21) {                                    // keep the newest 21 chars, mark the cut with '<'
    memmove(disp, disp + (len - 21), 22);
    disp[0] = '<';
  }
  display::textRight(OLED_WIDTH - 2, 1, disp);

  if (g_err) {
    oled.fillRect(0, 9, OLED_WIDTH, 10, SSD1306_WHITE);
    display::textCenter(10, g_err, 1, false);
  } else {
    display::textRight(OLED_WIDTH - 2, 10, g_result);
    if (g_evaluated) display::text(2, 10, "ANS");
  }
  oled.drawFastHLine(0, 19, OLED_WIDTH, SSD1306_WHITE);

  for (uint8_t r = 0; r < 4; r++) {
    for (uint8_t c = 0; c < 5; c++) {
      int x = 1 + c * 25, y = 20 + r * 11;
      bool sel = (r == g_selR && c == g_selC);
      const char* lb = kLabel[r][c];
      if (sel) oled.fillRoundRect(x + 1, y, 23, 10, 2, SSD1306_WHITE);
      int tw = display::textWidth(lb) - 1;
      display::text(x + (25 - tw) / 2, y + 1, lb, 1, !sel);
    }
  }
}

}  // namespace

namespace calc {
const char* expression() { return g_expr; }
const char* resultLine() { return g_err ? g_err : g_result; }
}

const App appCalculator = {"Calculator", ICON_CALC, enter, leave, update, draw, nullptr};
