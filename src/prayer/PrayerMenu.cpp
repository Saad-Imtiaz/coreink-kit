#include "PrayerMenu.h"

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
  constexpr int kRowH = 16, kTitleH = 20, kRows = (200 - kTitleH) / kRowH;
  c.fillScreen(TFT_WHITE);
  c.fillRect(0, 0, 200, kTitleH - 2, TFT_BLACK);
  c.setTextColor(TFT_WHITE, TFT_BLACK);
  c.setFont(&fonts::Font2);
  c.setTextDatum(top_left);
  c.drawString("Settings", 4, 1);
  c.setTextDatum(top_right);
  c.drawString(confirm >= 0 ? "press again" : editing ? "roll to change" : "top btn: exit", 197, 1);

  for (int r = 0; r < kRows && top + r < kItemCount; ++r) {
    const int i = top + r, y = kTitleH + r * kRowH;
    const bool on = i == sel;
    if (on) c.fillRect(0, y, 200, kRowH, TFT_BLACK);
    c.setTextColor(on ? TFT_WHITE : TFT_BLACK, on ? TFT_BLACK : TFT_WHITE);
    c.setTextDatum(top_left);
    c.drawString(i == confirm ? "Sure? press again" : kLabels[i], 4, y);
    c.setTextDatum(top_right);
    String v = valueOf(s, i, cityIdx);
    if (on && editing) v = "< " + v + " >";
    c.drawString(v, 197, y);
  }
  // scroll hint
  if (top > 0) c.fillTriangle(100, kTitleH, 96, kTitleH + 4, 104, kTitleH + 4, TFT_BLACK);
  if (top + kRows < kItemCount) c.fillTriangle(100, 199, 96, 195, 104, 195, TFT_BLACK);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
}

}  // namespace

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
