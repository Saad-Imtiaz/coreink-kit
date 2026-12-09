#include "PrayerSchedule.h"

namespace cik {
namespace {

struct Segment {
  time_t start;
  PrayerPhase phase;  // Prayer, Forbidden or NoPrayer
  Prayer prayer;
  ForbiddenKind forbidden;
};

constexpr int kMaxSeg = 24;

struct Timeline {
  Segment s[kMaxSeg];
  int n = 0;
  void add(time_t t, PrayerPhase ph, Prayer p = Fajr, ForbiddenKind f = ForbiddenKind::None) {
    if (n < kMaxSeg) s[n++] = {t, ph, p, f};
  }
};

void addDay(Timeline& tl, const PrayerDay& d, const ForbiddenConfig& fc) {
  auto ok = [&](Prayer p) { return d.valid[p]; };
  if (ok(Fajr)) tl.add(d.t[Fajr], PrayerPhase::Prayer, Fajr);
  if (ok(Sunrise)) {
    if (fc.enabled) {
      tl.add(d.t[Sunrise], PrayerPhase::Forbidden, Sunrise, ForbiddenKind::Sunrise);
      tl.add(d.t[Sunrise] + fc.sunriseMin * 60, PrayerPhase::NoPrayer);
    } else {
      tl.add(d.t[Sunrise], PrayerPhase::NoPrayer);
    }
  }
  if (ok(Dhuhr)) {
    if (fc.enabled)
      tl.add(d.t[Dhuhr] - fc.zenithMin * 60, PrayerPhase::Forbidden, Dhuhr, ForbiddenKind::Zenith);
    tl.add(d.t[Dhuhr], PrayerPhase::Prayer, Dhuhr);
  }
  if (ok(Asr)) tl.add(d.t[Asr], PrayerPhase::Prayer, Asr);
  if (ok(Sunset) && fc.enabled)
    tl.add(d.t[Sunset] - fc.sunsetMin * 60, PrayerPhase::Forbidden, Sunset, ForbiddenKind::Sunset);
  if (ok(Sunset) && ok(Maghrib) && d.t[Maghrib] > d.t[Sunset])  // Jafari/Tehran: gap after sunset
    tl.add(d.t[Sunset], PrayerPhase::NoPrayer);
  if (ok(Maghrib)) tl.add(d.t[Maghrib], PrayerPhase::Prayer, Maghrib);
  if (ok(Isha)) tl.add(d.t[Isha], PrayerPhase::Prayer, Isha);
}

Timeline build(const PrayerDay& y, const PrayerDay& d, const PrayerDay& t,
               const ForbiddenConfig& fc) {
  Timeline tl;
  if (y.valid[Isha]) tl.add(y.t[Isha], PrayerPhase::Prayer, Isha);
  addDay(tl, d, fc);
  addDay(tl, t, fc);
  // Keep it ordered even with odd offsets (insertion sort, n is tiny).
  for (int i = 1; i < tl.n; ++i)
    for (int j = i; j > 0 && tl.s[j].start < tl.s[j - 1].start; --j) {
      const Segment tmp = tl.s[j];
      tl.s[j] = tl.s[j - 1];
      tl.s[j - 1] = tmp;
    }
  return tl;
}

}  // namespace

PrayerStatus prayerStatus(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                          const PrayerDay& tomorrow, const ForbiddenConfig& fc) {
  const Timeline tl = build(yesterday, today, tomorrow, fc);
  PrayerStatus st{};
  int cur = -1;
  for (int i = 0; i < tl.n; ++i)
    if (tl.s[i].start <= now) cur = i;
  if (cur < 0 || cur + 1 >= tl.n) return st;  // ok = false

  const Segment& c = tl.s[cur];
  st.ok = true;
  st.phase = c.phase;
  st.current = c.prayer;
  st.forbidden = c.forbidden;
  st.since = c.start;
  st.until = tl.s[cur + 1].start;
  for (int i = cur + 1; i < tl.n; ++i)
    if (tl.s[i].phase == PrayerPhase::Prayer) {
      st.next = {tl.s[i].prayer, tl.s[i].start};
      break;
    }
  if (c.phase == PrayerPhase::Prayer && st.until - now <= kSoonMinutes * 60)
    st.phase = PrayerPhase::EndingSoon;
  return st;
}

time_t nextWake(time_t now, const PrayerDay& yesterday, const PrayerDay& today,
                const PrayerDay& tomorrow, const ForbiddenConfig& fc, time_t nextLocalMidnight) {
  const Timeline tl = build(yesterday, today, tomorrow, fc);
  time_t best = now + kMaxSleepSec;
  auto consider = [&](time_t t) {
    if (t > now && t < best) best = t;
  };
  for (int i = 0; i < tl.n; ++i) {
    consider(tl.s[i].start);
    // "ending soon" warning before a prayer time ends
    if (i > 0 && tl.s[i - 1].phase == PrayerPhase::Prayer)
      consider(tl.s[i].start - kSoonMinutes * 60);
  }
  consider(nextLocalMidnight);
  return best;
}

long rtcSleepSeconds(long wanted) {
  if (wanted <= 255) return wanted < 1 ? 1 : wanted;
  const long s = (wanted / 60 - 1) * 60;
  return s < 240 ? 240 : s;
}

}  // namespace cik
