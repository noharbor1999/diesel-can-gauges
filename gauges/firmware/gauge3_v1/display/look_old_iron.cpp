// look_old_iron.cpp - OLD IRON: a 1970s diesel dial. Half-dial with a paddle needle above, counter drum below.
//   quiet   : black drum, cream digits, the needle is free
//   warning : an amber flag with one word drops over the dial, the drum goes amber with an amber frame
//   alarm   : a bright plate swings across the whole dial, the drum turns into black digits on the same bright paper.
//             Dark half of the blink: the lamp behind both goes down. Nothing moves, the same black print stays readable
//   muted   : the same plate, dark, only its outline is left, with MUTED under the word
//   message : a strip of blue label tape. Bench test: a shop tag wired to the dial
// Selected  : the gauge wears the knob's bright knurled rim. Exhaust brake: its own brown plate behind the dial.
// Colour-blind safe: every state has its own shape and word. Limits are painted from the driver's settings.
#include "looks.h"
#include "fonts_old_iron.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Rounded to the nearest RGB565 colour, not cut off: the dark browns would turn green otherwise
static constexpr uint16_t HEX(uint32_t h) { return (uint16_t)((((h >> 16 & 255) * 31 + 127) / 255) << 11 | (((h >> 8 & 255) * 63 + 127) / 255) << 5 | ((h & 255) * 31 + 127) / 255); }
#define BLACK  0x0000
#define FACE   HEX(0x0c0a08)
#define PLATE  HEX(0x1b1510)
#define EDGE   HEX(0x5b4e3b)
#define IRON   HEX(0x2d2422)
#define CREAM  HEX(0xf4e6ba)
#define DIM    HEX(0xb09a70)
#define FAINT  HEX(0x4a402f)
#define AMBER  HEX(0xffb21a)
#define HOT    HEX(0xe8491d)
#define NEEDLE HEX(0xff7426)
#define BRIGHT HEX(0xfff3cf)
#define LAMPLO HEX(0xa08650)     // BRIGHT in the dark half of the blink
#define BRK      HEX(0x5a310f)
#define BRK_EDGE HEX(0xa8682a)
#define TAPE     HEX(0x2c4b60)
#define TAPE_TXT HEX(0xf2f6f4)
#define INK    HEX(0x0b0907)
#define ZONE   HEX(0xa8330f)
#define BRASS  HEX(0x8a7850)
#define STEEL  HEX(0x2b251b)
#define PAPER  HEX(0x241a10)
#define GRID   HEX(0x44351f)
#define WORN   HEX(0x7d6d4c)

static const float C = 240, RAD = 0.0174532925f, R0 = 138, R1 = 160;     // tick band
#define DEG_F "\x7f" "F"
enum State { QUIET = 0, WARN, ALARM, MUTED };

// ------------------------------------------------------------------ text
struct Face { const Font* f; float size; };
static const Face D118{&OI_D118, 118}, D92{&OI_D92, 92}, D88{&OI_D88, 88}, D65{&OI_D65, 65}, D34{&OI_D34, 34};       // drum digits
static const Face F80{&OI_F80, 80}, F72{&OI_F72, 72}, F60{&OI_F60, 60}, F59{&OI_F59, 58.7f}, F52{&OI_F52, 52}, F51{&OI_F51, 51.1f}, F49{&OI_F49, 49}, F47{&OI_F47, 47},
    F39{&OI_F39, 39}, F36{&OI_F36, 36}, F34{&OI_F34, 34}, F32{&OI_F32, 32}, F30{&OI_F30, 30}, F29{&OI_F29, 29}, F28{&OI_F28, 28};
#define CAPD 0.729f
#define CAPF 0.718f

// The degree ring is drawn by hand, heavier than the one of the font.
static float W(const Face& f, const char* s, float track = 0) {
  float w = 0; char b[40];
  for (;;) {
    const char* e = strchr(s, '\x7f'); int n = e ? (int)(e - s) : (int)strlen(s); if (n > 39) n = 39;
    memcpy(b, s, n); b[n] = 0; w += gfx_textf_w(*f.f, b, track); if (!e) return w;
    w += f.size * 0.3f; s = e + 1;
  }
}
static void T(Canvas& cv, float x, float y, const char* s, const Face& f, uint16_t c, int al = AL_CENTER, float track = 0) {
  if (al != AL_LEFT) { float w = W(f, s, track); x -= al == AL_CENTER ? w * 0.5f : w; }
  char b[40];
  for (;;) {
    const char* e = strchr(s, '\x7f'); int n = e ? (int)(e - s) : (int)strlen(s); if (n > 39) n = 39;
    memcpy(b, s, n); b[n] = 0; gfx_textf(cv, *f.f, x, y, b, c, AL_LEFT, track); if (!e) return;
    x += gfx_textf_w(*f.f, b, track); gfx_circle(cv, x + f.size * 0.138f, y - f.size * (CAPF - 0.125f), f.size * 0.095f, f.size * 0.075f, c);
    x += f.size * 0.3f; s = e + 1;
  }
}
static void box(Canvas& cv, float x, float y, float w, float h, uint16_t c) { gfx_box(cv, x, y, w, h, gfx_solid(c)); }
static void plate(Canvas& cv, float x, float y, float w, float h, uint16_t fill, float r, uint16_t line, float t) { gfx_rbox(cv, x, y, w, h, r, gfx_solid(fill)); gfx_rbox_line(cv, x, y, w, h, r, t, line); }
static void dot(Canvas& cv, float x, float y, float r, uint16_t c) { gfx_dot(cv, x, y, r, gfx_solid(c)); }
static void outlined(Canvas& cv, const float* p, int n, uint16_t fill, uint16_t line, float t) { gfx_poly(cv, p, n, gfx_solid(fill)); gfx_stroke(cv, p, n, t, line, true); }

// A centred row of pieces. KEY_BUG and KEY_HAND draw the matching pointer as a key.
enum { KEY_NONE = 0, KEY_BUG, KEY_HAND };
struct Piece { const char* s; uint16_t c; uint8_t key; };
static void row(Canvas& cv, float y, const Face& f, float gap, const Piece* p, int n) {
  float w = 0, x, c = y - f.size * CAPF / 2; for (int i = 0; i < n; i++) w += (p[i].key ? 18 : W(f, p[i].s)) + (i ? gap : 0);
  x = C - w / 2;
  for (int i = 0; i < n; i++) {
    if (p[i].key == KEY_BUG) { const float q[6] = {x + 18, c, x, c - 10, x, c + 10}; gfx_poly(cv, q, 3, gfx_solid(p[i].c)); }
    else if (p[i].key == KEY_HAND) { gfx_seg(cv, x + 9, c - 13, x + 9, c + 13, 4, p[i].c); dot(cv, x + 9, c + 8, 6, p[i].c); }
    else T(cv, x, y, p[i].s, f, p[i].c, AL_LEFT);
    x += (p[i].key ? 18 : W(f, p[i].s)) + gap;
  }
}
#define ROW(cv, y, f, gap, ...) do { const Piece pp_[] = {__VA_ARGS__}; row(cv, y, f, gap, pp_, (int)(sizeof pp_ / sizeof pp_[0])); } while (0)

// ------------------------------------------------------------------ dials
enum Kind { K_EGT, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT, K_TILT, K_CHART_EGT, K_CHART_BOOST, K_PLAIN, K_TAG };
struct Dial { int v; const char *name, *brief, *unit; float lo, hi, major, minor; int cells, dec; bool comma; };
static const Dial DL[] = {
  {V_EGT, "EGT", "EGT", DEG_F, 0, 2000, 500, 100, 4, 0, false},
  {V_BOOST, "BOOST", "BOOST", "PSI", 0, 40, 10, 2, 3, 1, false},
  {V_EBP, "BACK PRESSURE", "EBP", "PSI", 0, 80, 20, 5, 3, 1, false},
  {V_FRP_ACT, "RAIL PRESSURE", "RAIL", "PSI", 0, 30000, 10000, 2000, 5, 0, true},
  {V_LOAD, "ENGINE LOAD", "LOAD", "%", 0, 100, 25, 5, 3, 0, false},
  {V_IAT, "INTAKE AIR", "INTAKE", DEG_F, 0, 250, 50, 10, 3, 0, false},
  {V_BATT, "BATTERY", "BATTERY", "VOLTS", 10, 16, 2, 0.5f, 3, 1, false},
};
#define RAIL_ZONE 27000.f                            // high zone, a reference and not a limit that the driver sets
static float ang(const Dial& d, float v) { return 180 + 180 * ui_frac(v, d.lo, d.hi); }
// Warning and alarm start of a dial, 0..1 of its scale. Warning set above the alarm: only the alarm zone is left.
static void limits(Kind k, const G3Packet& p, float* w, float* a) {
  const float* s = p.set_val; const Dial& d = DL[k]; float lw = d.hi, la = d.hi;
  if (k == K_EGT) { lw = s[S_EGT_WARN]; la = s[S_EGT_ALARM]; } else if (k == K_BOOST) { lw = s[S_BOOST_WARN]; la = s[S_BOOST_ALARM]; }
  else if (k == K_BRAKE) { lw = s[S_EBP_WARN]; la = s[S_EBP_ALARM]; } else if (k == K_RAIL) lw = la = RAIL_ZONE;
  else if (k == K_IAT) lw = s[S_IAT_WARN]; else if (k == K_BATT) lw = s[S_BATT_LOW];
  *w = ui_frac(lw, d.lo, d.hi); *a = ui_frac(la, d.lo, d.hi);
}

static void spoke(float a, float r0, float r1, float w) {      // one radial bar into the open path
  float c = cosf(a * RAD), s = sinf(a * RAD), h = w * 0.5f;
  gfx_move(C + r0 * c + h * s, C + r0 * s - h * c); gfx_to(C + r1 * c + h * s, C + r1 * s - h * c); gfx_to(C + r1 * c - h * s, C + r1 * s + h * c); gfx_to(C + r0 * c - h * s, C + r0 * s + h * c); gfx_close();
}
static void screw(Canvas& cv, float x, float y, float r, float a, uint16_t c) {
  float dx = r * 0.72f * cosf(a * RAD), dy = r * 0.72f * sinf(a * RAD), w = r * 0.34f;
  dot(cv, x, y, r + 0.75f, INK); dot(cv, x, y, r - 0.75f, c); gfx_seg(cv, x - dx, y - dy, x + dx, y + dy, w < 2 ? 2 : w, INK);
}
static void bezel(Canvas& cv, bool sel) {
  gfx_clear(cv, FACE);
  if (sel) {
    gfx_sector(cv, C, C, 222, 241, 0, 360, gfx_solid(HEX(0xe6d3a0)));
    gfx_begin(); for (int i = 0; i < 60; i++) spoke(i * 6, 227, 241, 5); gfx_fill(cv, gfx_solid(INK));
  } else {
    gfx_sector(cv, C, C, 225, 241, 0, 360, gfx_solid(IRON)); gfx_sector(cv, C, C, 224, 226, 0, 360, gfx_solid(EDGE));
    for (int a = -30; a < 300; a += 60) { float x, y; gfx_polar(C, C, 233, a, &x, &y); screw(cv, x, y, 5.5f, a * 1.7f + 20, HEX(0x6b5f4a)); }
  }
}
static void dial(Canvas& cv, Kind k, bool dim, float w, float a) {     // w, a = where the zones start, 0..1
  const Dial& d = DL[k]; uint16_t col = dim ? DIM : CREAM; float aw = 180 + 180 * w, aa = 180 + 180 * a;
  if (k == K_BRAKE) { Paint b = gfx_solid(dim ? HEX(0x2b1a0b) : BRK); gfx_sector(cv, C, C, R0 - 9, 221, 180, 360, b); gfx_box(cv, 20, 239, 86, 22, b); gfx_box(cv, 374, 239, 86, 22, b); }
  Paint amber = gfx_solid(dim ? HEX(0x6b4c10) : AMBER);
  if (k == K_BATT) gfx_sector(cv, C, C, R1 - 7, R1 + 2, 180, aw, amber);
  else if (k != K_LOAD) {
    gfx_sector(cv, C, C, R1 - 7, R1 + 2, aw, k == K_IAT ? 360 : aa, amber);
    if (k != K_IAT) gfx_sector(cv, C, C, R0, R1 + 2, aa, 360, gfx_solid(dim ? HEX(0x3d170c) : ZONE));
  }
  bool red = k <= K_RAIL; int n = (int)((d.hi - d.lo) / d.minor + 0.5f), m = (int)(d.major / d.minor + 0.5f);
  for (int pass = 0; pass < 2; pass++) {
    gfx_begin();
    for (int i = 0; i <= n; i++) {
      float at = 180 + 180.f * i / n; bool big = i % m == 0, ink = red && !big && at > aa - 0.1f;
      if (ink == (pass == 1)) spoke(at, big ? R0 : R0 + 9, ink ? R1 + 2 : R1, big ? 7 : 3);
    }
    gfx_fill(cv, gfx_solid(pass ? INK : col));
  }
  for (int i = 0; i <= n; i += m) {
    float v = d.lo + d.minor * i, t = (180 + 180.f * i / n) * RAD, c = cosf(t), s = sinf(t); char b[12];
    if (k == K_RAIL && i) snprintf(b, sizeof b, "%dK", (int)(v / 1000 + 0.5f)); else snprintf(b, sizeof b, "%d", (int)(v + 0.5f));
    const Face& f = strlen(b) < 4 ? F34 : F28; float h = f.size * CAPF, ext = fabsf(c) * W(f, b) / 2 + fabsf(s) * h / 2, r = 219 - ext; if (r > 203) r = 203;
    T(cv, C + r * c, C + r * s + h / 2, b, f, col);
  }
}

// Recorder strip: dark paper, sprocket holes, printed limits.
static const float CX0 = 78, CX1 = 394;
struct Strip { float y, h; };
static Strip strip(Kind k, bool low) { return k == K_CHART_EGT ? Strip{low ? 192.f : 176.f, 118} : Strip{low ? 242.f : 214.f, 110}; }
static float strip_y(const Strip& s, float f) { float a = s.y + 15, b = s.y + s.h - 15; return b - (b - a) * f; }
static void paper(Canvas& cv, Kind k, bool low, float warn, float alarm) {
  Strip s = strip(k, low); float a = s.y + 15, b = s.y + s.h - 15, st = (CX1 - CX0) / 16;
  plate(cv, CX0 - 8, s.y, CX1 - CX0 + 16, s.h, PAPER, 2, EDGE, 2);
  for (int i = 0; i < 17; i++) { float u = CX0 + 6 + i * (CX1 - CX0 - 12) / 16; dot(cv, u, s.y + 7.5f, 3.5f, INK); dot(cv, u, s.y + s.h - 7.5f, 3.5f, INK); }
  for (int i = 0; i < 9; i++) box(cv, CX0 + i * (CX1 - CX0) / 8 - 1, a, 2, b - a, GRID);
  for (int i = 0; i < 5; i++) box(cv, CX0, a + i * (b - a) / 4 - 1, CX1 - CX0, 2, GRID);
  float u = strip_y(s, warn); for (int i = 0; i < 16; i++) box(cv, CX0 + i * st, u - 1.5f, st * 0.6f, 3, AMBER);   // warning: dashed
  box(cv, CX0, strip_y(s, alarm) - 2, CX1 - CX0, 4, HOT);                                                            // alarm: solid
  T(cv, CX0 - 6, s.y + s.h + 27, "-2 MIN", F28, DIM, AL_LEFT); T(cv, CX1 + 6, s.y + s.h + 27, "NOW", F28, DIM, AL_RIGHT);
}
static void tilt_scale(Canvas& cv, bool ok) {
  uint16_t col = ok ? CREAM : WORN;
  for (int pass = 0; pass < 2; pass++) {                                            // roll, along the bottom; pitch ticks on the left
    gfx_begin();
    for (int a = -30; a <= 30; a += 5) { bool big = a % 10 == 0; if (!pass) spoke(90 + a * 1.7f, big ? 156 : 165, 177, big && !a ? 7 : big ? 5 : 3); }
    if (pass) for (int a = -20; a <= 20; a += 10) spoke(180 + a * 1.5f, a ? 178 : 172, 188, a ? 4 : 7);
    gfx_fill(cv, gfx_solid(col));
  }
  for (int a = -30; a <= 30; a += 10) if (a) { char b[12]; float x, y; snprintf(b, sizeof b, "%d", a < 0 ? -a : a); gfx_polar(C, C, 197, 90 + a * 1.7f, &x, &y); T(cv, x, y + 10, b, F28, col); }
  gfx_sector(cv, C, C, 190, 218, 147, 213, gfx_solid(EDGE)); gfx_sector(cv, C, C, 193, 215, 148, 212, gfx_solid(HEX(0x2a2113)));
  T(cv, C, 69, ok ? "HOLD = SET LEVEL" : "PITCH / ROLL", F28, DIM);
}
static void dead_tag(Canvas& cv, int g) {                     // out-of-service tag on a wire
  static float q[2 * 26]; int n = 0; const float B[2][8] = {{240, 142, 214, 96, 222, 60, 240, 26}, {240, 26, 258, 60, 266, 96, 240, 142}};
  for (const float* b : B) for (int i = 0; i < 13; i++, n++) { float t = i / 12.f, u = 1 - t, k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t; for (int j = 0; j < 2; j++) q[2 * n + j] = k0 * b[j] + k1 * b[2 + j] + k2 * b[4 + j] + k3 * b[6 + j]; }
  gfx_stroke(cv, q, n, 4, DIM);
  const float x = 62, y = 118, w = 356, h = 226, c = 26, p[12] = {x + c, y, x + w - c, y, x + w, y + c, x + w, y + h, x, y + h, x, y + c};
  outlined(cv, p, 6, STEEL, DIM, 4); dot(cv, 240, 142, 13, CREAM); dot(cv, 240, 142, 9, INK);
  T(cv, 240, 188, g == 1 ? "GAUGE 1  EGT" : g == 2 ? "GAUGE 2  BOOST/EXH BRAKE" : "GAUGE 3  UTILITY", F28, DIM);
  box(cv, x + 2, 202, w - 4, 62, INK); box(cv, x, 200.5f, w, 3, DIM); box(cv, x, 262.5f, w, 3, DIM); T(cv, 240, 254, "NO SIGNAL", F60, CREAM);
  T(cv, 240, 298, "NO DATA FROM HUB FOR 1 S", F28, CREAM); T(cv, 240, 330, "CHECK HUB POWER", F28, CREAM);
}

// Everything that stands still is drawn once. The key IS the drawing order: kind, two switches and two limits.
// Bits: 28 = this look, 24 = kind, 23 = dead / moved down, 22 = selected, 11 = warning, 0 = alarm (1/2047 of the scale = 0.09 degrees)
static void face(Canvas& cv, uint32_t key) {
  Kind k = (Kind)((key >> 24) & 15); bool alt = key >> 23 & 1; float w = ((key >> 11) & 2047) / 2047.f, a = (key & 2047) / 2047.f;
  bezel(cv, key >> 22 & 1);
  if (k <= K_BATT) { if (w > a && k != K_BATT && k != K_IAT) w = a; dial(cv, k, alt, w, a); }
  else if (k == K_TILT) tilt_scale(cv, !alt);
  else if (k == K_TAG) dead_tag(cv, (int)(key & 3));
  else if (k != K_PLAIN) paper(cv, k, alt, w, a);
}
static uint32_t face_key(Kind k, bool alt, bool sel, float w = 0, float a = 0) {
  return (uint32_t)(LOOK_OLD_IRON + 1) << 28 | (uint32_t)k << 24 | (uint32_t)alt << 23 | (uint32_t)sel << 22 | (uint32_t)(w * 2047 + 0.5f) << 11 | (uint32_t)(a * 2047 + 0.5f);
}

// ------------------------------------------------------------------ pointers. All drawn pointing right, then turned
static void turned(Canvas& cv, float deg, const float* p, int n, uint16_t fill, float line) {     // x along the radius, y across
  float q[2 * 9], c = cosf(deg * RAD), s = sinf(deg * RAD);
  for (int i = 0; i < n; i++) { q[2 * i] = C + p[2 * i] * c - p[2 * i + 1] * s; q[2 * i + 1] = C + p[2 * i] * s + p[2 * i + 1] * c; }
  gfx_poly(cv, q, n, gfx_solid(fill)); if (line > 0) gfx_stroke(cv, q, n, line, INK, true);
}
static void needle(Canvas& cv, float a, uint16_t c) { static const float P[18] = {0, -5, 88, -6, 96, -13, 130, -13, 153, 0, 130, 13, 96, 13, 88, 6, 0, 5}; turned(cv, a, P, 9, c, 3); }
static void bug(Canvas& cv, float a) { static const float P[6] = {143, 0, 167, -12, 167, 12}; turned(cv, a, P, 3, CREAM, 3); }     // commanded pressure, pedal
static void hub(Canvas& cv) { dot(cv, C, C, 23.5f, INK); dot(cv, C, C, 20.5f, HEX(0x3b342a)); dot(cv, C, C, 16, HEX(0x57503f)); box(cv, 230, 237.5f, 20, 5, INK); }
static void telltale(Canvas& cv, float a) {                    // peak: the thin drag hand that the needle leaves behind
  float x, y, u, v; gfx_polar(C, C, 112, a, &x, &y); gfx_polar(C, C, R1 + 3, a, &u, &v); gfx_seg(cv, x, y, u, v, 8, INK); gfx_seg(cv, x, y, u, v, 4, CREAM);
  gfx_polar(C, C, 117, a, &x, &y); dot(cv, x, y, 7, INK); dot(cv, x, y, 5, CREAM);
}

// ------------------------------------------------------------------ counter drum
static void wheel(Canvas& cv, float x, float y, float w, float h, bool red) {     // one wheel: dark, lit in the middle
  uint16_t a = red ? HEX(0x2a0e05) : BLACK, b = red ? HEX(0x8a3413) : HEX(0x2e2820); int m = (int)(y + h / 2);
  gfx_box(cv, x, y, w, m - y, gfx_vgrad(a, (int)y, b, m)); gfx_box(cv, x, m, w, y + h - m, gfx_vgrad(b, m, a, (int)(y + h)));
}
static void stripes(Canvas& cv, float x, float y, float w, float h) { gfx_box(cv, x, y, w, h, gfx_hatch2(HEX(0x4a4131), HEX(0x14120e), 20, 10, 1, (int)(x + y))); }   // no reading
// Digits for the wheels, right-aligned. Too many for the window: the decimal goes first. false = it does not fit at all.
static bool digits(char* out, float v, int cells, int* dec) {
  for (; v > -1e6f && v < 1e7f; (*dec)--) {
    char t[14]; long n = lroundf(fabsf(v) * (*dec ? 10 : 1)); bool neg = v < 0 && n; int len = snprintf(t, sizeof t, *dec ? "%02ld" : "%ld", n);
    if (len + neg <= cells) { int s = cells - len; memset(out, ' ', cells); memcpy(out + s, t, len); if (neg) out[s - 1] = '-'; out[cells] = 0; return true; }
    if (!*dec) return false;
  }
  return false;
}
static void drum(Canvas& cv, float cx, float y, float h, float v, bool ok, int cells, int dec, bool comma, State st, bool lit, const Face& f, float cw) {
  float size = f.size, gp = size * 0.17f, w = cells * cw + (dec ? gp : 0) + (comma ? gp : 0), x = cx - w / 2; bool al = st == ALARM; char d[10]; int dd = dec;
  uint16_t lamp = lit ? BRIGHT : LAMPLO, ink = al ? INK : st ? AMBER : CREAM;
  if (ok && !digits(d, v, cells, &dd)) ok = false;
  plate(cv, x - 7, y - 7, w + 14, h + 14, INK, 7, al ? lamp : st ? AMBER : EDGE, al ? 6 : 4);
  if (!ok) { stripes(cv, x, y, w, h); return; }
  box(cv, x, y, w, h, al ? lamp : BLACK);
  float px = x + (dec && !dd ? gp / 2 : 0), base = y + h / 2 + size * CAPD / 2 - (comma ? 4 : 0); bool got = false;
  for (int i = 0; i < cells; i++) {
    bool tenth = dd && i == cells - 1;
    if (tenth) { box(cv, px + gp / 2 - size * 0.07f, base - size * 0.14f, size * 0.14f, size * 0.14f, ink); px += gp; }
    if (comma && cells - i == 3) {
      if (got) { float l = px + gp / 2 - size * 0.075f, q = size * 0.15f; const float p[12] = {l, base - q, l + q, base - q, l + q, base, l + q * 0.55f, base + q * 0.5f, l, base + q * 0.5f, l + q * 0.3f, base}; gfx_poly(cv, p, 6, gfx_solid(ink)); }
      px += gp;
    }
    if (!al) wheel(cv, px + 1, y, cw - 2, h, tenth && !st); else if (i) box(cv, px - 1, y, 2, h, lit ? HEX(0xa89a72) : HEX(0x6b5c38));
    char c[2] = {d[i], 0};
    if (d[i] == '-') box(cv, px + cw * 0.2f, y + h / 2 - size * 0.06f, cw * 0.6f, size * 0.12f, ink);
    else if (d[i] != ' ') { T(cv, px + cw / 2, base, c, f, ink); got = true; }
    px += cw;
  }
}

// ------------------------------------------------------------------ flags, shutters, tape and tags in the fan above the hub
static void fan(Canvas& cv, float r, uint16_t fill, float line, uint16_t lc) {     // half disc with a centred outline
  float h = line / 2, e = asinf(h / (r - h)) / RAD;
  gfx_begin(); gfx_arc_to(C, C, r + h, 180, 360); gfx_to(C + r + h, C + h); gfx_to(C - r - h, C + h); gfx_fill(cv, gfx_solid(lc));
  gfx_begin(); gfx_arc_to(C, C, r - h, 180 + e, 360 - e); gfx_fill(cv, gfx_solid(fill));
}
// The largest lettering whose top corners stay inside the round plate (r). The last one is taken anyway.
static const Face& fit(const char* w, float base, float r, const Face* const* f, int n) {
  for (int i = 0; i < n - 1; i++) { float k = W(*f[i], w) / 2, t = C - base + f[i]->size * CAPF; if (k * k + t * t <= (r + 1) * (r + 1)) return *f[i]; }
  return *f[n - 1];
}
static const Face *const HIGHS[] = {&F80, &F72, &F49}, *const WORDS[] = {&F49, &F47, &F39}, *const SMALL[] = {&F34, &F32, &F30, &F28};
static void shutter(Canvas& cv, const char* word, bool muted, bool lit, const char* top = nullptr, bool both = false) {
  if (muted) {
    char b[24]; snprintf(b, sizeof b, "%s%s", top ? "BRAKE " : "", word); fan(cv, 126, PLATE, 5, CREAM);
    T(cv, C, 176, b, !strcmp(b, "HIGH") ? F49 : fit(b, 176, 112, SMALL, 4), AMBER); T(cv, C, 208, both ? "HIGH MUTED" : "MUTED", F30, CREAM); return;
  }
  fan(cv, 130, lit ? BRIGHT : LAMPLO, 4, INK);
  if (both) { T(cv, C, 161, word, F28, INK); T(cv, C, 213, "HIGH", F59, INK); }
  else if (top) { T(cv, C, 152, top, F28, INK); T(cv, C, 211, word, F72, INK); }
  else if (!strcmp(word, "HIGH")) T(cv, C, 210, word, fit(word, 210, 121, HIGHS, 3), INK);
  else if (strchr(word, 'G') && strchr(word, 'L') && word[0] == 'R') T(cv, C, 204, word, F49, INK);      // RAIL LAG
  else T(cv, C, 204, word, fit(word, 204, 120, WORDS + 1, 2), INK);
}
static void flag(Canvas& cv, const char* word, bool low) {     // warning: an amber flag drops into its window
  const float y = low ? 156 : 142, h = low ? 54 : 62; const Face& f = low ? F51 : F59;
  float w = W(F59, word) * 46 / 58.7f + 40, x; if (w < 150) w = 150;
  x = C - w / 2; plate(cv, x - 6, y - 6, w + 12, h + 12, INK, 4, EDGE, 3); box(cv, x, y, w, h, AMBER); T(cv, C, y + h / 2 + f.size * CAPF / 2, word, f, INK);
}
static void offflag(Canvas& cv, const char* a, const char* b = nullptr) {     // no reading: a dull plate, printed not lit
  float w = W(F34, a), wb = b ? W(F28, b) : 0, h = b ? 73 : 50, y = b ? 143 : 152; w = (w > wb ? w : wb) + 22;
  plate(cv, C - w / 2, y, w, h, PLATE, 4, DIM, 3); T(cv, C, y + (b ? 35 : 37), a, F34, CREAM); if (b) T(cv, C, y + 64, b, F28, DIM);
}
static void tape(Canvas& cv, float y, const char* s, bool small = false) {     // messages from the knob: embossed label tape
  const Face& f = small || W(F34, s, 2) > 300 ? F28 : F34; float w = W(f, s, 2) + 36, h = f.size * CAPF + 24, l = C - w / 2, r = C + w / 2;
  const float p[12] = {l, y, r, y, r - 6, y + h / 2, r, y + h, l, y + h, l + 6, y + h / 2};
  gfx_stroke(cv, p, 6, 5, INK, true); gfx_poly(cv, p, 6, gfx_solid(TAPE)); T(cv, C, y + 12 + f.size * CAPF, s, f, TAPE_TXT, AL_CENTER, 2);
}
static void shoptag(Canvas& cv, const char* s, float cy) {     // bench test: a shop tag wired to the dial
  float w = W(F34, s) + 74, h = 54, x = C - w / 2, y = cy - h / 2; const float p[12] = {x + 16, y, x + w, y, x + w, y + h, x + 16, y + h, x, y + h - 16, x, y + 16};
  gfx_seg(cv, x + 22, cy, x - 2, y - 14, 3, DIM); outlined(cv, p, 6, HEX(0x8d7a50), INK, 4); dot(cv, x + 22, cy, 8, CREAM); dot(cv, x + 22, cy, 6, INK);
  T(cv, x + 40 + (w - 52) / 2, cy + 12, s, F34, INK);
}
static void dots(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (L.role != 3) return;
  for (int i = 0; i < UP_COUNT; i++) { float x = C + (i - 2) * 15; if (i == p.util_page) gfx_rbox(cv, x - 6, 444, 12, 12, 1, gfx_solid(CREAM)); else box(cv, x - 4, 446, 8, 8, WORN); }
}

// ------------------------------------------------------------------ alarms
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static bool both_alarms(const G3Packet& p) { return (p.alarms & A_BOOST_ALARM) && (p.alarms & A_EBP_ALARM); }
static const char* gauge_alarm(const G3Packet& p, int role) {      // for the list pages
  if (role == 1) return p.alarms & A_EGT_ALARM ? "EGT HIGH" : nullptr;
  if (role == 2) return both_alarms(p) ? "BOOST+EBP HIGH" : p.alarms & A_BOOST_ALARM ? "BOOST HIGH" : p.alarms & A_EBP_ALARM ? "EBP HIGH" : nullptr;
  return rail_alarm(p);
}
static State level(Kind k, const G3Packet& p, const char** word) {
  uint32_t a = p.alarms, al = k == K_EGT ? A_EGT_ALARM : k == K_BOOST ? A_BOOST_ALARM : k == K_BRAKE ? (uint32_t)A_EBP_ALARM : 0u, wa = k == K_EGT ? A_EGT_WARN : k == K_BOOST ? A_BOOST_WARN : k == K_BRAKE ? (uint32_t)A_EBP_WARN : 0u;
  State st = QUIET; *word = "";
  if (a & al) { st = ALARM; *word = "HIGH"; } else if (a & wa) { st = WARN; *word = "WARN"; }
  else if (k == K_RAIL && rail_alarm(p)) { st = ALARM; *word = rail_alarm(p); }
  else if (k == K_IAT && (a & A_IAT_WARN)) { st = WARN; *word = "HOT"; }
  else if (k == K_BATT && (a & A_BATT_LOW)) { st = WARN; *word = "LOW"; }
  return st == ALARM && (p.flags & F_MUTED) ? MUTED : st;
}
static const char* test_word(const G3Packet& p) { return p.flags & F_SWEEP ? "TEST SWEEP" : p.flags & F_TEST_MODE ? "TEST" : nullptr; }

// ------------------------------------------------------------------ the main page of every value
static void gauge(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Dial& d = DL[k]; float v = p.val[d.v], lw, la; bool ok = ui_valid(p, d.v) && v > -1e6f && v < 1e6f, muted = p.flags & F_MUTED, lit = ui_blink(L), brake = k == K_BRAKE, rail = k == K_RAIL;
  const char* word = ""; State st = ok ? level(k, p, &word) : QUIET; limits(k, p, &lw, &la);
  ui_face(cv, face_key(k, !ok, ui_selected(p, L), lw, la), face);

  // pointers
  int v2 = rail ? V_FRP_CMD : k == K_LOAD ? V_PEDAL : -1; float c = v2 < 0 ? 0 : p.val[v2]; bool okc = v2 >= 0 && ui_valid(p, v2) && c > -1e6f && c < 1e6f;
  if (k == K_EGT && p.peak[V_EGT] > -1e6f && p.peak[V_EGT] < 1e6f) telltale(cv, ang(d, p.peak[V_EGT]));
  if (okc) bug(cv, ang(d, c));
  needle(cv, ok ? ang(d, v) : 180, ok ? NEEDLE : FAINT);

  // the fan above the hub: one thing at a time, the worst first
  const char* hidden = nullptr;                                  // an alarm on a value that this page does not show
  if (k == K_BOOST && (p.alarms & A_EBP_ALARM)) hidden = "EBP HIGH";
  else if (brake && (p.alarms & A_BOOST_ALARM)) hidden = "BOOST HIGH";
  else if (k >= K_LOAD) hidden = rail_alarm(p);
  const char *test = test_word(p), *msg = ui_toast(L) ? L.toast : nullptr, *extra = ""; bool busy = true;
  if (st >= ALARM && hidden) shutter(cv, "BOOST+EBP", muted, lit, nullptr, true);
  else if (hidden) { shutter(cv, hidden, muted, lit); if (st == WARN) extra = word; }        // the own warning word moves to the title
  else if (st >= ALARM) shutter(cv, word, muted, lit, brake ? "EXH BRAKE" : nullptr);
  else if (!ok && k == K_EGT && !(p.flags & F_EGT_PROBE)) offflag(cv, "PROBE?", "CHECK WIRE");
  else if (!ok && !(p.flags & F_CAN_OK) && k != K_EGT) offflag(cv, "NO CAN", "TRUCK SILENT");
  else if (!ok) offflag(cv, "NO DATA");
  else if (brake) {
    fan(cv, 126, BRK, 4, INK); fan(cv, 119, BRK, 2, BRK_EDGE);
    if (st == WARN) { T(cv, C, 149, "EXH BRAKE", F28, CREAM); flag(cv, word, true); } else { T(cv, C, 163, "EXHAUST", F30, CREAM); T(cv, C, 209, "BRAKE", F52, CREAM); }
  } else if (st == WARN) flag(cv, word, false);
  else busy = false;
  if (!busy) { if (msg) { tape(cv, 148, msg); msg = nullptr; } else if (test) { shoptag(cv, test, 176); test = nullptr; } }
  hub(cv);

  // title and drum
  const Face& tf = rail ? F30 : F32; const char* name = test ? d.brief : d.name; float ty = rail ? 287 : 291, w = W(tf, name) + 14 + W(tf, d.unit), x;
  if (test) w += 14 + W(tf, test);
  if (extra[0]) w += 14 + W(tf, extra);
  x = C - w / 2; T(cv, x, ty, name, tf, CREAM, AL_LEFT); x += W(tf, name) + 14; T(cv, x, ty, d.unit, tf, DIM, AL_LEFT); x += W(tf, d.unit) + 14;
  if (test) { T(cv, x, ty, test, tf, DIM, AL_LEFT); x += W(tf, test) + 14; }
  if (extra[0]) T(cv, x, ty, extra, tf, AMBER, AL_LEFT);
  drum(cv, C, rail ? 303 : 306, rail ? 72 : 90, v, ok, d.cells, d.dec, d.comma, st, lit, rail ? D88 : D118, rail ? 53 : 74);

  // the row under it
  char t[20], u[28];
  if (msg) tape(cv, rail ? 396 : 410, msg, true);
  else if (k == K_EGT) { ui_num(t, sizeof t, p.peak[V_EGT], 0); ROW(cv, 440, F32, 10, {"", CREAM, KEY_HAND}, {"PEAK", DIM, 0}, {t, CREAM, 0}); }
  else if (k == K_BOOST) {
    if (!(p.flags & F_EBP_SUPPORTED)) snprintf(u, sizeof u, "N/A"); else if (!ui_valid(p, V_EBP)) snprintf(u, sizeof u, "--"); else { ui_num(t, sizeof t, p.val[V_EBP], 0); snprintf(u, sizeof u, "%s PSI", t); }
    ROW(cv, 440, F32, 10, {"EBP", DIM, 0}, {u, hidden ? AMBER : CREAM, 0});
  } else if (brake && hidden) { ui_num(t, sizeof t, p.val[V_BOOST], 1); ROW(cv, 440, F32, 10, {"BOOST", DIM, 0}, {t, AMBER, 0}); }
  else if (brake) {
    if (ui_valid(p, V_BRAKE_HP)) ui_num(t, sizeof t, p.val[V_BRAKE_HP], 0); else snprintf(t, sizeof t, "--");
    snprintf(u, sizeof u, "%s HP", t); ROW(cv, 440, F32, 10, {"BRAKE", DIM, 0}, {u, CREAM, 0});
  } else if (rail) {
    if (okc) ui_num(t, sizeof t, c, 0, true); else snprintf(t, sizeof t, "N/A");
    ROW(cv, 412, F28, 10, {"", CREAM, KEY_BUG}, {"CMD", DIM, 0}, {t, CREAM, 0});
    if (st && okc) { float e = v - c; ui_num(t, sizeof t, fabsf(e), 0, true); snprintf(u, sizeof u, "DIFF %c%s", e < 0 ? '-' : '+', t); T(cv, C, 438, u, F28, AMBER); }
  } else if (k == K_LOAD) {
    if (okc) { ui_num(t, sizeof t, c, 0); snprintf(u, sizeof u, "%s%%", t); } else snprintf(u, sizeof u, "--");
    ROW(cv, 433, F29, 10, {"", CREAM, KEY_BUG}, {"PEDAL", DIM, 0}, {u, CREAM, 0});
  }
  dots(cv, p, L);
}

// ------------------------------------------------------------------ pitch and roll: pendulum and bubble tube
static void signed_drum(Canvas& cv, float x, float y, float v, bool ok) {     // sign, tens, ones, tenths
  const float size = 65, cw = size * 0.66f, sw = size * 0.5f, gp = size * 0.17f, h = size * 0.86f, w = sw + 3 * cw + gp, b = y + h / 2 + size * CAPD / 2, c = y + h / 2, m = x + sw / 2, q = size * 0.15f;
  plate(cv, x - 6, y - 6, w + 12, h + 12, INK, 6, EDGE, 4);
  if (!ok) { stripes(cv, x, y, w, h); return; }
  float a = fabsf(v); if (a > 99.9f) a = 99.9f; char d[10]; int dec = 1; digits(d, a, 3, &dec); bool neg = v < 0 && lroundf(a * 10);
  box(cv, x, y, w, h, BLACK); wheel(cv, x, y, sw - 1, h, false); box(cv, m - q, c - size * 0.05f, 2 * q, size * 0.1f, CREAM); if (!neg) box(cv, m - size * 0.05f, c - q, size * 0.1f, 2 * q, CREAM);
  float px = x + sw;
  for (int i = 0; i < 3; i++) {
    if (i == 2) { box(cv, px + gp / 2 - size * 0.07f, b - size * 0.14f, size * 0.14f, size * 0.14f, CREAM); px += gp; }
    wheel(cv, px + 1, y, cw - 2, h, i == 2); char s[2] = {d[i], 0}; if (d[i] != ' ') T(cv, px + cw / 2, b, s, D65, CREAM);
    px += cw;
  }
}
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  float pv = L.pitch, rv = L.roll; bool ok = L.imu_ok && fabsf(pv) < 1e4f && fabsf(rv) < 1e4f; if (!ok) pv = rv = 0;
  ui_face(cv, face_key(K_TILT, !ok, ui_selected(p, L)), face);
  float b = 180 + (pv < -18 ? -18 : pv > 18 ? 18 : pv) * 1.5f; uint16_t col = ok ? CREAM : WORN;
  if (ok) gfx_sector(cv, C, C, 194.5f, 213.5f, b - 5.7f, b + 5.7f, gfx_solid(CREAM));                     // the bubble: nose up = bubble up
  gfx_begin(); spoke(172.5f, 191, 217, 3); spoke(187.5f, 191, 217, 3); gfx_fill(cv, gfx_solid(col));        // level marks on the glass
  // pendulum
  float g = 90 + (rv < -32 ? -32 : rv > 32 ? 32 : rv) * 1.7f, x, y; uint16_t c = ok ? NEEDLE : FAINT; gfx_polar(C, C, 114, g, &x, &y);
  static const float ROD[8] = {0, -5, 110, -5, 110, 5, 0, 5}, TIP[6] = {112, -18, 152, 0, 112, 18};
  turned(cv, g, ROD, 4, c, 3); turned(cv, g, TIP, 3, c, 0); dot(cv, x, y, 23.5f, INK); dot(cv, x, y, 20.5f, c); dot(cv, x, y, 9, INK);
  hub(cv);
  for (int i = 0; i < 2; i++) {
    float yy = i ? 152 : 83; T(cv, 180, yy + 39, i ? "ROLL" : "PITCH", F30, ok ? CREAM : DIM, AL_RIGHT); signed_drum(cv, 194, yy, i ? rv : pv, ok);
    if (ok) gfx_circle(cv, 194 + 65 * 2.65f + 19, yy + 9, 6, 3, DIM);
  }
  const char *ban = rail_alarm(p), *test = test_word(p);
  if (!ok) { float y0 = ban ? 340 : 292; plate(cv, 92, y0, 296, 48, PLATE, 4, DIM, 3); T(cv, C, y0 + 35, "NO TILT SENSOR", F34, CREAM); }
  if (ban) {
    bool mu = p.flags & F_MUTED, lit = ui_blink(L); char t[24]; snprintf(t, sizeof t, "%s%s", ban, mu ? " MUTED" : "");
    plate(cv, 104, 276, 272, 56, mu ? PLATE : lit ? BRIGHT : LAMPLO, 3, mu ? CREAM : INK, 4); T(cv, C, mu ? 316 : 320, t, mu ? F34 : F47, mu ? AMBER : INK);
    if (ui_toast(L)) tape(cv, 338, L.toast, true); else if (test && ok) T(cv, C, 360, test, F28, DIM);
  } else if (ui_toast(L)) tape(cv, 290, L.toast); else if (test) shoptag(cv, test, ok ? 312 : 370);
  dots(cv, p, L);
}

// ------------------------------------------------------------------ list pages
// Heading. During an alarm the top of the face becomes the same bright plate (muted: dark with an outline). bot = its lower edge
static void head(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* t, float y, float bot) {
  const char *al = gauge_alarm(p, L.role), *test = test_word(p); char b[36];
  if (!al) {
    if (!test) { T(cv, C, y, t, F34, CREAM); return; }
    const Face& f = W(F34, t) + W(F34, "TEST") > 180 ? F28 : F34; ROW(cv, y, f, 12, {t, CREAM, 0}, {"TEST", DIM, 0}); return;
  }
  bool mu = p.flags & F_MUTED, lit = ui_blink(L);
  auto cap = [&](float r, float yb, uint16_t c) { float a = asinf((C - yb) / r) / RAD; gfx_begin(); gfx_arc_to(C, C, r, a - 180, -a); gfx_fill(cv, gfx_solid(c)); };
  if (mu) { cap(220, bot, CREAM); cap(215, bot - 5, PLATE); } else cap(220, bot, lit ? BRIGHT : LAMPLO);
  float base = bot - (mu ? 12 : 11); snprintf(b, sizeof b, "%s%s%s", test && !mu ? "TEST: " : "", al, mu ? " MUTED" : "");
  const Face* f = &F28; for (const Face* q : SMALL) { float h = C - base + q->size * CAPF; if (W(*q, b) / 2 + 8 < sqrtf(215 * 215 - h * h)) { f = q; break; } }
  float h = C - base + 28 * CAPF;
  if (W(*f, b) / 2 + 2 > sqrtf(215 * 215 - h * h)) snprintf(b, sizeof b, "%s", al);                       // no room for the extra word: the plate itself tells
  T(cv, C, base, b, *f, mu ? AMBER : INK);
}
static void reg(Canvas& cv, float x, float y, const char* s, const char* unit) {     // small counter, right edge of the digits at x
  const float size = 34, cw = size * 0.64f, gp = size * 0.3f, h = size + 2; float w = 0; for (const char* c = s; *c; c++) w += *c == '.' || *c == ',' ? gp : cw;
  float px = x - w, b = y - h / 2 + 4 + size * CAPD / 2; plate(cv, px - 5, y - h + 2, w + 10, h + 4, BLACK, 4, EDGE, 2);
  for (const char* c = s; *c; c++) { float k = *c == '.' || *c == ',' ? gp : cw; char t[2] = {*c, 0}; T(cv, px + k / 2, b, t, D34, CREAM); px += k; }
  T(cv, x + 16, b, unit, F28, DIM, AL_LEFT);
}
static void line(Canvas& cv, float x, float xr, float y, const char* name, float v, int dec, bool comma, const char* unit, bool ok = true) {
  char t[14]; if (ok) ui_num(t, sizeof t, v, dec, comma); else snprintf(t, sizeof t, "--");
  T(cv, x, y - 4, name, F30, CREAM, AL_LEFT); reg(cv, xr, y, t, unit);
}
static void trace(Canvas& cv, const UiLocal& L, Kind k, const Strip& s) {     // the last two minutes, the pen at the right = NOW
  int n = L.hist_n > UI_HIST_N ? UI_HIST_N : L.hist_n; float b = s.y + s.h - 15, hi = k == K_CHART_EGT ? 2000 : 40;
  if (n < 2) { float w = W(F28, "COLLECTING...") + 20; box(cv, C - w / 2, b - 32, w, 30, PAPER); T(cv, C, b - 7, "COLLECTING...", F28, CREAM); return; }
  static float q[2 * (UI_HIST_N / 2 + 2)]; int m = 0;                                                       // every second sample is enough
  for (int back = (n - 1) & ~1; back >= 0; back -= 2, m++) {
    float v = L.hist[((L.hist_head - 1 - back) % UI_HIST_N + UI_HIST_N) % UI_HIST_N]; q[2 * m] = CX1 - (CX1 - CX0) * back / (UI_HIST_N - 1); q[2 * m + 1] = strip_y(s, ui_frac(v, 0, hi));
  }
  if (m > 1) gfx_stroke(cv, q, m, 5, CREAM, false, CAP_ROUND);
  float y = q[2 * m - 1]; const float p[6] = {CX1 - 2, y, CX1 + 20, y - 11, CX1 + 20, y + 11}; outlined(cv, p, 3, NEEDLE, INK, 2);
}
static void peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  bool al = gauge_alarm(p, L.role), sel = ui_selected(p, L); const float* k = p.peak; float y;
  if (L.role == 3) {
    ui_face(cv, face_key(K_PLAIN, false, sel), face); head(cv, p, L, "PEAKS", 66, 84); y = 394;
    line(cv, 76, 338, 122, "RAIL", k[V_FRP_ACT], 0, true, "PSI"); line(cv, 76, 338, 175, "RAIL CMD", k[V_FRP_CMD], 0, true, "PSI"); line(cv, 76, 338, 228, "LOAD", k[V_LOAD], 0, false, "%");
    line(cv, 76, 338, 281, "INTAKE AIR", k[V_IAT], 0, false, DEG_F); line(cv, 76, 338, 334, "BATT MIN", k[V_BATT], 1, false, "V");
  } else {
    bool e = L.role == 1; Kind ck = e ? K_CHART_EGT : K_CHART_BOOST; float lw, la, dy = !al ? 0 : e ? 16 : 28; limits(e ? K_EGT : K_BOOST, p, &lw, &la);
    ui_face(cv, face_key(ck, al, sel, lw, la), face); head(cv, p, L, e ? "EGT PEAK" : "PEAKS", e ? 62 : 60, e ? 88 : 93); trace(cv, L, ck, strip(ck, al));
    if (e) {
      char t[14], u[20]; drum(cv, C, 84 + dy, 72, k[V_EGT], true, 4, 0, false, QUIET, true, D92, 58); T(cv, 376, 130 + dy, DEG_F, F32, DIM, AL_LEFT);
      if (ui_valid(p, V_EGT)) ui_num(t, sizeof t, p.val[V_EGT], 0); else snprintf(t, sizeof t, "--");
      snprintf(u, sizeof u, "%s " DEG_F, t); ROW(cv, 362 + dy, F36, 10, {"NOW", DIM, 0}, {u, CREAM, 0}); y = 402 + dy;
    } else {
      line(cv, 104, 308, 106 + dy, "BOOST", k[V_BOOST], 1, false, "PSI"); line(cv, 104, 308, 152 + dy, "EBP", k[V_EBP], 1, false, "PSI", p.flags & F_EBP_SUPPORTED);
      line(cv, 104, 308, 198 + dy, "BRAKE", k[V_BRAKE_HP], 0, false, "HP"); y = al ? 418 : 394;
    }
  }
  if (ui_toast(L)) tape(cv, y - 28, L.toast, true); else T(cv, C, y, L.role == 1 ? "HOLD = RESET PEAK" : "HOLD = RESET PEAKS", F28, DIM);
}

// ------------------------------------------------------------------ settings: a stamped data plate
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  ui_face(cv, face_key(K_PLAIN, false, ui_selected(p, L)), face);
  int n = g3_settings_count(L.role), sel = ui_setting_sel(p, L.role); bool ed = ui_setting_editing(p, L.role), al = gauge_alarm(p, L.role);
  const Face& f = n < 5 ? F32 : n < 6 ? F30 : F28; float rh = 206.f / n; if (rh > 58) rh = 58;
  const float h = n * rh + 14, y = 219 - h / 2, x = 62, w = 356;
  head(cv, p, L, "SETTINGS", 64, 96); if (!al) T(cv, C, 95, L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXH BRAKE" : "UTILITY", F28, DIM);
  plate(cv, x, y, w, h, STEEL, 8, BRASS, 3);
  for (int i = 0; i < 4; i++) screw(cv, i & 1 ? x + w - 15 : x + 15, i & 2 ? y + h - 15 : y + 15, 7, i & 2 ? -50 : 30, BRASS);
  bool look = false;
  for (int i = 0; i < n; i++) {
    UiSetting s = ui_setting(p, L.role, i); bool on = i == sel, lit = on && ed; float ry = y + 7 + i * rh, b = ry + rh / 2 + f.size * CAPF / 2, m = ry + rh / 2; uint16_t c = lit ? INK : on ? CREAM : HEX(0xc9b584);
    if (lit) gfx_rbox(cv, x + 30, ry + 1, w - 60, rh - 2, 3, gfx_solid(BRIGHT)); else if (on) plate(cv, x + 31, ry + 2, w - 62, rh - 4, INK, 3, CREAM, 4);
    else if (i && i - 1 != sel) box(cv, x + 34, ry - 1, w - 68, 2, EDGE);
    char t[28]; snprintf(t, sizeof t, "%s%s%s", s.value, s.unit[0] ? " " : "", s.unit); 
    float tight = W(f, s.name) + W(f, t) > w - 88 - 12 ? 1 : 0;                                            // "LOOK ALL  FLIGHT DECK": closer together
    T(cv, x + 44 - 4 * tight, b, s.name, f, c, AL_LEFT, -0.8f * tight); T(cv, x + w - 44 + 4 * tight, b, t, f, c, AL_RIGHT, -0.8f * tight);
    if (on) { look = s.is_look; const float q[6] = {x + 6, m - 12, x + 24, m, x + 6, m + 12}; outlined(cv, q, 3, BRIGHT, INK, 2); }
    if (lit) { const float q[6] = {x + w - 6, m - 12, x + w - 24, m, x + w - 6, m + 12}; outlined(cv, q, 3, BRIGHT, INK, 2); }
  }
  if (ui_toast(L)) { tape(cv, 350, L.toast); return; }
  ROW(cv, 358, F28, 18, {ed ? "TURN = ADJUST" : "TURN = SCROLL", CREAM, 0}, {ed ? "CLICK = SAVE" : "CLICK = EDIT", CREAM, 0});
  if (ed) T(cv, C, 390, "HOLD = CANCEL", F28, DIM, AL_CENTER, -0.6f); else if (!look) T(cv, C, 390, "START VALUES, NOT SPECS", F28, DIM, AL_CENTER, -0.6f);
}

void look_old_iron(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (!L.link_ok) {                                                // a dead dial with an out-of-service tag. The dot shows that the screen lives
    ui_face(cv, face_key(K_TAG, false, false, 0, (g + 1) / 2047.f), face); if (ui_blink(L, 1000)) dot(cv, 240, 400, 8, CREAM); else gfx_circle(cv, 240, 400, 7, 2, CREAM);
    return;
  }
  if (p.page[g] == PAGE_SETTINGS) { settings(cv, p, L); return; }
  if (p.page[g] == PAGE_PEAK) { peaks(cv, p, L); return; }
  if (g == 0) gauge(cv, K_EGT, p, L);
  else if (g == 1) gauge(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else gauge(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
