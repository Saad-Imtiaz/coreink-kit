#include "InkProvision.h"

#include <WiFi.h>
#include <network_provisioning/manager.h>
#include <network_provisioning/scheme_softap.h>
#include <esp_random.h>

#include "InkSystem.h"
#include "InkText.h"

namespace cik {
namespace {

volatile bool gCredFail = false;
volatile bool gGotIp = false;

void onProvEvent(arduino_event_t* e) {
  switch (e->event_id) {
    case ARDUINO_EVENT_PROV_CRED_RECV: Serial.println("[prov] credentials received"); break;
    case ARDUINO_EVENT_PROV_CRED_FAIL: gCredFail = true; break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: gGotIp = true; break;
    default: break;
  }
}

void drawQr(M5Canvas& c, const char* payload, const char* name, const char* pop) {
  c.fillScreen(TFT_WHITE);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
  c.setTextDatum(top_center);
  fitText(c, "Connect to Wi-Fi", 100, 1, 196, &fonts::FreeSansBold9pt7b);
  c.qrcode(payload, 42, 20, 116, 4);
  fitText(c, "Scan with the app", 100, 138, 196, {&fonts::Font2, &fonts::Font0});
  fitText(c, "\"ESP SoftAP Provisioning\"", 100, 154, 196, {&fonts::Font2, &fonts::Font0});
  fitText(c, String(name) + "   code " + pop, 100, 174, 196, &fonts::Font0);
  fitText(c, "Press the wheel to cancel", 100, 188, 196, &fonts::Font0);
}

}  // namespace

ProvisionResult provisionWifi(M5Canvas& canvas, char* ssid, size_t ssidLen, char* pass,
                              size_t passLen, uint32_t timeoutMs) {
  char pop[9], name[16];
  snprintf(pop, sizeof pop, "%08lu", static_cast<unsigned long>(esp_random() % 100000000UL));
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(name, sizeof name, "PROV_INK_%02X%02X", mac[4], mac[5]);  // app lists "PROV_" names

  char payload[128];
  snprintf(payload, sizeof payload,
           "{\"ver\":\"v1\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"softap\"}", name, pop);
  drawQr(canvas, payload, name, pop);
  pushFrame(canvas, true);

  gCredFail = gGotIp = false;
  const auto evt = WiFi.onEvent(onProvEvent);
  // The IDF manager is called directly with only the SoftAP scheme: the Arduino WiFiProv
  // wrapper also links the BLE stack, which does not fit in IRAM next to this sketch.
  WiFi.mode(WIFI_AP_STA);
  network_prov_mgr_config_t cfg = {};
  cfg.scheme = network_prov_scheme_softap;
  cfg.scheme_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE;
  cfg.app_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE;
  bool started = network_prov_mgr_init(cfg) == ESP_OK;
  network_prov_mgr_reset_wifi_provisioning();  // always offer setup when asked
  started = started && network_prov_mgr_start_provisioning(NETWORK_PROV_SECURITY_1, pop, name,
                                                           nullptr) == ESP_OK;
  if (!started) {
    Serial.println("[prov] could not start provisioning");
    network_prov_mgr_deinit();
    WiFi.removeEvent(evt);
    WiFi.mode(WIFI_OFF);
    return ProvisionResult::TimedOut;
  }
  Serial.printf("[prov] waiting for the app: %s, code %s\n", name, pop);

  ProvisionResult r = ProvisionResult::TimedOut;
  const uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    M5.update();
    if (gGotIp) {
      r = ProvisionResult::Connected;
      break;
    }
    if (gCredFail) {  // wrong password or network not found: the app shows it; keep waiting
      Serial.println("[prov] the board could not join that network, try again in the app");
      gCredFail = false;
    }
    if (M5.BtnB.wasClicked()) {
      r = ProvisionResult::Cancelled;
      break;
    }
    delay(20);
  }

  if (r == ProvisionResult::Connected) {
    strncpy(ssid, WiFi.SSID().c_str(), ssidLen - 1);
    ssid[ssidLen - 1] = 0;
    strncpy(pass, WiFi.psk().c_str(), passLen - 1);
    pass[passLen - 1] = 0;
    Serial.printf("[prov] connected to %s\n", ssid);
    delay(1500);  // let the app receive the success status
    network_prov_mgr_deinit();
  } else {
    network_prov_mgr_stop_provisioning();
    network_prov_mgr_deinit();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  WiFi.removeEvent(evt);
  return r;
}

}  // namespace cik
