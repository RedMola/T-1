#include <Arduino.h>
#include <SPI.h>
#include <esp_sleep.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "audio.h"
#include "battery.h"
#include "ble_scan.h"
#include "charger.h"
#include "board.h"
#include "cc1101.h"
#include "flipper.h"
#include "flipper_format.h"
#include "input.h"
#include "ir.h"
#include "nfc_file.h"
#include "nrf24.h"
#include "leds.h"
#include "pn532.h"
#include "pwnagotchi.h"
#include "settings.h"
#include "ui.h"
#include "wifiscan.h"

// The SPI object that TFT_eSPI uses for the HSPI port. The radio shares it.
extern SPIClass spi;

namespace {

const char* const BAND_LABEL[3] = {"300-348", "387-464", "779-928"};
const float BAND_LO[3] = {300.0f, 387.0f, 779.0f};
const float BAND_HI[3] = {348.0f, 464.0f, 928.0f};

constexpr float SPAN_MHZ = 30.0f;
constexpr uint8_t BARS = 45;
constexpr float FLOOR_DBM = -105.0f;
constexpr uint16_t MAX_PULSES = flipper::MAX_PULSES;
constexpr uint8_t MENU_ROWS = 5;

enum App : uint8_t {
  A_MENU,
  A_SPECTRUM,
  A_ANALYZER,
  A_LISTEN,
  A_RECORD,
  A_SUB_FILES,
  A_IR_FILES,
  A_NFC,
  A_NTAG,
  A_NFC_FILES,
  A_EMULATE,
  A_NFC_INFO,
  A_IR_TX,
  A_IR_RX,
  A_WIFI,
  A_NRF_SCAN,
  A_NRF_SNIFF,
  A_NRF_SEND,
  A_NRF_INFO,
  A_BLE,
  A_FILES,
  A_NFC_WRITE,
  A_TONE,
  A_MIC,
  A_INFO,
  A_PWN
};

enum Path : uint8_t { P_ROOT, P_SUBGHZ, P_IR, P_NFC, P_NRF, P_LED, P_SETTINGS };

App app = A_MENU;
Path path = P_ROOT;
uint8_t sel = 0;
uint8_t scroll = 0;

const char* const ROOT_ITEMS[] = {"Sub-GHz", "2.4 GHz", "NFC", "IR", "WiFi", "BLE", "Files",
                                  "LED", "Settings", "Info", "Pwnagotchi", "Power off"};
const char* const SUBGHZ_ITEMS[] = {"Spectrum", "Analyzer", "Listen (raw)", "Record / Replay",
                                    "Band", "SD .sub files", "Save record", "Back"};
const char* const IR_ITEMS[] = {"Send preset", "Send learned", "Learn", "Learn raw",
                                "Save learned .ir", "SD .ir files", "Back"};
const char* const NFC_ITEMS[] = {"Read card", "NTAG pages", "Write NTAG text", "Save .nfc",
                                 "Flipper .nfc", "Emulate UID", "125 kHz info", "Back"};
const char* const NRF_ITEMS[] = {"Scanner", "Sniffer", "Send test", "Info", "Back"};
const char* const LED_ITEMS[] = {"Off", "Battery level", "Rainbow", "White", "Back"};
const char* const SETTINGS_ITEMS[] = {"Backlight", "Band", "Sound", "Auto off", "Speaker test",
                                      "Mic level", "Back"};
const char* const NFC_TEXT_PRESETS[] = {"Hello from T-Embed", "https://flipper.net",
                                        "WiFi:T-Embed"};
constexpr uint8_t NFC_TEXT_PRESET_COUNT = 3;

const char* const IR_PRESET_NAMES[] = {"NEC 00:01", "NEC 01:02", "NEC 04:08", "NEC 07:02",
                                       "NEC 08:10"};
const uint8_t IR_PRESET_ADDR[] = {0x00, 0x01, 0x04, 0x07, 0x08};
const uint8_t IR_PRESET_CMD[] = {0x01, 0x02, 0x08, 0x02, 0x10};
constexpr uint8_t IR_PRESET_COUNT = 5;

const char* const* menuItems = ROOT_ITEMS;
uint8_t menuCount = 11;

float centerMHz = 433.92f;
uint8_t bandIdx = 1;
float levels[BARS];
float peaks[BARS];

uint16_t* pulses = nullptr;
uint16_t pulseCount = 0;
uint32_t pulseTotalUs = 0;

String fileList[24];
uint8_t fileCount = 0;
uint8_t fileSel = 0;
uint8_t fileScroll = 0;
String irSignalList[24];
uint8_t irSignalCount = 0;
uint8_t irSignalSel = 0;
uint8_t irSignalScroll = 0;
uint8_t irStage = 0;  // 0 = file list, 1 = signal list
String currentIrPath;

uint32_t packetCount = 0;
String lastHex = "no packet yet";
float lastPktRssi = 0;
uint8_t lastPktLqi = 0;
uint32_t lastMeter = 0;

float analyzerHistory[BARS];
uint8_t analyzerIdx = 0;
uint32_t lastAnalyzer = 0;

uint8_t lastUid[10];
uint8_t lastUidLen = 0;
char lastCardName[24] = "";
uint8_t lastAtqa[2] = {0, 0};  // Flipper order: MSB first
uint8_t lastSak = 0;
char lastCardType[32] = "";  // Flipper NFC device type for .nfc saving
char lastMifareType[8] = "";
uint8_t lastNfcAppData[4] = {0};
uint8_t lastNfcProtocolInfo[3] = {0};
uint8_t nfcWriteIdx = 0;
uint32_t lastNfcPoll = 0;

String nfcFileList[24];
uint8_t nfcFileCount = 0;
uint8_t nfcFileSel = 0;
uint8_t nfcFileScroll = 0;
uint8_t nfcStage = 0;  // 0 = file list, 1 = detail
String nfcDetail[8];
uint8_t nfcDetailCount = 0;

constexpr uint8_t NRF_SAMPLES = 8;
const uint64_t NRF_SNIFF_ADDR[4] = {0x00AAULL, 0x55AAULL, 0xAAAAULL, 0x0055ULL};
const char* const NRF_SNIFF_LABEL[4] = {"00AA", "55AA", "AAAA", "0055"};
uint8_t nrfHits[nrf24::CHANNEL_COUNT];
uint8_t nrfChannel = 76;
uint8_t nrfAddrIdx = 0;
uint32_t nrfPackets = 0;
String nrfLastHex = "waiting";
uint32_t lastNrfSweep = 0;

bool haveLearnedCode = false;
ir::Learned learnedCode;
uint16_t learnedRaw[512];
uint16_t learnedRawCount = 0;
bool haveLearnedRaw = false;
bool learnedIsRaw = false;
bool irLearnRawMode = false;
String irLines[10];
uint8_t irLineCount = 0;

constexpr uint8_t WIFI_MAX = 16;
wifiscan::Network wifiNets[WIFI_MAX];
String wifiLines[WIFI_MAX];
uint8_t wifiCount = 0;
uint8_t wifiSel = 0;
uint8_t wifiScroll = 0;
uint8_t wifiStage = 0;  // 0 list, 1 detail

constexpr uint8_t BLE_MAX = 12;
ble_scan::Device bleDevices[BLE_MAX];
String bleLines[BLE_MAX];
uint8_t bleCount = 0;
uint8_t bleScroll = 0;

String fileDir = "/";
bool fileIsDir[24];
uint8_t fileStage = 0;  // 0 list, 1 file detail

uint8_t toneIdx = 0;
uint32_t lastMic = 0;
uint32_t lastActivity = 0;

uint32_t lastInfo = 0;

String hex2(uint8_t v) {
  String s = String(v, HEX);
  s.toUpperCase();
  if (s.length() < 2) s = "0" + s;
  return s;
}

String batteryText() {
  if (!battery::present()) return "no gauge";
  return String(battery::percent()) + "%";
}

void clampCenter() {
  float lo = BAND_LO[bandIdx] + SPAN_MHZ / 2.0f;
  float hi = BAND_HI[bandIdx] - SPAN_MHZ / 2.0f;
  if (centerMHz < lo) centerMHz = lo;
  if (centerMHz > hi) centerMHz = hi;
}

void applyBand() {
  clampCenter();
  cc1101::setAntennaPath(centerMHz);
  cc1101::tune(centerMHz);
}

void setMenuForPath() {
  switch (path) {
    case P_ROOT:
      menuItems = ROOT_ITEMS;
      menuCount = 12;
      break;
    case P_SUBGHZ:
      menuItems = SUBGHZ_ITEMS;
      menuCount = 8;
      break;
    case P_IR:
      menuItems = IR_ITEMS;
      menuCount = 7;
      break;
    case P_NFC:
      menuItems = NFC_ITEMS;
      menuCount = 8;
      break;
    case P_NRF:
      menuItems = NRF_ITEMS;
      menuCount = 5;
      break;
    case P_LED:
      menuItems = LED_ITEMS;
      menuCount = 5;
      break;
    case P_SETTINGS:
      menuItems = SETTINGS_ITEMS;
      menuCount = 7;
      break;
  }
  sel = 0;
  scroll = 0;
}

String subtitleForPath() {
  switch (path) {
    case P_ROOT:
      return "band " + String(BAND_LABEL[bandIdx]) + " MHz";
    case P_SUBGHZ:
      return "band " + String(BAND_LABEL[bandIdx]) + " MHz";
    case P_IR:
      if (learnedIsRaw && haveLearnedRaw) return "learned raw " + String(learnedRawCount);
      if (!haveLearnedCode) return "no learned code";
      {
        String a = String(learnedCode.address, HEX);
        String c = String(learnedCode.command, HEX);
        a.toUpperCase();
        c.toUpperCase();
        return "learned " + a + ":" + c;
      }
    case P_NRF:
      return "nRF24 ch " + String(nrfChannel);
    case P_LED:
      return "LED mode " + String(settings::data.ledMode);
    case P_SETTINGS:
      return "backlight " + String(settings::data.brightness) + "%  sound " +
             (settings::data.sound ? "on" : "off") + "  auto off " +
             String(settings::AUTO_OFF_SECONDS[settings::data.autoOff]) + "s";
  }
  return "";
}

void drawMenu() {
  ui::statusBar(FW_NAME, batteryText());
  ui::listMenu(menuItems, menuCount, sel, scroll, subtitleForPath());
  ui::footer("turn: move   press: open");
}

void backToRoot() {
  app = A_MENU;
  path = P_ROOT;
  cc1101::configureGfsk();
  setMenuForPath();
  drawMenu();
}

void click() {
  if (settings::data.sound) audio::beep(1800, 25);
}

void cycleBand() {
  bandIdx = (uint8_t)((bandIdx + 1) % 3);
  centerMHz = (BAND_LO[bandIdx] + BAND_HI[bandIdx]) / 2.0f;
  settings::data.bandIdx = bandIdx;
  settings::save();
  applyBand();
}

void cycleBrightness() {
  uint8_t b = settings::data.brightness;
  if (b < 40) {
    b = 50;
  } else if (b < 65) {
    b = 75;
  } else if (b < 90) {
    b = 100;
  } else {
    b = 25;
  }
  settings::data.brightness = b;
  ui::backlight(b);
  settings::save();
}

// ---------------------------------------------------------------- Sub-GHz

void sweep() {
  const float start = centerMHz - SPAN_MHZ / 2.0f;
  const float step = SPAN_MHZ / (float)(BARS - 1);

  for (uint8_t i = 0; i < BARS; ++i) {
    cc1101::tune(start + (float)i * step);
    cc1101::enterRx();
    levels[i] = cc1101::rssi();
    if (levels[i] > peaks[i]) {
      peaks[i] = levels[i];
    } else {
      peaks[i] -= 0.4f;
    }
    if (peaks[i] < FLOOR_DBM) peaks[i] = FLOOR_DBM;
  }

  ui::spectrumBars(levels, peaks, BARS, FLOOR_DBM);

  uint8_t best = 0;
  for (uint8_t i = 1; i < BARS; ++i) {
    if (levels[i] > levels[best]) best = i;
  }
  ui::footer("peak " + String(start + (float)best * step, 2) + " MHz  " +
             String(levels[best], 0) + " dBm");
}

void enterSpectrum() {
  app = A_SPECTRUM;
  for (uint8_t i = 0; i < BARS; ++i) peaks[i] = FLOOR_DBM;
  cc1101::configureGfsk();
  applyBand();
  ui::statusBar("SPECTRUM", batteryText());
  ui::spectrumFrame(String(BAND_LABEL[bandIdx]) + " MHz", centerMHz, SPAN_MHZ);
  ui::footer("turn: tune   press: menu");
  sweep();
}

void serviceSpectrum(int steps) {
  if (steps != 0) {
    centerMHz += (float)steps * 0.5f;
    clampCenter();
    cc1101::setAntennaPath(centerMHz);
    ui::spectrumFrame(String(BAND_LABEL[bandIdx]) + " MHz", centerMHz, SPAN_MHZ);
  }
  sweep();
}

void enterAnalyzer() {
  app = A_ANALYZER;
  for (uint8_t i = 0; i < BARS; ++i) analyzerHistory[i] = FLOOR_DBM;
  analyzerIdx = 0;
  lastAnalyzer = 0;
  cc1101::configureGfsk();
  applyBand();
  cc1101::enterRx();
  ui::statusBar("ANALYZER", batteryText());
  ui::analyzerFrame(centerMHz, cc1101::rssi());
  ui::historyBars(analyzerHistory, BARS, FLOOR_DBM);
  ui::footer("turn: tune   press: menu");
}

void serviceAnalyzer(int steps) {
  if (steps != 0) {
    centerMHz += (float)steps * 0.05f;
    clampCenter();
    cc1101::setAntennaPath(centerMHz);
    cc1101::tune(centerMHz);
    cc1101::enterRx();
    ui::analyzerFrame(centerMHz, cc1101::rssi());
  }

  if (millis() - lastAnalyzer < 40) return;
  lastAnalyzer = millis();

  float value = cc1101::rssi();
  analyzerHistory[analyzerIdx] = value;
  analyzerIdx = (uint8_t)((analyzerIdx + 1) % BARS);

  float ordered[BARS];
  for (uint8_t i = 0; i < BARS; ++i) ordered[i] = analyzerHistory[(analyzerIdx + i) % BARS];

  ui::historyBars(ordered, BARS, FLOOR_DBM);
  ui::analyzerValue(value);
}

void enterListen() {
  app = A_LISTEN;
  packetCount = 0;
  lastHex = "no packet yet";
  lastPktRssi = 0;
  lastPktLqi = 0;
  cc1101::configureGfsk();
  applyBand();
  cc1101::enterRx();
  ui::statusBar("LISTEN", batteryText());
  ui::meterScreen(centerMHz);
  ui::rssiMeter(cc1101::rssi());
  ui::packetView(lastHex, 0, 0, 0);
  ui::footer("turn: fine tune   press: menu");
}

String hexLine(const uint8_t* data, uint8_t len) {
  String out;
  uint8_t shown = len > 16 ? 16 : len;
  for (uint8_t i = 0; i < shown; ++i) {
    out += hex2(data[i]);
    out += ' ';
  }
  out.trim();
  if (len > shown) out += " ..";
  return out;
}

void serviceListen(int steps) {
  if (steps != 0) {
    centerMHz += (float)steps * 0.05f;
    clampCenter();
    cc1101::setAntennaPath(centerMHz);
    cc1101::tune(centerMHz);
    cc1101::enterRx();
    ui::meterScreen(centerMHz);
    ui::rssiMeter(cc1101::rssi());
    ui::packetView(lastHex, lastPktRssi, lastPktLqi, packetCount);
  }

  uint8_t buf[64];
  float pktRssi = 0;
  uint8_t lqi = 0;
  uint8_t len = cc1101::pollPacket(buf, sizeof(buf), &pktRssi, &lqi);

  if (len > 0) {
    ++packetCount;
    lastPktRssi = pktRssi;
    lastPktLqi = lqi;
    lastHex = hexLine(buf, len);
    ui::rssiMeter(pktRssi);
    ui::packetView(lastHex, lastPktRssi, lastPktLqi, packetCount);
  } else if (millis() - lastMeter > 150) {
    lastMeter = millis();
    ui::rssiMeter(cc1101::rssi());
    if (cc1101::status().marcState != cc1101::MARC_RX) cc1101::enterRx();
  }
}

void enterRecord() {
  app = A_RECORD;
  cc1101::configureOokAsync();
  applyBand();
  ui::statusBar("RECORD / REPLAY", batteryText());
  ui::waveform(pulses, pulseCount);
  ui::footer("press: record   user: replay");
}

void doRecord() {
  ui::bigValue("RECORDING", "listening", String(centerMHz, 2) + " MHz");
  pulseCount = cc1101::capturePulses(pulses, MAX_PULSES, 700, 8000);

  pulseTotalUs = 0;
  for (uint16_t i = 0; i < pulseCount; ++i) pulseTotalUs += pulses[i];

  cc1101::configureOokAsync();
  applyBand();
  ui::statusBar("RECORD / REPLAY", batteryText());
  ui::waveform(pulses, pulseCount);
  if (pulseCount == 0) {
    ui::footer("no signal   press: record");
  } else {
    ui::footer(String(pulseCount) + " edges  " + String(pulseTotalUs / 1000) + " ms");
  }
}

void doReplay() {
  if (pulseCount == 0) {
    ui::footer("nothing recorded");
    return;
  }
  cc1101::configureOokAsync();
  applyBand();
  ui::progress(100, "replaying " + String(pulseCount) + " edges");
  cc1101::replayPulses(pulses, pulseCount);
  cc1101::configureOokAsync();
  applyBand();
  ui::statusBar("RECORD / REPLAY", batteryText());
  ui::waveform(pulses, pulseCount);
  ui::footer("replayed " + String(pulseTotalUs / 1000) + " ms");
}

bool ensureSd();

void saveRecord() {
  drawMenu();
  if (!ensureSd()) {
    ui::footer("no SD card");
    return;
  }
  if (pulseCount == 0) {
    ui::footer("record a signal first");
    return;
  }

  String path = flipper::nextSubghzPath("rec");
  if (path.length() == 0) {
    ui::footer("no free file name");
    return;
  }

  // 3000 edges x 7 characters (" -65000") plus the header.
  size_t textSize = (size_t)pulseCount * 8 + 256;
  char* text = (char*)malloc(textSize);
  if (text == nullptr) {
    ui::footer("out of memory");
    return;
  }
  uint32_t freqHz = (uint32_t)(centerMHz * 1000000.0f + 0.5f);
  size_t len = flipper_format::formatRawSub(freqHz, pulses, pulseCount, text, textSize);
  bool ok = len > 0 && flipper::writeText(path.c_str(), text);
  free(text);
  ui::footer(ok ? ("saved " + path) : String("write failed"));
}

// ---------------------------------------------------------------- Flipper files

void moveSelection(int steps, uint8_t& index, uint8_t& scroll, uint8_t count) {
  if (count == 0) return;
  int v = (int)index + steps;
  if (v < 0) v = 0;
  if (v >= (int)count) v = (int)count - 1;
  index = (uint8_t)v;
  if (index < scroll) scroll = index;
  if (index >= scroll + MENU_ROWS) scroll = (uint8_t)(index - MENU_ROWS + 1);
}

bool ensureSd() {
  if (flipper::mounted()) return true;
  return flipper::begin();
}

void drawSubFileList() {
  ui::statusBar("SUB-GHZ FILES", batteryText());
  ui::listMenu(fileList, fileCount, fileSel, fileScroll, String(fileCount) + " files");
  ui::footer("turn: choose   press: send");
}

void enterSubFiles() {
  app = A_SUB_FILES;
  fileSel = 0;
  fileScroll = 0;
  fileCount = 0;

  if (!ensureSd()) {
    ui::statusBar("SUB-GHZ FILES", batteryText());
    ui::bigValue("SD CARD", "not found", "insert a card");
    ui::footer("press: menu");
    return;
  }

  fileCount = flipper::listSubFiles(fileList, 24);

  if (fileCount == 0) {
    ui::statusBar("SUB-GHZ FILES", batteryText());
    ui::bigValue("SUB-GHZ FILES", "no .sub file", "put files in /subghz");
    ui::footer("press: menu");
    return;
  }
  drawSubFileList();
}

void sendSubFile() {
  flipper::SubSignal signal;
  String error;

  if (!flipper::loadSub(fileList[fileSel].c_str(), pulses, signal, error)) {
    ui::footer("error: " + error);
    return;
  }

  float mhz = (float)signal.freqHz / 1000000.0f;
  bool inBand = (mhz >= 300.0f && mhz <= 348.0f) || (mhz >= 387.0f && mhz <= 464.0f) ||
                (mhz >= 779.0f && mhz <= 928.0f);
  if (!inBand) {
    ui::footer(String(mhz, 2) + " MHz not supported");
    return;
  }

  // FSK needs the matching modem setup. A custom preset carries it; a plain
  // 2FSK preset does not, so sending it as OOK would only make noise.
  bool fsk = strstr(signal.preset, "2FSK") != nullptr;
  if (fsk && signal.customLen == 0) {
    ui::footer("FSK preset unsupported");
    return;
  }

  centerMHz = mhz;
  if (signal.customLen > 0) {
    cc1101::applyCustomPreset(signal.customData, signal.customLen);
  } else {
    cc1101::configureOokAsync();
  }
  cc1101::setAntennaPath(mhz);
  cc1101::tune(mhz);

  ui::progress(100, "sending " + String(signal.count) + " edges");
  cc1101::replayPulses(pulses, signal.count);
  cc1101::configureGfsk();

  drawSubFileList();
  String label = signal.protocol[0] ? String(signal.protocol) : String("RAW");
  ui::footer("sent " + String(mhz, 2) + " MHz " + label + (signal.truncated ? " (cut)" : ""));
}

void drawIrFileList() {
  ui::statusBar("IR FILES", batteryText());
  ui::listMenu(fileList, fileCount, fileSel, fileScroll, String(fileCount) + " files");
  ui::footer("turn: choose   press: open");
}

void drawIrSignalList() {
  ui::statusBar("IR SIGNALS", batteryText());
  ui::listMenu(irSignalList, irSignalCount, irSignalSel, irSignalScroll, "press: send");
  ui::footer("turn: choose   press: send");
}

void enterIrFiles() {
  app = A_IR_FILES;
  irStage = 0;
  fileSel = 0;
  fileScroll = 0;
  fileCount = 0;

  if (!ensureSd()) {
    ui::statusBar("IR FILES", batteryText());
    ui::bigValue("SD CARD", "not found", "insert a card");
    ui::footer("press: menu");
    return;
  }

  fileCount = flipper::listIrFiles(fileList, 24);

  if (fileCount == 0) {
    ui::statusBar("IR FILES", batteryText());
    ui::bigValue("IR FILES", "no .ir file", "put files in /ir");
    ui::footer("press: menu");
    return;
  }
  drawIrFileList();
}

void openIrFile() {
  currentIrPath = fileList[fileSel];
  irSignalCount = flipper::listIrSignals(currentIrPath.c_str(), irSignalList, 24);
  irSignalSel = 0;
  irSignalScroll = 0;
  irStage = 1;

  if (irSignalCount == 0) {
    ui::statusBar("IR SIGNALS", batteryText());
    ui::bigValue("IR FILE", "no signal", "empty or bad file");
    ui::footer("press: back");
    return;
  }
  drawIrSignalList();
}

void sendIrFileSignal() {
  String error;
  if (flipper::sendIrSignal(currentIrPath.c_str(), irSignalSel, error)) {
    ui::footer("sent " + irSignalList[irSignalSel]);
  } else {
    ui::footer("error: " + error);
  }
}

// ---------------------------------------------------------------- NFC

String hexBytes(const uint8_t* data, uint8_t len) {
  String out;
  for (uint8_t i = 0; i < len; ++i) {
    out += hex2(data[i]);
    if (i + 1 < len) out += ' ';
  }
  return out;
}

void showCard(const pn532::Card& card) {
  String sub = String(card.name) + "  SAK " + hex2(card.sak);
  ui::bigValue("NFC CARD", hexBytes(card.uid, card.uidLen), sub);
  ui::footer("press: menu   user: emulate");
}

void enterNfcRead() {
  app = A_NFC;
  lastNfcPoll = 0;
  ui::statusBar("NFC READ", batteryText());
  if (!pn532::present()) {
    ui::bigValue("NFC", "PN532 not found", "check the module");
    ui::footer("press: menu");
    return;
  }
  ui::bigValue("NFC READ", "hold a card", "A / B / FeliCa / Jewel");
  ui::footer("press: menu");
}

void serviceNfcRead() {
  if (!pn532::present()) return;
  if (millis() - lastNfcPoll < 700) return;
  lastNfcPoll = millis();

  pn532::Card card;
  if (!pn532::readCard(card)) {
    if (lastUidLen != 0) {
      lastUidLen = 0;
      ui::bigValue("NFC READ", "hold a card", "A / B / FeliCa / Jewel");
      ui::footer("press: menu");
    }
    return;
  }

  lastUidLen = card.uidLen;
  memcpy(lastUid, card.uid, card.uidLen);
  // Flipper .nfc files store the ATQA high byte first.
  lastAtqa[0] = card.atqa[1];
  lastAtqa[1] = card.atqa[0];
  lastSak = card.sak;
  strncpy(lastCardName, card.name, sizeof(lastCardName) - 1);
  lastCardName[sizeof(lastCardName) - 1] = 0;
  lastMifareType[0] = 0;
  if (card.type == pn532::CardType::Iso14443A) {
    if (card.sak == 0x08) {
      strcpy(lastCardType, "Mifare Classic");
      strcpy(lastMifareType, "1K");
    } else if (card.sak == 0x18) {
      strcpy(lastCardType, "Mifare Classic");
      strcpy(lastMifareType, "4K");
    } else if (card.sak == 0x09) {
      strcpy(lastCardType, "Mifare Classic");
      strcpy(lastMifareType, "MINI");
    } else if (card.sak == 0x00 && card.atqa[0] == 0x44 && card.atqa[1] == 0x00) {
      strcpy(lastCardType, "NTAG/Ultralight");
    } else {
      strcpy(lastCardType, "ISO14443-3A");
    }
  } else if (card.type == pn532::CardType::Iso14443B) {
    strcpy(lastCardType, "ISO14443-3B");
    memcpy(lastNfcAppData, card.appData, 4);
    memcpy(lastNfcProtocolInfo, card.protocolInfo, 3);
  } else if (card.type == pn532::CardType::Felica) {
    strcpy(lastCardType, "FeliCa");
  } else {
    strcpy(lastCardType, "Jewel");
  }
  showCard(card);
}

void enterNtag() {
  app = A_NTAG;
  ui::statusBar("NTAG PAGES", batteryText());
  if (!pn532::present()) {
    ui::bigValue("NTAG", "PN532 not found", "check the module");
    ui::footer("press: menu");
    return;
  }

  pn532::Card card;
  if (!pn532::readCard(card) || card.type != pn532::CardType::Iso14443A) {
    ui::bigValue("NTAG", "no ISO14443A", "hold an NTAG/Ultralight");
    ui::footer("press: read again");
    return;
  }

  uint8_t data[64];
  uint8_t len = 0;
  if (!pn532::readNtagPages(0, 16, data, len)) {
    ui::bigValue("NTAG", "read failed", "card may need auth");
    ui::footer("press: read again");
    return;
  }

  String lines[4];
  for (uint8_t r = 0; r < 4; ++r) {
    String s = "p" + String(r * 4) + ": ";
    for (uint8_t i = 0; i < 16; ++i) {
      uint8_t idx = (uint8_t)(r * 16 + i);
      if (idx >= len) break;
      s += hex2(data[idx]);
      s += ' ';
    }
    lines[r] = s;
  }
  ui::textScreen(lines, 4, 0, 10);
  ui::footer("press: read again");
}

void drawNfcFileList() {
  ui::statusBar("NFC FILES", batteryText());
  ui::listMenu(nfcFileList, nfcFileCount, nfcFileSel, nfcFileScroll,
               String(nfcFileCount) + " files");
  ui::footer("turn: choose   press: open");
}

void enterNfcFiles() {
  app = A_NFC_FILES;
  nfcStage = 0;
  nfcFileSel = 0;
  nfcFileScroll = 0;
  nfcFileCount = 0;

  if (!ensureSd()) {
    ui::statusBar("NFC FILES", batteryText());
    ui::bigValue("SD CARD", "not found", "insert a card");
    ui::footer("press: menu");
    return;
  }

  nfcFileCount = flipper::listNfcFiles(nfcFileList, 24);

  if (nfcFileCount == 0) {
    ui::statusBar("NFC FILES", batteryText());
    ui::bigValue("NFC FILES", "no .nfc file", "put files in /nfc");
    ui::footer("press: menu");
    return;
  }
  drawNfcFileList();
}

void openNfcFile() {
  nfc_file::Device device;
  String error;
  if (!flipper::loadNfcFile(nfcFileList[nfcFileSel].c_str(), device, error)) {
    ui::footer("error: " + error);
    return;
  }

  lastUidLen = device.uidLen;
  memcpy(lastUid, device.uid, device.uidLen);
  lastAtqa[0] = device.hasAtqa ? device.atqa[0] : 0;
  lastAtqa[1] = device.hasAtqa ? device.atqa[1] : 0;
  if (device.hasSak) lastSak = device.sak;
  memcpy(lastNfcAppData, device.appData, 4);
  memcpy(lastNfcProtocolInfo, device.protocolInfo, 3);
  strncpy(lastCardName, device.deviceType, sizeof(lastCardName) - 1);
  lastCardName[sizeof(lastCardName) - 1] = 0;

  lastMifareType[0] = 0;
  if (strcasecmp(device.deviceType, "Mifare Classic") == 0) {
    strcpy(lastCardType, "Mifare Classic");
    if (device.mifareType[0]) {
      strncpy(lastMifareType, device.mifareType, sizeof(lastMifareType) - 1);
      lastMifareType[sizeof(lastMifareType) - 1] = 0;
    } else if (device.sak == 0x08) {
      strcpy(lastMifareType, "1K");
    } else if (device.sak == 0x18) {
      strcpy(lastMifareType, "4K");
    } else if (device.sak == 0x09) {
      strcpy(lastMifareType, "MINI");
    } else {
      strcpy(lastMifareType, "1K");
    }
  } else {
    strncpy(lastCardType, device.deviceType, sizeof(lastCardType) - 1);
    lastCardType[sizeof(lastCardType) - 1] = 0;
  }

  nfcDetailCount = 0;
  nfcDetail[nfcDetailCount++] = String(device.deviceType);
  nfcDetail[nfcDetailCount++] = "UID " + hexBytes(device.uid, device.uidLen);
  if (device.hasAtqa) {
    nfcDetail[nfcDetailCount++] = "ATQA " + hex2(device.atqa[0]) + hex2(device.atqa[1]);
  }
  if (device.hasSak) nfcDetail[nfcDetailCount++] = "SAK " + hex2(device.sak);
  if (device.mifareType[0]) nfcDetail[nfcDetailCount++] = String("MIFARE ") + device.mifareType;
  if (device.hasBlock0) {
    nfcDetail[nfcDetailCount++] = "B0 " + hexBytes(device.block0, 8);
    nfcDetail[nfcDetailCount++] = "   " + hexBytes(device.block0 + 8, 8);
  }

  nfcStage = 1;
  ui::statusBar("NFC FILE", batteryText());
  ui::textScreen(nfcDetail, nfcDetailCount, 0, 10);
  ui::footer("press: emulate   hold: back");
}

bool stopEmulation() {
  input::poll();
  return input::takeEvent() != input::NONE;
}

void enterEmulate() {
  app = A_EMULATE;
  ui::statusBar("EMULATE UID", batteryText());
  if (lastUidLen == 0) {
    ui::bigValue("EMULATE", "no UID", "read a card or open a file");
    ui::footer("press: menu");
    return;
  }
  if (!pn532::present()) {
    ui::bigValue("EMULATE", "PN532 not found", "check the module");
    ui::footer("press: menu");
    return;
  }

  ui::bigValue("EMULATING", hexBytes(lastUid, lastUidLen), String(lastCardName));
  ui::footer("press: stop");
  pn532::emulateUid(lastUid, lastUidLen, 30000, stopEmulation);
  backToRoot();
}

constexpr size_t NFC_TEXT_SIZE = 20000;
constexpr uint16_t NTAG_MAX_PAGES = 231;
static uint8_t ntagPages[NTAG_MAX_PAGES * 4];

bool ntagTypeFromVersion(const uint8_t v[8], const char** typeName, uint16_t* totalPages) {
  uint8_t storage = v[6];
  if (storage == 0x0B || storage == 0x00) {
    *typeName = "Mifare Ultralight 11";
    *totalPages = 20;
    return true;
  }
  if (storage == 0x0E) {
    *typeName = "Mifare Ultralight 21";
    *totalPages = 41;
    return true;
  }
  if (storage == 0x0F) {
    *typeName = "NTAG213";
    *totalPages = 45;
    return true;
  }
  if (storage == 0x11) {
    *typeName = "NTAG215";
    *totalPages = 135;
    return true;
  }
  if (storage == 0x13) {
    *typeName = "NTAG216";
    *totalPages = 231;
    return true;
  }
  return false;
}

bool readNtagDump(uint8_t* pages, uint16_t totalPages) {
  uint8_t tmp[16];
  uint8_t len = 0;
  for (uint16_t start = 0; start + 4 <= totalPages; start = (uint16_t)(start + 4)) {
    len = 0;
    if (!pn532::readNtagPages((uint8_t)start, 4, tmp, len) || len < 16) return false;
    memcpy(pages + (size_t)start * 4, tmp, 16);
  }
  if (totalPages >= 4 && (totalPages / 4) * 4 < totalPages) {
    uint16_t start = (uint16_t)(totalPages - 4);
    len = 0;
    if (!pn532::readNtagPages((uint8_t)start, 4, tmp, len) || len < 16) return false;
    memcpy(pages + (size_t)start * 4, tmp, 16);
  }
  return true;
}

// Returns true when handled (saved or error shown). Returns false for an old
// Ultralight without GET_VERSION so the caller can fall back to ISO14443-3A.
bool saveNtagDump() {
  if (!pn532::present()) {
    ui::footer("PN532 not found");
    return true;
  }
  pn532::Card card;
  if (!pn532::readCard(card) || card.type != pn532::CardType::Iso14443A) {
    ui::footer("hold the NTAG on the antenna");
    return true;
  }

  uint8_t version[8];
  const char* typeName = nullptr;
  uint16_t total = 0;
  if (!pn532::readNtagVersion(version) || !ntagTypeFromVersion(version, &typeName, &total) ||
      total > NTAG_MAX_PAGES) {
    return false;
  }

  ui::statusBar("SAVE NFC", batteryText());
  ui::progress(20, "reading pages");
  if (!readNtagDump(ntagPages, total)) {
    ui::footer("NTAG read failed");
    return true;
  }
  ui::progress(80, "writing file");

  char* text = (char*)malloc(NFC_TEXT_SIZE);
  if (text == nullptr) {
    ui::footer("out of memory");
    return true;
  }
  uint8_t atqaFile[2] = {card.atqa[1], card.atqa[0]};
  size_t len = nfc_file::formatNtag(typeName, card.uid, card.uidLen, atqaFile, card.sak, version,
                                    ntagPages, total, total, text, NFC_TEXT_SIZE);
  String path = flipper::nextNfcPath("card");
  bool ok = len > 0 && path.length() > 0 && flipper::writeText(path.c_str(), text);
  free(text);
  if (ok) {
    ui::footer("saved " + path);
  } else {
    ui::footer(len == 0 ? "format failed" : "write failed");
  }
  return true;
}

void saveNfcFile() {
  drawMenu();
  if (!ensureSd()) {
    ui::footer("no SD card");
    return;
  }
  if (lastUidLen == 0) {
    ui::footer("read a card first");
    return;
  }

  // Flipper version 4 device types. NTAG/Ultralight gets a full page dump
  // when GET_VERSION works. Other cards that need card-specific data are
  // saved as ISO14443-3A (UID, ATQA, SAK). Jewel has no Flipper format.
  String type = lastCardType;
  if (type.length() == 0) type = "ISO14443-3A";
  if (type == "MIFARE Classic") type = "Mifare Classic";
  if (type == "NTAG/Ultralight") {
    if (saveNtagDump()) return;
    type = "ISO14443-3A";
  } else if (type == "ISO14443-4A") {
    type = "ISO14443-3A";
  }
  if (type == "FeliCa" || type == "Jewel") {
    ui::footer(type + " save unsupported");
    return;
  }

  nfc_file::Device dev;
  memset(&dev, 0, sizeof(dev));
  strncpy(dev.filetype, "Flipper NFC device", sizeof(dev.filetype) - 1);
  snprintf(dev.deviceType, sizeof(dev.deviceType), "%s", type.c_str());
  memcpy(dev.uid, lastUid, lastUidLen);
  dev.uidLen = lastUidLen;

  if (type == "ISO14443-3B") {
    memcpy(dev.appData, lastNfcAppData, 4);
    memcpy(dev.protocolInfo, lastNfcProtocolInfo, 3);
    dev.hasAppData = true;
    dev.hasProtocolInfo = true;
  } else {
    dev.atqa[0] = lastAtqa[0];
    dev.atqa[1] = lastAtqa[1];
    dev.hasAtqa = true;
    dev.sak = lastSak;
    dev.hasSak = true;
    if (type == "Mifare Classic") {
      const char* mt = lastMifareType[0] ? lastMifareType : "1K";
      snprintf(dev.mifareType, sizeof(dev.mifareType), "%s", mt);
    }
  }

  // A 4K Mifare Classic file has 256 block lines (about 15 KB).
  char* text = (char*)malloc(NFC_TEXT_SIZE);
  if (text == nullptr) {
    ui::footer("out of memory");
    return;
  }
  size_t len = nfc_file::format(dev, text, NFC_TEXT_SIZE);
  String path = flipper::nextNfcPath("card");
  bool ok = len > 0 && path.length() > 0 && flipper::writeText(path.c_str(), text);
  free(text);
  if (ok) {
    ui::footer("saved " + path);
  } else {
    ui::footer(len == 0 ? "format failed" : "write failed");
  }
}

void drawNfcWrite() {
  String lines[6];
  lines[0] = "Write NDEF text:";
  lines[1] = "";
  lines[2] = NFC_TEXT_PRESETS[nfcWriteIdx];
  lines[3] = "";
  lines[4] = "Hold an NTAG on the back,";
  lines[5] = "then press.";

  ui::statusBar("NTAG WRITE", batteryText());
  ui::textScreen(lines, 6, 0, 10);
  ui::footer("turn: text   press: write");
}

void enterNfcWrite() {
  app = A_NFC_WRITE;
  ui::statusBar("NTAG WRITE", batteryText());
  if (!pn532::present()) {
    ui::bigValue("NTAG", "PN532 not found", "check the module");
    ui::footer("press: menu");
    return;
  }
  drawNfcWrite();
}

uint8_t makeNdefTextTlv(const char* text, uint8_t* out, uint8_t outSize) {
  size_t tlen = strlen(text);
  if (tlen > 120) tlen = 120;

  uint8_t payloadLen = (uint8_t)(3 + tlen);  // status + "en" + text
  uint8_t recordLen = (uint8_t)(4 + payloadLen);
  uint8_t padded = (uint8_t)(((2 + recordLen + 1) + 3) & ~3);
  if (padded > outSize) return 0;

  uint8_t n = 0;
  out[n++] = 0x03;        // NDEF message TLV
  out[n++] = recordLen;
  out[n++] = 0xD1;        // MB, ME, short record, well known
  out[n++] = 0x01;        // type length
  out[n++] = payloadLen;
  out[n++] = 'T';         // text record
  out[n++] = 0x02;        // status: UTF-8, 2 byte language code
  out[n++] = 'e';
  out[n++] = 'n';
  memcpy(out + n, text, tlen);
  n += (uint8_t)tlen;
  out[n++] = 0xFE;  // terminator TLV
  while (n < padded) out[n++] = 0x00;
  return n;
}

void doNfcWrite() {
  pn532::Card card;
  if (!pn532::readCard(card) || card.type != pn532::CardType::Iso14443A) {
    ui::footer("no ISO14443A card");
    return;
  }

  uint8_t tlv[160];
  uint8_t len = makeNdefTextTlv(NFC_TEXT_PRESETS[nfcWriteIdx], tlv, sizeof(tlv));
  if (len == 0) {
    ui::footer("text too long");
    return;
  }

  if (pn532::writeNtagPages(4, tlv, len)) {
    ui::footer("written " + String(len) + " bytes");
  } else {
    ui::footer("write failed");
  }
}

void enterNfcInfo() {
  app = A_NFC_INFO;
  String lines[4];
  lines[0] = "125 kHz is not supported.";
  lines[1] = "This board has a PN532.";
  lines[2] = "PN532 reads 13.56 MHz only.";
  lines[3] = "125 kHz needs an extra reader.";
  ui::statusBar("NFC INFO", batteryText());
  ui::textScreen(lines, 4, 0, 10);
  ui::footer("press: menu");
}

// ---------------------------------------------------------------- 2.4 GHz

bool nrfSampleRpd() {
  digitalWrite(PIN_NRF_CE, HIGH);
  delayMicroseconds(170);
  bool hit = nrf24::rpd();
  digitalWrite(PIN_NRF_CE, LOW);
  return hit;
}

void drawNrfScan() {
  ui::nrfFrame(nrfChannel, 0);
  ui::nrfBars(nrfHits, nrf24::CHANNEL_COUNT, NRF_SAMPLES, nrfChannel);
  ui::footer("turn: channel   hold: back");
}

void enterNrfScan() {
  app = A_NRF_SCAN;
  ui::statusBar("2.4 GHz SCAN", batteryText());

  if (!nrf24::begin()) {
    ui::bigValue("nRF24", "not found", "connect the module");
    ui::footer("press: menu");
    return;
  }

  nrf24::stopListening();
  nrf24::setAutoAck(false);
  nrf24::setCrc(false);
  nrf24::setDataRate(1);  // 2 Mbps
  nrf24::setPower(0);
  nrf24::setAddressWidth(2);
  nrf24::openReadingPipe(0, 0x00AAULL);
  nrf24::startListening();

  memset(nrfHits, 0, sizeof(nrfHits));
  lastNrfSweep = 0;
  drawNrfScan();
}

void serviceNrfScan(int steps) {
  if (steps != 0) {
    int c = (int)nrfChannel + steps;
    if (c < 0) c = 0;
    if (c > 125) c = 125;
    nrfChannel = (uint8_t)c;
    drawNrfScan();
    return;
  }

  if (millis() - lastNrfSweep < 60) return;
  lastNrfSweep = millis();

  for (uint8_t ch = 0; ch < nrf24::CHANNEL_COUNT; ++ch) {
    nrf24::setChannel(ch);
    uint8_t hits = 0;
    for (uint8_t s = 0; s < NRF_SAMPLES; ++s) {
      if (nrfSampleRpd()) hits++;
    }
    nrfHits[ch] = hits;
  }

  drawNrfScan();
}

void drawNrfSniff() {
  String lines[6];
  lines[0] = "ch " + String(nrfChannel) + "  " + String(2400 + nrfChannel) + " MHz";
  lines[1] = "addr " + String(NRF_SNIFF_LABEL[nrfAddrIdx]) + "  2 Mbps";
  lines[2] = "packets " + String(nrfPackets);
  lines[3] = nrfLastHex.substring(0, 24);
  lines[4] = nrfLastHex.substring(24, 48);
  lines[5] = nrfLastHex.substring(48, 72);

  ui::statusBar("2.4 GHz SNIFF", batteryText());
  ui::textScreen(lines, 6, 0, 10);
  ui::footer("turn: channel   press: addr");
}

void enterNrfSniff() {
  app = A_NRF_SNIFF;
  nrfPackets = 0;
  nrfLastHex = "waiting for packets";
  ui::statusBar("2.4 GHz SNIFF", batteryText());

  if (!nrf24::begin()) {
    ui::bigValue("nRF24", "not found", "connect the module");
    ui::footer("press: menu");
    return;
  }

  nrf24::stopListening();
  nrf24::setAutoAck(false);
  nrf24::setCrc(false);
  nrf24::setDataRate(1);
  nrf24::setAddressWidth(2);
  nrf24::setPayloadSize(32);
  nrf24::setChannel(nrfChannel);
  nrf24::openReadingPipe(0, NRF_SNIFF_ADDR[nrfAddrIdx]);
  nrf24::flushRx();
  nrf24::startListening();
  drawNrfSniff();
}

void serviceNrfSniff(int steps) {
  if (steps != 0) {
    int c = (int)nrfChannel + steps;
    if (c < 0) c = 0;
    if (c > 125) c = 125;
    nrfChannel = (uint8_t)c;

    nrf24::stopListening();
    nrf24::setChannel(nrfChannel);
    nrf24::flushRx();
    nrf24::startListening();
    drawNrfSniff();
    return;
  }

  uint8_t buffer[32];
  bool got = false;

  while (nrf24::available()) {
    nrf24::readPayload(buffer, 32);
    nrfPackets++;
    got = true;
  }
  if (!got) return;

  nrfLastHex = "";
  for (uint8_t i = 0; i < 24; ++i) {
    nrfLastHex += hex2(buffer[i]);
    if (i + 1 < 24) nrfLastHex += ' ';
  }
  drawNrfSniff();
}

void enterNrfSend() {
  app = A_NRF_SEND;
  ui::statusBar("2.4 GHz SEND", batteryText());

  if (!nrf24::begin()) {
    ui::bigValue("nRF24", "not found", "connect the module");
    ui::footer("press: menu");
    return;
  }

  nrf24::stopListening();
  nrf24::setAutoAck(true);
  nrf24::setCrc(true);
  nrf24::setDataRate(1);
  nrf24::setAddressWidth(5);
  nrf24::setPayloadSize(32);
  nrf24::setChannel(nrfChannel);
  nrf24::openWritingPipe(0xE7E7E7E7E7ULL);

  uint8_t payload[32];
  for (uint8_t i = 0; i < 32; ++i) payload[i] = i;

  bool ok = nrf24::send(payload, 32);
  ui::bigValue("SEND ch " + String(nrfChannel), ok ? "TX done" : "no ACK",
               "addr E7E7E7E7E7");
  ui::footer("press: send again   hold: back");
}

void enterNrfInfo() {
  app = A_NRF_INFO;
  String lines[5];
  lines[0] = "nRF24 is not on the board.";
  lines[1] = "Connect a module:";
  lines[2] = "CS 44  CE 43  VCC 3V3";
  lines[3] = "SCK 11  MISO 10  MOSI 9";
  lines[4] = "2.4 GHz, ch 0-125.";

  ui::statusBar("2.4 GHz INFO", batteryText());
  ui::textScreen(lines, 5, 0, 10);
  ui::footer("press: menu");
}

// ---------------------------------------------------------------- IR

void enterIrTx() {
  app = A_IR_TX;
  sel = 0;
  scroll = 0;
  ui::statusBar("IR SEND", batteryText());
  ui::listMenu(IR_PRESET_NAMES, IR_PRESET_COUNT, sel, scroll, "NEC 38 kHz");
  ui::footer("turn: choose   press: send");
}

void sendPreset() {
  if (sel >= IR_PRESET_COUNT) return;
  ir::sendNec(IR_PRESET_ADDR[sel], IR_PRESET_CMD[sel]);
  ui::footer("sent " + String(IR_PRESET_NAMES[sel]));
}

void sendLearned() {
  if (learnedIsRaw && haveLearnedRaw) {
    ir::sendRaw(38000, learnedRaw, learnedRawCount);
    ui::footer("sent raw signal");
    return;
  }
  if (!haveLearnedCode) {
    ui::footer("learn a code first");
    return;
  }
  ir::sendLearned(learnedCode);
  ui::footer("sent learned code");
}

void saveLearnedIr() {
  drawMenu();
  if (!ensureSd()) {
    ui::footer("no SD card");
    return;
  }

  String path = flipper::nextIrPath("learned");
  if (path.length() == 0) {
    ui::footer("no free file name");
    return;
  }

  if (learnedIsRaw && haveLearnedRaw) {
    String text = "Filetype: IR signals file\nVersion: 1\n#\nname: Learned\ntype: raw\n"
                  "frequency: 38000\nduty_cycle: 0.330000\ndata:";
    for (uint16_t i = 0; i < learnedRawCount; ++i) {
      text += ' ';
      text += String(learnedRaw[i]);
    }
    text += '\n';
    ui::footer(flipper::writeText(path.c_str(), text.c_str()) ? ("saved " + path)
                                                            : String("write failed"));
    return;
  }

  if (!haveLearnedCode) {
    ui::footer("learn a code first");
    return;
  }

  const char* proto = "NEC";
  if (learnedCode.protocol == ir::PROTO_NECEXT) {
    proto = "NECext";
  } else if (learnedCode.protocol == ir::PROTO_SAMSUNG32) {
    proto = "Samsung32";
  }

  char text[256];
  uint16_t addr = learnedCode.address;
  uint16_t cmd = learnedCode.command;
  snprintf(text, sizeof(text),
           "Filetype: IR signals file\nVersion: 1\n#\nname: Learned\ntype: parsed\n"
           "protocol: %s\naddress: %02X %02X 00 00\ncommand: %02X %02X 00 00\n",
           proto, (unsigned)(addr & 0xFF), (unsigned)((addr >> 8) & 0xFF),
           (unsigned)(cmd & 0xFF), (unsigned)((cmd >> 8) & 0xFF));

  ui::footer(flipper::writeText(path.c_str(), text) ? ("saved " + path) : String("write failed"));
}

void enterIrRx() {
  app = A_IR_RX;
  irLineCount = 0;
  irLearnRawMode = false;
  ir::startLearn();
  ui::statusBar("IR LEARN", batteryText());
  ui::textScreen(irLines, irLineCount, 0, 10);
  ui::footer("point a remote here   press: menu");
}

void enterIrRawLearn() {
  app = A_IR_RX;
  irLineCount = 0;
  irLearnRawMode = true;
  ir::startRawLearn();
  ui::statusBar("IR LEARN RAW", batteryText());
  ui::textScreen(irLines, irLineCount, 0, 10);
  ui::footer("point a remote here   press: menu");
}

void serviceIrRx() {
  if (irLearnRawMode) {
    static uint16_t capture[512];
    uint16_t capCount = 0;
    if (!ir::takeRawLearn(capture, 512, capCount)) return;
    if (capCount > 512) capCount = 512;
    memcpy(learnedRaw, capture, (size_t)capCount * sizeof(uint16_t));
    learnedRawCount = capCount;
    haveLearnedRaw = true;
    learnedIsRaw = true;
    irLines[0] = "RAW " + String(capCount) + " timings";
    irLineCount = 1;
    ui::textScreen(irLines, irLineCount, 0, 10);
    ui::footer("learned raw   press: menu");
    return;
  }

  ir::Learned code;
  if (!ir::takeLearned(code)) return;

  haveLearnedCode = true;
  learnedIsRaw = false;
  learnedCode = code;

  const char* proto = "NEC";
  if (code.protocol == ir::PROTO_NECEXT) {
    proto = "NECext";
  } else if (code.protocol == ir::PROTO_SAMSUNG32) {
    proto = "Samsung32";
  }

  String a = String(code.address, HEX);
  a.toUpperCase();
  String c = String(code.command, HEX);
  c.toUpperCase();

  for (uint8_t i = 9; i > 0; --i) irLines[i] = irLines[i - 1];
  irLines[0] = String(proto) + "  " + a + ":" + c;
  if (irLineCount < 10) ++irLineCount;

  ui::textScreen(irLines, irLineCount, 0, 10);
  ui::footer("saved   press: menu");
}

// ---------------------------------------------------------------- WiFi

void drawWifiList() {
  ui::statusBar("WIFI", batteryText());
  if (wifiCount == 0) {
    ui::bigValue("WIFI", "no network", "hold: rescan");
  } else {
    ui::listMenu(wifiLines, wifiCount, wifiSel, wifiScroll, String(wifiCount) + " networks");
  }
  ui::footer("turn: choose   press: detail");
}

void drawWifiDetail() {
  const wifiscan::Network& net = wifiNets[wifiSel];

  String lines[5];
  lines[0] = net.ssid;
  lines[1] = "RSSI " + String(net.rssi) + " dBm  ch " + String(net.channel);
  lines[2] = "auth " + String(net.auth);
  lines[3] = "MAC  " + String(net.bssid);
  lines[4] = "channels 1-13 (AP count)";

  ui::statusBar("WIFI DETAIL", batteryText());
  ui::textScreen(lines, 5, 0, 10);

  uint8_t counts[13] = {0};
  for (uint8_t i = 0; i < wifiCount; ++i) {
    uint8_t ch = wifiNets[i].channel;
    if (ch >= 1 && ch <= 13) counts[ch - 1]++;
  }
  ui::channelBars(counts, 13, (uint8_t)(net.channel - 1));
  ui::footer("press: back");
}

void enterWifi() {
  app = A_WIFI;
  wifiCount = 0;
  wifiSel = 0;
  wifiScroll = 0;
  wifiStage = 0;
  ui::statusBar("WIFI", batteryText());
  ui::bigValue("WIFI SCAN", "scanning", "2.4 / 5 GHz");
  wifiCount = wifiscan::scan(wifiNets, WIFI_MAX);

  for (uint8_t i = 0; i < wifiCount; ++i) {
    String ssid = wifiNets[i].ssid;
    if (ssid.length() > 16) ssid = ssid.substring(0, 16);
    wifiLines[i] = ssid + "  " + String(wifiNets[i].rssi) + "  ch" + String(wifiNets[i].channel);
  }
  drawWifiList();
}

void serviceWifi(int steps) {
  if (wifiStage != 0) return;
  if (steps != 0 && wifiCount > 0) {
    int s = (int)wifiSel + steps;
    if (s < 0) s = 0;
    if (s > (int)wifiCount - 1) s = wifiCount - 1;
    wifiSel = (uint8_t)s;
    if (wifiSel < wifiScroll) wifiScroll = wifiSel;
    if (wifiSel >= wifiScroll + 5) wifiScroll = (uint8_t)(wifiSel - 4);
    drawWifiList();
  }
}

// ---------------------------------------------------------------- Audio

const uint16_t TONE_HZ[] = {440, 880, 1320, 1760, 2200};
constexpr uint8_t TONE_COUNT = 5;

void enterTone() {
  app = A_TONE;
  toneIdx = 0;
  ui::statusBar("SPEAKER", batteryText());
  ui::bigValue("SPEAKER", String(TONE_HZ[toneIdx]) + " Hz", "press: beep  turn: pitch");
  ui::footer("turn: pitch   press: beep");
}

void enterMic() {
  app = A_MIC;
  lastMic = 0;
  ui::statusBar("MIC LEVEL", batteryText());
  ui::progress(0, "listening");
  ui::footer("hold: back");
}

void serviceMic() {
  if (millis() - lastMic < 80) return;
  lastMic = millis();
  uint8_t level = audio::micLevel();
  ui::progress(level, "level " + String(level) + "%");
  ui::footer("hold: back");
}

// ---------------------------------------------------------------- BLE

void drawBle() {
  ui::statusBar("BLE", batteryText());
  if (bleCount == 0) {
    ui::bigValue("BLE", "no device", "press: scan again");
  } else {
    ui::textScreen(bleLines, bleCount, bleScroll, 10);
  }
  ui::footer("turn: scroll   press: scan");
}

void enterBle() {
  app = A_BLE;
  bleCount = 0;
  bleScroll = 0;
  ui::statusBar("BLE", batteryText());
  ui::bigValue("BLE SCAN", "scanning", "3 seconds");

  ble_scan::Device found[BLE_MAX];
  uint8_t n = ble_scan::scan(found, BLE_MAX, 3);
  bleCount = n;
  for (uint8_t i = 0; i < n; ++i) {
    bleDevices[i] = found[i];
    String name = found[i].name[0] ? String(found[i].name) : String(found[i].address);
    if (name.length() > 22) name = name.substring(0, 22);
    bleLines[i] = name + "  " + String(found[i].rssi);
  }
  drawBle();
}

void serviceBle(int steps) {
  if (steps == 0 || bleCount == 0) return;
  int s = (int)bleScroll + steps;
  if (s < 0) s = 0;
  if (s > (int)bleCount - 1) s = bleCount - 1;
  bleScroll = (uint8_t)s;
  ui::textScreen(bleLines, bleCount, bleScroll, 10);
}

// ---------------------------------------------------------------- Files

String entryName() {
  String name = fileList[fileSel];
  if (name.endsWith("/")) name.remove(name.length() - 1);
  return name;
}

String fileFullPath() {
  return (fileDir == "/" ? String("/") : fileDir + "/") + entryName();
}

void drawFileList() {
  ui::statusBar("FILES", batteryText());
  ui::listMenu(fileList, fileCount, fileSel, fileScroll, fileDir);
  ui::footer("press: open   user: up");
}

void enterFilesDir(const char* dir) {
  app = A_FILES;
  fileDir = dir;
  fileStage = 0;
  fileSel = 0;
  fileScroll = 0;
  fileCount = 0;

  if (!ensureSd()) {
    ui::statusBar("FILES", batteryText());
    ui::bigValue("SD CARD", "not found", "insert a card");
    ui::footer("press: menu");
    return;
  }

  fileCount = flipper::listDir(fileDir.c_str(), fileList, fileIsDir, 24);
  for (uint8_t i = 0; i < fileCount; ++i) {
    if (fileIsDir[i]) fileList[i] += "/";
  }
  if (fileCount == 0) {
    ui::statusBar("FILES", batteryText());
    ui::bigValue("FILES", "empty folder", fileDir);
    ui::footer("user: up");
    return;
  }
  drawFileList();
}

void enterFiles() { enterFilesDir("/"); }

void filesUp() {
  if (fileDir == "/" || fileDir.length() == 0) {
    backToRoot();
    return;
  }
  int slash = fileDir.lastIndexOf('/');
  if (slash <= 0) {
    enterFilesDir("/");
  } else {
    enterFilesDir(fileDir.substring(0, slash).c_str());
  }
}

void openFileEntry() {
  if (fileIsDir[fileSel]) {
    String next = (fileDir == "/" ? String("/") : fileDir + "/") + entryName();
    enterFilesDir(next.c_str());
    return;
  }

  String path = fileFullPath();
  uint32_t size = flipper::fileSize(path.c_str());

  String lines[5];
  lines[0] = fileList[fileSel];
  lines[1] = String(size) + " bytes";
  lines[2] = path;
  lines[3] = "";
  lines[4] = "press: delete   hold: back";

  fileStage = 1;
  ui::statusBar("FILE", batteryText());
  ui::textScreen(lines, 5, 0, 10);
  ui::footer("press: delete   hold: back");
}

void deleteFileEntry() {
  String path = fileFullPath();
  bool ok = flipper::deleteFile(path.c_str());
  enterFilesDir(fileDir.c_str());
  if (ok) ui::footer("deleted");
  else ui::footer("delete failed");
}

// ---------------------------------------------------------------- Info

void drawInfo() {
  cc1101::Status s = cc1101::status();
  uint32_t fw = 0;
  bool nfc = pn532::present() && pn532::firmwareVersion(fw);

  String lines[7];
  lines[0] = String(FW_NAME);
  lines[1] = "FW " FW_VERSION "   CC1101 0x" + hex2(s.version);
  lines[2] = nfc ? ("PN532 0x" + String(fw, HEX)) : String("PN532 not found");
  lines[3] = flipper::mounted() ? ("SD " + String(flipper::cardSizeMB()) + " MB")
                                : String("SD not mounted");
  lines[4] = "Band " + String(BAND_LABEL[bandIdx]) + " MHz";
  lines[5] = battery::present()
                 ? ("Batt " + String(battery::millivolts() / 1000.0f, 2) + " V  " +
                    String(battery::percent()) + "%")
                 : String("Batt gauge not found");
  lines[6] = "Chg " + charger::statusText();

  ui::statusBar("INFO", batteryText());
  ui::infoScreen(lines, 7);
  ui::footer("press: menu");
}

void enterInfo() {
  app = A_INFO;
  lastInfo = 0;
  drawInfo();
}

// ---------------------------------------------------------------- Power

void powerOff() {
  ui::bigValue("POWER", "off", "press again to wake");
  delay(700);
  digitalWrite(PIN_PWR_EN, LOW);
  while (true) delay(1000);
}

void goToSleep() {
  ui::bigValue("SLEEP", "bye", "press the wheel to wake");
  delay(300);
  digitalWrite(PIN_PWR_EN, LOW);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_ENC_KEY, 0);
  esp_deep_sleep_start();
}

// ---------------------------------------------------------------- Menu

void enterPwnagotchi() {
  app = A_PWN;
  pwnagotchi::enter();
  ui::statusBar("PWNAGOTCHI", batteryText());
  pwnagotchi::draw();
  ui::footer("turn: attack   press: toggle   hold: back");
}

void menuSelect() {
  if (path == P_ROOT) {
    switch (sel) {
      case 0:
        path = P_SUBGHZ;
        setMenuForPath();
        drawMenu();
        break;
      case 1:
        path = P_NRF;
        setMenuForPath();
        drawMenu();
        break;
      case 2:
        path = P_NFC;
        setMenuForPath();
        drawMenu();
        break;
      case 3:
        path = P_IR;
        setMenuForPath();
        drawMenu();
        break;
      case 4:
        enterWifi();
        break;
      case 5:
        enterBle();
        break;
      case 6:
        enterFiles();
        break;
      case 7:
        path = P_LED;
        setMenuForPath();
        drawMenu();
        break;
      case 8:
        path = P_SETTINGS;
        setMenuForPath();
        drawMenu();
        break;
      case 9:
        enterInfo();
        break;
      case 10:
        enterPwnagotchi();
        break;
      case 11:
        powerOff();
        break;
      default:
        break;
    }
    return;
  }

  if (path == P_SUBGHZ) {
    switch (sel) {
      case 0:
        enterSpectrum();
        break;
      case 1:
        enterAnalyzer();
        break;
      case 2:
        enterListen();
        break;
      case 3:
        enterRecord();
        break;
      case 4:
        cycleBand();
        drawMenu();
        break;
      case 5:
        enterSubFiles();
        break;
      case 6:
        saveRecord();
        break;
      default:
        backToRoot();
        break;
    }
    return;
  }

  if (path == P_IR) {
    switch (sel) {
      case 0:
        enterIrTx();
        break;
      case 1:
        sendLearned();
        break;
      case 2:
        enterIrRx();
        break;
      case 3:
        enterIrRawLearn();
        break;
      case 4:
        saveLearnedIr();
        break;
      case 5:
        enterIrFiles();
        break;
      default:
        backToRoot();
        break;
    }
    return;
  }

  if (path == P_NRF) {
    switch (sel) {
      case 0:
        enterNrfScan();
        break;
      case 1:
        enterNrfSniff();
        break;
      case 2:
        enterNrfSend();
        break;
      case 3:
        enterNrfInfo();
        break;
      default:
        backToRoot();
        break;
    }
    return;
  }

  if (path == P_NFC) {
    switch (sel) {
      case 0:
        enterNfcRead();
        break;
      case 1:
        enterNtag();
        break;
      case 2:
        enterNfcWrite();
        break;
      case 3:
        saveNfcFile();
        break;
      case 4:
        enterNfcFiles();
        break;
      case 5:
        enterEmulate();
        break;
      case 6:
        enterNfcInfo();
        break;
      default:
        backToRoot();
        break;
    }
    return;
  }

  if (path == P_LED) {
    if (sel < 4) {
      settings::data.ledMode = sel;
      leds::setMode(sel);
      settings::save();
      drawMenu();
    } else {
      backToRoot();
    }
    return;
  }

  if (path == P_SETTINGS) {
    if (sel == 0) {
      cycleBrightness();
      drawMenu();
    } else if (sel == 1) {
      cycleBand();
      drawMenu();
    } else if (sel == 2) {
      settings::data.sound = settings::data.sound ? 0 : 1;
      settings::save();
      click();
      drawMenu();
    } else if (sel == 3) {
      settings::data.autoOff = (uint8_t)((settings::data.autoOff + 1) % settings::AUTO_OFF_COUNT);
      settings::save();
      drawMenu();
    } else if (sel == 4) {
      enterTone();
    } else if (sel == 5) {
      enterMic();
    } else {
      backToRoot();
    }
  }
}

void menuLoop(int steps, input::Event ev) {
  if (steps != 0) {
    int s = (int)sel + steps;
    if (s < 0) s = 0;
    if (s >= (int)menuCount) s = (int)menuCount - 1;
    sel = (uint8_t)s;
    if (sel < scroll) scroll = sel;
    if (sel >= scroll + MENU_ROWS) scroll = (uint8_t)(sel - MENU_ROWS + 1);
    drawMenu();
  }

  if (ev == input::ENC_KEY_SHORT) {
    click();
    menuSelect();
  } else if (ev == input::USER_KEY_SHORT && path != P_ROOT) {
    backToRoot();
  }
}

bool isBackEvent(input::Event ev) {
  return ev == input::ENC_KEY_SHORT || ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT;
}

}  // namespace

void setup() {
  // Power latch: must be high for the CC1101, LEDs, IR and speaker amp.
  pinMode(PIN_PWR_EN, OUTPUT);
  digitalWrite(PIN_PWR_EN, HIGH);

  Serial.begin(115200);

  // Keep every chip on the shared bus deselected while it starts up.
  pinMode(PIN_LCD_CS, OUTPUT);
  digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_CC_CS, OUTPUT);
  digitalWrite(PIN_CC_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);

  spi.begin(PIN_SPI_SCLK, PIN_SPI_MISO, PIN_SPI_MOSI, -1);
  delay(50);

  cc1101::begin();
  ui::begin();
  settings::begin();
  ui::backlight(settings::data.brightness);

  battery::begin();
  input::begin();
  ir::begin();
  audio::begin();
  leds::begin();
  pn532::begin();
  flipper::begin();
  pwnagotchi::begin();

  bandIdx = settings::data.bandIdx;
  centerMHz = (BAND_LO[bandIdx] + BAND_HI[bandIdx]) / 2.0f;
  applyBand();

  pulses = (uint16_t*)ps_malloc(MAX_PULSES * sizeof(uint16_t));
  if (pulses == nullptr) pulses = (uint16_t*)malloc(MAX_PULSES * sizeof(uint16_t));
  if (pulses == nullptr) Serial.println("[fw] pulse buffer allocation failed");

  leds::setMode(settings::data.ledMode);

  ui::splash();
  delay(1200);

  lastActivity = millis();
  setMenuForPath();
  drawMenu();

  Serial.printf("[fw] %s v%s, CC1101 %s (0x%02X), PN532 %s\n", FW_NAME, FW_VERSION,
                cc1101::chipPresent() ? "found" : "missing", cc1101::status().version,
                pn532::present() ? "found" : "missing");
}

void loop() {
  input::poll();
  int steps = input::takeEncoderSteps();
  input::Event ev = input::takeEvent();

  leds::update(battery::percent());

  if (steps != 0 || ev != input::NONE) lastActivity = millis();
  {
    uint8_t ao = settings::data.autoOff;
    if (ao > 0 && app != A_EMULATE &&
        millis() - lastActivity > (uint32_t)settings::AUTO_OFF_SECONDS[ao] * 1000UL) {
      goToSleep();
    }
  }

  switch (app) {
    case A_MENU:
      menuLoop(steps, ev);
      break;

    case A_SPECTRUM:
      if (isBackEvent(ev)) {
        backToRoot();
      } else {
        serviceSpectrum(steps);
      }
      break;

    case A_ANALYZER:
      if (isBackEvent(ev)) {
        backToRoot();
      } else {
        serviceAnalyzer(steps);
      }
      break;

    case A_LISTEN:
      if (isBackEvent(ev)) {
        backToRoot();
      } else {
        serviceListen(steps);
      }
      break;

    case A_RECORD:
      if (ev == input::ENC_KEY_LONG) {
        backToRoot();
      } else if (ev == input::ENC_KEY_SHORT) {
        doRecord();
      } else if (ev == input::USER_KEY_SHORT) {
        doReplay();
      }
      break;

    case A_SUB_FILES:
      if (steps != 0 && fileCount > 0) {
        moveSelection(steps, fileSel, fileScroll, fileCount);
        drawSubFileList();
      }
      if (ev == input::ENC_KEY_SHORT) {
        if (fileCount > 0) {
          sendSubFile();
        } else {
          backToRoot();
        }
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      }
      break;

    case A_IR_FILES:
      if (irStage == 0) {
        if (steps != 0 && fileCount > 0) {
          moveSelection(steps, fileSel, fileScroll, fileCount);
          drawIrFileList();
        }
        if (ev == input::ENC_KEY_SHORT) {
          if (fileCount > 0) {
            openIrFile();
          } else {
            backToRoot();
          }
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          backToRoot();
        }
      } else {
        if (steps != 0 && irSignalCount > 0) {
          moveSelection(steps, irSignalSel, irSignalScroll, irSignalCount);
          drawIrSignalList();
        }
        if (ev == input::ENC_KEY_SHORT) {
          if (irSignalCount > 0) {
            sendIrFileSignal();
          } else {
            irStage = 0;
            drawIrFileList();
          }
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          irStage = 0;
          drawIrFileList();
        }
      }
      break;

    case A_NFC:
      if (ev == input::ENC_KEY_SHORT) {
        lastNfcPoll = 0;
      } else if (ev == input::ENC_KEY_LONG) {
        backToRoot();
      } else if (ev == input::USER_KEY_SHORT) {
        if (lastUidLen > 0) {
          enterEmulate();
        } else {
          backToRoot();
        }
      } else {
        serviceNfcRead();
      }
      break;

    case A_NTAG:
      if (ev == input::ENC_KEY_SHORT) {
        enterNtag();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      }
      break;

    case A_NFC_FILES:
      if (nfcStage == 0) {
        if (steps != 0 && nfcFileCount > 0) {
          moveSelection(steps, nfcFileSel, nfcFileScroll, nfcFileCount);
          drawNfcFileList();
        }
        if (ev == input::ENC_KEY_SHORT) {
          if (nfcFileCount > 0) {
            openNfcFile();
          } else {
            backToRoot();
          }
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          backToRoot();
        }
      } else {
        if (ev == input::ENC_KEY_SHORT) {
          enterEmulate();
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          nfcStage = 0;
          drawNfcFileList();
        }
      }
      break;

    case A_EMULATE:
      if (ev != input::NONE) backToRoot();
      break;

    case A_NFC_INFO:
      if (ev != input::NONE) backToRoot();
      break;

    case A_IR_TX:
      if (steps != 0) {
        int s = (int)sel + steps;
        if (s < 0) s = 0;
        if (s >= (int)IR_PRESET_COUNT) s = (int)IR_PRESET_COUNT - 1;
        sel = (uint8_t)s;
        ui::listMenu(IR_PRESET_NAMES, IR_PRESET_COUNT, sel, 0, "NEC 38 kHz");
        ui::footer("turn: choose   press: send");
      }
      if (ev == input::ENC_KEY_SHORT) {
        sendPreset();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      }
      break;

    case A_IR_RX:
      if (ev != input::NONE) {
        ir::stopLearn();
        backToRoot();
      } else {
        serviceIrRx();
      }
      break;

    case A_WIFI:
      if (wifiStage == 0) {
        if (ev == input::ENC_KEY_SHORT) {
          if (wifiCount > 0) {
            wifiStage = 1;
            drawWifiDetail();
          }
        } else if (ev == input::ENC_KEY_LONG) {
          enterWifi();
        } else if (ev == input::USER_KEY_SHORT) {
          backToRoot();
        } else {
          serviceWifi(steps);
        }
      } else {
        if (ev != input::NONE) {
          wifiStage = 0;
          drawWifiList();
        }
      }
      break;

    case A_BLE:
      if (ev == input::ENC_KEY_SHORT) {
        enterBle();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      } else {
        serviceBle(steps);
      }
      break;

    case A_FILES:
      if (fileStage == 0) {
        if (ev == input::ENC_KEY_SHORT) {
          if (fileCount > 0) {
            openFileEntry();
          } else {
            filesUp();
          }
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          filesUp();
        } else if (steps != 0 && fileCount > 0) {
          moveSelection(steps, fileSel, fileScroll, fileCount);
          drawFileList();
        }
      } else {
        if (ev == input::ENC_KEY_SHORT) {
          deleteFileEntry();
        } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
          fileStage = 0;
          drawFileList();
        }
      }
      break;

    case A_NFC_WRITE:
      if (ev == input::ENC_KEY_SHORT) {
        doNfcWrite();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      } else if (steps != 0) {
        int idx = ((int)nfcWriteIdx + steps) % (int)NFC_TEXT_PRESET_COUNT;
        if (idx < 0) idx += NFC_TEXT_PRESET_COUNT;
        nfcWriteIdx = (uint8_t)idx;
        drawNfcWrite();
      }
      break;

    case A_TONE:
      if (ev == input::ENC_KEY_SHORT) {
        audio::beep(TONE_HZ[toneIdx], 160);
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      } else if (steps != 0) {
        int t = ((int)toneIdx + steps) % (int)TONE_COUNT;
        if (t < 0) t += TONE_COUNT;
        toneIdx = (uint8_t)t;
        ui::statusBar("SPEAKER", batteryText());
        ui::bigValue("SPEAKER", String(TONE_HZ[toneIdx]) + " Hz", "press: beep  turn: pitch");
        ui::footer("turn: pitch   press: beep");
      }
      break;

    case A_MIC:
      if (ev != input::NONE) {
        backToRoot();
      } else {
        serviceMic();
      }
      break;

    case A_NRF_SCAN:
      if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      } else {
        serviceNrfScan(steps);
      }
      break;

    case A_NRF_SNIFF:
      if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        nrf24::stopListening();
        backToRoot();
      } else if (ev == input::ENC_KEY_SHORT) {
        nrfAddrIdx = (uint8_t)((nrfAddrIdx + 1) % 4);
        nrf24::stopListening();
        nrf24::openReadingPipe(0, NRF_SNIFF_ADDR[nrfAddrIdx]);
        nrf24::flushRx();
        nrf24::startListening();
        drawNrfSniff();
      } else {
        serviceNrfSniff(steps);
      }
      break;

    case A_NRF_SEND:
      if (ev == input::ENC_KEY_SHORT) {
        enterNrfSend();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        backToRoot();
      }
      break;

    case A_NRF_INFO:
      if (ev != input::NONE) backToRoot();
      break;

    case A_INFO:
      if (millis() - lastInfo > 1000) {
        lastInfo = millis();
        drawInfo();
      }
      if (ev != input::NONE) backToRoot();
      break;

    case A_PWN:
      pwnagotchi::loop();
      if (steps != 0) {
        if (steps > 0) pwnagotchi::nextAttack();
        else pwnagotchi::prevAttack();
      }
      if (ev == input::ENC_KEY_SHORT) {
        pwnagotchi::toggleAttack();
        pwnagotchi::draw();
      } else if (ev == input::ENC_KEY_LONG || ev == input::USER_KEY_SHORT) {
        pwnagotchi::exit();
        backToRoot();
      } else {
        pwnagotchi::draw();
      }
      break;
  }

  delay(3);
}
