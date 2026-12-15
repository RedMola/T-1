#include "pn532.h"

#include <Wire.h>
#include <string.h>

#include "board.h"
#include "pn532_frame.h"

namespace pn532 {

namespace {

bool chipOk = false;

bool writeCommand(uint8_t cmd, const uint8_t* params, uint8_t len) {
  uint8_t frame[64];
  uint8_t n = pn532_frame::build(cmd, params, len, frame, sizeof(frame));
  if (n == 0) return false;

  Wire.beginTransmission(PN532_I2C_ADDR);
  Wire.write(frame, n);
  return Wire.endTransmission() == 0;
}

bool waitReady(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    if (Wire.requestFrom((uint8_t)PN532_I2C_ADDR, (uint8_t)1) == 1) {
      uint8_t status = Wire.read();
      if (status & 0x01) return true;
    }
    delay(5);
  }
  return false;
}

bool readResponse(uint8_t* out, uint8_t maxLen, uint8_t& outLen) {
  outLen = 0;
  if (!waitReady(800)) return false;

  uint8_t got = Wire.requestFrom((uint8_t)PN532_I2C_ADDR, (uint8_t)32);
  if (got < 9) return false;

  uint8_t raw[32];
  for (uint8_t i = 0; i < got; ++i) raw[i] = Wire.read();
  return pn532_frame::parse(raw, got, out, maxLen, outLen);
}

bool command(uint8_t cmd, const uint8_t* params, uint8_t len, uint8_t* out, uint8_t maxLen,
             uint8_t& outLen) {
  if (!writeCommand(cmd, params, len)) return false;
  return readResponse(out, maxLen, outLen);
}

bool samConfig() {
  const uint8_t sam[] = {0x14, 0x01, 0x14};
  uint8_t resp[16];
  uint8_t respLen = 0;
  return command(0x14, sam + 1, 2, resp, sizeof(resp), respLen);
}

void setCardName(Card& card) {
  card.name[0] = 0;

  switch (card.type) {
    case CardType::Iso14443A: {
      uint16_t atqa = (uint16_t)(((uint16_t)card.atqa[1] << 8) | card.atqa[0]);
      if (card.sak == 0x08) {
        strcpy(card.name, "MIFARE Classic 1K");
      } else if (card.sak == 0x18) {
        strcpy(card.name, "MIFARE Classic 4K");
      } else if (card.sak == 0x09) {
        strcpy(card.name, "MIFARE Mini");
      } else if (card.sak == 0x00 && (atqa == 0x0044 || atqa == 0x0048)) {
        strcpy(card.name, "MIFARE Ultralight");
      } else if (card.sak == 0x20) {
        strcpy(card.name, "ISO14443-4 / DESFire");
      } else if (card.sak == 0x28) {
        strcpy(card.name, "SmartMX");
      } else if (card.sak == 0x10 || card.sak == 0x11) {
        strcpy(card.name, "MIFARE Plus");
      } else {
        strcpy(card.name, "ISO14443-A");
      }
      break;
    }
    case CardType::Iso14443B:
      strcpy(card.name, "ISO14443-B");
      break;
    case CardType::Felica:
      strcpy(card.name, "FeliCa");
      break;
    case CardType::Jewel:
      strcpy(card.name, "Jewel");
      break;
    default:
      strcpy(card.name, "unknown");
      break;
  }
}

bool listPassive(uint8_t brty, Card& card) {
  uint8_t params[8];
  uint8_t n = 0;
  params[n++] = 0x01;  // one target
  params[n++] = brty;

  if (brty == 0x01 || brty == 0x02) {
    // FeliCa polling: system code 0xFFFF, request 0x01, time slot 0
    params[n++] = 0x00;
    params[n++] = 0xFF;
    params[n++] = 0xFF;
    params[n++] = 0x01;
    params[n++] = 0x00;
  }

  uint8_t resp[40];
  uint8_t respLen = 0;
  if (!command(0x4A, params, n, resp, sizeof(resp), respLen)) return false;
  if (respLen < 3 || resp[0] != 0x4B || resp[1] == 0) return false;

  card.uidLen = 0;
  card.sak = 0;
  card.atqa[0] = 0;
  card.atqa[1] = 0;

  if (brty == 0x00) {
    // 4B NbTg Tg SENS_RES(2) SEL_RES NFCIDLength NFCID...
    if (respLen < 7) return false;
    card.type = CardType::Iso14443A;
    card.atqa[0] = resp[3];
    card.atqa[1] = resp[4];
    card.sak = resp[5];
    card.uidLen = resp[6];
    if (card.uidLen > 10 || respLen < (uint8_t)(7 + card.uidLen)) return false;
    for (uint8_t i = 0; i < card.uidLen; ++i) card.uid[i] = resp[7 + i];
  } else if (brty == 0x03) {
    // 4B NbTg Tg ATQB(12) NFCID0(4)
    // ATQB: PUPI(4) Application data(4) Protocol info(3) Card capability(1)
    if (respLen < 19) return false;
    card.type = CardType::Iso14443B;
    card.uidLen = 4;
    for (uint8_t i = 0; i < 4; ++i) {
      card.uid[i] = resp[15 + i];
      card.appData[i] = resp[7 + i];
    }
    for (uint8_t i = 0; i < 3; ++i) card.protocolInfo[i] = resp[11 + i];
  } else if (brty == 0x01 || brty == 0x02) {
    // 4B NbTg Tg POL_RES_LEN ResponseCode NFCID2(8) PAD(8)
    if (respLen < 13) return false;
    card.type = CardType::Felica;
    card.uidLen = 8;
    for (uint8_t i = 0; i < 8; ++i) card.uid[i] = resp[5 + i];
  } else {
    // Jewel: 4B NbTg Tg JewelID(4)
    if (respLen < 7) return false;
    card.type = CardType::Jewel;
    card.uidLen = 4;
    for (uint8_t i = 0; i < 4; ++i) card.uid[i] = resp[3 + i];
  }

  setCardName(card);
  return card.uidLen > 0;
}

}  // namespace

bool begin() {
  chipOk = false;

  delay(120);
  if (Wire.requestFrom((uint8_t)PN532_I2C_ADDR, (uint8_t)1) == 0) return false;
  if (!samConfig()) return false;

  uint32_t fw = 0;
  if (firmwareVersion(fw)) chipOk = true;
  return chipOk;
}

bool present() { return chipOk; }

bool firmwareVersion(uint32_t& version) {
  uint8_t resp[16];
  uint8_t respLen = 0;
  if (!command(0x02, nullptr, 0, resp, sizeof(resp), respLen)) return false;
  if (respLen < 5 || resp[0] != 0x03) return false;
  version = ((uint32_t)resp[1] << 24) | ((uint32_t)resp[2] << 16) | ((uint32_t)resp[3] << 8) |
            resp[4];
  return true;
}

bool readCard(Card& card) {
  memset(&card, 0, sizeof(card));
  card.type = CardType::None;

  if (listPassive(0x00, card)) return true;  // ISO14443A
  if (listPassive(0x03, card)) return true;  // ISO14443B
  if (listPassive(0x01, card)) return true;  // FeliCa 212
  if (listPassive(0x02, card)) return true;  // FeliCa 424
  if (listPassive(0x04, card)) return true;  // Jewel

  card.type = CardType::None;
  return false;
}

bool readNtagPages(uint8_t startPage, uint8_t pageCount, uint8_t* out, uint8_t& outLen) {
  outLen = 0;
  if (out == nullptr || pageCount == 0) return false;

  uint8_t page = startPage;
  while (pageCount > 0) {
    uint8_t chunk = pageCount > 4 ? 4 : pageCount;
    uint8_t params[3] = {0x01, 0x30, page};  // target 1, READ, page

    uint8_t resp[32];
    uint8_t respLen = 0;
    if (!command(0x40, params, 3, resp, sizeof(resp), respLen)) return false;
    if (respLen < 2 || resp[0] != 0x41 || resp[1] != 0x00) return false;

    uint8_t dataLen = (uint8_t)(respLen - 2);
    if (dataLen > (uint8_t)(chunk * 4)) dataLen = (uint8_t)(chunk * 4);
    for (uint8_t i = 0; i < dataLen; ++i) out[outLen++] = resp[2 + i];

    page = (uint8_t)(page + chunk);
    pageCount = (uint8_t)(pageCount - chunk);
  }
  return outLen > 0;
}

bool readNtagVersion(uint8_t out[8]) {
  if (out == nullptr) return false;
  uint8_t params[2] = {0x01, 0x60};  // target 1, GET_VERSION
  uint8_t resp[32];
  uint8_t respLen = 0;
  if (!command(0x40, params, 2, resp, sizeof(resp), respLen)) return false;
  if (respLen < 10 || resp[0] != 0x41 || resp[1] != 0x00) return false;
  for (uint8_t i = 0; i < 8; ++i) out[i] = resp[2 + i];
  return true;
}

bool writeNtagPages(uint8_t startPage, const uint8_t* data, uint8_t len) {
  if (data == nullptr || len == 0 || (len % 4) != 0) return false;

  uint8_t page = startPage;
  for (uint8_t i = 0; i < len; i += 4) {
    uint8_t params[7] = {0x01, 0xA2, page, data[i], data[i + 1], data[i + 2], data[i + 3]};
    uint8_t resp[8];
    uint8_t respLen = 0;
    if (!command(0x40, params, 7, resp, sizeof(resp), respLen)) return false;
    if (respLen < 2 || resp[0] != 0x41 || resp[1] != 0x00) return false;
    page++;
  }
  return true;
}

bool emulateUid(const uint8_t* uid, uint8_t uidLen, uint32_t timeoutMs,
                bool (*stopRequested)()) {
  if (uid == nullptr || uidLen < 4 || uidLen > 10) return false;

  uint8_t params[64];
  uint8_t n = 0;

  params[n++] = 0x04;  // ISO14443A only
  params[n++] = 0x04;  // SENS_RES low
  params[n++] = 0x00;  // SENS_RES high
  params[n++] = 0x08;  // SEL_RES (MIFARE Classic 1K)
  for (uint8_t i = 0; i < 10; ++i) params[n++] = (i < uidLen) ? uid[i] : 0x00;
  for (uint8_t i = 0; i < 18; ++i) params[n++] = 0x00;  // FeliCa parameters
  for (uint8_t i = 0; i < 10; ++i) params[n++] = 0x00;  // NFCID3
  params[n++] = 0x00;                                   // general bytes length
  params[n++] = 0x00;                                   // historical bytes length

  uint8_t resp[32];
  uint8_t respLen = 0;
  if (!command(0x8C, params, n, resp, sizeof(resp), respLen)) return false;
  if (respLen < 1 || resp[0] != 0x8D) return false;

  const uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    if (stopRequested != nullptr && stopRequested()) break;

    uint8_t data[32];
    uint8_t dataLen = 0;
    if (command(0x86, nullptr, 0, data, sizeof(data), dataLen) && dataLen >= 3 &&
        data[0] == 0x87 && data[1] == 0x00) {
      uint8_t cmd = data[2];

      if (cmd == 0x50) break;  // HALT

      if (cmd == 0x30) {  // READ block
        uint8_t block = dataLen > 3 ? data[3] : 0;
        uint8_t reply[16];
        memset(reply, 0, sizeof(reply));

        if (block == 0) {
          uint8_t bcc = 0;
          for (uint8_t i = 0; i < 4; ++i) {
            reply[i] = (i < uidLen) ? uid[i] : 0x00;
            bcc ^= reply[i];
          }
          reply[4] = bcc;
          reply[5] = 0x08;  // SAK
          reply[6] = 0x04;  // ATQA low
          reply[7] = 0x00;  // ATQA high
        }
        command(0x8E, reply, 16, resp, sizeof(resp), respLen);
      }
    }
    delay(5);
  }

  command(0x52, nullptr, 0, resp, sizeof(resp), respLen);  // InRelease
  samConfig();
  return true;
}

}  // namespace pn532
