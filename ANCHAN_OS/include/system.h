#pragma once
#include <Arduino.h>
#include <time.h>
#include "config.h"

namespace sys {

enum SyncState : uint8_t { SYNC_IDLE, SYNC_CONNECTING, SYNC_WAITING_NTP, SYNC_OK, SYNC_FAIL };

constexpr uint8_t kTimeoutCount = 5;
extern const uint32_t    kTimeoutMs[kTimeoutCount];     // 0 = never
extern const char* const kTimeoutLabel[kTimeoutCount];

void begin();
void update(uint32_t now);          // background services: clock save, battery, wifi sync, screen timeout

// ---- date / time
void nowLocal(struct tm& out);
void setLocal(const struct tm& t);  // manual set (also persisted)
void setEpochFromBrowser(uint32_t epochUtc);   // Wi-Fi remote screen: browser tells us the time
bool timeApprox();                  // true until the time was set manually or synced
void fmtHM(char* out, size_t n, const struct tm& t, bool h24);   // "13:05" or "1:05"
const char* weekdayShort(int wday); // 0 = SUN
const char* monthShort(int mon0);   // 0 = JAN
int  daysInMonth(int year, int month1);

// ---- optional Wi-Fi time sync
bool      wifiSyncAvailable();
void      startSync();
SyncState syncState();

// ---- battery (-1 when no battery sensing is configured)
int batteryPercent();

// ---- full-screen alarm overlay (timer completion)
void raiseAlarm(const char* title, const char* message);
bool alarmActive();
bool alarmUpdate(uint32_t now);     // true while the overlay owns screen + buttons

}  // namespace sys
