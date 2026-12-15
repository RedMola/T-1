#pragma once
#include <stdint.h>

// Small helpers for the nRF24 driver. Plain C++ so they can be tested on a PC.

namespace nrf24_util {

// RF channel 0..125 maps to 2400..2525 MHz.
uint16_t channelToMHz(uint8_t channel);

// nRF24 sends the address least significant byte first.
// width is 2..5 bytes. Returns the number of bytes written.
uint8_t encodeAddress(uint64_t address, uint8_t width, uint8_t* out, uint8_t outSize);

// RPD hit count to a 0..100 bar level.
uint8_t hitsToLevel(uint8_t hits, uint8_t samples);

}  // namespace nrf24_util
