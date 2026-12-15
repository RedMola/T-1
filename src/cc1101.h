#pragma once
#include <Arduino.h>

// Register-level CC1101 driver: tuning, RSSI, packet receive, OOK capture/replay.

namespace cc1101 {

constexpr uint8_t REG_VERSION = 0x31;
constexpr uint8_t REG_RSSI = 0x34;
constexpr uint8_t REG_MARCSTATE = 0x35;

constexpr uint8_t MARC_RX = 0x0D;

struct Status {
  bool present;
  uint8_t version;
  uint8_t marcState;
};

void begin();
Status status();
bool chipPresent();

void configureGfsk();      // packet mode (default)
void configureOokAsync();  // ASK/OOK, asynchronous serial mode
// Writes a Flipper custom preset: register/value pairs, 00 00, then 8 PA bytes.
void applyCustomPreset(const uint8_t* data, uint8_t len);
void setAntennaPath(float mhz);

void tune(float mhz);
void enterRx();
void idle();
float rssi();

uint8_t pollPacket(uint8_t* buf, uint8_t maxLen, float* pktRssi, uint8_t* pktLqi);

// OOK capture and replay. Durations are in microseconds.
uint16_t capturePulses(uint16_t* durations, uint16_t maxLen, uint32_t idleTimeoutMs,
                       uint32_t hardTimeoutMs);
void replayPulses(const uint16_t* durations, uint16_t count);

}  // namespace cc1101
