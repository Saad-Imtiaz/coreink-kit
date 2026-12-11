# CoreInkKit architecture

A reusable Arduino library for the M5Stack Core Ink (ESP32-PICO-D4, 200x200 1-bit
e-paper, BM8563 RTC, 390 mAh LiPo), plus example apps built on it.

## 1. The one idea that matters: the board is off most of the time

The Core Ink has a power-hold latch. The ESP32 can switch the whole board **off**
and let the BM8563 RTC alarm switch it back on. While it's off, the e-paper still
shows the last image. Every app on this board should follow the same cycle:

```
RTC alarm / PWR button
        │
        ▼
  boot (~300 ms) ──► read RTC, load state from NVS
        │
        ▼
  app.update()  ──► Wi-Fi only if data is actually stale
        │
        ▼
  app.render() into a 200x200 canvas
        │
        ├── frame identical to last time? ── skip the refresh (saves ~1.5 s + flicker)
        ▼
  push to e-paper
        │
        ▼
  save state, set RTC alarm = app.nextWake(), power OFF
```

Rough numbers (estimates, to be measured on the real board):
- awake without Wi-Fi: about 1–2 s at about 40–60 mA
- awake with Wi-Fi: +1–4 s at about 100–150 mA; about 0.3–0.5 s with the fast-connect tricks below
- off: a few µA

So **number of wake-ups × time awake** sets battery life. Wi-Fi is the most
expensive part, and the refresh comes next.

### Power rules
- On battery: `M5.Power.timerSleep(seconds)` (RTC alarm + power off).
- On USB the board can't switch off, so fall back to `esp_deep_sleep` with the
  same timer. The Runner handles this, so apps never see the difference.
- Only the **PWR button** and the **RTC** can switch the board on. The scroll
  wheel and the top button work only while it's awake. (Verify on hardware.)
- RTC RAM doesn't survive a full power-off: state goes into **NVS** (`Preferences`).
  Write only when something changed, to limit flash wear.

### Wi-Fi rules
- **Wi-Fi is off in normal use.** Prayer times, Hijri date and moon are computed on the
  device, so there's nothing to download (not even a monthly table). The BM8563 RTC
  keeps the time; it drifts a few seconds a day, so a sync every few months is enough.
- Wi-Fi is used only for: first setup, "Set up Wi-Fi", "Sync time now" and "Phone settings"
  in the menu. Each of these has a hard timeout and turns the radio off afterwards.
- Setup uses **Espressif provisioning** (SoftAP scheme, security 1 with an 8-digit
  proof-of-possession code). The screen shows a QR code; scan it with Espressif's
  "ESP SoftAP Provisioning" app, pick your network, done. The IDF manager is called
  directly (not the Arduino `WiFiProv` wrapper), because the wrapper also links the BLE
  stack and that overflows IRAM.
- Credentials, BSSID and channel are cached in NVS for a fast reconnect.

### Display rules
- 200x200 at 1 bit is 5 KB, so render everything into an off-screen `M5Canvas`, then push it once.
- Hash the frame (CRC32, 4 bytes in NVS). If unchanged, don't refresh.
- After a cold power-on the panel controller has lost its previous-frame RAM, so a
  partial refresh can leave artifacts. Default to a **full (quality) refresh** after
  a cold boot. Use fast/partial refresh only within one awake session (menus, wheel
  scrolling). Force a full refresh every N partials to clear ghosting.
- **Nothing may leave the 200x200 screen.** All text goes through `fitText()`
  (`src/core/InkText`): it measures the string, steps down to a smaller font if it is
  too wide for its space, trims with ".." as a last resort, and checks the real inked
  rows against the top and bottom edges. The serial command `uitest` renders every page
  and menu row for all city presets, a whole day in 10-minute steps, a year of dates,
  in 12 h and 24 h, and reports any string that was trimmed or crosses an edge.
  `shot <epoch> <page>` and `menushot <item> <mode>` dump a frame as a 1-bit image.
- Fonts: M5GFX/U8g2 bitmap fonts. There's **no Arabic shaping** on the device, so
  Arabic words (prayer names, month names) are pre-rendered on the PC into 1-bit
  bitmaps (`tools/glyphs.py` with a font such as Amiri) and stored in flash.

### Configuration
Everything is stored in NVS (namespace `cik-prayer`). Most settings are on the device
menu (press the wheel): Asr Shafi'i/Hanafi, method, city, Hijri ±days, forbidden times,
beep, 24 h, sync, Wi-Fi setup, forget Wi-Fi, reset all. "Phone settings" opens a web
page for custom coordinates, time zone and per-prayer offsets.

## 2. Library layers

```
examples/  DoorSign  BleGadget  NotifyTicker  PrayerClock     <- apps (small)
              │          │           │             │
src/ui/     widgets: status bar, icons, sun arc, moon disc, big clock, Arabic glyphs
src/core/   Runner · App · Power · Screen · Net · Clock · Store · Input · Buzzer
src/astro/  PrayerTimes · Lunar          <- pure C++, tested on the PC
```

The app interface is a draft. It will be finalised once `core/` compiles against M5Unified:

```cpp
class App {
 public:
  virtual void setup(Context&) {}                       // once per boot
  virtual void update(Context&, WakeReason) = 0;        // refresh data/state
  virtual void render(M5Canvas&, Context&) = 0;         // draw the frame
  virtual void onInput(Context&, Input) {}              // wheel/buttons while awake
  virtual time_t nextWake(Context&) = 0;                // when to switch back on
  virtual bool stayAwake(Context&) { return false; }    // interactive mode
};
```

`Runner` owns the boot → update → render → hash check → refresh → sleep cycle, so
an app is typically 100–200 lines.

## 3. The example apps

### PrayerClock (the main example)
- **All calculations are offline** (`src/astro`): prayer times by method (MWL, ISNA,
  Egypt, Umm al-Qura, Karachi, Tehran, Jafari), Asr Standard/Hanafi, a high-latitude
  rule (needed in NL/DE/UK summers, when Isha at 17–18° doesn't occur), and per-prayer
  minute offsets to match the local mosque. It needs no API and no Wi-Fi, apart from the daily NTP sync.
- **Hijri date**: tabular calendar plus a user `±days` adjustment, because real months follow
  local crescent sighting. The date advances at Maghrib, not midnight.
- **Moon**: illumination, waxing/waning, age, next new and full moon. Next step: crescent
  visibility on the 29th evening (Yallop/Odeh criterion). It needs the moon's altitude
  and topocentric position at sunset, which builds on the same code.
- **Wake schedule** (this is where the battery is saved). The day is cut into segments,
  and the board wakes only when the screen content changes:
  Isha (from yesterday) → 10 min "ending soon" → Fajr → **forbidden** at sunrise (+15 min)
  → no prayer → **forbidden** zawal (Dhuhr −10 min) → Dhuhr → ending soon → Asr → ending
  soon → **forbidden** sunset (−15 min) → Maghrib → ending soon → Isha, plus local midnight
  (date change) and at most 4 h between wakes. That's about **18 wakes a day** (Islamabad,
  December), about 15 of which refresh the screen. A buzzer beep plays when a prayer starts.
  - There are no countdowns on the screen, because a countdown would need a wake every minute.
    It shows "Asr at 15:21" instead.
  - The BM8563 timer counts seconds up to 255 s, then whole minutes, so long sleeps are cut
    short by up to a minute (`rtcSleepSeconds`). A wait of 45 s or less is done in light sleep.
- **Battery estimate** (to be measured): about 15 refreshes × 2.5 s × 40 mA ≈ 0.42 mAh,
  plus non-refresh boots ≈ 0.1 mAh, plus off current (5–20 µA) ≈ 0.1–0.5 mAh, so about
  **0.8–1.3 mAh a day**. On 390 mAh that's 250–400 days in theory, and **6–12 months**
  realistically (LiPo self-discharge). Each time you look at it with the wheel costs about 0.17 mAh, and a
  Wi-Fi sync about 0.2 mAh.
- **UI (200x200)**:
  ```
  ┌──────────────────────────────┐
  │ 12 Jumada II 1448   Wed 9 Dec│  Hijri + Gregorian
  │        .  ☀  .               │
  │     .           .            │  half-ellipse sun path:
  │   F──S────D────A────M──I     │  sunrise → sunset, sun dot at "now",
  │ ─────────horizon──────────   │  prayer ticks along the arc
  │     ◐  moon, 42%, 6d         │  moon disc drawn as a phase, below the horizon
  │  NEXT  Asr  14:12            │
  │  Dhuhr time now, since 12:00 │  status line (no countdown)
  │ F 06:41 D 12:28 M 16:31 I 18:│  compact full-day table
  └──────────────────────────────┘
  ```
  The wheel scrolls to tomorrow, the full table and the moon details. It goes back to sleep after 20 s.

### DoorSign / DeskSign
- Press PWR to switch on, scroll the wheel through statuses (Free / In a meeting /
  Focus / Back at 14:00 / custom), press to confirm. It renders and switches off, and the sign
  stays visible for free.
- Optional: an RTC wake every 10–15 min to pull status from a calendar or Home Assistant
  (via the same aggregator endpoint as the ticker), so it changes automatically.

### NotifyTicker
- The device polls **one small JSON endpoint** you control. It doesn't talk to GitHub,
  Gmail etc. directly, which avoids heavy TLS, OAuth and big responses on a board without PSRAM.
- The aggregator can be a small Python service (the LattePanda is ideal), a
  Cloudflare Worker, or Home Assistant. It returns at most about 1 KB with a version/etag. If the
  version hasn't changed: no redraw, straight back to sleep.
- Alternative: MQTT with retained messages (wake, connect, read retained, sleep).
- Wake interval 10–15 min, configurable. Buzzer for "priority" items.

### BleGadget
- NimBLE-Arduino (much smaller than Bluedroid) with the Nordic UART service.
- A one-page Web Bluetooth app (in `tools/`) lets a phone or laptop push text, a QR code,
  or a 200x200 1-bit image.
- BLE needs the radio on, so: PWR on → advertise for 60 s window → receive →
  render → off. Not "always connected".

## 4. Tooling
- **Arduino IDE 2** only. Standard Arduino library layout: the repo folder goes in
  (or is linked into) `~/Arduino/libraries/CoreInkKit`, and every example appears under
  File > Examples > CoreInkKit. Board: *M5CoreInk* from the M5Stack board package.
  Libraries: M5Unified and M5GFX from the Library Manager.
- `make test` builds and runs `test/host` with g++: astro maths now, scheduler
  logic next. No board needed.
- CI later: GitHub Actions running the host tests + `arduino-cli compile` for every example
  (the same build engine the IDE uses).

## 5. Build order
1. ~~astro: prayer times, Hijri, moon~~ (done, host-tested)
2. core: Power + Screen + Store + Runner. Get "hello" to wake every minute on battery.
3. PrayerClock example (it uses all of core except BLE)
4. DoorSign (input + no network)
5. NotifyTicker + aggregator script
6. BleGadget + Web Bluetooth page
7. Crescent visibility, setup portal polish, power measurements in README
