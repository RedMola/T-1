// Host test for the Flipper file parser. Build and run on a PC:
//   g++ -std=c++17 -I src tests/host_test.cpp src/flipper_format.cpp -o /tmp/flipper_test
//   /tmp/flipper_test

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "flipper_format.h"
#include "ir_decode.h"
#include "ir_encode.h"
#include "nfc_file.h"
#include "nrf24_util.h"
#include "pn532_frame.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (ok) {
    printf("  ok   %s\n", what);
  } else {
    printf("  FAIL %s\n", what);
    ++failures;
  }
}

std::string readFile(const char* path) {
  FILE* f = fopen(path, "rb");
  if (f == nullptr) {
    printf("cannot open %s\n", path);
    return std::string();
  }
  std::string out;
  char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
  fclose(f);
  return out;
}

}  // namespace

int main() {
  using namespace flipper_format;

  uint16_t pulses[MAX_PULSES];
  SubResult sub;

  printf("princeton.sub\n");
  {
    std::string text = readFile("tests/samples/princeton.sub");
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.freqHz == 433920000UL, "frequency 433920000");
    check(strcmp(sub.protocol, "Princeton") == 0, "protocol Princeton");
    check(sub.count == 500, "10 repeats x (24 bits x 2 + stop + guard) = 500 pulses");
    check(pulses[0] == 1200 && pulses[1] == 400, "first bit 1 = 3TE mark, 1TE space");
    check(pulses[46] == 400 && pulses[47] == 1200, "last bit 0 = 1TE mark, 3TE space");
    check(pulses[48] == 400, "stop bit is 1TE mark");
    check(pulses[49] == 12000, "guard time is 30 x TE");
    check(pulses[50] == 1200, "second frame starts with the first key bit");
    check(!sub.truncated, "not truncated");
  }

  printf("princeton_guard.sub\n");
  {
    std::string text = readFile("tests/samples/princeton_guard.sub");
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.freqHz == 315000000UL, "frequency 315000000");
    check(sub.count == 150, "Repeat 3 gives 150 pulses");
    check(pulses[49] == 8000, "Guard_time 20 gives 8000 us");
  }

  printf("raw.sub\n");
  {
    std::string text = readFile("tests/samples/raw.sub");
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.count == 12, "two RAW_Data lines give 12 pulses");
    check(pulses[0] == 29262 && pulses[1] == 361, "first two values keep their order");
    check(pulses[2] == 68 && pulses[3] == 2635, "negative values become positive durations");
    check(pulses[11] == 159, "last value of the second line");
  }

  printf("raw_negative.sub\n");
  {
    std::string text = readFile("tests/samples/raw_negative.sub");
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.count == 3, "a leading space gets a 1 us mark in front");
    check(pulses[0] == 1 && pulses[1] == 500 && pulses[2] == 300, "pulse train starts with a mark");
  }

  printf("custom.sub\n");
  {
    std::string text = readFile("tests/samples/custom.sub");
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(strcmp(sub.preset, "FuriHalSubGhzPresetCustom") == 0, "preset name is kept");
    check(sub.customLen == 44, "custom preset data is 44 bytes");
    check(sub.customData[0] == 0x02 && sub.customData[1] == 0x0D, "first register pair");
    check(sub.customData[36] == 0x00 && sub.customData[37] == 0xC0, "PA table follows 00 00");
    check(sub.count == 4, "raw data still parsed");
  }

  printf("same sign values\n");
  {
    std::string text =
        "Filetype: Flipper SubGhz RAW File\nVersion: 1\nFrequency: 433920000\nProtocol: RAW\n"
        "RAW_Data: 100 200 -300\n";
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.count == 2, "two marks in a row are merged into one");
    check(pulses[0] == 300 && pulses[1] == 300, "merged mark is 100 + 200 us");
  }

  printf("unknown protocol\n");
  {
    const char* text =
        "Filetype: Flipper SubGhz Key File\nVersion: 1\nFrequency: 315000000\nProtocol: Hormann\n"
        "Bit: 12\nKey: 00 00 00 00 00 00 00 01\n";
    const char* err = parseSub(text, pulses, MAX_PULSES, sub);
    check(err != nullptr, "unsupported protocol is rejected");
    check(err != nullptr && strcmp(err, "protocol unsupported") == 0, "error text is clear");
  }

  printf("long RAW file\n");
  {
    std::string text =
        "Filetype: Flipper SubGhz RAW File\nVersion: 1\nFrequency: 433920000\nProtocol: RAW\n"
        "RAW_Data:";
    for (int i = 0; i < 4000; ++i) {
      text += (i % 2 == 0) ? " 100" : " -100";
    }
    text += "\n";
    const char* err = parseSub(text.c_str(), pulses, MAX_PULSES, sub);
    check(err == nullptr, "parses without error");
    check(sub.count == MAX_PULSES, "stops at the buffer size");
    check(sub.truncated, "reports truncation");
  }

  printf("remote.ir\n");
  {
    std::string text = readFile("tests/samples/remote.ir");
    check(countIrSignals(text.c_str(), 24) == 3, "three signals");

    char names[24][32];
    uint8_t n = listIrSignals(text.c_str(), names, 24);
    check(n == 3, "lists three names");
    check(strcmp(names[0], "Power") == 0, "first name is Power");
    check(strcmp(names[1], "Volume") == 0, "second name is Volume");
    check(strcmp(names[2], "Ext") == 0, "third name is Ext");

    IrResult ir;
    uint16_t data[1024];

    const char* err = parseIr(text.c_str(), 0, data, 1024, ir);
    check(err == nullptr, "parses signal 0");
    check(strcmp(ir.type, "parsed") == 0 && strcmp(ir.protocol, "NEC") == 0, "NEC parsed");
    check(ir.address == 0x04 && ir.command == 0x08, "NEC address 0x04 command 0x08");

    err = parseIr(text.c_str(), 1, data, 1024, ir);
    check(err == nullptr, "parses signal 1");
    check(strcmp(ir.type, "raw") == 0, "raw type");
    check(ir.frequency == 38000, "carrier 38000 Hz");
    check(ir.count == 6, "six raw timings");
    check(data[0] == 504 && data[5] == 484, "raw timings in order");

    err = parseIr(text.c_str(), 2, data, 1024, ir);
    check(err == nullptr, "parses signal 2");
    check(strcmp(ir.protocol, "NECext") == 0, "NECext parsed");
    check(ir.address == 0x87EE, "NECext address is little endian 0x87EE");
    check(ir.command == 0xA05D, "NECext command is little endian 0xA05D");

    err = parseIr(text.c_str(), 7, data, 1024, ir);
    check(err != nullptr, "missing signal is reported");
  }

  printf("PN532 frames\n");
  {
    uint8_t frame[32];
    uint8_t n = pn532_frame::build(0x02, nullptr, 0, frame, sizeof(frame));
    check(n == 9, "GetFirmwareVersion frame is 9 bytes");
    check(frame[0] == 0x00 && frame[1] == 0x00 && frame[2] == 0xFF, "start bytes");
    check(frame[3] == 0x02 && frame[4] == 0xFE, "length and LCS");
    check(frame[5] == 0xD4 && frame[6] == 0x02, "TFI and command");
    check(frame[7] == 0x2A && frame[8] == 0x00, "DCS and postamble");

    uint8_t params[2] = {0x01, 0x14};
    n = pn532_frame::build(0x14, params, 2, frame, sizeof(frame));
    check(n == 11, "SAMConfiguration frame is 11 bytes");
    check(frame[3] == 0x04 && frame[4] == 0xFC, "length counts the parameters");

    uint8_t raw[] = {0x00, 0x00, 0xFF, 0x06, 0xFA, 0xD5, 0x03, 0x32, 0x01, 0x06, 0x07, 0xE8, 0x00};
    uint8_t out[16];
    uint8_t outLen = 0;
    check(pn532_frame::parse(raw, sizeof(raw), out, sizeof(out), outLen), "response parses");
    check(outLen == 5 && out[0] == 0x03 && out[4] == 0x07, "payload after TFI");

    raw[4] = 0x00;
    check(!pn532_frame::parse(raw, sizeof(raw), out, sizeof(out), outLen), "bad LCS is rejected");
  }

  printf("card.nfc\n");
  {
    std::string text = readFile("tests/samples/card.nfc");
    nfc_file::Device dev;
    const char* err = nfc_file::parse(text.c_str(), dev);
    check(err == nullptr, "parses without error");
    check(strcmp(dev.deviceType, "Mifare Classic") == 0, "device type");
    check(dev.uidLen == 4, "4 byte UID");
    check(dev.uid[0] == 0x04 && dev.uid[3] == 0x2C, "UID bytes");
    check(dev.hasAtqa && dev.atqa[0] == 0x00 && dev.atqa[1] == 0x04, "ATQA 00 04");
    check(dev.hasSak && dev.sak == 0x08, "SAK 08");
    check(strcmp(dev.mifareType, "1K") == 0, "Mifare Classic 1K");
    check(dev.hasBlock0 && dev.block0[0] == 0x04 && dev.block0[15] == 0x69, "block 0");

    // Flipper v4 file with unknown bytes (??) in block 0 and old key spelling.
    const char* flipper =
        "Filetype: Flipper NFC device\nVersion: 4\nDevice type: ISO14443-3B\n"
        "UID: 30 1D B3 28\nApplication data: 00 12 34 FF\nProtocol info: 11 81 E1\n";
    err = nfc_file::parse(flipper, dev);
    check(err == nullptr, "ISO14443-3B file parses");
    check(dev.hasAppData && dev.appData[1] == 0x12, "application data");
    check(dev.hasProtocolInfo && dev.protocolInfo[2] == 0xE1, "protocol info");

    const char* oldKey =
        "Filetype: Flipper NFC device\nVersion: 4\nDevice type: MIFARE Classic\n"
        "UID: 04 5A 1B 2C\nATQA: 00 04\nSAK: 08\nMIFARE Classic type: 1K\n"
        "Block 0: 04 5A 1B 2C ?? 08 04 00 ?? ?? ?? ?? ?? ?? ?? ??\n";
    err = nfc_file::parse(oldKey, dev);
    check(err == nullptr, "old Mifare Classic file parses");
    check(strcmp(dev.mifareType, "1K") == 0, "old MIFARE Classic type key");
    check(dev.hasBlock0 && dev.block0KnownMask == 0x00EF, "?? bytes are masked as unknown");
  }

  printf("nRF24 helpers\n");
  {
    check(nrf24_util::channelToMHz(0) == 2400, "ch 0 is 2400 MHz");
    check(nrf24_util::channelToMHz(76) == 2476, "ch 76 is 2476 MHz");
    check(nrf24_util::channelToMHz(125) == 2525, "ch 125 is 2525 MHz");
    check(nrf24_util::channelToMHz(200) == 2525, "channel is clamped");

    uint8_t addr[5] = {0};
    check(nrf24_util::encodeAddress(0xE7E7E7E7E7ULL, 5, addr, 5) == 5, "5 byte address");
    check(addr[0] == 0xE7 && addr[4] == 0xE7, "address bytes");
    check(nrf24_util::encodeAddress(0x00AAULL, 2, addr, 5) == 2, "2 byte address");
    check(addr[0] == 0xAA && addr[1] == 0x00, "address is LSB first");
    check(nrf24_util::encodeAddress(0x1234ULL, 9, addr, 5) == 5, "width is clamped");

    check(nrf24_util::hitsToLevel(0, 8) == 0, "no hits is 0");
    check(nrf24_util::hitsToLevel(4, 8) == 50, "half hits is 50");
    check(nrf24_util::hitsToLevel(8, 8) == 100, "all hits is 100");
    check(nrf24_util::hitsToLevel(3, 0) == 0, "no samples is 0");
  }

  printf("CAME / GateTX / Linear\n");
  {
    uint16_t pulses[3000];
    flipper_format::SubResult res;

    std::string came = readFile("tests/samples/came.sub");
    check(flipper_format::parseSub(came.c_str(), pulses, 3000, res) == nullptr, "CAME parses");
    check(res.count == 260, "CAME has 10 frames of 26 pulses");
    check(pulses[0] == 15040, "CAME header is 47 TE");
    check(pulses[1] == 320, "CAME start pulse");
    check(pulses[2] == 640 && pulses[3] == 320, "CAME first bit is 1");
    check(pulses[4] == 320 && pulses[5] == 640, "CAME second bit is 0");

    std::string gate = readFile("tests/samples/gatetx.sub");
    check(flipper_format::parseSub(gate.c_str(), pulses, 3000, res) == nullptr, "GateTX parses");
    check(res.count == 500, "GateTX has 10 frames of 50 pulses");
    check(pulses[0] == 17150, "GateTX preamble is 49 TE");
    check(pulses[1] == 700, "GateTX start pulse");
    check(pulses[2] == 350 && pulses[3] == 700, "GateTX first bit is 0");
    check(pulses[8] == 700 && pulses[9] == 350, "GateTX bit 20 is 1");

    std::string linear = readFile("tests/samples/linear.sub");
    check(flipper_format::parseSub(linear.c_str(), pulses, 3000, res) == nullptr, "Linear parses");
    check(res.count == 201, "Linear has 10 frames, joined gaps");
    check(pulses[0] == 21000, "Linear header is 42 TE");
    check(pulses[1] == 1500 && pulses[2] == 500, "Linear first bit is 1");
    check(pulses[3] == 500 && pulses[4] == 1500, "Linear second bit is 0");
  }

  printf("nfc_file::format\n");
  {
    nfc_file::Device dev;
    memset(&dev, 0, sizeof(dev));
    strcpy(dev.deviceType, "Mifare Classic");
    dev.uid[0] = 0x04;
    dev.uid[1] = 0x5A;
    dev.uid[2] = 0x1B;
    dev.uid[3] = 0x2C;
    dev.uidLen = 4;
    dev.atqa[0] = 0x00;
    dev.atqa[1] = 0x04;
    dev.hasAtqa = true;
    dev.sak = 0x08;
    dev.hasSak = true;
    strcpy(dev.mifareType, "1K");

    std::vector<char> out(8192);
    check(nfc_file::format(dev, out.data(), out.size()) > 0, "format writes text");
    std::string text(out.data());
    check(text.find("Device type: Mifare Classic\n") != std::string::npos, "Flipper device type");
    check(text.find("ATQA: 00 04\n") != std::string::npos, "ATQA in Flipper order");
    check(text.find("Mifare Classic type: 1K\n") != std::string::npos, "Mifare Classic type key");
    check(text.find("Block 0: 04 5A 1B 2C 69 08 04 00 ?? ?? ?? ?? ?? ?? ?? ??\n") !=
              std::string::npos,
          "block 0 has known bytes and unknown bytes");
    check(text.find("Block 63: ?? ") != std::string::npos, "1K file has 64 block lines");

    nfc_file::Device back;
    check(nfc_file::parse(out.data(), back) == nullptr, "formatted text parses");
    check(back.uidLen == 4 && back.uid[3] == 0x2C, "uid round trip");
    check(back.hasSak && back.sak == 0x08, "sak round trip");
    check(strcmp(back.mifareType, "1K") == 0, "mifare round trip");
    check(back.hasBlock0 && back.block0[0] == 0x04 && back.block0KnownMask == 0x00FF,
          "block 0 round trip");

    // 4K Mifare Classic must fit in the 20 KB buffer used by the firmware.
    strcpy(dev.mifareType, "4K");
    std::vector<char> big(20000);
    check(nfc_file::format(dev, big.data(), big.size()) > 0, "4K file fits");
    std::string bigText(big.data());
    check(bigText.find("Block 255: ") != std::string::npos, "4K file has 256 block lines");

    // ISO14443-3B carries application data and protocol info.
    nfc_file::Device isoB;
    memset(&isoB, 0, sizeof(isoB));
    strcpy(isoB.deviceType, "ISO14443-3B");
    isoB.uid[0] = 0x30;
    isoB.uid[1] = 0x1D;
    isoB.uid[2] = 0xB3;
    isoB.uid[3] = 0x28;
    isoB.uidLen = 4;
    isoB.appData[0] = 0x00;
    isoB.appData[1] = 0x12;
    isoB.appData[2] = 0x34;
    isoB.appData[3] = 0xFF;
    isoB.protocolInfo[0] = 0x11;
    isoB.protocolInfo[1] = 0x81;
    isoB.protocolInfo[2] = 0xE1;
    std::vector<char> isoOut(512);
    check(nfc_file::format(isoB, isoOut.data(), isoOut.size()) > 0, "ISO14443-3B writes text");
    nfc_file::Device isoBack;
    check(nfc_file::parse(isoOut.data(), isoBack) == nullptr, "ISO14443-3B round trip parses");
    check(isoBack.hasAppData && isoBack.appData[3] == 0xFF, "application data round trip");
    check(isoBack.hasProtocolInfo && isoBack.protocolInfo[0] == 0x11, "protocol info round trip");
  }

  printf("nfc_file::formatNtag\n");
  {
    uint8_t uid[7] = {0x04, 0x85, 0x90, 0x54, 0x12, 0x98, 0x23};
    uint8_t atqa[2] = {0x00, 0x44};
    uint8_t version[8] = {0x00, 0x04, 0x04, 0x02, 0x01, 0x00, 0x13, 0x03};
    static uint8_t pages[231 * 4];
    for (size_t i = 0; i < sizeof(pages); ++i) pages[i] = (uint8_t)(i & 0xFF);

    std::vector<char> out(20000);
    size_t len = nfc_file::formatNtag("NTAG216", uid, 7, atqa, 0x00, version, pages, 231, 231,
                                      out.data(), out.size());
    check(len > 0, "NTAG216 dump writes text");
    std::string text(out.data());
    check(text.find("Device type: NTAG/Ultralight\n") != std::string::npos, "NTAG device type");
    check(text.find("ATQA: 00 44\n") != std::string::npos, "NTAG ATQA in Flipper order");
    check(text.find("Data format version: 2\nNTAG/Ultralight type: NTAG216\n") !=
              std::string::npos,
          "NTAG type");
    check(text.find("Mifare version: 00 04 04 02 01 00 13 03\n") != std::string::npos,
          "Mifare version");
    check(text.find("Pages total: 231\nPages read: 231\n") != std::string::npos,
          "page counters");
    check(text.find("Page 0: 00 01 02 03\n") != std::string::npos, "first page");
    check(text.find("Page 230: ") != std::string::npos, "last page");
    check(text.find("Failed authentication attempts: 0\n") != std::string::npos,
          "failed attempts field");

    nfc_file::Device back;
    check(nfc_file::parse(out.data(), back) == nullptr, "NTAG file parses");
    check(strcmp(back.deviceType, "NTAG/Ultralight") == 0, "NTAG file type");
    check(back.uidLen == 7 && back.uid[6] == 0x23, "NTAG UID round trip");
    check(back.hasAtqa && back.atqa[0] == 0x00 && back.atqa[1] == 0x44, "NTAG ATQA round trip");

    check(nfc_file::formatNtag("NTAG216", uid, 7, atqa, 0x00, version, pages, 231, 231,
                               out.data(), 64) == 0,
          "small buffer is rejected");
  }

  printf("IR decode\n");
  {
    uint32_t gaps[40];
    ir_decode::Result r;

    uint32_t necData = 0x04 | (0xFB << 8) | (0x08 << 16) | (0xF7 << 24);
    gaps[0] = 50000;
    gaps[1] = 13500;
    for (uint8_t i = 0; i < 32; ++i) gaps[2 + i] = ((necData >> i) & 1) ? 2250 : 1120;
    gaps[34] = 40000;
    r = ir_decode::decode(gaps, 35);
    check(r.protocol == ir_decode::NEC, "NEC detected");
    check(r.address == 0x04, "NEC address");
    check(r.command == 0x08, "NEC command");

    uint32_t extData = 0x34 | (0x12 << 8) | (0x56 << 16) | (0xA9 << 24);
    gaps[0] = 50000;
    gaps[1] = 13500;
    for (uint8_t i = 0; i < 32; ++i) gaps[2 + i] = ((extData >> i) & 1) ? 2250 : 1120;
    gaps[34] = 40000;
    r = ir_decode::decode(gaps, 35);
    check(r.protocol == ir_decode::NECEXT, "NECext detected");
    check(r.address == 0x1234, "NECext address");
    check(r.command == 0xA956, "NECext command is 16 bit");

    uint32_t samData = 0x07 | (0x07 << 8) | (0x02 << 16) | (0xFD << 24);
    gaps[0] = 50000;
    gaps[1] = 9000;
    for (uint8_t i = 0; i < 32; ++i) gaps[2 + i] = ((samData >> i) & 1) ? 2250 : 1120;
    gaps[34] = 40000;
    r = ir_decode::decode(gaps, 35);
    check(r.protocol == ir_decode::SAMSUNG32, "Samsung32 detected");
    check(r.address == 0x07, "Samsung32 address is 8 bit");
    check(r.command == 0x02, "Samsung32 command is 8 bit");

    gaps[1] = 2000;
    check(ir_decode::decode(gaps, 35).protocol == ir_decode::NONE, "no header gives none");
  }

  printf("RAW .sub save\n");
  {
    uint16_t src[12] = {300, 600, 300, 1200, 300, 900, 600, 300, 300, 1200, 600, 300};
    char out[4096];
    size_t len = formatRawSub(433920000UL, src, 12, out, sizeof(out));
    check(len > 0, "formatRawSub writes text");
    std::string text(out);
    check(text.find("Filetype: Flipper SubGhz RAW File\n") == 0, "RAW Filetype");
    check(text.find("Protocol: RAW\n") != std::string::npos, "Protocol RAW");
    check(text.find("Preset: FuriHalSubGhzPresetOok650Async\n") != std::string::npos, "OOK preset");
    check(text.find("RAW_Data: 300 -600 300 -1200 300 -900 600 -300 300 -1200 600 -300\n") !=
              std::string::npos,
          "RAW_Data signs alternate");

    const char* err = parseSub(out, pulses, MAX_PULSES, sub);
    check(err == nullptr, "saved RAW parses");
    check(sub.freqHz == 433920000UL && sub.count == 12, "RAW round trip count/frequency");
    bool same = true;
    for (int i = 0; i < 12; ++i) {
      if (pulses[i] != src[i]) same = false;
    }
    check(same, "RAW round trip pulses");

    static uint16_t many[1200];
    for (int i = 0; i < 1200; ++i) many[i] = (uint16_t)(300 + (i % 5) * 100);
    std::vector<char> big(12000);
    check(formatRawSub(315000000UL, many, 1200, big.data(), big.size()) > 0, "1200 pulses fit");
    std::string bigText(big.data());
    size_t lines = 0;
    for (size_t p = bigText.find("RAW_Data:"); p != std::string::npos;
         p = bigText.find("RAW_Data:", p + 1)) {
      ++lines;
      size_t end = bigText.find('\n', p);
      size_t values = 0;
      for (size_t i = p; i < end; ++i) {
        if (bigText[i] == ' ') ++values;
      }
      if (values > 512) lines = 999;
    }
    check(lines == 3, "RAW_Data lines hold at most 512 values");
    check(parseSub(big.data(), pulses, MAX_PULSES, sub) == nullptr && sub.count == 1200,
          "1200 pulses round trip");
  }

  printf("IR parsed -> raw timings\n");
  {
    uint16_t buf[256];
    ir_encode::Result res;

    check(ir_encode::encode("NEC", 0x04, 0x08, buf, 256, res), "NEC encodes");
    check(res.frequency == 38000 && res.count == 67, "NEC frequency and timing count");
    check(buf[0] == 9000 && buf[1] == 4500 && buf[2] == 560 && buf[3] == 560,
          "NEC preamble and first bit");
    check(buf[66] == 560, "NEC stop bit");

    check(ir_encode::encode("NECext", 0x87EE, 0xA05D, buf, 256, res), "NECext encodes");
    check(res.frequency == 38000 && res.count == 67, "NECext frequency and timing count");
    check(buf[0] == 9000 && buf[1] == 4500, "NECext preamble");

    check(ir_encode::encode("Samsung32", 0x07, 0x02, buf, 256, res), "Samsung32 encodes");
    check(res.frequency == 38000 && res.count == 67, "Samsung32 frequency and timing count");
    check(buf[0] == 4500 && buf[1] == 4500 && buf[2] == 550 && buf[3] == 1650,
          "Samsung32 preamble and bit 1");
    check(buf[66] == 550, "Samsung32 stop bit");

    check(ir_encode::encode("RC5", 0x05, 0x0C, buf, 256, res), "RC5 encodes");
    check(res.frequency == 36000 && res.count > 20, "RC5 frequency and timing count");
    check(buf[0] == 1 && buf[1] == 888 && buf[2] == 888, "RC5 starts with a space half-bit");

    check(ir_encode::encode("RC6", 0x12, 0x34, buf, 256, res), "RC6 encodes");
    check(res.frequency == 36000 && res.count > 20, "RC6 frequency and timing count");
    check(buf[0] == 2666 && buf[1] == 889, "RC6 preamble");
    check(buf[2] == 444 && buf[3] == 888, "RC6 start bit mark and merged spaces");

    check(ir_encode::encode("SIRC", 0x01, 0x15, buf, 256, res), "SIRC encodes");
    check(res.frequency == 40000 && buf[0] == 2400 && buf[1] == 600, "SIRC preamble");
    check(buf[2] == 1200 && buf[3] == 600, "SIRC bit 1 is 1200/600");
    check(ir_encode::encode("SIRC15", 0x12, 0x15, buf, 256, res) && res.count > 30,
          "SIRC15 encodes");
    check(ir_encode::encode("SIRC20", 0x123, 0x15, buf, 256, res) && res.count > 40,
          "SIRC20 encodes");

    check(ir_encode::encode("Kaseikyo", 0x12345678, 0x155, buf, 256, res), "Kaseikyo encodes");
    check(res.frequency == 38000 && buf[0] == 3456 && buf[1] == 1728, "Kaseikyo preamble");
    check(ir_encode::encode("RCA", 0x05, 0x0A, buf, 256, res), "RCA encodes");
    check(res.frequency == 38000 && buf[0] == 4000 && buf[1] == 4000, "RCA preamble");
    check(ir_encode::encode("Pioneer", 0x12, 0x34, buf, 256, res), "Pioneer encodes");
    check(res.frequency == 40000 && buf[0] == 8500 && buf[1] == 4225, "Pioneer preamble");

    check(!ir_encode::encode("UnknownProto", 1, 2, buf, 256, res), "unknown protocol is rejected");
    check(!ir_encode::encode("NEC", 1, 2, buf, 2, res), "small buffer is rejected");
  }

  printf("\n%s (%d failure%s)\n", failures == 0 ? "PASS" : "FAIL", failures,
         failures == 1 ? "" : "s");
  return failures == 0 ? 0 : 1;
}
