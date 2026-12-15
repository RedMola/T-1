#include "leds.h"

#include <Adafruit_NeoPixel.h>

#include "board.h"

namespace leds {

namespace {

Adafruit_NeoPixel strip(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
uint8_t currentMode = 1;
uint8_t cachedPct = 100;
uint32_t lastUpdate = 0;
uint16_t phase = 0;

void fill(uint8_t r, uint8_t g, uint8_t b) {
  for (uint16_t i = 0; i < LED_COUNT; ++i) strip.setPixelColor(i, strip.Color(r, g, b));
  strip.show();
}

void batteryColor() {
  uint8_t r = 0, g = 0;
  if (cachedPct > 60) {
    g = 60;
  } else if (cachedPct > 30) {
    r = 70;
    g = 45;
  } else {
    r = 80;
  }
  // Fill the ring up to the battery level.
  uint8_t lit = (uint8_t)((uint32_t)cachedPct * LED_COUNT / 100 + 1);
  for (uint16_t i = 0; i < LED_COUNT; ++i) {
    if (i < lit) {
      strip.setPixelColor(i, strip.Color(r, g, 0));
    } else {
      strip.setPixelColor(i, 0);
    }
  }
  strip.show();
}

void rainbow() {
  for (uint16_t i = 0; i < LED_COUNT; ++i) {
    uint16_t hue = (uint16_t)(phase + i * 65536UL / LED_COUNT);
    strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue)));
  }
  strip.show();
  phase += 900;
}

}  // namespace

void begin() {
  strip.begin();
  strip.setBrightness(60);
  strip.clear();
  strip.show();
}

void setMode(uint8_t mode) {
  currentMode = mode;
  lastUpdate = 0;
  update(cachedPct);
}

uint8_t mode() { return currentMode; }

void update(uint8_t batteryPct) {
  cachedPct = batteryPct;
  uint32_t interval = (currentMode == 2) ? 60 : 1000;
  if (millis() - lastUpdate < interval) return;
  lastUpdate = millis();

  switch (currentMode) {
    case 0:
      fill(0, 0, 0);
      break;
    case 1:
      batteryColor();
      break;
    case 2:
      rainbow();
      break;
    default:
      fill(30, 30, 30);
      break;
  }
}

}  // namespace leds
