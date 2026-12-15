#pragma once
#include <stdint.h>

// PN532 I2C frame encoding and decoding. Plain C++ so it can be tested on a PC.

namespace pn532_frame {

// Builds 00 00 FF LEN LCS D4 cmd params... DCS 00.
// Returns the frame length, or 0 when the buffer is too small.
uint8_t build(uint8_t command, const uint8_t* params, uint8_t paramLen, uint8_t* out,
              uint8_t outSize);

// Parses a response frame. out[] receives the payload after the 0xD5 byte, so
// out[0] is the response command. Returns false when the frame is not valid.
bool parse(const uint8_t* raw, uint8_t rawLen, uint8_t* out, uint8_t outSize, uint8_t& outLen);

}  // namespace pn532_frame
