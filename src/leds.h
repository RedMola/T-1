#pragma once
#include <Arduino.h>

namespace leds {

void begin();
void setMode(uint8_t mode);       // 0 off, 1 battery, 2 rainbow, 3 white
uint8_t mode();
void update(uint8_t batteryPct);  // call often; it rate-limits itself

}  // namespace leds
