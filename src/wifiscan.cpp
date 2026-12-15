#include "wifiscan.h"

#include <WiFi.h>

namespace wifiscan {

namespace {

const char* authName(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN:
      return "open";
    case WIFI_AUTH_WEP:
      return "WEP";
    case WIFI_AUTH_WPA_PSK:
      return "WPA";
    case WIFI_AUTH_WPA2_PSK:
      return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:
      return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE:
      return "WPA2-Ent";
    case WIFI_AUTH_WPA3_PSK:
      return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:
      return "WPA2/3";
    default:
      return "other";
  }
}

}  // namespace

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(50);
}

uint8_t scan(Network* out, uint8_t max) {
  if (out == nullptr || max == 0) return 0;
  if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);

  int found = WiFi.scanNetworks(false, true);
  if (found <= 0) return 0;

  uint8_t n = (uint8_t)(found > max ? max : found);
  for (uint8_t i = 0; i < n; ++i) {
    Network& net = out[i];
    memset(&net, 0, sizeof(net));

    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) ssid = "<hidden>";
    strncpy(net.ssid, ssid.c_str(), sizeof(net.ssid) - 1);
    net.rssi = (int8_t)WiFi.RSSI(i);
    net.channel = (uint8_t)WiFi.channel(i);
    strncpy(net.bssid, WiFi.BSSIDstr(i).c_str(), sizeof(net.bssid) - 1);
    strncpy(net.auth, authName(WiFi.encryptionType(i)), sizeof(net.auth) - 1);
  }
  WiFi.scanDelete();
  return n;
}

}  // namespace wifiscan
