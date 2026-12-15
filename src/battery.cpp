#include "battery.h"

#include <Wire.h>

#include "board.h"

namespace battery {

namespace {

constexpr uint8_t CMD_VOLTAGE = 0x08;
constexpr uint8_t CMD_SOC = 0x2C;

bool gaugePresent = false;
uint16_t cachedMv = 0;
uint8_t cachedPct = 0;
uint32_t lastPoll = 0;
uint8_t failCount = 0;

bool readWord(uint8_t cmd, uint16_t& out) {
  Wire.beginTransmission(BATT_I2C_ADDR);
  Wire.write(cmd);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)BATT_I2C_ADDR, (uint8_t)2) != 2) return false;
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  out = (uint16_t)lo | ((uint16_t)hi << 8);
  return true;
}

void refresh() {
  uint16_t mv = 0;
  if (readWord(CMD_VOLTAGE, mv) && mv >= 2500 && mv <= 4500) {
    cachedMv = mv;
    gaugePresent = true;
    failCount = 0;
  } else {
    // Do not hammer a missing gauge: I2C timeouts would stall the UI.
    if (failCount < 255) ++failCount;
    if (failCount >= 3) {
      gaugePresent = false;
      cachedMv = 0;
    }
  }

  uint16_t soc = 0;
  if (gaugePresent && readWord(CMD_SOC, soc) && soc <= 100) {
    cachedPct = (uint8_t)soc;
  } else if (cachedMv > 0) {
    // Rough fallback from voltage.
    int pct = (int)((int32_t)cachedMv - 3300) * 100 / (4200 - 3300);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    cachedPct = (uint8_t)pct;
  } else {
    cachedPct = 0;
  }
}

}  // namespace

void begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  refresh();
  lastPoll = millis();
}

bool present() {
  uint32_t interval = gaugePresent ? 2000 : 10000;
  if (millis() - lastPoll > interval) {
    lastPoll = millis();
    refresh();
  }
  return gaugePresent;
}

uint16_t millivolts() {
  present();
  return cachedMv;
}

uint8_t percent() {
  present();
  return cachedPct;
}

}  // namespace battery
