#pragma once
#include <Arduino.h>

// Battery gauge: TI BQ27220 on the shared I2C bus (address 0x55).

namespace battery {

void begin();
bool present();
uint16_t millivolts();  // 0 when the gauge does not answer
uint8_t percent();      // 0..100

}  // namespace battery
