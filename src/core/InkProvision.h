// InkProvision: give the Core Ink your Wi-Fi with Espressif's provisioning app.
//
// The e-paper shows a QR code. Scan it with "ESP SoftAP Provisioning" (Android /
// iOS, by Espressif): the phone joins the board's temporary PROV_INK_xxxx
// network, you pick your home network and type its password. The credentials
// are encrypted (security 1, with a one-time proof-of-possession code shown on
// screen). The board then joins your network once to check them, and the caller
// decides what to do while online. (Bluetooth provisioning does not fit in the
// ESP32's IRAM next to Wi-Fi and the rest of this app.)
#pragma once

#include <M5Unified.h>

namespace cik {

enum class ProvisionResult { Connected, Cancelled, TimedOut, Failed };

// On Connected, Wi-Fi is up and ssid/pass hold the network (stored by the caller).
// Wheel press cancels.
ProvisionResult provisionWifi(M5Canvas& canvas, char* ssid, size_t ssidLen, char* pass,
                              size_t passLen, uint32_t timeoutMs = 300000);

}  // namespace cik
