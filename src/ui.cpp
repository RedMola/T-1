#include "ui.h"

#include "board.h"

namespace ui {

TFT_eSPI tft;

namespace {

constexpr int16_t STATUS_H = 22;
constexpr int16_t HINT_Y = 152;
constexpr int16_t BODY_TOP = STATUS_H + 4;

constexpr int16_t PLOT_TOP = 50;
constexpr int16_t PLOT_BOTTOM = 141;
constexpr int16_t PLOT_X = 3;
constexpr uint8_t BAR_COUNT = 45;
constexpr int16_t BAR_W = 6;
constexpr int16_t BAR_GAP = 1;

constexpr uint8_t LIST_ROWS = 5;
constexpr uint8_t TEXT_ROWS = 10;

uint16_t barColor(float dbm, float floorDbm) {
  float pct = (dbm - floorDbm) / (-30.0f - floorDbm);
  if (pct > 1.0f) pct = 1.0f;
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 0.80f) return COL_HOT;
  if (pct > 0.62f) return COL_WARN;
  if (pct > 0.38f) return COL_OK;
  if (pct > 0.18f) return COL_ACCENT;
  return 0x2124;
}

}  // namespace

void begin() {
  tft.init();
  tft.setRotation(3);  // landscape 320x170
  tft.fillScreen(COL_BG);
  tft.setTextWrap(false);

  ledcSetup(7, 5000, 8);
  ledcAttachPin(PIN_LCD_BL, 7);
  backlight(85);
}

void backlight(uint8_t percent) {
  if (percent > 100) percent = 100;
  ledcWrite(7, (uint32_t)percent * 255 / 100);
}

void splash() {
  tft.fillScreen(COL_BG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_ACCENT, COL_BG);
  tft.drawString(FW_NAME, DISP_W / 2, 56, 4);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString("multi-tool v" FW_VERSION, DISP_W / 2, 90, 2);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.drawString("Sub-GHz  NFC  IR  WiFi", DISP_W / 2, 118, 2);
}

void statusBar(const String& title, const String& right, uint16_t accent) {
  tft.fillRect(0, 0, DISP_W, STATUS_H, COL_PANEL);
  tft.fillRect(0, STATUS_H - 2, DISP_W, 2, accent);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_PANEL);
  tft.setTextPadding(190);
  tft.drawString(title, 6, STATUS_H / 2 - 1, 2);
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_PANEL);
  tft.setTextPadding(110);
  tft.drawString(right, DISP_W - 6, STATUS_H / 2 - 1, 2);
  tft.setTextPadding(0);
}

void footer(const String& text) {
  tft.fillRect(0, HINT_Y, DISP_W, DISP_H - HINT_Y, COL_BG);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(DISP_W - 10);
  tft.drawString(text, 6, HINT_Y + 9, 1);
  tft.setTextPadding(0);
}

void bodyClear() {
  tft.fillRect(0, STATUS_H, DISP_W, HINT_Y - STATUS_H, COL_BG);
}

namespace {

void drawList(const String* items, uint8_t count, uint8_t sel, uint8_t scroll,
              const String& subtitle) {
  bodyClear();

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(DISP_W - 20);
  tft.drawString(subtitle, 8, BODY_TOP + 8, 1);
  tft.setTextPadding(0);

  const int16_t rowH = 24;
  const int16_t top = BODY_TOP + 17;

  for (uint8_t r = 0; r < LIST_ROWS; ++r) {
    uint8_t i = (uint8_t)(scroll + r);
    if (i >= count) break;
    int16_t y = top + r * rowH;
    bool selected = (i == sel);

    if (selected) {
      tft.fillRoundRect(4, y, DISP_W - 14, rowH - 3, 4, COL_ACCENT);
      tft.setTextColor(COL_BG, COL_ACCENT);
    } else {
      tft.setTextColor(COL_TEXT, COL_BG);
    }
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(DISP_W - 30);
    tft.drawString(items[i], 14, y + (rowH - 3) / 2, 2);
    tft.setTextPadding(0);
  }

  // Scroll hints
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  if (scroll > 0) tft.drawString("^", DISP_W - 4, top + 8, 2);
  if ((uint8_t)(scroll + LIST_ROWS) < count)
    tft.drawString("v", DISP_W - 4, top + LIST_ROWS * rowH - 22, 2);
}

}  // namespace

void listMenu(const char* const* items, uint8_t count, uint8_t sel, uint8_t scroll,
              const String& subtitle) {
  String converted[24];
  uint8_t n = count > 24 ? 24 : count;
  for (uint8_t i = 0; i < n; ++i) converted[i] = items[i];
  drawList(converted, n, sel, scroll, subtitle);
}

void listMenu(const String* items, uint8_t count, uint8_t sel, uint8_t scroll,
              const String& subtitle) {
  drawList(items, count, sel, scroll, subtitle);
}

void textScreen(const String* lines, uint8_t count, uint8_t scroll, uint8_t visible) {
  bodyClear();
  if (visible > TEXT_ROWS) visible = TEXT_ROWS;

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(DISP_W - 12);

  for (uint8_t r = 0; r < visible; ++r) {
    uint8_t i = (uint8_t)(scroll + r);
    if (i >= count) break;
    tft.drawString(lines[i], 6, BODY_TOP + 4 + r * 12, 1);
  }
  tft.setTextPadding(0);
}

void bigValue(const String& caption, const String& value, const String& sub) {
  bodyClear();

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(DISP_W - 16);
  tft.drawString(caption, DISP_W / 2, BODY_TOP + 12, 2);

  tft.setTextColor(COL_TEXT, COL_BG);
  tft.drawString(value, DISP_W / 2, BODY_TOP + 48, 4);

  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString(sub, DISP_W / 2, BODY_TOP + 86, 2);
  tft.setTextPadding(0);
}

void spectrumFrame(const String& bandName, float centerMHz, float spanMHz) {
  tft.fillRect(0, STATUS_H, DISP_W, PLOT_TOP - STATUS_H, COL_BG);

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(170);
  tft.drawString(String(centerMHz, 2) + " MHz", 6, STATUS_H + 10, 4);

  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(150);
  tft.drawString(String(spanMHz, 0) + " MHz span", DISP_W - 6, STATUS_H + 5, 1);
  tft.drawString(bandName, DISP_W - 6, STATUS_H + 17, 1);
  tft.setTextPadding(0);

  tft.drawFastHLine(0, PLOT_TOP - 2, DISP_W, COL_PANEL);
  tft.fillRect(0, PLOT_BOTTOM, DISP_W, HINT_Y - PLOT_BOTTOM, COL_BG);

  float start = centerMHz - spanMHz / 2.0f;
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(String(start, 1), 3, PLOT_BOTTOM + 2, 1);
  tft.setTextDatum(TC_DATUM);
  tft.drawString(String(centerMHz, 1), DISP_W / 2, PLOT_BOTTOM + 2, 1);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(String(centerMHz + spanMHz / 2.0f, 1), DISP_W - 3, PLOT_BOTTOM + 2, 1);
}

void spectrumBars(const float* dbm, const float* peak, uint8_t count, float floorDbm) {
  const int16_t plotH = PLOT_BOTTOM - PLOT_TOP - 4;
  const float ceilDbm = -30.0f;

  for (uint8_t i = 0; i < count && i < BAR_COUNT; ++i) {
    int16_t x = PLOT_X + i * (BAR_W + BAR_GAP);

    float level = dbm[i];
    if (level < floorDbm) level = floorDbm;
    if (level > ceilDbm) level = ceilDbm;
    int16_t h = (int16_t)((level - floorDbm) / (ceilDbm - floorDbm) * plotH);
    if (h < 1) h = 1;

    tft.fillRect(x, PLOT_TOP, BAR_W, plotH, COL_BG);
    tft.fillRect(x, PLOT_BOTTOM - 4 - h, BAR_W, h, barColor(dbm[i], floorDbm));

    if (peak != nullptr) {
      float p = peak[i];
      if (p < floorDbm) p = floorDbm;
      if (p > ceilDbm) p = ceilDbm;
      int16_t ph = (int16_t)((p - floorDbm) / (ceilDbm - floorDbm) * plotH);
      if (ph < 1) ph = 1;
      tft.drawFastHLine(x, PLOT_BOTTOM - 4 - ph, BAR_W, COL_TEXT);
    }
  }
}

void analyzerFrame(float centerMHz, float dbm) {
  bodyClear();

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(170);
  tft.drawString(String(centerMHz, 2) + " MHz", 6, BODY_TOP + 10, 4);
  tft.setTextPadding(0);

  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(140);
  tft.drawString(String(dbm, 0) + " dBm", DISP_W - 6, BODY_TOP + 6, 4);
  tft.setTextPadding(0);

  tft.drawFastHLine(0, PLOT_TOP, DISP_W, COL_PANEL);
  tft.fillRect(0, PLOT_BOTTOM, DISP_W, HINT_Y - PLOT_BOTTOM, COL_BG);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString("now", 3, PLOT_BOTTOM + 2, 1);
  tft.setTextDatum(TR_DATUM);
  tft.drawString("2 s ago", DISP_W - 3, PLOT_BOTTOM + 2, 1);
}

void analyzerValue(float dbm) {
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(140);
  tft.drawString(String(dbm, 0) + " dBm", DISP_W - 6, BODY_TOP + 6, 4);
  tft.setTextPadding(0);
}

void historyBars(const float* dbm, uint8_t count, float floorDbm) {
  const int16_t plotH = PLOT_BOTTOM - PLOT_TOP - 6;
  const float ceilDbm = -30.0f;

  for (uint8_t i = 0; i < count && i < BAR_COUNT; ++i) {
    int16_t x = PLOT_X + i * (BAR_W + BAR_GAP);
    float level = dbm[i];
    if (level < floorDbm) level = floorDbm;
    if (level > ceilDbm) level = ceilDbm;
    int16_t h = (int16_t)((level - floorDbm) / (ceilDbm - floorDbm) * plotH);
    if (h < 1) h = 1;
    tft.fillRect(x, PLOT_TOP + 4, BAR_W, plotH, COL_BG);
    tft.fillRect(x, PLOT_BOTTOM - 2 - h, BAR_W, h, barColor(dbm[i], floorDbm));
  }
}

void meterScreen(float centerMHz) {
  bodyClear();
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(170);
  tft.drawString(String(centerMHz, 2) + " MHz", 6, BODY_TOP + 12, 4);
  tft.setTextPadding(0);
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString("raw packet view", DISP_W - 6, BODY_TOP + 12, 1);
  tft.drawFastHLine(0, STATUS_H + 30, DISP_W, COL_PANEL);
}

void rssiMeter(float dbm) {
  const int16_t y = STATUS_H + 36;
  const int16_t w = 150;
  const int16_t h = 12;
  const float floorDbm = -110.0f;

  float pct = (dbm - floorDbm) / (-30.0f - floorDbm);
  if (pct < 0) pct = 0;
  if (pct > 1) pct = 1;

  tft.fillRect(6, y, w, h, COL_PANEL);
  tft.fillRect(6, y, (int16_t)(pct * w), h, barColor(dbm, floorDbm));

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(120);
  tft.drawString(String(dbm, 0) + " dBm", 164, y + h / 2, 2);
  tft.setTextPadding(0);
}

void packetView(const String& hexDump, float rssi, float lqi, uint32_t count) {
  const int16_t y = STATUS_H + 56;
  tft.fillRect(0, y - 2, DISP_W, HINT_Y - y, COL_BG);

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(DISP_W - 12);
  tft.drawString("pkts " + String(count) + "   rssi " + String(rssi, 0) + "   lqi " + String(lqi, 0),
                 6, y + 6, 1);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_ACCENT, COL_BG);
  tft.drawString(hexDump, 6, y + 18, 1);
  tft.setTextPadding(0);
}

void nrfFrame(uint8_t channel, uint16_t packets) {
  bodyClear();

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(200);
  tft.drawString("ch " + String(channel) + "  " + String(2400 + channel) + " MHz", 6,
                 BODY_TOP + 8, 2);
  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextPadding(120);
  tft.drawString(String(packets) + " pkts", DISP_W - 6, BODY_TOP + 8, 2);
  tft.setTextPadding(0);

  tft.drawFastHLine(0, PLOT_TOP, DISP_W, COL_PANEL);

  tft.fillRect(0, PLOT_BOTTOM, DISP_W, HINT_Y - PLOT_BOTTOM, COL_BG);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextDatum(TL_DATUM);
  tft.drawString("2400", 34, PLOT_BOTTOM + 1, 1);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("2460", 160, PLOT_BOTTOM + 1, 1);
  tft.setTextDatum(TR_DATUM);
  tft.drawString("2525", 286, PLOT_BOTTOM + 1, 1);
}

void nrfBars(const uint8_t* values, uint8_t count, uint8_t maxValue, uint8_t highlight) {
  if (values == nullptr || count == 0) return;
  if (maxValue == 0) maxValue = 1;

  const int16_t plotH = PLOT_BOTTOM - PLOT_TOP - 4;
  const int16_t startX = (int16_t)((DISP_W - (int16_t)count * 2) / 2);

  for (uint8_t i = 0; i < count; ++i) {
    int16_t x = (int16_t)(startX + (int16_t)i * 2);
    int16_t h = (int16_t)((uint32_t)values[i] * plotH / maxValue);
    if (h < 1) h = 1;

    tft.fillRect(x, PLOT_TOP + 2, 2, plotH, COL_BG);

    uint16_t color = COL_PANEL;
    if (values[i] > 0) {
      uint8_t pct = (uint8_t)((uint32_t)values[i] * 100 / maxValue);
      if (pct > 80) {
        color = COL_HOT;
      } else if (pct > 55) {
        color = COL_WARN;
      } else if (pct > 30) {
        color = COL_OK;
      } else {
        color = COL_ACCENT;
      }
    }
    if (i == highlight) color = COL_TEXT;

    tft.fillRect(x, (int16_t)(PLOT_TOP + 2 + (plotH - h)), 2, h, color);
  }
}

void channelBars(const uint8_t* counts, uint8_t count, uint8_t highlight) {
  if (counts == nullptr || count == 0) return;

  uint8_t maxValue = 1;
  for (uint8_t i = 0; i < count; ++i) {
    if (counts[i] > maxValue) maxValue = counts[i];
  }

  const int16_t top = 104;
  const int16_t bottom = 148;
  const int16_t barH = 30;
  const int16_t barW = 10;
  const int16_t gap = 4;
  const int16_t startX = (int16_t)((DISP_W - (int16_t)count * (barW + gap)) / 2);

  tft.fillRect(0, top - 2, DISP_W, HINT_Y - top + 2, COL_BG);

  for (uint8_t i = 0; i < count; ++i) {
    int16_t x = (int16_t)(startX + i * (barW + gap));
    int16_t h = (int16_t)((uint32_t)counts[i] * barH / maxValue);
    if (counts[i] > 0 && h < 2) h = 2;

    tft.fillRect(x, top, barW, barH, COL_PANEL);
    if (counts[i] > 0) {
      tft.fillRect(x, (int16_t)(bottom - 12 - h), barW, h, i == highlight ? COL_TEXT : COL_ACCENT);
    }

    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(COL_DIM, COL_BG);
    tft.drawString(String(i + 1), x + barW / 2, bottom - 10, 1);
  }
}

void infoScreen(const String* lines, uint8_t count) {
  bodyClear();
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(DISP_W - 12);
  for (uint8_t i = 0; i < count && i < 7; ++i) {
    tft.drawString(lines[i], 8, BODY_TOP + 4 + i * 17, 2);
  }
  tft.setTextPadding(0);
}

void waveform(const uint16_t* durations, uint16_t count) {
  bodyClear();

  const int16_t y0 = PLOT_TOP + 6;
  const int16_t y1 = PLOT_BOTTOM - 6;
  const int16_t midY = (y0 + y1) / 2;

  tft.fillRect(0, y0, DISP_W, y1 - y0, COL_PANEL);
  if (count == 0) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COL_DIM, COL_PANEL);
    tft.drawString("no signal", DISP_W / 2, midY, 2);
    return;
  }

  uint32_t total = 0;
  for (uint16_t i = 0; i < count; ++i) total += durations[i];
  if (total == 0) total = 1;

  float x = 2;
  bool high = true;
  uint16_t halfAmp = (uint16_t)((y1 - y0) / 2 - 2);
  tft.drawFastHLine(0, midY, DISP_W, COL_DIM);

  for (uint16_t i = 0; i < count; ++i) {
    float w = (float)durations[i] / (float)total * (DISP_W - 4);
    if (w < 0.4f) w = 0.4f;
    int16_t yy = high ? (int16_t)(midY - halfAmp) : (int16_t)(midY + halfAmp);
    tft.drawFastHLine((int16_t)x, yy, (int16_t)w, COL_ACCENT);
    x += w;
    high = !high;
    if (x > DISP_W - 2) break;
  }
}

void progress(uint8_t pct, const String& label) {
  bodyClear();
  const int16_t y = 64;
  tft.fillRect(10, y, DISP_W - 20, 16, COL_PANEL);
  if (pct > 100) pct = 100;
  tft.fillRect(10, y, (DISP_W - 20) * pct / 100, 16, COL_ACCENT);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextPadding(DISP_W - 20);
  tft.drawString(label, DISP_W / 2, y + 34, 2);
  tft.setTextPadding(0);
}

}  // namespace ui
