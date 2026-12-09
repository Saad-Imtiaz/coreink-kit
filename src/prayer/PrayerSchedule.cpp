#include "PrayerSchedule.h"

namespace cik {
namespace {

// The events the clock counts down to, in order. Sunset is skipped: it is the
// same moment as Maghrib in most methods and Maghrib is what people wait for.
constexpr Prayer kShown[] = {Fajr, Sunrise, Dhuhr, Asr, Maghrib, Isha};

bool isPrayer(Prayer p) { return p != Sunrise && p != Sunset; }

}  // namespace

PrayerStatus prayerStatus(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                          const PrayerDay& tomorrow) {
  // Timeline: yesterday's Isha, today's events, tomorrow's events.
  PrayerEvent ev[1 + 2 * 6];
  int n = 0;
  if (yesterday.valid[Isha]) ev[n++] = {Isha, yesterday.t[Isha]};
  const PrayerDay* days[] = {&today, &tomorrow};
  for (const PrayerDay* d : days)
    for (Prayer p : kShown)
      if (d->valid[p]) ev[n++] = {p, d->t[p]};

  PrayerStatus st{};
  st.phase = PrayerPhase::Normal;
  st.current = {Isha, 0};
  st.next = {Fajr, 0};

  int nextIdx = -1;
  for (int i = 0; i < n; ++i) {
    if (ev[i].at > now) {
      nextIdx = i;
      break;
    }
  }
  if (nextIdx < 0) return st;  // no data; caller shows an error

  st.next = ev[nextIdx];
  st.secondsToNext = static_cast<long>(st.next.at - now);

  // The running prayer is the latest started real prayer (Sunrise ends Fajr).
  for (int i = nextIdx - 1; i >= 0; --i) {
    if (isPrayer(ev[i].prayer)) {
      st.current = ev[i];
      break;
    }
    if (ev[i].prayer == Sunrise) {  // between sunrise and Dhuhr: no prayer running
      st.current = ev[i];
      break;
    }
  }

  if (nextIdx > 0 && now - ev[nextIdx - 1].at < kNowMinutes * 60 &&
      isPrayer(ev[nextIdx - 1].prayer)) {
    st.phase = PrayerPhase::Now;
  } else if (st.secondsToNext <= kSoonMinutes * 60) {
    st.phase = PrayerPhase::Soon;
  }
  return st;
}

time_t nextWake(time_t now, const PrayerStatus& st, int utcOffsetSec, time_t nextLocalMidnight) {
  // Overnight (Isha running, Fajr far away) only the countdown changes: hourly is plenty.
  const bool near = st.next.at && st.secondsToNext <= kNearMinutes * 60;
  const bool night = st.current.prayer == Isha && st.phase == PrayerPhase::Normal;
  const long grid = (near ? kNearTickMinutes : night ? 60 : kTickMinutes) * 60L;

  time_t best = now + grid;
  // Prayer moments are always honoured, even a second away; routine ticks
  // need some distance so we don't wake twice in a row for nothing.
  auto consider = [&](time_t t, long minGap) {
    if (t >= now + minGap && t < best) best = t;
  };

  // Regular tick, aligned to the local clock (:00/:30, or every 10 min when close),
  // unless a prayer moment is due within 3 minutes after it anyway.
  const long local = static_cast<long>(now) + utcOffsetSec;
  const time_t tick = static_cast<time_t>((local / grid + 1) * grid - utcOffsetSec);
  const bool redundant = (st.next.at && st.next.at >= tick && st.next.at - tick < 180) ||
                         (st.phase == PrayerPhase::Now && tick < st.current.at + kNowMinutes * 60);
  if (!redundant) consider(tick, 15);

  if (st.next.at) {
    consider(st.next.at - kSoonMinutes * 60, 15);
    consider(st.next.at - 5 * 60, 15);
    consider(st.next.at, 1);
  }
  if (st.phase == PrayerPhase::Now) consider(st.current.at + kNowMinutes * 60, 15);
  consider(nextLocalMidnight, 1);
  return best;
}

long rtcSleepSeconds(long wanted) {
  if (wanted <= 255) return wanted < 1 ? 1 : wanted;
  const long s = (wanted / 60 - 1) * 60;
  return s < 240 ? 240 : s;
}

}  // namespace cik
