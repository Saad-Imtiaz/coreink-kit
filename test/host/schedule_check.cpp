// Host checks for src/prayer/PrayerSchedule. Build and run: make test
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <initializer_list>

#include "../../src/prayer/PrayerSchedule.h"

using namespace cik;

static int failures = 0;
#define CHECK(cond, ...)            \
  do {                              \
    if (!(cond)) {                  \
      printf("FAIL: " __VA_ARGS__); \
      printf("\n");                 \
      ++failures;                   \
    }                               \
  } while (0)

static const int kPkt = 5 * 3600;  // Pakistan, no DST

static time_t pkt(int h, int m) {  // 2026-12-09 local Pakistan time
  return utcMidnight(2026, 12, 9) + h * 3600 + m * 60 - kPkt;
}
static const char* hm(time_t t) {
  static char buf[4][16];
  static int k = 0;
  char* out = buf[k++ % 4];
  time_t l = t + kPkt;
  struct tm tm;
  gmtime_r(&l, &tm);
  snprintf(out, 16, "%02d:%02d", tm.tm_hour, tm.tm_min);
  return out;
}
static const char* phaseName(const PrayerStatus& s) {
  switch (s.phase) {
    case PrayerPhase::Prayer: return prayerName(s.current);
    case PrayerPhase::EndingSoon: return "ending soon";
    case PrayerPhase::Forbidden:
      return s.forbidden == ForbiddenKind::Sunrise ? "FORBIDDEN sunrise"
             : s.forbidden == ForbiddenKind::Zenith ? "FORBIDDEN zawal"
                                                     : "FORBIDDEN sunset";
    default: return "no prayer due";
  }
}

int main() {
  Location isb{33.6844, 73.0479, 0};
  PrayerConfig cfg;
  cfg.method = CalcMethod::Karachi;
  cfg.asr = AsrMethod::Hanafi;
  ForbiddenConfig fc;
  PrayerDay y = computePrayerTimes(2026, 12, 8, isb, cfg);
  PrayerDay d = computePrayerTimes(2026, 12, 9, isb, cfg);
  PrayerDay t = computePrayerTimes(2026, 12, 10, isb, cfg);
  const time_t midnight = utcMidnight(2026, 12, 10) - kPkt;

  printf("Islamabad 2026-12-09, wake-ups and what the screen shows:\n");
  time_t now = pkt(0, 0) + 1;
  int wakes = 0, starts = 0;
  while (now < midnight) {
    PrayerStatus st = prayerStatus(now, y, d, t, fc);
    CHECK(st.ok, "status not ok at %s", hm(now));
    time_t w = nextWake(now, y, d, t, fc, midnight);
    CHECK(w > now && w - now <= kMaxSleepSec, "bad wake at %s", hm(now));
    if (st.phase == PrayerPhase::Prayer && st.since == now) ++starts;
    printf("  %s  %-18s until %s   next prayer %s %s\n", hm(now), phaseName(st), hm(st.until),
           prayerName(st.next.prayer), hm(st.next.at));
    now = w;
    ++wakes;
  }
  printf("  %d wake-ups, %d prayer starts\n", wakes, starts);
  CHECK(starts == 5, "expected 5 prayer starts, got %d", starts);
  CHECK(wakes <= 20, "too many wake-ups: %d", wakes);

  // Spot checks.
  PrayerStatus s = prayerStatus(pkt(2, 0), y, d, t, fc);
  CHECK(s.phase == PrayerPhase::Prayer && s.current == Isha && s.next.prayer == Fajr, "night");
  s = prayerStatus(d.t[Sunrise] + 5 * 60, y, d, t, fc);
  CHECK(s.phase == PrayerPhase::Forbidden && s.forbidden == ForbiddenKind::Sunrise &&
            s.until == d.t[Sunrise] + 15 * 60, "sunrise forbidden");
  s = prayerStatus(d.t[Sunrise] - 5 * 60, y, d, t, fc);
  CHECK(s.phase == PrayerPhase::EndingSoon && s.current == Fajr, "fajr ending soon");
  s = prayerStatus(d.t[Dhuhr] - 5 * 60, y, d, t, fc);
  CHECK(s.phase == PrayerPhase::Forbidden && s.forbidden == ForbiddenKind::Zenith, "zawal");
  s = prayerStatus(d.t[Asr] - 5 * 60, y, d, t, fc);
  CHECK(s.phase == PrayerPhase::EndingSoon && s.current == Dhuhr && s.next.prayer == Asr, "dhuhr ending");
  s = prayerStatus(d.t[Sunset] - 5 * 60, y, d, t, fc);
  CHECK(s.phase == PrayerPhase::Forbidden && s.forbidden == ForbiddenKind::Sunset, "sunset");
  s = prayerStatus(pkt(9, 0), y, d, t, fc);
  CHECK(s.phase == PrayerPhase::NoPrayer && s.next.prayer == Dhuhr, "duha: no prayer due");

  // Forbidden times switched off: no forbidden segments at all.
  ForbiddenConfig off;
  off.enabled = false;
  s = prayerStatus(d.t[Sunrise] + 5 * 60, y, d, t, off);
  CHECK(s.phase == PrayerPhase::NoPrayer, "forbidden disabled");

  // RTC sleep rounding: never longer than wanted, seconds-exact below 256 s.
  for (long w : {1L, 100L, 255L, 256L, 300L, 899L, 1800L, 7200L}) {
    long s2 = rtcSleepSeconds(w);
    CHECK(s2 <= w && (w > 255 || s2 == w), "rtcSleepSeconds(%ld)=%ld", w, s2);
  }

  printf(failures ? "\n%d FAILURE(S)\n" : "\nschedule checks passed\n", failures);
  return failures ? 1 : 0;
}
