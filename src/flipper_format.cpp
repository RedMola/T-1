#include "flipper_format.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace flipper_format {

namespace {

struct Line {
  const char* start;
  size_t len;
};

bool nextLine(const char*& cursor, Line& out) {
  if (*cursor == 0) return false;
  const char* start = cursor;
  const char* end = strchr(cursor, '\n');
  if (end != nullptr) {
    out.start = start;
    out.len = (size_t)(end - start);
    cursor = end + 1;
  } else {
    out.start = start;
    out.len = strlen(start);
    cursor += out.len;
  }
  return true;
}

void trim(const char*& s, size_t& len) {
  while (len > 0 && isspace((unsigned char)*s)) {
    ++s;
    --len;
  }
  while (len > 0 && isspace((unsigned char)s[len - 1])) --len;
}

bool splitKeyValue(const char* s, size_t len, const char*& key, size_t& keyLen, const char*& value,
                   size_t& valueLen) {
  const char* colon = (const char*)memchr(s, ':', len);
  if (colon == nullptr) return false;

  key = s;
  keyLen = (size_t)(colon - s);
  value = colon + 1;
  valueLen = len - keyLen - 1;

  trim(key, keyLen);
  trim(value, valueLen);
  return true;
}

bool keyIs(const char* key, size_t len, const char* name) {
  size_t nameLen = strlen(name);
  return nameLen == len && strncmp(key, name, len) == 0;
}

bool equalsIgnoreCase(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    ++a;
    ++b;
  }
  return *a == 0 && *b == 0;
}

void copyText(char* dst, size_t dstSize, const char* src, size_t srcLen) {
  if (dstSize == 0) return;
  if (srcLen >= dstSize) srcLen = dstSize - 1;
  memcpy(dst, src, srcLen);
  dst[srcLen] = 0;
}

uint32_t parseU32(const char* s, size_t len) {
  char buf[16];
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, s, len);
  buf[len] = 0;
  return (uint32_t)strtoul(buf, nullptr, 10);
}

uint8_t parseHexBytes(const char* s, size_t len, uint8_t* out, uint8_t maxOut) {
  uint8_t n = 0;
  size_t i = 0;

  while (i < len && n < maxOut) {
    while (i < len && isspace((unsigned char)s[i])) ++i;
    if (i + 1 >= len) break;
    char pair[3] = {s[i], s[i + 1], 0};
    out[n++] = (uint8_t)strtoul(pair, nullptr, 16);
    i += 2;
  }
  return n;
}

// Flipper stores address and command as four little-endian bytes.
uint32_t parseHexBytesLE(const char* s, size_t len) {
  uint8_t bytes[4] = {0, 0, 0, 0};
  parseHexBytes(s, len, bytes, 4);
  return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) |
         ((uint32_t)bytes[3] << 24);
}

struct PulseBuilder {
  uint16_t* buffer;
  uint16_t max;
  uint16_t count;
  bool haveLast;
  bool lastMark;
  bool truncated;

  void reset(uint16_t* buf, uint16_t maxPulses) {
    buffer = buf;
    max = maxPulses;
    count = 0;
    haveLast = false;
    lastMark = false;
    truncated = false;
  }

  void add(uint32_t duration, bool mark) {
    if (duration == 0) return;
    if (duration > 65000UL) duration = 65000UL;

    if (haveLast && lastMark == mark) {
      uint32_t sum = (uint32_t)buffer[count - 1] + duration;
      buffer[count - 1] = (uint16_t)(sum > 65000UL ? 65000UL : sum);
      return;
    }
    if (count >= max) {
      truncated = true;
      return;
    }
    buffer[count++] = (uint16_t)duration;
    lastMark = mark;
    haveLast = true;
  }
};

void parseRawValues(const char* s, size_t len, PulseBuilder& builder) {
  size_t i = 0;

  while (i < len) {
    while (i < len && isspace((unsigned char)s[i])) ++i;
    if (i >= len) break;

    bool negative = false;
    if (s[i] == '-') {
      negative = true;
      ++i;
    }

    uint32_t number = 0;
    while (i < len && s[i] >= '0' && s[i] <= '9') {
      number = number * 10 + (uint32_t)(s[i] - '0');
      ++i;
    }
    if (number == 0) continue;

    bool mark = !negative;
    if (!builder.haveLast && !mark) builder.add(1, true);
    builder.add(number, mark);
  }
}

uint32_t keyFromBytes(const uint8_t* bytes, uint8_t n, uint8_t bits) {
  if (n == 0) return 0;

  uint8_t need = (uint8_t)((bits + 7) / 8);
  if (need == 0 || need > n) need = n;

  uint32_t key = 0;
  for (uint8_t i = (uint8_t)(n - need); i < n; ++i) key = (key << 8) | bytes[i];
  return key;
}

// Matches the Flipper Princeton encoder: key bits MSB first, then a stop bit
// and a guard time, repeated.
void buildPrinceton(uint32_t key, uint8_t bits, uint16_t te, uint16_t guard, uint8_t repeat,
                    PulseBuilder& builder) {
  if (bits == 0) bits = 24;
  if (bits > 32) bits = 32;
  if (te == 0) te = 400;

  for (uint8_t r = 0; r < repeat; ++r) {
    for (int8_t i = (int8_t)(bits - 1); i >= 0; --i) {
      bool bit = ((key >> i) & 1) != 0;
      builder.add(bit ? (uint32_t)te * 3 : te, true);
      builder.add(bit ? te : (uint32_t)te * 3, false);
    }
    builder.add(te, true);                     // stop bit
    builder.add((uint32_t)te * guard, false);  // guard time
  }
}

// CAME: MSB first. 0 = low 320 / high 640, 1 = low 640 / high 320.
// The frame starts with a low header and a high start pulse.
void buildCame(uint32_t key, uint8_t bits, uint8_t repeat, PulseBuilder& builder) {
  const uint32_t te = 320;
  if (bits == 0 || bits > 42) bits = 12;

  uint32_t header;
  if (bits == 24 || bits == 42) {
    header = te * 76;
  } else if (bits == 12 || bits == 18) {
    header = te * 47;
  } else if (bits == 25) {
    header = te * 36;
  } else {
    header = te * 16;
  }

  for (uint8_t r = 0; r < repeat; ++r) {
    builder.add(header, false);
    builder.add(te, true);
    for (int8_t i = (int8_t)(bits - 1); i >= 0; --i) {
      bool bit = ((key >> i) & 1) != 0;
      builder.add(bit ? te * 2 : te, false);
      builder.add(bit ? te : te * 2, true);
    }
  }
}

// GateTX: 24 bits, MSB first. Low preamble, high start, then low/high pairs.
void buildGateTx(uint32_t key, uint8_t repeat, PulseBuilder& builder) {
  const uint32_t te = 350;

  for (uint8_t r = 0; r < repeat; ++r) {
    builder.add(te * 49, false);
    builder.add(te * 2, true);
    for (int8_t i = 23; i >= 0; --i) {
      bool bit = ((key >> i) & 1) != 0;
      builder.add(bit ? te * 2 : te, false);
      builder.add(bit ? te : te * 2, true);
    }
  }
}

// Linear: 10 bits, MSB first. High/low pairs; the last bit ends with a long gap.
void buildLinear(uint32_t key, uint8_t repeat, PulseBuilder& builder) {
  const uint32_t te = 500;

  for (uint8_t r = 0; r < repeat; ++r) {
    builder.add(te * 42, false);
    for (int8_t i = 9; i >= 1; --i) {
      bool bit = ((key >> i) & 1) != 0;
      builder.add(bit ? te * 3 : te, true);
      builder.add(bit ? te : te * 3, false);
    }
    bool last = (key & 1) != 0;
    builder.add(last ? te * 3 : te, true);
    builder.add(last ? te * 42 : te * 44, false);
  }
}

uint16_t parseIrData(const char* s, size_t len, uint16_t* out, uint16_t max, uint16_t count) {
  size_t i = 0;

  while (i < len && count < max) {
    while (i < len && isspace((unsigned char)s[i])) ++i;
    if (i >= len) break;

    if (s[i] == '-') ++i;  // raw IR data is unsigned; ignore a stray sign

    uint32_t number = 0;
    while (i < len && s[i] >= '0' && s[i] <= '9') {
      number = number * 10 + (uint32_t)(s[i] - '0');
      ++i;
    }
    if (number == 0) continue;
    if (number > 65000UL) number = 65000UL;
    out[count++] = (uint16_t)number;
  }
  return count;
}

}  // namespace

const char* parseSub(const char* text, uint16_t* pulses, uint16_t maxPulses, SubResult& out) {
  PulseBuilder builder;
  builder.reset(pulses, maxPulses);

  out.freqHz = 0;
  out.count = 0;
  out.protocol[0] = 0;
  out.preset[0] = 0;
  out.customLen = 0;
  out.truncated = false;

  uint8_t bitCount = 0;
  uint32_t key = 0;
  uint16_t te = 0;
  uint16_t guard = 30;
  uint8_t repeat = 10;

  const char* cursor = text;
  Line line;

  while (nextLine(cursor, line)) {
    const char* s = line.start;
    size_t len = line.len;
    trim(s, len);
    if (len == 0 || s[0] == '#') continue;

    const char* k;
    size_t kLen;
    const char* v;
    size_t vLen;
    if (!splitKeyValue(s, len, k, kLen, v, vLen)) continue;

    if (keyIs(k, kLen, "Frequency")) {
      out.freqHz = parseU32(v, vLen);
    } else if (keyIs(k, kLen, "Protocol")) {
      copyText(out.protocol, sizeof(out.protocol), v, vLen);
    } else if (keyIs(k, kLen, "Preset")) {
      copyText(out.preset, sizeof(out.preset), v, vLen);
    } else if (keyIs(k, kLen, "Custom_preset_data")) {
      out.customLen = parseHexBytes(v, vLen, out.customData, sizeof(out.customData));
    } else if (keyIs(k, kLen, "Bit")) {
      bitCount = (uint8_t)parseU32(v, vLen);
    } else if (keyIs(k, kLen, "TE")) {
      te = (uint16_t)parseU32(v, vLen);
    } else if (keyIs(k, kLen, "Guard_time")) {
      uint32_t g = parseU32(v, vLen);
      if (g >= 15 && g <= 72) guard = (uint16_t)g;
    } else if (keyIs(k, kLen, "Repeat")) {
      uint32_t r = parseU32(v, vLen);
      if (r >= 1 && r <= 50) repeat = (uint8_t)r;
    } else if (keyIs(k, kLen, "Key")) {
      uint8_t bytes[8];
      uint8_t n = parseHexBytes(v, vLen, bytes, 8);
      key = keyFromBytes(bytes, n, bitCount);
    } else if (keyIs(k, kLen, "RAW_Data")) {
      parseRawValues(v, vLen, builder);
    }
  }

  if (out.freqHz == 0) return "no frequency";

  if (builder.count == 0) {
    if (equalsIgnoreCase(out.protocol, "Princeton")) {
      buildPrinceton(key, bitCount, te, guard, repeat, builder);
    } else if (equalsIgnoreCase(out.protocol, "CAME")) {
      buildCame(key, bitCount, repeat, builder);
    } else if (equalsIgnoreCase(out.protocol, "GateTX")) {
      buildGateTx(key, repeat, builder);
    } else if (equalsIgnoreCase(out.protocol, "Linear")) {
      buildLinear(key, repeat, builder);
    } else if (equalsIgnoreCase(out.protocol, "Nice FloR-S")) {
      return "Nice FloR-S is receive only";
    } else if (out.protocol[0] == 0) {
      return "no protocol";
    } else {
      return "protocol unsupported";
    }
  }

  if (builder.count == 0) return "no pulses";

  out.count = builder.count;
  out.truncated = builder.truncated;
  return nullptr;
}

namespace {

struct TextOut {
  char* out;
  size_t size;
  size_t pos;
  bool ok;
};

void appendText(TextOut& t, const char* text) {
  while (*text) {
    if (t.pos + 1 >= t.size) {
      t.ok = false;
      return;
    }
    t.out[t.pos++] = *text++;
  }
  t.out[t.pos] = 0;
}

void appendUInt(TextOut& t, uint32_t value) {
  char buf[12];
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)value);
  appendText(t, buf);
}

}  // namespace

size_t formatRawSub(uint32_t freqHz, const uint16_t* pulses, uint16_t count, char* out,
                    size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  out[0] = 0;
  if (pulses == nullptr || count == 0) return 0;

  TextOut t = {out, outSize, 0, true};
  appendText(t, "Filetype: Flipper SubGhz RAW File\nVersion: 1\nFrequency: ");
  appendUInt(t, freqHz);
  appendText(t, "\nPreset: FuriHalSubGhzPresetOok650Async\nProtocol: RAW\n");

  for (uint16_t i = 0; i < count && t.ok; ++i) {
    if (i % 512 == 0) appendText(t, "RAW_Data:");
    appendText(t, (i % 2 == 1) ? " -" : " ");
    appendUInt(t, pulses[i]);
    if (i % 512 == 511 || i + 1 == count) appendText(t, "\n");
  }

  if (!t.ok) {
    out[0] = 0;
    return 0;
  }
  return t.pos;
}

uint8_t countIrSignals(const char* text, uint8_t max) {
  uint8_t n = 0;
  const char* cursor = text;
  Line line;

  while (nextLine(cursor, line) && n < max) {
    const char* s = line.start;
    size_t len = line.len;
    trim(s, len);
    if (len == 0 || s[0] == '#') continue;

    const char* k;
    size_t kLen;
    const char* v;
    size_t vLen;
    if (!splitKeyValue(s, len, k, kLen, v, vLen)) continue;
    if (keyIs(k, kLen, "name")) ++n;
  }
  return n;
}

uint8_t listIrSignals(const char* text, char names[][32], uint8_t max) {
  uint8_t n = 0;
  const char* cursor = text;
  Line line;

  while (nextLine(cursor, line) && n < max) {
    const char* s = line.start;
    size_t len = line.len;
    trim(s, len);
    if (len == 0 || s[0] == '#') continue;

    const char* k;
    size_t kLen;
    const char* v;
    size_t vLen;
    if (!splitKeyValue(s, len, k, kLen, v, vLen)) continue;
    if (!keyIs(k, kLen, "name")) continue;

    if (vLen == 0) {
      char fallback[16];
      snprintf(fallback, sizeof(fallback), "signal %u", (unsigned)(n + 1));
      copyText(names[n], 32, fallback, strlen(fallback));
    } else {
      copyText(names[n], 32, v, vLen);
    }
    ++n;
  }
  return n;
}

const char* parseIr(const char* text, uint8_t index, uint16_t* durations, uint16_t maxDurations,
                    IrResult& out) {
  out.name[0] = 0;
  out.type[0] = 0;
  out.protocol[0] = 0;
  out.address = 0;
  out.command = 0;
  out.frequency = 38000;
  out.count = 0;

  uint8_t current = 0;
  bool inTarget = false;

  const char* cursor = text;
  Line line;

  while (nextLine(cursor, line)) {
    const char* s = line.start;
    size_t len = line.len;
    trim(s, len);
    if (len == 0 || s[0] == '#') continue;

    const char* k;
    size_t kLen;
    const char* v;
    size_t vLen;
    if (!splitKeyValue(s, len, k, kLen, v, vLen)) continue;

    if (keyIs(k, kLen, "name")) {
      if (inTarget) break;  // target block finished
      if (current == index) {
        inTarget = true;
        copyText(out.name, sizeof(out.name), v, vLen);
      } else {
        ++current;
      }
      continue;
    }

    if (!inTarget) continue;

    if (keyIs(k, kLen, "type")) {
      copyText(out.type, sizeof(out.type), v, vLen);
    } else if (keyIs(k, kLen, "protocol")) {
      copyText(out.protocol, sizeof(out.protocol), v, vLen);
    } else if (keyIs(k, kLen, "address")) {
      out.address = parseHexBytesLE(v, vLen);
    } else if (keyIs(k, kLen, "command")) {
      out.command = parseHexBytesLE(v, vLen);
    } else if (keyIs(k, kLen, "frequency")) {
      out.frequency = parseU32(v, vLen);
    } else if (keyIs(k, kLen, "data")) {
      out.count = parseIrData(v, vLen, durations, maxDurations, out.count);
    }
  }

  if (!inTarget) return "signal not found";
  return nullptr;
}

}  // namespace flipper_format
