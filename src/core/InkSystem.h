// InkSystem: Core Ink power, clock and screen helpers shared by all apps.
#pragma once

#include <M5Unified.h>
#include <time.h>

namespace cik {

// ---------- Power ----------
enum class WakeReason : uint8_t {
  PowerButton,  // cold start from the PWR button (or first flash / reset)
  Timer,        // RTC alarm (battery) or ESP32 timer (on USB)
  Wheel,        // wheel press while in deep sleep (on USB only)
};

// Call once right after M5.begin(). Reads and clears the RTC wake flag.
WakeReason detectWakeReason();
const char* wakeReasonName(WakeReason r);

// Switch the board off and on again after `seconds`. On battery the RTC powers
// it back on; on USB it deep-sleeps and a wheel press also wakes it. Never returns.
[[noreturn]] void sleepFor(long seconds);

bool onUsbPower();  // charging or powered from USB

// ---------- Clock (RTC keeps UTC) ----------
bool clockFromRtc();             // set system time from the RTC; false if RTC not set
void clockSetUtc(time_t utc);    // set system time and the RTC
bool clockValid();               // system time is plausible (>= 2025)
void applyTimezone(const char* posixTz);
int utcOffsetAt(time_t t);       // seconds east of UTC at t (current TZ)
time_t localMidnightAfter(time_t t);

struct LocalDate {
  int year, month, day;
};
LocalDate localDate(time_t t);
LocalDate addDays(const LocalDate& d, int days);

// Connect to Wi-Fi (using a cached channel/BSSID when given, which is much
// faster), sync NTP, write the RTC. Updates the cache on success.
struct WifiCache {
  uint8_t bssid[6];
  int32_t channel;  // 0 = unknown
};
bool ntpSync(const char* ssid, const char* pass, WifiCache& cache, uint32_t timeoutMs = 12000);

// ---------- Screen ----------
uint32_t frameCrc(M5Canvas& canvas);
// Push a full 200x200 frame. quality=true: slow, clean refresh (use after a
// cold boot); false: fast refresh for interactive page flips.
void pushFrame(M5Canvas& canvas, bool quality);

// ---------- Buzzer ----------
void beepPattern(uint8_t count, uint16_t freq = 2600, uint16_t ms = 120);

}  // namespace cik
