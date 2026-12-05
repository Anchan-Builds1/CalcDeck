#include "remote.h"

#if REMOTE_ENABLED

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "display.h"
#include "system.h"
#include "web_page.h"

static_assert(sizeof(REMOTE_AP_PASS) == 1 || (sizeof(REMOTE_AP_PASS) >= 9 && sizeof(REMOTE_AP_PASS) <= 64),
              "REMOTE_AP_PASS in config.h must be 8-63 characters, or \"\" for an open network");

namespace remote {
namespace {

WebServer g_server(80);
DNSServer g_dns;
uint8_t   g_mask = 0;                  // buttons held in the browser
uint32_t  g_lastPoll = 0;
bool      g_polled = false;
uint8_t   g_out[4 + 1024];             // version + framebuffer

void noCache() { g_server.sendHeader("Cache-Control", "no-store"); }

void handleRoot() {
  noCache();
  g_server.send_P(200, "text/html", kPage);
}

// The page polls this ~30x/s: it reports the held buttons and asks for a new frame if the
// frame version changed since the last one it received.
void handleState() {
  uint32_t now = millis();
  if (g_server.hasArg("k")) g_mask = (uint8_t)(g_server.arg("k").toInt() & 0x3F);
  g_lastPoll = now;
  g_polled = true;
  if (display::asleep()) display::wake();            // somebody is looking: wake the screen

  noCache();
  uint32_t cur = display::frameVersion();
  if (g_server.hasArg("v") && (uint32_t)strtoul(g_server.arg("v").c_str(), nullptr, 10) == cur) {
    g_server.send(204, "text/plain", "");
    return;
  }
  memcpy(g_out, &cur, 4);                            // little-endian, matches the page
  memcpy(g_out + 4, display::frame(), 1024);
  g_server.send_P(200, "application/octet-stream", (PGM_P)g_out, sizeof g_out);
}

// The browser knows the time: use it to set the clock (no RTC battery needed).
void handleTime() {
  if (g_server.hasArg("e")) sys::setEpochFromBrowser((uint32_t)strtoul(g_server.arg("e").c_str(), nullptr, 10));
  noCache();
  g_server.send(200, "text/plain", "ok");
}

// Captive portal: any other URL (phones probe for internet) goes to the main page.
void handleOther() {
  g_server.sendHeader("Location", "http://192.168.4.1/", true);
  g_server.send(302, "text/plain", "");
}

}  // namespace

void begin() {
  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP(REMOTE_AP_SSID, REMOTE_AP_PASS[0] ? REMOTE_AP_PASS : nullptr, REMOTE_AP_CHANNEL, 0, 4);
  g_dns.setErrorReplyCode(DNSReplyCode::NoError);
  g_dns.start(53, "*", WiFi.softAPIP());
  g_server.on("/", handleRoot);
  g_server.on("/s", handleState);
  g_server.on("/t", handleTime);
  g_server.onNotFound(handleOther);
  g_server.begin();
  Serial.printf("[remote] Wi-Fi \"%s\" %s - open http://%s\n", REMOTE_AP_SSID,
                ok ? "is up" : "FAILED to start", WiFi.softAPIP().toString().c_str());
}

void update(uint32_t now) {
  (void)now;
  g_dns.processNextRequest();
  g_server.handleClient();
}

uint8_t buttons(uint32_t now) {
  // A browser that disappeared while holding a button must not leave it stuck down.
  return (g_polled && (uint32_t)(now - g_lastPoll) < 1500) ? g_mask : 0;
}

bool clientActive(uint32_t now) { return g_polled && (uint32_t)(now - g_lastPoll) < 3000; }
const char* ssid() { return REMOTE_AP_SSID; }
const char* ip() { return "192.168.4.1"; }
uint8_t stationCount() { return WiFi.softAPgetStationNum(); }

}  // namespace remote

#else  // REMOTE_ENABLED == 0

namespace remote {
void begin() {}
void update(uint32_t) {}
uint8_t buttons(uint32_t) { return 0; }
bool clientActive(uint32_t) { return false; }
const char* ssid() { return ""; }
const char* ip() { return ""; }
uint8_t stationCount() { return 0; }
}

#endif
