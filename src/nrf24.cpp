#include "nrf24.h"

#include <SPI.h>

#include "board.h"
#include "nrf24_util.h"

extern SPIClass spi;

namespace nrf24 {

namespace {

// Registers
constexpr uint8_t R_CONFIG = 0x00;
constexpr uint8_t R_EN_AA = 0x01;
constexpr uint8_t R_EN_RXADDR = 0x02;
constexpr uint8_t R_SETUP_AW = 0x03;
constexpr uint8_t R_SETUP_RETR = 0x04;
constexpr uint8_t R_RF_CH = 0x05;
constexpr uint8_t R_RF_SETUP = 0x06;
constexpr uint8_t R_STATUS = 0x07;
constexpr uint8_t R_RPD = 0x09;
constexpr uint8_t R_RX_ADDR_P0 = 0x0A;
constexpr uint8_t R_TX_ADDR = 0x10;
constexpr uint8_t R_RX_PW_P0 = 0x11;
constexpr uint8_t R_FIFO_STATUS = 0x17;
constexpr uint8_t R_DYNPD = 0x1C;
constexpr uint8_t R_FEATURE = 0x1D;

// Commands
constexpr uint8_t CMD_R_RX_PAYLOAD = 0x61;
constexpr uint8_t CMD_W_TX_PAYLOAD = 0xA0;
constexpr uint8_t CMD_FLUSH_TX = 0xE1;
constexpr uint8_t CMD_FLUSH_RX = 0xE2;

bool chipOk = false;
uint8_t currentChannel = 76;
uint8_t addressWidth = 5;

inline void csLow() { digitalWrite(PIN_NRF_CS, LOW); }
inline void csHigh() { digitalWrite(PIN_NRF_CS, HIGH); }

void beginTransfer() {
  spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  csLow();
}

void endTransfer() {
  csHigh();
  spi.endTransaction();
}

uint8_t readReg(uint8_t reg) {
  beginTransfer();
  spi.transfer(reg & 0x1F);
  uint8_t value = spi.transfer(0xFF);
  endTransfer();
  return value;
}

void writeReg(uint8_t reg, uint8_t value) {
  beginTransfer();
  spi.transfer((uint8_t)(0x20 | (reg & 0x1F)));
  spi.transfer(value);
  endTransfer();
}

void readRegMulti(uint8_t reg, uint8_t* data, uint8_t len) {
  beginTransfer();
  spi.transfer(reg & 0x1F);
  for (uint8_t i = 0; i < len; ++i) data[i] = spi.transfer(0xFF);
  endTransfer();
}

void writeRegMulti(uint8_t reg, const uint8_t* data, uint8_t len) {
  beginTransfer();
  spi.transfer((uint8_t)(0x20 | (reg & 0x1F)));
  for (uint8_t i = 0; i < len; ++i) spi.transfer(data[i]);
  endTransfer();
}

void readCommandMulti(uint8_t cmd, uint8_t* data, uint8_t len) {
  beginTransfer();
  spi.transfer(cmd);
  for (uint8_t i = 0; i < len; ++i) data[i] = spi.transfer(0xFF);
  endTransfer();
}

void writeCommandMulti(uint8_t cmd, const uint8_t* data, uint8_t len) {
  beginTransfer();
  spi.transfer(cmd);
  for (uint8_t i = 0; i < len; ++i) spi.transfer(data[i]);
  endTransfer();
}

void sendCommand(uint8_t cmd) {
  beginTransfer();
  spi.transfer(cmd);
  endTransfer();
}

}  // namespace

bool begin() {
  pinMode(PIN_NRF_CS, OUTPUT);
  csHigh();
  pinMode(PIN_NRF_CE, OUTPUT);
  digitalWrite(PIN_NRF_CE, LOW);

  delay(100);

  // A working module returns what we wrote. A missing one reads 0x00 or 0xFF.
  writeReg(R_CONFIG, 0x0C);
  delay(5);
  uint8_t config = readReg(R_CONFIG);
  chipOk = (config == 0x0C);
  if (!chipOk) return false;

  writeReg(R_EN_AA, 0x3F);
  writeReg(R_EN_RXADDR, 0x03);
  writeReg(R_SETUP_AW, 0x03);   // 5 byte addresses
  writeReg(R_SETUP_RETR, 0x03); // 250 us, 3 retries
  writeReg(R_RF_CH, currentChannel);
  writeReg(R_RF_SETUP, 0x0F);   // 2 Mbps, 0 dBm, LNA on
  writeReg(R_STATUS, 0x70);
  writeReg(R_FEATURE, 0x00);
  writeReg(R_DYNPD, 0x00);

  for (uint8_t p = 0; p < 6; ++p) writeReg((uint8_t)(R_RX_PW_P0 + p), 32);

  flushRx();
  flushTx();

  writeReg(R_CONFIG, 0x0F);  // power up, CRC 2 bytes, RX mode
  delay(5);
  addressWidth = 5;
  return true;
}

bool present() { return chipOk; }

void setChannel(uint8_t channel) {
  if (channel > 125) channel = 125;
  currentChannel = channel;
  writeReg(R_RF_CH, channel);
}

uint8_t channel() { return currentChannel; }

void setDataRate(uint8_t rate) {
  uint8_t value = (uint8_t)(readReg(R_RF_SETUP) & ~((1 << 5) | (1 << 3)));
  if (rate == 1) {
    value |= (1 << 3);  // 2 Mbps
  } else if (rate == 2) {
    value |= (1 << 5);  // 250 kbps
  }
  writeReg(R_RF_SETUP, value);
}

void setPower(uint8_t level) {
  uint8_t value = (uint8_t)(readReg(R_RF_SETUP) & ~0x06);
  value |= (uint8_t)((level & 0x03) << 1);
  writeReg(R_RF_SETUP, value);
}

void setAddressWidth(uint8_t bytes) {
  if (bytes < 2) bytes = 2;
  if (bytes > 5) bytes = 5;
  addressWidth = bytes;
  writeReg(R_SETUP_AW, (uint8_t)(bytes - 2));
}

void setPayloadSize(uint8_t size) {
  if (size > 32) size = 32;
  for (uint8_t p = 0; p < 6; ++p) writeReg((uint8_t)(R_RX_PW_P0 + p), size);
}

void setAutoAck(bool on) { writeReg(R_EN_AA, on ? 0x3F : 0x00); }

void setCrc(bool on) {
  uint8_t config = readReg(R_CONFIG);
  if (on) {
    config |= 0x0C;  // EN_CRC + 2 byte CRC
  } else {
    config &= (uint8_t)~0x0C;
  }
  writeReg(R_CONFIG, config);
}

void openReadingPipe(uint8_t pipe, uint64_t address) {
  if (pipe > 5) return;

  uint8_t bytes[5];
  uint8_t n = nrf24_util::encodeAddress(address, addressWidth, bytes, sizeof(bytes));
  writeRegMulti((uint8_t)(R_RX_ADDR_P0 + pipe), bytes, n);

  uint8_t enabled = readReg(R_EN_RXADDR);
  enabled |= (uint8_t)(1 << pipe);
  writeReg(R_EN_RXADDR, enabled);
}

void openWritingPipe(uint64_t address) {
  uint8_t bytes[5];
  uint8_t n = nrf24_util::encodeAddress(address, 5, bytes, sizeof(bytes));
  writeRegMulti(R_TX_ADDR, bytes, n);
  writeRegMulti(R_RX_ADDR_P0, bytes, n);
}

void startListening() {
  uint8_t config = readReg(R_CONFIG);
  config |= 0x03;  // PWR_UP + PRIM_RX
  writeReg(R_CONFIG, config);
  digitalWrite(PIN_NRF_CE, HIGH);
  delayMicroseconds(150);
}

void stopListening() {
  digitalWrite(PIN_NRF_CE, LOW);
  uint8_t config = readReg(R_CONFIG);
  config &= (uint8_t)~0x01;  // clear PRIM_RX
  writeReg(R_CONFIG, config);
  delayMicroseconds(150);
}

bool rpd() { return (readReg(R_RPD) & 0x01) != 0; }

uint8_t status() { return readReg(R_STATUS); }

bool available() {
  uint8_t st = readReg(R_STATUS);
  if (st & 0x40) return true;  // RX_DR
  return (readReg(R_FIFO_STATUS) & 0x01) == 0;
}

uint8_t readPayload(uint8_t* buffer, uint8_t maxLen) {
  if (buffer == nullptr || maxLen == 0) return 0;
  if (maxLen > 32) maxLen = 32;

  readCommandMulti(CMD_R_RX_PAYLOAD, buffer, maxLen);
  flushRx();
  writeReg(R_STATUS, 0x40);  // clear RX_DR
  return maxLen;
}

bool send(const uint8_t* data, uint8_t len) {
  if (!chipOk || data == nullptr || len == 0) return false;
  if (len > 32) len = 32;

  stopListening();
  flushTx();

  writeCommandMulti(CMD_W_TX_PAYLOAD, data, len);
  digitalWrite(PIN_NRF_CE, HIGH);
  delayMicroseconds(20);
  digitalWrite(PIN_NRF_CE, LOW);

  const uint32_t start = millis();
  while (millis() - start < 30) {
    uint8_t st = readReg(R_STATUS);
    if (st & 0x20) {  // TX_DS
      writeReg(R_STATUS, 0x30);
      return true;
    }
    if (st & 0x10) {  // MAX_RT
      writeReg(R_STATUS, 0x30);
      flushTx();
      return false;
    }
    delayMicroseconds(200);
  }

  flushTx();
  return false;
}

void flushRx() { sendCommand(CMD_FLUSH_RX); }
void flushTx() { sendCommand(CMD_FLUSH_TX); }

}  // namespace nrf24
