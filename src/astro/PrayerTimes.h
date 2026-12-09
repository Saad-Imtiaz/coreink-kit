// PrayerTimes: offline Islamic prayer-time calculation.
// Pure C++ (no Arduino dependency) so it runs and is tested on the host too.
// Algorithm follows the well-known PrayTimes.org method (Hamid Zarrabi-Zadeh).
//
// All results are UTC epoch seconds (time_t). Convert to local time on the
// device with a POSIX TZ string (setenv("TZ", ...) + localtime_r), which
// handles daylight saving automatically.
#pragma once

#include <stdint.h>
#include <time.h>

namespace cik {

enum class CalcMethod : uint8_t {
  MWL,      // Muslim World League          Fajr 18.0   Isha 17.0
  ISNA,     // Islamic Society of N.America Fajr 15.0   Isha 15.0
  Egypt,    // Egyptian General Authority   Fajr 19.5   Isha 17.5
  Makkah,   // Umm al-Qura, Makkah          Fajr 18.5   Isha 90 min after Maghrib
  Karachi,  // Univ. of Islamic Sciences    Fajr 18.0   Isha 18.0
  Tehran,   // Inst. of Geophysics, Tehran  Fajr 17.7   Isha 14.0  Maghrib 4.5
  Jafari,   // Shia Ithna-Ashari (Qum)      Fajr 16.0   Isha 14.0  Maghrib 4.0
};

enum class AsrMethod : uint8_t {
  Standard,  // Shafi'i, Maliki, Hanbali: shadow = 1x object length
  Hanafi,    // shadow = 2x object length
};

// What to do where the sun never gets low enough for Fajr/Isha
// (e.g. summer in NL/DE/UK). AngleBased is the usual choice in Europe.
enum class HighLatRule : uint8_t { None, NightMiddle, OneSeventh, AngleBased };

enum Prayer : uint8_t { Fajr, Sunrise, Dhuhr, Asr, Sunset, Maghrib, Isha, PrayerCount };

struct Location {
  double lat;        // degrees, north positive
  double lon;        // degrees, east positive
  double elevation;  // metres above surroundings (affects sunrise/sunset)
};

struct PrayerConfig {
  CalcMethod method = CalcMethod::MWL;
  AsrMethod asr = AsrMethod::Standard;
  HighLatRule highLat = HighLatRule::AngleBased;
  int8_t offsetMin[PrayerCount] = {0, 0, 0, 0, 0, 0, 0};  // local mosque tuning
};

struct PrayerDay {
  time_t t[PrayerCount];      // UTC epoch seconds
  bool valid[PrayerCount];    // false if the time does not exist (no high-lat rule)
};

// Prayer times for the given *local civil date* at the location.
PrayerDay computePrayerTimes(int year, int month, int day, const Location& loc,
                             const PrayerConfig& cfg);

const char* prayerName(Prayer p);  // "Fajr", "Sunrise", ...

// Helpers shared by the other astro modules.
double julianDay(int year, int month, int day);  // JD at 0h UTC
time_t utcMidnight(int year, int month, int day);

}  // namespace cik
