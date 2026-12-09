#include "PrayerUI.h"

#include <math.h>

namespace cik {
namespace {

constexpr uint16_t INK = TFT_BLACK;
constexpr uint16_t PAPER = TFT_WHITE;
constexpr double kPi = 3.14159265358979323846;

String fmtTime(time_t t, bool h24) {
  struct tm lt;
  localtime_r(&t, &lt);
  char b[12];
  if (h24) snprintf(b, sizeof b, "%02d:%02d", lt.tm_hour, lt.tm_min);
  else snprintf(b, sizeof b, "%d:%02d", (lt.tm_hour + 11) % 12 + 1, lt.tm_min);
  return b;
}

String gregorianShort(time_t t) {
  struct tm lt;
  localtime_r(&t, &lt);
  char b[20];
  strftime(b, sizeof b, "%a %e %b", &lt);
  return b;
}

String hijriShort(const HijriDate& h) {
  return String(h.day) + " " + hijriMonthShort(h.month) + " " + h.year;
}

void topBar(M5Canvas& c, const PrayerModel& m) {
  c.setFont(&fonts::Font2);
  c.setTextDatum(top_left);
  c.drawString(hijriShort(m.hijri), 3, 0);
  c.setTextDatum(top_right);
  c.drawString(gregorianShort(m.now), 197, 0);
  c.drawFastHLine(0, 17, 200, INK);
}

// ---- Main page pieces ----

constexpr int kCx = 100, kHorizon = 80, kRx = 88, kRy = 52;

void arcPoint(double f, int& x, int& y) {  // f: 0 = sunrise (left), 1 = sunset (right)
  const double a = kPi * (1.0 - f);
  x = kCx + static_cast<int>(lround(kRx * cos(a)));
  y = kHorizon - static_cast<int>(lround(kRy * sin(a)));
}

void sunArc(M5Canvas& c, const PrayerModel& m) {
  const time_t rise = m.today.t[Sunrise], set = m.today.t[Sunset];
  const bool day = m.now >= rise && m.now < set;
  const double fNow = day ? double(m.now - rise) / double(set - rise) : (m.now < rise ? 0 : 1);

  // Path: solid where the sun has been today, dotted ahead.
  int px, py;
  arcPoint(0, px, py);
  for (int i = 1; i <= 60; ++i) {
    const double f = i / 60.0;
    int x, y;
    arcPoint(f, x, y);
    if (f <= fNow) {
      c.drawLine(px, py, x, y, INK);
      c.drawLine(px, py - 1, x, y - 1, INK);
    } else if (i % 2 == 0) {
      c.drawPixel(x, y, INK);
    }
    px = x;
    py = y;
  }
  c.drawFastHLine(4, kHorizon, 192, INK);

  // Dhuhr and Asr ticks on the arc.
  const Prayer ticks[] = {Dhuhr, Asr};
  for (Prayer p : ticks) {
    const double f = double(m.today.t[p] - rise) / double(set - rise);
    int x, y;
    arcPoint(f, x, y);
    c.fillTriangle(x, y - 3, x - 3, y - 8, x + 3, y - 8, INK);
  }

  if (day) {
    int x, y;
    arcPoint(fNow, x, y);
    c.fillCircle(x, y, 9, PAPER);
    c.drawCircle(x, y, 8, INK);
    c.fillCircle(x, y, 5, INK);
  }

  // Moon in the middle of the sky dome, bigger at night.
  const int r = day ? 10 : 14;
  drawMoon(c, kCx, day ? 56 : 50, r, m.moon.elongationDeg);

  // Sunrise / city / sunset under the horizon.
  const bool h24 = m.settings->use24h;
  c.setFont(&fonts::Font2);
  c.setTextDatum(top_left);
  c.drawString(fmtTime(rise, h24), 3, kHorizon + 2);
  c.setTextDatum(top_right);
  c.drawString(fmtTime(set, h24), 197, kHorizon + 2);
  c.setTextDatum(top_center);
  c.drawString(m.settings->city, kCx, kHorizon + 2);
}

const char* forbiddenName(ForbiddenKind k) {
  switch (k) {
    case ForbiddenKind::Sunrise: return "Sun is rising";
    case ForbiddenKind::Zenith:  return "Zawal, sun at its height";
    case ForbiddenKind::Sunset:  return "Sun is setting";
    default:                     return "";
  }
}

// What happens when the current segment ends, in words.
String endingText(const PrayerStatus& st) {
  if (st.current == Fajr) return "Fajr ends at sunrise";
  return String(prayerName(st.current)) + " time is ending";
}

void inverseBlock(M5Canvas& c, int y0, int h, const String& title, const String& sub) {
  c.fillRect(0, y0, 200, h, INK);
  c.setTextColor(PAPER, INK);
  c.setTextDatum(top_left);
  c.setFont(&fonts::FreeSansBold12pt7b);
  c.drawString(title, 6, y0 + 4);
  c.setFont(&fonts::Font2);
  c.drawString(sub, 7, y0 + 30);
  c.setTextColor(INK, PAPER);
}

// The block under the sun arc. No countdowns: the text stays true until the
// next wake-up, so the screen only refreshes when the situation changes.
void nextBlock(M5Canvas& c, const PrayerModel& m) {
  const int y0 = 101, h = 48;
  const PrayerStatus& st = m.status;
  const bool h24 = m.settings->use24h;

  if (st.phase == PrayerPhase::Forbidden) {
    inverseBlock(c, y0, h, "No prayer until " + fmtTime(st.until, h24), forbiddenName(st.forbidden));
    return;
  }
  if (st.phase == PrayerPhase::EndingSoon) {
    const bool toSunrise = st.current == Fajr;
    const String what = toSunrise ? String("Sunrise") : String(prayerName(st.next.prayer));
    inverseBlock(c, y0, h, what + " at " + fmtTime(st.until, h24), endingText(st));
    return;
  }

  c.setTextDatum(top_left);
  c.setFont(&fonts::Font0);
  c.drawString("NEXT", 6, y0 + 1);
  c.setFont(&fonts::FreeSansBold12pt7b);
  c.drawString(prayerName(st.next.prayer), 5, y0 + 10);
  c.setTextDatum(top_right);
  c.setFont(&fonts::FreeSansBold18pt7b);
  c.drawString(fmtTime(st.next.at, h24), 197, y0 + 2);
  c.setTextDatum(top_left);
  c.setFont(&fonts::Font2);
  if (st.phase == PrayerPhase::Prayer)
    c.drawString(String(prayerName(st.current)) + " time now, since " + fmtTime(st.since, h24), 6,
                 y0 + 32);
  else
    c.drawString("No obligatory prayer now", 6, y0 + 32);
}

void table(M5Canvas& c, const PrayerModel& m) {
  const Prayer cells[] = {Fajr, Sunrise, Dhuhr, Asr, Maghrib, Isha};
  const char* labels[] = {"FAJR", "SUNRISE", "DHUHR", "ASR", "MAGHRIB", "ISHA"};
  const int y0 = 151, cw = 66, ch = 24;
  c.drawFastHLine(0, y0 - 1, 200, INK);
  for (int i = 0; i < 6; ++i) {
    const int x = 1 + (i % 3) * cw, y = y0 + (i / 3) * ch + 1;
    const time_t t = m.today.t[cells[i]];
    const bool isNext = m.status.next.at == t && t > 0;
    if (isNext) c.fillRoundRect(x, y, cw - 2, ch - 2, 3, INK);
    c.setTextColor(isNext ? PAPER : INK, isNext ? INK : PAPER);
    c.setTextDatum(top_center);
    c.setFont(&fonts::Font0);
    c.drawString(labels[i], x + cw / 2 - 1, y + 1);
    c.setFont(&fonts::FreeSansBold9pt7b);
    c.drawString(m.today.valid[cells[i]] ? fmtTime(t, m.settings->use24h) : String("--"),
                 x + cw / 2 - 1, y + 8);
  }
  c.setTextColor(INK, PAPER);
}

void mainPage(M5Canvas& c, const PrayerModel& m) {
  topBar(c, m);
  sunArc(c, m);
  nextBlock(c, m);
  table(c, m);
}

// ---- Other pages ----

void timetablePage(M5Canvas& c, const PrayerModel& m) {
  topBar(c, m);
  const Prayer rows[] = {Fajr, Sunrise, Dhuhr, Asr, Maghrib, Isha};
  c.setFont(&fonts::Font2);
  c.setTextDatum(top_right);
  c.drawString("Today", 140, 22);
  c.drawString("Tmrw", 196, 22);
  for (int i = 0; i < 6; ++i) {
    const int y = 40 + i * 22;
    c.setTextDatum(top_left);
    c.setFont(&fonts::FreeSans9pt7b);
    c.drawString(prayerName(rows[i]), 4, y);
    c.setTextDatum(top_right);
    c.setFont(&fonts::FreeSansBold9pt7b);
    c.drawString(fmtTime(m.today.t[rows[i]], m.settings->use24h), 140, y);
    c.setFont(&fonts::FreeSans9pt7b);
    c.drawString(fmtTime(m.tomorrow.t[rows[i]], m.settings->use24h), 196, y);
    c.drawFastHLine(4, y + 19, 192, INK);
  }
  c.setFont(&fonts::Font0);
  c.setTextDatum(bottom_center);
  const ClockSettings& s = *m.settings;
  const bool h24 = s.use24h;
  if (s.forbidEnabled) {
    const time_t r = m.today.t[Sunrise], z = m.today.t[Dhuhr], g = m.today.t[Sunset];
    auto span = [&](time_t a, time_t b) { return fmtTime(a, h24) + "-" + fmtTime(b, h24); };
    c.drawString("Avoid " + span(r, r + s.forbidSunriseMin * 60) + "  " +
                     span(z - s.forbidZenithMin * 60, z),
                 100, 188);
    c.drawString("and " + span(g - s.forbidSunsetMin * 60, g), 100, 199);
  } else {
    c.drawString(String(methodName(s.method)) + ", Asr " + (s.asr ? "Hanafi" : "Shafi'i"), 100, 199);
  }
}

void moonPage(M5Canvas& c, const PrayerModel& m) {
  topBar(c, m);
  drawMoon(c, 50, 68, 38, m.moon.elongationDeg);
  c.setTextDatum(top_left);
  c.setFont(&fonts::FreeSansBold9pt7b);
  c.drawString(String(lround(m.moon.illumination * 100)) + "% lit", 98, 34);
  c.setFont(&fonts::Font2);
  c.drawString(moonPhaseName(m.moon.elongationDeg), 98, 56);
  char age[24];
  snprintf(age, sizeof age, "age %.1f days", m.moon.ageDays);
  c.drawString(age, 98, 74);

  c.drawFastHLine(0, 114, 200, INK);
  c.setFont(&fonts::FreeSans9pt7b);
  c.drawString(String(m.hijri.day) + " " + hijriMonthName(m.hijri.month), 4, 120);
  c.drawString(String(m.hijri.year) + " AH", 4, 140);
  c.setFont(&fonts::Font2);
  c.drawString("Full moon:  " + gregorianShort(m.moon.nextFullMoon), 4, 164);
  c.drawString("New moon: " + gregorianShort(m.moon.nextNewMoon), 4, 181);
}

void infoPage(M5Canvas& c, const PrayerModel& m) {
  const ClockSettings& s = *m.settings;
  topBar(c, m);
  c.setTextDatum(top_left);
  c.setFont(&fonts::FreeSansBold9pt7b);
  c.drawString(s.city, 4, 22);
  c.setFont(&fonts::Font2);
  char b[64];
  snprintf(b, sizeof b, "%.4f, %.4f", s.lat, s.lon);
  c.drawString(b, 4, 42);
  c.drawString(String("TZ ") + s.tz, 4, 58);
  c.drawString(String(methodName(s.method)) + ", Asr " + (s.asr ? "Hanafi" : "Shafi'i"), 4, 74);
  snprintf(b, sizeof b, "Hijri adjust %+d", s.hijriAdjust);
  c.drawString(b, 4, 90);
  c.drawString(String("Wi-Fi ") + (s.wifiSsid[0] ? s.wifiSsid : "(not set)"), 4, 106);
  c.drawString("Time synced " + (m.lastSync ? gregorianShort(m.lastSync) : String("never")), 4,
               122);
  if (m.batteryPct >= 0) {
    snprintf(b, sizeof b, "Battery %d%%%s", m.batteryPct, m.onUsb ? " (USB)" : "");
    c.drawString(b, 4, 138);
  }
  c.drawFastHLine(0, 160, 200, INK);
  c.setTextDatum(top_center);
  c.drawString("Press wheel: settings menu", 100, 166);
  c.drawString("Roll wheel: pages", 100, 182);
}

}  // namespace

const char* hijriMonthShort(int month) {
  static const char* const n[12] = {"Muharram", "Safar",   "Rabi I",  "Rabi II",
                                    "Jumada I", "Jumada II", "Rajab", "Sha'ban",
                                    "Ramadan",  "Shawwal", "Dhul-Qa'da", "Dhul-Hijja"};
  return (month >= 1 && month <= 12) ? n[month - 1] : "?";
}

const char* moonPhaseName(double e) {
  if (e < 10 || e >= 350) return "New moon";
  if (e < 80) return "Waxing crescent";
  if (e < 100) return "First quarter";
  if (e < 170) return "Waxing gibbous";
  if (e < 190) return "Full moon";
  if (e < 260) return "Waning gibbous";
  if (e < 280) return "Last quarter";
  return "Waning crescent";
}

void drawMoon(M5Canvas& c, int cx, int cy, int r, double e) {
  // Lit part: waxing lights the right side from x = w*cos(e) to w; waning the left.
  const double ce = cos(e * kPi / 180.0);
  const bool waxing = e < 180.0;
  c.fillCircle(cx, cy, r, PAPER);
  for (int dy = -r; dy <= r; ++dy) {
    const double w = sqrt(double(r * r - dy * dy));
    double litL, litR;
    if (waxing) {
      litL = w * ce;
      litR = w;
    } else {
      litL = -w;
      litR = -w * ce;
    }
    // Shade everything on the row that is not lit.
    const int x0 = cx + static_cast<int>(lround(-w)), x1 = cx + static_cast<int>(lround(w));
    const int l0 = cx + static_cast<int>(lround(litL)), l1 = cx + static_cast<int>(lround(litR));
    for (int x = x0; x <= x1; ++x)
      if (x < l0 || x > l1) c.drawPixel(x, cy + dy, INK);
  }
  c.drawCircle(cx, cy, r, INK);
}

void drawPrayerPage(M5Canvas& c, const PrayerModel& m, PrayerPage page) {
  c.fillScreen(PAPER);
  c.setTextColor(INK, PAPER);
  if (!m.clockOk) {
    drawMessage(c, "Clock not set", "Press the wheel,", "then Set up Wi-Fi");
    return;
  }
  switch (page) {
    case PrayerPage::Timetable: timetablePage(c, m); break;
    case PrayerPage::Moon:      moonPage(c, m); break;
    case PrayerPage::Info:      infoPage(c, m); break;
    default:                    mainPage(c, m); break;
  }
}

void drawMessage(M5Canvas& c, const char* title, const char* line1, const char* line2) {
  c.fillScreen(PAPER);
  c.setTextColor(INK, PAPER);
  c.setTextDatum(top_center);
  c.setFont(&fonts::FreeSansBold12pt7b);
  c.drawString(title, 100, 60);
  c.setFont(&fonts::FreeSans9pt7b);
  if (line1) c.drawString(line1, 100, 100);
  if (line2) c.drawString(line2, 100, 122);
}

}  // namespace cik
