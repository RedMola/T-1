#include "nfc_file.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

namespace nfc_file {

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

void copyText(char* dst, size_t dstSize, const char* src, size_t srcLen) {
  if (dstSize == 0) return;
  if (srcLen >= dstSize) srcLen = dstSize - 1;
  memcpy(dst, src, srcLen);
  dst[srcLen] = 0;
}

int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool parseHexByte(const char* s, uint8_t& value) {
  int hi = hexNibble(s[0]);
  int lo = hexNibble(s[1]);
  if (hi < 0 || lo < 0) return false;
  value = (uint8_t)((hi << 4) | lo);
  return true;
}

// Parses space separated byte tokens. "??" is accepted as an unknown byte
// (written as zero). knownMask gets one bit per parsed token when given.
uint8_t parseHexBytes(const char* s, size_t len, uint8_t* out, uint8_t maxOut,
                      uint16_t* knownMask = nullptr) {
  uint8_t n = 0;
  uint16_t mask = 0;
  size_t i = 0;

  while (i < len && n < maxOut) {
    while (i < len && isspace((unsigned char)s[i])) ++i;
    if (i >= len) break;
    if (i + 1 < len && s[i] == '?' && s[i + 1] == '?') {
      out[n++] = 0;
      i += 2;
      continue;
    }
    if (i + 1 < len) {
      uint8_t value = 0;
      if (parseHexByte(s + i, value)) {
        out[n++] = value;
        mask |= (uint16_t)(1U << (n - 1));
        i += 2;
        continue;
      }
    }
    // Skip an unknown token so the loop always moves forward.
    while (i < len && !isspace((unsigned char)s[i])) ++i;
  }

  if (knownMask != nullptr) *knownMask = mask;
  return n;
}

}  // namespace

const char* parse(const char* text, Device& out) {
  memset(&out, 0, sizeof(out));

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

    if (keyIs(k, kLen, "Filetype")) {
      copyText(out.filetype, sizeof(out.filetype), v, vLen);
    } else if (keyIs(k, kLen, "Device type")) {
      copyText(out.deviceType, sizeof(out.deviceType), v, vLen);
    } else if (keyIs(k, kLen, "UID")) {
      out.uidLen = parseHexBytes(v, vLen, out.uid, sizeof(out.uid));
    } else if (keyIs(k, kLen, "ATQA")) {
      out.hasAtqa = parseHexBytes(v, vLen, out.atqa, 2) == 2;
    } else if (keyIs(k, kLen, "SAK")) {
      uint8_t sak = 0;
      out.hasSak = parseHexBytes(v, vLen, &sak, 1) == 1;
      out.sak = sak;
    } else if (keyIs(k, kLen, "Mifare Classic type") || keyIs(k, kLen, "MIFARE Classic type")) {
      copyText(out.mifareType, sizeof(out.mifareType), v, vLen);
    } else if (keyIs(k, kLen, "Block 0")) {
      out.hasBlock0 = parseHexBytes(v, vLen, out.block0, sizeof(out.block0),
                                   &out.block0KnownMask) == 16;
    } else if (keyIs(k, kLen, "Application data")) {
      out.hasAppData = parseHexBytes(v, vLen, out.appData, sizeof(out.appData)) == 4;
    } else if (keyIs(k, kLen, "Protocol info")) {
      out.hasProtocolInfo =
          parseHexBytes(v, vLen, out.protocolInfo, sizeof(out.protocolInfo)) == 3;
    }
  }

  if (out.uidLen == 0) return "no UID in file";
  if (out.deviceType[0] == 0) return "no device type";
  return nullptr;
}

namespace {

struct TextOut {
  char* out;
  size_t size;
  size_t pos;
  bool ok;
};

void append(TextOut& t, const char* text) {
  while (*text) {
    if (t.pos + 1 >= t.size) {
      t.ok = false;
      return;
    }
    t.out[t.pos++] = *text++;
  }
  t.out[t.pos] = 0;
}

void appendHex(TextOut& t, const uint8_t* data, uint8_t len) {
  static const char HEX[] = "0123456789ABCDEF";
  for (uint8_t i = 0; i < len; ++i) {
    char pair[3] = {HEX[data[i] >> 4], HEX[data[i] & 0x0F], 0};
    append(t, pair);
    if (i + 1 < len) append(t, " ");
  }
}

void appendBlock(TextOut& t, const uint8_t* data, uint16_t knownMask) {
  static const char HEX[] = "0123456789ABCDEF";
  for (uint8_t i = 0; i < 16; ++i) {
    if (knownMask & (1U << i)) {
      char pair[3] = {HEX[data[i] >> 4], HEX[data[i] & 0x0F], 0};
      append(t, pair);
    } else {
      append(t, "??");
    }
    if (i + 1 < 16) append(t, " ");
  }
}

void appendUnknownBlock(TextOut& t) {
  for (uint8_t i = 0; i < 16; ++i) {
    append(t, "??");
    if (i + 1 < 16) append(t, " ");
  }
}

uint16_t classicBlockCount(const char* mifareType) {
  if (mifareType == nullptr) return 64;
  if (strcasecmp(mifareType, "MINI") == 0) return 20;
  if (strcasecmp(mifareType, "4K") == 0) return 256;
  return 64;
}

bool isClassic(const char* deviceType) { return strcasecmp(deviceType, "Mifare Classic") == 0; }

bool isIso3b(const char* deviceType) { return strcasecmp(deviceType, "ISO14443-3B") == 0; }

}  // namespace

size_t format(const Device& device, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  out[0] = 0;
  if (device.uidLen == 0 || device.uidLen > sizeof(device.uid)) return 0;

  TextOut t = {out, outSize, 0, true};
  const char* type = device.deviceType[0] ? device.deviceType : "ISO14443-3A";

  append(t, "Filetype: Flipper NFC device\n");
  append(t, "Version: 4\n");
  append(t, "Device type: ");
  append(t, isClassic(type) ? "Mifare Classic" : type);
  append(t, "\nUID: ");
  appendHex(t, device.uid, device.uidLen);
  append(t, "\n");

  if (isIso3b(type)) {
    append(t, "Application data: ");
    appendHex(t, device.appData, sizeof(device.appData));
    append(t, "\nProtocol info: ");
    appendHex(t, device.protocolInfo, sizeof(device.protocolInfo));
    append(t, "\n");
  } else {
    if (device.hasAtqa) {
      append(t, "ATQA: ");
      appendHex(t, device.atqa, 2);
      append(t, "\n");
    }
    if (device.hasSak) {
      append(t, "SAK: ");
      appendHex(t, &device.sak, 1);
      append(t, "\n");
    }

    if (isClassic(type)) {
      const char* mifareType = device.mifareType[0] ? device.mifareType : "1K";
      append(t, "Mifare Classic type: ");
      append(t, mifareType);
      append(t, "\nData format version: 2\n");

      if (device.hasBlock0) {
        uint16_t mask = device.block0KnownMask ? device.block0KnownMask : 0xFFFF;
        append(t, "Block 0: ");
        appendBlock(t, device.block0, mask);
        append(t, "\n");
      } else {
        // Fill the bytes Flipper can derive from the UID, BCC, SAK and ATQA.
        uint8_t block[16] = {0};
        uint16_t mask = 0;
        for (uint8_t i = 0; i < device.uidLen && i < 16; ++i) {
          block[i] = device.uid[i];
          mask |= (uint16_t)(1U << i);
        }
        if (device.uidLen == 4) {
          block[4] = (uint8_t)(block[0] ^ block[1] ^ block[2] ^ block[3]);
          mask |= (1U << 4);
          if (device.hasSak) {
            block[5] = device.sak;
            mask |= (1U << 5);
          }
          if (device.hasAtqa) {
            // block 0 holds ATQA low byte first
            block[6] = device.atqa[1];
            block[7] = device.atqa[0];
            mask |= (1U << 6) | (1U << 7);
          }
        }
        append(t, "Block 0: ");
        appendBlock(t, block, mask);
        append(t, "\n");
      }

      uint16_t total = classicBlockCount(mifareType);
      for (uint16_t i = 1; i < total; ++i) {
        char label[16];
        snprintf(label, sizeof(label), "Block %u: ", (unsigned)i);
        append(t, label);
        appendUnknownBlock(t);
        append(t, "\n");
      }
    }
  }

  if (!t.ok) {
    out[0] = 0;
    return 0;
  }
  return t.pos;
}

size_t formatNtag(const char* typeName, const uint8_t* uid, uint8_t uidLen, const uint8_t atqa[2],
                  uint8_t sak, const uint8_t version8[8], const uint8_t* pages, uint16_t pagesTotal,
                  uint16_t pagesRead, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return 0;
  out[0] = 0;
  if (uid == nullptr || uidLen == 0 || uidLen > 10 || pages == nullptr || pagesTotal == 0) return 0;
  if (pagesRead > pagesTotal) pagesRead = pagesTotal;

  TextOut t = {out, outSize, 0, true};
  append(t, "Filetype: Flipper NFC device\nVersion: 4\nDevice type: NTAG/Ultralight\nUID: ");
  appendHex(t, uid, uidLen);
  append(t, "\nATQA: ");
  appendHex(t, atqa, 2);
  append(t, "\nSAK: ");
  appendHex(t, &sak, 1);
  append(t, "\nData format version: 2\nNTAG/Ultralight type: ");
  append(t, typeName != nullptr ? typeName : "Mifare Ultralight");
  append(t, "\nSignature: ");
  static const uint8_t ZERO[32] = {0};
  appendHex(t, ZERO, 32);
  append(t, "\nMifare version: ");
  appendHex(t, version8 != nullptr ? version8 : ZERO, 8);
  append(t, "\nCounter 0: 0\nTearing 0: 00\nCounter 1: 0\nTearing 1: 00\n"
           "Counter 2: 0\nTearing 2: 00\nPages total: ");
  char num[16];
  snprintf(num, sizeof(num), "%u", (unsigned)pagesTotal);
  append(t, num);
  append(t, "\nPages read: ");
  snprintf(num, sizeof(num), "%u", (unsigned)pagesRead);
  append(t, num);
  append(t, "\n");

  for (uint16_t i = 0; i < pagesTotal && t.ok; ++i) {
    snprintf(num, sizeof(num), "Page %u: ", (unsigned)i);
    append(t, num);
    appendHex(t, pages + (size_t)i * 4, 4);
    append(t, "\n");
  }
  append(t, "Failed authentication attempts: 0\n");

  if (!t.ok) {
    out[0] = 0;
    return 0;
  }
  return t.pos;
}

}  // namespace nfc_file
