// PC test of hub/egt.h: known frames and every fault.
#include "../../hub/egt.h"
#include <stdio.h>
#include <math.h>
#include <initializer_list>
static int bad = 0;
static uint32_t frame(float c, float chip, int f) { return ((uint32_t)((int32_t)lroundf(c / .25f) & 0x3FFF) << 18) | (f ? 1u << 16 : 0) | (((uint32_t)((int32_t)lroundf(chip / .0625f)) & 0xFFF) << 4) | f; }
static void t(const char* n, bool ok) { if (!ok) { bad++; printf("FAIL %s\n", n); } }
int main() {
  // datasheet examples: +1600 C = 0110 0100 0000 00, -250 C = 1111 0000 0110 00; chip +127, -55 C
  t("1600", egt_decode(0x64000000u | 0x10).probe_c == 1600.f); t("-250", egt_decode(0xF0600010u).probe_c == -250.f);
  t("chip 127", egt_decode(0x7F00u).chip_c == 127.f); t("chip -55", egt_decode(0xC900u).chip_c == -55.f);
  for (float c = -250; c <= 1350; c += 12.25f) for (float j = -40; j <= 120; j += 7.0625f) { EgtFrame e = egt_decode(frame(c, j, 0)); if (!e.raw) continue; t("round trip", e.probe_c == c && e.chip_c == j && !e.fault && egt_usable(e, false)); }
  for (int f = 1; f < 8; f++) { EgtFrame e = egt_decode(frame(700, 25, f)); t("fault kept", e.fault == f); t("never by default", !egt_usable(e, false)); t("only ground", egt_usable(e, true) == (f == EGT_SHORT_GND)); }
  for (uint32_t r : {0u, 0xFFFFFFFFu, 0x00020000u, 8u, 0x00010190u}) { EgtFrame e = egt_decode(r); t("no chip", e.fault == EGT_NO_CHIP && !egt_usable(e, true)); }
  printf("egt: %s\n", bad ? "FAILED" : "all passed"); return bad != 0;
}
