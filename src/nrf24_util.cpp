#include "nrf24_util.h"

namespace nrf24_util {

uint16_t channelToMHz(uint8_t channel) {
  if (channel > 125) channel = 125;
  return (uint16_t)(2400 + channel);
}

uint8_t encodeAddress(uint64_t address, uint8_t width, uint8_t* out, uint8_t outSize) {
  if (out == nullptr) return 0;
  if (width < 2) width = 2;
  if (width > 5) width = 5;
  if (width > outSize) width = outSize;

  for (uint8_t i = 0; i < width; ++i) {
    out[i] = (uint8_t)((address >> (8 * i)) & 0xFF);
  }
  return width;
}

uint8_t hitsToLevel(uint8_t hits, uint8_t samples) {
  if (samples == 0) return 0;
  uint16_t level = (uint16_t)hits * 100 / samples;
  return (uint8_t)(level > 100 ? 100 : level);
}

}  // namespace nrf24_util
