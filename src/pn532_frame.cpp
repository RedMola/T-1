#include "pn532_frame.h"

namespace pn532_frame {

uint8_t build(uint8_t command, const uint8_t* params, uint8_t paramLen, uint8_t* out,
              uint8_t outSize) {
  // 3 start bytes + LEN + LCS + TFI + command + params + DCS + 0x00
  uint8_t total = (uint8_t)(paramLen + 9);
  if (out == nullptr || outSize < total) return 0;

  uint8_t len = (uint8_t)(paramLen + 2);  // TFI + command + params
  uint8_t lcs = (uint8_t)(~len + 1);

  uint8_t i = 0;
  out[i++] = 0x00;
  out[i++] = 0x00;
  out[i++] = 0xFF;
  out[i++] = len;
  out[i++] = lcs;
  out[i++] = 0xD4;
  out[i++] = command;

  uint8_t sum = (uint8_t)(0xD4 + command);
  for (uint8_t p = 0; p < paramLen; ++p) {
    out[i++] = params[p];
    sum = (uint8_t)(sum + params[p]);
  }

  out[i++] = (uint8_t)(~sum + 1);
  out[i++] = 0x00;
  return i;
}

bool parse(const uint8_t* raw, uint8_t rawLen, uint8_t* out, uint8_t outSize, uint8_t& outLen) {
  outLen = 0;
  if (raw == nullptr || rawLen < 9) return false;

  for (uint8_t s = 0; (uint8_t)(s + 6) < rawLen; ++s) {
    if (raw[s] != 0x00 || raw[s + 1] != 0x00 || raw[s + 2] != 0xFF) continue;

    uint8_t len = raw[s + 3];
    if (raw[s + 4] != (uint8_t)(~len + 1)) continue;
    if (len < 2) continue;
    if ((uint16_t)s + 5 + len + 2 > rawLen) continue;
    if (raw[s + 5] != 0xD5) continue;

    uint8_t payload = (uint8_t)(len - 1);  // drop TFI
    if (payload > outSize) payload = outSize;
    for (uint8_t i = 0; i < payload; ++i) out[i] = raw[s + 6 + i];
    outLen = payload;
    return true;
  }
  return false;
}

}  // namespace pn532_frame
