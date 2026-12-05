#include "display.h"
#include <Wire.h>

Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1, OLED_I2C_CLOCK, OLED_I2C_CLOCK);

namespace display {

static bool s_dirty = true;
static bool s_asleep = false;
static bool s_oledOk = false;       // OLED present and enabled
static uint32_t s_frameVer = 0;
static const uint8_t kContrast[5] = {0x10, 0x40, 0x80, 0xC0, 0xFF};

bool begin() {
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  Wire.setClock(OLED_I2C_CLOCK);
#if OLED_ENABLED
  Wire.beginTransmission(OLED_I2C_ADDR);              // does anything answer at the OLED address?
  s_oledOk = (Wire.endTransmission() == 0);
#endif
  // Always call begin(): it allocates the framebuffer (it does not check that the OLED answered).
  // periphBegin=false: Wire was already started above on our own pins.
  oled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR, true, false);
  if (!oled.getBuffer()) return false;
  oled.cp437(true);                 // full CP437 set (arrows, blocks, division sign)
  oled.setTextWrap(false);
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.clearDisplay();
  if (s_oledOk) oled.display();
  return true;
}

bool oledPresent() { return s_oledOk; }
const uint8_t* frame() { return oled.getBuffer(); }
uint32_t frameVersion() { return s_frameVer; }

void markDirty() { s_dirty = true; }
bool isDirty()   { return s_dirty; }
void clear()     { oled.clearDisplay(); }
void flush()     { if (s_oledOk) oled.display(); s_frameVer++; s_dirty = false; }

void setBrightness(uint8_t level) {
  if (level > 4) level = 4;
  if (!s_oledOk) return;
  oled.ssd1306_command(SSD1306_SETCONTRAST);
  oled.ssd1306_command(kContrast[level]);
}

void sleep() {
  if (s_asleep) return;
  if (s_oledOk) oled.ssd1306_command(SSD1306_DISPLAYOFF);
  s_asleep = true;
}

void wake() {
  if (!s_asleep) return;
  if (s_oledOk) oled.ssd1306_command(SSD1306_DISPLAYON);
  s_asleep = false;
  s_dirty = true;
}

bool asleep() { return s_asleep; }

int textWidth(const char* s, uint8_t size) { return (int)strlen(s) * 6 * size; }

void text(int x, int y, const char* s, uint8_t size, bool white) {
  oled.setTextSize(size);
  oled.setTextColor(white ? SSD1306_WHITE : SSD1306_BLACK);
  oled.setCursor(x, y);
  oled.print(s);
}

void textCenter(int y, const char* s, uint8_t size, bool white) {
  int w = textWidth(s, size) - size;          // visible width (no trailing gap)
  text((OLED_WIDTH - w) / 2, y, s, size, white);
}

void textRight(int xRight, int y, const char* s, uint8_t size, bool white) {
  int w = textWidth(s, size) - size;
  text(xRight - w, y, s, size, white);
}

void header(const char* title, const char* right) {
  oled.fillRect(0, 0, OLED_WIDTH, 9, SSD1306_WHITE);
  text(3, 1, title, 1, false);
  if (right) textRight(OLED_WIDTH - 3, 1, right, 1, false);
}

void hint(const char* left, const char* right) {
  if (left)  text(1, 56, left);
  if (right) textRight(OLED_WIDTH - 1, 56, right);
}

void listRow(int y, const char* left, const char* right, bool selected) {
  if (selected) oled.fillRect(0, y, OLED_WIDTH - 4, 10, SSD1306_WHITE);
  text(3, y + 1, left, 1, !selected);
  if (right) textRight(OLED_WIDTH - 7, y + 1, right, 1, !selected);
}

void scrollbar(int x, int y, int h, int total, int first, int visible) {
  if (total <= visible) return;
  for (int i = 0; i < h; i += 2) oled.drawPixel(x, y + i, SSD1306_WHITE);   // dotted track
  int thumb = h * visible / total;
  if (thumb < 4) thumb = 4;
  int pos = (h - thumb) * first / (total - visible);
  oled.fillRect(x - 1, y + pos, 3, thumb, SSD1306_WHITE);
}

void icon16(int x, int y, const uint8_t* bmp, bool inverted) {
  oled.drawBitmap(x, y, bmp, 16, 16, inverted ? SSD1306_BLACK : SSD1306_WHITE);
}

void battery(int x, int y, int percent) {
  oled.drawRect(x, y, 12, 7, SSD1306_WHITE);
  oled.fillRect(x + 12, y + 2, 2, 3, SSD1306_WHITE);
  int w = (percent * 8 + 50) / 100;
  if (w < 0) w = 0;
  if (w > 8) w = 8;
  if (w) oled.fillRect(x + 2, y + 2, w, 3, SSD1306_WHITE);
}

void dialog(const char* line1, const char* line2, const char* line3) {
  oled.fillRoundRect(8, 14, 112, 36, 4, SSD1306_BLACK);
  oled.drawRoundRect(8, 14, 112, 36, 4, SSD1306_WHITE);
  if (line1) textCenter(19, line1);
  if (line2) textCenter(30, line2);
  if (line3) textCenter(40, line3);
}

}  // namespace display
