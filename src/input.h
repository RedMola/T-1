#pragma once
#include <Arduino.h>

namespace input {

enum Event : uint8_t {
  NONE = 0,
  ENC_KEY_SHORT,
  ENC_KEY_LONG,
  USER_KEY_SHORT,
  USER_KEY_LONG,
};

void begin();
void poll();                // call often from loop()
int takeEncoderSteps();     // detents since last call (positive = clockwise)
Event takeEvent();

}  // namespace input
