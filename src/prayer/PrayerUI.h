// PrayerUI: drawing the prayer clock screens on a 200x200 1-bit canvas.
#pragma once

#include <M5GFX.h>

#include "../astro/Lunar.h"
#include "ClockSettings.h"
#include "PrayerSchedule.h"

namespace cik {

struct PrayerModel {
  time_t now;
  bool clockOk;
  const ClockSettings* settings;
  PrayerDay today, tomorrow;
  PrayerStatus status;
  HijriDate hijri;
  MoonInfo moon;
  int batteryPct;       // -1 unknown
  bool onUsb;
  time_t lastSync;      // 0 = never
};

enum class PrayerPage : uint8_t { Main, Timetable, Moon, Info, Count };

void drawPrayerPage(M5Canvas& c, const PrayerModel& m, PrayerPage page);
void drawMessage(M5Canvas& c, const char* title, const char* line1, const char* line2);

// Short and long Hijri month names.
const char* hijriMonthShort(int month);
const char* moonPhaseName(double elongationDeg);

// Moon disc with the dark part filled, for any radius.
void drawMoon(M5Canvas& c, int cx, int cy, int r, double elongationDeg);

}  // namespace cik
