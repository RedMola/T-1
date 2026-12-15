#pragma once
#include <Arduino.h>

// NEC / NECext / Samsung32 infrared sender (38 kHz carrier on PIN_IR_TX)
// and learner.

namespace ir {

enum Proto : uint8_t { PROTO_NONE = 0, PROTO_NEC = 1, PROTO_NECEXT = 2, PROTO_SAMSUNG32 = 3 };

struct Learned {
  Proto protocol = PROTO_NONE;
  uint16_t address = 0;
  uint16_t command = 0;
};

void begin();
void sendNec(uint8_t address, uint8_t command);
void sendNecExt(uint16_t address, uint16_t command);
void sendSamsung(uint8_t address, uint8_t command);
// Sends raw mark/space timings (microseconds, starting with a mark).
void sendRaw(uint32_t frequencyHz, const uint16_t* durations, uint16_t count);
void sendLearned(const Learned& code);

void startLearn();
void stopLearn();
// Returns true when a fresh frame (NEC, NECext or Samsung32) was decoded.
bool takeLearned(Learned& out);

// Raw learn for any IR remote. Captures mark/space durations (microseconds,
// starting with a mark) until the signal goes quiet.
void startRawLearn();
void stopRawLearn();
bool takeRawLearn(uint16_t* out, uint16_t max, uint16_t& count);

}  // namespace ir
