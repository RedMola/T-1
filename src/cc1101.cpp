#include "cc1101.h"

#include <SPI.h>

#include "board.h"

// TFT_eSPI creates its SPI object for the HSPI port (USE_HSPI_PORT). Reuse that
// exact object so the display and the radio share one bus without clashing.
extern SPIClass spi;

namespace cc1101 {

namespace {

// Configuration registers
constexpr uint8_t R_IOCFG2 = 0x00;
constexpr uint8_t R_IOCFG1 = 0x01;
constexpr uint8_t R_IOCFG0 = 0x02;
constexpr uint8_t R_FIFOTHR = 0x03;
constexpr uint8_t R_SYNC1 = 0x04;
constexpr uint8_t R_SYNC0 = 0x05;
constexpr uint8_t R_PKTLEN = 0x06;
constexpr uint8_t R_PKTCTRL1 = 0x07;
constexpr uint8_t R_PKTCTRL0 = 0x08;
constexpr uint8_t R_ADDR = 0x09;
constexpr uint8_t R_CHANNR = 0x0A;
constexpr uint8_t R_FSCTRL1 = 0x0B;
constexpr uint8_t R_FSCTRL0 = 0x0C;
constexpr uint8_t R_FREQ2 = 0x0D;
constexpr uint8_t R_FREQ1 = 0x0E;
constexpr uint8_t R_FREQ0 = 0x0F;
constexpr uint8_t R_MDMCFG4 = 0x10;
constexpr uint8_t R_MDMCFG3 = 0x11;
constexpr uint8_t R_MDMCFG2 = 0x12;
constexpr uint8_t R_MDMCFG1 = 0x13;
constexpr uint8_t R_MDMCFG0 = 0x14;
constexpr uint8_t R_DEVIATN = 0x15;
constexpr uint8_t R_MCSM2 = 0x16;
constexpr uint8_t R_MCSM1 = 0x17;
constexpr uint8_t R_MCSM0 = 0x18;
constexpr uint8_t R_FOCCFG = 0x19;
constexpr uint8_t R_BSCFG = 0x1A;
constexpr uint8_t R_AGCCTRL2 = 0x1B;
constexpr uint8_t R_AGCCTRL1 = 0x1C;
constexpr uint8_t R_AGCCTRL0 = 0x1D;
constexpr uint8_t R_FREND1 = 0x21;
constexpr uint8_t R_FREND0 = 0x22;
constexpr uint8_t R_FSCAL3 = 0x23;
constexpr uint8_t R_FSCAL2 = 0x24;
constexpr uint8_t R_FSCAL1 = 0x25;
constexpr uint8_t R_FSCAL0 = 0x26;
constexpr uint8_t R_TEST2 = 0x2C;
constexpr uint8_t R_TEST1 = 0x2D;
constexpr uint8_t R_TEST0 = 0x2E;
constexpr uint8_t R_PATABLE = 0x3E;
constexpr uint8_t R_FIFO = 0x3F;

constexpr uint8_t CMD_SRES = 0x30;
constexpr uint8_t CMD_SRX = 0x34;
constexpr uint8_t CMD_STX = 0x35;
constexpr uint8_t CMD_SIDLE = 0x36;
constexpr uint8_t CMD_SFRX = 0x3A;

uint8_t chipVersion = 0;
bool present = false;

inline void selectChip() { digitalWrite(PIN_CC_CS, LOW); }
inline void deselectChip() { digitalWrite(PIN_CC_CS, HIGH); }

void writeReg(uint8_t reg, uint8_t value) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(reg);
  spi.transfer(value);
  deselectChip();
  spi.endTransaction();
}

uint8_t readReg(uint8_t reg) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(reg | 0x80);
  uint8_t value = spi.transfer(0x00);
  deselectChip();
  spi.endTransaction();
  return value;
}

// Status registers (0x30..0x3D) need the burst bit set to read.
uint8_t readStatus(uint8_t reg) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(reg | 0xC0);
  uint8_t value = spi.transfer(0x00);
  deselectChip();
  spi.endTransaction();
  return value;
}

void strobe(uint8_t cmd) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(cmd);
  deselectChip();
  spi.endTransaction();
}

void readBurst(uint8_t reg, uint8_t* out, uint8_t len) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(reg | 0xC0);
  for (uint8_t i = 0; i < len; ++i) out[i] = spi.transfer(0x00);
  deselectChip();
  spi.endTransaction();
}

void writeBurst(uint8_t reg, const uint8_t* data, uint8_t len) {
  spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  selectChip();
  delayMicroseconds(2);
  spi.transfer(reg | 0x40);
  for (uint8_t i = 0; i < len; ++i) spi.transfer(data[i]);
  deselectChip();
  spi.endTransaction();
}

void resetChip() {
  deselectChip();
  delayMicroseconds(5);
  selectChip();
  delayMicroseconds(5);
  deselectChip();
  delayMicroseconds(40);
  strobe(CMD_SRES);
  delay(2);
}

void writeFrequency(float mhz) {
  // f_xosc = 26 MHz, 16 bit fraction
  uint32_t frf = (uint32_t)((mhz * 65536.0f) / 26.0f);
  writeReg(R_FREQ2, (uint8_t)((frf >> 16) & 0xFF));
  writeReg(R_FREQ1, (uint8_t)((frf >> 8) & 0xFF));
  writeReg(R_FREQ0, (uint8_t)(frf & 0xFF));
}

}  // namespace

void begin() {
  pinMode(PIN_CC_CS, OUTPUT);
  digitalWrite(PIN_CC_CS, HIGH);
  pinMode(PIN_CC_GDO0, INPUT);
  pinMode(PIN_CC_GDO2, INPUT);
  pinMode(PIN_CC_SW0, OUTPUT);
  pinMode(PIN_CC_SW1, OUTPUT);

  resetChip();

  chipVersion = readStatus(REG_VERSION) & 0x0F;
  present = (chipVersion == 0x04 || chipVersion == 0x14 || chipVersion == 0x17 || chipVersion == 0x03);

  configureGfsk();
  writeFrequency(433.92f);
}

void configureGfsk() {
  strobe(CMD_SIDLE);
  writeReg(R_IOCFG2, 0x29);   // CHIP_RDYn
  writeReg(R_IOCFG1, 0x2E);   // high impedance
  writeReg(R_IOCFG0, 0x01);   // RX FIFO threshold / packet end
  writeReg(R_FIFOTHR, 0x47);
  writeReg(R_SYNC1, 0xD3);
  writeReg(R_SYNC0, 0x91);
  writeReg(R_PKTLEN, 0x3D);
  writeReg(R_PKTCTRL1, 0x04);  // append status bytes, no address check
  writeReg(R_PKTCTRL0, 0x05);  // CRC on, variable packet length
  writeReg(R_ADDR, 0x00);
  writeReg(R_CHANNR, 0x00);
  writeReg(R_FSCTRL1, 0x06);   // IF 152 kHz
  writeReg(R_FSCTRL0, 0x00);
  writeReg(R_MDMCFG4, 0x4A);   // RX filter BW about 406 kHz
  writeReg(R_MDMCFG3, 0x83);   // 38.4 kBaud
  writeReg(R_MDMCFG2, 0x93);   // GFSK, 30/32 sync bits
  writeReg(R_MDMCFG1, 0x22);   // 4 preamble bytes
  writeReg(R_MDMCFG0, 0xF8);   // channel spacing
  writeReg(R_DEVIATN, 0x34);   // 20 kHz deviation
  writeReg(R_MCSM2, 0x07);
  writeReg(R_MCSM1, 0x3C);     // return to RX after a packet
  writeReg(R_MCSM0, 0x18);     // autocalibrate on IDLE -> RX
  writeReg(R_FOCCFG, 0x16);
  writeReg(R_BSCFG, 0x6C);
  writeReg(R_AGCCTRL2, 0x43);
  writeReg(R_AGCCTRL1, 0x40);
  writeReg(R_AGCCTRL0, 0x91);
  writeReg(R_FREND1, 0x56);
  writeReg(R_FREND0, 0x10);
  writeReg(R_FSCAL3, 0xE9);
  writeReg(R_FSCAL2, 0x2A);
  writeReg(R_FSCAL1, 0x00);
  writeReg(R_FSCAL0, 0x1F);
  writeReg(R_TEST2, 0x81);
  writeReg(R_TEST1, 0x35);
  writeReg(R_TEST0, 0x09);

  const uint8_t paTable[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0};
  writeBurst(R_PATABLE, paTable, 8);

  strobe(CMD_SFRX);
  strobe(CMD_SIDLE);
}

void configureOokAsync() {
  // Same register set as the Flipper "Ook650Async" preset, so recorded and
  // .sub signals are sent with the timing they were captured with.
  strobe(CMD_SIDLE);
  writeReg(R_IOCFG0, 0x0D);    // asynchronous serial data on GDO0
  writeReg(R_FIFOTHR, 0x07);
  writeReg(R_PKTCTRL1, 0x00);
  writeReg(R_PKTCTRL0, 0x32);  // asynchronous serial mode, infinite length
  writeReg(R_FSCTRL1, 0x06);
  writeReg(R_MDMCFG0, 0x00);
  writeReg(R_MDMCFG1, 0x00);
  writeReg(R_MDMCFG2, 0x30);   // ASK/OOK, no preamble and no sync word
  writeReg(R_MDMCFG3, 0x32);
  writeReg(R_MDMCFG4, 0x17);   // RX filter BW about 650 kHz
  writeReg(R_MCSM0, 0x18);
  writeReg(R_FOCCFG, 0x18);
  writeReg(R_AGCCTRL0, 0x91);
  writeReg(R_AGCCTRL1, 0x00);
  writeReg(R_AGCCTRL2, 0x07);
  writeReg(R_FREND0, 0x11);    // OOK uses PATABLE[1]
  writeReg(R_FREND1, 0xB6);

  const uint8_t paTable[8] = {0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  writeBurst(R_PATABLE, paTable, 8);

  strobe(CMD_SFRX);
  strobe(CMD_SIDLE);
}

void applyCustomPreset(const uint8_t* data, uint8_t len) {
  if (!present || data == nullptr || len < 2) return;

  strobe(CMD_SIDLE);

  uint8_t i = 0;
  while ((uint8_t)(i + 1) < len) {
    uint8_t reg = data[i];
    uint8_t value = data[i + 1];
    if (reg == 0x00 && value == 0x00) {
      i = (uint8_t)(i + 2);
      break;
    }
    writeReg(reg, value);
    i = (uint8_t)(i + 2);
  }

  if ((uint8_t)(i + 8) <= len) writeBurst(R_PATABLE, &data[i], 8);
}

Status status() {
  Status s;
  s.present = present;
  s.version = chipVersion;
  s.marcState = readStatus(REG_MARCSTATE) & 0x1F;
  return s;
}

bool chipPresent() { return present; }

void setAntennaPath(float mhz) {
  // SW1:1 SW0:0 -> 315 MHz path, SW1:1 SW0:1 -> 434 MHz path,
  // SW1:0 SW0:1 -> 868/915 MHz path
  uint8_t sw1, sw0;
  if (mhz < 400.0f) {
    sw1 = 1;
    sw0 = 0;
  } else if (mhz < 520.0f) {
    sw1 = 1;
    sw0 = 1;
  } else {
    sw1 = 0;
    sw0 = 1;
  }
  digitalWrite(PIN_CC_SW1, sw1 ? HIGH : LOW);
  digitalWrite(PIN_CC_SW0, sw0 ? HIGH : LOW);
}

void tune(float mhz) {
  strobe(CMD_SIDLE);
  writeFrequency(mhz);
}

void enterRx() {
  strobe(CMD_SRX);
  for (uint16_t i = 0; i < 400; ++i) {
    if ((readStatus(REG_MARCSTATE) & 0x1F) == MARC_RX) break;
    delayMicroseconds(20);
  }
  delayMicroseconds(250);
}

void idle() { strobe(CMD_SIDLE); }

float rssi() {
  int8_t raw = (int8_t)readStatus(REG_RSSI);
  return ((float)raw / 2.0f) - 74.0f;
}

uint8_t pollPacket(uint8_t* buf, uint8_t maxLen, float* pktRssi, uint8_t* pktLqi) {
  uint8_t rxBytes = readStatus(0x3B) & 0x7F;  // RXBYTES
  if (rxBytes == 0) return 0;

  // The FIFO fills while we look at it. At 38.4 kBaud a full 61 byte packet
  // needs about 1.6 ms, so wait a little and read what has arrived.
  delayMicroseconds(3000);

  uint8_t raw[66];
  rxBytes = readStatus(0x3B) & 0x7F;
  if (rxBytes < 3) {
    strobe(CMD_SFRX);
    return 0;
  }
  readBurst(R_FIFO, raw, rxBytes);

  // Variable length mode: length byte, payload, RSSI, LQI/CRC.
  uint8_t payloadLen = raw[0];
  if (payloadLen == 0 || payloadLen > maxLen || (uint8_t)(payloadLen + 3) > rxBytes) {
    strobe(CMD_SFRX);
    return 0;
  }

  for (uint8_t i = 0; i < payloadLen; ++i) buf[i] = raw[i + 1];

  int8_t rssiRaw = (int8_t)raw[payloadLen + 1];
  if (pktRssi) *pktRssi = ((float)rssiRaw / 2.0f) - 74.0f;
  if (pktLqi) *pktLqi = raw[payloadLen + 2] & 0x7F;

  strobe(CMD_SFRX);
  return payloadLen;
}

uint16_t capturePulses(uint16_t* durations, uint16_t maxLen, uint32_t idleTimeoutMs,
                       uint32_t hardTimeoutMs) {
  if (!present || durations == nullptr || maxLen == 0) return 0;

  strobe(CMD_SIDLE);
  strobe(CMD_SFRX);
  strobe(CMD_SRX);
  pinMode(PIN_CC_GDO0, INPUT);

  const uint32_t start = millis();
  bool level = digitalRead(PIN_CC_GDO0);
  uint32_t prevUs = micros();
  uint32_t lastChangeUs = prevUs;
  uint16_t n = 0;

  while (millis() - start < hardTimeoutMs) {
    bool nowLevel = digitalRead(PIN_CC_GDO0);
    uint32_t now = micros();

    if (nowLevel != level) {
      uint32_t delta = now - prevUs;
      if (delta >= 80) {
        durations[n++] = (uint16_t)(delta > 65000UL ? 65000UL : delta);
      }
      prevUs = now;
      lastChangeUs = now;
      level = nowLevel;
      if (n >= maxLen) break;
    }

    if (n > 2 && (now - lastChangeUs) > idleTimeoutMs * 1000UL) break;
  }

  idle();
  return n;
}

void replayPulses(const uint16_t* durations, uint16_t count) {
  if (!present || durations == nullptr || count == 0) return;

  strobe(CMD_SIDLE);
  pinMode(PIN_CC_GDO0, OUTPUT);
  digitalWrite(PIN_CC_GDO0, LOW);

  strobe(CMD_STX);
  delay(3);

  bool high = true;
  for (uint16_t i = 0; i < count; ++i) {
    digitalWrite(PIN_CC_GDO0, high ? HIGH : LOW);
    delayMicroseconds(durations[i]);
    high = !high;
  }
  digitalWrite(PIN_CC_GDO0, LOW);

  strobe(CMD_SIDLE);
  pinMode(PIN_CC_GDO0, INPUT);
}

}  // namespace cc1101
