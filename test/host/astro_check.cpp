// Host-side sanity checks for src/astro. Build and run: make test
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "../../src/astro/Lunar.h"
#include "../../src/astro/PrayerTimes.h"

using namespace cik;

static int failures = 0;

static void printLocal(const char* label, time_t t) {
  char buf[32];
  struct tm tm;
  localtime_r(&t, &tm);
  strftime(buf, sizeof buf, "%Y-%m-%d %H:%M %Z", &tm);
  printf("  %-9s %s\n", label, buf);
}

// Expect a local HH:MM within `tolMin` minutes.
static void expectLocal(const char* label, time_t t, int hh, int mm, int tolMin) {
  struct tm tm;
  localtime_r(&t, &tm);
  int got = tm.tm_hour * 60 + tm.tm_min, want = hh * 60 + mm;
  if (abs(got - want) > tolMin) {
    printf("FAIL %s: got %02d:%02d want %02d:%02d (+-%d)\n", label, tm.tm_hour, tm.tm_min, hh,
           mm, tolMin);
    ++failures;
  }
}

static void expectUtcNear(const char* label, time_t t, const char* iso, int tolMin) {
  struct tm want = {};
  strptime(iso, "%Y-%m-%d %H:%M", &want);
  time_t w = timegm(&want);
  long diff = labs(static_cast<long>(t - w)) / 60;
  if (diff > tolMin) {
    printf("FAIL %s: off by %ld min from %s UTC\n", label, diff, iso);
    ++failures;
  }
}

int main() {
  // Amsterdam, summer solstice: published sunrise ~05:18, sunset ~22:06 CEST.
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  Location ams{52.37, 4.90, 0};
  PrayerConfig cfg;  // MWL, Standard Asr, AngleBased high-latitude rule
  PrayerDay d = computePrayerTimes(2026, 6, 21, ams, cfg);
  printf("Amsterdam 2026-06-21 (MWL, AngleBased):\n");
  for (int i = 0; i < PrayerCount; ++i) {
    if (d.valid[i]) printLocal(prayerName(static_cast<Prayer>(i)), d.t[i]);
    else printf("  %-9s (none)\n", prayerName(static_cast<Prayer>(i)));
  }
  expectLocal("AMS sunrise", d.t[Sunrise], 5, 18, 3);
  expectLocal("AMS sunset", d.t[Sunset], 22, 6, 3);
  expectLocal("AMS dhuhr", d.t[Dhuhr], 13, 41, 3);
  for (int i = 0; i < PrayerCount; ++i)
    if (!d.valid[i]) { printf("FAIL AMS %d invalid with AngleBased\n", i); ++failures; }
  for (int i = 1; i < PrayerCount; ++i)
    if (d.t[i] < d.t[i - 1]) { printf("FAIL AMS order at %d\n", i); ++failures; }

  // Makkah, Umm al-Qura: Isha must be exactly Maghrib + 90 min.
  setenv("TZ", "<+03>-3", 1);
  tzset();
  Location mecca{21.4225, 39.8262, 0};
  PrayerConfig uq;
  uq.method = CalcMethod::Makkah;
  PrayerDay m = computePrayerTimes(2026, 3, 20, mecca, uq);
  printf("Makkah 2026-03-20 (Umm al-Qura):\n");
  for (int i = 0; i < PrayerCount; ++i) printLocal(prayerName(static_cast<Prayer>(i)), m.t[i]);
  if (m.t[Isha] - m.t[Maghrib] != 90 * 60) { printf("FAIL Makkah isha offset\n"); ++failures; }
  expectLocal("Makkah dhuhr", m.t[Dhuhr], 12, 26, 3);

  // Hijri (tabular). 1 Ramadan 1447 is expected around 18-19 Feb 2026.
  HijriDate h = toHijri(2026, 2, 18);
  printf("Hijri for 2026-02-18: %d %s %d\n", h.day, hijriMonthName(h.month), h.year);
  if (!(h.year == 1447 && ((h.month == 9 && h.day <= 2) || (h.month == 8 && h.day >= 29)))) {
    printf("FAIL hijri\n");
    ++failures;
  }

  // Moon: new moon 2026-01-18 19:52 UTC, full moon 2026-02-01 22:09 UTC.
  struct tm q = {};
  strptime("2026-01-25 12:00", "%Y-%m-%d %H:%M", &q);
  MoonInfo mi = moonInfo(timegm(&q));
  setenv("TZ", "UTC0", 1);
  tzset();
  printf("Moon at 2026-01-25 12:00 UTC: illum %.0f%%, age %.2f d, %s\n", mi.illumination * 100,
         mi.ageDays, mi.waxing ? "waxing" : "waning");
  printLocal("last new", mi.lastNewMoon);
  printLocal("next full", mi.nextFullMoon);
  printLocal("next new", mi.nextNewMoon);
  expectUtcNear("last new moon", mi.lastNewMoon, "2026-01-18 19:52", 60);
  expectUtcNear("next full moon", mi.nextFullMoon, "2026-02-01 22:09", 60);

  printf(failures ? "\n%d FAILURE(S)\n" : "\nall checks passed\n", failures);
  return failures ? 1 : 0;
}
