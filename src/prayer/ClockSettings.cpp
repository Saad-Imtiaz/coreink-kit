#include "ClockSettings.h"

#include <Preferences.h>
#include <math.h>
#include <string.h>

namespace cik {
namespace {

constexpr const char* kNs = "cik-prayer";
constexpr uint16_t kVersion = 2;  // bump when the struct layout changes

constexpr uint8_t MWL = static_cast<uint8_t>(CalcMethod::MWL);
constexpr uint8_t ISNA = static_cast<uint8_t>(CalcMethod::ISNA);
constexpr uint8_t EGY = static_cast<uint8_t>(CalcMethod::Egypt);
constexpr uint8_t MAK = static_cast<uint8_t>(CalcMethod::Makkah);
constexpr uint8_t KAR = static_cast<uint8_t>(CalcMethod::Karachi);
constexpr uint8_t STD = static_cast<uint8_t>(AsrMethod::Standard);
constexpr uint8_t HAN = static_cast<uint8_t>(AsrMethod::Hanafi);

constexpr const char* PK = "PKT-5";
constexpr const char* AST = "<+03>-3";
constexpr const char* GST = "<+04>-4";
constexpr const char* CET = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr const char* UK = "GMT0BST,M3.5.0/1,M10.5.0";
constexpr const char* USE = "EST5EDT,M3.2.0,M11.1.0";

}  // namespace

const CityPreset kCities[] = {
    {"Islamabad", 33.6844, 73.0479, PK, KAR, HAN},
    {"Rawalpindi", 33.5651, 73.0169, PK, KAR, HAN},
    {"Lahore", 31.5204, 74.3587, PK, KAR, HAN},
    {"Karachi", 24.8607, 67.0011, PK, KAR, HAN},
    {"Peshawar", 34.0151, 71.5249, PK, KAR, HAN},
    {"Quetta", 30.1798, 66.9750, PK, KAR, HAN},
    {"Multan", 30.1575, 71.5249, PK, KAR, HAN},
    {"Faisalabad", 31.4504, 73.1350, PK, KAR, HAN},
    {"Makkah", 21.4225, 39.8262, AST, MAK, STD},
    {"Madinah", 24.4672, 39.6111, AST, MAK, STD},
    {"Riyadh", 24.7136, 46.6753, AST, MAK, STD},
    {"Dubai", 25.2048, 55.2708, GST, MAK, STD},
    {"Doha", 25.2854, 51.5310, AST, MAK, STD},
    {"Istanbul", 41.0082, 28.9784, AST, MWL, STD},
    {"Cairo", 30.0444, 31.2357, "EET-2EEST,M4.5.5/0,M10.5.4/24", EGY, STD},
    {"Delhi", 28.6139, 77.2090, "IST-5:30", KAR, HAN},
    {"Dhaka", 23.8103, 90.4125, "<+06>-6", KAR, HAN},
    {"Kuala Lumpur", 3.1390, 101.6869, "<+08>-8", MWL, STD},
    {"Jakarta", -6.2088, 106.8456, "WIB-7", MWL, STD},
    {"London", 51.5074, -0.1278, UK, MWL, STD},
    {"Amsterdam", 52.3676, 4.9041, CET, MWL, STD},
    {"Aachen", 50.7753, 6.0839, CET, MWL, STD},
    {"Berlin", 52.5200, 13.4050, CET, MWL, STD},
    {"Paris", 48.8566, 2.3522, CET, MWL, STD},
    {"New York", 40.7128, -74.0060, USE, ISNA, STD},
    {"Toronto", 43.6532, -79.3832, USE, ISNA, STD},
    {"Sydney", -33.8688, 151.2093, "AEST-10AEDT,M10.1.0,M4.1.0/3", MWL, STD},
};
const int kCityCount = sizeof(kCities) / sizeof(kCities[0]);

const TzPreset kTimezones[] = {
    {"Pakistan (UTC+5)", PK},
    {"India (UTC+5:30)", "IST-5:30"},
    {"Afghanistan (UTC+4:30)", "<+0430>-4:30"},
    {"Iran (UTC+3:30)", "<+0330>-3:30"},
    {"Bangladesh (UTC+6)", "<+06>-6"},
    {"Saudi Arabia, Qatar, Kuwait, Iraq, Turkey (UTC+3)", AST},
    {"UAE, Oman (UTC+4)", GST},
    {"Egypt (UTC+2, DST)", "EET-2EEST,M4.5.5/0,M10.5.4/24"},
    {"Malaysia, Singapore (UTC+8)", "<+08>-8"},
    {"Indonesia West (UTC+7)", "WIB-7"},
    {"UK, Ireland, Portugal (GMT/BST)", UK},
    {"Central Europe (CET/CEST)", CET},
    {"Eastern Europe (EET/EEST)", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"US/Canada Eastern", USE},
    {"US/Canada Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"US/Canada Mountain", "MST7MDT,M3.2.0,M11.1.0"},
    {"US/Canada Pacific", "PST8PDT,M3.2.0,M11.1.0"},
    {"Australia East (AEST/AEDT)", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"UTC", "UTC0"},
};
const int kTimezoneCount = sizeof(kTimezones) / sizeof(kTimezones[0]);

void defaultSettings(ClockSettings& s) {
  memset(&s, 0, sizeof(s));
  const CityPreset& c = kCities[0];  // Islamabad
  strncpy(s.city, c.name, sizeof(s.city) - 1);
  s.lat = c.lat;
  s.lon = c.lon;
  strncpy(s.tz, c.tz, sizeof(s.tz) - 1);
  s.method = c.method;
  s.asr = c.asr;
  s.highLat = static_cast<uint8_t>(HighLatRule::AngleBased);
  s.buzzer = 1;
  s.use24h = 1;
  const ForbiddenConfig fc;
  s.forbidEnabled = fc.enabled;
  s.forbidSunriseMin = fc.sunriseMin;
  s.forbidZenithMin = fc.zenithMin;
  s.forbidSunsetMin = fc.sunsetMin;
}

void applyCity(ClockSettings& s, int i) {
  if (i < 0 || i >= kCityCount) return;
  const CityPreset& c = kCities[i];
  memset(s.city, 0, sizeof(s.city));
  strncpy(s.city, c.name, sizeof(s.city) - 1);
  s.lat = c.lat;
  s.lon = c.lon;
  memset(s.tz, 0, sizeof(s.tz));
  strncpy(s.tz, c.tz, sizeof(s.tz) - 1);
  s.method = c.method;
  s.asr = c.asr;
}

int findCity(const ClockSettings& s) {
  for (int i = 0; i < kCityCount; ++i)
    if (strcmp(kCities[i].name, s.city) == 0 && fabs(kCities[i].lat - s.lat) < 1e-3 &&
        fabs(kCities[i].lon - s.lon) < 1e-3)
      return i;
  return -1;
}

void forgetWifi(ClockSettings& s) {
  memset(s.wifiSsid, 0, sizeof(s.wifiSsid));
  memset(s.wifiPass, 0, sizeof(s.wifiPass));
}

ForbiddenConfig forbiddenFrom(const ClockSettings& s) {
  ForbiddenConfig f;
  f.enabled = s.forbidEnabled;
  f.sunriseMin = s.forbidSunriseMin;
  f.zenithMin = s.forbidZenithMin;
  f.sunsetMin = s.forbidSunsetMin;
  return f;
}

bool loadSettings(ClockSettings& s) {
  defaultSettings(s);
  Preferences p;
  if (!p.begin(kNs, true)) return false;
  const bool ok = p.getUShort("ver", 0) == kVersion && p.getBytesLength("cfg") == sizeof(s);
  if (ok) p.getBytes("cfg", &s, sizeof(s));
  p.end();
  s.wifiSsid[sizeof(s.wifiSsid) - 1] = 0;
  s.wifiPass[sizeof(s.wifiPass) - 1] = 0;
  s.city[sizeof(s.city) - 1] = 0;
  s.tz[sizeof(s.tz) - 1] = 0;
  return ok;
}

void saveSettings(const ClockSettings& s) {
  Preferences p;
  if (!p.begin(kNs, false)) return;
  p.putUShort("ver", kVersion);
  p.putBytes("cfg", &s, sizeof(s));
  p.end();
}

void loadState(ClockState& st) {
  memset(&st, 0, sizeof(st));
  Preferences p;
  if (!p.begin(kNs, true)) return;
  if (p.getBytesLength("state") == sizeof(st)) p.getBytes("state", &st, sizeof(st));
  p.end();
}

void saveState(const ClockState& st) {
  // Only write when something changed: NVS is flash and we wake ~70x a day.
  ClockState old;
  loadState(old);
  if (memcmp(&old, &st, sizeof(st)) == 0) return;
  Preferences p;
  if (!p.begin(kNs, false)) return;
  p.putBytes("state", &st, sizeof(st));
  p.end();
}

void eraseAll() {
  Preferences p;
  if (!p.begin(kNs, false)) return;
  p.clear();
  p.end();
}

PrayerConfig prayerConfigFrom(const ClockSettings& s) {
  PrayerConfig c;
  c.method = static_cast<CalcMethod>(s.method);
  c.asr = static_cast<AsrMethod>(s.asr);
  c.highLat = static_cast<HighLatRule>(s.highLat);
  for (int i = 0; i < PrayerCount; ++i) c.offsetMin[i] = s.offsetMin[i];
  return c;
}

Location locationFrom(const ClockSettings& s) { return {s.lat, s.lon, 0}; }

const char* methodName(uint8_t m) {
  static const char* const names[] = {"MWL", "ISNA", "Egypt", "Umm al-Qura", "Karachi", "Tehran",
                                      "Jafari"};
  return m < sizeof(names) / sizeof(names[0]) ? names[m] : "?";
}

}  // namespace cik
