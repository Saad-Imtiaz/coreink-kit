// Lunar: Hijri date and moon phase, computed offline.
// Pure C++, host-testable.
#pragma once

#include <stdint.h>
#include <time.h>

namespace cik {

struct HijriDate {
  int year;
  int month;  // 1..12
  int day;    // 1..30
};

// Tabular (arithmetical) Islamic calendar for a Gregorian civil date.
// Real months begin on crescent sighting, which can differ from the table by
// 1-2 days, so `adjustDays` lets the user align it with their local authority.
// Remember the Islamic day starts at Maghrib: pass tomorrow's date after sunset.
HijriDate toHijri(int year, int month, int day, int adjustDays = 0);
const char* hijriMonthName(int month);  // transliterated, e.g. "Ramadan"

struct MoonInfo {
  double illumination;   // 0..1 fraction of the disc lit
  double elongationDeg;  // 0 = new, 180 = full (ecliptic, sun-moon)
  bool waxing;
  double ageDays;        // days since last conjunction (new moon)
  time_t lastNewMoon;    // UTC epoch, accurate to roughly +-30 min
  time_t nextNewMoon;
  time_t nextFullMoon;
};

MoonInfo moonInfo(time_t utc);

}  // namespace cik
