#pragma once
#include <Arduino.h>
#include "config.h"

// Wi-Fi "remote screen": the ESP32 hosts its own Wi-Fi network and a tiny web page that
// mirrors the 128x64 screen and sends button presses back (see web_page.h).
// When REMOTE_ENABLED is 0 everything here compiles to nothing.
namespace remote {

void begin();                          // start the access point + web server
void update(uint32_t now);             // call every loop (serves requests; never blocks long)

uint8_t buttons(uint32_t now);         // buttons currently held in a browser (bit n = Button n)
bool    clientActive(uint32_t now);    // a browser polled within the last 3 s
const char* ssid();
const char* ip();
uint8_t stationCount();                // phones/laptops joined to the access point

}  // namespace remote
