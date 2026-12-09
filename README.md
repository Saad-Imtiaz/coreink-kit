# CoreInkKit

A reusable Arduino library and example apps for the **M5Stack Core Ink**
(ESP32 + 200x200 e-paper + RTC + battery).

The board switches itself **fully off** between updates and the e-paper keeps
the image, so every app wakes, updates, redraws only if something changed, and
powers off again. See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Examples (planned)
| Example | What it does |
|---|---|
| PrayerClock | Offline prayer times, sun-arc UI, Hijri date, moon phase, pre-prayer alerts |
| DoorSign | Free / In a meeting / Focus sign, set with the scroll wheel |
| NotifyTicker | Shows a short feed from your own JSON endpoint or MQTT |
| BleGadget | Push text/QR/images from a phone over Bluetooth LE |

## Status
- [x] `src/astro`: prayer times (7 methods, Hanafi/Standard Asr, high-latitude rules),
      tabular Hijri date, moon phase/age/new and full moon. Host-tested.
- [x] `src/core`: power/wake, RTC clock + time zones, e-paper push with frame CRC, QR Wi-Fi provisioning
- [x] PrayerClock: on-device menu, forbidden times, wake-only-on-change schedule (~18 wakes/day)
- [ ] DoorSign, NotifyTicker, BleGadget

## Build
Arduino IDE 2:
1. Board package: add `https://static-cdn.m5stack.com/resource/arduino/package_m5stack_index.json`
   under File > Preferences > Additional boards manager URLs, then install **M5Stack** in the Boards Manager.
2. Libraries: install **M5Unified** and **M5GFX** from the Library Manager.
3. Put this folder in `~/Arduino/libraries/CoreInkKit` (a symlink works).
4. Board: **M5CoreInk**, Partition Scheme: **Minimal SPIFFS**, Port: `/dev/ttyACM1`, then open File > Examples > CoreInkKit.

Host tests for the maths (no board needed): `make test`
Linux: your user must be in the `dialout` group to flash the board.
