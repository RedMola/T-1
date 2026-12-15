#pragma once
#include <Arduino.h>

namespace settings {

constexpr uint8_t AUTO_OFF_COUNT = 5;
constexpr uint16_t AUTO_OFF_SECONDS[AUTO_OFF_COUNT] = {0, 30, 60, 120, 300};

struct Data {
  uint8_t brightness;  // 10..100 percent
  uint8_t bandIdx;     // 0..2
  uint8_t ledMode;     // 0 off, 1 battery, 2 rainbow, 3 white
  uint8_t sound;       // 0 off, 1 menu beep
  uint8_t autoOff;     // index into AUTO_OFF_SECONDS (0 = never)
};

extern Data data;

void begin();
void save();

}  // namespace settings
