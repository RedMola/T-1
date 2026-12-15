#include "ir.h"

#include "board.h"
#include "ir_decode.h"

namespace ir {

namespace {

constexpr uint8_t LEDC_CHANNEL = 6;
constexpr uint8_t EDGE_MAX = 40;
constexpr uint16_t RAW_MAX = 512;
constexpr uint32_t RAW_QUIET_US = 250000UL;

volatile uint32_t edges[EDGE_MAX];
volatile uint8_t edgeCount = 0;
volatile uint32_t lastEdgeUs = 0;
volatile bool learnActive = false;

volatile uint16_t rawDurations[RAW_MAX];
volatile uint16_t rawCount = 0;
volatile uint32_t rawLastUs = 0;
volatile uint32_t rawQuietUs = 0;
volatile bool rawActive = false;
volatile bool rawArmed = false;
volatile bool rawLevel = true;

bool haveLearned = false;

bool carrierReady = false;

void carrierOn() { ledcWrite(LEDC_CHANNEL, 80); }  // about 31 percent duty
void carrierOff() { ledcWrite(LEDC_CHANNEL, 0); }

void mark(uint16_t us) {
  carrierOn();
  delayMicroseconds(us);
  carrierOff();
}

void space(uint16_t us) { delayMicroseconds(us); }

void IRAM_ATTR onIrEdge() {
  uint32_t now = micros();
  uint32_t delta = now - lastEdgeUs;
  lastEdgeUs = now;

  if (delta > 20000) {
    // Long gap: start a new frame with this gap as the first entry.
    edgeCount = 0;
  }
  if (edgeCount < EDGE_MAX) {
    edges[edgeCount] = delta;
    ++edgeCount;
  }
}

// Records every edge: mark = LOW on the receiver output, space = HIGH.
// The first duration is a mark.
void IRAM_ATTR onIrRawEdge() {
  uint32_t now = micros();
  bool newLevel = !rawLevel;
  rawLevel = newLevel;
  if (!rawActive) return;

  if (rawArmed) {
    if (!newLevel) {  // falling edge starts a mark
      rawCount = 0;
      rawArmed = false;
      rawLastUs = now;
      rawQuietUs = now;
    }
    return;
  }

  uint32_t delta = now - rawLastUs;
  rawLastUs = now;
  rawQuietUs = now;
  if (rawCount < RAW_MAX) {
    rawDurations[rawCount++] = (uint16_t)(delta > 65000UL ? 65000UL : delta);
  }
}

}  // namespace

void begin() {
  pinMode(PIN_IR_TX, OUTPUT);
  digitalWrite(PIN_IR_TX, LOW);
  ledcSetup(LEDC_CHANNEL, 38000, 8);
  ledcAttachPin(PIN_IR_TX, LEDC_CHANNEL);
  ledcWrite(LEDC_CHANNEL, 0);
  carrierReady = true;

  pinMode(PIN_IR_RX, INPUT_PULLUP);
}

void sendNec(uint8_t address, uint8_t command) {
  if (!carrierReady) begin();

  uint32_t data = (uint32_t)address | ((uint32_t)(uint8_t)~address << 8) |
                  ((uint32_t)command << 16) | ((uint32_t)(uint8_t)~command << 24);

  mark(9000);
  space(4500);
  for (uint8_t i = 0; i < 32; ++i) {
    mark(560);
    space((data >> i) & 1 ? 1690 : 560);
  }
  mark(560);
  space(40000);
}

void sendNecExt(uint16_t address, uint16_t command) {
  if (!carrierReady) begin();

  uint32_t data = ((uint32_t)address & 0xFFFF) | ((uint32_t)command << 16);

  mark(9000);
  space(4500);
  for (uint8_t i = 0; i < 32; ++i) {
    mark(560);
    space((data >> i) & 1 ? 1690 : 560);
  }
  mark(560);
  space(40000);
}

void sendSamsung(uint8_t address, uint8_t command) {
  if (!carrierReady) begin();

  uint32_t data = (uint32_t)address | ((uint32_t)address << 8) | ((uint32_t)command << 16) |
                  ((uint32_t)(uint8_t)~command << 24);

  mark(4500);
  space(4500);
  for (uint8_t i = 0; i < 32; ++i) {
    mark(550);
    space((data >> i) & 1 ? 1650 : 550);
  }
  mark(550);
  space(40000);
}

void sendRaw(uint32_t frequencyHz, const uint16_t* durations, uint16_t count) {
  if (!carrierReady) begin();
  if (durations == nullptr || count == 0) return;
  if (frequencyHz < 20000 || frequencyHz > 60000) frequencyHz = 38000;

  ledcDetachPin(PIN_IR_TX);
  ledcSetup(LEDC_CHANNEL, frequencyHz, 8);
  ledcAttachPin(PIN_IR_TX, LEDC_CHANNEL);

  bool mark = true;
  for (uint16_t i = 0; i < count; ++i) {
    if (mark) {
      carrierOn();
    } else {
      carrierOff();
    }
    delayMicroseconds(durations[i]);
    mark = !mark;
  }
  carrierOff();

  ledcDetachPin(PIN_IR_TX);
  ledcSetup(LEDC_CHANNEL, 38000, 8);
  ledcAttachPin(PIN_IR_TX, LEDC_CHANNEL);
}

void sendLearned(const Learned& code) {
  switch (code.protocol) {
    case PROTO_NEC:
      sendNec((uint8_t)code.address, (uint8_t)code.command);
      break;
    case PROTO_NECEXT:
      sendNecExt(code.address, code.command);
      break;
    case PROTO_SAMSUNG32:
      sendSamsung((uint8_t)code.address, (uint8_t)code.command);
      break;
    default:
      break;
  }
}

void startLearn() {
  detachInterrupt(digitalPinToInterrupt(PIN_IR_RX));
  rawActive = false;
  noInterrupts();
  edgeCount = 0;
  lastEdgeUs = micros();
  haveLearned = false;
  learnActive = true;
  interrupts();
  attachInterrupt(digitalPinToInterrupt(PIN_IR_RX), onIrEdge, FALLING);
}

void stopLearn() {
  detachInterrupt(digitalPinToInterrupt(PIN_IR_RX));
  learnActive = false;
  rawActive = false;
}

void startRawLearn() {
  detachInterrupt(digitalPinToInterrupt(PIN_IR_RX));
  learnActive = false;
  noInterrupts();
  rawCount = 0;
  rawLevel = digitalRead(PIN_IR_RX);
  rawLastUs = micros();
  rawQuietUs = rawLastUs;
  rawArmed = true;
  rawActive = true;
  interrupts();
  attachInterrupt(digitalPinToInterrupt(PIN_IR_RX), onIrRawEdge, CHANGE);
}

void stopRawLearn() { stopLearn(); }

bool takeRawLearn(uint16_t* out, uint16_t max, uint16_t& count) {
  count = 0;
  if (out == nullptr || max == 0) return false;

  noInterrupts();
  uint16_t n = rawCount;
  uint32_t quiet = rawQuietUs;
  bool active = rawActive;
  if (active && !rawArmed && n >= 4 && (micros() - quiet) > RAW_QUIET_US) {
    if (n > max) n = max;
    for (uint16_t i = 0; i < n; ++i) out[i] = rawDurations[i];
    rawCount = 0;
    rawArmed = true;
  } else {
    n = 0;
  }
  interrupts();

  count = n;
  return n > 0;
}

bool takeLearned(Learned& out) {
  uint32_t buf[EDGE_MAX];
  uint8_t count;

  noInterrupts();
  count = edgeCount;
  for (uint8_t i = 0; i < count; ++i) buf[i] = edges[i];
  haveLearned = false;
  interrupts();

  ir_decode::Result r = ir_decode::decode(buf, count);
  if (r.protocol == ir_decode::NEC) {
    out.protocol = PROTO_NEC;
  } else if (r.protocol == ir_decode::NECEXT) {
    out.protocol = PROTO_NECEXT;
  } else if (r.protocol == ir_decode::SAMSUNG32) {
    out.protocol = PROTO_SAMSUNG32;
  } else {
    return false;
  }

  out.address = r.address;
  out.command = r.command;
  return true;
}

}  // namespace ir
