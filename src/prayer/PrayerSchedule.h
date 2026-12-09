// PrayerSchedule: splits the day into segments (prayer times, forbidden times,
// times with no obligatory prayer), says which one we are in, and when the
// screen next has to change. Pure C++, host-tested.
//
// The clock only wakes when the picture would change: a segment starts, or a
// prayer time is about to end. There is no ticking countdown to refresh.
#pragma once

#include <time.h>

#include "../astro/PrayerTimes.h"

namespace cik {

// Times when prayer is not allowed (makruh). Lengths are the common rule of
// thumb and can be changed: from sunrise until the sun has risen, before the
// sun's zenith (zawal) until Dhuhr, and while the sun sets until Maghrib.
struct ForbiddenConfig {
  bool enabled = true;
  int sunriseMin = 15;
  int zenithMin = 10;
  int sunsetMin = 15;
};

constexpr int kSoonMinutes = 10;          // "Asr starts in 10 min" warning
constexpr long kMaxSleepSec = 4 * 3600;   // wake at least every 4 h (RTC limit is 4 h 15 min)

enum class PrayerPhase : uint8_t {
  Prayer,      // a prayer's time is running
  EndingSoon,  // ...and ends within kSoonMinutes
  Forbidden,   // praying is not allowed now
  NoPrayer,    // no obligatory prayer due (after sunrise, before zawal)
};

enum class ForbiddenKind : uint8_t { None, Sunrise, Zenith, Sunset };

struct PrayerEvent {
  Prayer prayer;
  time_t at;
};

struct PrayerStatus {
  PrayerPhase phase;
  Prayer current;         // running prayer (Prayer / EndingSoon)
  ForbiddenKind forbidden;
  time_t since;           // start of the current segment
  time_t until;           // end of the current segment
  PrayerEvent next;       // next prayer start (Fajr, Dhuhr, Asr, Maghrib, Isha)
  bool ok;                // false if the times could not be computed
};

// `yesterday`, `today`, `tomorrow` are consecutive local dates; `today` is the
// local date of `now`.
PrayerStatus prayerStatus(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                          const PrayerDay& tomorrow, const ForbiddenConfig& fc);

// When the screen next changes (at most kMaxSleepSec ahead, and no later than
// `nextLocalMidnight` when the date changes).
time_t nextWake(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                const PrayerDay& tomorrow, const ForbiddenConfig& fc, time_t nextLocalMidnight);

// Turn a wanted delay into what to ask the BM8563 for. Its timer counts seconds
// only up to 255 s; longer delays count whole minutes and can fire up to a minute
// early or late. We ask for a bit less so we never wake late; a second short
// sleep (exact to the second) then lands on the target.
long rtcSleepSeconds(long wantedSeconds);

}  // namespace cik
