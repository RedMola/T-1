#pragma once
#include <stddef.h>
#include <stdint.h>

// Flipper Zero .nfc file parsing. Plain C++ so it can be tested on a PC.

namespace nfc_file {

struct Device {
  char filetype[32];
  char deviceType[32];
  uint8_t uid[10];
  uint8_t uidLen;
  uint8_t atqa[2];  // file order (MSB first, as Flipper version 4 writes it)
  uint8_t sak;
  bool hasAtqa;
  bool hasSak;
  char mifareType[16];
  uint8_t block0[16];
  uint16_t block0KnownMask;  // bit i set when block0[i] is not '??'
  bool hasBlock0;
  uint8_t appData[4];
  uint8_t protocolInfo[3];
  bool hasAppData;
  bool hasProtocolInfo;
};

// Parses a .nfc file. Returns nullptr on success, else an error text.
const char* parse(const char* text, Device& out);

// Writes the device as Flipper .nfc version 4 text. Returns the number of
// characters written (not counting the end zero), or 0 when the buffer is
// too small. Device type "Mifare Classic" also writes every block (unknown
// bytes are written as "??"), which the Flipper NFC app needs to load it.
size_t format(const Device& device, char* out, size_t outSize);

// Writes a full NTAG/Ultralight .nfc version 4 file (Mifare Ultralight/NTAG
// format). atqa is in file order (MSB first). version8 is the 8-byte
// GET_VERSION answer. pages holds 4 bytes per page. Signature, counters and
// tearing flags are written as zeros. Returns the text length, or 0 when the
// buffer is too small.
size_t formatNtag(const char* typeName, const uint8_t* uid, uint8_t uidLen, const uint8_t atqa[2],
                  uint8_t sak, const uint8_t version8[8], const uint8_t* pages, uint16_t pagesTotal,
                  uint16_t pagesRead, char* out, size_t outSize);

}  // namespace nfc_file
