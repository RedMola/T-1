#pragma once
#include <stddef.h>
#include <stdint.h>

// Flipper Zero file format parsing. Plain C++ so it can be tested on a PC.
// No Arduino or SD dependencies here.

namespace flipper_format {

constexpr uint16_t MAX_PULSES = 3000;

struct SubResult {
  uint32_t freqHz;
  uint16_t count;
  char protocol[16];
  char preset[40];
  uint8_t customLen;
  uint8_t customData[64];
  bool truncated;
};

struct IrResult {
  char name[32];
  char type[12];
  char protocol[16];
  uint32_t address;
  uint32_t command;
  uint32_t frequency;
  uint16_t count;
};

// Parses a whole .sub file. Returns nullptr on success, else an error text.
const char* parseSub(const char* text, uint16_t* pulses, uint16_t maxPulses, SubResult& out);

// Builds a Flipper SubGhz RAW .sub file (mark/space pulses starting with a
// mark). Use RAW_Data lines of at most 512 values. Returns the text length,
// or 0 when count is 0 or the output buffer is too small.
size_t formatRawSub(uint32_t freqHz, const uint16_t* pulses, uint16_t count, char* out,
                    size_t outSize);

// Number of "name:" entries in a .ir file.
uint8_t countIrSignals(const char* text, uint8_t max);

// Fills names[i] with the signal names of a .ir file.
uint8_t listIrSignals(const char* text, char names[][32], uint8_t max);

// Parses signal number index from a .ir file.
const char* parseIr(const char* text, uint8_t index, uint16_t* durations, uint16_t maxDurations,
                    IrResult& out);

}  // namespace flipper_format
