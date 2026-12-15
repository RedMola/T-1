#include "ble_scan.h"

#include <BLEDevice.h>

namespace ble_scan {

namespace {

Device* gOut = nullptr;
uint8_t gMax = 0;
uint8_t gCount = 0;

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    if (gOut == nullptr || gCount >= gMax) return;

    String address = String(device.getAddress().toString().c_str());
    for (uint8_t i = 0; i < gCount; ++i) {
      if (address.equalsIgnoreCase(gOut[i].address)) {
        if (device.getRSSI() > gOut[i].rssi) gOut[i].rssi = device.getRSSI();
        if (gOut[i].name[0] == 0 && device.haveName()) {
          strncpy(gOut[i].name, device.getName().c_str(), sizeof(gOut[i].name) - 1);
        }
        return;
      }
    }

    Device& d = gOut[gCount];
    memset(&d, 0, sizeof(d));
    strncpy(d.address, address.c_str(), sizeof(d.address) - 1);
    if (device.haveName()) {
      strncpy(d.name, device.getName().c_str(), sizeof(d.name) - 1);
    }
    d.rssi = (int8_t)device.getRSSI();
    ++gCount;
  }
};

}  // namespace

uint8_t scan(Device* out, uint8_t max, uint32_t seconds) {
  if (out == nullptr || max == 0) return 0;

  gOut = out;
  gMax = max;
  gCount = 0;

  BLEDevice::init("T-Embed");
  BLEScan* scanner = BLEDevice::getScan();
  scanner->setAdvertisedDeviceCallbacks(new ScanCallbacks(), false);
  scanner->setActiveScan(true);
  scanner->setInterval(100);
  scanner->setWindow(80);
  scanner->start(seconds, false);
  scanner->clearResults();
  BLEDevice::deinit(true);

  gOut = nullptr;
  return gCount;
}

}  // namespace ble_scan
