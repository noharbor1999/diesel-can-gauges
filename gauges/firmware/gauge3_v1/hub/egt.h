// egt.h - MAX31855 thermocouple amplifier, read bit by bit (one 32-bit frame, so the reading and its fault bits
// always belong together). Decoding is plain C++ and is tested on a PC (tools/render_previews/test_egt.cpp).
//
// Frame (datasheet): D31..D18 probe temperature, 0.25 C steps | D17 always 0 | D16 any fault |
// D15..D4 the chip's own (cold junction) temperature, 0.0625 C steps | D3 always 0 |
// D2 probe shorted to VCC | D1 probe shorted to GND | D0 probe open.
#pragma once
#include <stdint.h>

enum : uint8_t { EGT_OPEN = 1, EGT_SHORT_GND = 2, EGT_SHORT_VCC = 4, EGT_NO_CHIP = 8 };

struct EgtFrame {
  uint32_t raw;      // the 32 bits as they came
  float probe_c;     // probe temperature, C. NOT to be trusted when fault is set
  float chip_c;      // cold junction temperature, C
  uint8_t fault;     // EGT_* bits
};

static inline EgtFrame egt_decode(uint32_t raw) {
  EgtFrame f; f.raw = raw;
  f.probe_c = (float)((int32_t)raw >> 18) * 0.25f;
  f.chip_c = (float)((int32_t)(raw << 16) >> 20) * 0.0625f;
  f.fault = raw & 7;
  // all zeros = nothing answers on the data wire. A reserved bit at 1 = the wire floats or is stuck high.
  if (raw == 0 || (raw & 0x00020008u)) f.fault = EGT_NO_CHIP;
  else if ((raw & 0x00010000u) && !f.fault) f.fault = EGT_NO_CHIP;      // fault flag without a cause: bad frame
  return f;
}
// May this frame be shown on the gauge? accept_gnd = the saved console option.
static inline bool egt_usable(const EgtFrame& f, bool accept_gnd) {
  return f.fault == 0 || (accept_gnd && f.fault == EGT_SHORT_GND);
}
