// PrayerClock: offline prayer times on the M5Stack Core Ink, built to run for
// months on its 390 mAh battery.
//
// How it saves power
//  - The board is switched OFF between updates; the RTC switches it back on.
//  - It only wakes when the screen must change: a prayer starts, a prayer time
//    is about to end (10 min before), a forbidden time starts or ends, midnight.
//    No countdowns, so nothing needs refreshing in between (~18 wakes a day).
//  - Prayer times are calculated on the board: no internet needed, ever.
//  - Wi-Fi is used only when you ask: first setup, or "Sync time now" in the menu.
//  - Runs at 80 MHz, skips the e-paper refresh when the picture is unchanged.
//
// Controls (while awake)
//   PWR button     switch it on (on battery)
//   wheel up/down  pages: main, timetable, moon, info
//   wheel press    settings menu
//   top button     back to the main page
//   (on USB the board can't switch off; a wheel press wakes it instead)
//
// Arduino IDE: board "M5CoreInk", Tools > Partition Scheme > "Minimal SPIFFS (1.9MB APP with OTA)"

#include <M5Unified.h>
#include <CoreInkKit.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <esp_sntp.h>

using namespace cik;

static M5Canvas canvas(&M5.Display);
static ClockSettings settings;
static ClockState state;
static bool clockOk = false;

static constexpr uint32_t kIdleMs = 15000;  // interactive mode times out after this

struct Days {
  PrayerDay y, d, t;
};

static Days prayerDays(time_t now) {
  const Location loc = locationFrom(settings);
  const PrayerConfig pc = prayerConfigFrom(settings);
  const LocalDate d = localDate(now), dy = addDays(d, -1), dt = addDays(d, 1);
  return {computePrayerTimes(dy.year, dy.month, dy.day, loc, pc),
          computePrayerTimes(d.year, d.month, d.day, loc, pc),
          computePrayerTimes(dt.year, dt.month, dt.day, loc, pc)};
}

static void buildModel(PrayerModel& m, time_t at = 0) {
  m.now = at ? at : time(nullptr);
  m.clockOk = clockOk;
  m.settings = &settings;
  const Days ds = prayerDays(m.now);
  m.today = ds.d;
  m.tomorrow = ds.t;
  m.status = prayerStatus(m.now, ds.y, ds.d, ds.t, forbiddenFrom(settings));
  // The Islamic day begins at Maghrib.
  const LocalDate d = localDate(m.now);
  const LocalDate hd = (ds.d.valid[Maghrib] && m.now >= ds.d.t[Maghrib]) ? addDays(d, 1) : d;
  m.hijri = toHijri(hd.year, hd.month, hd.day, settings.hijriAdjust);
  m.moon = moonInfo(m.now);
  m.batteryPct = M5.Power.getBatteryLevel();
  m.onUsb = onUsbPower();
  m.lastSync = state.lastSync;
}

static void show(PrayerPage page, bool quality, bool force) {
  PrayerModel m;
  buildModel(m);
  drawPrayerPage(canvas, m, page);
  const uint32_t crc = frameCrc(canvas);
  if (force || crc != state.frameCrc) {
    pushFrame(canvas, quality);
    state.frameCrc = crc;
  } else {
    Serial.println("[clock] frame unchanged, no refresh");
  }
}

static void message(const char* title, const char* l1, const char* l2 = nullptr) {
  drawMessage(canvas, title, l1, l2);
  pushFrame(canvas, false);
  state.frameCrc = 0;  // the main page must be redrawn afterwards
}

// Beep once when a prayer time has just started (within 2 min).
static void alertIfDue() {
  if (!settings.buzzer || !clockOk) return;
  PrayerModel m;
  buildModel(m);
  const PrayerStatus& st = m.status;
  const bool prayerRunning = st.phase == PrayerPhase::Prayer || st.phase == PrayerPhase::EndingSoon;
  if (st.ok && prayerRunning && m.now - st.since < 120 && state.lastAlert != st.since) {
    Serial.printf("[clock] alert: %s\n", prayerName(st.current));
    beepPattern(3);
    state.lastAlert = st.since;
  }
}

// One NTP sync over the saved Wi-Fi. Only ever called on request.
static bool syncTime() {
  if (!settings.wifiSsid[0]) return false;
  message("Sync time", settings.wifiSsid, "connecting...");
  const bool ok = ntpSync(settings.wifiSsid, settings.wifiPass, state.wifi);
  if (ok) {
    clockOk = true;
    state.lastSync = time(nullptr);
  }
  message("Sync time", ok ? "Clock updated" : "Could not connect", ok ? nullptr : "check Wi-Fi");
  delay(1200);
  return ok;
}

// Provisioning: QR code -> phone app -> Wi-Fi credentials, then set the clock once.
static void setupWifi() {
  char ssid[33] = {}, pass[65] = {};
  const ProvisionResult r = provisionWifi(canvas, ssid, sizeof ssid, pass, sizeof pass);
  state.frameCrc = 0;
  if (r != ProvisionResult::Connected) {
    message("Wi-Fi", r == ProvisionResult::Cancelled ? "Cancelled" : "Not connected");
    delay(1200);
    return;
  }
  memcpy(settings.wifiSsid, ssid, sizeof settings.wifiSsid);
  memcpy(settings.wifiPass, pass, sizeof settings.wifiPass);
  saveSettings(settings);
  message("Wi-Fi connected", ssid, "setting the clock...");
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  const uint32_t t0 = millis();
  while (millis() - t0 < 15000 &&
         !(sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && clockValid()))
    delay(50);
  const bool ok = clockValid() && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
  if (ok) {
    clockSetUtc(time(nullptr));
    clockOk = true;
    state.lastSync = time(nullptr);
    state.wifi.channel = WiFi.channel();
    memcpy(state.wifi.bssid, WiFi.BSSID(), 6);
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  // The provisioning stack is not needed again this boot; restart for a clean state.
  message(ok ? "All set" : "Wi-Fi saved", ok ? "Clock is set" : "Time sync failed",
          "Wi-Fi is now off");
  saveState(state);
  delay(1500);
  ESP.restart();
}

static void resetAll() {
  message("Reset", "Erasing settings", "and Wi-Fi...");
  eraseAll();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true, true);  // also forget the network stored by the Wi-Fi driver
  WiFi.mode(WIFI_OFF);
  delay(800);
  ESP.restart();
}

static void openMenu() {
  bool changed = false;
  const MenuAction a = runMenu(settings, canvas, changed);
  if (changed) {
    saveSettings(settings);
    applyTimezone(settings.tz);
  }
  state.frameCrc = 0;
  switch (a) {
    case MenuAction::SyncTime: syncTime(); break;
    case MenuAction::SetupWifi: setupWifi(); break;
    case MenuAction::PhoneSettings:
      if (runSetupPortal(settings, canvas) == PortalResult::Saved) {
        message("Saved", "Restarting...");
        ESP.restart();
      }
      break;
    case MenuAction::ForgetWifi:
      forgetWifi(settings);
      saveSettings(settings);
      WiFi.mode(WIFI_STA);
      WiFi.disconnect(true, true);
      WiFi.mode(WIFI_OFF);
      message("Wi-Fi", "Forgotten");
      delay(1000);
      break;
    case MenuAction::ResetAll: resetAll(); break;
    default: break;
  }
}

static void printTimes() {
  PrayerModel m;
  buildModel(m);
  for (int i = 0; i < PrayerCount; ++i) {
    struct tm lt;
    localtime_r(&m.today.t[i], &lt);
    Serial.printf("  %-8s %02d:%02d\n", prayerName(static_cast<Prayer>(i)), lt.tm_hour, lt.tm_min);
  }
  Serial.printf("  hijri %d %s %d, moon %.0f%% %s\n", m.hijri.day, hijriMonthName(m.hijri.month),
                m.hijri.year, m.moon.illumination * 100, moonPhaseName(m.moon.elongationDeg));
}

// ---- Layout tests over serial ----

// Prints the canvas as a 1-bit PBM in hex, between SHOT and END lines.
static void dumpCanvas() {
  const uint8_t* buf = static_cast<const uint8_t*>(canvas.getBuffer());
  const int stride = (canvas.width() + 7) / 8;
  Serial.printf("SHOT %d %d\n", canvas.width(), canvas.height());
  for (int y = 0; y < canvas.height(); ++y) {
    for (int i = 0; i < stride; ++i) Serial.printf("%02x", buf[y * stride + i]);
    Serial.println();
  }
  Serial.println("END");
}

// Renders one page at a given time without touching the clock or the screen.
static void renderAt(time_t t, int page) {
  PrayerModel m;
  buildModel(m, t);
  m.clockOk = true;
  drawPrayerPage(canvas, m, static_cast<PrayerPage>(page));
}

static bool textOk(const char* what, long a, long b) {
  const TextReport& r = textReport();
  if (r.trimmed || r.offscreen) {
    Serial.printf("[uitest] FAIL %s (%ld, %ld): %u trimmed, %u off screen\n", what, a, b, r.trimmed,
                  r.offscreen);
    return false;
  }
  return true;
}

// Renders every page and menu row for every city preset, through a whole day in
// 10-minute steps and a whole year of dates, in 24 h and 12 h. Reports any text
// that had to be trimmed or crosses the screen edge. Settings are restored after.
static void uiTest() {
  const ClockSettings saved = settings;
  setTextChecks(true);
  uint32_t cases = 0, fails = 0, shrunk = 0;
  auto check = [&](const char* what, long a, long b) {
    ++cases;
    shrunk += textReport().shrunk;
    if (!textOk(what, a, b)) ++fails;
    resetTextReport();
    if ((cases & 63) == 0) delay(1);
  };
  const time_t day0 = time(nullptr) - time(nullptr) % 86400;
  for (int city = 0; city < kCityCount; ++city) {
    for (int h24 = 0; h24 < 2; ++h24) {
      settings = saved;
      applyCity(settings, city);
      applyTimezone(settings.tz);
      settings.use24h = h24;
      resetTextReport();
      for (int k = 0; k < 144; ++k) {  // a day, main page
        renderAt(day0 + k * 600, 0);
        check(settings.city, k * 10, h24);
      }
      for (int p = 1; p < static_cast<int>(PrayerPage::Count); ++p) {
        renderAt(day0 + 12 * 3600, p);
        check(settings.city, -p, h24);
      }
      for (int i = 0; i < menuItemCount(); ++i)
        for (int mode = 0; mode < 3; ++mode) {
          drawMenuPreview(canvas, settings, i, mode == 1, mode == 2);
          check("menu", i, mode);
        }
    }
    Serial.printf("[uitest] %s done\n", kCities[city].name);
  }
  settings = saved;
  applyTimezone(settings.tz);
  for (int d = 0; d < 366; d += 5)  // a year of dates: all Hijri months and moon phases
    for (int p = 0; p < static_cast<int>(PrayerPage::Count); ++p) {
      renderAt(day0 + d * 86400L + 7 * 3600, p);
      check("year", d, p);
    }
  drawMessage(canvas, "Clock not set", "Press the wheel,", "then Set up Wi-Fi");
  check("message", 0, 0);
  Serial.printf("[uitest] %lu screens, %lu with text off the screen or trimmed, %lu shrunk strings\n",
                static_cast<unsigned long>(cases), static_cast<unsigned long>(fails),
                static_cast<unsigned long>(shrunk));
  state.frameCrc = 0;
  setTextChecks(false);
}

// Serial commands (115200 baud) while awake, handy from a PC:
//   time <unix-epoch> | page <0-3> | times | menu | wifi | sleep
//   shot <epoch> <page> [12]   render a page at that time and print it as a PBM
//   menushot <item> <0|1|2>    the menu with that item selected (1 editing, 2 confirm)
//   uitest                     render everything, report text that doesn't fit
// Returns the page to show, -1 for none, -2 to sleep.
static int serialCommand() {
  static String line;
  while (Serial.available()) {
    const char ch = static_cast<char>(Serial.read());
    if (ch != '\n' && ch != '\r') {
      if (line.length() < 64) line += ch;
      continue;
    }
    String cmd = line;
    line = "";
    cmd.trim();
    if (cmd.startsWith("time ")) {
      const long long t = atoll(cmd.c_str() + 5);
      if (t > 1735689600LL) {
        clockSetUtc(static_cast<time_t>(t));
        clockOk = true;
        Serial.println("[clock] time set");
        return 0;
      }
      Serial.println("[clock] bad time");
    } else if (cmd.startsWith("page ")) {
      return constrain(cmd.substring(5).toInt(), 0, static_cast<int>(PrayerPage::Count) - 1);
    } else if (cmd == "times") {
      printTimes();
    } else if (cmd == "menu") {
      openMenu();
      return 0;
    } else if (cmd == "wifi") {
      setupWifi();
      return 0;
    } else if (cmd.startsWith("shot ")) {
      long long t = 0;
      int page = 0, h = 24;
      sscanf(cmd.c_str() + 5, "%lld %d %d", &t, &page, &h);
      const bool keep = settings.use24h;
      settings.use24h = h != 12;
      resetTextReport();
      setTextChecks(true);
      renderAt(static_cast<time_t>(t), constrain(page, 0, static_cast<int>(PrayerPage::Count) - 1));
      settings.use24h = keep;
      textOk("shot", page, h);
      setTextChecks(false);
      dumpCanvas();
    } else if (cmd.startsWith("menushot ")) {
      int item = 0, mode = 0;
      sscanf(cmd.c_str() + 9, "%d %d", &item, &mode);
      resetTextReport();
      setTextChecks(true);
      drawMenuPreview(canvas, settings, item, mode == 1, mode == 2);
      textOk("menushot", item, mode);
      setTextChecks(false);
      dumpCanvas();
    } else if (cmd == "uitest") {
      uiTest();
    } else if (cmd == "sleep") {
      return -2;
    } else if (cmd.length()) {
      Serial.println("[clock] commands: time <epoch>, page <0-3>, times, menu, wifi, sleep, shot <epoch> <page> [12], menushot <item> <mode>, uitest");
    }
  }
  return -1;
}

static void interactive() {
  PrayerPage page = PrayerPage::Main;
  show(page, true, true);
  alertIfDue();
  uint32_t lastInput = millis(), lastAlertCheck = millis();
  while (millis() - lastInput < kIdleMs) {
    M5.update();
    const int n = static_cast<int>(PrayerPage::Count);
    int p = static_cast<int>(page);
    bool changed = false;
    if (M5.BtnA.wasClicked()) { p = (p + n - 1) % n; changed = true; }
    if (M5.BtnC.wasClicked()) { p = (p + 1) % n; changed = true; }
    if (M5.BtnEXT.wasClicked()) { p = 0; changed = true; }
    if (M5.BtnB.wasClicked()) {
      openMenu();
      p = 0;
      changed = true;
    }
    if (millis() - lastAlertCheck > 1000) {
      alertIfDue();
      lastAlertCheck = millis();
    }
    const int cmd = serialCommand();
    if (cmd == -2) break;
    if (cmd >= 0) {
      p = cmd;
      changed = true;
    }
    if (changed) {
      page = static_cast<PrayerPage>(p);
      show(page, false, true);
      lastInput = millis();
    }
    delay(10);
  }
  // Leave a clean main page on the screen before switching off.
  show(PrayerPage::Main, true, true);
}

static time_t plannedWake(time_t now) {
  const Days ds = prayerDays(now);
  return nextWake(now, ds.y, ds.d, ds.t, forbiddenFrom(settings), localMidnightAfter(now));
}

static void goToSleep() {
  if (!clockOk) {  // nothing to schedule without a clock: off until the PWR button
    saveState(state);
    Serial.println("[clock] clock not set, powering off");
    M5.Power.powerOff();
    sleepFor(4 * 3600);  // on USB powerOff returns
  }
  const time_t now = time(nullptr);
  const time_t wake = plannedWake(now);
  saveState(state);
  struct tm wt;
  localtime_r(&wake, &wt);
  Serial.printf("[clock] next wake %02d:%02d:%02d\n", wt.tm_hour, wt.tm_min, wt.tm_sec);
  sleepFor(static_cast<long>(wake - now));
}

void setup() {
  setCpuFrequencyMhz(80);  // plenty for drawing; about a third less current than 240 MHz
  auto cfg = M5.config();
  cfg.clear_display = false;    // keep the image when the RTC wakes us
  cfg.disable_rtc_irq = false;  // keep the RTC wake flag so we can tell why we woke
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);

  const WakeReason wake = detectWakeReason();
  canvas.setColorDepth(1);
  canvas.createSprite(200, 200);

  const bool stored = loadSettings(settings);
  loadState(state);
  applyTimezone(settings.tz);
  clockOk = clockFromRtc();
  Serial.printf("\n[clock] wake: %s, settings: %s, rtc: %s, wifi: %s, battery %d%%%s\n",
                wakeReasonName(wake), stored ? "stored" : "defaults (Islamabad)",
                clockOk ? "ok" : "not set", settings.wifiSsid[0] ? settings.wifiSsid : "none",
                static_cast<int>(M5.Power.getBatteryLevel()), onUsbPower() ? " (USB)" : "");

  // First start: get Wi-Fi once, which also sets the clock. Never automatic again.
  if (!clockOk && wake != WakeReason::Timer) {
    if (settings.wifiSsid[0]) syncTime();
    else setupWifi();  // restarts on success
  }

  if (wake == WakeReason::Timer && clockOk) {
    // A change only seconds away (the RTC may wake us a little early):
    // light-sleep until it instead of a full extra boot.
    const time_t now = time(nullptr);
    const long ahead = static_cast<long>(plannedWake(now) - now);
    if (ahead > 0 && ahead <= 45) {
      Serial.printf("[clock] light sleep %ld s\n", ahead);
      Serial.flush();
      esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(ahead) * 1000000ULL + 300000ULL);
      esp_light_sleep_start();
    }
    show(PrayerPage::Main, true, false);
    alertIfDue();
  } else {
    interactive();
  }
  goToSleep();
}

void loop() {}
