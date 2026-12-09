// PrayerSchedule: what the prayer clock should show right now, and when the
// board should switch itself back on. Pure C++, host-tested.
#pragma once

#include <time.h>

#include "../astro/PrayerTimes.h"

namespace cik {

constexpr int kSoonMinutes = 15;     // "Asr in 15 min" warning window
constexpr int kNowMinutes = 10;      // how long "Asr - now" stays on screen
constexpr int kNearMinutes = 60;     // closer than this: refresh every 10 min
constexpr int kTickMinutes = 30;     // otherwise every 30 min
constexpr int kNearTickMinutes = 10;

struct PrayerEvent {
  Prayer prayer;
  time_t at;
};

enum class PrayerPhase {
  Normal,  // next prayer more than kSoonMinutes away
  Soon,    // next prayer within kSoonMinutes
  Now,     // a prayer started less than kNowMinutes ago
};

struct PrayerStatus {
  PrayerPhase phase;
  PrayerEvent next;     // next upcoming event (prayer or sunrise)
  PrayerEvent current;  // the prayer whose time is running now (Fajr..Isha; Isha overnight)
  long secondsToNext;
};

// `yesterday`, `today`, `tomorrow` are prayer days for consecutive local dates,
// with `today` being the local date of `now`.
PrayerStatus prayerStatus(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                          const PrayerDay& tomorrow);

// When to wake up next. `utcOffsetSec` is the local offset at `now` (e.g. +18000
// for Pakistan) and `nextLocalMidnight` the UTC time of the coming local midnight.
time_t nextWake(time_t now, const PrayerStatus& st, int utcOffsetSec, time_t nextLocalMidnight);

// Turn a wanted delay into what to ask the BM8563 for. Its timer counts seconds
// only up to 255 s; longer delays count whole minutes and can fire up to a minute
// early or late. We ask for a bit less so we never wake late; a second short
// sleep (exact to the second) then lands on the target.
long rtcSleepSeconds(long wantedSeconds);

}  // namespace cik
