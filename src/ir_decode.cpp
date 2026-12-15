#include "ir_decode.h"

namespace ir_decode {

Result decode(const uint32_t* gaps, uint8_t count) {
  Result result;
  if (gaps == nullptr || count < 34) return result;

  int8_t leader = -1;
  bool samsungHeader = false;

  for (uint8_t i = 0; i + 33 < count; ++i) {
    if (gaps[i] >= 11000 && gaps[i] <= 16000) {
      leader = (int8_t)i;
      samsungHeader = false;
      break;
    }
    if (gaps[i] >= 7500 && gaps[i] <= 10500) {
      leader = (int8_t)i;
      samsungHeader = true;
      break;
    }
  }
  if (leader < 0) return result;

  uint32_t data = 0;
  for (uint8_t i = 0; i < 32; ++i) {
    uint8_t idx = (uint8_t)(leader + 1 + i);
    if (idx >= count) break;
    uint32_t d = gaps[idx];
    if (d >= 1500 && d <= 3300) data |= (1UL << i);
  }

  uint8_t b0 = (uint8_t)(data & 0xFF);
  uint8_t b1 = (uint8_t)((data >> 8) & 0xFF);
  uint8_t b2 = (uint8_t)((data >> 16) & 0xFF);
  uint8_t b3 = (uint8_t)((data >> 24) & 0xFF);

  if (data == 0) return result;

  if (samsungHeader) {
    if (b1 != b0 || b3 != (uint8_t)~b2) return result;
    // Flipper stores the low 8-bit address and command only.
    result.protocol = SAMSUNG32;
    result.address = b0;
    result.command = b2;
    return result;
  }

  if (b1 == (uint8_t)~b0 && b3 == (uint8_t)~b2) {
    result.protocol = NEC;
    result.address = b0;
    result.command = b2;
    return result;
  }

  result.protocol = NECEXT;
  result.address = (uint16_t)((uint16_t)b0 | ((uint16_t)b1 << 8));
  result.command = (uint16_t)((uint16_t)b2 | ((uint16_t)b3 << 8));
  return result;
}

}  // namespace ir_decode
