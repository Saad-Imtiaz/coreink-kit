#include "PrayerTimes.h"

#include <math.h>

namespace cik {
namespace {

constexpr double kPi = 3.14159265358979323846;
inline double dsin(double d) { return sin(d * kPi / 180.0); }
inline double dcos(double d) { return cos(d * kPi / 180.0); }
inline double dtan(double d) { return tan(d * kPi / 180.0); }
inline double darcsin(double x) { return asin(x) * 180.0 / kPi; }
inline double darccos(double x) { return acos(x) * 180.0 / kPi; }
inline double darctan2(double y, double x) { return atan2(y, x) * 180.0 / kPi; }
inline double darccot(double x) { return atan(1.0 / x) * 180.0 / kPi; }

inline double fix(double a, double b) {
  a = a - b * floor(a / b);
  return a < 0 ? a + b : a;
}
inline double fixAngle(double a) { return fix(a, 360.0); }
inline double fixHour(double a) { return fix(a, 24.0); }
inline double timeDiff(double a, double b) { return fixHour(b - a); }

struct MethodParams {
  double fajr;
  bool ishaIsMinutes;
  double isha;
  bool maghribIsMinutes;
  double maghrib;
};

MethodParams paramsFor(CalcMethod m) {
  switch (m) {
    case CalcMethod::ISNA:    return {15.0, false, 15.0, true, 0};
    case CalcMethod::Egypt:   return {19.5, false, 17.5, true, 0};
    case CalcMethod::Makkah:  return {18.5, true, 90.0, true, 0};
    case CalcMethod::Karachi: return {18.0, false, 18.0, true, 0};
    case CalcMethod::Tehran:  return {17.7, false, 14.0, false, 4.5};
    case CalcMethod::Jafari:  return {16.0, false, 14.0, false, 4.0};
    case CalcMethod::MWL:
    default:                  return {18.0, false, 17.0, true, 0};
  }
}

struct SunPos {
  double decl;  // declination, degrees
  double eqt;   // equation of time, hours
};

SunPos sunPosition(double jd) {
  const double D = jd - 2451545.0;
  const double g = fixAngle(357.529 + 0.98560028 * D);
  const double q = fixAngle(280.459 + 0.98564736 * D);
  const double L = fixAngle(q + 1.915 * dsin(g) + 0.020 * dsin(2 * g));
  const double e = 23.439 - 0.00000036 * D;
  const double RA = darctan2(dcos(e) * dsin(L), dcos(L)) / 15.0;
  return {darcsin(dsin(e) * dsin(L)), q / 15.0 - fixHour(RA)};
}

class Calc {
 public:
  Calc(double jDate, double lat) : jDate_(jDate), lat_(lat) {}

  double midDay(double t) const { return fixHour(12 - sunPosition(jDate_ + t).eqt); }

  // Time (local mean hours) at which the sun is `angle` degrees below the horizon.
  double sunAngleTime(double angle, double t, bool ccw) const {
    const double decl = sunPosition(jDate_ + t).decl;
    const double noon = midDay(t);
    const double c = (-dsin(angle) - dsin(decl) * dsin(lat_)) / (dcos(decl) * dcos(lat_));
    if (c < -1.0 || c > 1.0) return NAN;  // sun never reaches that angle today
    const double T = darccos(c) / 15.0;
    return noon + (ccw ? -T : T);
  }

  double asrTime(double factor, double t) const {
    const double decl = sunPosition(jDate_ + t).decl;
    const double angle = -darccot(factor + dtan(fabs(lat_ - decl)));
    return sunAngleTime(angle, t, false);
  }

 private:
  double jDate_;
  double lat_;
};

double nightPortion(HighLatRule rule, double angle, double night) {
  switch (rule) {
    case HighLatRule::AngleBased:  return angle / 60.0 * night;
    case HighLatRule::OneSeventh:  return night / 7.0;
    case HighLatRule::NightMiddle: return night / 2.0;
    default:                       return 0;
  }
}

double adjustHighLat(double time, double base, double angle, double night, HighLatRule rule,
                     bool ccw) {
  const double portion = nightPortion(rule, angle, night);
  const double diff = ccw ? timeDiff(time, base) : timeDiff(base, time);
  if (isnan(time) || diff > portion) time = base + (ccw ? -portion : portion);
  return time;
}

// Days since 1970-01-01 for a proleptic Gregorian date (H. Hinnant's algorithm).
long daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long>(doe) - 719468;
}

}  // namespace

double julianDay(int year, int month, int day) {
  if (month <= 2) {
    year -= 1;
    month += 12;
  }
  const double A = floor(year / 100.0);
  const double B = 2 - A + floor(A / 4.0);
  return floor(365.25 * (year + 4716)) + floor(30.6001 * (month + 1)) + day + B - 1524.5;
}

time_t utcMidnight(int year, int month, int day) {
  return static_cast<time_t>(daysFromCivil(year, month, day)) * 86400;
}

PrayerDay computePrayerTimes(int year, int month, int day, const Location& loc,
                             const PrayerConfig& cfg) {
  const MethodParams p = paramsFor(cfg.method);
  // Julian date of local mean midnight.
  const double jDate = julianDay(year, month, day) - loc.lon / (15.0 * 24.0);
  const Calc c(jDate, loc.lat);

  const double riseSet = 0.833 + 0.0347 * sqrt(loc.elevation > 0 ? loc.elevation : 0);
  const double asrFactor = cfg.asr == AsrMethod::Hanafi ? 2.0 : 1.0;

  // Initial guesses (hours) converted to day portions, one iteration.
  double h[PrayerCount];
  h[Fajr] = c.sunAngleTime(p.fajr, 5 / 24.0, true);
  h[Sunrise] = c.sunAngleTime(riseSet, 6 / 24.0, true);
  h[Dhuhr] = c.midDay(12 / 24.0);
  h[Asr] = c.asrTime(asrFactor, 13 / 24.0);
  h[Sunset] = c.sunAngleTime(riseSet, 18 / 24.0, false);
  h[Maghrib] = p.maghribIsMinutes ? h[Sunset] : c.sunAngleTime(p.maghrib, 18 / 24.0, false);
  h[Isha] = p.ishaIsMinutes ? 0 : c.sunAngleTime(p.isha, 18 / 24.0, false);

  // Local mean time -> UTC hours (relative to 00:00 UTC of the given date).
  for (double& x : h) x -= loc.lon / 15.0;

  if (cfg.highLat != HighLatRule::None) {
    const double night = timeDiff(h[Sunset], h[Sunrise]);
    h[Fajr] = adjustHighLat(h[Fajr], h[Sunrise], p.fajr, night, cfg.highLat, true);
    if (!p.ishaIsMinutes)
      h[Isha] = adjustHighLat(h[Isha], h[Sunset], p.isha, night, cfg.highLat, false);
    if (!p.maghribIsMinutes)
      h[Maghrib] = adjustHighLat(h[Maghrib], h[Sunset], p.maghrib, night, cfg.highLat, false);
  }

  if (p.maghribIsMinutes) h[Maghrib] = h[Sunset] + p.maghrib / 60.0;
  if (p.ishaIsMinutes) h[Isha] = h[Maghrib] + p.isha / 60.0;

  PrayerDay out{};
  const time_t base = utcMidnight(year, month, day);
  for (int i = 0; i < PrayerCount; ++i) {
    out.valid[i] = !isnan(h[i]);
    out.t[i] = out.valid[i]
                   ? base + static_cast<time_t>(lround(h[i] * 3600.0)) + cfg.offsetMin[i] * 60
                   : 0;
  }
  return out;
}

const char* prayerName(Prayer p) {
  static const char* const names[PrayerCount] = {"Fajr",   "Sunrise", "Dhuhr", "Asr",
                                                 "Sunset", "Maghrib", "Isha"};
  return p < PrayerCount ? names[p] : "?";
}

}  // namespace cik
