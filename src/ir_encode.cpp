#include "ir_encode.h"

#include <ctype.h>
#include <string.h>

namespace ir_encode {

namespace {

bool equalsIgnoreCase(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    ++a;
    ++b;
  }
  return *a == 0 && *b == 0;
}

struct Builder {
  uint16_t* out;
  uint16_t max;
  uint16_t count;
  bool haveLast;
  bool lastLevel;
  bool ok;

  void reset(uint16_t* buffer, uint16_t maxOut) {
    out = buffer;
    max = maxOut;
    count = 0;
    haveLast = false;
    lastLevel = false;
    ok = (buffer != nullptr && maxOut > 0);
  }

  void add(uint32_t duration, bool level) {
    if (!ok || duration == 0) return;
    if (duration > 65000UL) duration = 65000UL;

    if (!haveLast && !level) {
      // Senders start with a mark. Put a 1 us mark in front of a leading space.
      if (count >= max) {
        ok = false;
        return;
      }
      out[count++] = 1;
      lastLevel = true;
      haveLast = true;
    }

    if (haveLast && lastLevel == level) {
      uint32_t sum = (uint32_t)out[count - 1] + duration;
      out[count - 1] = (uint16_t)(sum > 65000UL ? 65000UL : sum);
      return;
    }

    if (count >= max) {
      ok = false;
      return;
    }
    out[count++] = (uint16_t)duration;
    lastLevel = level;
    haveLast = true;
  }
};

void addPwl(Builder& b, uint64_t data, uint8_t bits, uint16_t m0, uint16_t s0, uint16_t m1,
            uint16_t s1) {
  for (uint8_t i = 0; i < bits; ++i) {
    bool bit = ((data >> i) & 1) != 0;
    b.add(bit ? m1 : m0, true);
    b.add(bit ? s1 : s0, false);
  }
}

void addNec(Builder& b, uint64_t data, uint8_t bits) {
  b.add(9000, true);
  b.add(4500, false);
  addPwl(b, data, bits, 560, 560, 560, 1690);
  b.add(560, true);  // stop bit
}

}  // namespace

bool encode(const char* protocol, uint32_t address, uint32_t command, uint16_t* out, uint16_t maxOut,
            Result& result) {
  result.frequency = 0;
  result.count = 0;
  if (protocol == nullptr || out == nullptr || maxOut == 0) return false;

  Builder b;
  b.reset(out, maxOut);

  if (equalsIgnoreCase(protocol, "NEC")) {
    result.frequency = 38000;
    uint32_t data = (address & 0xFFU) | ((~address & 0xFFU) << 8) |
                    ((command & 0xFFU) << 16) | ((~command & 0xFFU) << 24);
    addNec(b, data, 32);
  } else if (equalsIgnoreCase(protocol, "NECext")) {
    result.frequency = 38000;
    uint64_t data = (uint64_t)(address & 0xFFFFU) | ((uint64_t)(command & 0xFFFFU) << 16);
    addNec(b, data, 32);
  } else if (equalsIgnoreCase(protocol, "NEC42")) {
    result.frequency = 38000;
    uint64_t data = (uint64_t)(address & 0x1FFFU) | ((uint64_t)(~address & 0x1FFFU) << 13) |
                    ((uint64_t)(command & 0x3FU) << 26) |
                    ((uint64_t)((command >> 6) & 0x03U) << 32) |
                    ((uint64_t)(~command & 0xFFU) << 34);
    addNec(b, data, 42);
  } else if (equalsIgnoreCase(protocol, "NEC42ext")) {
    result.frequency = 38000;
    uint64_t data = (uint64_t)(address & 0x3FFFFFFU) | ((uint64_t)(command & 0xFFFFU) << 26);
    addNec(b, data, 42);
  } else if (equalsIgnoreCase(protocol, "Samsung32")) {
    result.frequency = 38000;
    uint32_t data = (address & 0xFFU) | ((address & 0xFFU) << 8) | ((command & 0xFFU) << 16) |
                    ((~command & 0xFFU) << 24);
    b.add(4500, true);
    b.add(4500, false);
    addPwl(b, data, 32, 550, 550, 550, 1650);
    b.add(550, true);  // stop bit
  } else if (equalsIgnoreCase(protocol, "RC5")) {
    result.frequency = 36000;
    uint8_t bits[14];
    bits[0] = 1;  // start bit
    bits[1] = 1;  // field bit (RC5)
    bits[2] = 0;  // toggle
    for (uint8_t i = 0; i < 5; ++i) bits[3 + i] = (uint8_t)((address >> (4 - i)) & 1);
    for (uint8_t i = 0; i < 6; ++i) bits[8 + i] = (uint8_t)((command >> (5 - i)) & 1);
    for (uint8_t i = 0; i < 14; ++i) {
      // Flipper inverts the RC5 data bits before Manchester encoding.
      bool logic = !bits[i];
      b.add(888, logic);
      b.add(888, !logic);
    }
  } else if (equalsIgnoreCase(protocol, "RC6")) {
    result.frequency = 36000;
    uint8_t bits[21];
    bits[0] = 1;  // start bit
    bits[1] = 0;  // mode 000
    bits[2] = 0;
    bits[3] = 0;
    bits[4] = 0;  // toggle
    for (uint8_t i = 0; i < 8; ++i) bits[5 + i] = (uint8_t)((address >> (7 - i)) & 1);
    for (uint8_t i = 0; i < 8; ++i) bits[13 + i] = (uint8_t)((command >> (7 - i)) & 1);
    b.add(2666, true);
    b.add(889, false);
    for (uint8_t i = 0; i < 21; ++i) {
      uint32_t half = (i == 4) ? 888 : 444;  // toggle bit is double length
      b.add(half, bits[i]);
      b.add(half, !bits[i]);
    }
  } else if (equalsIgnoreCase(protocol, "SIRC") || equalsIgnoreCase(protocol, "SIRC15") ||
             equalsIgnoreCase(protocol, "SIRC20")) {
    result.frequency = 40000;
    uint8_t bits;
    uint32_t addrMask;
    if (equalsIgnoreCase(protocol, "SIRC")) {
      bits = 12;
      addrMask = 0x1F;
    } else if (equalsIgnoreCase(protocol, "SIRC15")) {
      bits = 15;
      addrMask = 0xFF;
    } else {
      bits = 20;
      addrMask = 0x1FFF;
    }
    uint64_t data = (uint64_t)(command & 0x7FU) | ((uint64_t)(address & addrMask) << 7);
    b.add(2400, true);
    b.add(600, false);
    addPwl(b, data, bits, 600, 600, 1200, 600);
  } else if (equalsIgnoreCase(protocol, "Kaseikyo")) {
    result.frequency = 38000;
    uint8_t id = (uint8_t)((address >> 24) & 0x03U);
    uint16_t vendor = (uint16_t)((address >> 8) & 0xFFFFU);
    uint8_t genre1 = (uint8_t)((address >> 4) & 0x0FU);
    uint8_t genre2 = (uint8_t)(address & 0x0FU);
    uint8_t d0 = (uint8_t)(vendor & 0xFFU);
    uint8_t d1 = (uint8_t)(vendor >> 8);
    uint8_t vp = (uint8_t)(d0 ^ d1);
    vp = (uint8_t)((vp & 0x0FU) ^ (vp >> 4));
    uint8_t d2 = (uint8_t)((vp & 0x0FU) | (genre1 << 4));
    uint8_t d3 = (uint8_t)((genre2 & 0x0FU) | ((command & 0x0FU) << 4));
    uint8_t d4 = (uint8_t)((id << 6) | ((command >> 4) & 0x3FU));
    uint8_t d5 = (uint8_t)(d2 ^ d3 ^ d4);
    uint64_t data = (uint64_t)d0 | ((uint64_t)d1 << 8) | ((uint64_t)d2 << 16) |
                    ((uint64_t)d3 << 24) | ((uint64_t)d4 << 32) | ((uint64_t)d5 << 40);
    b.add(3456, true);
    b.add(1728, false);
    addPwl(b, data, 48, 432, 432, 432, 1296);
    b.add(432, true);  // stop bit
  } else if (equalsIgnoreCase(protocol, "RCA")) {
    result.frequency = 38000;
    uint32_t data = (address & 0x0FU) | ((command & 0xFFU) << 4) | ((~address & 0x0FU) << 12) |
                    ((~command & 0xFFU) << 16);
    b.add(4000, true);
    b.add(4000, false);
    addPwl(b, data, 24, 500, 1000, 500, 2000);
    b.add(500, true);  // stop bit
  } else if (equalsIgnoreCase(protocol, "Pioneer")) {
    result.frequency = 40000;
    uint64_t data = (uint64_t)(address & 0xFFU) | ((uint64_t)(~address & 0xFFU) << 8) |
                    ((uint64_t)(command & 0xFFU) << 16) | ((uint64_t)(~command & 0xFFU) << 24);
    b.add(8500, true);
    b.add(4225, false);
    addPwl(b, data, 33, 500, 500, 500, 1500);
  } else {
    return false;
  }

  if (!b.ok || b.count == 0) return false;
  result.count = b.count;
  return true;
}

}  // namespace ir_encode
