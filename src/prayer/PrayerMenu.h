// PrayerMenu: the on-device settings menu, driven by the wheel.
//
//   roll up / down   move (or change the value while editing)
//   press            toggle, start/stop editing a value, or run an action
//   top button       leave the menu
#pragma once

#include "ClockSettings.h"

namespace cik {

enum class MenuAction {
  None,           // user left the menu
  SyncTime,       // connect to the saved Wi-Fi once and set the clock
  SetupWifi,      // provisioning QR code
  PhoneSettings,  // web page for coordinates, time zone, offsets
  ForgetWifi,
  ResetAll,
};

// Edits `s` in place and sets `changed` when a setting was modified.
MenuAction runMenu(ClockSettings& s, M5Canvas& canvas, bool& changed, uint32_t idleMs = 20000);

// Draws the menu as it looks with item `sel` selected, without waiting for buttons.
// For layout tests: `editing` shows the "< value >" form, `confirm` the confirm prompt.
void drawMenuPreview(M5Canvas& canvas, const ClockSettings& s, int sel, bool editing, bool confirm);
int menuItemCount();

}  // namespace cik
