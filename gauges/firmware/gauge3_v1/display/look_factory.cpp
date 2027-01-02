// look_factory.cpp - FACTORY: an analog truck cluster at night. A dial over the top, a hub with the name in the
// middle, and the number in its own window below, where the needle never goes.
// The hub says what is wrong:
//   normal  : grey scale, amber needle, the name alone in the hub
//   warning : a filled amber plate with one word, the number and the warning zone go amber
//   alarm   : the whole face turns white with black print. In the dark half of the blink the same drawing is white on
//             black with a WHITE hub, so nothing moves, the word stays, and it can't be taken for normal
//   muted   : word in an outline, the number on a grey plate with a white edge. Does not blink
//   an alarm on a value that is not on screen: a wide plate across the hub, blinking white and grey. Muted: outline only
// Selected  : the bezel itself turns white. Nothing else does that.
// Colour-blind safe: amber is the only colour. State = word + plate shape + brightness.
#include "looks.h"
#include "fonts_factory.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HEX(h) RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)
#define W_ HEX(0xf3f7fb)
#define G_ HEX(0xa9b8c6)
#define D_ HEX(0x66737f)
#define K_ HEX(0x07090c)
#define AMB HEX(0xffa02e)
#define AMB_LT HEX(0xffc06a)
#define AMB_DK HEX(0xe87400)
#define RULE HEX(0x2b333c)
#define GREY_PLATE HEX(0x8c9aa8)     // dark half of a blinking plate: still filled, so not the muted outline
#define RAD 0.0174532925f
#define DEG_F "\x7f" "F"

static const float C = 240, PX = 240, PY = 217, RT = 155;   // screen centre, needle pivot, outer end of the ticks
static const float A0 = 170, SPAN = 200, HUB = 55;
static const float DIG_Y = 369, YB = 404, YC = 433, YD = 453; // number, info line, second line, page dots
static const float CAPH = 0.711f;                           // capital height / font size

static void T(Canvas& cv, float x, float y, const char* s, const Font& f, uint16_t c, int al = AL_CENTER, int fl = 0) { gfx_textf(cv, f, x, y, s, c, al, 0, fl); }
static void pp(float r, float a, float* x, float* y) { gfx_polar(PX, PY, r, a, x, y); }
static void radial(Canvas& cv, float r0, float r1, float a, float w, uint16_t c) { float x, y, u, v; pp(r0, a, &x, &y); pp(r1, a, &u, &v); gfx_seg(cv, x, y, u, v, w, c); }
static void num(char* b, size_t n, float v, int dec, bool commas = false) {     // never "-0" or "-0.0"
  if (fabsf(v) < (dec ? 0.05f : 0.5f)) v = 0;
  ui_num(b, n, v, dec, commas);
}

// ------------------------------------------------------------------ plates
enum { NONE = -1 };
// x = centre, y = baseline of the text. bg / line: a colour or NONE. h 0 = text height + 14.
static void pill(Canvas& cv, float x, float y, const char* s, const Font& f, float size, int bg, uint16_t fg, int line, float pad = 11, float h = 0) {
  if (h <= 0) h = size * CAPH + 14;
  float w = gfx_textf_w(f, s) + 2 * pad, top = y - size * CAPH * 0.5f - h * 0.5f;
  if (bg != NONE) gfx_rbox(cv, x - w / 2, top, w, h, 6, gfx_solid((uint16_t)bg));
  if (line != NONE) gfx_rbox_line(cv, x - w / 2, top, w, h, 6, 2.5f, (uint16_t)line);
  T(cv, x, y, s, f, fg);
}
// An alarm that the page itself does not show, on pages without a hub. Takes the largest print that fits the round glass.
static void head_alarm(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* word) {
  bool muted = p.flags & F_MUTED; char t[32]; snprintf(t, sizeof t, muted ? "%s MUTED" : "%s!", word);
  const Font* f = muted ? &FA_P25 : &FA_P30; float size = muted ? 25 : 30, y = muted ? 69 : 65, h = muted ? 30 : 36, pad = 11;
  float e = 240 - (y - size * CAPH / 2 - h / 2), room = 2 * sqrtf(218.f * 218.f - e * e);
  if (gfx_textf_w(*f, t) + 2 * pad > room) {
    f = &FA_H24B; size = 24; y = 69; h = 30; pad = 8;
    if (muted && gfx_textf_w(*f, t) + 2 * pad > room) { int n = (int)strcspn(word, " "); snprintf(t, sizeof t, "%.*s MUTED", n, word); }   // still too wide: "BOOST MUTED"
  }
  if (muted) pill(cv, C, y, t, *f, size, K_, W_, W_, pad, h);
  else pill(cv, C, y, t, *f, size, ui_blink(L) ? W_ : GREY_PLATE, K_, NONE, pad, h);
}
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static const char* gauge_alarm(const G3Packet& p, int role) {
  if (role == 1) return p.alarms & A_EGT_ALARM ? "EGT HIGH" : nullptr;
  if (role == 2) { bool b = p.alarms & A_BOOST_ALARM, e = p.alarms & A_EBP_ALARM; return b && e ? "BOOST+EBP HIGH" : b ? "BOOST HIGH" : e ? "EBP HIGH" : nullptr; }
  return rail_alarm(p);
}

// Second line: a message first, then the test tag and the rail difference. lit = black print on the white alarm face.
static void foot(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* second = "", bool lit = false, float y = YC, bool say_can = false) {
  uint16_t ink = lit ? K_ : W_, inv = lit ? W_ : K_;
  if (ui_toast(L)) { pill(cv, C, y + 2, L.toast, FA_P26, 26, ink, inv, NONE, 14, 34); return; }
  bool can = (p.flags & F_CAN_OK) || !say_can, test = p.flags & (F_TEST_MODE | F_SWEEP), sweep = p.flags & F_SWEEP;
  if (test && second[0]) { pill(cv, C - 66, y, "TEST", FA_P24, 24, NONE, ink, ink, 7, 27); T(cv, C + 38, y, second, FA_H24B, ink); return; }
  const char* t = sweep ? (can ? "TEST SWEEP" : "SWEEP / NO CAN") : test ? (can ? "TEST" : "TEST / NO CAN") : can ? "" : "NO CAN";
  if (t[0] && !second[0]) pill(cv, C, y, t, FA_P24, 24, NONE, ink, ink, 10, 29);
  else if (second[0]) T(cv, C, y - 1, second, FA_D25, ink);
}
static void dots(Canvas& cv, int cur, uint16_t ink, uint16_t off) {
  for (int i = 0; i < UP_COUNT; i++) {
    float x = C + (i - (UP_COUNT - 1) * 0.5f) * 18;
    if (i == cur) gfx_rbox(cv, x - 7, YD - 3, 14, 6, 3, gfx_solid(ink)); else gfx_dot(cv, x, YD, 3.5f, gfx_solid(off));
  }
}

// ------------------------------------------------------------------ the dials
enum Kind { K_EGT, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT, K_NONE };
enum Mode { OK = 0, WARN, LIT, DARK, MUTED, OFF };       // LIT and DARK = the two halves of an alarm's blink
struct Dial {
  int v, v2, dec; float lo, hi, step; int n, maj;        // n small steps, a long tick with a number every maj
  const char *t1, *t2, *brief, *unit, *unit2; const Font* f; float size;
};
static const Dial DI[] = {
  {V_EGT, -1, 0, 0, 2000, 100, 20, 5, "EGT", "", "EGT", DEG_F, "", &FA_H38, 38},
  {V_BOOST, -1, 1, 0, 40, 2, 20, 5, "BOOST", "", "BOOST", "PSI", "", &FA_H31, 31},
  {V_EBP, -1, 1, 0, 80, 5, 16, 4, "EXHAUST", "BRAKE", "BRAKE", "PSI", "EBP", &FA_H24B, 24},
  {V_FRP_ACT, V_FRP_CMD, 0, 0, 30000, 2000, 15, 5, "RAIL", "", "RAIL", "PSI", "", &FA_H38, 38},
  {V_LOAD, V_PEDAL, 0, 0, 100, 5, 20, 5, "LOAD", "", "LOAD", "%", "", &FA_H38, 38},
  {V_IAT, -1, 0, 0, 250, 10, 25, 5, "INTAKE", "AIR", "INTAKE", DEG_F, "", &FA_H28, 28},
  {V_BATT, -1, 1, 10, 16, 0.25f, 24, 4, "BATTERY", "", "BATT", "V", "", &FA_H24, 24},
};
#define RAIL_ZONE 27000.f                                // high zone, a reference and not a limit that the driver sets
static float ang(const Dial& d, float v) { return A0 + SPAN * ui_frac(v, d.lo, d.hi); }
static bool finite_(float v) { return v > -1e7f && v < 1e7f; }

// Zones as angles: hatched from w0 to w1, solid from r0 to r1. Empty when both ends are equal.
struct Zones { float w0, w1, r0, r1; };
static Zones zones(Kind k, const G3Packet& p) {          // the limits are the driver's own settings
  const Dial& d = DI[k]; const float* s = p.set_val; Zones z = {A0, A0, A0 + SPAN, A0 + SPAN}; float w, a;
  switch (k) {
    case K_EGT: w = s[S_EGT_WARN]; a = s[S_EGT_ALARM]; break;
    case K_BOOST: w = s[S_BOOST_WARN]; a = s[S_BOOST_ALARM]; break;
    case K_BRAKE: w = s[S_EBP_WARN]; a = s[S_EBP_ALARM]; break;
    case K_RAIL: z.r0 = ang(d, RAIL_ZONE); return z;
    case K_IAT: z.w0 = ang(d, s[S_IAT_WARN]); z.w1 = A0 + SPAN; return z;
    case K_BATT: z.w1 = ang(d, s[S_BATT_LOW]); return z;
    default: return z;
  }
  if (w > a) w = a;                                      // warning set above the alarm: only the solid zone is left
  z.w0 = ang(d, w); z.w1 = z.r0 = ang(d, a); return z;
}

// Everything that stands still is drawn once into the face buffer. The key is made from this whole struct.
struct FaceSpec { int kind, mode, sel, page; Zones z; };
static FaceSpec FS;

// Dithering for soft glows: RGB565 has only a few steps between these greys. A colour is packed with 5 extra bits a channel.
static uint32_t pack(float r, float g, float b) { return (uint32_t)(r * 31 * 32 / 255) << 22 | (uint32_t)(g * 63 * 32 / 255) << 11 | (uint32_t)(b * 31 * 32 / 255); }
static inline uint16_t unpack(uint32_t v) { return (uint16_t)((v >> 27) << 11 | ((v >> 16) & 63) << 5 | ((v >> 5) & 31)); }
static void dither_row(int y, uint32_t* add) {           // add[x & 3]
  static const uint8_t BAY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  for (int i = 0; i < 4; i++) { uint32_t d = BAY[y & 3][i] * 2u + 1; add[i] = d << 22 | d << 11 | d; }
}
// Bezel, and the glass: a soft glow around the pivot, dithered.
static void plain(Canvas& cv, bool sel, int flat) {
  gfx_clear(cv, 0);
  const float R = sel ? 220 : 222.5f;
  if (flat != NONE) gfx_dot(cv, C, C, R + 0.6f, gfx_solid((uint16_t)flat));
  else {
    static uint32_t lut[480]; static bool made = false;  // colour by distance squared
    if (!made) {
      made = true; const float s0[3] = {0x1b, 0x22, 0x2a}, s1[3] = {0x0d, 0x11, 0x15}, s2[3] = {0x06, 0x08, 0x0a};
      for (int i = 0; i < 480; i++) {
        float t = sqrtf(i * 128 + 64.f) / 222.f; t = t > 1 ? 1 : t; float u = t < 0.7f ? t / 0.7f : (t - 0.7f) / 0.3f; const float *a = t < 0.7f ? s0 : s1, *b = t < 0.7f ? s1 : s2;
        lut[i] = pack(a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u);
      }
    }
    const float rr = (R + 0.8f) * (R + 0.8f); int H = cv.h < 480 ? cv.h : 480;
    for (int y = 0; y < H; y++) {
      float dy = y + 0.5f - C, h = rr - dy * dy; if (h <= 0) continue;
      int w = (int)sqrtf(h), x0 = 240 - w, x1 = 240 + w, ey = y - 217, e2 = ey * ey; uint32_t add[4]; dither_row(y, add);
      uint16_t* row = &cv.px[y * cv.w];
      for (int x = x0; x < x1; x++) { int q = (e2 + (x - 240) * (x - 240)) >> 7; row[x] = unpack(lut[q > 479 ? 479 : q] + add[x & 3]); }
    }
  }
  if (sel) { gfx_sector(cv, C, C, 220, 227, 0, 360, gfx_solid(0)); gfx_sector(cv, C, C, 226, 237, 0, 360, gfx_solid(W_)); return; }
  gfx_sector(cv, C, C, 222.5f, 227, 0, 360, gfx_vgrad(HEX(0x0b0d10), 14, HEX(0x343c45), 466));
  gfx_sector(cv, C, C, 226, 237, -174.2f, -5.8f, gfx_vgrad(HEX(0x8894a0), 3, HEX(0x2c333b), 216));
  gfx_sector(cv, C, C, 226, 237, -6.0f, 186.0f, gfx_vgrad(HEX(0x2c333b), 216, HEX(0x4c565f), 477));
}
static void hatch(Canvas& cv, float a0, float a1, uint16_t c) {       // printed diagonal stripes between two angles
  if (a1 - a0 < 0.3f) return;
  int n = (int)((a1 - a0) / 3.6f + 0.5f); if (n < 2) n = 2;
  float st = (a1 - a0) / n, x, y; gfx_begin();
  for (int i = 0; i < n; i++) {
    float b = a0 + i * st; pp(137, b, &x, &y); gfx_move(x, y); pp(RT, b + st * 0.45f, &x, &y); gfx_to(x, y);
    pp(RT, b + st * 0.95f, &x, &y); gfx_to(x, y); pp(137, b + st * 0.5f, &x, &y); gfx_to(x, y); gfx_close();
  }
  gfx_fill(cv, gfx_solid(c)); gfx_sector(cv, PX, PY, RT - 2, RT, a0, a1, gfx_solid(c));
}
static void scale(Canvas& cv, const FaceSpec& s) {
  const Dial& d = DI[s.kind]; int m = s.mode; bool lit = m == LIT; const Zones& z = s.z;
  uint16_t ink = lit ? K_ : m == OFF ? G_ : W_;
  uint16_t zw = lit ? K_ : m == DARK ? W_ : m == WARN ? AMB : m == MUTED ? G_ : m == OFF ? D_ : HEX(0x7f8c99);
  uint16_t zr = lit ? K_ : m == DARK || m == MUTED ? W_ : m == WARN ? G_ : m == OFF ? D_ : HEX(0xa3b0bc);
  hatch(cv, z.w0, z.w1, zw); if (z.r1 - z.r0 > 0.1f) gfx_sector(cv, PX, PY, 133, RT, z.r0, z.r1, gfx_solid(zr));
  for (int i = 0; i <= d.n; i++) {
    float a = A0 + SPAN * i / d.n, r0 = 142, w = 2.5f, x, y; bool big = i % d.maj == 0; uint16_t c = ink;
    bool inr = a > z.r0 + 0.01f && i < d.n, inw = a > z.w0 + 0.01f && a < z.w1 - 0.01f;
    if (inw && !big) continue;
    if (big) { r0 = 128; w = 5.5f; }
    if (inr) { c = lit ? W_ : HEX(0x0b0e12); r0 = 133; w = big ? 4 : 2.5f; }
    else if (inw) radial(cv, r0, RT, a, 11, lit ? W_ : HEX(0x0d1115));
    radial(cv, r0, RT, a, w, c);
    if (!big) continue;
    char t[12]; float v = d.lo + i * d.step; if (s.kind == K_RAIL && i) snprintf(t, sizeof t, "%dK", (int)(v / 1000)); else snprintf(t, sizeof t, "%d", (int)v);
    bool four = strlen(t) > 3; const Font& f = four ? FA_L24 : FA_L25; float lw = gfx_textf_w(f, t), size = four ? 24 : 25;
    if (i == 0 || i == d.n) { pp(RT - 2, a, &x, &y); y += 15; x += i ? 6 : -6; }
    else {                                               // slide the number out until its nearest corner clears the tick
      float lim = RT + (four ? 2.5f : 4);
      for (float r = RT + 8; r < 200; r += 0.5f) {
        pp(r, a, &x, &y); float dx = fabsf(x - PX) - lw / 2, dy = fabsf(y - PY) - 9; if (dx < 0) dx = 0; if (dy < 0) dy = 0;
        if (dx * dx + dy * dy >= lim * lim) break;
      }
    }
    T(cv, x, y + size * 0.355f, t, f, ink);
  }
}
static void needle(Canvas& cv, float a, int m) {
  uint16_t c1 = AMB_LT, c2 = AMB_DK, rim = K_;
  if (m == LIT) { c1 = HEX(0x3a4048); c2 = K_; rim = W_; } else if (m == DARK) { c1 = W_; c2 = HEX(0xb4c0cc); } else if (m == OFF) { c1 = HEX(0x4d5862); c2 = HEX(0x323a42); }
  float c = cosf(a * RAD), s = sinf(a * RAD);
  auto shape = [&](const float* rw, int n, uint16_t col) { float q[10]; for (int i = 0; i < n; i++) { q[2 * i] = PX + rw[2 * i] * c - rw[2 * i + 1] * s; q[2 * i + 1] = PY + rw[2 * i] * s + rw[2 * i + 1] * c; } gfx_poly(cv, q, n, gfx_solid(col)); };
  static const float edge[] = {40, -12, 149, -5, 154, 0, 149, 5, 40, 12}, left[] = {40, -9.5f, 148, -2.8f, 152, 0, 40, 0}, right[] = {40, 9.5f, 148, 2.8f, 152, 0, 40, 0};
  shape(edge, 5, rim); shape(left, 4, c1); shape(right, 4, c2);
}
static void slim(Canvas& cv, float a, uint16_t ink, uint16_t back) {  // second pointer (commanded pressure, pedal): thin line, open arrow head
  radial(cv, 50, 106, a, 7, back); radial(cv, 50, 106, a, 3, ink);
  float c = cosf(a * RAD), s = sinf(a * RAD), q[6];
  auto tri = [&](float r0, float r1, float w) { const float rw[6] = {r0, -w, r1, 0, r0, w}; for (int i = 0; i < 3; i++) { q[2 * i] = PX + rw[2 * i] * c - rw[2 * i + 1] * s; q[2 * i + 1] = PY + rw[2 * i] * s + rw[2 * i + 1] * c; } };
  tri(102, 130, 11); gfx_poly(cv, q, 3, gfx_solid(back)); gfx_stroke(cv, q, 3, 6, back, true);
  tri(103, 127, 9); gfx_stroke(cv, q, 3, 3, ink, true);
}

// The hub carries the name and, when something is wrong, the word for it. plate: what the word stands on.
enum Plate { P_NONE, P_WARN, P_ALARM, P_MUTED, P_BANNER, P_OFF };
static void hub(Canvas& cv, const Dial& d, bool brake, int m, Plate pl, const char* word, bool blink_on) {
  bool al = m == LIT || m == DARK; uint16_t in = m == DARK ? W_ : K_, out = m == DARK ? K_ : W_, ink = m == DARK ? K_ : W_;   // in = hub, out = its edge
  if (brake) {                                           // a brake drum with its two shoes
    for (int b = 0; b <= 180; b += 180) gfx_sector(cv, PX, PY, HUB + 8, HUB + 17, b - 38, b + 38, gfx_solid(al ? in : W_));
    gfx_dot(cv, PX, PY, HUB + 4, gfx_solid(al ? out : HEX(0x0d1115)));
    gfx_dot(cv, PX, PY, HUB + 3, gfx_solid(al ? in : W_)); if (!al) gfx_dot(cv, PX, PY, HUB - 3, gfx_solid(HEX(0x12171d)));
  } else {
    gfx_dot(cv, PX, PY, HUB + 5, gfx_solid(al ? out : K_));
    if (al) gfx_dot(cv, PX, PY, HUB + 2, gfx_solid(in));
    else { gfx_dot(cv, PX, PY, HUB + 2, gfx_vgrad(HEX(0x6f7b87), 160, HEX(0x20262d), 274)); gfx_dot(cv, PX, PY, HUB - 2, gfx_vgrad(HEX(0x1d242c), 164, HEX(0x0c0f13), 270)); }
  }
  if (pl == P_NONE) {
    if (!d.t2[0]) T(cv, PX, PY + d.size * 0.355f, d.t1, *d.f, ink);
    else { T(cv, PX, PY - (brake ? 4 : 5), d.t1, *d.f, ink); T(cv, PX, PY + (brake ? 21 : 24), d.t2, *d.f, ink); }
    return;
  }
  T(cv, PX, PY - 14, d.brief, FA_H25, ink); float y = PY + 20;
  if (pl == P_WARN) pill(cv, PX, y, word, FA_P28, 28, AMB, K_, NONE);
  else if (pl == P_ALARM) pill(cv, PX, y, word, FA_P30, 30, out, in, NONE, 8);
  else if (pl == P_MUTED) pill(cv, PX, y, word, FA_P25, 25, HEX(0x0d1115), W_, W_, 8);
  else if (pl == P_BANNER) pill(cv, PX, y, word, FA_P31, 31, blink_on ? W_ : GREY_PLATE, K_, NONE, 10, 42);
  else pill(cv, PX, y, word, FA_P24, 24, HEX(0x0d1115), G_, D_, 8);
}
static void window(Canvas& cv, const Dial& d, const char* t, bool rail, int m) {    // the number, always in this spot
  uint16_t ink = m == LIT ? K_ : m == WARN ? AMB : W_, uc = m == LIT ? K_ : m == MUTED || m == DARK ? W_ : G_;
  bool none = t[0] == '-' && t[1] == '-'; const Font* f = rail ? &FA_N70 : &FA_N84; float cap = rail ? 70 : 84;
  if (!none && gfx_textf_w(*f, t, 0, TX_MONO) > 285) { f = &FA_N70; cap = 70; if (gfx_textf_w(*f, t, 0, TX_MONO) > 285) { f = &FA_V36; cap = 26; } }
  float base = DIG_Y - (strchr(t, ',') ? 8 : 0), half = none ? 70 : gfx_textf_w(*f, t, 0, TX_MONO) / 2; if (half < 70) half = 70;
  float uw = gfx_textf_w(FA_U26, d.unit), u2 = gfx_textf_w(FA_U26, d.unit2), cx = PX - (strlen(t) >= 6 ? 14 : 0); if (u2 > uw) uw = u2;
  if (m == MUTED) { float x0 = cx - half - 13, x1 = cx + half + uw + 20; gfx_rbox(cv, x0, 276, x1 - x0, 104, 10, gfx_solid(HEX(0x37424d))); gfx_rbox_line(cv, x0, 276, x1 - x0, 104, 10, 3, W_); }
  if (none) for (int k = -1; k <= 1; k += 2) gfx_rbox(cv, PX + k * 36 - 24, DIG_Y - cap / 2 - 5, 48, 11, 2, gfx_solid(D_));
  else T(cv, cx, base, t, *f, ink, AL_CENTER, TX_MONO);
  T(cv, cx + half + 9, base, d.unit, FA_U26, uc, AL_LEFT); if (d.unit2[0]) T(cv, cx + half + 9, base - 28, d.unit2, FA_U26, uc, AL_LEFT);
}
static void wedge(Canvas& cv, float a, int m) {          // brake: the swept part of the drum, lighter towards the edge
  if (a < A0 + 0.5f) return;
  if (m == LIT || m == DARK) { gfx_sector(cv, PX, PY, HUB + 4, 124, A0, a, gfx_solid(m == LIT ? HEX(0xc9d2da) : HEX(0x39434d))); return; }
  // clean edges first: the outer rim and the start, in flat pieces. Then the inside pixel by pixel, dithered, or RGB565 shows tinted rings
  const float r0 = HUB + 4; float e = a < A0 + 2 ? a : A0 + 2;
  auto mix = [](float r) { float t = (r - 40.5f) / 94.5f; return RGB((uint8_t)(0x1c + 65 * t), (uint8_t)(0x26 + 78 * t), (uint8_t)(0x31 + 87 * t)); };
  for (int i = 0; i < 5; i++) gfx_sector(cv, PX, PY, r0 + i * 13, r0 + i * 13 + 13, A0, e, gfx_solid(mix(r0 + i * 13 + 6.5f)));
  gfx_sector(cv, PX, PY, 120, 124, A0, a, gfx_solid(mix(122)));
  static uint32_t lut[242]; static bool made = false;
  if (!made) { made = true; for (int i = 0; i < 242; i++) { float t = (sqrtf(i * 64 + 32.f) - 40.5f) / 94.5f; if (t < 0) t = 0; lut[i] = pack(0x1c + 65 * t, 0x26 + 78 * t, 0x31 + 87 * t); } }
  const int c0 = (int)(4096 * cosf((A0 + 1) * RAD)), s0 = (int)(4096 * sinf((A0 + 1) * RAD)), c1 = (int)(4096 * cosf(a * RAD)), s1 = (int)(4096 * sinf(a * RAD)); bool wide = a - A0 - 1 > 180;
  for (int dy = -122; dy < 22; dy++) {
    uint32_t add[4]; dither_row(217 + dy, add); uint16_t* row = &cv.px[(217 + dy) * cv.w + 240];
    int w = (int)sqrtf(122.f * 122.f - dy * dy), in = 58 * 58 - dy * dy, x = -w, v0 = c0 * dy - s0 * x, v1 = c1 * dy - s1 * x; if (in > 0) in = (int)sqrtf((float)in);
    for (; x < w; x++, v0 -= s0, v1 -= s1) {             // v0 >= 0: past the start, v1 <= 0: before the needle
      if (in > 0 && x == -in) { int k = 2 * in; x += k; v0 -= k * s0; v1 -= k * s1; }        // over the hub
      if (wide ? (v0 >= 0 || v1 <= 0) : (v0 >= 0 && v1 <= 0)) row[x] = unpack(lut[(x * x + dy * dy) >> 6] + add[x & 3]);
    }
  }
}

static void draw_face(Canvas& cv, uint32_t) {
  const FaceSpec& s = FS; plain(cv, s.sel, s.mode == LIT ? W_ : s.mode == DARK ? 0 : NONE);
  if (s.kind == K_NONE) return;
  scale(cv, s); if (s.page >= 0) dots(cv, s.page, s.mode == LIT ? K_ : W_, s.mode == LIT ? HEX(0x9aa4ae) : D_);
}
static void face(Canvas& cv, int kind, int mode, bool sel, int page, const Zones& z) {
  memset(&FS, 0, sizeof FS); FS.kind = kind; FS.mode = mode; FS.sel = sel; FS.page = page; FS.z = z;
  uint32_t h = 2166136261u ^ LOOK_FACTORY; const uint8_t* b = (const uint8_t*)&FS;
  for (size_t i = 0; i < sizeof FS; i++) h = (h ^ b[i]) * 16777619u;
  ui_face(cv, h ? h : 1, draw_face);
}
static void face(Canvas& cv, bool sel, int page = -1) { Zones z = {0, 0, 0, 0}; face(cv, K_NONE, OK, sel, page, z); if (page >= 0) dots(cv, page, W_, D_); }

// ------------------------------------------------------------------ the main page of every value
static void gauge(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Dial& d = DI[k]; float v = p.val[d.v]; bool ok = ui_valid(p, d.v) && finite_(v), brake = k == K_BRAKE, can = p.flags & F_CAN_OK, mu = p.flags & F_MUTED, on = ui_blink(L);
  uint32_t al = p.alarms; int m = ok ? OK : OFF; const char* word = ""; bool alarm = false, warn = false;
  auto two = [&](uint32_t a, uint32_t w) { if (al & a) { alarm = true; word = "HIGH"; } else if (al & w) { warn = true; word = "WARN"; } };
  if (k == K_EGT) two(A_EGT_ALARM, A_EGT_WARN); else if (k == K_BOOST) two(A_BOOST_ALARM, A_BOOST_WARN); else if (brake) two(A_EBP_ALARM, A_EBP_WARN);
  else if (k == K_RAIL) { if (rail_alarm(p)) { alarm = true; word = rail_alarm(p) + 5; } }
  else if (k == K_IAT && (al & A_IAT_WARN)) { warn = true; word = "HOT"; }
  else if (k == K_BATT && (al & A_BATT_LOW)) { warn = true; word = "LOW"; }
  Plate pl = P_NONE; char hid[16] = "";
  if (!ok) { alarm = warn = false; pl = P_OFF; word = k == K_EGT && !(p.flags & F_EGT_PROBE) ? "PROBE?" : k != K_EGT && !can ? "NO CAN" : "NO DATA"; }
  else if (alarm) { m = mu ? MUTED : on ? LIT : DARK; pl = mu ? P_MUTED : P_ALARM; if (mu) word = "MUTED"; }
  else if (warn) { m = WARN; pl = P_WARN; }
  // an alarm on a value that this page does not show: across the hub, or (both in alarm) in the info line
  const char* hidden = k == K_BOOST && (al & A_EBP_ALARM) ? "EBP HIGH" : brake && (al & A_BOOST_ALARM) ? "BOOST HIGH" : k >= K_LOAD ? rail_alarm(p) : nullptr;
  const char* displaced = "";
  if (hidden && !alarm) { if (warn) displaced = word; snprintf(hid, sizeof hid, mu ? "%s" : "%s!", hidden); word = hid; pl = mu ? P_MUTED : P_BANNER; }

  bool lit = m == LIT; uint16_t ink = lit ? K_ : W_, sub = lit ? K_ : m == DARK ? W_ : G_, back = lit ? W_ : K_;
  face(cv, k, m, ui_selected(p, L), L.role == 3 ? (int)p.util_page : -1, zones(k, p));
  float a = ok ? ang(d, v) : A0, cmd = d.v2 >= 0 ? p.val[d.v2] : 0; bool okc = d.v2 >= 0 && ui_valid(p, d.v2) && finite_(cmd);
  if (brake && ok) wedge(cv, a, m);
  needle(cv, a, m); if (okc) slim(cv, ang(d, cmd), ink, back);
  hub(cv, d, brake, m, pl, word, on);
  char t[20], u[40], diff[32] = ""; if (ok) num(t, sizeof t, v, d.dec, k == K_RAIL); else snprintf(t, sizeof t, "--");
  window(cv, d, t, k == K_RAIL, m);

  // the info line
  u[0] = 0; uint16_t ic = ink; bool both = false;
  if (k == K_EGT) { num(t, sizeof t, p.peak[V_EGT], 0); snprintf(u, sizeof u, "PEAK %s", t); }
  else if (k == K_BOOST) {
    bool e = ui_valid(p, V_EBP) && finite_(p.val[V_EBP]); if (e) num(t, sizeof t, p.val[V_EBP], 0);
    both = alarm && hidden;
    if (!(p.flags & F_EBP_SUPPORTED)) { snprintf(u, sizeof u, both ? "EBP HIGH" : "EBP N/A"); ic = sub; }
    else if (!e) { snprintf(u, sizeof u, both ? "EBP HIGH" : "EBP --"); ic = sub; }
    else snprintf(u, sizeof u, both ? "EBP %s HIGH" : "EBP %s PSI", t);
  } else if (brake) {
    both = alarm && hidden;
    if (both) { num(t, sizeof t, p.val[V_BOOST], 1); snprintf(u, sizeof u, "BOOST %s HIGH", t); }
    else if (ui_valid(p, V_BRAKE_HP) && finite_(p.val[V_BRAKE_HP])) { num(t, sizeof t, p.val[V_BRAKE_HP], 0); snprintf(u, sizeof u, "BRAKE %s HP", t); }
    else snprintf(u, sizeof u, "BRAKE --");
  } else if (d.v2 >= 0) {
    if (okc) num(t, sizeof t, cmd, 0, k == K_RAIL); else { snprintf(t, sizeof t, "N/A"); ic = sub; }
    snprintf(u, sizeof u, k == K_RAIL ? "CMD %s" : okc ? "PEDAL %s%%" : "PEDAL %s", t);
    float x = PX - gfx_textf_w(FA_I27, u) / 2 - 11; const float q[6] = {x, YB - 17, x + 15, YB - 9, x, YB - 1};
    gfx_stroke(cv, q, 3, 2.5f, okc ? ink : D_, true); T(cv, PX + 11, YB, u, FA_I27, ic); u[0] = 0;
    if (k == K_RAIL && ok && okc && alarm) { num(t, sizeof t, v - cmd, 0, true); snprintf(diff, sizeof diff, "DIFF %s%s", t[0] == '-' ? "" : "+", t); }
  }
  if (both) { if (mu) T(cv, PX, YB, u, FA_I27B, ink); else pill(cv, PX, YB + 3, u, FA_I27B, 27, ink, back, NONE, 10, 30); }
  else if (displaced[0]) {                               // the hub shows the hidden alarm, so this value's own word moves here
    float w = gfx_textf_w(FA_P28, displaced) + 22, x = u[0] ? gfx_textf_w(FA_I27, u) + 10 : 0;
    pill(cv, PX - x / 2, YB + 1, displaced, FA_P28, 28, AMB, K_, NONE, 11, 30); if (u[0]) T(cv, PX + w / 2 + 5, YB, u, FA_I27, ic);
  } else if (u[0]) T(cv, PX, YB, u, FA_I27, ic);
  foot(cv, p, L, diff, lit, both && !mu && !ui_toast(L) ? YC + 5 : YC, ok);
}

// ------------------------------------------------------------------ pitch and roll: the truck from behind and from the side
struct Pen { Canvas& cv; float x, y, deg, oy; bool faint; float c, s; };   // faint: no sensor, the picture at 35 %
static uint16_t pc(const Pen& P, uint16_t c) { return P.faint ? gfx_blend(HEX(0x10151a), c, 89) : c; }
static void pbox(const Pen& P, float x, float y, float w, float h, float r, uint16_t c) {
  y += P.oy; gfx_begin(); gfx_xform(P.x, P.y, P.deg); gfx_move(x + r, y);
  gfx_arc_to(x + w - r, y + r, r, -90, 0); gfx_arc_to(x + w - r, y + h - r, r, 0, 90); gfx_arc_to(x + r, y + h - r, r, 90, 180); gfx_arc_to(x + r, y + r, r, 180, 270);
  gfx_fill(P.cv, gfx_solid(pc(P, c)));
}
static void ppt(const Pen& P, float x, float y, float* o) { y += P.oy; o[0] = P.x + x * P.c - y * P.s; o[1] = P.y + x * P.s + y * P.c; }
static void ppoly(const Pen& P, const float* xy, int n, uint16_t fill, bool line) {
  float q[24]; for (int i = 0; i < n && i < 12; i++) ppt(P, xy[2 * i], xy[2 * i + 1], &q[2 * i]);
  gfx_poly(P.cv, q, n, gfx_solid(pc(P, fill))); if (line) gfx_stroke(P.cv, q, n, 3.5f, pc(P, W_), true);
}
static void pline(const Pen& P, float x0, float y0, float x1, float y1, float w, uint16_t c) { float q[4]; ppt(P, x0, y0, q); ppt(P, x1, y1, q + 2); gfx_seg(P.cv, q[0], q[1], q[2], q[3], w, pc(P, c)); }
#define BODY HEX(0x26303a)
static void truck_rear(const Pen& P) {
  pbox(P, -54, -24, 15, 26, 4, W_); pbox(P, 39, -24, 15, 26, 4, W_);
  static const float cab[] = {-30, -84, 30, -84, 38, -56, -38, -56}; ppoly(P, cab, 4, HEX(0x0d1115), true);
  pbox(P, -51.75f, -58.75f, 103.5f, 45.5f, 7.75f, W_); pbox(P, -48.25f, -55.25f, 96.5f, 38.5f, 4.25f, BODY);
  pline(P, -34, -45, 34, -45, 2.5f, G_); pline(P, -34, -27, 34, -27, 2.5f, G_); pbox(P, -46, -49, 7, 22, 1, AMB); pbox(P, 39, -49, 7, 22, 1, AMB);
  pbox(P, -52, -15, 104, 8, 3, G_);
}
static void truck_side(const Pen& P) {
  static const float body[] = {-78, -18, -78, -48, -18, -48, -14, -78, 22, -78, 40, -50, 72, -45, 78, -38, 78, -18}, w1[] = {-8, -71, 3, -71, 3, -50, -11, -50}, w2[] = {9, -71, 19, -71, 31, -50, 9, -50};
  ppoly(P, body, 9, BODY, true); ppoly(P, w1, 4, HEX(0x0a0d10), false); ppoly(P, w2, 4, HEX(0x0a0d10), false);
  pline(P, -74, -40, -20, -40, 2, G_); pbox(P, 73, -37, 5, 9, 1, AMB);
  for (int x = -50; x <= 48; x += 98) { float q[2]; ppt(P, x, -15, q); gfx_dot(P.cv, q[0], q[1], 17, gfx_solid(pc(P, W_))); gfx_dot(P.cv, q[0], q[1], 13, gfx_solid(pc(P, HEX(0x0a0d10)))); gfx_dot(P.cv, q[0], q[1], 5.25f, gfx_solid(pc(P, G_))); }
}
static void tilt_row(Canvas& cv, float y, void (*art)(const Pen&), float deg, float v, const char* name, const char* neg, const char* pos) {
  if (!(deg > -18)) deg = -18;                           // the picture stops at 18 degrees, the number doesn't
  if (deg > 18) deg = 18;
  for (int k = 0; k < 7; k++) gfx_box(cv, 54 + k * 23, y - 1.25f, 11, 2.5f, gfx_solid(D_));                    // true level, dashed
  Pen P = {cv, 133, y, deg, 0, false, cosf(deg * RAD), sinf(deg * RAD)}; pline(P, -80, 0, 80, 0, 4, AMB); P.oy = -2; art(P);
  char t[16], b[20], s[40]; num(t, sizeof t, v, 1); snprintf(b, sizeof b, "%s%s", t[0] == '-' ? "" : "+", t); char* dot = strchr(b, '.');
  const char* h = fabsf(v) < 0.05f ? "" : v < 0 ? neg : pos; snprintf(s, sizeof s, "%s%s%s", name, h[0] ? " " : "", h); T(cv, 241, y - 88, s, FA_H25, G_, AL_LEFT);
  if (!dot) { T(cv, 241, y - 2, t, FA_S58, W_, AL_LEFT); return; }
  if (fabsf(v) >= 99.95f) { snprintf(s, sizeof s, "%+.0f\x7f", (double)v); T(cv, 241, y - 2, s, FA_S58, W_, AL_LEFT, TX_MONO); return; }   // on its side: whole degrees
  snprintf(s, sizeof s, "%s\x7f", dot); *dot = 0; float w = gfx_textf_w(FA_N78T, b, 0, TX_MONO);
  const Font& f = 238 + w + gfx_textf_w(FA_S58, s, 0, TX_MONO) > 416 ? FA_S36 : FA_S58;
  T(cv, 238, y - 2, b, FA_N78T, W_, AL_LEFT, TX_MONO); T(cv, 236 + w, y - 2, s, f, W_, AL_LEFT, TX_MONO);
}
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const char* ra = rail_alarm(p); face(cv, ui_selected(p, L), UP_TILT);
  if (!L.imu_ok) {
    gfx_box(cv, 62, 194.5f, 148, 3, gfx_solid(D_)); gfx_box(cv, 62, 316.5f, 148, 3, gfx_solid(D_));
    Pen P = {cv, 136, 196, 0, 0, true, 1, 0}; truck_rear(P); P.y = 318; truck_side(P);
    if (!ra) T(cv, 240, 76, "PITCH / ROLL", FA_H28, G_);
    T(cv, 316, 180, "NO TILT", FA_B40, W_); T(cv, 316, 212, "SENSOR", FA_H28, G_);
    gfx_rbox(cv, 252, 268, 50, 11, 2, gfx_solid(D_)); gfx_rbox(cv, 326, 268, 50, 11, 2, gfx_solid(D_)); T(cv, 240, YB - 4, "IMU N/A", FA_I26, G_);
  } else {
    tilt_row(cv, 188, truck_rear, -L.roll, L.roll, "ROLL", "RIGHT", "LEFT"); gfx_box(cv, 40, 219, 400, 2, gfx_solid(RULE));
    tilt_row(cv, 346, truck_side, -L.pitch, L.pitch, "PITCH", "DOWN", "UP"); T(cv, 240, 397, "HOLD = SET LEVEL", FA_G24, G_);
  }
  if (ra) head_alarm(cv, p, L, ra);
  foot(cv, p, L, "", false, L.imu_ok ? YC - 5 : YC);
}

// ------------------------------------------------------------------ peaks
struct Row { const char* n; char v[16]; const char* u; };
static void row(Row& r, const char* n, float v, int dec, bool commas, const char* u) { r.n = n; num(r.v, sizeof r.v, v, dec, commas); r.u = u; }
static void table(Canvas& cv, const Row* r, int n, float y, float dy, float x0, float x1) {
  for (int i = 0; i < n; i++, y += dy) {
    T(cv, x0, y, r[i].n, FA_R32, G_, AL_LEFT); T(cv, x1 - 46, y, r[i].v, FA_V36, W_, AL_RIGHT, TX_MONO); T(cv, x1 - 40, y, r[i].u, FA_G24, G_, AL_LEFT);
    if (i < n - 1) gfx_box(cv, x0, y + dy * 0.32f - 0.75f, x1 - x0, 1.5f, gfx_solid(RULE));
  }
}
// The last two minutes, newest at the right. Warning zone striped, alarm zone solid, as on the dial.
static void graph(Canvas& cv, const UiLocal& L, const Dial& d, float warn, float alarm, float x, float y, float w, float h) {
  auto Y = [&](float v) { return y + h - h * ui_frac(v, d.lo, d.hi); }; if (warn > alarm) warn = alarm;
  float yw = Y(warn), ya = Y(alarm); char t[12];
  gfx_box(cv, x, y, w, h, gfx_solid(HEX(0x090c0f))); gfx_box(cv, x, y, w, ya - y, gfx_solid(HEX(0x4a545e))); gfx_box(cv, x, ya, w, yw - ya, gfx_hatch(HEX(0x7d8a97), 12, 6, 1));
  gfx_begin(); auto bar = [](float x0, float y0, float x1, float y1) { gfx_move(x0, y0); gfx_to(x1, y0); gfx_to(x1, y1); gfx_to(x0, y1); gfx_close(); };
  for (int q = 0; q < 5; q++) bar(x - 8, y + h * q / 4 - 1.25f, x, y + h * q / 4 + 1.25f);
  bar(x - 1.25f, y, x + 1.25f, y + h); bar(x, y + h - 1.25f, x + w, y + h + 1.25f);
  for (int q = 0; q < 9; q++) bar(x + w * q / 8 - 1, y + h, x + w * q / 8 + 1, y + h + (q % 4 ? 5 : 8));
  gfx_fill(cv, gfx_solid(W_));
  snprintf(t, sizeof t, "%d", (int)d.hi); T(cv, x - 13, y + 12, t, FA_G24N, G_, AL_RIGHT); snprintf(t, sizeof t, "%d", (int)d.lo); T(cv, x - 13, y + h + 4, t, FA_G24N, G_, AL_RIGHT);
  T(cv, x, y + h + 31, "-2 MIN", FA_G24, G_, AL_LEFT); T(cv, x + w, y + h + 31, "NOW", FA_G24, G_, AL_RIGHT);
  int n = L.hist_n > UI_HIST_N ? UI_HIST_N : L.hist_n; if (n < 2) { T(cv, x + w / 2, y + h * 0.72f, "COLLECTING...", FA_G24, G_); return; }
  static float q[2 * (UI_HIST_N / 2 + 2)]; int m = 0;    // two samples per point, the higher one counts: no spike is lost
  auto at = [&](int back) { return L.hist[((L.hist_head - 1 - back) % UI_HIST_N + UI_HIST_N) % UI_HIST_N]; };
  for (int b = (n - 1) & ~1; b >= 0; b -= 2) { float v = at(b), o = b + 1 < n ? at(b + 1) : v; if (o > v) v = o; q[2 * m] = x + w - w * b / (UI_HIST_N - 1); q[2 * m + 1] = Y(v); m++; }
  if (m < 2) { q[2] = q[0]; q[3] = q[1]; q[0] -= w / (UI_HIST_N - 1); q[1] = Y(at(1)); m = 2; }
  gfx_stroke(cv, q, m, 8, K_); gfx_stroke(cv, q, m, 4, AMB);
}
static void peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const char* b = gauge_alarm(p, L.role); char t[16], u[32]; face(cv, ui_selected(p, L));
  if (b) head_alarm(cv, p, L, b); else T(cv, C, L.role == 2 ? 62 : 66, L.role == 1 ? "EGT PEAK" : "PEAKS", FA_H28, G_);
  if (L.role == 1) {
    num(t, sizeof t, p.peak[V_EGT], 0); float w = gfx_textf_w(FA_N78, t, 0, TX_MONO); T(cv, C, 158, t, FA_N78, W_, AL_CENTER, TX_MONO); T(cv, C + w / 2 + 9, 158, DEG_F, FA_U26, G_, AL_LEFT);
    graph(cv, L, DI[K_EGT], p.set_val[S_EGT_WARN], p.set_val[S_EGT_ALARM], 112, 182, 256, 112);
    if (ui_valid(p, V_EGT)) num(t, sizeof t, p.val[V_EGT], 0); else snprintf(t, sizeof t, "--");
    snprintf(u, sizeof u, "NOW %s \x7f" "F", t); T(cv, C, 364, u, FA_N30, W_); T(cv, C, 402, "HOLD = RESET PEAK", FA_G24, G_);
  } else if (L.role == 2) {
    Row r[3]; row(r[0], "BOOST", p.peak[V_BOOST], 1, false, "PSI"); row(r[1], "EBP", p.peak[V_EBP], 1, false, "PSI"); row(r[2], "BRAKE", p.peak[V_BRAKE_HP], 0, false, "HP");
    if (!(p.flags & F_EBP_SUPPORTED)) snprintf(r[1].v, sizeof r[1].v, "--");
    table(cv, r, 3, b ? 110 : 105, b ? 40.5f : 42, 106, 374); graph(cv, L, DI[K_BOOST], p.set_val[S_BOOST_WARN], p.set_val[S_BOOST_ALARM], 112, 218, 256, 106); T(cv, C, 398, "HOLD = RESET PEAKS", FA_G24, G_);
  } else {
    Row r[5]; row(r[0], "RAIL", p.peak[V_FRP_ACT], 0, true, "PSI"); row(r[1], "RAIL CMD", p.peak[V_FRP_CMD], 0, true, "PSI"); row(r[2], "LOAD", p.peak[V_LOAD], 0, false, "%");
    row(r[3], "INTAKE", p.peak[V_IAT], 0, false, DEG_F); row(r[4], "BATT MIN", p.peak[V_BATT], 1, false, "V");
    table(cv, r, 5, 118, 52, 84, 400); T(cv, C, 394, "HOLD = RESET PEAKS", FA_G24, G_);
  }
  foot(cv, p, L);
}

// ------------------------------------------------------------------ settings: three rows, the list slides under them
static void tri(Canvas& cv, float x0, float y0, float x1, float y1, float x2, float y2) { const float q[6] = {x0, y0, x1, y1, x2, y2}; gfx_poly(cv, q, 3, gfx_solid(AMB)); }
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int n = g3_settings_count(L.role), sel = ui_setting_sel(p, L.role), top = sel - 1; const char* b = gauge_alarm(p, L.role); face(cv, ui_selected(p, L));
  if (top > n - 3) top = n - 3;
  if (top < 0) top = 0;
  if (b) head_alarm(cv, p, L, b); else T(cv, C, 70, "SETTINGS", FA_T32, W_);
  T(cv, C, 101, L.role == 1 ? (b ? "EGT SETTINGS" : "EGT") : L.role == 2 ? "BOOST / EXH BRAKE" : b ? "UTILITY SETTINGS" : "UTILITY", FA_G24, G_);
  bool ed = false, look = false;
  for (int k = 0; k < 3 && top + k < n; k++) {
    UiSetting s = ui_setting(p, L.role, top + k); float y = 148 + k * 62; bool me = s.selected, hot = me && s.editing;
    if (me) { ed = s.editing; look = s.is_look; gfx_rbox(cv, 62, y - 2, 344, 54, 8, gfx_solid(hot ? W_ : HEX(0x151b21))); gfx_rbox_line(cv, 62, y - 2, 344, 54, 8, 3, W_); }
    if (hot) { tri(cv, 51, y + 8, 59, y + 20, 43, y + 20); tri(cv, 51, y + 42, 59, y + 30, 43, y + 30); } else if (me) tri(cv, 44, y + 14, 57, y + 25, 44, y + 36);
    T(cv, 78, y + 34, s.name, me ? FA_I27 : FA_R27, hot ? K_ : me ? W_ : G_, AL_LEFT); uint16_t c = hot ? K_ : W_;
    if (s.unit[0]) { T(cv, 392, y + 35, s.unit, FA_G24, hot ? K_ : G_, AL_RIGHT); T(cv, 392 - gfx_textf_w(FA_G24, s.unit) - 7, y + 35, s.value, FA_V36, c, AL_RIGHT, TX_MONO); }
    else T(cv, 392, y + 35, s.value, FA_V36, c, AL_RIGHT);
  }
  if (n > 3) for (int k = 0; k < n; k++) {               // a small printed scale shows the place in the list
    float a = -8 + (k - (n - 1) * 0.5f) * 6, x, y, u, v; gfx_polar(C, C, k == sel ? 196 : 204, a, &x, &y); gfx_polar(C, C, 213, a, &u, &v); gfx_seg(cv, x, y, u, v, k == sel ? 6 : 3, k == sel ? AMB : D_);
  }
  T(cv, C, 358, ed ? "TURN = ADJUST  CLICK = SAVE" : "TURN = SCROLL  CLICK = EDIT", FA_G24, W_);
  if (ed) T(cv, C, 389, "HOLD = CANCEL", FA_G24M, G_); else if (!look) T(cv, C, 389, "STARTING VALUES, NOT SPECS", FA_G24M, G_);
  foot(cv, p, L);
}

static void no_signal(Canvas& cv, const UiLocal& L) {
  face(cv, false);
  for (int i = 0; i < 21; i++) { bool b = i % 5 == 0; radial(cv, b ? 128 : 142, RT, A0 + i * 10, b ? 5.5f : 2.5f, D_); }
  char g[4]; snprintf(g, sizeof g, "%d", L.role % 10); Dial d = DI[K_IAT]; d.t1 = "GAUGE"; d.t2 = g;
  needle(cv, A0, OFF); hub(cv, d, false, OFF, P_NONE, "", true);
  T(cv, C, 298, L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXH BRAKE" : "UTILITY", FA_G24, G_); T(cv, C, 351, "NO SIGNAL", FA_B54, W_);
  T(cv, C, 384, "NO DATA FROM HUB FOR 1 S", FA_G24, G_); T(cv, C, 414, "CHECK HUB POWER", FA_W24, W_);
  if (ui_blink(L, 1000)) gfx_dot(cv, 240, 444, 5, gfx_solid(W_)); else gfx_circle(cv, 240, 444, 4.25f, 1.5f, W_);      // shows that the gauge itself is alive
}

void look_factory(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (!L.link_ok) { no_signal(cv, L); return; }
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (p.page[g] == PAGE_SETTINGS) { settings(cv, p, L); return; }
  if (p.page[g] == PAGE_PEAK) { peaks(cv, p, L); return; }
  if (g == 0) gauge(cv, K_EGT, p, L);
  else if (g == 1) gauge(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else gauge(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
