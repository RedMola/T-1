#include "audio.h"

#include <driver/i2s.h>
#include <math.h>

#include "board.h"

namespace audio {

namespace {

bool ready = false;

constexpr i2s_port_t TX_PORT = I2S_NUM_1;
constexpr i2s_port_t RX_PORT = I2S_NUM_0;
constexpr int SAMPLE_RATE = 16000;
constexpr int TONE_SAMPLES = 256;

void setupSpeaker() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 256;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;
  cfg.fixed_mclk = 0;

  if (i2s_driver_install(TX_PORT, &cfg, 0, nullptr) != ESP_OK) return;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_SPK_BCLK;
  pins.ws_io_num = PIN_SPK_LRCK;
  pins.data_out_num = PIN_SPK_DATA;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  i2s_set_pin(TX_PORT, &pins);
}

void setupMic() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM);
  cfg.sample_rate = SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 256;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = false;
  cfg.fixed_mclk = 0;

  if (i2s_driver_install(RX_PORT, &cfg, 0, nullptr) != ESP_OK) return;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_MIC_CLK;
  pins.ws_io_num = I2S_PIN_NO_CHANGE;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = PIN_MIC_DATA;
  i2s_set_pin(RX_PORT, &pins);
}

}  // namespace

void begin() {
  if (ready) return;
  setupSpeaker();
  setupMic();
  ready = true;
}

void beep(uint16_t frequencyHz, uint16_t ms) {
  if (!ready || frequencyHz < 100 || frequencyHz > 7000) return;

  int16_t buffer[TONE_SAMPLES * 2];
  const uint32_t total = (uint32_t)SAMPLE_RATE * ms / 1000;
  const uint32_t period = (uint32_t)SAMPLE_RATE / frequencyHz;
  if (period < 2) return;

  uint32_t written = 0;
  uint32_t phase = 0;
  while (written < total) {
    uint32_t chunk = total - written;
    if (chunk > TONE_SAMPLES) chunk = TONE_SAMPLES;

    for (uint32_t i = 0; i < chunk; ++i) {
      int16_t sample = (phase < period / 2) ? 9000 : -9000;
      phase = (phase + 1) % period;
      buffer[i * 2] = sample;
      buffer[i * 2 + 1] = sample;
    }
    size_t bytes = 0;
    i2s_write(TX_PORT, buffer, chunk * 4, &bytes, pdMS_TO_TICKS(50));
    written += chunk;
  }

  // Short silence so the next tone starts clean.
  memset(buffer, 0, sizeof(buffer));
  size_t bytes = 0;
  i2s_write(TX_PORT, buffer, 64, &bytes, pdMS_TO_TICKS(20));
}

uint8_t micLevel() {
  if (!ready) return 0;

  int16_t samples[256];
  size_t bytes = 0;
  if (i2s_read(RX_PORT, samples, sizeof(samples), &bytes, pdMS_TO_TICKS(60)) != ESP_OK) return 0;

  uint16_t n = (uint16_t)(bytes / sizeof(int16_t));
  int32_t peak = 0;
  for (uint16_t i = 0; i < n; ++i) {
    int32_t v = samples[i];
    if (v < 0) v = -v;
    if (v > peak) peak = v;
  }

  int32_t level = peak * 100 / 12000;
  if (level > 100) level = 100;
  return (uint8_t)level;
}

}  // namespace audio
