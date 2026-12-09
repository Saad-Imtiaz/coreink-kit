// PrayerClock: offline prayer times on the M5Stack Core Ink.
//
// The board is switched off almost all the time. It wakes on a schedule
// (every 30 min, every 10 min close to a prayer, 15 and 5 min before, at the
// prayer itself), redraws, and switches off again. The e-paper keeps the image.
//
// Controls (while awake):
//   PWR button     wake it up (on battery)
//   wheel up/down  pages: main, timetable, moon, info
//   wheel press    back to the main page; hold 2 s for the settings page
//   top button     sync the clock over Wi-Fi now
//   (on USB the board can't switch off; a wheel press wakes it instead)
//
// Default location: Islamabad (Karachi method, Hanafi Asr, Pakistan time).
// Change city, coordinates, time zone and method on the setup page.

#include <M5Unified.h>
#include <CoreInkKit.h>

using namespace cik;

static M5Canvas canvas(&M5.Display);
static ClockSettings settings;
static ClockState state;
static bool clockOk = false;

static constexpr uint32_t kIdleMs = 30000;  // interactive mode times out after this

static void buildModel(PrayerModel& m) {
  m.now = time(nullptr);
  m.clockOk = clockOk;
  m.settings = &settings;
  const Location loc = locationFrom(settings);
  const PrayerConfig pc = prayerConfigFrom(settings);
  const LocalDate d = localDate(m.now), dy = addDays(d, -1), dt = addDays(d, 1);
  const PrayerDay yesterday = computePrayerTimes(dy.year, dy.month, dy.day, loc, pc);
  m.today = computePrayerTimes(d.year, d.month, d.day, loc, pc);
  m.tomorrow = computePrayerTimes(dt.year, dt.month, dt.day, loc, pc);
  m.status = prayerStatus(m.now, yesterday, m.today, m.tomorrow);
  // The Islamic day begins at Maghrib.
  const LocalDate hd = (m.today.valid[Maghrib] && m.now >= m.today.t[Maghrib]) ? dt : d;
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

// Beep once when a prayer time has just started (within 2 min).
static void alertIfDue() {
  if (!settings.buzzer || !clockOk) return;
  PrayerModel m;
  buildModel(m);
  const PrayerStatus& st = m.status;
  if (st.phase == PrayerPhase::Now && m.now - st.current.at < 120 &&
      state.lastAlert != st.current.at) {
    Serial.printf("[clock] alert: %s\n", prayerName(st.current.prayer));
    beepPattern(3);
    state.lastAlert = st.current.at;
  }
}

static bool syncTimeIfDue(bool force = false) {
  if (!settings.wifiSsid[0]) return false;
  const time_t now = time(nullptr);
  const bool due = force || !clockOk || now - state.lastSync > 24 * 3600;
  const bool backoff = !force && clockOk && now - state.lastSyncTry < 3600;  // failed recently
  if (!due || backoff) return false;
  state.lastSyncTry = clockOk ? now : 0;
  if (ntpSync(settings.wifiSsid, settings.wifiPass, state.wifi)) {
    clockOk = true;
    state.lastSync = state.lastSyncTry = time(nullptr);
    return true;
  }
  return false;
}

static void goToSleep() {
  if (!clockOk) {  // nothing to schedule without a clock: off until the PWR button
    saveState(state);
    Serial.println("[clock] clock not set, powering off");
    M5.Power.powerOff();
    sleepFor(3600);  // on USB powerOff returns; check again in an hour
  }
  PrayerModel m;
  buildModel(m);
  const time_t now = time(nullptr);
  const time_t wake = nextWake(now, m.status, utcOffsetAt(now), localMidnightAfter(now));
  saveState(state);
  struct tm nt, wt;
  localtime_r(&m.status.next.at, &nt);
  localtime_r(&wake, &wt);
  Serial.printf("[clock] next: %s at %02d:%02d:%02d, wake at %02d:%02d:%02d\n",
                prayerName(m.status.next.prayer), nt.tm_hour, nt.tm_min, nt.tm_sec, wt.tm_hour,
                wt.tm_min, wt.tm_sec);
  sleepFor(static_cast<long>(wake - now));
}

static void openSetup() {
  if (runSetupPortal(settings, canvas) == PortalResult::Saved) {
    drawMessage(canvas, "Saved", "Restarting...", nullptr);
    pushFrame(canvas, true);
    ESP.restart();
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

// Serial commands (115200 baud), handy from a PC while the clock is awake:
//   time <unix-epoch>   set the clock (UTC), e.g. from: date +%s
//   page <0-3>          show a page
//   times               print today's times
//   setup               open the setup page
//   sleep               go to sleep now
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
    } else if (cmd == "setup") {
      openSetup();
      return 0;
    } else if (cmd == "sleep") {
      return -2;
    } else if (cmd.length()) {
      Serial.println("[clock] commands: time <epoch>, page <0-3>, times, setup, sleep");
    }
  }
  return -1;
}

static void interactive() {
  PrayerPage page = PrayerPage::Main;
  show(page, true, true);
  alertIfDue();
  uint32_t lastAlertCheck = millis();
  M5.BtnB.setHoldThresh(2000);
  uint32_t lastInput = millis();
  while (millis() - lastInput < kIdleMs) {
    M5.update();
    const int n = static_cast<int>(PrayerPage::Count);
    int p = static_cast<int>(page);
    bool changed = false;
    if (M5.BtnA.wasClicked()) { p = (p + n - 1) % n; changed = true; }
    if (M5.BtnC.wasClicked()) { p = (p + 1) % n; changed = true; }
    if (M5.BtnB.wasClicked()) { p = 0; changed = true; }
    if (M5.BtnEXT.wasClicked()) {  // top button: sync the clock over Wi-Fi now
      drawMessage(canvas, "Wi-Fi sync", settings.wifiSsid[0] ? settings.wifiSsid : "No Wi-Fi set",
                  settings.wifiSsid[0] ? "connecting..." : "hold wheel: setup");
      pushFrame(canvas, false);
      if (settings.wifiSsid[0]) {
        const bool ok = syncTimeIfDue(true);
        drawMessage(canvas, "Wi-Fi sync", ok ? "Clock updated" : "Failed",
                    ok ? nullptr : "check Wi-Fi in setup");
        pushFrame(canvas, false);
      }
      delay(1500);
      changed = true;
    }
    if (M5.BtnB.wasHold()) {
      openSetup();  // returns only if cancelled or timed out
      changed = true;
      p = 0;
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

void setup() {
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
  Serial.printf("\n[clock] wake: %s, settings: %s, rtc: %s, battery %d%%%s\n",
                wakeReasonName(wake), stored ? "stored" : "defaults (Islamabad)",
                clockOk ? "ok" : "not set", static_cast<int>(M5.Power.getBatteryLevel()),
                onUsbPower() ? " (USB)" : "");

  syncTimeIfDue();

  if (!clockOk) {
    // First start: the clock needs a time. The setup page takes it from the phone.
    openSetup();
  }

  if (clockOk) {
    char b[32];
    const time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S %Z", &lt);
    Serial.printf("[clock] local time %s in %s\n", b, settings.city);
  }

  if (wake == WakeReason::Timer && clockOk) {
    // A prayer moment only seconds away: wait for it awake rather than
    // risking another short sleep landing just after it.
    PrayerModel m;
    buildModel(m);
    const long ahead = static_cast<long>(m.status.next.at - m.now);
    if (ahead > 0 && ahead <= 45) {
      Serial.printf("[clock] waiting %ld s for %s\n", ahead, prayerName(m.status.next.prayer));
      delay(ahead * 1000L + 300);
    }
    show(PrayerPage::Main, true, false);
    alertIfDue();
  } else {
    interactive();
  }
  goToSleep();
}

void loop() {}
