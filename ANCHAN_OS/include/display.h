#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

extern Adafruit_SSD1306 oled;

// CP437 glyphs available in the built-in 5x7 font (octal escapes are safe to
// concatenate with following characters).
#define G_UP     "\030"
#define G_DOWN   "\031"
#define G_RIGHT  "\032"
#define G_LEFT   "\033"
#define G_PTR_R  "\020"
#define G_PTR_L  "\021"
#define G_DIV    "\366"

namespace display {

bool begin();                       // false only if the framebuffer could not be allocated.
                                    // A missing/dead OLED is NOT an error: the OS runs "headless"
                                    // and the frame is still available through frame() (Wi-Fi screen).
bool oledPresent();                 // true if the OLED answered on I2C and OLED_ENABLED is 1
const uint8_t* frame();             // 1024-byte SSD1306 framebuffer (page format)
uint32_t frameVersion();            // increments on every flush()

// Redraw control: apps call markDirty() when something visible changed; the
// app manager only redraws + pushes the frame when the flag is set.
void markDirty();
bool isDirty();
void clear();
void flush();                       // push framebuffer to the panel, clears dirty

void setBrightness(uint8_t level);  // 0..4
void sleep();
void wake();
bool asleep();

// Text helpers (all coordinates in pixels; glyph cell is 6*size x 8*size).
int  textWidth(const char* s, uint8_t size = 1);
void text(int x, int y, const char* s, uint8_t size = 1, bool white = true);
void textCenter(int y, const char* s, uint8_t size = 1, bool white = true);
void textRight(int xRight, int y, const char* s, uint8_t size = 1, bool white = true);

// Common UI pieces
void header(const char* title, const char* right = nullptr);   // 9px title bar
void hint(const char* left, const char* right = nullptr);      // button hints, y=56
void listRow(int y, const char* left, const char* right, bool selected);  // 10px row
void scrollbar(int x, int y, int h, int total, int first, int visible);
void icon16(int x, int y, const uint8_t* bmp, bool inverted = false);
void battery(int x, int y, int percent);                       // 14x7 icon
void dialog(const char* line1, const char* line2, const char* line3);

}  // namespace display
