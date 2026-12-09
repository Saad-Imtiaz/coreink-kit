// Host checks for src/prayer/PrayerSchedule. Build and run: make test
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <initializer_list>

#include "../../src/prayer/PrayerSchedule.h"

using namespace cik;

static int failures = 0;
#define CHECK(cond, ...)               \
  do {                                 \
    if (!(cond)) {                     \
      printf("FAIL: " __VA_ARGS__);    \
      printf("\n");                    \
      ++failures;                      \
    }                                  \
  } while (0)

static const int kPkt = 5 * 3600;  // Pakistan, no DST

static time_t pkt(int h, int m) {  // 2026-12-09 local Pakistan time
  return utcMidnight(2026, 12, 9) + h * 3600 + m * 60 - kPkt;
}
static void hm(time_t t, char* out) {
  time_t l = t + kPkt;
  struct tm tm;
  gmtime_r(&l, &tm);
  snprintf(out, 16, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
}

int main() {
  Location isb{33.6844, 73.0479, 0};
  PrayerConfig cfg;
  cfg.method = CalcMethod::Karachi;
  cfg.asr = AsrMethod::Hanafi;
  PrayerDay y = computePrayerTimes(2026, 12, 8, isb, cfg);
  PrayerDay d = computePrayerTimes(2026, 12, 9, isb, cfg);
  PrayerDay t = computePrayerTimes(2026, 12, 10, isb, cfg);
  const time_t midnight = utcMidnight(2026, 12, 10) - kPkt;

  char a[16], b[16];
  printf("Islamabad 2026-12-09 (Karachi, Hanafi):\n");
  for (int i = 0; i < PrayerCount; ++i) {
    hm(d.t[i], a);
    printf("  %-8s %s\n", prayerName(static_cast<Prayer>(i)), a);
  }

  // Walk through the whole day the way the device would, wake by wake.
  printf("Simulated wake-ups from 00:05:\n");
  time_t now = pkt(0, 5);
  int wakes = 0, alerts = 0;
  while (now < midnight) {
    PrayerStatus st = prayerStatus(now, y, d, t);
    time_t w = nextWake(now, st, kPkt, midnight);
    CHECK(w > now, "wake not in future");
    CHECK(w - now <= 60 * 60, "sleep longer than 60 min");
    if (st.phase == PrayerPhase::Now && now == st.current.at) ++alerts;
    if (st.phase != PrayerPhase::Normal) {
      hm(now, a);
      hm(st.next.at, b);
      printf("  %s  %-6s next %-8s %s (%ld min)  current %s\n", a,
             st.phase == PrayerPhase::Now ? "NOW" : "SOON", prayerName(st.next.prayer), b,
             st.secondsToNext / 60, prayerName(st.current.prayer));
    }
    now = w;
    ++wakes;
  }
  printf("  %d wake-ups in the day, %d prayer-start alerts\n", wakes, alerts);
  CHECK(alerts == 5, "expected 5 prayer-start alerts, got %d", alerts);
  CHECK(wakes < 75, "too many wake-ups: %d", wakes);

  // Overnight: before Fajr the running prayer is yesterday's Isha.
  PrayerStatus s = prayerStatus(pkt(2, 0), y, d, t);
  CHECK(s.current.prayer == Isha && s.next.prayer == Fajr, "overnight state");

  // 3 minutes after Asr starts: phase Now, current Asr, next Maghrib.
  s = prayerStatus(d.t[Asr] + 180, y, d, t);
  CHECK(s.phase == PrayerPhase::Now && s.current.prayer == Asr && s.next.prayer == Maghrib,
        "asr now state");

  // RTC sleep rounding: never longer than wanted, seconds-exact below 256 s.
  for (long w : {1L, 100L, 255L, 256L, 300L, 899L, 1800L, 7200L}) {
    long s2 = rtcSleepSeconds(w);
    CHECK(s2 <= w && (w > 255 || s2 == w), "rtcSleepSeconds(%ld)=%ld", w, s2);
  }

  printf(failures ? "\n%d FAILURE(S)\n" : "\nschedule checks passed\n", failures);
  return failures ? 1 : 0;
}
