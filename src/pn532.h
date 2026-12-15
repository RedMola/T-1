#pragma once
#include <Arduino.h>

// PN532 over I2C (address 0x24).
// Reader support: ISO14443A, ISO14443B, FeliCa 212/424, Jewel.
// The PN532 does not read ISO15693 or 125 kHz tags.

namespace pn532 {

enum class CardType : uint8_t { None, Iso14443A, Iso14443B, Felica, Jewel };

struct Card {
  CardType type;
  uint8_t uid[10];
  uint8_t uidLen;
  uint8_t atqa[2];
  uint8_t sak;
  uint8_t appData[4];      // ISO14443-3B application data
  uint8_t protocolInfo[3]; // ISO14443-3B protocol info
  char name[24];
};

bool begin();
bool present();
bool firmwareVersion(uint32_t& version);

// Polls every supported protocol. Returns true when a card answered.
bool readCard(Card& card);

// Reads NTAG/Ultralight pages. 4 pages per exchange.
bool readNtagPages(uint8_t startPage, uint8_t pageCount, uint8_t* out, uint8_t& outLen);

// Reads the 8-byte GET_VERSION answer from an NTAG/Ultralight card.
// Call readCard() first to select the card.
bool readNtagVersion(uint8_t out[8]);

// Writes NTAG/Ultralight pages. len must be a multiple of 4. Call readCard()
// first so the card is selected.
bool writeNtagPages(uint8_t startPage, const uint8_t* data, uint8_t len);

// Emulates an ISO14443A card with the given UID. Stops on timeout or when
// stopRequested() returns true.
bool emulateUid(const uint8_t* uid, uint8_t uidLen, uint32_t timeoutMs,
                bool (*stopRequested)());

}  // namespace pn532
