#pragma once
#include <Arduino.h>

namespace wifiscan {

struct Network {
  char ssid[33];
  int8_t rssi;
  uint8_t channel;
  char bssid[18];
  char auth[16];
};

void begin();
// Scans 2.4/5 GHz networks into out[]. Returns the count.
uint8_t scan(Network* out, uint8_t max);

}  // namespace wifiscan
