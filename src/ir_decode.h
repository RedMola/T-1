#pragma once
#include <stdint.h>

// Decodes NEC, NECext and Samsung32 frames from IR edge gaps.
// Plain C++ so it can be tested on a PC.

namespace ir_decode {

enum Protocol : uint8_t { NONE = 0, NEC, NECEXT, SAMSUNG32 };

struct Result {
  Protocol protocol = NONE;
  uint16_t address = 0;
  uint16_t command = 0;
};

// gaps[i] is the time between two falling edges (mark + following space), in
// microseconds. The first entry is usually a long idle gap.
Result decode(const uint32_t* gaps, uint8_t count);

}  // namespace ir_decode
