#include "Lunar.h"

#include <math.h>

#include "PrayerTimes.h"

namespace cik {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kSynodic = 29.530588853;
constexpr double kUnixEpochJd = 2440587.5;

inline double dsin(double d) { return sin(d * kPi / 180.0); }
inline double fixAngle(double a) {
  a = fmod(a, 360.0);
  return a < 0 ? a + 360.0 : a;
}

double jdFromUtc(time_t t) { return kUnixEpochJd + static_cast<double>(t) / 86400.0; }
time_t utcFromJd(double jd) { return static_cast<time_t>(llround((jd - kUnixEpochJd) * 86400.0)); }

// Sun-moon ecliptic elongation in degrees [0, 360). Truncated Meeus ch. 47 series,
// good to a few hundredths of a degree for the moon's longitude.
double elongation(double jd) {
  const double T = (jd - 2451545.0) / 36525.0;
  const double Lp = 218.3164477 + 481267.88123421 * T;  // moon mean longitude
  const double D = 297.8501921 + 445267.1114034 * T;    // mean elongation
  const double M = 357.5291092 + 35999.0502909 * T;     // sun mean anomaly
  const double Mp = 134.9633964 + 477198.8675055 * T;   // moon mean anomaly
  const double F = 93.2720950 + 483202.0175233 * T;     // argument of latitude

  const double moon = Lp + 6.288774 * dsin(Mp) + 1.274027 * dsin(2 * D - Mp) +
                      0.658314 * dsin(2 * D) + 0.213618 * dsin(2 * Mp) - 0.185116 * dsin(M) -
                      0.114332 * dsin(2 * F) + 0.058793 * dsin(2 * D - 2 * Mp) +
                      0.057066 * dsin(2 * D - M - Mp) + 0.053322 * dsin(2 * D + Mp) +
                      0.045758 * dsin(2 * D - M) - 0.040923 * dsin(M - Mp) -
                      0.034720 * dsin(D) - 0.030383 * dsin(M + Mp);

  const double L0 = 280.46646 + 36000.76983 * T;
  const double C = (1.914602 - 0.004817 * T) * dsin(M) + 0.019993 * dsin(2 * M) +
                   0.000289 * dsin(3 * M);
  return fixAngle(moon - (L0 + C));
}

// Refine `jd` to the nearest moment where elongation == target (Newton-style).
double solveElongation(double jd, double target) {
  const double rate = 360.0 / kSynodic;  // mean degrees/day
  for (int i = 0; i < 6; ++i) {
    double d = elongation(jd) - target;
    d = fmod(d + 540.0, 360.0) - 180.0;  // wrap to (-180, 180]
    jd -= d / rate;
  }
  return jd;
}

}  // namespace

HijriDate toHijri(int year, int month, int day, int adjustDays) {
  // Integer Julian Day Number of the civil date, then the Kuwaiti algorithm.
  long jdn = static_cast<long>(julianDay(year, month, day) + 0.5) + adjustDays;
  long l = jdn - 1948440 + 10632;
  const long n = (l - 1) / 10631;
  l = l - 10631 * n + 354;
  const long j = ((10985 - l) / 5316) * ((50 * l) / 17719) + (l / 5670) * ((43 * l) / 15238);
  l = l - ((30 - j) / 15) * ((17719 * j) / 50) - (j / 16) * ((15238 * j) / 43) + 29;
  const long m = (24 * l) / 709;
  const long d = l - (709 * m) / 24;
  const long y = 30 * n + j - 30;
  return {static_cast<int>(y), static_cast<int>(m), static_cast<int>(d)};
}

const char* hijriMonthName(int month) {
  static const char* const names[12] = {
      "Muharram",   "Safar",       "Rabi al-Awwal", "Rabi al-Thani", "Jumada al-Ula", "Jumada al-Akhirah",
      "Rajab",      "Sha'ban",     "Ramadan",       "Shawwal",       "Dhu al-Qadah",  "Dhu al-Hijjah"};
  return (month >= 1 && month <= 12) ? names[month - 1] : "?";
}

MoonInfo moonInfo(time_t utc) {
  const double jd = jdFromUtc(utc);
  const double e = elongation(jd);

  MoonInfo mi{};
  mi.elongationDeg = e;
  mi.waxing = e < 180.0;
  mi.illumination = (1.0 - cos(e * kPi / 180.0)) / 2.0;

  const double rate = 360.0 / kSynodic;
  double lastNew = solveElongation(jd - e / rate, 0.0);
  if (lastNew > jd) lastNew = solveElongation(lastNew - kSynodic, 0.0);
  double nextNew = solveElongation(lastNew + kSynodic, 0.0);
  double nextFull = solveElongation(lastNew + kSynodic / 2.0, 180.0);
  if (nextFull <= jd) nextFull = solveElongation(nextFull + kSynodic, 180.0);

  mi.ageDays = jd - lastNew;
  mi.lastNewMoon = utcFromJd(lastNew);
  mi.nextNewMoon = utcFromJd(nextNew);
  mi.nextFullMoon = utcFromJd(nextFull);
  return mi;
}

}  // namespace cik
