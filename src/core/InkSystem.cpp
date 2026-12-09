#include "InkSystem.h"

#include <WiFi.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <sys/time.h>

#include "../astro/PrayerTimes.h"  // utcMidnight
#include "../prayer/PrayerSchedule.h"  // rtcSleepSeconds

namespace cik {

// ---------- Power ----------

WakeReason detectWakeReason() {
  WakeReason r = WakeReason::PowerButton;
  // BM8563 control/status 2: bit 2 = timer flag (TF). Ignore the alarm flag (bit 3):
  // the factory firmware can leave it set, which would look like a timer wake.
  const uint8_t ctl2 = M5.In_I2C.readRegister8(0x51, 0x01, 100000);
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_TIMER: r = WakeReason::Timer; break;
    case ESP_SLEEP_WAKEUP_EXT0:  r = WakeReason::Wheel; break;
    default:
      if (ctl2 & 0x04) r = WakeReason::Timer;  // RTC timer switched the board on
      break;
  }
  M5.Rtc.clearIRQ();
  M5.Rtc.disableIRQ();
  M5.Rtc.setAlarmIRQ(static_cast<const tm*>(nullptr));  // drop any leftover alarm
  return r;
}

const char* wakeReasonName(WakeReason r) {
  switch (r) {
    case WakeReason::Timer: return "timer";
    case WakeReason::Wheel: return "wheel";
    default:                return "power button";
  }
}

bool onUsbPower() { return M5.Power.isCharging(); }

void sleepFor(long seconds) {
  const long s = rtcSleepSeconds(seconds);
  Serial.printf("[cik] sleeping %ld s (wanted %ld)\n", s, seconds);
  Serial.flush();
  // On USB the board cannot switch off; then the wheel press can wake deep sleep.
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_38, 0);
  M5.Power.timerSleep(static_cast<int>(s));
  // Only reached if timerSleep refused: plain deep sleep with the same timer.
  esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(s) * 1000000ULL);
  esp_deep_sleep_start();
  for (;;) {
  }
}

// ---------- Clock ----------

static void setSystemUtc(time_t utc) {
  timeval tv{utc, 0};
  settimeofday(&tv, nullptr);
}

bool clockFromRtc() {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt) || dt.date.year < 2025 || dt.date.year > 2099) return false;
  const time_t utc = utcMidnight(dt.date.year, dt.date.month, dt.date.date) +
                     dt.time.hours * 3600 + dt.time.minutes * 60 + dt.time.seconds;
  setSystemUtc(utc);
  return true;
}

void clockSetUtc(time_t utc) {
  setSystemUtc(utc);
  struct tm tm;
  gmtime_r(&utc, &tm);
  M5.Rtc.setDateTime(&tm);
}

bool clockValid() { return time(nullptr) > 1735689600;  /* 2025-01-01 */ }

void applyTimezone(const char* posixTz) {
  setenv("TZ", (posixTz && *posixTz) ? posixTz : "UTC0", 1);
  tzset();
}

int utcOffsetAt(time_t t) {
  struct tm lt;
  localtime_r(&t, &lt);
  const time_t asUtc = utcMidnight(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) +
                       lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec;
  return static_cast<int>(asUtc - t);
}

LocalDate localDate(time_t t) {
  struct tm lt;
  localtime_r(&t, &lt);
  return {lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday};
}

LocalDate addDays(const LocalDate& d, int days) {
  const time_t noon = utcMidnight(d.year, d.month, d.day) + 12 * 3600 + days * 86400L;
  struct tm tm;
  gmtime_r(&noon, &tm);
  return {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday};
}

time_t localMidnightAfter(time_t t) {
  const LocalDate d = addDays(localDate(t), 1);
  struct tm tm = {};
  tm.tm_year = d.year - 1900;
  tm.tm_mon = d.month - 1;
  tm.tm_mday = d.day;
  tm.tm_isdst = -1;
  return mktime(&tm);
}

bool ntpSync(const char* ssid, const char* pass, WifiCache& cache, uint32_t timeoutMs) {
  if (!ssid || !*ssid) return false;
  const uint32_t start = millis();
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (cache.channel > 0) WiFi.begin(ssid, pass, cache.channel, cache.bssid);
  else WiFi.begin(ssid, pass);

  bool triedPlain = cache.channel <= 0;
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    // A stale cache (router changed channel) fails fast; retry without it once.
    if (!triedPlain && millis() - start > 4000) {
      WiFi.disconnect();
      WiFi.begin(ssid, pass);
      triedPlain = true;
    }
    delay(50);
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[cik] wifi: connect failed");
    WiFi.mode(WIFI_OFF);
    return false;
  }
  Serial.printf("[cik] wifi: connected in %lu ms\n", static_cast<unsigned long>(millis() - start));
  cache.channel = WiFi.channel();
  memcpy(cache.bssid, WiFi.BSSID(), 6);

  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  bool ok = false;
  while (millis() - start < timeoutMs + 6000) {
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && clockValid()) {
      ok = true;
      break;
    }
    delay(50);
  }
  if (ok) clockSetUtc(time(nullptr));
  Serial.printf("[cik] ntp: %s\n", ok ? "synced" : "timeout");
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  return ok;
}

// ---------- Screen ----------

uint32_t frameCrc(M5Canvas& canvas) {
  const uint8_t* p = static_cast<const uint8_t*>(canvas.getBuffer());
  const size_t n = canvas.bufferLength();
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    crc ^= p[i];
    for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

void pushFrame(M5Canvas& canvas, bool quality) {
  M5.Display.setEpdMode(quality ? epd_mode_t::epd_quality : epd_mode_t::epd_fastest);
  M5.Display.startWrite();
  canvas.pushSprite(&M5.Display, 0, 0);
  M5.Display.endWrite();
  M5.Display.display();
  M5.Display.waitDisplay();
}

// ---------- Buzzer ----------

void beepPattern(uint8_t count, uint16_t freq, uint16_t ms) {
  for (uint8_t i = 0; i < count; ++i) {
    M5.Speaker.tone(freq, ms);
    delay(ms + 90);
  }
  M5.Speaker.stop();
}

}  // namespace cik
