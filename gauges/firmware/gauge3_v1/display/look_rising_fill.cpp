// look_rising_fill.cpp - RISING FILL: the round screen is a tank. Level = value.
//   quiet   : the tank fills with blue, violet, then pink. Each step is lighter than the last. Smooth surface
//   warning : brown liquid, small teeth on the surface, one word in an amber pill
//   alarm   : bright yellow liquid under a white sky, large teeth, all print black. In the dark half of the blink the
//             same drawing is yellow print on a nearly black tank: nothing moves
//   muted   : the liquid is only stripes, no teeth, an outlined pill with a crossed-out speaker. Does not blink
//   no data : slanted hatching, no level
// Exhaust brake: teal, and it presses DOWN from the top as a wedge.
// Selected  : closed white ring at the very edge. Nothing else uses that ring.
// How it is drawn: words are collected first, as boxes. Lines, teeth and the surface then stop short of every box.
#include "looks.h"
#include "fonts_rising_fill.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HEX(h) RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)
#define BLACK 0x0000
#define WHITE 0xFFFF
#define INK    HEX(0x0B0814)
#define SOFT   HEX(0xCBC6EA)
#define LAV    HEX(0xE6E1FF)
#define AMBER  HEX(0xFFC02E)
#define LINE_W HEX(0xE0A526)     // warning limit on black
#define LINE_L HEX(0xFFD980)     // warning limit under the surface
#define HATCH  HEX(0x262238)
#define CAPH 0.698f              // Poppins: capital height / size
#define MINUS "\x80"
#define DEG_F "\x7f" "F"

static const float Y0 = 412, Y1 = 60;            // level of "empty" and "full"
struct Tone { uint16_t deep, top, edge, num; };  // liquid at the bottom, at the surface, the surface line, the number under it
static const Tone RAMP[3] = {{HEX(0x10143F), HEX(0x242E86), HEX(0x8797FF), HEX(0xB4BEFF)}, {HEX(0x1E1148), HEX(0x40238C), HEX(0xB99AFF), HEX(0xD2BEFF)}, {HEX(0x33103F), HEX(0x651E70), HEX(0xFF9CE0), HEX(0xFFC4EC)}};
static const Tone TEAL[3] = {{HEX(0x06343A), HEX(0x03222A), HEX(0x5FE3D6), HEX(0xA5F1E8)}, {HEX(0x0A5257), HEX(0x04303A), HEX(0x6CEBDD), HEX(0xB0F5EC)}, {HEX(0x0E6B6C), HEX(0x063C44), HEX(0x86F7E8), HEX(0xC2FBF3)}};
static const Tone T_WARN = {HEX(0x3A1B00), HEX(0x8C4600), AMBER, HEX(0xFFD980)}, T_MUTE = {BLACK, HEX(0x6A3D08), HEX(0xC9913A), HEX(0xFFD980)};
static const Tone T_ALRM = {HEX(0xFFB200), HEX(0xFFC21F), INK, INK}, T_DARK = {HEX(0x1C1100), HEX(0x2E1C00), HEX(0xFFC21F), HEX(0xFFC21F)};
enum Mode { NORMAL = 0, WARN, ALARM, MUTED, EMPTY };

struct Sized { const Font* f; float size; };
static const Sized B62 = {&RF_62B, 62}, B36 = {&RF_36B, 36}, B32 = {&RF_32B, 32}, B30 = {&RF_30B, 30}, B28 = {&RF_28B, 28}, B26 = {&RF_26B, 26}, B24 = {&RF_24B, 24}, M24 = {&RF_24M, 24};

// ------------------------------------------------------------------ the scene: boxes and words of this frame
struct Box { float x0, y0, x1, y1; uint8_t kind; };
enum { BX_TEXT = 0, BX_NUM, BX_TAG };            // the number and the CMD tag get no plate behind them
enum { IT_TEXT = 0, IT_FILL, IT_LINE, IT_SPEAKER, IT_FLAG };
struct Item { uint8_t kind; uint16_t c, c2; float x, y, w, h; const Font* f; char s[28]; };
static struct Scene {
  Mode mode; bool lit, inv;                      // inv = black print on a bright page
  uint16_t ink, soft, bg;
  Box obs[40]; int nb; Item it[40]; int ni;
} S;

static void start(Mode m, bool lit = false) {
  S.mode = m; S.lit = lit; S.inv = m == ALARM && lit; S.nb = S.ni = 0;
  S.ink = S.inv ? INK : WHITE; S.soft = S.inv ? INK : m == ALARM ? LAV : SOFT; S.bg = S.inv ? WHITE : BLACK;
}
static void box(float x0, float y0, float x1, float y1, uint8_t kind = BX_TEXT) { if (S.nb < 40) S.obs[S.nb++] = {x0, y0, x1, y1, kind}; }
static bool hits(float x0, float y0, float x1, float y1, float pad = 4) {
  for (int i = 0; i < S.nb; i++) { const Box& b = S.obs[i]; if (b.x0 - pad < x1 && x0 < b.x1 + pad && b.y0 - pad < y1 && y0 < b.y1 + pad) return true; }
  return false;
}
static Item* item(uint8_t kind, float x, float y, uint16_t c) {
  static Item spare; Item* i = S.ni < 40 ? &S.it[S.ni++] : &spare; i->kind = kind; i->x = x; i->y = y; i->c = c; i->s[0] = 0; return i;
}
static float width(const Sized& z, const char* s) { return gfx_textf_w(*z.f, s); }
static void swap_minus(char* s) { for (; *s; s++) if (*s == '-') *s = MINUS[0]; }
// Words with a box. Returns the left end.
static float text(float x, float y, const char* s, const Sized& z, uint16_t c, int al = AL_CENTER) {
  float w = width(z, s); x -= al == AL_CENTER ? w * 0.5f : al == AL_RIGHT ? w : 0;
  box(x, y - CAPH * z.size, x + w, y); Item* i = item(IT_TEXT, x, y, c); i->f = z.f; snprintf(i->s, sizeof i->s, "%s", s); return x;
}
static void label_only(float x, float y, const char* s, const Sized& z, uint16_t c) { text(x, y, s, z, c); S.nb--; }   // no box
struct Part { const char* s; const Sized* z; uint16_t c; };
static void run(float y, const Part* p, int n, float gap = 9) {       // several parts on one centred line. Empty parts take no room
  float w = -gap; for (int i = 0; i < n; i++) if (p[i].s[0]) w += width(*p[i].z, p[i].s) + gap;
  float x = 240 - w * 0.5f; for (int i = 0; i < n; i++) if (p[i].s[0]) { text(x, y, p[i].s, *p[i].z, p[i].c, AL_LEFT); x += width(*p[i].z, p[i].s) + gap; }
}
#define RUN(y, ...) do { const Part pp_[] = {__VA_ARGS__}; run(y, pp_, (int)(sizeof pp_ / sizeof pp_[0])); } while (0)
enum { P_SOLID = 0, P_LINE };
static void pill(float y, const char* s, int style, float h = 34, bool speaker = false) {      // y = middle
  float w = width(B24, s), iw = speaker ? 34 : 0, W = w + iw + 30, x = 240 - W * 0.5f;
  uint16_t col = S.inv ? INK : style == P_SOLID ? AMBER : LAV, tc = style == P_LINE ? col : S.inv ? WHITE : INK;
  Item* i = item(style == P_LINE ? IT_LINE : IT_FILL, x, y - h * 0.5f, col); i->w = W; i->h = h; i->c2 = S.bg; box(x, y - h * 0.5f, x + W, y + h * 0.5f);
  if (speaker) item(IT_SPEAKER, x + 14, y, tc);
  i = item(IT_TEXT, x + 15 + iw, y + CAPH * 12, tc); i->f = B24.f; snprintf(i->s, sizeof i->s, "%s", s);
}
static void paint_items(Canvas& cv) {
  for (int k = 0; k < S.ni; k++) {
    const Item& i = S.it[k]; float a = i.x, y = i.y;
    switch (i.kind) {
      case IT_TEXT: gfx_textf(cv, *i.f, a, y, i.s, i.c, AL_LEFT); break;
      case IT_FILL: gfx_rbox(cv, a, y, i.w, i.h, i.h * 0.5f, gfx_solid(i.c)); break;
      case IT_LINE: gfx_rbox(cv, a, y, i.w, i.h, i.h * 0.5f, gfx_solid(i.c)); gfx_rbox(cv, a + 3, y + 3, i.w - 6, i.h - 6, i.h * 0.5f - 3, gfx_solid(i.c2)); break;
      case IT_SPEAKER: {
        const float q[12] = {a, y - 4, a + 6, y - 4, a + 14, y - 11, a + 14, y + 11, a + 6, y + 4, a, y + 4}; gfx_poly(cv, q, 6, gfx_solid(i.c));
        gfx_seg(cv, a + 17.5f, y - 5, a + 26.5f, y + 5, 3, i.c, CAP_ROUND); gfx_seg(cv, a + 26.5f, y - 5, a + 17.5f, y + 5, 3, i.c, CAP_ROUND); break;
      }
      case IT_FLAG: {                                                 // CMD tag: w < 0 points left
        float t = a + i.w, s = i.w > 0 ? 12 : -12; const float q[10] = {a, y - 15, t - s, y - 15, t, y, t - s, y + 15, a, y + 15}; gfx_poly(cv, q, 5, gfx_solid(i.c)); break;
      }
    }
  }
}

// ------------------------------------------------------------------ surfaces
struct Ln { float y, s, t; float at(float x) const { return y - s * fabsf(x - 240) + t * (x - 240); } };   // s = V shape, t = tilted
static Ln flat(float y) { return {y, 0, 0}; }
struct Seg { float a, b; };
// x ranges where the line is inside the circle and clear of every box
template <class F> static int clear_of(const F& at, Seg* out, int max, float x0, float x1, float half, float pad, float R, float minlen) {
  int n = 0; float a = -1, x = x0, p2 = pad + half;
  for (; x <= x1 + 0.01f; x += 2) {
    float y = at(x); bool ok = (x - 240) * (x - 240) + (y - 240) * (y - 240) <= R * R;
    for (int i = 0; ok && i < S.nb; i++) { const Box& b = S.obs[i]; if (x >= b.x0 - pad && x <= b.x1 + pad && y >= b.y0 - p2 && y <= b.y1 + p2) ok = false; }
    if (ok && a < 0) a = x;
    if (!ok && a >= 0) { if (x - 2 - a >= minlen && n < max) out[n++] = {a, x - 2}; a = -1; }
  }
  if (a >= 0 && x1 - a >= minlen && n < max) out[n++] = {a, x1};
  return n;
}
static void strip(const Ln& l, float a, float b, float h) {            // adds one piece of the line to the path, h = half thickness, measured up and down
  bool knee = l.s != 0 && a < 240 && b > 240;
  gfx_move(a, l.at(a) - h); if (knee) gfx_to(240, l.y - h);
  gfx_to(b, l.at(b) - h); gfx_to(b, l.at(b) + h); if (knee) gfx_to(240, l.y + h);
  gfx_to(a, l.at(a) + h); gfx_close();
}
static void level(Canvas& cv, const Ln& l, uint16_t c, float w, bool dashed = false, float pad = 7, float x0 = 6, float x1 = 474, float minlen = 34, float R = 240) {
  Seg g[12]; int n = clear_of([&](float x) { return l.at(x); }, g, 12, x0, x1, w * 0.5f, pad, R, minlen);
  float k = sqrtf(1 + l.s * l.s + l.t * l.t), h = w * 0.5f * k, on = 14 / k, step = 23 / k; gfx_begin();
  for (int i = 0; i < n; i++) {
    if (!dashed) { strip(l, g[i].a, g[i].b, h); continue; }
    for (float x = g[i].a; x < g[i].b; x += step) strip(l, x, x + on < g[i].b ? x + on : g[i].b, h);
  }
  gfx_fill(cv, gfx_solid(c));
}
// Saw edge that stands on the surface: the warning shape
static void teeth(Canvas& cv, const Ln& l, uint16_t c, float up, float w, float h) {
  gfx_begin();
  for (float x = 240 - w * 10; x < 480; x += w) {
    bool ok = true; float xm = x + w * 0.5f, yb = l.at(xm), ym = yb + up * h, lo = ym < yb ? ym : yb, hi = ym < yb ? yb : ym;
    for (float u = x; ok && u <= x + w - 1.9f; u += 2) { float y = l.at(u); if ((u - 240) * (u - 240) + (y - 240) * (y - 240) > 242.f * 242.f) ok = false; }
    if (!ok || hits(x, lo, x + w, hi, 5)) continue;
    gfx_move(x, l.at(x)); gfx_to(xm, ym); gfx_to(x + w, l.at(x + w)); gfx_close();
  }
  gfx_fill(cv, gfx_solid(c));
}
static void hatch_page(Canvas& cv, float y0 = 0) { gfx_box(cv, 0, y0, 480, 480 - y0, gfx_hatch2(HATCH, BLACK, 26, 6, 1, 18)); }
// A plate behind every word in y0..y1, so that stripes do not run into the letters
static void plates(Canvas& cv, uint16_t c, float pad, float y0 = -99, float y1 = 999) {
  for (int i = 0; i < S.nb; i++) {
    const Box& b = S.obs[i]; if (b.kind != BX_TEXT || b.y0 >= y1 || b.y1 <= y0) continue;
    float h = b.y1 - b.y0 + 2 * pad; gfx_rbox(cv, b.x0 - pad, b.y0 - pad, b.x1 - b.x0 + 2 * pad, h, h * 0.5f < 16 ? h * 0.5f : 16, gfx_solid(c));
  }
}
static void no_number(Canvas& cv, float cy) { for (int i = 0; i < 2; i++) gfx_rbox(cv, i ? 254 : 146, cy - 11, 80, 22, 11, gfx_solid(HEX(0x8D86B8))); }
static void dots(Canvas& cv, int cur) {
  float x = 240 - (UP_COUNT * 12 + 14 + (UP_COUNT - 1) * 10) * 0.5f + 6;
  for (int k = 0; k < UP_COUNT; k++) { float w = k == cur ? 26 : 12; gfx_rbox(cv, x, 438, w, 12, 6, gfx_solid(k == cur ? S.ink : S.inv ? HEX(0x7A5600) : HEX(0x8A84B4))); x += w + 10; }
}
static void ring(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (!ui_selected(p, L)) return;
  gfx_sector(cv, 240, 240, S.inv ? 213 : 217, 242, 0, 360, gfx_solid(S.inv ? INK : BLACK));
  gfx_sector(cv, 240, 240, S.inv ? 219 : 222, S.inv ? 230 : 231, 0, 360, gfx_solid(WHITE));
}
// A message is a pool of light in the bottom of the tank
static void toast_text(const G3Packet& p, const UiLocal& L) { text(240, ui_selected(p, L) ? 438 : 442, L.toast, B24, S.inv ? WHITE : INK); }
static void toast_pool(Canvas& cv) { gfx_box(cv, 0, 414, 480, 66, gfx_solid(S.inv ? INK : LAV)); }
// An alarm that the page does not show itself: a white pool with teeth at the edge. Dark half of the blink: only its outline.
static void alarm_pool(Canvas& cv, float y, float h, bool lit, bool below = false) {     // y = straight edge, teeth go h further into the page
  float t = below ? -h : h, far = below ? 480 : 0;
  gfx_begin(); gfx_move(0, far); gfx_to(480, far); for (int i = 0; i <= 40; i++) gfx_to(480 - 12 * i, i & 1 ? y + t : y);
  gfx_fill(cv, gfx_solid(lit ? WHITE : BLACK)); if (lit) return;
  gfx_begin(); for (int i = 0; i <= 40; i++) gfx_to(480 - 12 * i, (i & 1 ? y + t : y) - 3);
  for (int i = 40; i >= 0; i--) gfx_to(480 - 12 * i, (i & 1 ? y + t : y) + 3);
  gfx_fill(cv, gfx_solid(WHITE));
}

// ------------------------------------------------------------------ the giant number
static const struct { const Font* f; int cap; } NUMS[] = {{&RF_N112, 112}, {&RF_N106, 106}, {&RF_N80, 80}, {&RF_N76, 76}};
struct Num { char s[16]; const Font* f; float cap, w, cy; };
static void number(Num& n, float cy, int first, bool boxed = true) {  // largest font that fits
  int i = first; while (i < 3 && gfx_textf_w(*NUMS[i].f, n.s) > 408) i++;
  n.f = NUMS[i].f; n.cap = NUMS[i].cap; n.w = gfx_textf_w(*n.f, n.s); n.cy = cy;
  if (boxed) box(240 - n.w / 2 - 3, cy - n.cap / 2 - 8, 240 + n.w / 2 + 3, cy + n.cap / 2 + 2, BX_NUM);
}
static void put_num(Canvas& cv, const Num& n, uint16_t c, float dx = 0, float dy = 0) { gfx_textf(cv, *n.f, 240 + dx, n.cy + n.cap * 0.5f + dy, n.s, c); }
struct Grad {
  uint16_t c0, c1; float y0, y1;
  Paint paint() const { return gfx_vgrad(c0, (int)y0, c1, (int)y1); }
  uint16_t at(float y) const {                                        // the nearest plain colour: no seam against the dithered gradient
    float t = y1 != y0 ? ui_frac((y - y0) / (y1 - y0), 0, 1) : 0; auto mix = [t](int a, int b) { return (int)(a + (b - a) * t + 0.5f); };
    return (uint16_t)((mix(c0 >> 11, c1 >> 11) << 11) | (mix((c0 >> 5) & 63, (c1 >> 5) & 63) << 5) | mix(c0 & 31, c1 & 31));
  }
};
static void halo(Canvas& cv, const Num& n, uint16_t c, float r = 8) {  // clear gap around the digits
  const float d = r * 0.7071f; static const float X[8] = {1, 1, 0, -1, -1, -1, 0, 1}, Y[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  for (int i = 0; i < 8; i++) put_num(cv, n, c, X[i] * (i & 1 ? d : r), Y[i] * (i & 1 ? d : r));
}
static void halo(Canvas& cv, const Num& n, const Grad& g, const GfxClip* in, float r = 8) {     // the same on a gradient: in bands of 24 rows, and six copies are enough for the faint stripes
  static const float X[6] = {1, 0.5f, -0.5f, -1, -0.5f, 0.5f}, Y[6] = {0, 0.866f, 0.866f, 0, -0.866f, -0.866f};
  static GfxClip k; memset(&k, 0, sizeof k); const GfxClip* old = cv.clip; cv.clip = &k;
  int a = (int)(n.cy - n.cap * 0.5f - r - 3), b = (int)(n.cy + n.cap * 0.5f + r + 4); if (a < 0) a = 0;
  if (b > 480) b = 480;
  for (int y = a; y < b; y += 24) {
    int e = y + 24 < b ? y + 24 : b; bool any = false;
    for (int q = y; q < e; q++) { k.l[q] = in ? in->l[q] : 0; k.r[q] = in ? in->r[q] : 480; any |= k.r[q] > k.l[q]; }
    if (any) { const uint16_t c = g.at((y + e) * 0.5f); for (int i = 0; i < 6; i++) put_num(cv, n, c, X[i] * r, Y[i] * r); }
    for (int q = y; q < e; q++) k.r[q] = k.l[q] = 0;
  }
  cv.clip = old;
}

// ------------------------------------------------------------------ alarms that belong to the page or hide behind it
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static const char* gauge_alarm(const G3Packet& p, int role) {
  if (role == 1) return p.alarms & A_EGT_ALARM ? "EGT HIGH" : nullptr;
  if (role == 2) return p.alarms & A_BOOST_ALARM ? "BOOST HIGH" : p.alarms & A_EBP_ALARM ? "EBP HIGH" : nullptr;
  return rail_alarm(p);
}
static const char* tags(const G3Packet& p, bool live) {
  bool can = (p.flags & F_CAN_OK) || !live;
  if (p.flags & F_SWEEP) return can ? "TEST SWEEP" : "TEST / NO CAN";
  if (p.flags & F_TEST_MODE) return can ? "TEST" : "TEST / NO CAN";
  return can ? "" : "NO CAN";
}

// ------------------------------------------------------------------ the main page of every value
enum Kind { K_EGT, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT };
struct Scale { int v, v2; const char *name, *unit, *lo_s, *hi_s; float lo, hi; int dec; };
static const Scale SC[] = {
  {V_EGT, -1, "EGT", DEG_F, "0", "2000", 0, 2000, 0},
  {V_BOOST, -1, "BOOST", "PSI", "0", "40", 0, 40, 1},
  {V_EBP, -1, "EXH BRAKE", "PSI", "0", "80", 0, 80, 1},
  {V_FRP_ACT, V_FRP_CMD, "RAIL", "PSI", "0", "30,000", 0, 30000, 0},
  {V_LOAD, V_PEDAL, "ENGINE LOAD", "%", "0", "100", 0, 100, 0},
  {V_IAT, -1, "INTAKE AIR", DEG_F, "0", "250", 0, 250, 0},
  {V_BATT, -1, "BATTERY", "VOLTS", "10", "16", 10, 16, 1},
};
#define RAIL_ZONE 27000.f                            // high zone, a reference and not a limit that the driver sets
struct Limits { bool w, a; float vw, va; };
static Limits limits(Kind k, const G3Packet& p) {    // from the driver's own settings
  const float* s = p.set_val; Limits l = {false, false, 0, 0};
  auto two = [&](int w, int a) { l = {s[w] < s[a], true, s[w], s[a]}; };      // warning set above the alarm: only the alarm line is left
  if (k == K_EGT) two(S_EGT_WARN, S_EGT_ALARM); else if (k == K_BOOST) two(S_BOOST_WARN, S_BOOST_ALARM); else if (k == K_BRAKE) two(S_EBP_WARN, S_EBP_ALARM);
  else if (k == K_RAIL) { l.a = true; l.va = RAIL_ZONE; }
  else if (k == K_IAT) { l.w = true; l.vw = s[S_IAT_WARN]; }
  else if (k == K_BATT) { l.w = true; l.vw = s[S_BATT_LOW]; }
  return l;
}
static Mode status(Kind k, const G3Packet& p, const char** word) {
  uint32_t a = p.alarms; bool mu = p.flags & F_MUTED; *word = "";
  auto two = [&](uint32_t al, uint32_t wa) { if (a & al) { *word = mu ? "HIGH MUTED" : "HIGH"; return mu ? MUTED : ALARM; } if (a & wa) { *word = "WARN"; return WARN; } return NORMAL; };
  if (k == K_EGT) return two(A_EGT_ALARM, A_EGT_WARN);
  if (k == K_BOOST) return two(A_BOOST_ALARM, A_BOOST_WARN);
  if (k == K_BRAKE) return two(A_EBP_ALARM, A_EBP_WARN);
  if (k == K_RAIL && (a & (A_FRP_LOW | A_FRP_MM))) { bool low = a & A_FRP_LOW; *word = mu ? (low ? "LOW MUTED" : "LAG MUTED") : low ? "RAIL LOW" : "RAIL LAG"; return mu ? MUTED : ALARM; }
  if (k == K_IAT && (a & A_IAT_WARN)) { *word = "HOT"; return WARN; }
  if (k == K_BATT && (a & A_BATT_LOW)) { *word = "LOW"; return WARN; }
  return NORMAL;
}
static float rim(float y, float inset = 210, float h = 9) { float d = fabsf(y - 240) + h, q = inset * inset - d * d; return q > 0 ? sqrtf(q) : 0; }

static void tank(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Scale& Q = SC[k]; float v = p.val[Q.v]; bool ok = ui_valid(p, Q.v) && v > -1e6f && v < 1e6f, down = k == K_BRAKE, toast = ui_toast(L), sel = ui_selected(p, L);
  const char* word; Mode mode = status(k, p, &word);
  if (!ok) { mode = EMPTY; word = k == K_EGT ? (p.flags & F_EGT_PROBE ? "NO DATA" : "PROBE?") : p.flags & F_CAN_OK ? "NO DATA" : "NO CAN DATA"; }
  bool lit = ui_blink(L), alarm = mode == ALARM, muted = mode == MUTED, silent = p.flags & F_MUTED; start(mode, lit);
  const Limits lim = limits(k, p); char t[24], u[32];

  // an alarm on a value that this page does not show: a white pool, or a second pill when the page has its own alarm
  const char* hid = k == K_BOOST && (p.alarms & A_EBP_ALARM) ? "EBP HIGH" : down && (p.alarms & A_BOOST_ALARM) ? "BOOST HIGH" : k >= K_LOAD ? rail_alarm(p) : nullptr;
  bool row_pill = hid && k < K_LOAD && (alarm || silent), pool = hid && !silent && !alarm, pool_up = pool && !down, pool_dn = pool && down && !toast, tick0 = false;

  // level -> y. All rise from the bottom; the brake presses down as a wedge
  auto Y = [&](float x) { float q = ui_frac(x, Q.lo, Q.hi); return down ? Y1 + (Y0 - Y1) * q : Y0 - (Y0 - Y1) * q; };
  const float slope = down ? 0.2f : 0; auto ln = [&](float y) { return Ln{y, slope, 0}; };
  const float ys = Y(v); const Ln yf = ln(ys);
  Tone C = mode == WARN ? T_WARN : muted ? T_MUTE : alarm ? (lit ? T_ALRM : T_DARK) : RAMP[0];
  if (mode == NORMAL) {
    int i; if (k == K_BATT) i = v < lim.vw + 1 ? 1 : 0;
    else { float w = lim.w ? lim.vw : lim.a && k != K_RAIL ? lim.va : Q.hi, q = ui_frac(w, Q.lo, Q.hi); q = ui_frac(v, Q.lo, Q.hi) / (q > 0.01f ? q : 1); i = q < 0.45f ? 0 : q < 0.8f ? 1 : 2; }
    C = (down ? TEAL : RAMP)[i];
  }
  // words
  RUN(down ? 96 : 140, {Q.name, k == K_LOAD ? &B28 : &B30, S.ink}, {Q.unit, &M24, S.soft});
  const char* tag = tags(p, ok);
  if (pool_up) { text(240, 46, tag[0] ? tag : Q.hi_s, tag[0] ? B24 : M24, lit ? INK : WHITE); snprintf(u, sizeof u, "%s!", hid); label_only(240, 86, u, B36, lit ? INK : WHITE); box(0, 60, 480, 112); tag = ""; }
  else text(240, down ? 46 : 50, down ? Q.lo_s : Q.hi_s, M24, S.soft);
  if (pool_dn) { snprintf(u, sizeof u, "%s!", hid); label_only(240, 428, u, B36, lit ? INK : WHITE); text(240, 460, tag[0] ? tag : Q.hi_s, tag[0] ? B24 : M24, lit ? INK : WHITE); box(0, 384, 480, 480); tag = ""; }
  else if (down && !toast) text(240, 440, Q.hi_s, M24, S.soft);
  // rows under the number
  const float cy = down ? 184 : k == K_RAIL ? 270 : 267; float mark = 0, cmd = 0; const char* mt = nullptr;
  float py = down ? 280 : 355, ry = down ? (word[0] ? 330 : 288) : word[0] || k == K_RAIL ? 400 : 362;
  if (Q.v2 >= 0 && ui_valid(p, Q.v2)) { cmd = p.val[Q.v2]; mark = Y(cmd); mt = k == K_RAIL ? "CMD" : "PEDAL"; }
  if (word[0]) {
    if (mt && ok) { float a = mark < ys ? mark : ys, b = mark < ys ? ys : mark; if (a - 16 < py + 18 && py - 18 < b + 10) py = 188; }
    pill(py, word, muted || mode == EMPTY ? P_LINE : P_SOLID, 36, muted);
  }
  if (row_pill) {                                                     // the hidden value with its own pill, in the place of the row
    ui_num(t, sizeof t, p.val[down ? V_BOOST : V_EBP], 0); snprintf(u, sizeof u, silent && !muted ? "%s %s HIGH MUTED" : "%s %s HIGH", down ? "BOOST" : "EBP", t); pill(word[0] && !down ? 396 : ry - 8, u, silent ? P_LINE : P_SOLID, 34, silent);
  } else if (k == K_EGT) { ui_num(t, sizeof t, p.peak[V_EGT], 0); RUN(ry, {"PEAK", &M24, S.soft}, {t, &B28, S.ink}); }
  else if (k == K_BOOST) {
    bool sup = p.flags & F_EBP_SUPPORTED, e = sup && ui_valid(p, V_EBP), w = e && (p.alarms & A_EBP_WARN) && !(p.alarms & A_EBP_ALARM);
    if (e) { ui_num(t, sizeof t, p.val[V_EBP], 0); swap_minus(t); } else snprintf(t, sizeof t, sup ? "--" : "N/A");
    RUN(ry, {"EBP", &M24, S.soft}, {t, &B28, S.ink}, {e ? "PSI" : "", &M24, S.soft}, {w ? "WARN" : "", &B24, S.inv ? INK : AMBER});
  } else if (down) {
    if (ui_valid(p, V_BRAKE_HP)) ui_num(t, sizeof t, p.val[V_BRAKE_HP], 0); else snprintf(t, sizeof t, "--");
    RUN(ry, {"BRAKE", &M24, S.soft}, {t, &B28, S.ink}, {"HP", &M24, S.soft});
  } else if (k == K_RAIL || k == K_LOAD) {
    if (!mt) snprintf(u, sizeof u, "N/A"); else { ui_num(t, sizeof t, cmd, 0, k == K_RAIL); snprintf(u, sizeof u, k == K_RAIL ? "%s" : "%s%%", t); }
    RUN(ry, {k == K_RAIL ? "CMD" : "PEDAL", &M24, S.soft}, {u, &B28, S.ink});
    if (k == K_RAIL && mt && ok && mode != NORMAL && !toast) { ui_num(t, sizeof t, fabsf(v - cmd), 0, true); snprintf(u, sizeof u, "%s%s", v < cmd ? MINUS : "+", t); RUN(427, {"DIFF", &M24, S.soft}, {u, &B26, S.ink}); }
  }
  if (pool && down && toast) { snprintf(u, sizeof u, "%s!", hid); pill(392, u, P_SOLID, 34); }                  // the message needs the pool
  if (tag[0] && !(down && toast)) pill(down ? 392 : 84, tag, P_LINE, 32);
  if (hid && !row_pill && silent) { snprintf(u, sizeof u, "%s MUTED", hid); pill(tag[0] ? 188 : 84, u, P_LINE, 34, true); }
  const bool low_mark = mt && fabsf(mark - Y0) < 24;                   // pointer or tag at the very bottom: it needs the room of the "0"
  if (!down && !low_mark && !hits(130, toast ? 385 : 404, 146, toast ? 402 : 421)) { tick0 = true; text(146, toast ? 402 : 421, Q.lo_s, M24, S.soft, AL_RIGHT); }
  if (toast) toast_text(p, L);
  // limits: dashed = warning, solid = alarm. The number sits at the end of its line
  struct Lim { float y, x0, x1; uint16_t c; bool a; } ls[2]; int nl = 0;
  for (int i = 0; i < 2; i++) {
    bool a = i; if (!(a ? lim.a : lim.w)) continue;
    float y = Y(a ? lim.va : lim.vw); if (pool_up && y < 122) continue;              // under the pool
    uint16_t c = S.inv ? INK : a ? LAV : mode != EMPTY && (down ? y < ys + 12 : y > ys - 12) ? LINE_L : LINE_W;
    if (k == K_RAIL) snprintf(t, sizeof t, "27K"); else { float x = a ? lim.va : lim.vw; ui_num(t, sizeof t, x, k == K_BATT && fabsf(x - roundf(x)) > 0.04f ? 1 : 0); }
    float w = width(B24, t), q = down ? 190 : rim(y), yl = (down ? y - slope * (q - w / 2) : y) + 8.4f; bool left = a && k != K_RAIL, put = true;
    auto hit = [&](bool l) { float x = l ? 240 - q : 240 + q - w; return hits(x, yl - 17, x + w, yl, 3); };
    if (hit(left)) { if (hit(!left)) put = false; else left = !left; }               // no room here: the other end, or the line alone
    if (put) text(left ? 240 - q : 240 + q, yl, t, B24, c, left ? AL_LEFT : AL_RIGHT);
    ls[nl++] = {y, put && left ? 240 - q + w + 8 : 6, put && !left ? 240 + q - w - 8 : 474, c, a};
  }
  Num N; if (ok) { ui_num(N.s, sizeof N.s, v, Q.dec, k == K_RAIL); swap_minus(N.s); number(N, cy, down ? 0 : k == K_RAIL ? 2 : 1); }
  // the commanded value floats: a tag where there is room, pointers at both walls otherwise
  bool lead = false;
  if (mt) {
    float x0 = 240 - rim(mark, 212, 15), tw = width(B24, mt) + 14; bool right = false, hit = true; uint16_t fc = S.inv ? INK : WHITE, tc = S.inv ? WHITE : INK;
    for (int i = 0; i < 2 && hit; i++) { right = i; float a = right ? 480 - x0 - tw - 12 : x0; hit = hits(a, mark - 15, a + tw + 12, mark + 15, 5.5f); }
    if (!hit) {
      float a = right ? 480 - x0 : x0, d = right ? -1 : 1; Item* i = item(IT_FLAG, a, mark, fc); i->w = d * (tw + 12);
      box(right ? a - tw - 12 : a, mark - 15, right ? a : a + tw + 12, mark + 15, BX_TAG);
      i = item(IT_TEXT, a + d * tw * 0.5f - (tw - 14) * 0.5f, mark + 8.4f, tc); i->f = B24.f; snprintf(i->s, sizeof i->s, "%s", mt);
    } else lead = true;
  }

  // ---- now paint: empty part, liquid, lines, surface
  const float lim_w = alarm ? 5 : 3, lim_a = alarm ? 5 : 4, lim_min = down ? 60 : 34;
  auto ticks = [&]() {                                                // small marks at the wall for the two ends of the scale
    if (down) return;
    if (!sel && !toast && !pool_up && tick0 && !hits(85, Y0 - 4, 117, Y0 + 4, 0)) gfx_box(cv, 85, Y0 - 2, 28, 4, gfx_solid(S.soft));
    if (!pool_up && !hits(212, Y1 - 4, 272, Y1 + 4, 0)) gfx_box(cv, 212, Y1 - 2, 56, 4, gfx_solid(S.soft));
  };
  auto finish = [&]() {
    if (k >= K_RAIL && !toast) dots(cv, p.util_page);
    if (pool_up) alarm_pool(cv, 98, 14, lit);
    if (pool_dn) alarm_pool(cv, 396, 14, lit, true);
    if (toast) toast_pool(cv);
    ring(cv, p, L);
  };
  if (mode == EMPTY) {
    box(146, cy - 11, 334, cy + 11, BX_NUM); hatch_page(cv); plates(cv, BLACK, 9);
    for (int i = 0; i < nl; i++) level(cv, ln(ls[i].y), ls[i].c, 3, !ls[i].a, 7, ls[i].x0, ls[i].x1);
    ticks(); gfx_rbox(cv, 130, cy - 30, 220, 60, 30, gfx_solid(BLACK)); no_number(cv, cy); finish(); paint_items(cv); return;
  }
  Grad G = down ? (mode == WARN ? Grad{C.deep, C.top, ys - 300, ys} : Grad{C.top, C.deep, ys - 260, ys}) : Grad{C.deep, C.top, 480, ys};
  if (muted) {
    gfx_clear(cv, BLACK); gfx_begin();
    if (down) for (float y = ys - 10; y > -60; y -= 20) { gfx_move(0, y - 57); gfx_to(240, y - 9); gfx_to(480, y - 57); gfx_to(480, y - 48); gfx_to(240, y); gfx_to(0, y - 48); gfx_close(); }
    else for (float y = ys + 12; y < 480; y += 20) { gfx_move(0, y); gfx_to(480, y); gfx_to(480, y + 9); gfx_to(0, y + 9); gfx_close(); }
    gfx_fill(cv, gfx_solid(C.top)); plates(cv, BLACK, 6, down ? -99 : ys, down ? ys : 999);
  } else if (down) {
    gfx_clear(cv, S.bg); gfx_begin(); gfx_move(0, 0); gfx_to(480, 0); gfx_to(480, yf.at(480)); gfx_to(240, ys); gfx_to(0, yf.at(0)); gfx_fill(cv, G.paint());
    if (!alarm) {                                                     // pressing wedges
      gfx_begin(); for (float y = ys - 46; y > -20; y -= 46) { gfx_move(0, y - 48); gfx_to(240, y); gfx_to(480, y - 48); gfx_to(480, y - 34); gfx_to(240, y + 14); gfx_to(0, y - 34); gfx_close(); }
      Paint q = gfx_solid(mode == WARN ? AMBER : HEX(0x5FE3D6)); q.alpha = 33; gfx_fill(cv, q);
    }
  } else { gfx_fill_rect(cv, 0, 0, 480, (int)ys + 1, S.bg); gfx_box(cv, 0, ys, 480, 481 - ys, G.paint()); }
  if (k == K_BATT) for (int q = 11; q < 16; q++) if (fabsf(q - lim.vw) > 0.01f && Y(q) > ys + 14) level(cv, flat(Y(q)), BLACK, 4, false, 5, 6, 474, 34, 242);
  bool gap = mt && (alarm || muted) && fabsf(mark - ys) > 6;           // the pressure that is missing
  if (gap) {
    float a = mark < ys ? mark : ys, b = mark < ys ? ys : mark; uint16_t h = S.inv ? HEX(0xF2A900) : alarm ? HEX(0x9A6A10) : HEX(0x7D5A22);
    gfx_box(cv, 0, a, 480, b - a, gfx_hatch(h, 20, 10, 1, 4)); plates(cv, S.bg, 5, a, b);
  }
  for (int i = 0; i < nl; i++) if (fabsf(ls[i].y - ys) >= 7)           // closer than that, the surface itself marks the limit
    level(cv, ln(ls[i].y), ls[i].c, ls[i].a ? lim_a : lim_w, !ls[i].a, 8, ls[i].x0, ls[i].x1, lim_min);
  if (mt) {
    uint16_t c = S.inv ? INK : WHITE; level(cv, flat(mark), c, 4, false, 3);
    if (lead) { float e = 218.f * 218.f - (mark - 240) * (mark - 240); e = e > 0 ? sqrtf(e) : 0; for (int q = -1; q <= 1; q += 2) { const float g[6] = {240 + q * e, mark - 13, 240 + q * (e - 22), mark, 240 + q * e, mark + 13}; gfx_poly(cv, g, 3, gfx_solid(c)); } }
  }
  if (mode == WARN) teeth(cv, yf, C.edge, down ? 1 : -1, 24, 15); else if (alarm) teeth(cv, yf, C.edge, down ? 1 : -1, 30, 20);
  if (!(mt && mode == NORMAL && fabsf(mark - ys) < 1)) level(cv, yf, C.edge, alarm ? 9 : muted ? 5 : 6, false, 5);
  ticks(); finish();

  // the number: one tone over the surface, another under it
  float n0 = cy - N.cap / 2 - 12, n1 = cy + N.cap / 2 + 24;
  static GfxClip in, out; gfx_clip_all(in); gfx_clip_all(out);          // under the surface, over it. Over a wedge is no single span per row: there "out" is everything and "in" goes on top
  if (!down) { gfx_clip_rect(in, 0, ys, 480, 480); gfx_clip_rect(out, 0, 0, 480, ys); }
  else for (int y = 0; y < 480; y++) { float d = (ys - y - 0.5f) / slope; if (d <= 0) in.r[y] = 0; else if (d < 240) { in.l[y] = (int16_t)(240 - d + 0.5f); in.r[y] = (int16_t)(240 + d + 0.5f); } }
  if (muted) halo(cv, N, BLACK);
  else if (down && !alarm) { if (ys > n0) halo(cv, N, G, &in); }
  else if (gap && mark < ys) { if (mark < n1 && ys > n0) { cv.clip = &out; halo(cv, N, S.bg); } }
  else if (gap && ys < n1 && mark > n0) halo(cv, N, G, &in);
  cv.clip = nullptr;
  uint16_t over = alarm && !lit ? C.num : S.ink;
  if (over == C.num || (down ? ys - slope * (N.w / 2 + 4) > n1 : ys < n0)) put_num(cv, N, C.num);
  else if (down ? ys < n0 : ys > n1) put_num(cv, N, over);
  else { if (!down) cv.clip = &out; put_num(cv, N, over); cv.clip = &in; put_num(cv, N, C.num); cv.clip = nullptr; }
  paint_items(cv);
}

// ------------------------------------------------------------------ pitch and roll: the liquid stays level, the truck tilts
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const char *b = rail_alarm(p), *tag = tags(p, false); bool toast = ui_toast(L), muted = p.flags & F_MUTED, lit = ui_blink(L), pool = b && !muted; char u[32];
  start(L.imu_ok ? NORMAL : EMPTY);
  if (pool) { snprintf(u, sizeof u, "%s!", b); label_only(240, 62, u, B28, lit ? INK : WHITE); } else if (b) { snprintf(u, sizeof u, "%s MUTED", b); pill(66, u, P_LINE, 34, true); }
  if (toast) toast_text(p, L);
  if (!L.imu_ok) {
    text(240, 150, "PITCH / ROLL", B28, WHITE); pill(356, "NO TILT SENSOR", P_LINE, 36); if (tag[0]) pill(194, tag, P_LINE, 32);
    hatch_page(cv); plates(cv, BLACK, 9); gfx_rbox(cv, 130, 232, 220, 60, 30, gfx_solid(BLACK)); no_number(cv, 262);
  } else {
    float pv = L.pitch, rv = L.roll, yc = 225 + (pv < -26 ? -26 : pv > 26 ? 26 : pv) * 6, t = tanf((rv < -60 ? -60 : rv > 60 ? 60 : rv) * 0.0174532925f); const Ln h = {yc, 0, t};
    text(240, 106, "PITCH", M24, SOFT); text(240, 264, "ROLL", M24, SOFT); if (tag[0]) pill(378, tag, P_LINE, 32); else text(240, 386, "HOLD = SET LEVEL", M24, SOFT);
    const Tone& C = RAMP[1]; float yl = h.at(0), yr = h.at(480), yb = 481; if (yl > yb) yb = yl;
    if (yr > yb) yb = yr;
    const Grad G = {C.deep, C.top, 480, yc < 40 ? 40 : yc > 440 ? 440 : yc};
    gfx_clear(cv, BLACK); gfx_begin(); gfx_move(0, yl); gfx_to(480, yr); gfx_to(480, yb); gfx_to(0, yb); gfx_fill(cv, G.paint());
    level(cv, h, C.edge, 6);
    if (!b) {                                                         // roll scale. With an alarm its room is needed
      static const float D[9] = {-45, -30, -20, -10, 0, 10, 20, 30, 45};
      for (float a : D) { float x0, y0, x1, y1; gfx_polar(240, 240, 214, a - 90, &x0, &y0); gfx_polar(240, 240, a == 0 || fabsf(a) == 30 ? 196 : 202, a - 90, &x1, &y1); gfx_seg(cv, x0, y0, x1, y1, a == 0 ? 5 : 3, a == 0 ? WHITE : SOFT); }
      float q[6], a = (rv < -50 ? -50 : rv > 50 ? 50 : rv) - 90; gfx_polar(240, 240, 193, a, q, q + 1); gfx_polar(240, 240, 174, a - 4.2f, q + 2, q + 3); gfx_polar(240, 240, 174, a + 4.2f, q + 4, q + 5); gfx_poly(cv, q, 3, gfx_solid(WHITE));
    }
    for (int s = -1; s <= 1; s += 2) { const float q[6] = {240 + s * 214.f, 212, 240 + s * 186.f, 225, 240 + s * 214.f, 238}; gfx_poly(cv, q, 3, gfx_solid(WHITE)); }
    static GfxClip in, out; gfx_clip_all(in); gfx_clip_half(in, 240, yc, -t, 1); gfx_clip_all(out); gfx_clip_half(out, 240, yc, t, -1);
    for (int i = 0; i < 2; i++) {
      Num n; float v = i ? rv : pv; char d[12]; ui_num(d, sizeof d, fabsf(v), 1); snprintf(n.s, sizeof n.s, "%s%s\x7f", v < -0.04f ? MINUS : "+", d); number(n, i ? 312 : 154, 2, false);
      float r = fabsf(t) * n.w * 0.5f + n.cap * 0.5f + 14;            // does the surface touch this number?
      if (fabsf(yc - n.cy) < r) { cv.clip = &out; halo(cv, n, BLACK, 7); put_num(cv, n, WHITE); halo(cv, n, G, &in, 7); cv.clip = &in; put_num(cv, n, C.num); cv.clip = nullptr; }
      else put_num(cv, n, yc < n.cy ? C.num : WHITE);
    }
  }
  if (toast) toast_pool(cv); else dots(cv, UP_TILT);
  if (pool) alarm_pool(cv, 70, 12, lit);
  ring(cv, p, L); paint_items(cv);
}

// ------------------------------------------------------------------ peak page: the last two minutes as a filled shape
// Title of a list page. An alarm of this gauge takes its place.
static bool head(const G3Packet& p, const UiLocal& L, const char* title, const Sized& z, float y) {
  const char* b = gauge_alarm(p, L.role); if (!b) { text(240, y, title, z, WHITE); return false; }
  char u[24]; if (p.flags & F_MUTED) { pill(54, b, P_LINE, 32, true); return false; }
  snprintf(u, sizeof u, "%s!", b); label_only(240, 58, u, B24, ui_blink(L) ? INK : WHITE); return true;
}
static void peak(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  bool egt = L.role == 1, toast = ui_toast(L), test = p.flags & F_TEST_MODE; const Kind k = egt ? K_EGT : K_BOOST; const Scale& Q = SC[k]; const Limits lim = limits(k, p);
  const float b0 = 395, t0 = 176; auto Y = [&](float v) { return b0 - (b0 - t0) * ui_frac(v, Q.lo, Q.hi); };
  start(NORMAL); bool pool = head(p, L, test ? "TEST PEAK" : egt ? "EGT PEAK" : "BOOST PEAK", B26, 62); char t[16], u[16];
  Num N; ui_num(N.s, sizeof N.s, p.peak[Q.v], Q.dec); swap_minus(N.s); number(N, 116, 3, false);
  float uw = width(M24, Q.unit), x = 240 - (N.w + (egt ? uw + 6 : 0)) / 2, nx = x + N.w / 2 - 240; box(x, 154 - N.cap, x + N.w, 154, BX_NUM); text(x + N.w + (egt ? 6 : 10), 154, Q.unit, M24, SOFT, AL_LEFT);
  float yw = Y(lim.vw), ya = Y(lim.va), xw = 474, xa = 6;
  if (lim.w) { ui_num(t, sizeof t, lim.vw, 0); xw = text(240 + rim(yw), yw + 8.4f, t, B24, LINE_W, AL_RIGHT) - 8; }
  ui_num(t, sizeof t, lim.va, 0); xa = 240 - rim(ya); text(xa, ya + 8.4f, t, B24, LAV, AL_LEFT); xa += width(B24, t) + 8;
  if (egt) { if (ui_valid(p, V_EGT)) ui_num(t, sizeof t, p.val[V_EGT], 0); else snprintf(t, sizeof t, "--"); RUN(352, {"NOW", &M24, SOFT}, {t, &B28, WHITE}, {DEG_F, &M24, SOFT}); }
  else {
    if (p.flags & F_EBP_SUPPORTED) ui_num(t, sizeof t, p.peak[V_EBP], 1); else snprintf(t, sizeof t, "N/A");
    ui_num(u, sizeof u, p.peak[V_BRAKE_HP], 0); RUN(330, {"EBP", &M24, SOFT}, {t, &B28, WHITE}, {"PSI", &M24, SOFT}); RUN(361, {"BRAKE", &M24, SOFT}, {u, &B28, WHITE}, {"HP", &M24, SOFT});
  }
  if (toast) toast_text(p, L);
  else { text(240, 391, test && gauge_alarm(p, L.role) ? "TEST" : "HOLD = RESET", M24, SOFT); const Part e[] = {{MINUS "2 MIN", &B24, WHITE}, {"NOW", &B24, WHITE}}; run(424, e, 2, 56); }
  float w0 = width(M24, "0"), x0 = 240 - rim(b0); if (!hits(x0, b0 - 9, x0 + w0, b0 + 8)) text(x0, b0 + 8.4f, "0", M24, SOFT, AL_LEFT);
  float wh = width(M24, Q.hi_s), xh = 240 + rim(t0); if (!hits(xh - wh, t0 - 9, xh, t0 + 8.4f, 3)) text(xh, t0 + 8.4f, Q.hi_s, M24, SOFT, AL_RIGHT);

  const Tone& C = RAMP[1]; gfx_clear(cv, BLACK); int n = L.hist_n > UI_HIST_N ? UI_HIST_N : L.hist_n;
  if (n < 2) { text(240, 290, "COLLECTING\x81", B28, WHITE); hatch_page(cv, t0); plates(cv, BLACK, 8, t0); }
  else {
    static float h[UI_HIST_N]; float top = b0; const float step = 452.f / (UI_HIST_N - 1), xs = 466 - step * (n - 1);      // newest at the right
    for (int i = 0; i < n; i++) { h[i] = Y(L.hist[((L.hist_head - n + i) % UI_HIST_N + UI_HIST_N) % UI_HIST_N]); if (h[i] < top) top = h[i]; }
    auto body = [&](const Paint& q) {
      float a = n == UI_HIST_N ? 0 : xs; gfx_begin(); gfx_move(a, 481); gfx_to(a, h[0]); for (int i = 0; i < n; i++) gfx_to(xs + step * i, h[i]);
      gfx_to(480, h[n - 1]); gfx_to(480, 481); gfx_fill(cv, q);
    };
    auto at = [&](float q) { float j = (q - xs) / step; if (j < 0) j = 0; if (j > n - 1.001f) j = n - 1.001f; int i = (int)j; return h[i] + (h[i + 1] - h[i]) * (j - i); };
    Seg g[12]; int m = clear_of(at, g, 12, n == UI_HIST_N ? 6 : xs, 474, 3, 6, 240, 10);
    auto edge = [&](uint16_t c) {                                     // the surface, 5 px thick, broken at the words
      static float q[2 * UI_HIST_N + 8];
      for (int s = 0; s < m; s++) {
        int c2 = 0; auto add = [&](float X) { q[2 * c2] = X; q[2 * c2 + 1] = at(X); c2++; };
        add(g[s].a); for (int i = 0; i < n; i++) { float X = xs + step * i; if (X > g[s].a + 0.5f && X < g[s].b - 0.5f) add(X); } add(g[s].b);
        auto thick = [&](int i) { int a = i ? i - 1 : 0, b = i < c2 - 1 ? i + 1 : i; float d = (q[2 * b + 1] - q[2 * a + 1]) / (q[2 * b] - q[2 * a]); d = sqrtf(1 + d * d); return 2.5f * (d > 4 ? 4 : d); };
        gfx_begin(); for (int i = 0; i < c2; i++) gfx_to(q[2 * i], q[2 * i + 1] - thick(i));
        for (int i = c2 - 1; i >= 0; i--) gfx_to(q[2 * i], q[2 * i + 1] + thick(i));
        gfx_fill(cv, gfx_solid(c));
      }
    };
    body(Grad{C.deep, C.top, 480, top}.paint()); edge(C.edge);
    float yo = lim.w ? yw : ya; if (top < yo + 3) { static GfxClip k2; gfx_clip_all(k2); gfx_clip_rect(k2, 0, 0, 480, yo); cv.clip = &k2; body(gfx_solid(T_WARN.top)); edge(AMBER); cv.clip = nullptr; }   // over the limit
  }
  if (lim.w) level(cv, flat(yw), LINE_W, 3, true, 7, 6, xw);
  level(cv, flat(ya), LAV, 3, false, 7, xa, 474);
  if (toast) toast_pool(cv);
  if (pool) alarm_pool(cv, 63, 7, ui_blink(L));
  ring(cv, p, L); put_num(cv, N, WHITE, nx); paint_items(cv);
}

// ------------------------------------------------------------------ lists: every row is a tank on its side, filled from the left
struct Slab { float x, y, h; uint16_t edge; };
static void slab(Canvas& cv, Slab& s, float y, float h, float q, uint16_t track, uint16_t fill, uint16_t edge) {
  s = {6 + 468 * q, y, h, edge}; gfx_fill_rect(cv, (int)s.x, (int)y, 480 - (int)s.x, (int)h, track); gfx_box(cv, 0, y, s.x, h, gfx_solid(fill));
}
static void slab_edge(Canvas& cv, const Slab& s) {                    // stops short of the words
  float a = s.y + s.h, b = s.y; bool hit = false;
  for (int i = 0; i < S.nb; i++) { const Box& o = S.obs[i]; if (o.y0 >= s.y && o.y1 <= s.y + s.h && o.x0 - 9 < s.x && o.x1 + 4 > s.x - 5) { hit = true; if (o.y0 - 7 < a) a = o.y0 - 7; if (o.y1 + 7 > b) b = o.y1 + 7; } }
  if (!hit) { gfx_box(cv, s.x - 5, s.y, 5, s.h, gfx_solid(s.edge)); return; }
  gfx_box(cv, s.x - 5, s.y, 5, a - s.y, gfx_solid(s.edge)); gfx_box(cv, s.x - 5, b, 5, s.y + s.h - b, gfx_solid(s.edge));
}
static void util_peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  static const struct { const char *n, *u; int v, dec; float lo, hi; bool commas; } R[5] = {{"RAIL", "PSI", V_FRP_ACT, 0, 0, 30000, true}, {"RAIL CMD", "PSI", V_FRP_CMD, 0, 0, 30000, true}, {"LOAD", "%", V_LOAD, 0, 0, 100, false}, {"INTAKE", DEG_F, V_IAT, 0, 0, 250, false}, {"BATT MIN", "V", V_BATT, 1, 10, 16, false}};
  static const uint16_t EDGE[3] = {RAMP[0].edge, RAMP[1].edge, RAMP[2].edge}, FILL[3] = {RAMP[0].top, RAMP[1].top, RAMP[2].top};
  bool test = p.flags & F_TEST_MODE, al = gauge_alarm(p, 3), toast = ui_toast(L); start(NORMAL); gfx_clear(cv, BLACK); bool pool = head(p, L, test ? "TEST PEAKS" : "PEAKS", B30, 66); Slab s[5];
  for (int i = 0; i < 5; i++) {
    float y = 86 + i * 58, v = p.peak[R[i].v], q = ui_frac(v, R[i].lo, R[i].hi), xl = i ? 62 : 84, xr = i ? 418 : 396; int c = q < 0.45f ? 0 : q < 0.8f ? 1 : 2; char t[16];
    slab(cv, s[i], y, 52, q, HEX(0x100D1E), FILL[c], EDGE[c]); ui_num(t, sizeof t, v, R[i].dec, R[i].commas); swap_minus(t);
    text(xl, y + 35, R[i].n, M24, LAV, AL_LEFT); text(xr, y + 35, R[i].u, M24, LAV, AL_RIGHT); text(xr - width(M24, R[i].u) - 6, y + 36, t, B30, WHITE, AL_RIGHT);
  }
  for (const Slab& q : s) slab_edge(cv, q);
  if (toast) { toast_text(p, L); toast_pool(cv); } else text(240, 408, test && al ? "TEST" : "HOLD = RESET PEAKS", M24, SOFT);
  if (pool) alarm_pool(cv, 64, 10, ui_blink(L));
  ring(cv, p, L); paint_items(cv);
}
static float set_frac(int id, float v) {                              // where a setting lies on the scale of its gauge
  switch (id) {
    case S_EGT_WARN: case S_EGT_ALARM: return ui_frac(v, 0, 2000);
    case S_BOOST_WARN: case S_BOOST_ALARM: return ui_frac(v, 0, 40);
    case S_EBP_WARN: case S_EBP_ALARM: return ui_frac(v, 0, 80);
    case S_G2_DELAY: return ui_frac(v, 0, 5);
    case S_FRP_MM: case S_FRP_LOW: return ui_frac(v, 0, 30000);
    case S_BATT_LOW: return ui_frac(v, 10, 16);
    case S_IAT_WARN: return ui_frac(v, 0, 250);
  }
  return 0;
}
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int n = g3_settings_count(L.role), cur = ui_setting_sel(p, L.role), m = n < 3 ? n : 3, a = cur - 1; if (a > n - m) a = n - m;
  if (a < 0) a = 0;
  bool toast = ui_toast(L), al = gauge_alarm(p, L.role); const char* tag = tags(p, false); start(NORMAL); gfx_clear(cv, BLACK);
  bool pool = head(p, L, "SETTINGS", B28, 62); char u[24]; snprintf(u, sizeof u, "%d/%d", cur + 1, n); Slab s[3];
  const Part h[] = {{tag[0] ? tag : L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / BRAKE" : "UTILITY", tag[0] ? &B24 : &M24, tag[0] ? LAV : SOFT}, {u, &B24, WHITE}}; run(al ? 99 : 93, h, 2, 14);
  const UiSetting now = ui_setting(p, L.role, cur); bool ed = now.editing;
  for (int j = 0; j < m; j++) {
    UiSetting x = ui_setting(p, L.role, a + j); bool on = x.selected; float y = 110 + j * 70, v = x.editing ? p.edit_val : p.set_val[x.id < 0 ? 0 : x.id], q = x.is_look ? 0 : set_frac(x.id, v); uint16_t tc = SOFT, uc = SOFT;
    if (on && ed) { slab(cv, s[j], y, 64, q, WHITE, HEX(0xFFC21F), INK); tc = uc = INK; }
    else if (on) { slab(cv, s[j], y, 64, q, HEX(0x1B1733), HEX(0x5A35BE), HEX(0xCDB6FF)); tc = WHITE; uc = LAV; }
    else slab(cv, s[j], y, 64, q, HEX(0x0D0B18), HEX(0x23184A), HEX(0x5A4A8C));
    if (x.is_look) { gfx_fill_rect(cv, 0, (int)y, 480, 64, on ? (ed ? WHITE : HEX(0x5A35BE)) : HEX(0x23184A)); s[j].h = 0; }        // a name has no level: the whole row is one colour
    if (on && !ed) { gfx_fill_rect(cv, 0, (int)y, 480, 5, WHITE); gfx_fill_rect(cv, 0, (int)y + 59, 480, 5, WHITE); }
    float xl = j ? 66 : 74, xr = j ? 414 : 406, w = x.unit[0] ? width(M24, x.unit) + 6 : 0; swap_minus(x.value);
    text(xl, y + 41, x.name, on ? B24 : M24, tc, AL_LEFT); if (w > 0) text(xr, y + 41, x.unit, M24, uc, AL_RIGHT);
    if (!x.is_look) text(xr - w, y + 43, x.value, B32, tc, AL_RIGHT); else text(xr, y + 41, x.value, width(B28, x.value) > 205 ? B24 : B28, tc, AL_RIGHT);
  }
  if (toast) toast_text(p, L);
  for (int j = 0; j < m; j++) if (s[j].h > 0) slab_edge(cv, s[j]);
  float y = m == 3 ? 346 : 296;
  const char* H[2][3] = {{now.is_look ? "" : "STARTING VALUES, NOT SPECS", "TURN = SCROLL", "CLICK = EDIT"}, {"TURN = ADJUST", "CLICK = SAVE", "HOLD = CANCEL"}};
  for (int i = 0; i < 3; i++, y += 31) if (H[ed][i][0] && !(toast && y > 405)) text(240, y, H[ed][i], M24, ed || i ? WHITE : SOFT);
  if (toast) toast_pool(cv);
  if (pool) alarm_pool(cv, 63, 7, ui_blink(L));
  ring(cv, p, L); paint_items(cv);
}

static void no_signal(Canvas& cv, const UiLocal& L) {
  char t[12]; snprintf(t, sizeof t, "GAUGE %d", L.role); start(EMPTY);
  text(240, 120, t, B28, WHITE); text(240, 154, L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXH BRAKE" : "UTILITY", M24, SOFT);
  text(240, 262, "NO SIGNAL", B62, WHITE); text(240, 322, "NO DATA FROM HUB FOR 1 S", M24, LAV); text(240, 354, "CHECK HUB POWER", M24, LAV);
  hatch_page(cv); gfx_fill_rect(cv, 0, 195, 480, 90, BLACK); plates(cv, BLACK, 9); gfx_fill_rect(cv, 0, 190, 480, 5, LAV); gfx_fill_rect(cv, 0, 285, 480, 5, LAV);
  gfx_dot(cv, 240, 408, 10, gfx_solid(WHITE)); if (!ui_blink(L, 1000)) gfx_dot(cv, 240, 408, 6, gfx_solid(BLACK));          // the gauge itself is alive
  paint_items(cv);
}

void look_rising_fill(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (!L.link_ok) { no_signal(cv, L); return; }
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (p.page[g] == PAGE_SETTINGS) { settings(cv, p, L); return; }
  if (p.page[g] == PAGE_PEAK) { if (g == 2) util_peaks(cv, p, L); else peak(cv, p, L); return; }
  if (g == 0) tank(cv, K_EGT, p, L);
  else if (g == 1) tank(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else tank(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
