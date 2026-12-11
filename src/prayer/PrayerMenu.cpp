#include "PrayerMenu.h"

#include "../core/InkText.h"

namespace cik {
namespace {

enum Item {
  kAsr, kMethod, kCity, kHijri, kForbidden, kBeep, kClock24,
  kSync, kSetupWifi, kPhone, kForgetWifi, kReset, kExit, kItemCount
};

const char* const kLabels[kItemCount] = {
    "Asr",          "Method",          "City",          "Hijri date",   "Forbidden times",
    "Prayer beep",  "24-hour clock",   "Sync time now", "Set up Wi-Fi", "Phone settings",
    "Forget Wi-Fi", "Reset all",       "Back"};

bool isEditable(int i) { return i == kMethod || i == kCity || i == kHijri; }
bool needsConfirm(int i) { return i == kForgetWifi || i == kReset; }

String valueOf(const ClockSettings& s, int i, int cityIdx) {
  switch (i) {
    case kAsr: return s.asr ? "Hanafi" : "Shafi'i";
    case kMethod: return methodName(s.method);
    case kCity: return cityIdx >= 0 ? kCities[cityIdx].name : s.city;
    case kHijri: {
      char b[8];
      snprintf(b, sizeof b, "%+d", s.hijriAdjust);
      return s.hijriAdjust ? String(b) : String("0");
    }
    case kForbidden: return s.forbidEnabled ? "Show" : "Hide";
    case kBeep: return s.buzzer ? "On" : "Off";
    case kClock24: return s.use24h ? "On" : "Off";
    case kSync: return s.wifiSsid[0] ? "" : "no Wi-Fi";
    case kSetupWifi: return s.wifiSsid[0] ? s.wifiSsid : "";
    default: return "";
  }
}

void draw(M5Canvas& c, const ClockSettings& s, int sel, int top, bool editing, int confirm,
          int cityIdx) {
  // Rows use x 0..194; a 3 px scrollbar sits at x 197..199, so nothing overlaps it.
  constexpr int kRowH = 16, kTitleH = 20, kRows = (200 - kTitleH) / kRowH, kRowW = 195;
  c.fillScreen(TFT_WHITE);
  c.fillRect(0, 0, 200, kTitleH - 2, TFT_BLACK);
  c.setTextColor(TFT_WHITE, TFT_BLACK);
  c.setTextDatum(top_left);
  const int tw = fitText(c, "Settings", 4, 1, 80, &fonts::Font2);
  c.setTextDatum(top_right);
  fitText(c, confirm >= 0 ? "press again" : editing ? "roll to change" : "top btn: exit", 197, 1,
          194 - tw - 8, {&fonts::Font2, &fonts::Font0});

  for (int r = 0; r < kRows && top + r < kItemCount; ++r) {
    const int i = top + r, y = kTitleH + r * kRowH;
    const bool on = i == sel;
    if (on) c.fillRect(0, y, kRowW, kRowH, TFT_BLACK);
    c.setTextColor(on ? TFT_WHITE : TFT_BLACK, on ? TFT_BLACK : TFT_WHITE);
    // Value on the right first; the label gets the rest of the row.
    String v = i == confirm ? String() : valueOf(s, i, cityIdx);  // the prompt gets the row
    if (on && editing && v.length()) v = "< " + v + " >";
    c.setTextDatum(top_right);
    const int vw = v.length() ? fitText(c, v, kRowW - 3, y, 120, {&fonts::Font2, &fonts::Font0}) : 0;
    c.setTextDatum(top_left);
    fitText(c, i == confirm ? "Sure? press again" : kLabels[i], 4, y, kRowW - 7 - vw - (vw ? 8 : 0),
            {&fonts::Font2, &fonts::Font0});
  }
  // Scrollbar: a thin track with a thumb showing which part of the list is visible.
  const int trackY = kTitleH, trackH = 200 - kTitleH;
  c.drawFastVLine(198, trackY, trackH, TFT_BLACK);
  const int thumbH = max(8, trackH * kRows / kItemCount);
  const int span = kItemCount - kRows;
  const int thumbY = trackY + (span > 0 ? (trackH - thumbH) * top / span : 0);
  c.fillRect(197, thumbY, 3, thumbH, TFT_BLACK);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
}

}  // namespace

void drawMenuPreview(M5Canvas& c, const ClockSettings& s, int sel, bool editing, bool confirm) {
  constexpr int kRows = (200 - 20) / 16;
  const int top = sel >= kRows ? sel - kRows + 1 : 0;
  draw(c, s, sel, top, editing, confirm ? sel : -1, findCity(s));
}

int menuItemCount() { return kItemCount; }

MenuAction runMenu(ClockSettings& s, M5Canvas& c, bool& changed, uint32_t idleMs) {
  constexpr int kRows = (200 - 20) / 16;
  int sel = 0, top = 0, confirm = -1;
  bool editing = false;
  int cityIdx = findCity(s);
  bool dirty = true;
  uint32_t last = millis();

  while (millis() - last < idleMs) {
    if (dirty) {
      if (sel < top) top = sel;
      if (sel >= top + kRows) top = sel - kRows + 1;
      draw(c, s, sel, top, editing, confirm, cityIdx);
      pushFrame(c, false);
      dirty = false;
    }
    M5.update();
    const bool up = M5.BtnA.wasClicked(), down = M5.BtnC.wasClicked();
    const bool press = M5.BtnB.wasClicked(), back = M5.BtnEXT.wasClicked();
    if (!(up || down || press || back)) {
      delay(10);
      continue;
    }
    last = millis();
    dirty = true;
    if (back) return MenuAction::None;

    if (editing && (up || down)) {
      const int d = down ? 1 : -1;
      if (sel == kMethod) {
        const int n = static_cast<int>(CalcMethod::Jafari) + 1;
        s.method = static_cast<uint8_t>((s.method + d + n) % n);
      } else if (sel == kCity) {
        cityIdx = ((cityIdx < 0 ? 0 : cityIdx) + d + kCityCount) % kCityCount;
        applyCity(s, cityIdx);
      } else if (sel == kHijri) {
        s.hijriAdjust = static_cast<int8_t>(constrain(s.hijriAdjust + d, -2, 2));
      }
      changed = true;
      continue;
    }
    if (up || down) {
      sel = (sel + (down ? 1 : -1) + kItemCount) % kItemCount;
      confirm = -1;
      continue;
    }
    // press
    if (isEditable(sel)) {
      editing = !editing;
      continue;
    }
    if (needsConfirm(sel) && confirm != sel) {
      confirm = sel;
      continue;
    }
    switch (sel) {
      case kAsr: s.asr ^= 1; changed = true; break;
      case kForbidden: s.forbidEnabled ^= 1; changed = true; break;
      case kBeep: s.buzzer ^= 1; changed = true; break;
      case kClock24: s.use24h ^= 1; changed = true; break;
      case kSync: if (s.wifiSsid[0]) return MenuAction::SyncTime; break;
      case kSetupWifi: return MenuAction::SetupWifi;
      case kPhone: return MenuAction::PhoneSettings;
      case kForgetWifi: return MenuAction::ForgetWifi;
      case kReset: return MenuAction::ResetAll;
      case kExit: return MenuAction::None;
      default: break;
    }
  }
  return MenuAction::None;
}

}  // namespace cik
