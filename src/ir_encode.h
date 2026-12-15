#pragma once
#include <stdint.h>

// Converts a Flipper .ir "parsed" signal into raw mark/space timings.
// The timing order matches the Flipper infrared encoders so that files made
// by the Flipper Infrared app can be sent by this firmware.
// Plain C++ so it can be tested on a PC.

namespace ir_encode {

struct Result {
  uint32_t frequency;  // carrier in Hz
  uint16_t count;      // number of durations written to out[]
};

// protocol: NEC, NECext, NEC42, NEC42ext, Samsung32, RC5, RC6, SIRC, SIRC15,
// SIRC20, Kaseikyo, RCA, Pioneer (case-insensitive).
// out[0] is always a mark duration. Returns false for an unknown protocol.
bool encode(const char* protocol, uint32_t address, uint32_t command, uint16_t* out, uint16_t maxOut,
            Result& result);

}  // namespace ir_encode
