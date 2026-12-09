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
- Credentials, BSSID and channel cached in NVS, plus an optional static IP: connects in
  about 300 ms instead of 2–3 s.
- NTP sync at most once a day (the BM8563 drifts by seconds per day, not minutes).
- Hard timeout (for example 8 s). On failure, show cached data with a small "offline" mark
  and retry later with back-off. Never stay awake waiting.
- Use TLS sparingly. It costs RAM (no PSRAM on this board) and about 1 s of handshake. Prefer
  one small endpoint you control (see Notification Ticker).

### Display rules
- 200x200 at 1 bit is 5 KB, so render everything into an off-screen `M5Canvas`, then push it once.
- Hash the frame (CRC32, 4 bytes in NVS). If unchanged, don't refresh.
- After a cold power-on the panel controller has lost its previous-frame RAM, so a
  partial refresh can leave artifacts. Default to a **full (quality) refresh** after
  a cold boot. Use fast/partial refresh only within one awake session (menus, wheel
  scrolling). Force a full refresh every N partials to clear ghosting.
- Fonts: M5GFX/U8g2 bitmap fonts. There's **no Arabic shaping** on the device, so
  Arabic words (prayer names, month names) are pre-rendered on the PC into 1-bit
  bitmaps (`tools/glyphs.py` with a font such as Amiri) and stored in flash.

### Configuration
Nothing is hard-coded. First boot (or holding the top button at power-on) opens a
setup portal (Wi-Fi AP + captive web page) to set Wi-Fi, location, time zone (POSIX
TZ string, which handles DST), and app options. Everything is stored in NVS.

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
- **Wake schedule** (this is where the battery is saved):
  `nextWake = min(next :00/:30 tick, nextPrayer − 15 min, nextPrayer − 5 min, nextPrayer, Maghrib)`
  - Normally it wakes every 30 min, which is enough for an e-paper clock showing "Asr in 1 h 40 min".
  - At −15 and −5 min it shows "Asr in 15 min", "Dhuhr has ended".
  - At 0 it shows "Asr — now" and plays a short buzzer pattern. The buzzer can't play an
    azan; real audio would need an I2S amp + speaker on the HAT header and much more power.
  - About 55 wake-ups a day at about 1.5 s each, which is roughly 1–2 mAh a day. On paper
    that's months on 390 mAh; measure it before quoting a figure.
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
  │        in 1 h 40 min         │  big countdown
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
