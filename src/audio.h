#pragma once
#include <Arduino.h>

// Speaker (MAX98357A, I2S) and microphone (SPM1423HM4H, PDM).

namespace audio {

void begin();
void beep(uint16_t frequencyHz, uint16_t ms);

// Microphone peak level 0..100 from one read.
uint8_t micLevel();

}  // namespace audio
