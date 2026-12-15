#include "input.h"

#include "board.h"

namespace input {

namespace {

const int8_t QUAD_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

volatile int32_t encRaw = 0;
volatile uint8_t encPrev = 0;
int32_t encReported = 0;
volatile uint8_t pendingEvent = NONE;

void IRAM_ATTR onEncoderEdge() {
  uint8_t cur = (uint8_t)((digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B));
  encRaw += QUAD_TABLE[(encPrev << 2) | cur];
  encPrev = cur;
}

struct Button {
  uint8_t pin;
  bool stableDown;
  bool lastRead;
  uint32_t lastChange;
  uint32_t downSince;
  bool longSent;
};

Button encKey{PIN_ENC_KEY, false, false, 0, 0, false};
Button userKey{PIN_USER_KEY, false, false, 0, 0, false};

// Debounce. Returns true on a new stable press.
bool newPress(Button& b) {
  bool raw = (digitalRead(b.pin) == LOW);
  if (raw != b.lastRead) {
    b.lastRead = raw;
    b.lastChange = millis();
  }
  if ((millis() - b.lastChange) > 25 && raw != b.stableDown) {
    b.stableDown = raw;
    if (raw) {
      b.downSince = millis();
      b.longSent = false;
      return true;
    }
  }
  return false;
}

bool longHold(Button& b) {
  if (b.stableDown && !b.longSent && (millis() - b.downSince) > 700) {
    b.longSent = true;
    return true;
  }
  return false;
}

bool shortRelease(Button& b) {
  if (!b.stableDown && !b.longSent && b.downSince != 0) {
    b.downSince = 0;
    return true;
  }
  return false;
}

}  // namespace

void begin() {
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_ENC_KEY, INPUT_PULLUP);
  pinMode(PIN_USER_KEY, INPUT_PULLUP);

  encPrev = (uint8_t)((digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B));
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), onEncoderEdge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), onEncoderEdge, CHANGE);

  encKey.lastRead = encKey.stableDown = (digitalRead(PIN_ENC_KEY) == LOW);
  userKey.lastRead = userKey.stableDown = (digitalRead(PIN_USER_KEY) == LOW);
}

void poll() {
  bool encPress = newPress(encKey);
  bool userPress = newPress(userKey);
  (void)encPress;
  (void)userPress;

  if (pendingEvent == NONE) {
    if (shortRelease(encKey)) pendingEvent = ENC_KEY_SHORT;
    else if (shortRelease(userKey)) pendingEvent = USER_KEY_SHORT;
    else if (longHold(encKey)) pendingEvent = ENC_KEY_LONG;
    else if (longHold(userKey)) pendingEvent = USER_KEY_LONG;
  }
}

int takeEncoderSteps() {
  noInterrupts();
  int32_t raw = encRaw;
  interrupts();

  int32_t delta = raw - encReported;
  int steps = (int)(delta / 2);  // 4 quadrature edges per detent
  if (steps != 0) encReported += steps * 2;
#if ENCODER_INVERT
  return -steps;
#else
  return steps;
#endif
}

Event takeEvent() {
  Event e = (Event)pendingEvent;
  pendingEvent = NONE;
  return e;
}

}  // namespace input
