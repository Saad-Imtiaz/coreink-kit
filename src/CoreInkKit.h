// CoreInkKit: reusable building blocks for the M5Stack Core Ink.
#pragma once

// Pure maths (no hardware), also used by the host tests.
#include "astro/Lunar.h"
#include "astro/PrayerTimes.h"
#include "prayer/PrayerSchedule.h"

#if defined(ARDUINO)
// Core Ink hardware: power/RTC wake, clock, Wi-Fi time sync, e-paper.
#include "core/InkSystem.h"
#include "core/InkProvision.h"
#include "core/InkText.h"
// Prayer clock building blocks.
#include "prayer/ClockSettings.h"
#include "prayer/PrayerMenu.h"
#include "prayer/PrayerUI.h"
#include "prayer/SetupPortal.h"
#endif
