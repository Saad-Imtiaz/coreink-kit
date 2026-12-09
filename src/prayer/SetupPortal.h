// SetupPortal: a Wi-Fi hotspot + web page to change city, time zone, method,
// Wi-Fi credentials and the clock (taken from the phone's time).
#pragma once

#include "ClockSettings.h"

namespace cik {

enum class PortalResult { Saved, Cancelled, TimedOut };

// Blocks until the form is saved, the wheel is pressed, or `timeoutMs` passes
// without any web request. Draws its own instructions on the e-paper.
PortalResult runSetupPortal(ClockSettings& s, M5Canvas& canvas, uint32_t timeoutMs = 300000);

}  // namespace cik
