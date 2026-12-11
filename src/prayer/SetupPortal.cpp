#include "SetupPortal.h"

#include "PrayerUI.h"
#include "../core/InkText.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_sntp.h>

namespace cik {
namespace {

String esc(const char* s) {
  String o;
  for (; *s; ++s) {
    switch (*s) {
      case '&': o += F("&amp;"); break;
      case '<': o += F("&lt;"); break;
      case '>': o += F("&gt;"); break;
      case '"': o += F("&quot;"); break;
      case '\'': o += F("&#39;"); break;
      default: o += *s;
    }
  }
  return o;
}

String jsStr(const char* s) {  // for embedding in a JS string literal
  String o = "\"";
  for (; *s; ++s) {
    if (*s == '"' || *s == '\\') o += '\\';
    if (*s == '<') { o += "\\u003c"; continue; }
    o += *s;
  }
  return o + "\"";
}

String option(int value, int selected, const char* label) {
  return String("<option value=\"") + value + "\"" + (value == selected ? " selected" : "") +
         ">" + esc(label) + "</option>";
}

String buildPage(const ClockSettings& s, const String& ssidOptions, bool needPin) {
  String h;
  h.reserve(9000);
  h += F("<!DOCTYPE html><html><head><meta charset=utf-8>"
         "<meta name=viewport content='width=device-width,initial-scale=1'>"
         "<title>Prayer Clock setup</title><style>"
         "body{font-family:system-ui,sans-serif;max-width:30rem;margin:1rem auto;padding:0 1rem;color:#111}"
         "h1{font-size:1.3rem}fieldset{border:1px solid #ccc;border-radius:8px;margin:1rem 0}"
         "label{display:block;margin:.6rem 0 .2rem;font-weight:600}"
         "input,select{width:100%;padding:.5rem;font-size:1rem;box-sizing:border-box}"
         ".row{display:flex;gap:.5rem}.row>div{flex:1}small{color:#555}"
         "button{width:100%;padding:.8rem;font-size:1.1rem;margin:1rem 0;background:#111;color:#fff;border:0;border-radius:8px}"
         "</style></head><body><h1>Prayer Clock setup</h1><form method=post action=/save id=f>");

  // Location
  h += F("<fieldset><legend>Location</legend><label>City preset</label><select id=preset>"
         "<option value=-1>Choose a city to fill in the fields...</option>");
  for (int i = 0; i < kCityCount; ++i) h += option(i, -2, kCities[i].name);
  h += F("</select><label>Name shown on screen</label><input name=city maxlength=31 value=\"");
  h += esc(s.city);
  h += F("\"><div class=row><div><label>Latitude</label><input name=lat type=number step=any min=-90 max=90 value=\"");
  h += String(s.lat, 4);
  h += F("\"></div><div><label>Longitude</label><input name=lon type=number step=any min=-180 max=180 value=\"");
  h += String(s.lon, 4);
  h += F("\"></div></div><small>Any place works: copy coordinates from a map app.</small></fieldset>");

  // Time zone
  h += F("<fieldset><legend>Time zone</legend><select id=tzsel>");
  int tzSel = -1;
  for (int i = 0; i < kTimezoneCount; ++i)
    if (strcmp(kTimezones[i].posix, s.tz) == 0) tzSel = i;
  for (int i = 0; i < kTimezoneCount; ++i) h += option(i, tzSel, kTimezones[i].label);
  h += option(-1, tzSel, "Custom (POSIX TZ string below)");
  h += F("</select><label>TZ string</label><input name=tz id=tz maxlength=63 value=\"");
  h += esc(s.tz);
  h += F("\"><small>Handles daylight saving automatically, e.g. <code>CET-1CEST,M3.5.0,M10.5.0/3</code></small></fieldset>");

  // Calculation
  h += F("<fieldset><legend>Prayer calculation</legend><label>Method</label><select name=method id=method>");
  for (int i = 0; i <= static_cast<int>(CalcMethod::Jafari); ++i) h += option(i, s.method, methodName(i));
  h += F("</select><label>Asr</label><select name=asr id=asr>");
  h += option(0, s.asr, "Standard (Shafi'i, Maliki, Hanbali)");
  h += option(1, s.asr, "Hanafi");
  h += F("</select><label>Hijri date adjustment</label><select name=hadj>");
  for (int i = -2; i <= 2; ++i) {
    char l[16];
    snprintf(l, sizeof l, "%+d day%s", i, (i == 1 || i == -1) ? "" : "s");
    h += option(i, s.hijriAdjust, i == 0 ? "None" : l);
  }
  h += F("</select><small>Match the moon-sighting announcement where you live.</small>"
         "<label>Minute offsets (Fajr, Sunrise, Dhuhr, Asr, Maghrib, Isha)</label><div class=row>");
  const int offIdx[] = {Fajr, Sunrise, Dhuhr, Asr, Maghrib, Isha};
  for (int i : offIdx) {
    h += "<div><input name=o";
    h += i;
    h += " type=number min=-30 max=30 value=\"";
    h += s.offsetMin[i];
    h += "\"></div>";
  }
  h += F("</div><small>To match your local mosque timetable.</small>"
         "<label><input type=checkbox name=buzzer value=1 style='width:auto'");
  if (s.buzzer) h += " checked";
  h += F("> Beep when a prayer time starts</label>"
         "<label><input type=checkbox name=h24 value=1 style='width:auto'");
  if (s.use24h) h += " checked";
  h += F("> 24-hour clock</label></fieldset>");

  // Wi-Fi
  h += F("<fieldset><legend>Wi-Fi (optional)</legend><small>Only used once a day to correct the clock. "
         "Without it, the clock is set from this phone when you save.</small>"
         "<label>Network</label><input name=ssid list=ssids maxlength=32 value=\"");
  h += esc(s.wifiSsid);
  h += F("\"><datalist id=ssids>");
  h += ssidOptions;
  h += F("</datalist><label>Password</label><input name=pass type=password maxlength=64 placeholder=\"");
  h += s.wifiPass[0] ? F("(unchanged)") : F("");
  h += F("\"></fieldset><input type=hidden name=now id=now>");
  if (needPin)
    h += F("<fieldset><legend>Confirm</legend><label>PIN shown on the clock</label>"
           "<input name=pin inputmode=numeric maxlength=4 required autocomplete=off></fieldset>");
  h += F("<button>Save and restart</button></form><script>");

  // City presets for the dropdown.
  h += "const C=[";
  for (int i = 0; i < kCityCount; ++i) {
    const CityPreset& c = kCities[i];
    h += "[" + jsStr(c.name) + "," + String(c.lat, 4) + "," + String(c.lon, 4) + "," + jsStr(c.tz) +
         "," + c.method + "," + c.asr + "],";
  }
  h += "];const T=[";
  for (int i = 0; i < kTimezoneCount; ++i) h += jsStr(kTimezones[i].posix) + ",";
  h += F("];const q=n=>document.querySelector(n);"
         "q('#preset').onchange=e=>{const c=C[e.target.value];if(!c)return;"
         "q('[name=city]').value=c[0];q('[name=lat]').value=c[1];q('[name=lon]').value=c[2];"
         "q('#tz').value=c[3];q('#tzsel').value=T.indexOf(c[3]);q('#method').value=c[4];q('#asr').value=c[5];};"
         "q('#tzsel').onchange=e=>{if(e.target.value>=0)q('#tz').value=T[e.target.value];};"
         "q('#f').onsubmit=()=>{q('#now').value=Math.floor(Date.now()/1000);};"
         "</script></body></html>");
  return h;
}

void copyArg(WebServer& srv, const char* name, char* dst, size_t n) {
  if (!srv.hasArg(name)) return;
  String v = srv.arg(name);
  v.trim();
  strncpy(dst, v.c_str(), n - 1);
  dst[n - 1] = 0;
}

void drawHotspotScreen(M5Canvas& c, const char* ssid, const char* pass) {
  const FontList small = {&fonts::Font2, &fonts::Font0};
  c.fillScreen(TFT_WHITE);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
  c.setTextDatum(top_center);
  fitText(c, "Setup (hotspot)", 100, 2, 196, &fonts::FreeSansBold9pt7b);
  char wifiQr[96];
  snprintf(wifiQr, sizeof wifiQr, "WIFI:T:WPA;S:%s;P:%s;;", ssid, pass);
  c.qrcode(wifiQr, 45, 22, 110, 3);
  fitText(c, "Scan to join, or Wi-Fi:", 100, 134, 196, small);
  fitText(c, ssid, 100, 150, 196, small);
  fitText(c, String("password ") + pass, 100, 166, 196, small);
  fitText(c, "open 192.168.4.1  /  wheel: cancel", 100, 186, 196, &fonts::Font0);
}

void drawLanScreen(M5Canvas& c, const String& url, const char* pin) {
  const FontList small = {&fonts::Font2, &fonts::Font0};
  c.fillScreen(TFT_WHITE);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
  c.setTextDatum(top_center);
  fitText(c, "Settings", 100, 2, 196, &fonts::FreeSansBold9pt7b);
  c.qrcode(url.c_str(), 50, 22, 100, 3);
  fitText(c, url, 100, 126, 196, small);
  fitText(c, "or http://prayerclock.local", 100, 142, 196, small);
  fitText(c, String("PIN ") + pin, 100, 158, 196, {&fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b});
  fitText(c, "Press the wheel to cancel", 100, 190, 196, &fonts::Font0);
}

bool joinHomeWifi(const ClockSettings& s, uint32_t timeoutMs) {
  if (!s.wifiSsid[0]) return false;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(s.wifiSsid, s.wifiPass);
  const uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(50);
  return WiFi.status() == WL_CONNECTED;
}

}  // namespace

PortalResult runSetupPortal(ClockSettings& s, M5Canvas& canvas, uint32_t timeoutMs) {
  // Home Wi-Fi first: the settings page is served on your network and protected
  // by a PIN shown on the screen. Without Wi-Fi (first setup, wrong password,
  // out of range) the clock opens its own WPA2 hotspot instead.
  drawMessage(canvas, "Settings", "Connecting to", s.wifiSsid[0] ? s.wifiSsid : "hotspot...");
  pushFrame(canvas, false);

  const bool lan = joinHomeWifi(s, 12000);
  char secret[9];
  String ssidOptions;
  IPAddress ip;
  DNSServer dns;

  if (lan) {
    snprintf(secret, sizeof secret, "%04lu", static_cast<unsigned long>(esp_random() % 10000UL));
    ip = WiFi.localIP();
    MDNS.begin("prayerclock");
    MDNS.addService("http", "tcp", 80);
    configTime(0, 0, "pool.ntp.org", "time.google.com");  // fix the clock while we're online
    const String url = String("http://") + ip.toString() + "/";
    Serial.printf("[cik] settings on home Wi-Fi: %s  PIN %s\n", url.c_str(), secret);
    drawLanScreen(canvas, url, secret);
  } else {
    snprintf(secret, sizeof secret, "%08lu", static_cast<unsigned long>(esp_random() % 100000000UL));
    const char* apName = "PrayerClock-Setup";
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    const int found = WiFi.scanNetworks();
    for (int i = 0; i < found && i < 20; ++i) {
      String n = WiFi.SSID(i);
      if (n.length()) ssidOptions += "<option value=\"" + esc(n.c_str()) + "\">";
    }
    WiFi.scanDelete();
    WiFi.softAP(apName, secret);
    delay(100);
    ip = WiFi.softAPIP();
    dns.start(53, "*", ip);
    Serial.printf("[cik] hotspot %s (pw %s), open http://%s\n", apName, secret,
                  ip.toString().c_str());
    drawHotspotScreen(canvas, apName, secret);
  }
  pushFrame(canvas, true);

  WebServer srv(80);
  PortalResult result = PortalResult::TimedOut;
  bool done = false, ntpDone = !lan;
  uint32_t lastActivity = millis();

  srv.on("/", HTTP_GET, [&] {
    lastActivity = millis();
    srv.send(200, "text/html", buildPage(s, ssidOptions, lan));
  });
  srv.on("/save", HTTP_POST, [&] {
    lastActivity = millis();
    if (lan && srv.arg("pin") != secret) {
      srv.send(403, "text/html",
               F("<!DOCTYPE html><meta name=viewport content='width=device-width'>"
                 "<body style='font-family:sans-serif;padding:2rem'><h2>Wrong PIN</h2>"
                 "Go back and enter the PIN shown on the clock.</body>"));
      return;
    }
    copyArg(srv, "city", s.city, sizeof s.city);
    copyArg(srv, "tz", s.tz, sizeof s.tz);
    copyArg(srv, "ssid", s.wifiSsid, sizeof s.wifiSsid);
    if (srv.arg("pass").length()) copyArg(srv, "pass", s.wifiPass, sizeof s.wifiPass);
    if (!s.wifiSsid[0]) s.wifiPass[0] = 0;
    const double lat = srv.arg("lat").toDouble(), lon = srv.arg("lon").toDouble();
    if (lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180) {
      s.lat = lat;
      s.lon = lon;
    }
    s.method = constrain(srv.arg("method").toInt(), 0, static_cast<int>(CalcMethod::Jafari));
    s.asr = constrain(srv.arg("asr").toInt(), 0, 1);
    s.hijriAdjust = constrain(srv.arg("hadj").toInt(), -2, 2);
    for (int i = 0; i < PrayerCount; ++i) {
      String k = String("o") + i;
      if (srv.hasArg(k)) s.offsetMin[i] = constrain(srv.arg(k).toInt(), -30, 30);
    }
    s.buzzer = srv.hasArg("buzzer");
    s.use24h = srv.hasArg("h24");
    saveSettings(s);

    const long long now = atoll(srv.arg("now").c_str());
    // Phone time when we have nothing better (hotspot, or NTP not done yet).
    if (!ntpDone && now > 1735689600LL) clockSetUtc(static_cast<time_t>(now));

    srv.send(200, "text/html",
             F("<!DOCTYPE html><meta name=viewport content='width=device-width'>"
               "<body style='font-family:sans-serif;padding:2rem'><h2>Saved.</h2>"
               "The clock restarts now.</body>"));
    result = PortalResult::Saved;
    done = true;
  });
  srv.onNotFound([&] {  // send every other URL to the form (captive portal in hotspot mode)
    srv.sendHeader("Location", String("http://") + ip.toString() + "/", true);
    srv.send(302, "text/plain", "");
  });
  srv.begin();

  while (!done) {
    if (!lan) dns.processNextRequest();
    srv.handleClient();
    if (!ntpDone && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && clockValid()) {
      clockSetUtc(time(nullptr));
      ntpDone = true;
      Serial.println("[cik] ntp: synced during setup");
    }
    M5.update();
    if (M5.BtnB.wasClicked()) {
      result = PortalResult::Cancelled;
      break;
    }
    if (millis() - lastActivity > timeoutMs) break;
    delay(2);
  }
  delay(500);  // let the last response leave
  srv.stop();
  if (lan) MDNS.end();
  else dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  return result;
}

}  // namespace cik
