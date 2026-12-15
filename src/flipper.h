#pragma once
#include <Arduino.h>

#include "nfc_file.h"

// Flipper Zero file support: read .sub (Sub-GHz) and .ir (infrared) files
// from the microSD card and transmit them.

namespace flipper {

constexpr uint16_t MAX_PULSES = 3000;  // pulse buffer size used by loadSub()

bool begin();       // mounts the SD card
bool mounted();
uint32_t cardSizeMB();

// Lists files with the given extension in dir (for example "/subghz").
// out[] holds full paths. Returns the number of files.
uint8_t listFiles(const char* dir, const char* ext, String* out, uint8_t max);

// Lists Flipper Zero app files. Checks the Flipper SD folders first
// (/ext/subghz, /ext/infrared, /ext/nfc), then the older folders
// (/subghz, /ir, /nfc) and the card root.
uint8_t listSubFiles(String* out, uint8_t max);
uint8_t listIrFiles(String* out, uint8_t max);
uint8_t listNfcFiles(String* out, uint8_t max);

struct SubSignal {
  uint32_t freqHz = 0;
  uint16_t count = 0;
  char protocol[16] = {0};
  char preset[40] = {0};
  uint8_t customLen = 0;
  uint8_t customData[64] = {0};
  bool truncated = false;
};

// Parses a .sub file into a pulse train. Returns false and sets error when the
// file cannot be used.
bool loadSub(const char* path, uint16_t* pulses, SubSignal& out, String& error);

// Lists the signal names inside a .ir file.
uint8_t listIrSignals(const char* path, String* out, uint8_t max);

// Sends signal number index from a .ir file.
bool sendIrSignal(const char* path, uint8_t index, String& error);

// Parses a Flipper .nfc file.
bool loadNfcFile(const char* path, nfc_file::Device& device, String& error);

// Lists files and folders in dir. Names only, no parent path. Returns the
// number of entries.
uint8_t listDir(const char* dir, String* out, bool* isDir, uint8_t max);

bool exists(const char* path);
bool makeDir(const char* path);
bool writeText(const char* path, const char* text);
bool deleteFile(const char* path);
uint32_t fileSize(const char* path);

// Finds a free name like "/subghz/rec_001.sub" and creates the folder.
String nextPath(const char* dir, const char* prefix, const char* ext);

// Same as nextPath, but picks the Flipper app folder when the card has /ext
// (subghz -> /ext/subghz, ir -> /ext/infrared, nfc -> /ext/nfc), else the
// older /subghz, /ir, /nfc folders.
String nextSubghzPath(const char* prefix);
String nextIrPath(const char* prefix);
String nextNfcPath(const char* prefix);

}  // namespace flipper
