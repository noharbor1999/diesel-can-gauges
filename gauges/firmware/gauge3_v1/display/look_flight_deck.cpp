// look_flight_deck.cpp - FLIGHT DECK: a scale that slides past one fixed, boxed number.
// The number never moves. The tape beside it shows how near a limit is. Brake = the whole picture mirrored.
//   quiet   : thin white box
//   warning : thick amber box, amber number, boxed word
//   alarm   : solid amber slab out to the bezel between two striped bars. Dark half of the blink: the same shapes, hollow
//   muted   : box of thin dim stripes, calm white number, crossed-out bell
// Hollow marker with a notch = target (peak, commanded, pedal). Ring at the edge = selected.
// Colour-blind safe: amber against blue/white only, and every state also has its own shape and word.
#include "looks.h"
#include "fonts_flight_deck.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HEX(h) RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)
#define INK     0x0000
#define WHITE   HEX(0xF3F7FA)
#define GREY    HEX(0xA3B0BD)
#define DIM     HEX(0x5B6875)
#define FAINT   HEX(0x2C3641)
#define CYAN    HEX(0x3FD4FF)
#define AMBER   HEX(0xFFB300)
#define AMBER_D HEX(0xA87500)
#define SLAB    RGB(24, 40, 56)          // these three are picked by hand: #1D2935 and friends turn green in RGB565
#define SLAB_0  RGB(8, 16, 24)
#define PAPER   RGB(16, 20, 24)
#define DEG_F "\x7f" "F"

static const float C = 240, R = 218;                                       // everything except the selection ring lives inside R
static const float EDGE = 140, BAND = 15, BOX0 = 186, BOX1 = 440;          // tape edge, limit band width, pointer box
static const float CAPH = 0.718f;                                          // digit height / font size

enum State { QUIET = 0, WARN, ALARM, MUTED, NODATA };
struct Side { bool m; float X(float x) const { return m ? 480 - x : x; } };  // m = mirrored (brake)

// ------------------------------------------------------------------ small parts
static void T(Canvas& cv, float x, float y, const char* s, const Font& f, uint16_t c, int al = AL_LEFT, int fl = 0) { gfx_textf(cv, f, x, y, s, c, al, 0, fl); }
static float W(const Font& f, const char* s, int fl = 0) { return gfx_textf_w(f, s, 0, fl); }
static void rect(Canvas& cv, float x, float y, float w, float h, uint16_t c) { gfx_box(cv, x, y, w, h, gfx_solid(c)); }
static void frame(Canvas& cv, float x, float y, float w, float h, float t, uint16_t c) { rect(cv, x, y, w, h, INK); gfx_rbox_line(cv, x, y, w, h, 0, t, c); }
// A polygon with a line of width t round it, sharp corners like SVG.
static void outline(Canvas& cv, const float* p, int n, uint16_t fill, uint16_t col, float t) {
  float in[2 * 12], out[2 * 12], area = 0; if (n > 12) return;
  for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1]; }
  float h = area > 0 ? t * 0.5f : -t * 0.5f;
  for (int i = 0; i < n; i++) {
    int a = (i + n - 1) % n, b = (i + 1) % n; float ux = p[2 * i] - p[2 * a], uy = p[2 * i + 1] - p[2 * a + 1], vx = p[2 * b] - p[2 * i], vy = p[2 * b + 1] - p[2 * i + 1];
    float l = sqrtf(ux * ux + uy * uy), k = sqrtf(vx * vx + vy * vy); ux /= l; uy /= l; vx /= k; vy /= k;
    float q = h / (1 + ux * vx + uy * vy), dx = (uy + vy) * q, dy = -(ux + vx) * q;
    out[2 * i] = p[2 * i] + dx; out[2 * i + 1] = p[2 * i + 1] + dy; in[2 * i] = p[2 * i] - dx; in[2 * i + 1] = p[2 * i + 1] - dy;
  }
  gfx_poly(cv, out, n, gfx_solid(col)); gfx_poly(cv, in, n, gfx_solid(fill));
}
// Barber pole paint for a box that starts at x with width w. phase ties the bars to the scale so they scroll with it.
static Paint stripes(float x, float w, uint16_t c, int pitch, float phase = 0) { return gfx_hatch2(c, INK, pitch, (pitch + 1) / 2, 1, (int)fmodf(floorf(phase + x + w - 0.5f), (float)pitch)); }
static void pole(Canvas& cv, float x, float y, float w, float h, uint16_t c, int pitch, float phase = 0) { if (w > 0 && h > 0) gfx_box(cv, x, y, w, h, stripes(x, w, c, pitch, phase)); }
// The part of the box xa..xb, ya..yb that lies inside the circle r. The left side is round, mirrored for m.
static float rim(float y, float r = R) { float d = r * r - (y - C) * (y - C); return d > 0 ? C - sqrtf(d) : C; }   // x of the left rim
static void lens(Canvas& cv, float xa, float xb, float ya, float yb, const Paint& p, bool m, float r = R) {
  float h = sqrtf(r * r - (xb - C) * (xb - C)); if (ya < C - h) ya = C - h;
  if (yb > C + h) yb = C + h;
  if (yb - ya < 0.05f) return;
  float h2 = xa > C - r ? sqrtf(r * r - (xa - C) * (xa - C)) : 0, lo = C + h2, hi = C - h2;
  auto X = [&](float x) { return m ? 480 - x : x; };
  auto arc = [&](float y0, float y1) {
    float a = asinf((y0 - C) / r) * 57.29578f, b = asinf((y1 - C) / r) * 57.29578f;
    if (m) gfx_arc_to(C, C, r, a, b); else gfx_arc_to(C, C, r, 180 - a, 180 - b);
  };
  gfx_begin(); gfx_move(X(xb), ya); gfx_to(X(xb), yb);
  if (yb > lo) arc(yb, ya > lo ? ya : lo); else if (yb > hi) gfx_to(X(xa), yb);
  if (ya < hi) arc(yb < hi ? yb : hi, ya); else if (ya < lo) gfx_to(X(xa), ya);
  gfx_fill(cv, p);
}
static void bell_off(Canvas& cv, float x, float y, uint16_t c) {            // crossed-out bell, 24 wide
  gfx_begin(); gfx_move(x - 10, y + 6); gfx_curve(x - 6, y + 2, x - 8, y - 10, x, y - 10); gfx_curve(x + 8, y - 10, x + 6, y + 2, x + 10, y + 6); gfx_fill(cv, gfx_solid(c));
  rect(cv, x - 3, y + 7, 6, 4, c); gfx_seg(cv, x - 12, y - 12, x + 12, y + 12, 7, INK); gfx_seg(cv, x - 12, y - 12, x + 12, y + 12, 3, c);
}
static void dashes(Canvas& cv, float x, float y, float w, float h, uint16_t c) {   // dashed frame 2 px, 7 on, 5 off
  const float px[5] = {x, x + w, x + w, x, x}, py[5] = {y, y, y + h, y + h, y}; float pos = 0; gfx_begin();
  for (int i = 0; i < 4; i++) {
    float dx = px[i + 1] - px[i], dy = py[i + 1] - py[i], l = fabsf(dx) + fabsf(dy), sx = dx / l, sy = dy / l;
    for (float s = -pos; s < l; s += 12) {
      float a = s < 0 ? 0 : s, b = s + 7 > l ? l : s + 7; if (b <= a) continue;
      float x0 = px[i] + sx * a, y0 = py[i] + sy * a, x1 = px[i] + sx * b, y1 = py[i] + sy * b, nx = sy, ny = -sx;
      gfx_move(x0 + nx, y0 + ny); gfx_to(x1 + nx, y1 + ny); gfx_to(x1 - nx, y1 - ny); gfx_to(x0 - nx, y0 - ny); gfx_close();
    }
    pos = fmodf(pos + l, 12);
  }
  gfx_fill(cv, gfx_solid(c));
}
// Boxed annunciator, y = top. Returns its width.
enum Style { S_MSG, S_WARN, S_TEST, S_OFF, S_MUTE };
static float tag_w(const char* s, const Font& f, bool bell = false) { return W(f, s) + 22 + (bell ? 30 : 0); }
static float tag(Canvas& cv, float x, float y, const char* s, Style st, int al = AL_LEFT, bool small = false, float h = 38, bool bell = false) {
  const Font& f = small ? FD_28 : FD_30; float w = tag_w(s, f, bell), size = small ? 28 : 30; if (al == AL_RIGHT) x -= w; else if (al == AL_CENTER) x -= w / 2;
  uint16_t c = st == S_WARN ? AMBER : st == S_TEST ? CYAN : st == S_OFF ? GREY : WHITE;
  if (st == S_MSG) { rect(cv, x, y, w, h, WHITE); c = INK; }
  else if (st == S_TEST) { rect(cv, x, y, w, h, INK); dashes(cv, x + 1, y + 1, w - 2, h - 2, c); }
  else if (st == S_OFF) frame(cv, x + 1, y + 1, w - 2, h - 2, 2, c);
  else frame(cv, x + 1.5f, y + 1.5f, w - 3, h - 3, 3, c);
  T(cv, x + 11 + (bell ? 30 : 0), y + h / 2 + size * 0.36f, s, f, c); if (bell) bell_off(cv, x + 23, y + h / 2, WHITE);
  return w;
}
// Loudest annunciator: solid bar with striped ends. Dark half of the blink: black, amber word and frame.
static void alarm_bar(Canvas& cv, float x0, float x1, float y, const char* s, float h, const Font& f, float size, bool lit) {
  float m = (x0 + x1) / 2, b = W(f, s) / 2 + 12;
  pole(cv, x0, y, x1 - x0, h, lit ? AMBER : AMBER_D, 20);
  if (lit) rect(cv, m - b, y, 2 * b, h, AMBER); else frame(cv, m - b + 1.5f, y + 1.5f, 2 * b - 3, h - 3, 3, AMBER);
  T(cv, m, y + h / 2 + size * 0.36f, s, f, lit ? INK : AMBER, AL_CENTER);
}
static void bug(Canvas& cv, float x, float y, int m, uint16_t c, float s = 1, float w = 3) {   // hollow target marker with a notch
  static const int8_t P[7][2] = {{0, -21}, {21, -21}, {21, -13}, {9, 0}, {21, 13}, {21, 21}, {0, 21}};
  float p[14]; for (int i = 0; i < 7; i++) { p[2 * i] = x + m * P[i][0] * s; p[2 * i + 1] = y + P[i][1] * s; } outline(cv, p, 7, INK, c, w);
}
static void pips(Canvas& cv, float cx, float y, int cur) {
  for (int k = 0; k < UP_COUNT; k++) { float x = cx + (k - 2) * 24; if (k == cur) rect(cv, x - 7, y - 7, 14, 14, WHITE); else frame(cv, x - 4, y - 4, 8, 8, 2, DIM); }
}
static void ring(Canvas& cv, const G3Packet& p, const UiLocal& L) { if (ui_selected(p, L)) gfx_sector(cv, C, C, 224, 232, 0, 360, gfx_solid(CYAN)); }
static const char* test_word(const G3Packet& p) { return p.flags & F_SWEEP ? "TEST SWEEP" : p.flags & F_TEST_MODE ? "TEST" : nullptr; }
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static void num(char* b, size_t n, float v, int dec, bool commas = false) { if (fabsf(v) < (dec ? 0.05f : 0.5f)) v = 0; ui_num(b, n, v, dec, commas); }   // no "-0"
static bool good(const G3Packet& p, int v) { return ui_valid(p, v) && p.val[v] > -1e7f && p.val[v] < 1e7f; }

// ------------------------------------------------------------------ the scales
enum Kind { K_EGT, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT };
struct Scale { int v; const char* title; const Font* tf; const char* unit; float lo, hi, k, mi; int per; const char *lo_s, *hi_s; int dec; };   // k = px per unit, mi = small step, per = small steps per label
static const Scale SC[] = {
  {V_EGT, "EGT", &FD_44, DEG_F, 0, 2000, 0.60f, 20, 5, "0", "2000", 0},
  {V_BOOST, "BOOST", &FD_44, "PSI", 0, 40, 12.4f, 1, 5, "0", "40", 1},
  {V_EBP, "EXH BRAKE", &FD_38, "PSI EBP", 0, 80, 6.4f, 2, 5, "0", "80", 1},
  {V_FRP_ACT, "RAIL PRESSURE", &FD_30, "PSI", 0, 30000, 0.031f, 500, 4, "0", "30K", 0},
  {V_LOAD, "ENGINE LOAD", &FD_34, "%", 0, 100, 6.2f, 2, 5, "0", "100", 0},
  {V_IAT, "INTAKE AIR", &FD_40, DEG_F, 0, 250, 2.5f, 5, 5, "0", "250", 0},
  {V_BATT, "BATTERY", &FD_44, "VOLTS", 10, 16, 64, 0.2f, 5, "10", "16", 1},
};
#define RAIL_ZONE 27000.f                                                  // high zone, a reference and not a limit that the driver sets
struct Zone { float a, b; bool pole; };                                    // solid = warning, striped = alarm
static int zones(Kind k, const G3Packet& p, Zone* z) {                     // from the driver's settings, kept inside the scale
  const float* s = p.set_val; float lo = SC[k].lo, hi = SC[k].hi, w, a; auto in = [&](float v) { return lo + (hi - lo) * ui_frac(v, lo, hi); };
  switch (k) {
    case K_EGT: w = s[S_EGT_WARN]; a = s[S_EGT_ALARM]; break;
    case K_BOOST: w = s[S_BOOST_WARN]; a = s[S_BOOST_ALARM]; break;
    case K_BRAKE: w = s[S_EBP_WARN]; a = s[S_EBP_ALARM]; break;
    case K_RAIL: z[0] = {lo, in(s[S_FRP_LOW]), true}; z[1] = {RAIL_ZONE, hi, false}; return 2;
    case K_IAT: z[0] = {in(s[S_IAT_WARN]), hi, false}; return 1;
    case K_BATT: z[0] = {lo, in(s[S_BATT_LOW]), false}; return 1;
    default: return 0;
  }
  if (w > a) w = a;                                                        // warning set above the alarm: only the alarm zone is left
  z[0] = {in(w), in(a), false}; z[1] = {in(a), hi, true}; return 2;
}
static State level(Kind k, const G3Packet& p, const char** word) {
  uint32_t a = p.alarms; State st = QUIET; *word = nullptr;
  auto two = [&](uint32_t al, uint32_t wa) { if (a & al) { st = ALARM; *word = "HIGH"; } else if (a & wa) { st = WARN; *word = "WARN"; } };
  if (k == K_EGT) two(A_EGT_ALARM, A_EGT_WARN);
  else if (k == K_BOOST) two(A_BOOST_ALARM, A_BOOST_WARN);
  else if (k == K_BRAKE) two(A_EBP_ALARM, A_EBP_WARN);
  else if (k == K_RAIL) { if ((*word = rail_alarm(p))) st = ALARM; }
  else if (k == K_IAT && (a & A_IAT_WARN)) { st = WARN; *word = "HOT"; }
  else if (k == K_BATT && (a & A_BATT_LOW)) { st = WARN; *word = "LOW"; }
  return st == ALARM && (p.flags & F_MUTED) ? MUTED : st;
}
static void overview(Canvas& cv, float x0, float x1, float y, const Scale& S, const Zone* z, int nz, bool ok, float v) {   // thin bar with the whole range
  T(cv, x0, y + 10, S.lo_s, FD_28, GREY); T(cv, x1, y + 10, S.hi_s, FD_28, GREY, AL_RIGHT);
  float l = x0 + W(FD_28, S.lo_s) + 12, r = x1 - W(FD_28, S.hi_s) - 12; auto X = [&](float q) { return l + (r - l) * ui_frac(q, S.lo, S.hi); };
  rect(cv, l, y - 2, r - l, 4, DIM);
  for (int i = 0; i < nz; i++) { float a = X(z[i].a), b = X(z[i].b); if (z[i].pole) pole(cv, a, y - 7, b - a, 14, AMBER, 9); else rect(cv, a, y - 4, b - a, 8, AMBER); }
  rect(cv, l - 1, y - 7, 2, 14, GREY); rect(cv, r - 1, y - 7, 2, 14, GREY);
  if (ok) { float x = X(v), p[6] = {x, y + 5, x - 9, y - 12, x + 9, y - 12}; outline(cv, p, 3, WHITE, INK, 2); }
}

// ------------------------------------------------------------------ the moving tape. y 240 is always the live value
static void tape(Canvas& cv, Kind k, const Scale& S, const Zone* z, int nz, bool ok, float v, Side s, const float* target, uint16_t tcol, const float* lag) {
  auto hbox = [&](float xa, float xb, float y, float h, uint16_t c) {      // a level line, cut at the rim
    float e = rim(y); if (xa < e) xa = e;
    if (xb > xa) rect(cv, s.m ? 480 - xb : xa, y - h / 2, xb - xa, h, c);
  };
  const float HE = 193.7f;                                                 // half the height of the tape edge inside the circle
  if (!ok) {
    lens(cv, C - R, EDGE, 0, 480, gfx_solid(SLAB_0), s.m); rect(cv, s.X(EDGE - 1) - 1, C - HE, 2, 2 * HE, DIM);
    gfx_seg(cv, s.X(34), 168.6f, s.X(EDGE - 2), 330, 3, GREY); gfx_seg(cv, s.X(34), 311.4f, s.X(EDGE - 2), 150, 3, GREY); return;
  }
  if (v < S.lo) v = S.lo;
  if (v > S.hi) v = S.hi;                                                  // past the end the scale stops, the number goes on
  auto Y = [&](float q) { return C - (q - v) * S.k; };
  float top = Y(S.hi), bot = Y(S.lo); lens(cv, C - R, EDGE, top, bot, gfx_solid(SLAB), s.m);
  int n0 = (int)ceilf((v - 196 / S.k) / S.mi), n1 = (int)floorf((v + 196 / S.k) / S.mi), a = (int)lroundf(S.lo / S.mi), b = (int)lroundf(S.hi / S.mi); if (n0 < a) n0 = a;
  if (n1 > b) n1 = b;
  for (int big = 0; big < 2; big++) {                                      // small ticks, then large ones: two paths
    float h = big ? 1.5f : 1, x0 = EDGE - (big ? 22 : 11); gfx_begin();
    for (int n = n0; n <= n1; n++) {
      if ((n % S.per == 0) != (big == 1)) continue;
      float y = Y(n * S.mi), e = rim(y), xa = e > x0 ? e : x0; if (xa >= EDGE) continue;
      float l = s.m ? 480 - EDGE : xa, r = s.m ? 480 - xa : EDGE; gfx_move(l, y - h); gfx_to(r, y - h); gfx_to(r, y + h); gfx_to(l, y + h); gfx_close();
    }
    gfx_fill(cv, gfx_solid(big ? WHITE : GREY));
  }
  bool lo_shown = false, hi_shown = false;
  for (int n = n0; n <= n1; n++) {
    if (n % S.per) continue;
    float q = n * S.mi, y = Y(q); char t[24]; long i = lroundf(q); if (k == K_RAIL && i) snprintf(t, sizeof t, "%ldK", i / 1000); else snprintf(t, sizeof t, "%ld", i);
    float far = EDGE - 30 - W(FD_30, t) - C, d = fabsf(y - C) + 12; if (far * far + d * d >= (R - 5) * (R - 5)) continue;   // only whole labels
    if (n == a) lo_shown = true;
    if (n == b) hi_shown = true;
    T(cv, s.X(EDGE - 30), y + 11, t, FD_30, WHITE, s.m ? AL_LEFT : AL_RIGHT);
  }
  float ya = top > C - HE ? top : C - HE, yb = bot < C + HE ? bot : C + HE; rect(cv, s.X(EDGE) - 1, ya, 2, yb - ya, WHITE);
  for (int e = 0; e < 2; e++) {                                            // the scale really ends here
    float y = e ? bot : top; if (y < C - 205 || y > C + 205) continue;
    if (e ? lo_shown : hi_shown) { hbox(0, EDGE - 38 - W(FD_30, e ? S.lo_s : S.hi_s), y, 3, WHITE); hbox(EDGE - 22, EDGE + BAND + 1, y, 3, WHITE); }
    else hbox(0, EDGE + BAND + 1, y, 3, WHITE);
  }
  float bx = s.m ? 480 - EDGE - 1 - BAND : EDGE + 1, x0 = EDGE + 1, x1 = EDGE + 1 + BAND;
  for (int i = 0; i < nz; i++) if (z[i].b > z[i].a) lens(cv, x0, x1, Y(z[i].b), Y(z[i].a), z[i].pole ? stripes(bx, BAND, AMBER, 18, Y(0)) : gfx_solid(AMBER), s.m);
  if (lag) { float y = Y(*lag); lens(cv, x0, x1, y < C ? y : C, y < C ? C : y, stripes(bx, BAND, AMBER, 18), s.m); }   // commanded to actual
  if (target) {                                                            // the marker parks at the end of the window when it is out of range
    float y = Y(*target), x = s.X(EDGE + 1); int m = s.m ? -1 : 1;
    if (y >= 74 && y <= 406) bug(cv, x, y, m, tcol);
    else { bool up = y < 74; float e = up ? 78 : 402, p[6] = {x, e, x + m * 24, e, x + m * 12, e - (up ? 20 : -20)}; outline(cv, p, 3, INK, tcol, 3); }
  }
}

struct Size { const Font* f; float px; };
static const Size NUMS[] = {{&FD_N124, 124}, {&FD_N90, 90}, {&FD_N56, 56}};
static void pointer_box(Canvas& cv, const char* txt, State st, bool rail, Side s, bool lit) {
  const float y0 = 177, y1 = 303, l = BOX0, r = BOX1, xm = s.X((l + r) / 2 + 1);
  float p[14] = {s.X(l), y0, s.X(r), y0, s.X(r), y1, s.X(l), y1, s.X(l), C + 17, s.X(l - 21), C, s.X(l), C - 17};
  uint16_t ink = st == WARN ? AMBER : WHITE;
  if (st == NODATA) { outline(cv, p, 7, INK, DIM, 3); for (int k = -1; k <= 1; k++) rect(cv, xm + k * 52 - 18, C - 5, 36, 10, GREY); return; }
  if (st == ALARM) {                                                       // solid slab to the bezel between two striped bars
    float x = s.m ? 0 : l, w = 480 - l, q = 480 - l; uint16_t pc = lit ? AMBER : AMBER_D; bool o = !s.m;   // the round side is opposite the tape
    lens(cv, C - R, q, 122, 166, stripes(x, w, pc, 28), o); lens(cv, C - R, q, y1 + 2, y1 + 14, stripes(x, w, pc, 28), o);
    lens(cv, C - R, q, y0 - 5, y1 - 3, gfx_solid(AMBER), o); if (!lit) lens(cv, C - R, q - 7, y0 + 2, y1 - 10, gfx_solid(INK), o, R - 7);
    float t[6] = {s.X(l + 1), C - 24, s.X(l - 23), C, s.X(l + 1), C + 24}; gfx_poly(cv, t, 3, gfx_solid(AMBER)); ink = lit ? INK : AMBER;
  } else if (st == MUTED) {                                                // the same stripes, thin and dim
    gfx_poly(cv, p, 7, stripes(s.m ? 480 - r : l - 24, r - l + 24, AMBER_D, 18)); rect(cv, s.m ? 480 - r + 8 : l + 8, y0 + 8, r - l - 16, y1 - y0 - 16, INK);
  } else outline(cv, p, 7, INK, ink, st == WARN ? 7 : 3);
  int i = rail ? 1 : 0; while (i < 2 && W(*NUMS[i].f, txt, TX_MONO) > 238) i++;
  T(cv, xm, C + NUMS[i].px * CAPH / 2, txt, *NUMS[i].f, ink, AL_CENTER, TX_MONO);
}

// ------------------------------------------------------------------ the main page of every value
static void main_page(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Scale& S = SC[k]; Side s{k == K_BRAKE}; int A = s.m ? AL_RIGHT : AL_LEFT, E_ = s.m ? AL_LEFT : AL_RIGHT, m = s.m ? -1 : 1;
  bool ok = good(p, S.v), muted = p.flags & F_MUTED, lit = ui_blink(L); float v = ok ? p.val[S.v] : 0;
  const char* word; State st = level(k, p, &word); if (!ok) { st = NODATA; word = nullptr; }
  bool own = st == ALARM || st == MUTED, g2 = k == K_BOOST || k == K_BRAKE;
  const char* hidden = nullptr;                                            // an alarm on a value that this page does not show
  if (k == K_BOOST && (p.alarms & A_EBP_ALARM)) hidden = "EBP HIGH";
  else if (k == K_BRAKE && (p.alarms & A_BOOST_ALARM)) hidden = "BOOST HIGH";
  else if (k >= K_LOAD) hidden = rail_alarm(p);
  const char* banner = own ? nullptr : hidden;
  Zone z[2]; int nz = zones(k, p, z);

  gfx_clear(cv, INK);
  float tv = 0; bool has = false; uint16_t tc = CYAN;                      // the target marker
  if (k == K_EGT) { tv = p.peak[V_EGT]; has = tv > -1e7f && tv < 1e7f; tc = WHITE; }
  else if (k == K_RAIL || k == K_LOAD) { int i = k == K_RAIL ? V_FRP_CMD : V_PEDAL; tv = p.val[i]; has = good(p, i); }
  bool lag = k == K_RAIL && own && (p.alarms & A_FRP_MM) && !(p.alarms & A_FRP_LOW) && has;
  float tt = S.lo + (S.hi - S.lo) * ui_frac(tv, S.lo, S.hi);
  tape(cv, k, S, z, nz, ok, v, s, has ? &tt : nullptr, tc, lag ? &tt : nullptr);
  char b[20]; num(b, sizeof b, v, S.dec, k == K_RAIL); pointer_box(cv, b, st, k == K_RAIL, s, lit);

  float l = s.X(BOX0), e = s.X(424), e2 = s.X(400);                        // e2: the lower row, where the glass is narrower
  if (s.m) { float w = W(FD_38, S.title) + 24; frame(cv, l - w + 1.5f, 64, w - 3, 45, 3, WHITE); T(cv, l - 12, 100, S.title, FD_38, WHITE, AL_RIGHT); }
  else T(cv, l, 104, S.title, *S.tf, WHITE);
  if (const char* t = test_word(p)) {                                      // moves in a little where the selection ring would cut it
    bool in = ui_selected(p, L) && (p.flags & F_SWEEP); tag(cv, s.X(in ? 157 : 172), s.m ? 32 : 33, t, S_TEST, A, true, s.m ? 29 : 32);
  }

  // annunciator line
  const float y = 117; bool mute_low = false;
  if (banner) {
    if (muted) { tag(cv, l, y, banner, S_WARN, A); mute_low = true; }
    else alarm_bar(cv, s.m ? 480 - 424 : BOX0, s.m ? 480 - BOX0 : 424, y - 2, banner, 42, FD_32, 32, lit);
  } else if (st == ALARM) {                                                // the word sits in the upper stripes
    float w = W(FD_38, word) + 28, xm = l + m * (w / 2 + 34);
    if (lit) rect(cv, xm - w / 2, 122, w, 44, AMBER); else frame(cv, xm - w / 2 + 1.5f, 123.5f, w - 3, 41, 3, AMBER);
    T(cv, xm, 157, word, FD_38, lit ? INK : AMBER, AL_CENTER);
  } else if (st == MUTED) { float w = tag(cv, l, y, k == K_RAIL ? word + 5 : word, S_WARN, A); tag(cv, l + m * (w + 6), y, "MUTED", S_MUTE, A, false, 38, true); }
  else if (st == WARN) tag(cv, l, y, word, S_WARN, A);
  else if (L.role > 1 && !(p.flags & F_CAN_OK)) tag(cv, l, y, "NO CAN", S_MUTE, A);
  else if (k == K_EGT && !(p.flags & F_EGT_PROBE)) tag(cv, l, y, "CHECK PROBE", S_MUTE, A);
  else if (st == NODATA) tag(cv, l, y, "NO DATA", S_OFF, A);

  // the line under the box: unit, then the second number
  const float y2 = 350; const char *name = nullptr, *tail = ""; char t[16] = "--"; bool sub = false, unit = true;
  switch (k) {
    case K_EGT: name = "PEAK"; sub = ok && has; if (has) num(t, sizeof t, tv, 0); break;
    case K_BOOST: name = "EBP"; if (!(p.flags & F_EBP_SUPPORTED)) snprintf(t, sizeof t, "N/A"); else if (good(p, V_EBP)) num(t, sizeof t, p.val[V_EBP], 0); break;
    case K_BRAKE: if (hidden) { name = "BOOST"; if (good(p, V_BOOST)) num(t, sizeof t, p.val[V_BOOST], 0); } else { name = ""; tail = " HP"; if (good(p, V_BRAKE_HP)) num(t, sizeof t, p.val[V_BRAKE_HP], 0); } break;
    case K_RAIL: name = "CMD"; sub = ok && has; if (has) num(t, sizeof t, tv, 0, true); else snprintf(t, sizeof t, "N/A"); break;
    case K_LOAD: name = "PEDAL"; sub = ok && has; if (has) { num(t, sizeof t, tv, 0); strcat(t, "%"); } break;
    default: break;
  }
  if (name) {
    bool box = g2 && hidden && own, cy = k == K_RAIL || k == K_LOAD;       // both values in alarm: the other one gets a box of its own
    if (box) tail = " HIGH";
    float wl = name[0] ? W(FD_28, name) + 8 : 0, wn = W(FD_36, t), wu = W(FD_28, tail), x = s.m ? e : e - wl - wn - wu;
    uint16_t c1 = cy ? CYAN : GREY, c2 = cy ? CYAN : WHITE, c3 = GREY; if (g2 && hidden) c1 = c2 = c3 = AMBER;
    if (box) {
      if (!s.m) x -= 10; else x += 10;
      float w = wl + wn + wu + 20; if (!muted && lit) { rect(cv, x - 10, 321, w, 38, AMBER); c1 = c2 = c3 = INK; } else frame(cv, x - 8.5f, 322.5f, w - 3, 35, 3, AMBER);
      unit = !s.m;
    }
    if (sub) bug(cv, x - 24, y2 - 12, 1, tc, 0.62f, 2.5f);
    if (wl) T(cv, x, y2, name, FD_28, c1);
    T(cv, x + wl, y2, t, FD_36, c2); if (wu) T(cv, x + wl + wn, y2, tail, FD_28, c3);
  }
  if (banner && word) tag(cv, g2 ? l : e, 322, word, S_WARN, g2 ? A : E_, true, 31);   // own warning below another alarm. Gauge 2 has no room for the unit then
  if (unit && !(banner && word && g2)) T(cv, l, y2, S.unit, FD_30, GREY, A);

  // the lower row: message, muted, or how far behind
  if (ui_toast(L)) tag(cv, e2, 356, L.toast, S_MSG, E_, true, 29);
  else if (mute_low) tag(cv, e2, 356, "MUTED", S_MUTE, E_, true, 30, true);
  else if (k == K_RAIL && has && ok && (own || fabsf(v - tv) >= 1000)) {
    char u[28]; num(t, sizeof t, v - tv, 0, true); snprintf(u, sizeof u, "DIFF %s%s", v - tv >= 0 ? "+" : "", t); T(cv, e2, 380, u, FD_30, AMBER, E_);
  }
  overview(cv, s.m ? 104 : 172, s.m ? 308 : 376, 401, S, z, nz, ok, v);
  if (L.role == 3) pips(cv, 260, 435, p.util_page);
  ring(cv, p, L);
}

// ------------------------------------------------------------------ pitch and roll
// The ladder turns with the truck, so its digits are outlines (TeX Gyre Heros Condensed Bold, 28 px, in 1/10 px) and not bitmaps.
static const int16_t DG_XY[][2] = {
 {118,-133},{110,-165},{93,-189},{65,-199},{40,-193},{22,-175},{11,-143},{7,-96},{11,-51},{21,-20},{39,-1},{64,5},{89,-1},{106,-19},{117,-51},
 {120,-97},{86,-63},{82,-42},{75,-30},{64,-26},{53,-30},{46,-41},{42,-62},{40,-94},{41,-129},{45,-152},{53,-164},{64,-167},{75,-164},{82,-152},
 {86,-130},{87,-97},{87,0},{87,-199},{60,-199},{57,-184},{49,-173},{37,-167},{20,-164},{16,-164},{16,-137},{55,-137},{55,0},{117,0},{117,-34},
 {46,-34},{49,-40},{53,-45},{60,-51},{71,-61},{84,-72},{91,-79},{95,-82},{98,-85},{106,-96},{112,-109},{116,-122},{117,-136},{113,-162},{102,-181},
 {84,-194},{61,-199},{39,-195},{22,-182},{12,-160},{8,-129},{39,-129},{40,-146},{44,-157},{52,-164},{62,-166},{71,-164},{79,-158},{83,-149},{85,-137},
 {83,-126},{79,-115},{71,-105},{59,-93},{33,-68},{17,-48},{9,-26},{6,0},{117,-75},{112,-88},{104,-98},{94,-105},{102,-112},{109,-121},{112,-132},
 {113,-144},{110,-167},{99,-184},{83,-195},{62,-199},{40,-195},{24,-183},{13,-163},{9,-135},{39,-135},{40,-149},{44,-159},{51,-165},{61,-167},
 {69,-166},{76,-160},{80,-152},{81,-141},{80,-130},{75,-121},{66,-117},{54,-115},{49,-115},{49,-87},{66,-85},{77,-80},{83,-71},{85,-58},{84,-45},
 {79,-35},{71,-28},{61,-26},{51,-28},{44,-35},{40,-45},{38,-59},{38,-61},{6,-61},{11,-31},{22,-10},{39,2},{62,5},{85,1},{103,-12},{114,-33},{118,-59},
 {121,-44},{121,-74},{102,-74},{102,-199},{66,-199},{6,-78},{6,-44},{71,-44},{71,0},{102,0},{102,-44},{71,-74},{30,-74},{71,-161},{115,-92},
 {104,-112},{89,-126},{68,-130},{61,-130},{54,-128},{47,-124},{40,-119},{46,-162},{112,-162},{112,-195},{22,-195},{11,-86},{40,-85},{44,-91},{49,-95},
 {54,-98},{61,-99},{71,-96},{79,-89},{84,-78},{85,-63},{84,-48},{79,-36},{71,-29},{61,-26},{52,-28},{45,-33},{41,-41},{38,-53},{6,-53},{12,-28},
 {23,-10},{40,2},{60,5},{84,0},{103,-14},{114,-37},{118,-66},{116,-91},{105,-111},{90,-124},{69,-129},{60,-128},{52,-125},{45,-119},{38,-111},
 {41,-137},{46,-155},{54,-164},{66,-167},{73,-166},{78,-163},{82,-157},{84,-148},{116,-148},{110,-172},{100,-187},{85,-196},{66,-199},{41,-193},
 {23,-174},{11,-142},{7,-95},{11,-51},{21,-20},{39,-1},{65,5},{87,0},{104,-14},{115,-37},{119,-66},{86,-48},{81,-36},{74,-29},{64,-26},{54,-29},
 {46,-36},{41,-48},{39,-63},{41,-77},{46,-88},{53,-95},{64,-97},{73,-95},{81,-88},{85,-77},{87,-63},{121,-195},{6,-195},{6,-161},{87,-161},{64,-124},
 {46,-84},{34,-43},{29,0},{62,0},{67,-45},{79,-88},{97,-128},{121,-165},{119,-75},{115,-87},{107,-98},{96,-107},{105,-114},{110,-123},{114,-134},
 {115,-146},{111,-168},{101,-184},{84,-195},{64,-199},{43,-195},{26,-184},{16,-167},{12,-144},{13,-132},{17,-122},{23,-113},{32,-106},{21,-97},
 {13,-86},{9,-73},{7,-57},{11,-31},{22,-11},{40,1},{63,5},{87,1},{105,-13},{116,-33},{120,-60},{83,-133},{79,-125},{72,-120},{64,-118},{56,-120},
 {49,-125},{45,-133},{43,-143},{45,-153},{49,-161},{56,-166},{65,-167},{73,-166},{79,-161},{83,-153},{84,-143},{86,-45},{81,-35},{73,-28},{64,-26},
 {54,-28},{47,-35},{42,-45},{40,-58},{42,-71},{47,-80},{54,-86},{64,-88},{73,-86},{81,-80},{86,-70},{87,-58},{116,-143},{105,-174},{87,-193},
 {62,-199},{39,-194},{22,-180},{11,-158},{7,-129},{11,-103},{21,-83},{36,-70},{57,-65},{67,-66},{75,-69},{82,-75},{88,-83},{85,-56},{79,-38},{71,-29},
 {60,-26},{54,-27},{48,-31},{44,-37},{42,-46},{10,-46},{16,-24},{27,-8},{42,2},{60,5},{86,-2},{105,-22},{116,-55},{120,-99},{85,-117},{80,-106},
 {73,-99},{62,-97},{52,-99},{45,-106},{41,-117},{39,-133},{41,-147},{45,-158},{53,-164},{63,-167},{73,-164},{80,-157},{85,-146},{87,-131},
};
static const uint8_t DG_N[] = {16,16,11,40,53,11,3,39,33,16,13,32,16,16,33,16};      // points per contour
static const uint8_t DG_AT[11] = {0,2,3,4,5,7,8,10,11,14,16};   // first contour of each digit
static void digit(int d, float x, float y) {                                // adds one digit to the open path, baseline at x,y
  int c = DG_AT[d], k = 0; for (int i = 0; i < c; i++) k += DG_N[i];
  for (; c < DG_AT[d + 1]; c++) { for (int i = 0; i < DG_N[c]; i++, k++) { float a = x + DG_XY[k][0] * 0.1f, b = y + DG_XY[k][1] * 0.1f; if (i) gfx_to(a, b); else gfx_move(a, b); } gfx_close(); }
}
static void bar(float x0, float x1, float y, float h) { gfx_move(x0, y - h / 2); gfx_to(x1, y - h / 2); gfx_to(x1, y + h / 2); gfx_to(x0, y + h / 2); gfx_close(); }
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const float cx = 240, cy = 200, k = 8.5f, DW = 12.77f; bool ok = L.imu_ok, muted = p.flags & F_MUTED; float pv = ok ? L.pitch : 0, rv = ok ? L.roll : 0;
  if (!(pv > -400 && pv < 400)) pv = 0;
  if (!(rv > -400 && rv < 400)) rv = 0;
  const char *rail = rail_alarm(p), *tw = test_word(p); gfx_clear(cv, INK);
  if (ok) {
    gfx_dot(cv, C, C, R, gfx_solid(HEX(0x0A3253)));                        // sky, then the ground below the horizon
    float a = rv * 0.0174532925f, c = cosf(a), n = sinf(a), d = (cy - C) * c + pv * k, hy = pv * k;   // d = horizon to circle centre
    if (d <= -R) gfx_dot(cv, C, C, R, gfx_solid(HEX(0x2B2118)));
    else if (d < R) {
      float h = acosf(d / R) * 57.29578f; gfx_begin(); gfx_arc_to(C, C, R, 90 + rv - h, 90 + rv + h); gfx_fill(cv, gfx_solid(HEX(0x2B2118)));
      float w = sqrtf(R * R - d * d), mx = C - n * d, my = C + c * d; gfx_seg(cv, mx - c * w, my - n * w, mx + c * w, my + n * w, 4, WHITE);
    }
    gfx_begin(); gfx_xform(cx, cy, rv);
    for (int q = -90; q <= 90; q += 5) {
      float y = hy - q * k; if (!q || y <= -104 || y >= 88) continue;
      float w = q % 10 ? 24 : 46; auto free = [&](float x, float m) { return !rail || (y * c + x * n > -32 + m); };   // nothing behind the alarm bar
      if (free(w, 2) && free(-w, 2)) bar(-w, w, y, 3);
      if (q % 10) continue;
      int t = (q < 0 ? -q : q) / 10; if (free(w + 23, 16)) { digit(t, w + 10, y + 10); digit(0, w + 10 + DW, y + 10); }
      if (free(-w - 23, 16)) { digit(t, -w - 10 - 2 * DW, y + 10); digit(0, -w - 10 - DW, y + 10); }
    }
    gfx_fill(cv, gfx_solid(WHITE));
  } else { gfx_seg(cv, 92, 92, 388, 308, 3, DIM); gfx_seg(cv, 388, 92, 92, 308, 3, DIM); }
  uint16_t fc = ok ? WHITE : DIM;                                          // roll scale: fixed ticks, moving hollow pointer
  static const int8_t RT[10] = {-60, -45, -30, -20, -10, 10, 20, 30, 45, 60};
  for (int d : RT) { bool big = d % 30 == 0; float x, y, u, w; gfx_polar(cx, cy, 162, d - 90, &x, &y); gfx_polar(cx, cy, big ? 180 : 173, d - 90, &u, &w); gfx_seg(cv, x, y, u, w, big ? 4 : 2.5f, fc); }
  { float t[6] = {cx, cy - 162, cx - 10, cy - 178, cx + 10, cy - 178}; gfx_poly(cv, t, 3, gfx_solid(fc)); }
  if (ok) {
    float a = (rv < -62 ? -62 : rv > 62 ? 62 : rv) * 0.0174532925f, c = cosf(a), n = sinf(a), q[6]; static const int16_t P[3][2] = {{0, -158}, {-13, -136}, {13, -136}};
    for (int i = 0; i < 3; i++) { q[2 * i] = cx + P[i][0] * c - P[i][1] * n; q[2 * i + 1] = cy + P[i][0] * n + P[i][1] * c; }
    outline(cv, q, 3, INK, WHITE, 3);
    for (int g = -1; g <= 1; g += 2) {                                     // the truck: fixed
      float t[12] = {cx + g * 160, cy - 7, cx + g * 94, cy - 7, cx + g * 94, cy + 22, cx + g * 108, cy + 22, cx + g * 108, cy + 7, cx + g * 160, cy + 7}; outline(cv, t, 6, AMBER, INK, 2);
    }
    rect(cv, cx - 8, cy - 8, 16, 16, INK); rect(cv, cx - 6, cy - 6, 12, 12, AMBER);
  }
  for (int i = 0; i < 2; i++) {                                            // the number boxes
    float x = i ? 244 : 76, v = i ? rv : pv; frame(cv, x, 304, 160, 84, 3, fc); T(cv, x + 80, 331, i ? "ROLL" : "PITCH", FD_28, GREY, AL_CENTER);
    char u[12], t[16] = "--"; if (ok) { num(u, sizeof u, v, 1); snprintf(t, sizeof t, "%s%s\x7f", u[0] == '-' ? "" : "+", u); }
    T(cv, x + 80, 379, t, W(FD_N56, t) < 146 ? FD_N56 : FD_N48, ok ? WHITE : GREY, AL_CENTER, TX_MONO);
  }
  if (!ok) { float w = W(FD_34, "NO TILT SENSOR") + 22; rect(cv, C - w / 2 - 10, 170, w + 20, 66, INK); frame(cv, C - w / 2 + 1.5f, 181.5f, w - 3, 43, 3, WHITE); T(cv, C, 215.2f, "NO TILT SENSOR", FD_34, WHITE, AL_CENTER); }
  if (rail && muted) {
    float w = tag_w(rail, FD_30), w2 = tag_w("MUTED", FD_30, true), x = C - (w + w2 + 6) / 2;
    rect(cv, x - 4, 120, w + w2 + 14, 46, INK); tag(cv, x, 124, rail, S_WARN); tag(cv, x + w + 6, 124, "MUTED", S_MUTE, AL_LEFT, false, 38, true);
  } else if (rail) alarm_bar(cv, 118, 362, 122, rail, 44, FD_36, 36, ui_blink(L));
  if (tw) tag(cv, C, rail ? 78 : 128, tw, S_TEST, AL_CENTER, true, 32);
  if (ui_toast(L)) tag(cv, C, 393, L.toast, S_MSG, AL_CENTER, true, 31);
  else if (ok) { const char* t = "HOLD = SET LEVEL"; float w = W(FD_28, t); rect(cv, C - w / 2 - 8, 392, w + 16, 30, INK); T(cv, C, 418, t, FD_28, GREY, AL_CENTER); }
  rect(cv, 178, 427, 124, 20, INK); pips(cv, C, 437, UP_TILT); ring(cv, p, L);
}

// ------------------------------------------------------------------ peaks and settings
static void head(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* t, float y) {   // the title, or this gauge's alarm
  uint32_t a = p.alarms; const char* w = nullptr;
  if (L.role == 1) w = a & A_EGT_ALARM ? "EGT HIGH" : nullptr;
  else if (L.role == 2) w = (a & A_BOOST_ALARM) && (a & A_EBP_ALARM) ? "BOTH HIGH" : a & A_BOOST_ALARM ? "BOOST HIGH" : a & A_EBP_ALARM ? "EBP HIGH" : nullptr;
  else w = rail_alarm(p);
  if (w && (p.flags & F_MUTED)) tag(cv, C, y - 32, w, S_MUTE, AL_CENTER, false, 38, true);
  else if (w) alarm_bar(cv, 140, 340, y - 32, w, 40, FD_32, 32, ui_blink(L));
  else T(cv, C, y, t, FD_34, WHITE, AL_CENTER);
}
static void graph(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L, float x0, float y0, float x1, float y1) {   // the last two minutes, newest at the right
  const Scale& S = SC[k]; Zone z[2]; int nz = zones(k, p, z); float xb = x1 - BAND; auto Y = [&](float q) { return y1 - (y1 - y0) * ui_frac(q, S.lo, S.hi); };
  rect(cv, x0, y0, x1 - x0, y1 - y0, PAPER); for (int i = 1; i < 4; i++) rect(cv, x0, y0 + (y1 - y0) * i / 4 - 0.5f, xb - x0, 1, FAINT);
  for (int i = 0; i < nz; i++) {
    float a = Y(z[i].a), b = Y(z[i].b); if (a - b < 0.5f) continue;
    if (!z[i].pole) { rect(cv, xb, b, BAND, a - b, AMBER); rect(cv, x0, a - 1, xb - x0, 2, AMBER); }
    else { pole(cv, xb, b, BAND, a - b, AMBER, 12); gfx_begin(); for (float x = x0; x < xb; x += 14) bar(x, x + 8 < xb ? x + 8 : xb, a, 2); gfx_fill(cv, gfx_solid(AMBER)); }
  }
  int n = L.hist_n > UI_HIST_N ? UI_HIST_N : L.hist_n;
  if (n > 1) {
    static float q[2 * (UI_HIST_N / 2 + 2)]; int c = 0;                     // every second sample is enough here
    for (int back = (n - 1) & ~1; back >= 0; back -= 2) { q[2 * c] = xb - (xb - x0) * back / (UI_HIST_N - 2); q[2 * c + 1] = Y(L.hist[((L.hist_head - 1 - back) % UI_HIST_N + UI_HIST_N) % UI_HIST_N]); c++; }
    gfx_stroke(cv, q, c, 3, WHITE);
  }
  if (n < 3) T(cv, (x0 + xb) / 2, (Y(z[0].a) + y1) / 2 + 10 < y0 + 34 ? y0 + 34 : (Y(z[0].a) + y1) / 2 + 10, "COLLECTING...", FD_28, GREY, AL_CENTER);
  rect(cv, x0 - 1, y0, 2, y1 - y0, WHITE); rect(cv, x1 - 1, y0, 2, y1 - y0, WHITE); rect(cv, x0, y1 - 1, x1 - x0, 2, WHITE); rect(cv, x0, y0 - 0.5f, x1 - x0, 1, FAINT);
  if (good(p, S.v)) { float y = Y(p.val[S.v]), t[6] = {x1 + 3, y, x1 + 19, y - 10, x1 + 19, y + 10}; gfx_poly(cv, t, 3, gfx_solid(WHITE)); }
  T(cv, x0 - 10, y0 + 18, S.hi_s, FD_28, GREY, AL_RIGHT); T(cv, x0 - 10, y1, S.lo_s, FD_28, GREY, AL_RIGHT);
  T(cv, x0, y1 + 28, "-2 MIN", FD_28, GREY); T(cv, x1, y1 + 28, "NOW", FD_28, GREY, AL_RIGHT);
}
struct Row { const char* n; char v[16]; const char* u; };
static void row(Row& r, const char* n, float v, int dec, bool commas, const char* u) { r.n = n; num(r.v, sizeof r.v, v, dec, commas); r.u = u; }
static void rows(Canvas& cv, const Row* r, int n, float y, float step, float x0, float x1, float xu) {
  for (int i = 0; i < n; i++, y += step) {
    T(cv, x0, y, r[i].n, FD_30, GREY); T(cv, xu - 8, y, r[i].v, FD_36, WHITE, AL_RIGHT); T(cv, xu, y, r[i].u, FD_28, GREY);
    if (i) rect(cv, x0, y - step + 9.5f, x1 - x0, 2, FAINT);
  }
}
static void low_test(Canvas& cv, const G3Packet& p) { if (const char* t = test_word(p)) tag(cv, C, 411, t, S_TEST, AL_CENTER, true, 32); }
static void peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  gfx_clear(cv, INK); const float* P = p.peak; const char* hint = "HOLD = RESET PEAKS"; float hy; char t[16];
  if (L.role == 1) {
    head(cv, p, L, "EGT PEAK", 76); num(t, sizeof t, P[V_EGT], 0); float w = W(FD_N92, t) + 36;
    frame(cv, C - w / 2, 88, w, 88, 3, WHITE); T(cv, C, 165, t, FD_N92, WHITE, AL_CENTER, TX_MONO);
    bug(cv, C - w / 2 - 30, 132, 1, WHITE, 0.8f); T(cv, C + w / 2 + 10, 165, DEG_F, FD_30, GREY);
    graph(cv, K_EGT, p, L, 116, 192, 380, 286);
    if (good(p, V_EGT)) num(t, sizeof t, p.val[V_EGT], 0); else snprintf(t, sizeof t, "--");
    float a = W(FD_28, "NOW") + 8, b = W(FD_36, t) + 6, x = C - (a + b + W(FD_28, DEG_F)) / 2; T(cv, x, 356, "NOW", FD_28, GREY); T(cv, x + a, 356, t, FD_36, WHITE); T(cv, x + a + b, 356, DEG_F, FD_28, GREY);
    hint = "HOLD = RESET PEAK"; hy = 396;
  } else if (L.role == 2) {
    head(cv, p, L, "PEAKS", 72); Row r[3]; row(r[0], "BOOST", P[V_BOOST], 1, false, "PSI"); row(r[1], "EBP", P[V_EBP], 1, false, "PSI"); row(r[2], "BRAKE", P[V_BRAKE_HP], 0, false, "HP");
    if (!(p.flags & F_EBP_SUPPORTED)) snprintf(r[1].v, sizeof r[1].v, "N/A");
    rows(cv, r, 3, 114, 41, 108, 376, 330); graph(cv, K_BOOST, p, L, 116, 216, 380, 306); hy = 376;
  } else {
    head(cv, p, L, "PEAKS", 80); Row r[5]; row(r[0], "RAIL", P[V_FRP_ACT], 0, true, "PSI"); row(r[1], "RAIL CMD", P[V_FRP_CMD], 0, true, "PSI"); row(r[2], "ENGINE LOAD", P[V_LOAD], 0, false, "%");
    row(r[3], "INTAKE AIR", P[V_IAT], 0, false, DEG_F); row(r[4], "BATTERY MIN", P[V_BATT], 1, false, "V"); rows(cv, r, 5, 138, 48, 60, 420, 372); hy = 388;
  }
  if (ui_toast(L)) tag(cv, C, hy - 26, L.toast, S_MSG, AL_CENTER, true, 32); else T(cv, C, hy, hint, FD_28, GREY, AL_CENTER);
  low_test(cv, p); ring(cv, p, L);
}
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int n = g3_settings_count(L.role), i = ui_setting_sel(p, L.role), top = i - 1 > n - 3 ? n - 3 : i - 1; if (top < 0) top = 0;
  const float x0 = 48, x1 = 420, y0 = 128, st = 58; bool ed = false, look = false;
  gfx_clear(cv, INK); head(cv, p, L, "SETTINGS", 78); T(cv, C, 110, L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXH BRAKE" : "UTILITY", FD_28, GREY, AL_CENTER);
  for (int k = 0; k < 3 && top + k < n; k++) {
    UiSetting s = ui_setting(p, L.role, top + k); float y = y0 + k * st, b = y + 36; bool e = s.editing; if (s.selected) { ed = e; look = s.is_look; }
    uint16_t cn = e ? INK : s.selected ? WHITE : GREY;
    if (e) rect(cv, x0, y, x1 - x0, 52, CYAN); else if (s.selected) gfx_rbox_line(cv, x0 + 2, y + 2, x1 - x0 - 4, 48, 0, 4, CYAN);
    else if (k < 2 && top + k + 1 < n && top + k + 1 != i) rect(cv, x0 + 14, y + 53, x1 - x0 - 28, 2, FAINT);
    float xv = x1 - 14 - (s.unit[0] ? W(FD_28, s.unit) + 8 : 0);           // a LOOK has a name as its value and no unit
    T(cv, x0 + 14, b, s.name, FD_30, cn); T(cv, x1 - 14, b, s.unit, FD_28, cn, AL_RIGHT); T(cv, xv, b, s.value, FD_36, cn, AL_RIGHT);
    if (e) { float v = xv - W(FD_36, s.value) - 16, u[6] = {v - 8, y + 23, v + 8, y + 23, v, y + 11}, d[6] = {v - 8, y + 30, v + 8, y + 30, v, y + 42}; gfx_poly(cv, u, 3, gfx_solid(INK)); gfx_poly(cv, d, 3, gfx_solid(INK)); }
  }
  if (n > 3) { float h = 3 * st - 12; rect(cv, 427, y0 + 6, 4, h, FAINT); rect(cv, 425, y0 + 6 + h * i / n, 8, h / n, WHITE); }   // place in the list
  const char *a = ed ? "TURN = ADJUST" : "TURN = SCROLL", *b = ed ? "CLICK = SAVE" : "CLICK = EDIT"; float w = W(FD_28, a) + 26 + W(FD_28, b);
  T(cv, C - w / 2, 336, a, FD_28, WHITE); T(cv, C + w / 2, 336, b, FD_28, WHITE, AL_RIGHT);
  if (ui_toast(L)) tag(cv, C, 348, L.toast, S_MSG, AL_CENTER, true, 32);
  else if (ed) T(cv, C, 374, "HOLD = CANCEL", FD_28, GREY, AL_CENTER);
  else if (!look) { T(cv, C, 374, "STARTING VALUES,", FD_28, GREY, AL_CENTER); T(cv, C, 406, "NOT SPECS", FD_28, GREY, AL_CENTER); }
  low_test(cv, p); ring(cv, p, L);
}

static void no_signal(Canvas& cv, const UiLocal& L) {
  gfx_clear(cv, INK); const float d = R * 0.70710678f; gfx_seg(cv, C - d, C - d, C + d, C + d, 3, FAINT); gfx_seg(cv, C + d, C - d, C - d, C + d, 3, FAINT);
  char g[12]; snprintf(g, sizeof g, "GAUGE %d", L.role); const char* sub = L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXH BRAKE" : "UTILITY";
  float w = fmaxf(W(FD_30, g), W(FD_30, sub)) + 28; rect(cv, C - w / 2, 88, w, 78, INK); T(cv, C, 120, g, FD_30, GREY, AL_CENTER); T(cv, C, 154, sub, FD_30, GREY, AL_CENTER);
  w = W(FD_66, "NO SIGNAL") + 40; frame(cv, C - w / 2, 182, w, 84, 4, WHITE); T(cv, C, 248, "NO SIGNAL", FD_66, WHITE, AL_CENTER);
  const char* a = "NO DATA FROM HUB FOR 1 S"; w = W(FD_28, a) + 16; rect(cv, C - w / 2, 282, w, 78, INK); T(cv, C, 312, a, FD_28, WHITE, AL_CENTER); T(cv, C, 346, "CHECK HUB POWER", FD_28, WHITE, AL_CENTER);
  rect(cv, 232, 396, 16, 16, WHITE); if (!ui_blink(L, 1000)) rect(cv, 235, 399, 10, 10, INK);   // a sign of life
}

void look_flight_deck(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (!L.link_ok) { no_signal(cv, L); return; }
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (p.page[g] == PAGE_SETTINGS) { settings(cv, p, L); return; }
  if (p.page[g] == PAGE_PEAK) { peaks(cv, p, L); return; }
  if (g == 0) main_page(cv, K_EGT, p, L);
  else if (g == 1) main_page(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else main_page(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
