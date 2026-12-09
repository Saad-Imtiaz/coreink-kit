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
- [ ] `src/core`: runner, power, screen, network, storage
- [ ] examples

## Build
```bash
make test                         # host tests, no board needed
pio run -e prayerclock -t upload  # once examples land
```
Linux: your user must be in the `dialout` group to flash the board.
