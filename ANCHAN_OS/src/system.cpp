#include "system.h"
#include "display.h"
#include "input.h"
#include "storage.h"
#include "remote.h"
#include <sys/time.h>
#include <time.h>
#if WIFI_SYNC_ENABLED
#include <WiFi.h>
#include <esp_sntp.h>
#endif

namespace sys {

const uint32_t kTimeoutMs[kTimeoutCount] = {0, 15000, 30000, 60000, 300000};
const char* const kTimeoutLabel[kTimeoutCount] = {"Never", "15s", "30s", "1 min", "5 min"};

namespace {

bool     g_approx = true;
uint32_t g_lastTimeSave = 0;
int      g_batPct = -1;
uint32_t g_lastBat = 0;
bool     g_batInit = false;

struct Alarm {
  bool     active;
  bool     phase;
  bool     drawn;
  uint32_t start;
  char     title[16];
  char     msg[16];
} g_alarm;

const char* const kDays[7]    = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
const char* const kMonths[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                 "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

// Time the firmware was compiled: a sane starting point when nothing was ever saved.
time_t buildEpoch() {
  char mon[4] = {0};
  int day = 1, year = 2026, h = 0, m = 0, s = 0;
  sscanf(__DATE__, "%3s %d %d", mon, &day, &year);
  sscanf(__TIME__, "%d:%d:%d", &h, &m, &s);
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* p = strstr(months, mon);
  int mi = p ? (int)(p - months) / 3 : 0;
  struct tm t;
  memset(&t, 0, sizeof t);
  t.tm_year = year - 1900; t.tm_mon = mi; t.tm_mday = day;
  t.tm_hour = h; t.tm_min = m; t.tm_sec = s; t.tm_isdst = -1;
  return mktime(&t);
}

void setEpoch(time_t e) {
  struct timeval tv;
  tv.tv_sec = e;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
}

#if WIFI_SYNC_ENABLED
SyncState g_sync = SYNC_IDLE;
uint32_t  g_syncT0 = 0;

void endSync(SyncState result) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  g_sync = result;
  display::markDirty();
}

void updateSync(uint32_t now) {
  switch (g_sync) {
    case SYNC_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
        configTzTime(TIMEZONE_POSIX, NTP_SERVER_1, NTP_SERVER_2);
        g_sync = SYNC_WAITING_NTP;
        g_syncT0 = now;
        display::markDirty();
      } else if ((uint32_t)(now - g_syncT0) > 15000) {
        endSync(SYNC_FAIL);
      }
      break;
    case SYNC_WAITING_NTP:
      if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        g_approx = false;
        storage::saveTime((uint32_t)time(nullptr));
        g_lastTimeSave = now;
        endSync(SYNC_OK);
      } else if ((uint32_t)(now - g_syncT0) > 10000) {
        endSync(SYNC_FAIL);
      }
      break;
    default: break;
  }
}
#endif

void sampleBattery(uint32_t now) {
#if BATTERY_ADC_PIN >= 0
  if (g_batInit && (uint32_t)(now - g_lastBat) < 5000) return;
  g_lastBat = now;
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BATTERY_ADC_PIN);
  int mv = (int)((sum / 8) * BATTERY_DIVIDER_RATIO);
  int pct = (mv - BATTERY_EMPTY_MV) * 100 / (BATTERY_FULL_MV - BATTERY_EMPTY_MV);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  g_batPct = g_batInit ? (g_batPct * 3 + pct) / 4 : pct;      // light smoothing
  g_batInit = true;
#else
  (void)now;
#endif
}

void buzzer(bool on) {
#if BUZZER_PIN >= 0
  digitalWrite(BUZZER_PIN, (on == (BUZZER_ACTIVE_HIGH != 0)) ? HIGH : LOW);
#else
  (void)on;
#endif
}

}  // namespace

void begin() {
  setenv("TZ", TIMEZONE_POSIX, 1);
  tzset();

  time_t epoch = buildEpoch();
  uint32_t saved = 0;
  if (storage::loadTime(saved) && (time_t)saved > epoch) epoch = (time_t)saved;
  setEpoch(epoch);
  g_approx = true;                                 // no RTC battery: unverified until set/synced
  g_lastTimeSave = millis();

#if BATTERY_ADC_PIN >= 0
  analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);
#endif
#if BUZZER_PIN >= 0
  pinMode(BUZZER_PIN, OUTPUT);
  buzzer(false);
#endif
  sampleBattery(millis());
}

void update(uint32_t now) {
  // Keep a recent time anchor in flash (every 30 min: ~48 writes/day, negligible wear).
  if ((uint32_t)(now - g_lastTimeSave) >= 30UL * 60UL * 1000UL) {
    g_lastTimeSave = now;
    storage::saveTime((uint32_t)time(nullptr));
  }
  sampleBattery(now);
#if WIFI_SYNC_ENABLED
  updateSync(now);
#endif
  // Screen timeout (never while the alarm is up).
  uint32_t to = kTimeoutMs[settings.timeoutIdx < kTimeoutCount ? settings.timeoutIdx : 0];
  if (to && !g_alarm.active && !display::asleep() && !remote::clientActive(now) && input::idleMs(now) >= to) display::sleep();   // a browser watching = never sleep
}

// ------------------------------------------------------------------ time
void nowLocal(struct tm& out) {
  time_t t = time(nullptr);
  localtime_r(&t, &out);
}

void setLocal(const struct tm& in) {
  struct tm c = in;
  c.tm_isdst = -1;
  c.tm_sec = c.tm_sec < 0 || c.tm_sec > 59 ? 0 : c.tm_sec;
  time_t t = mktime(&c);
  setEpoch(t);
  g_approx = false;
  g_lastTimeSave = millis();
  storage::saveTime((uint32_t)t);
}

void setEpochFromBrowser(uint32_t e) {
  if (e < 1700000000UL) return;                                   // ignore nonsense
  long diff = (long)e - (long)time(nullptr);
  if (g_approx || diff > 30 || diff < -30) {                      // only touch flash when it matters
    setEpoch((time_t)e);
    g_approx = false;
    g_lastTimeSave = millis();
    storage::saveTime(e);
    display::markDirty();
  }
}

bool timeApprox() { return g_approx; }

void fmtHM(char* out, size_t n, const struct tm& t, bool h24) {
  if (h24) {
    snprintf(out, n, "%02d:%02d", t.tm_hour, t.tm_min);
  } else {
    int h = t.tm_hour % 12;
    if (h == 0) h = 12;
    snprintf(out, n, "%d:%02d", h, t.tm_min);
  }
}

const char* weekdayShort(int wday) { return kDays[(unsigned)wday % 7]; }
const char* monthShort(int mon0)   { return kMonths[(unsigned)mon0 % 12]; }

int daysInMonth(int year, int month1) {
  static const uint8_t dm[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month1 < 1 || month1 > 12) return 30;
  if (month1 == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) return 29;
  return dm[month1 - 1];
}

// ------------------------------------------------------------------ wifi sync
#if WIFI_SYNC_ENABLED
bool wifiSyncAvailable() { return true; }

void startSync() {
  if (g_sync == SYNC_CONNECTING || g_sync == SYNC_WAITING_NTP) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  g_sync = SYNC_CONNECTING;
  g_syncT0 = millis();
  display::markDirty();
}

SyncState syncState() { return g_sync; }
#else
bool wifiSyncAvailable() { return false; }
void startSync() {}
SyncState syncState() { return SYNC_IDLE; }
#endif

int batteryPercent() { return g_batPct; }

// ------------------------------------------------------------------ alarm overlay
void raiseAlarm(const char* title, const char* message) {
  g_alarm.active = true;
  g_alarm.drawn = false;
  g_alarm.phase = false;
  g_alarm.start = millis();
  snprintf(g_alarm.title, sizeof g_alarm.title, "%s", title);
  snprintf(g_alarm.msg, sizeof g_alarm.msg, "%s", message);
  display::wake();
  display::markDirty();
}

bool alarmActive() { return g_alarm.active; }

bool alarmUpdate(uint32_t now) {
  if (!g_alarm.active) return false;

  uint32_t t = (uint32_t)(now - g_alarm.start);
  if (input::any() || t > 60000UL) {               // any button (or 60 s) dismisses
    g_alarm.active = false;
    buzzer(false);
    input::consume();                              // the dismissing press must not reach an app
    display::markDirty();
    return false;
  }

  buzzer(t < 30000UL && ((t / 200) % 2 == 0));     // beep pattern for 30 s

  bool phase = ((t / 350) % 2) == 1;
  if (!g_alarm.drawn || phase != g_alarm.phase) {
    g_alarm.drawn = true;
    g_alarm.phase = phase;
    display::clear();
    if (phase) oled.fillRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);
    else       oled.drawRect(2, 2, OLED_WIDTH - 4, OLED_HEIGHT - 4, SSD1306_WHITE);
    display::textCenter(10, g_alarm.title, 1, !phase);
    display::textCenter(26, g_alarm.msg, 2, !phase);
    display::textCenter(50, "PRESS ANY BUTTON", 1, !phase);
    display::flush();
  }
  return true;
}

}  // namespace sys
