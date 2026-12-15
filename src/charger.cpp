#include "charger.h"

#include <Wire.h>

#include "board.h"

namespace charger {

namespace {

bool readReg(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(CHARGER_I2C_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)CHARGER_I2C_ADDR, (uint8_t)1) != 1) return false;
  value = Wire.read();
  return true;
}

}  // namespace

bool present() {
  uint8_t v = 0;
  return readReg(0x0C, v);
}

String statusText() {
  uint8_t charge = 0;
  uint8_t vbus = 0;
  if (!readReg(0x0C, charge) || !readReg(0x0B, vbus)) return "not found";

  uint8_t vbusStat = (vbus >> 5) & 0x07;
  uint8_t chrgStat = (charge >> 3) & 0x03;
  bool hasInput = (vbusStat != 0);

  if (!hasInput) return "no input";
  if (chrgStat == 1) return "pre-charge";
  if (chrgStat == 2) return "charging";
  if (chrgStat == 3) return "done";
  return "not charging";
}

}  // namespace charger
