#include "flipper.h"

#include <SD.h>
#include <SPI.h>
#include <string.h>
#include <strings.h>

#include "board.h"
#include "cc1101.h"
#include "flipper_format.h"
#include "ir.h"
#include "ir_encode.h"

extern SPIClass spi;

namespace flipper {

namespace {

bool sdOk = false;
uint16_t irRaw[1024];

// Reads a whole file into a heap buffer. Returns nullptr on failure.
char* readText(const char* path, size_t& size) {
  size = 0;
  File file = SD.open(path, FILE_READ);
  if (!file) return nullptr;

  size_t len = file.size();
  if (len == 0 || len > 262144UL) {
    file.close();
    return nullptr;
  }

  char* buffer = (char*)ps_malloc(len + 1);
  if (buffer == nullptr) buffer = (char*)malloc(len + 1);
  if (buffer == nullptr) {
    file.close();
    return nullptr;
  }

  size_t got = file.read((uint8_t*)buffer, len);
  buffer[got] = 0;
  file.close();
  size = got;
  return buffer;
}

}  // namespace

bool begin() {
  sdOk = SD.begin(PIN_SD_CS, spi, 4000000);
  return sdOk;
}

bool mounted() { return sdOk; }

uint32_t cardSizeMB() {
  if (!sdOk) return 0;
  return (uint32_t)(SD.cardSize() / (1024ULL * 1024ULL));
}

namespace {

String joinPath(const char* dir, const String& base) {
  if (strcmp(dir, "/") == 0) return String("/") + base;
  return String(dir) + "/" + base;
}

uint8_t appendFilesIn(const char* dir, const char* ext, String* out, uint8_t n, uint8_t max) {
  if (!sdOk || n >= max) return n;

  File folder = SD.open(dir);
  if (!folder || !folder.isDirectory()) {
    folder.close();
    return n;
  }

  File entry;
  while (n < max && (entry = folder.openNextFile())) {
    if (!entry.isDirectory()) {
      String name = entry.name();
      if (name.endsWith(ext)) {
        int slash = name.lastIndexOf('/');
        String base = slash >= 0 ? name.substring(slash + 1) : name;
        out[n] = joinPath(dir, base);
        ++n;
      }
    }
    entry.close();
  }
  folder.close();
  return n;
}

uint8_t listInDirs(const char* const* dirs, uint8_t dirCount, const char* ext, String* out,
                   uint8_t max) {
  if (!sdOk || out == nullptr) return 0;
  uint8_t n = 0;
  for (uint8_t i = 0; i < dirCount && n < max; ++i) {
    n = appendFilesIn(dirs[i], ext, out, n, max);
  }
  return n;
}

bool dirExists(const char* path) {
  File folder = SD.open(path);
  if (!folder) return false;
  bool ok = folder.isDirectory();
  folder.close();
  return ok;
}

String saveDirFor(const char* extName, const char* legacyName) {
  if (!sdOk) return String();

  if (dirExists("/ext")) {
    String dir = String("/ext/") + extName;
    if (makeDir(dir.c_str())) return dir;
    return String();
  }

  String dir = String("/") + legacyName;
  if (makeDir(dir.c_str())) return dir;
  return String();
}

}  // namespace

uint8_t listFiles(const char* dir, const char* ext, String* out, uint8_t max) {
  if (out == nullptr) return 0;
  return appendFilesIn(dir, ext, out, 0, max);
}

uint8_t listSubFiles(String* out, uint8_t max) {
  static const char* const DIRS[] = {"/ext/subghz", "/subghz", "/"};
  return listInDirs(DIRS, 3, ".sub", out, max);
}

uint8_t listIrFiles(String* out, uint8_t max) {
  static const char* const DIRS[] = {"/ext/infrared", "/ext/infrared/assets", "/ir", "/infrared", "/"};
  return listInDirs(DIRS, 5, ".ir", out, max);
}

uint8_t listNfcFiles(String* out, uint8_t max) {
  static const char* const DIRS[] = {"/ext/nfc", "/nfc", "/"};
  return listInDirs(DIRS, 3, ".nfc", out, max);
}

bool loadSub(const char* path, uint16_t* pulses, SubSignal& out, String& error) {
  out.freqHz = 0;
  out.count = 0;
  out.protocol[0] = 0;
  out.preset[0] = 0;
  out.customLen = 0;
  out.truncated = false;
  error = "";

  if (!sdOk) {
    error = "no SD card";
    return false;
  }

  size_t size = 0;
  char* text = readText(path, size);
  if (text == nullptr) {
    error = "open failed";
    return false;
  }

  flipper_format::SubResult result;
  const char* err = flipper_format::parseSub(text, pulses, flipper_format::MAX_PULSES, result);
  free(text);

  if (err != nullptr) {
    error = err;
    return false;
  }

  out.freqHz = result.freqHz;
  out.count = result.count;
  out.truncated = result.truncated;
  memcpy(out.protocol, result.protocol, sizeof(out.protocol));
  memcpy(out.preset, result.preset, sizeof(out.preset));
  out.customLen = result.customLen;
  memcpy(out.customData, result.customData, sizeof(out.customData));

  if (result.truncated) error = "truncated";
  return true;
}

uint8_t listIrSignals(const char* path, String* out, uint8_t max) {
  if (!sdOk) return 0;

  size_t size = 0;
  char* text = readText(path, size);
  if (text == nullptr) return 0;

  char names[24][32];
  uint8_t cap = max > 24 ? 24 : max;
  uint8_t n = flipper_format::listIrSignals(text, names, cap);
  for (uint8_t i = 0; i < n; ++i) out[i] = names[i];
  free(text);
  return n;
}

bool loadNfcFile(const char* path, nfc_file::Device& device, String& error) {
  error = "";
  if (!sdOk) {
    error = "no SD card";
    return false;
  }

  size_t size = 0;
  char* text = readText(path, size);
  if (text == nullptr) {
    error = "open failed";
    return false;
  }

  const char* err = nfc_file::parse(text, device);
  free(text);

  if (err != nullptr) {
    error = err;
    return false;
  }
  return true;
}

bool exists(const char* path) {
  if (!sdOk || path == nullptr) return false;
  return SD.exists(path);
}

bool makeDir(const char* path) {
  if (!sdOk || path == nullptr) return false;
  if (SD.exists(path)) return true;
  return SD.mkdir(path);
}

uint8_t listDir(const char* dir, String* out, bool* isDir, uint8_t max) {
  if (!sdOk || out == nullptr) return 0;

  File folder = SD.open(dir);
  if (!folder || !folder.isDirectory()) {
    folder.close();
    return 0;
  }

  uint8_t n = 0;
  File entry;
  while (n < max && (entry = folder.openNextFile())) {
    String name = entry.name();
    int slash = name.lastIndexOf('/');
    String base = slash >= 0 ? name.substring(slash + 1) : name;
    if (base.length() > 0 && !base.startsWith(".")) {
      out[n] = base;
      if (isDir != nullptr) isDir[n] = entry.isDirectory();
      ++n;
    }
    entry.close();
  }
  folder.close();
  return n;
}

uint32_t fileSize(const char* path) {
  if (!sdOk) return 0;
  File file = SD.open(path, FILE_READ);
  if (!file) return 0;
  uint32_t size = (uint32_t)file.size();
  file.close();
  return size;
}

bool writeText(const char* path, const char* text) {
  if (!sdOk || path == nullptr || text == nullptr) return false;

  File file = SD.open(path, FILE_WRITE);
  if (!file) return false;
  size_t len = strlen(text);
  size_t written = file.write((const uint8_t*)text, len);
  file.close();
  return written == len;
}

bool deleteFile(const char* path) {
  if (!sdOk || path == nullptr) return false;
  return SD.remove(path);
}

String nextPath(const char* dir, const char* prefix, const char* ext) {
  if (!sdOk || dir == nullptr || dir[0] == 0) return String();
  makeDir(dir);

  char buf[80];
  for (uint16_t i = 1; i < 1000; ++i) {
    snprintf(buf, sizeof(buf), "%s/%s_%03u%s", dir, prefix, (unsigned)i, ext);
    if (!SD.exists(buf)) return String(buf);
  }
  return String();
}

String nextSubghzPath(const char* prefix) {
  String dir = saveDirFor("subghz", "subghz");
  if (dir.length() == 0) return String();
  return nextPath(dir.c_str(), prefix, ".sub");
}

String nextIrPath(const char* prefix) {
  String dir = saveDirFor("infrared", "ir");
  if (dir.length() == 0) return String();
  return nextPath(dir.c_str(), prefix, ".ir");
}

String nextNfcPath(const char* prefix) {
  String dir = saveDirFor("nfc", "nfc");
  if (dir.length() == 0) return String();
  return nextPath(dir.c_str(), prefix, ".nfc");
}

bool sendIrSignal(const char* path, uint8_t index, String& error) {
  error = "";
  if (!sdOk) {
    error = "no SD card";
    return false;
  }

  size_t size = 0;
  char* text = readText(path, size);
  if (text == nullptr) {
    error = "open failed";
    return false;
  }

  flipper_format::IrResult result;
  const char* err = flipper_format::parseIr(text, index, irRaw, 1024, result);
  free(text);

  if (err != nullptr) {
    error = err;
    return false;
  }

  if (strcmp(result.type, "parsed") == 0) {
    ir_encode::Result encoded;
    if (!ir_encode::encode(result.protocol, result.address, result.command, irRaw, 1024, encoded)) {
      error = String("protocol ") + result.protocol + " unsupported";
      return false;
    }
    ir::sendRaw(encoded.frequency, irRaw, encoded.count);
    return true;
  }

  if (strcmp(result.type, "raw") == 0) {
    if (result.count == 0) {
      error = "no raw data";
      return false;
    }
    ir::sendRaw(result.frequency ? result.frequency : 38000, irRaw, result.count);
    return true;
  }

  error = "unknown type";
  return false;
}

}  // namespace flipper
