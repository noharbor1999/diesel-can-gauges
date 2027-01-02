// look_race_dash.cpp - RACE DASH: hard blocks, slanted numerals, a stepped lamp bar on one grid that the round edge cuts.
// Every page uses the same rows. EXHAUST BRAKE mirrors the grid top to bottom and runs the bar the other way.
//   normal  : violet title block, white number on black (brake: on a deep violet slab)
//   warning : yellow number between two yellow rules, and a solid yellow tab with the word
//   alarm   : the whole screen. White slab, black number, hazard stripes, yellow title. In the dark half of the blink
//             the same picture is turned down: yellow number on a dark amber slab, dim stripes. Nothing moves
//   muted   : the same picture switched off: grey stripes, only the outline of the slab, hollow tabs, the word MUTED
// Lamp height shows the zone (low = normal, middle = warning, tall and hollow = alarm), so it reads without colour.
// Selected  : white title block, and a second white block at the far end.
#include "looks.h"
#include "fonts_race_dash.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// To the NEAREST RGB565 step, not the next lower one: the dark violet greys would turn greenish.
#define HEX(h) ((uint16_t)(((((h) >> 16 & 255) * 31 + 127) / 255) << 11 | ((((h) >> 8 & 255) * 63 + 127) / 255) << 5 | (((h) & 255) * 31 + 127) / 255))
#define BLACK ((uint16_t)0x0000)
#define WHITE ((uint16_t)0xFFFF)
#define GREY  HEX(0xA9A9B8)     // smallest grey for text
#define PANEL HEX(0x17171E)     // data cell
#define UNLIT HEX(0x29283A)     // lamp that is off
#define MID   HEX(0x4A4A58)     // page steps, dashes
#define EDGE  HEX(0x6E6E7C)     // outline of the alarm lamps, unit without a value
#define SOFT  HEX(0xCDCAD6)
#define VIO   HEX(0x8A4DFF)
#define DEEP  HEX(0x4418B4)     // slab behind exhaust brake
#define OFF   HEX(0x3A3A48)     // alarm colours with the alarm silenced
#define YEL   HEX(0xFFD400)
#define DIMY  HEX(0x6B5900)     // warning zone while it is off, stripes in the dark half of the blink
#define AMB   HEX(0x332A00)     // alarm slab in the dark half
#define HALFY HEX(0xA88C00)     // lit lamps in the dark half

static const float SL = 0.19438f;                // tan 11 degrees: one slant for lamps, tabs and numerals
#define DEG_F "\x7f" "F"
enum State { OK = 0, WARN, ALARM, MUTED };

// ------------------------------------------------------------------ text, by cap height
struct Face { const Font* f; float cap, track, sh; };     // sh: a slanted font is moved back by half its lean
#define UPRIGHT(font, cap, tr) {&font, cap, tr, 0}
#define SLANTED(font, cap, tr) {&font, cap, tr, -0.09719f * (cap)}
static const Face BIG[] = {SLANTED(RD_B144, 144, 2.88f), SLANTED(RD_B134, 134, 2.68f), SLANTED(RD_B126, 126, 2.52f), SLANTED(RD_B104, 104, 2.08f),
                           SLANTED(RD_T78, 78, 1.56f), SLANTED(RD_T63, 63, 1.26f), SLANTED(RD_T53, 53, 1.06f)};
#define N_BIG 7
static const Face P96 = SLANTED(RD_P96, 96, 1.92f), W84 = SLANTED(RD_W84, 84, 1.68f), W74 = SLANTED(RD_W74, 74, 1.48f), U30 = SLANTED(RD_U30, 30, 0.6f), U28 = SLANTED(RD_U28, 28, 0.56f);
static const Face N40 = UPRIGHT(RD_N40, 40, 0.8f), N33 = UPRIGHT(RD_N33, 33, 0.66f), N32 = UPRIGHT(RD_N32, 32, 0.64f), N30 = UPRIGHT(RD_N30, 30, 0.6f), N28 = UPRIGHT(RD_N28, 28, 0.56f),
                  N26 = UPRIGHT(RD_N26, 26, 0.52f), N22 = UPRIGHT(RD_N22, 22, 0.8f), N21 = UPRIGHT(RD_N21, 21, 0.6f);
static const Face L22 = UPRIGHT(RD_L22, 22, 0.66f), L21 = UPRIGHT(RD_L21, 21, 0.63f), L20 = UPRIGHT(RD_L20, 20, 0.6f);

static float wid(const char* s, const Face& f, int fl = 0) { return gfx_textf_w(*f.f, s, f.track, fl); }
static void tx(Canvas& cv, float x, float yb, const char* s, const Face& f, uint16_t c, int al = AL_CENTER, int fl = 0) { gfx_textf(cv, *f.f, x + f.sh, yb, s, c, al, f.track, fl); }
static void mid(Canvas& cv, float x, float y0, float y1, const char* s, const Face& f, uint16_t c, int al = AL_CENTER, int fl = 0) { tx(cv, x, (y0 + y1 + f.cap) * 0.5f, s, f, c, al, fl); }

// ------------------------------------------------------------------ blocks
static void rect(Canvas& cv, float x0, float y0, float x1, float y1, uint16_t c) { gfx_box(cv, x0, y0, x1 - x0, y1 - y0, gfx_solid(c)); }
static void lean(float x0, float y0, float x1, float y1) {       // one leaning block into the open path. x0, x1 at half height
  float h = (y1 - y0) * SL * 0.5f; gfx_move(x0 + h, y0); gfx_to(x1 + h, y0); gfx_to(x1 - h, y1); gfx_to(x0 - h, y1);
}
static void para(Canvas& cv, float x0, float y0, float x1, float y1, uint16_t c) { gfx_begin(); lean(x0, y0, x1, y1); gfx_fill(cv, gfx_solid(c)); }
static void tri3(Canvas& cv, float ax, float ay, float bx, float by, float cx, float cy, uint16_t c) { const float p[6] = {ax, ay, bx, by, cx, cy}; gfx_poly(cv, p, 3, gfx_solid(c)); }
static void marktri(Canvas& cv, float x, float y, uint16_t c) { tri3(cv, x - 9, y - 8, x + 9, y - 8, x, y + 8, c); }
// Bold 45 degree stripes over the full width. As shapes, not as a hatch: most of it is then plain spans.
static void stripes(Canvas& cv, float y0, float y1, uint16_t c1, uint16_t c2, int step) {
  rect(cv, 0, y0, 480, y1, c2); float h = y1 - y0, x = -y1; while (x + step + h < 0) x += 2 * step;
  gfx_begin(); for (; x < 480; x += 2 * step) { gfx_move(x, y1); gfx_to(x + h, y0); gfx_to(x + step + h, y0); gfx_to(x + step, y1); } gfx_fill(cv, gfx_solid(c1));
}

// ------------------------------------------------------------------ the grid. flip = mirrored top to bottom (exhaust brake)
struct Rows { float a, b; };
static const Rows CAP = {0, 52}, BAR = {59, 117}, ROW = {123, 151}, MAIN = {159, 313}, CELL = {325, 389}, FOOT = {421, 449}, ENDB = {454, 480}, TTL = {22, 48};
static Rows at(bool flip, Rows r) { return flip ? Rows{480 - r.b, 480 - r.a} : r; }

enum Kind { K_EGT = 0, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT };
struct Scale { int v; const char *title, *unit, *lo_s, *hi_s; float lo, hi; int dec; };
static const Scale SC[] = {
  {V_EGT, "EGT", DEG_F, "0", "2000", 0, 2000, 0},
  {V_BOOST, "BOOST", "PSI", "0", "40", 0, 40, 1},
  {V_EBP, "EXH BRAKE", "PSI", "0", "80", 0, 80, 1},
  {V_FRP_ACT, "RAIL PRESSURE", "PSI", "0", "30K", 0, 30000, 0},
  {V_LOAD, "ENGINE LOAD", "%", "0", "100", 0, 100, 0},
  {V_IAT, "INTAKE AIR", DEG_F, "0", "250", 0, 250, 0},
  {V_BATT, "BATTERY", "V", "10", "16", 10, 16, 1},
};
#define RAIL_ZONE 27000.f                          // high zone, a reference and not a limit that the driver sets
#define NONE -1e9f
struct Limits { float warn, alarm, low; };
static Limits limits(Kind k, const G3Packet& p) {  // from the driver's own settings
  const float* s = p.set_val; Limits l = {NONE, NONE, NONE};
  switch (k) {
    case K_EGT: l.warn = s[S_EGT_WARN]; l.alarm = s[S_EGT_ALARM]; break;
    case K_BOOST: l.warn = s[S_BOOST_WARN]; l.alarm = s[S_BOOST_ALARM]; break;
    case K_BRAKE: l.warn = s[S_EBP_WARN]; l.alarm = s[S_EBP_ALARM]; break;
    case K_RAIL: l.alarm = RAIL_ZONE; break;
    case K_IAT: l.warn = s[S_IAT_WARN]; break;
    case K_BATT: l.low = s[S_BATT_LOW]; break;
    default: break;
  }
  if (l.alarm != NONE && l.warn > l.alarm) l.warn = l.alarm;   // warning set above the alarm: only the alarm zone is left
  return l;
}
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static State level(Kind k, const G3Packet& p, const char** word) {
  uint32_t a = p.alarms; State st = OK; *word = "";
  auto two = [&](uint32_t al, uint32_t wa) { if (a & al) { st = ALARM; *word = "HIGH"; } else if (a & wa) { st = WARN; *word = "WARN"; } };
  if (k == K_EGT) two(A_EGT_ALARM, A_EGT_WARN);
  else if (k == K_BOOST) two(A_BOOST_ALARM, A_BOOST_WARN);
  else if (k == K_BRAKE) two(A_EBP_ALARM, A_EBP_WARN);
  else if (k == K_RAIL) { if (rail_alarm(p)) { st = ALARM; *word = rail_alarm(p); } }
  else if (k == K_IAT && (a & A_IAT_WARN)) { st = WARN; *word = "HOT"; }
  else if (k == K_BATT && (a & A_BATT_LOW)) { st = WARN; *word = "LOW"; }
  return st == ALARM && (p.flags & F_MUTED) ? MUTED : st;
}
static bool has(const G3Packet& p, int v) { return ui_valid(p, v) && p.val[v] > -1e7f && p.val[v] < 1e7f; }   // fresh, and a number
static void num(char* b, size_t n, float v, int dec, bool commas = false) { if (v > -0.05f && v < 0) v = 0; ui_num(b, n, v, dec, commas); }   // no "-0.0"

// ------------------------------------------------------------------ parts
// Title block that fills the end of the circle. White = the knob is on this gauge.
static void cap(Canvas& cv, const G3Packet& p, const UiLocal& L, bool flip, const char* title, State st = OK, bool dark = false) {
  Rows r = at(flip, CAP), t = at(flip, TTL); bool sel = ui_selected(p, L), yel = st == ALARM && !dark;
  rect(cv, 0, r.a, 480, r.b, sel ? WHITE : st == ALARM ? (dark ? DIMY : YEL) : st == MUTED ? OFF : VIO);
  mid(cv, 240, t.a, t.b, title, N22, sel || yel ? BLACK : WHITE);
  if (sel) { Rows e = at(flip, ENDB); rect(cv, 0, e.a, 480, e.b, WHITE); }
}
// 20 lamps. Height shows the zone: low = normal, middle = warning, tall = alarm.
static void lamps(Canvas& cv, Kind k, const Limits& z, bool flip, bool ok, float v, State st, bool dark, const float* marker) {
  const float X0 = 76, X1 = 404, pw = (X1 - X0) / 20, y0 = BAR.a, y1 = BAR.b, lo = SC[k].lo, span = SC[k].hi - lo;
  for (int i = 0; i < 20; i++) {
    float a0 = lo + span * i / 20, a1 = lo + span * (i + 1) / 20, trig = (a0 + a1) * 0.5f;
    const float lim[3] = {z.warn, z.alarm, z.low};
    for (float t : lim) if (a0 <= t && t < a1) trig = t;        // a lamp that holds a limit lights exactly at it
    int zone = z.alarm != NONE && trig >= z.alarm ? 2 : (z.warn != NONE && trig >= z.warn) || (z.low != NONE && trig < z.low) ? 1 : 0;
    bool on = ok && v >= trig;
    float top = zone == 2 ? y0 : zone ? y1 - 46 : y1 - 34, xa = X0 + i * pw + 1.5f, xb = X0 + (i + 1) * pw - 1.5f;
    if (flip) { float t = 480 - xb; xb = 480 - xa; xa = t; }
    uint16_t c;
    if (!on) c = zone == 2 ? EDGE : zone ? DIMY : UNLIT;
    else if (zone == 2) c = dark ? YEL : WHITE;
    else if (zone) c = z.low != NONE && st == OK ? VIO : YEL;   // the low zone of the battery is normal to pass through
    else c = st == ALARM ? (dark ? HALFY : WHITE) : VIO;
    Rows r = at(flip, Rows{top, y1}); para(cv, xa, r.a, xb, r.b, c);
    if (zone == 2 && !on) { r = at(flip, Rows{top + 5, y1 - 5}); para(cv, xa + 4, r.a, xb - 4, r.b, BLACK); }   // hollow until it is reached
  }
  if (marker) {
    float x = X0 + (X1 - X0) * ui_frac(*marker, lo, lo + span), m0 = y0 + 2, m1 = y1 + 4;
    para(cv, x - 7, m0, x + 7, m1, BLACK); para(cv, x - 3.5f, m0, x + 3.5f, m1, WHITE);
    tri3(cv, x - 15, m0 - 2, x + 21, m0 - 2, x + 5, m0 + 17, BLACK); tri3(cv, x - 9, m0, x + 15, m0, x + 4, m0 + 13, WHITE);
  }
}
// Joined label tabs, centred. Solid, or hollow (line of that colour).
struct Tab { const char* s; uint16_t c; bool hollow; };
static float tab_w(const char* s) { return wid(s, L20) + 24; }
static float tabs_w(const Tab* t, int n) { float w = 6.f * (n - 1); for (int i = 0; i < n; i++) w += tab_w(t[i].s); return w; }
static void tab(Canvas& cv, float x, float y0, float y1, const Tab& t) {
  float w = tab_w(t.s); para(cv, x, y0, x + w, y1, t.c); if (t.hollow) para(cv, x + 3, y0 + 3, x + w - 3, y1 - 3, BLACK);
  mid(cv, x + w * 0.5f, y0, y1, t.s, L20, t.hollow ? t.c : t.c == VIO ? WHITE : BLACK);
}
static void tabs(Canvas& cv, float y0, float y1, const Tab* t, int n) { float x = 240 - tabs_w(t, n) * 0.5f; for (int i = 0; i < n; i++) { tab(cv, x, y0, y1, t[i]); x += tab_w(t[i].s) + 6; } }
static const char* test_word(const G3Packet& p) { return p.flags & F_SWEEP ? "TEST SWEEP" : p.flags & F_TEST_MODE ? "TEST" : nullptr; }

// The bottom (brake: top) row: a message, or the tags that have no room elsewhere.
static void foot(Canvas& cv, const UiLocal& L, bool flip, const Tab* t, int n) {
  Rows r = at(flip, FOOT);
  if (ui_toast(L)) {
    float w = wid(L.toast, N21) * 0.5f + 15;
    rect(cv, 240 - w - 6, r.a - 3, 240 + w + 6, r.b + 3, BLACK); para(cv, 240 - w, r.a, 240 + w, r.b, WHITE); mid(cv, 240, r.a, r.b, L.toast, N21, BLACK);
  } else if (n) {
    Tab q[4]; for (int i = 0; i < n; i++) { q[i] = t[i]; if (n > 1 && !strcmp(q[i].s, "TEST SWEEP")) q[i].s = "SWEEP"; }    // two tags share a narrow row
    float w = tabs_w(q, n) * 0.5f; rect(cv, 240 - w - 8, r.a - 4, 240 + w + 8, r.b + 3, BLACK); tabs(cv, r.a, r.b, q, n);
  }
}
static void foot_tags(Canvas& cv, const G3Packet& p, const UiLocal& L) {      // pages without a scale row
  Tab t[2]; int n = 0; const char* w = test_word(p);
  if (w) t[n++] = Tab{w, VIO, false};
  if (!(p.flags & F_CAN_OK)) t[n++] = Tab{"NO CAN", WHITE, true};
  foot(cv, L, false, t, n);
}
static void steps(Canvas& cv, int n, int cur, float y0, float y1) {
  float x = 241 - n * 15.f;
  for (int k = 0; k < n; k++, x += 30) { float e = k == cur ? 4 : 0; para(cv, x + 2, y0 - e, x + 26, y1 + e, k == cur ? WHITE : MID); }
}
static void pages(Canvas& cv, int cur) { steps(cv, UP_COUNT, cur, 401, 412); }

// An alarm that the page does not show itself: a striped bar right across.
static void banner(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* text, float y0, float y1, const char* muted_text = nullptr) {
  if (p.flags & F_MUTED) {
    char t[32]; snprintf(t, sizeof t, "%s MUTED", muted_text ? muted_text : text); float hw = wid(t, L20) * 0.5f + 10; if (hw < 112) hw = 112;
    stripes(cv, y0, y1, OFF, BLACK, 26); rect(cv, 240 - hw, y0, 240 + hw, y1, WHITE); rect(cv, 240 - hw + 3, y0 + 3, 240 + hw - 3, y1 - 3, BLACK);
    mid(cv, 240, y0, y1, t, L20, WHITE); return;
  }
  bool lit = ui_blink(L); const Face& f = y1 - y0 < 40 ? N26 : N32; float hw = wid(text, f) * 0.5f + 22; if (hw < 92) hw = 92;
  stripes(cv, y0, y1, lit ? YEL : DIMY, BLACK, 26); rect(cv, 240 - hw, y0 - 4, 240 + hw, y1 + 4, BLACK);
  rect(cv, 240 - hw + 6, y0, 240 + hw - 6, y1, lit ? WHITE : AMB); mid(cv, 240, y0, y1, text, f, lit ? BLACK : YEL);
}
// The same on the list pages, for any gauge. False: no alarm.
static bool list_banner(Canvas& cv, const G3Packet& p, const UiLocal& L, float y0, float y1) {
  const char *t = nullptr, *m = nullptr; bool b = p.alarms & A_BOOST_ALARM, e = p.alarms & A_EBP_ALARM;
  if (L.role == 1) { if (p.alarms & A_EGT_ALARM) t = "EGT HIGH"; }
  else if (L.role == 2) { if (b && e) { t = "BOOST + EBP HIGH"; m = "BOOST + EBP"; } else if (b) t = "BOOST HIGH"; else if (e) t = "EBP HIGH"; }
  else t = rail_alarm(p);
  if (!t) return false;
  banner(cv, p, L, t, y0, y1, m); return true;
}

// Data cells that run out to the round edge.
struct Cell { const char* label; const char* value; uint16_t c; bool mark; };
static void cell1(Canvas& cv, bool flip, const Cell& q, bool bg, const Tab* t = nullptr) {
  Rows r = at(flip, CELL); float mw = q.mark ? 26 : 0, lw = wid(q.label, L22), tw = t ? 12 + tab_w(t->s) : 0, x = 240 - (mw + lw + 16 + wid(q.value, N40, TX_MONO) + tw) * 0.5f;
  if (bg) rect(cv, 0, r.a, 480, r.b, PANEL);
  if (q.mark) marktri(cv, x + 9, (r.a + r.b) * 0.5f, q.c);
  mid(cv, x + mw, r.a, r.b, q.label, L22, GREY, AL_LEFT); x += mw + lw + 16;
  mid(cv, x, r.a, r.b, q.value, N40, q.c, AL_LEFT, TX_MONO); x += wid(q.value, N40, TX_MONO) + 12;
  if (t) { float y = (r.a + r.b) * 0.5f; tab(cv, x, y - 14, y + 14, *t); }
}
static void cell2(Canvas& cv, const Cell* q, bool bg) {
  for (int i = 0; i < 2; i++) {
    float xc = i ? 320 : 160, y = CELL.a; if (bg) rect(cv, i ? 243 : 0, y, i ? 480 : 237, CELL.b, PANEL);
    if (q[i].mark) marktri(cv, xc - wid(q[i].label, L20) * 0.5f - 14, y + 14, q[i].c);
    tx(cv, xc, y + 24, q[i].label, L20, GREY); tx(cv, xc, y + 57, q[i].value, N28, q[i].c, AL_CENTER, TX_MONO);
  }
}
static void big(Canvas& cv, Rows r, const char* s, const char* unit, uint16_t c, uint16_t uc, int first) {   // as large as the grid allows
  float uw = wid(unit, U30), w = 0, tot = 0; int i = first;
  for (;; i++) { w = wid(s, BIG[i], TX_MONO); tot = w + 12 + uw + BIG[i].cap * SL * 0.5f; if (tot <= 405 || i == N_BIG - 1) break; }
  float cp = BIG[i].cap, x = 240 - tot * 0.5f + cp * SL * 0.25f, yb = (r.a + r.b + cp) * 0.5f;
  tx(cv, x + w * 0.5f, yb, s, BIG[i], c, AL_CENTER, TX_MONO); tx(cv, x + w + 12 + cp * SL * 0.25f, yb, unit, U30, uc, AL_LEFT);
}

// ------------------------------------------------------------------ the main page of every value
static void main_page(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Scale& S = SC[k]; bool flip = k == K_BRAKE, ok = has(p, S.v), can = p.flags & F_CAN_OK, muted = p.flags & F_MUTED; float v = p.val[S.v];
  if (k == K_EGT && !(p.flags & F_EGT_PROBE)) ok = false;
  const char* word = ""; State st = ok ? level(k, p, &word) : OK; bool dark = st == ALARM && !ui_blink(L);
  if (!ok) word = k == K_EGT && !(p.flags & F_EGT_PROBE) ? "PROBE?" : "NO DATA";
  Limits z = limits(k, p); Rows m = at(flip, MAIN);
  gfx_clear(cv, BLACK);

  // what stands behind the number
  if (st >= ALARM) {
    Rows s = at(flip, Rows{MAIN.b + 5, 480}), q = at(flip, Rows{MAIN.b + 5, CELL.b + (k == K_RAIL ? 34 : 0)});
    stripes(cv, s.a, s.b, st == MUTED ? OFF : dark ? DIMY : YEL, BLACK, 40); rect(cv, 88, q.a, 392, q.b, BLACK);
    if (st == MUTED) { rect(cv, 0, m.a - 5, 480, m.a + 3, WHITE); rect(cv, 0, m.a + 3, 480, m.b - 3, BLACK); rect(cv, 0, m.b - 3, 480, m.b + 5, WHITE); }
    else rect(cv, 0, m.a - 5, 480, m.b + 5, dark ? AMB : WHITE);
  } else {
    if (flip) rect(cv, 0, m.a - 4, 480, m.b + 4, DEEP);
    if (st == WARN) { rect(cv, 0, m.a - 4, 480, m.a + 3, YEL); rect(cv, 0, m.b - 3, 480, m.b + 4, YEL); }
  }

  // title, lamps
  int v2 = k == K_RAIL ? V_FRP_CMD : k == K_LOAD ? V_PEDAL : -1; float cmd = v2 >= 0 ? p.val[v2] : 0; bool okc = v2 >= 0 && has(p, v2);
  cap(cv, p, L, flip, S.title, st, dark); lamps(cv, k, z, flip, ok, v, st, dark, okc ? &cmd : nullptr);

  // scale ends with the state words between them. What does not fit goes to the foot
  Rows r = at(flip, ROW); const char *l = flip ? S.hi_s : S.lo_s, *h = flip ? S.lo_s : S.hi_s;
  mid(cv, 54, r.a, r.b, l, L20, GREY, AL_LEFT); mid(cv, 426, r.a, r.b, h, L20, GREY, AL_RIGHT);
  Tab t[4], f[3]; int n = 0, nf = 0; const char* test = test_word(p);
  float room = 426 - wid(h, L20) - 248, room2 = 232 - 54 - wid(l, L20); if (room2 < room) room = room2;
  auto add = [&](Tab q) { t[n] = q; if (n < 2 && tabs_w(t, n + 1) <= 2 * room) n++; else f[nf++] = q; };
  if (st == WARN) add(Tab{word, YEL, false});
  if (st == ALARM) add(Tab{word, dark ? YEL : WHITE, false});
  if (st == MUTED) { add(Tab{word, YEL, true}); add(Tab{"MUTED", WHITE, true}); }
  if (!ok && (can || k == K_EGT)) add(Tab{word, GREY, true});
  if (!can) add(Tab{"NO CAN", WHITE, true});
  if (test) { if (st == ALARM) f[nf++] = Tab{test, VIO, false}; else add(Tab{test, VIO, false}); }
  if (n) tabs(cv, r.a, r.b, t, n);

  // the number
  char b[24], u[24], w[40];
  if (ok) { num(b, sizeof b, v, S.dec, k == K_RAIL);
    big(cv, m, b, S.unit, st == WARN || dark ? YEL : st == ALARM ? BLACK : WHITE, st == WARN || dark ? YEL : st == ALARM ? BLACK : flip ? WHITE : GREY, st == WARN || st == MUTED ? 1 : 0);
  } else {
    float y = (m.a + m.b) * 0.5f; para(cv, 126, y - 14, 204, y + 14, MID); para(cv, 226, y - 14, 304, y + 14, MID); tx(cv, 330, y + 14, S.unit, U30, flip ? GREY : EDGE, AL_LEFT);
  }

  // an alarm on a value that this page does not show
  Rows c = at(flip, CELL); bool bg = st < ALARM;
  bool other = k == K_BOOST ? p.alarms & A_EBP_ALARM : flip ? p.alarms & A_BOOST_ALARM : false;
  const char* hidden = k >= K_LOAD ? rail_alarm(p) : nullptr;
  if (other) {
    int o = flip ? V_BOOST : V_EBP; bool oo = has(p, o); if (oo) num(u, sizeof u, p.val[o], flip ? 1 : 0); else snprintf(u, sizeof u, "--");
    if (st >= ALARM) {                                           // both at once: the other one keeps its place in the cell, with its own tab
      Cell q = {flip ? "BOOST" : "EBP", u, muted ? WHITE : YEL, false}; Tab g = {"HIGH", YEL, muted}; cell1(cv, flip, q, bg, &g);
    } else { snprintf(w, sizeof w, "%s %s HIGH", flip ? "BOOST" : "EBP", u); banner(cv, p, L, w, c.a, c.b); }
  } else if (hidden) banner(cv, p, L, hidden, c.a, c.b);
  else if (k == K_RAIL) {
    if (okc) num(u, sizeof u, cmd, 0, true); else snprintf(u, sizeof u, "N/A");
    if (ok && okc) { num(b, sizeof b, v - cmd, 0, true); snprintf(w, sizeof w, "%s%s", v - cmd >= 0.5f ? "+" : "", b); } else snprintf(w, sizeof w, "--");
    const Cell q[2] = {{"CMD", u, WHITE, true}, {"DIFF", w, (uint16_t)(st == ALARM ? YEL : WHITE), false}}; cell2(cv, q, bg);
  } else {
    Cell q = {"PEAK", w, WHITE, false};
    if (k == K_EGT) num(w, sizeof w, p.peak[V_EGT], 0);
    else if (k == K_BOOST) {
      q.label = "EBP"; if (has(p, V_EBP)) { num(u, sizeof u, p.val[V_EBP], 0); snprintf(w, sizeof w, "%s PSI", u); } else snprintf(w, sizeof w, "--");
      if (!(p.flags & F_EBP_SUPPORTED)) snprintf(w, sizeof w, "N/A");
    } else if (flip) { q.label = "BRAKE"; if (has(p, V_BRAKE_HP)) num(u, sizeof u, p.val[V_BRAKE_HP], 0); else snprintf(u, sizeof u, "--"); snprintf(w, sizeof w, "%s HP", u); }
    else if (k == K_LOAD) { q.label = "PEDAL"; q.mark = true; if (okc) { num(u, sizeof u, cmd, 0); snprintf(w, sizeof w, "%s%%", u); } else snprintf(w, sizeof w, "N/A"); }
    else { bool iat = k == K_IAT; q.label = iat ? "LIMIT" : "LOW LIMIT"; q.c = GREY; num(u, sizeof u, iat ? z.warn : z.low, iat ? 0 : 1); snprintf(w, sizeof w, iat ? "%s " DEG_F : "%s V", u); }
    cell1(cv, flip, q, bg);
  }
  if (L.role == 3) pages(cv, p.util_page);
  foot(cv, L, flip, f, nf);
}

// ------------------------------------------------------------------ pitch and roll
static float lim(float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }     // not-a-number gives lo
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const char* al = rail_alarm(p); bool ok = L.imu_ok; float pv = L.pitch, rv = L.roll;
  gfx_clear(cv, BLACK); cap(cv, p, L, false, "PITCH / ROLL");
  for (int i = 0; i < 12; i++) {                                 // roll lamps, 5 degrees each, lighting outwards from the middle
    bool on = ok && ((i >= 6 && rv >= (i - 6) * 5 + 2.5f) || (i < 6 && -rv >= (5 - i) * 5 + 2.5f));
    para(cv, 96 + i * 24 + 2, 62, 96 + (i + 1) * 24 - 2, 84, on ? VIO : UNLIT);
  }
  rect(cv, 238, 56, 242, 90, WHITE);
  if (!ok) {
    rect(cv, 0, 148, 480, 300, PANEL); mid(cv, 240, 148, 300, "TILT N/A", W74, GREY);
    if (al) banner(cv, p, L, al, 332, 376); else mid(cv, 240, 318, 346, "NO TILT SENSOR", L20, GREY);
  } else {
    const float y0 = 98, y1 = 194, yc = 146; float t = tanf(lim(rv, -60, 60) * 0.0174532925f), hy = yc + lim(pv * 2.2f, -40, 40), a = hy - 240 * t, b = hy + 240 * t;
    rect(cv, 0, y0, 480, y1, DEEP);
    static GfxClip k; gfx_clip_all(k); gfx_clip_rect(k, 0, y0, 480, y1); cv.clip = &k;
    const float g[8] = {0, a, 480, b, 480, 900, 0, 900}, h[8] = {0, a - 2.5f, 480, b - 2.5f, 480, b + 2.5f, 0, a + 2.5f};
    gfx_poly(cv, g, 4, gfx_solid(HEX(0x212029))); gfx_poly(cv, h, 4, gfx_solid(WHITE)); cv.clip = nullptr;
    rect(cv, 120, yc - 4, 196, yc + 4, BLACK); rect(cv, 123, yc - 2.5f, 193, yc + 2.5f, YEL); rect(cv, 284, yc - 4, 360, yc + 4, BLACK); rect(cv, 287, yc - 2.5f, 357, yc + 2.5f, YEL);
    rect(cv, 234, yc - 6, 246, yc + 6, BLACK); rect(cv, 236, yc - 4, 244, yc + 4, YEL);      // the truck
    rect(cv, 238, 202, 242, 322, UNLIT);
    for (int i = 0; i < 2; i++) {
      char u[16], s[20]; float q = i ? rv : pv, xc = i ? 348 : 132; num(u, sizeof u, q, 1); snprintf(s, sizeof s, "%s%s\x7f", u[0] == '-' ? "" : "+", u);
      int z = 4; while (z < N_BIG - 1 && wid(s, BIG[z], TX_MONO) + BIG[z].cap * SL > 201) z++;
      mid(cv, xc, 203, 229, i ? "ROLL" : "PITCH", L20, GREY); tx(cv, xc, 315, s, BIG[z], WHITE, AL_CENTER, TX_MONO);
    }
    if (al) banner(cv, p, L, al, 332, 376); else mid(cv, 240, 330, 374, "HOLD = SET LEVEL", L20, GREY);
  }
  pages(cv, UP_TILT); foot_tags(cv, p, L);
}

// ------------------------------------------------------------------ peaks
struct Item { const char* name; char v[24]; };
static void item(Item& r, const char* name, float v, int dec, bool commas, const char* unit) { char u[16]; num(u, sizeof u, v, dec, commas); r.name = name; snprintf(r.v, sizeof r.v, "%s %s", u, unit); }
static void rows(Canvas& cv, const Item* r, int n, float y, float h, float xl, float xr, const Face& f) {
  for (int i = 0; i < n; i++, y += h) {
    if (!(i & 1)) rect(cv, 0, y, 480, y + h - 4, PANEL);
    mid(cv, xl, y, y + h - 4, r[i].name, L21, GREY, AL_LEFT); mid(cv, xr, y, y + h - 4, r[i].v, f, WHITE, AL_RIGHT, TX_MONO);
  }
}
// The last two minutes as columns of 3 seconds (the highest of the three), newest at the right. Over the warning limit: yellow.
static void graph(Canvas& cv, const UiLocal& L, float y0, float y1, float hi, float warn, float alarm) {
  const float x0 = 72, x1 = 408, w = 8.4f; int n = L.hist_n > UI_HIST_N ? UI_HIST_N : L.hist_n;
  auto Y = [&](float v) { return y1 - (y1 - y0) * ui_frac(v, 0, hi); };
  rect(cv, x0, y0, x1, y1, PANEL);
  if (n >= 2) {
    static float col[40]; int m = 0, back = 0, take = L.hist_head % 3; if (take <= 0) take = 3;    // groups stay together while time moves on
    while (back < n && m < 40) {
      float top = -1e9f; for (int i = 0; i < take && back < n; i++, back++) { float v = L.hist[((L.hist_head - 1 - back) % UI_HIST_N + UI_HIST_N) % UI_HIST_N]; if (v > top) top = v; }
      col[m++] = top; take = 3;
    }
    for (int pass = 0; pass < 2; pass++) {
      gfx_begin(); for (int i = 0; i < m; i++) if ((col[i] >= warn) == (pass == 1)) { float x = x1 - (i + 1) * w, y = Y(col[i]); gfx_move(x + 1, y); gfx_to(x + w - 1, y); gfx_to(x + w - 1, y1); gfx_to(x + 1, y1); }
      gfx_fill(cv, gfx_solid(pass ? YEL : VIO));
    }
  }
  float y = Y(warn); rect(cv, x0, y - 1.5f, x1, y + 1.5f, YEL); y = Y(alarm);
  gfx_begin(); for (int x = 72; x < 397; x += 18) { gfx_move(x, y - 1.5f); gfx_to(x + 12, y - 1.5f); gfx_to(x + 12, y + 1.5f); gfx_to(x, y + 1.5f); } gfx_fill(cv, gfx_solid(WHITE));
  if (n < 2) { rect(cv, 160, y1 - 40, 320, y1 - 8, BLACK); mid(cv, 240, y1 - 40, y1 - 8, "COLLECTING", L20, WHITE); }
}
static void peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const float* P = p.peak; char t[16], n[24]; gfx_clear(cv, BLACK); cap(cv, p, L, false, L.role == 1 ? "EGT PEAK" : "PEAKS"); bool b;
  if (L.role == 1) {
    num(t, sizeof t, P[V_EGT], 0); const Face* f = &P96; if (wid(t, P96, TX_MONO) > 250) f = &BIG[6];       // nonsense values only
    float w = wid(t, *f, TX_MONO), x = 240 - (w + 12 + wid(DEG_F, U28)) * 0.5f;
    tx(cv, x + w * 0.5f, 164, t, *f, WHITE, AL_CENTER, TX_MONO); tx(cv, x + w + 20, 164, DEG_F, U28, GREY, AL_LEFT);
    graph(cv, L, 182, 290, 2000, p.set_val[S_EGT_WARN], p.set_val[S_EGT_ALARM]);
    mid(cv, 72, 296, 318, "-2 MIN", L20, GREY, AL_LEFT); mid(cv, 408, 296, 318, "NOW", L20, GREY, AL_RIGHT); rect(cv, 0, 326, 480, 374, PANEL);
    if (has(p, V_EGT) && (p.flags & F_EGT_PROBE)) { num(t, sizeof t, p.val[V_EGT], 0); snprintf(n, sizeof n, "%s " DEG_F, t); } else snprintf(n, sizeof n, "--");
    float lw = wid("NOW", L21); x = 240 - (lw + 14 + wid(n, N30, TX_MONO)) * 0.5f;
    mid(cv, x, 326, 374, "NOW", L21, GREY, AL_LEFT); mid(cv, x + lw + 14, 326, 374, n, N30, WHITE, AL_LEFT, TX_MONO);
    b = list_banner(cv, p, L, 382, 412);                         // no room at the top: it takes the place of the hint
  } else if (L.role == 2) {
    Item r[3]; item(r[0], "BOOST", P[V_BOOST], 1, false, "PSI"); item(r[1], "EBP", P[V_EBP], 1, false, "PSI"); item(r[2], "BRAKE", P[V_BRAKE_HP], 0, false, "HP");
    if (!(p.flags & F_EBP_SUPPORTED)) snprintf(r[1].v, sizeof r[1].v, "N/A");
    rows(cv, r, 3, 62, 44, 92, 388, N26); graph(cv, L, 206, 334, 40, p.set_val[S_BOOST_WARN], p.set_val[S_BOOST_ALARM]);
    mid(cv, 72, 341, 363, "-2 MIN", L20, GREY, AL_LEFT); mid(cv, 408, 341, 363, "NOW", L20, GREY, AL_RIGHT);
    b = list_banner(cv, p, L, 382, 412);
  } else {
    Item r[5]; item(r[0], "RAIL", P[V_FRP_ACT], 0, true, "PSI"); item(r[1], "RAIL CMD", P[V_FRP_CMD], 0, true, "PSI"); item(r[2], "LOAD", P[V_LOAD], 0, false, "%");
    item(r[3], "INTAKE AIR", P[V_IAT], 0, false, DEG_F); item(r[4], "BATT MIN", P[V_BATT], 1, false, "V");
    if (list_banner(cv, p, L, 58, 92)) rows(cv, r, 5, 100, 55, 62, 418, N30); else rows(cv, r, 5, 72, 61, 84, 396, N33);
    b = false;
  }
  if (!b) mid(cv, 240, 388, 414, L.role == 1 ? "HOLD = RESET PEAK" : "HOLD = RESET PEAKS", L20, GREY);
  foot_tags(cv, p, L);
}

// ------------------------------------------------------------------ settings
static const char* gauge_name(int role) { return role == 1 ? "EGT" : role == 2 ? "BOOST / EXH BRAKE" : "UTILITY"; }
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int N = g3_settings_count(L.role), cur = ui_setting_sel(p, L.role), n = N < 3 ? N : 3, top = cur - 1; if (top > N - n) top = N - n;
  if (top < 0) top = 0;
  gfx_clear(cv, BLACK); cap(cv, p, L, false, "SETTINGS"); if (!list_banner(cv, p, L, 58, 92)) mid(cv, 240, 60, 86, gauge_name(L.role), L20, GREY);
  float y0 = n == 3 ? 98 : 132; bool ed = false, look = false;
  for (int j = 0; j < n; j++, y0 += 74) {
    UiSetting s = ui_setting(p, L.role, top + j); bool sel = s.selected, e = s.editing; float y1 = y0 + 68; if (sel) { ed = e; look = s.is_look; }
    uint16_t ink = e ? BLACK : sel ? WHITE : SOFT, lab = e ? BLACK : sel ? WHITE : GREY; const Face& f = sel ? N40 : N32;
    rect(cv, 0, y0, 480, y1, e ? WHITE : sel ? VIO : PANEL); mid(cv, e ? 44 : 54, y0, y1, s.name, L21, lab, AL_LEFT);
    float x = 426; if (s.unit[0]) { tx(cv, 426, (y0 + y1 + f.cap) * 0.5f, s.unit, L21, lab, AL_RIGHT); x = 418 - wid(s.unit, L21); }
    mid(cv, x, y0, y1, s.value, f, ink, AL_RIGHT, TX_MONO);
  }
  if (N > n) steps(cv, N, cur, 410, 418);
  mid(cv, 240, 334, 360, ed ? "TURN = ADJUST   CLICK = SAVE" : "TURN = SCROLL   CLICK = EDIT", L20, WHITE);
  if (ed || !look) mid(cv, 240, 370, 396, ed ? "HOLD = CANCEL" : "START VALUES, NOT SPECS", L20, GREY);
  foot_tags(cv, p, L);
}

static void no_signal(Canvas& cv, const UiLocal& L, int role) {
  char t[12]; snprintf(t, sizeof t, "GAUGE %d", role); gfx_clear(cv, BLACK);
  rect(cv, 0, 0, 480, 52, VIO); mid(cv, 240, 22, 48, t, N22, WHITE);
  for (int i = 0; i < 20; i++) para(cv, 77.5f + i * 16.4f, 79, 74.5f + (i + 1) * 16.4f, 106, UNLIT);
  mid(cv, 240, 113, 139, gauge_name(role), L20, GREY); rect(cv, 0, 152, 480, 296, PANEL); mid(cv, 240, 152, 296, "NO SIGNAL", W84, WHITE);
  mid(cv, 240, 312, 338, "NO DATA FROM HUB FOR 1 S", L20, GREY); mid(cv, 240, 348, 374, "CHECK HUB POWER", L20, WHITE);
  para(cv, 226, 392, 254, 406, ui_blink(L, 1000) ? WHITE : MID);       // alive: this display still draws
}

void look_race_dash(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (!L.link_ok) no_signal(cv, L, g + 1);
  else if (p.page[g] == PAGE_SETTINGS) settings(cv, p, L);
  else if (p.page[g] == PAGE_PEAK) peaks(cv, p, L);
  else if (g == 0) main_page(cv, K_EGT, p, L);
  else if (g == 1) main_page(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else main_page(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
