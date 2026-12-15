#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>

namespace ui {

extern TFT_eSPI tft;

constexpr uint16_t COL_BG = 0x0841;
constexpr uint16_t COL_PANEL = 0x18E3;
constexpr uint16_t COL_TEXT = 0xFFFF;
constexpr uint16_t COL_DIM = 0x8410;
constexpr uint16_t COL_ACCENT = 0x06FF;
constexpr uint16_t COL_OK = 0x37E0;
constexpr uint16_t COL_WARN = 0xFD20;
constexpr uint16_t COL_HOT = 0xF800;

void begin();
void backlight(uint8_t percent);
void splash();

void statusBar(const String& title, const String& right, uint16_t accent = COL_ACCENT);
void footer(const String& text);
void bodyClear();

void listMenu(const char* const* items, uint8_t count, uint8_t sel, uint8_t scroll,
              const String& subtitle);
void listMenu(const String* items, uint8_t count, uint8_t sel, uint8_t scroll,
              const String& subtitle);
void textScreen(const String* lines, uint8_t count, uint8_t scroll, uint8_t visible);
void bigValue(const String& caption, const String& value, const String& sub);

void spectrumFrame(const String& bandName, float centerMHz, float spanMHz);
void spectrumBars(const float* dbm, const float* peak, uint8_t count, float floorDbm);
void analyzerFrame(float centerMHz, float dbm);
void analyzerValue(float dbm);
void historyBars(const float* dbm, uint8_t count, float floorDbm);

void meterScreen(float centerMHz);
void rssiMeter(float dbm);
void packetView(const String& hexDump, float rssi, float lqi, uint32_t count);

void nrfFrame(uint8_t channel, uint16_t packets);
void nrfBars(const uint8_t* values, uint8_t count, uint8_t maxValue, uint8_t highlight);
void channelBars(const uint8_t* counts, uint8_t count, uint8_t highlight);

void infoScreen(const String* lines, uint8_t count);
void waveform(const uint16_t* durations, uint16_t count);
void progress(uint8_t pct, const String& label);

}  // namespace ui
