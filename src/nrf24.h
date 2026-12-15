#pragma once
#include <Arduino.h>

// Register-level nRF24L01+ driver.
// The T-Embed CC1101 Plus has an nRF24 header (CS 44, CE 43) but no chip on
// the board. Connect an external module to use these functions.

namespace nrf24 {

constexpr uint8_t CHANNEL_COUNT = 126;

bool begin();
bool present();

void setChannel(uint8_t channel);
uint8_t channel();

void setDataRate(uint8_t rate);   // 0 = 1 Mbps, 1 = 2 Mbps, 2 = 250 kbps
void setPower(uint8_t level);     // 0..3
void setAddressWidth(uint8_t bytes);
void setPayloadSize(uint8_t size);
void setAutoAck(bool on);
void setCrc(bool on);

void openReadingPipe(uint8_t pipe, uint64_t address);
void openWritingPipe(uint64_t address);

void startListening();
void stopListening();

bool rpd();                       // carrier above about -64 dBm
uint8_t status();
bool available();
uint8_t readPayload(uint8_t* buffer, uint8_t maxLen);
bool send(const uint8_t* data, uint8_t len);

void flushRx();
void flushTx();

}  // namespace nrf24
