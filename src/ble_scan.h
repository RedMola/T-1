#pragma once
#include <Arduino.h>

// BLE scan with the ESP32-S3 radio. Scan only, no connections.

namespace ble_scan {

struct Device {
  char name[24];
  char address[18];
  int8_t rssi;
};

// Scans for the given time and fills out[]. Returns the number of devices.
uint8_t scan(Device* out, uint8_t max, uint32_t seconds);

}  // namespace ble_scan
