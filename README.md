# CoreInkKit: an e-paper prayer clock for the M5Stack Core Ink

An Arduino library and a ready-to-flash prayer clock for the
[M5Stack Core Ink](https://docs.m5stack.com/en/core/coreink) (ESP32, 200x200 e-paper,
real-time clock, 390 mAh battery).

The clock works out the prayer times, sunrise and sunset, the Hijri date and the moon
phase **on the board itself**. It needs no internet after the first setup. It wakes up
only when something on the screen changes (about 18 times a day), then switches itself
fully off. The e-paper keeps the picture while it's off, so the estimate is
**6 to 12 months on one charge** (not measured yet).

<p align="center">
  <img src="docs/images/main.png" width="260" alt="Main screen: Hijri and Gregorian date, sun path from sunrise to sunset, moon phase, next prayer Asr at 14:41, and today's times">
  <img src="docs/images/forbidden-zawal.png" width="260" alt="Zawal: no prayer until 12:00">
  <img src="docs/images/ending-soon.png" width="260" alt="Ending soon: Dhuhr time is ending, Asr at 14:41">
</p>

## Features

- **Prayer times for any place on Earth**: 7 calculation methods (MWL, ISNA, Egypt,
  Umm al-Qura, Karachi, Tehran, Jafari), Asr Shafi'i or Hanafi, per-prayer minute
  offsets, and a rule for high latitudes, where Fajr and Isha angles never happen in summer.
- **Times without prayer**: after sunrise, zawal before Dhuhr, and before sunset. The
  screen turns black and says until when. The lengths can be changed, or the feature turned off.
- **Ending soon**: 10 minutes before a prayer's time ends, the screen shows what comes next.
- **Beep** when each prayer starts.
- **Hijri date** that changes at Maghrib, with a −2 to +2 day adjustment for your local moon sighting.
- **Moon**: phase drawn to scale, % lit, age, next full and new moon.
- **Sun path**: a half-ellipse from sunrise to sunset, with the sun's position now.
- **Wi-Fi only when you ask for it**: set up once by scanning a QR code; after that it's
  used only for a time sync or settings from the menu.
- **27 city presets** (Pakistan, the Gulf, Turkey, Egypt, South and Southeast Asia,
  Europe, North America, Australia), or any coordinates and time zone. Daylight saving is automatic.
- **Settings menu on the device**, driven by the wheel.

## Screens

Roll the wheel to change pages. The main page is always the one left on screen while the
clock sleeps.

| Main | Timetable | Moon | Info |
|:---:|:---:|:---:|:---:|
| <img src="docs/images/main.png" width="190"> | <img src="docs/images/timetable.png" width="190"> | <img src="docs/images/moon.png" width="190"> | <img src="docs/images/info.png" width="190"> |
| Now and next | Today and tomorrow, plus the day's times without prayer | Phase, Hijri date, next full and new moon | Location, method, Wi-Fi, last sync, battery |

The block in the middle of the main page changes with the time of day:

| Prayer time | Ending soon | No prayer (sunrise) | No prayer (zawal) | Night |
|:---:|:---:|:---:|:---:|:---:|
| <img src="docs/images/main.png" width="150"> | <img src="docs/images/ending-soon.png" width="150"> | <img src="docs/images/forbidden-sunrise.png" width="150"> | <img src="docs/images/forbidden-zawal.png" width="150"> | <img src="docs/images/night.png" width="150"> |

There are no countdowns on purpose. A countdown would need the board to wake every
minute; "Asr at 14:41" stays true until the next wake-up.

## What you need

- An [M5Stack Core Ink](https://docs.m5stack.com/en/core/coreink)
- A USB-C cable
- [Arduino IDE 2](https://www.arduino.cc/en/software)
- A phone with Espressif's free **ESP SoftAP Provisioning** app (Android or iPhone), for Wi-Fi setup

## Install and flash

1. **Board package.** In Arduino IDE open **File > Preferences** and add this to
   *Additional boards manager URLs*:
   `https://static-cdn.m5stack.com/resource/arduino/package_m5stack_index.json`.
   Then open **Tools > Board > Boards Manager**, search for **M5Stack** and install it.
2. **Libraries.** In **Tools > Manage Libraries**, install **M5Unified** and **M5GFX**.
3. **This library.** Download this repository (**Code > Download ZIP**), then
   **Sketch > Include Library > Add .ZIP Library**. Or clone it into your
   `Arduino/libraries` folder:
   ```sh
   git clone https://github.com/Saad-Imtiaz/coreink-kit.git ~/Arduino/libraries/CoreInkKit
   ```
4. **Open the sketch**: **File > Examples > CoreInkKit > PrayerClock**.
5. **Board settings**:
   - **Tools > Board**: M5CoreInk
   - **Tools > Partition Scheme**: **Minimal SPIFFS (1.9MB APP with OTA)** (the default scheme is too small)
   - **Tools > Port**: the Core Ink's port (on Linux usually `/dev/ttyACM0` or `/dev/ttyACM1`)
6. Click **Upload**.

On Linux your user must be in the `dialout` group to upload:
`sudo usermod -aG dialout $USER`, then log out and in again. All the command-line steps
(including `arduino-cli`) are in [SETUP-COMMANDS.txt](SETUP-COMMANDS.txt).

## First start: connect to Wi-Fi with a QR code

The clock only needs Wi-Fi once, to set its clock.

1. After flashing, the screen shows **Connect to Wi-Fi** with a QR code and a name like
   `PROV_INK_744B`.
2. Open the **ESP SoftAP Provisioning** app and scan the QR code.
3. The app lists the networks the clock can see. Pick yours and enter the password.
4. The clock connects, sets its time from the internet, saves the network, switches
   Wi-Fi off and starts. Default location: **Islamabad**.

The QR code carries a new random 8-digit code each time, so only someone who can see the
screen can set it up. Pressing the wheel cancels, and setup gives up after 5 minutes.

## Buttons

| Control | While off | While awake | In the menu |
|---|---|---|---|
| Power button (left side) | Switches it on | — | — |
| Wheel press (right side) | Wakes it (on USB only) | Opens the menu | Changes or chooses the item |
| Wheel up / down | — | Previous / next page | Moves, or changes a value |
| Top button | — | Back to the main page | Closes the menu |

After 15 seconds without a press, it puts the main page back and switches off.

## The settings menu

Press the wheel to open the menu.

| Menu | Settings |
|:---:|:---:|
| <img src="docs/images/menu.png" width="220"> | <img src="docs/images/menu-edit.png" width="220"> |

| Item | What it does |
|---|---|
| Asr | Shafi'i (standard) or Hanafi |
| Method | Calculation method |
| City | 27 presets; sets coordinates and time zone |
| Hijri date | −2 to +2 days, to match the local moon sighting |
| Forbidden times | Show or hide the times without prayer |
| Prayer beep | On or off |
| 24-hour clock | 15:21 or 3:21 |
| Sync time now | Joins the saved Wi-Fi once and sets the clock |
| Set up Wi-Fi | Shows the QR code again |
| Phone settings | A web page for your own coordinates, time zone and per-prayer minute offsets, protected by a PIN shown on screen |
| Forget Wi-Fi | Deletes the saved network (asks to confirm) |
| Reset all | Back to factory settings (asks to confirm) |

## Battery

The board is **off** between wake-ups. Only the clock chip runs, and it switches the board on at
the next planned time. It wakes:

- when a prayer starts (with a beep)
- 10 minutes before a prayer's time ends
- at the start and end of each time without prayer
- at midnight, for the new date, and at least every 4 hours as a safety net

That's about 18 wake-ups a day, and it skips the screen refresh when nothing changed.

| Per day | Estimate |
|---|---|
| ~15 screen updates × 2.5 s × 40 mA | 0.42 mAh |
| ~3 wake-ups with nothing to redraw | 0.1 mAh |
| Switched off (5–20 µA) | 0.1–0.5 mAh |
| **Total** | **≈ 0.8–1.3 mAh** |

On the 390 mAh battery that's 250–400 days on paper, or **6–12 months** realistically,
because the battery also loses charge on its own. Each look with the wheel costs about 0.17 mAh,
and a Wi-Fi sync about 0.2 mAh. These are estimates; measure with a USB power meter.

Prayer times aren't downloaded: they're calculated from the date and your coordinates in
under a millisecond. The clock chip drifts only seconds a day, so a sync every few months
is enough.

> On USB the board can't switch fully off; it uses deep sleep instead, so battery
> behaviour is only real when unplugged.

## For developers

```
src/astro/     prayer times, Hijri calendar, moon (plain C++, tested on a PC)
src/prayer/    schedule (when to wake), settings, menu, phone settings page, screens
src/core/      Core Ink system: power and wake, RTC clock, time zones, QR Wi-Fi
               provisioning, e-paper refresh, text that always fits the screen
examples/      PrayerClock sketch
test/host/     PC tests: make test
tools/         epd_shot.py: screenshots of the e-paper over USB
docs/          ARCHITECTURE.md, guide.html, images
```

- `make test` checks the calculations against published timetables, and simulates a full
  day of wake-ups.
- Serial commands (115200 baud, while awake): `time <unix-epoch>`, `page <0-3>`, `times`,
  `menu`, `wifi`, `sleep`, plus layout tests: `uitest` draws over 10,000 screens (all cities, a full day,
  a year, 12 h and 24 h) and reports any text that leaves the screen;
  `shot <epoch> <page>` and `menushot <item> <mode>` capture a screen, for example
  `tools/epd_shot.py /dev/ttyACM1 shot- "shot 1796955000 0"`.
- How it all fits together: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). There's also a
  full illustrated guide with diagrams in [docs/guide.html](docs/guide.html).

## Roadmap

- Door and desk sign (free / in a meeting), set with the wheel
- Notification ticker from your own endpoint
- Bluetooth gadget: push text or QR codes from a phone
- Crescent visibility on the 29th evening

## License

MIT, see [LICENSE](LICENSE).
