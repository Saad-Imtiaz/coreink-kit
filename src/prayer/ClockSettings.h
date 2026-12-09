// ClockSettings: everything the user can change, stored in NVS (flash).
#pragma once

#include <stdint.h>

#include "../astro/PrayerTimes.h"
#include "../core/InkSystem.h"
#include "PrayerSchedule.h"

namespace cik {

struct ClockSettings {
  char wifiSsid[33];
  char wifiPass[65];
  char city[32];
  double lat, lon;
  char tz[64];             // POSIX TZ string, e.g. "PKT-5"
  uint8_t method;          // CalcMethod
  uint8_t asr;             // AsrMethod
  uint8_t highLat;         // HighLatRule
  int8_t hijriAdjust;      // -2..+2 days
  int8_t offsetMin[PrayerCount];
  uint8_t buzzer;          // beep when a prayer starts
  uint8_t use24h;
  uint8_t forbidEnabled;   // show times when prayer is not allowed
  uint8_t forbidSunriseMin, forbidZenithMin, forbidSunsetMin;
};

// Things the device remembers between wake-ups (not user settings).
struct ClockState {
  time_t lastSync;         // last successful NTP sync (UTC); Wi-Fi is only used on request
  uint32_t frameCrc;       // what the e-paper currently shows
  time_t lastAlert;        // prayer start we already beeped for
  WifiCache wifi;
};

void defaultSettings(ClockSettings& s);  // Islamabad, Pakistan
bool loadSettings(ClockSettings& s);     // false = nothing stored yet (defaults used)
void forgetWifi(ClockSettings& s);
void saveSettings(const ClockSettings& s);
void loadState(ClockState& st);
void saveState(const ClockState& st);
void eraseAll();

PrayerConfig prayerConfigFrom(const ClockSettings& s);
Location locationFrom(const ClockSettings& s);
ForbiddenConfig forbiddenFrom(const ClockSettings& s);
void applyCity(ClockSettings& s, int cityIndex);
int findCity(const ClockSettings& s);  // -1 if custom
const char* methodName(uint8_t m);

// Preset lists used by the setup page.
struct CityPreset {
  const char* name;
  double lat, lon;
  const char* tz;
  uint8_t method;
  uint8_t asr;
};
struct TzPreset {
  const char* label;
  const char* posix;
};
extern const CityPreset kCities[];
extern const int kCityCount;
extern const TzPreset kTimezones[];
extern const int kTimezoneCount;

}  // namespace cik
