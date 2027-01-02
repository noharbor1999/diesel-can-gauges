// look_blackout.cpp - BLACKOUT: black face, one fine line, one bead, one very large light number.
// Rule of the whole look: LINE WEIGHT = SEVERITY.
//   quiet   : grey hairline, white bead, light white number
//   warning : the travelled line becomes a thick amber band, the number goes amber and heavier, one word appears
//   alarm   : the face itself turns amber and everything on it is heavy black. In the dark half of the blink the same
//             drawing is amber on black, so nothing moves and the cab does not flash fully on and off
//   muted   : the amber drains out, only its outline is left, with a crossed-out bell
// Selected  : closed white ring at the very edge. Nothing else uses that ring.
// Colour-blind safe: amber is the only colour. State = weight + word + shape.
#include "looks.h"
#include "fonts_blackout.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HEX(h) RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)
#define BLACK 0x0000
#define WHITE 0xFFFF
#define SOFT  HEX(0xc9c9ce)
#define DIM   HEX(0x96969c)     // smallest grey for text: 7:1 on black
#define HAIR  HEX(0x5c5c62)     // lines only, never text
#define ZONE  HEX(0x7c7c83)
#define RULE  HEX(0x3a3a3f)
#define AMBER HEX(0xffae1a)

static const float C = 240, R = 216;             // the one scale radius
static const float A0 = 125, SPAN = 290;         // scale start and sweep. The gap at the bottom holds the scale ends
#define MINUS "\x80"
#define DEG_F "\x7f" "F"

enum State { QUIET = 0, WARN, ALARM, MUTED };

// ------------------------------------------------------------------ text
static void T(Canvas& cv, float x, float y, const char* s, const Font& f, uint16_t c, float track = 0, int al = AL_CENTER) { gfx_textf(cv, f, x, y, s, c, al, track); }
static void swap_minus(char* s) { for (; *s; s++) if (*s == '-') *s = MINUS[0]; }

enum { ICON_NONE = 0, ICON_BELL, ICON_TRI };
struct Piece { const char* s; const Font* f; uint16_t c; uint8_t icon; };
static void tri(Canvas& cv, float x, float y, float s, float deg, uint16_t c);
static void bell_off(Canvas& cv, float x, float y, uint16_t c, uint16_t bg);
// Several pieces on one baseline, centred as a group. Empty pieces take no room.
static void run(Canvas& cv, float y, const Piece* p, int n, float gap = 10, uint16_t bg = BLACK) {
  float w = 0; int k = 0;
  for (int i = 0; i < n; i++) { if (!p[i].icon && !p[i].s[0]) continue; w += p[i].icon == ICON_BELL ? 26 : p[i].icon ? 16 : gfx_textf_w(*p[i].f, p[i].s, 1); k++; }
  float x = C - (w + gap * (k - 1)) / 2;
  for (int i = 0; i < n; i++) {
    if (p[i].icon == ICON_BELL) { bell_off(cv, x, y, p[i].c, bg); x += 26 + gap; }
    else if (p[i].icon == ICON_TRI) { tri(cv, x + 16, y - 9, 15, 0, p[i].c); x += 16 + gap; }
    else if (p[i].s[0]) { T(cv, x, y, p[i].s, *p[i].f, p[i].c, 1, AL_LEFT); x += gfx_textf_w(*p[i].f, p[i].s, 1) + gap; }
  }
}
#define RUN(cv, y, gap, bg, ...) do { const Piece pp_[] = {__VA_ARGS__}; run(cv, y, pp_, (int)(sizeof pp_ / sizeof pp_[0]), gap, bg); } while (0)

// The number: the largest font of its weight that fits. cy = middle of the digits.
struct Size { const Font* f; int cap; };
static const Size LIGHT[] = {{&BK_L140, 140}, {&BK_L132, 132}, {&BK_L112, 112}, {&BK_L92, 92}, {&BK_L78, 78}};
static const Size MID[]   = {{&BK_M140, 140}, {&BK_M129, 129}, {&BK_M76, 76}};
static const Size HEAVY[] = {{&BK_H140, 140}, {&BK_H130, 130}, {&BK_H108, 108}, {&BK_H88, 88}};
static void big(Canvas& cv, const char* s, float cy, const Size* z, int n, uint16_t c, float maxw) {
  int i = 0; while (i < n - 1 && gfx_textf_w(*z[i].f, s) > maxw + 1) i++;
  T(cv, C, cy + z[i].cap * 0.5f, s, *z[i].f, c);
}

// ------------------------------------------------------------------ lines
static float ang(float v, float lo, float hi) { return A0 + SPAN * ui_frac(v, lo, hi); }
static void band(Canvas& cv, float a0, float a1, float w, uint16_t c) { if (a1 - a0 > 0.15f) gfx_sector(cv, C, C, R + 1 - w, R + 1, a0, a1, gfx_solid(c)); }
static void hollow(Canvas& cv, float a0, float a1, float w, uint16_t c, uint16_t bg) {   // the same band, emptied
  if (a1 - a0 < 1.2f) return;
  float e = 2 / R * 57.29578f; gfx_sector(cv, C, C, R + 1 - w, R + 1, a0, a1, gfx_solid(c)); gfx_sector(cv, C, C, R + 3 - w, R - 1, a0 + e, a1 - e, gfx_solid(bg));
}
static void radial(Canvas& cv, float a, float r0, float r1, float w, uint16_t c) {
  float x, y, u, v; gfx_polar(C, C, r0, a, &x, &y); gfx_polar(C, C, r1, a, &u, &v); gfx_seg(cv, x, y, u, v, w, c);
}
static void ticks(Canvas& cv, float a0, float a1, float r0, float r1, float w, uint16_t c) {   // all in one path
  const float step = 3.625f * 0.0174532925f; int n = (int)((a1 - a0 + 0.01f) / 3.625f); if (a1 < a0) return;
  float s = sinf(a0 * 0.0174532925f), k = cosf(a0 * 0.0174532925f), ds = sinf(step), dk = cosf(step), h = w * 0.5f;
  gfx_begin();
  for (int i = 0; i <= n; i++) {
    gfx_move(C + r0 * k + h * s, C + r0 * s - h * k); gfx_to(C + r1 * k + h * s, C + r1 * s - h * k);
    gfx_to(C + r1 * k - h * s, C + r1 * s + h * k); gfx_to(C + r0 * k - h * s, C + r0 * s + h * k); gfx_close();
    float t = k * dk - s * ds; s = s * dk + k * ds; k = t;
  }
  gfx_fill(cv, gfx_solid(c));
}
static void chord(Canvas& cv, float y, float w, float r, uint16_t c) { float h = sqrtf(r * r - (y - C) * (y - C)); gfx_box(cv, C - h, y - w / 2, 2 * h, w, gfx_solid(c)); }
static void tri(Canvas& cv, float x, float y, float s, float deg, uint16_t c) {    // tip at x,y, pointing along deg
  float p[6] = {x, y}; gfx_polar(x, y, s * 1.25f, deg + 153, p + 2, p + 3); gfx_polar(x, y, s * 1.25f, deg + 207, p + 4, p + 5); gfx_poly(cv, p, 3, gfx_solid(c));
}
static void disc(Canvas& cv, float x, float y, float r, uint16_t c) { gfx_dot(cv, x, y, r, gfx_solid(c)); }
static void bell_off(Canvas& cv, float x, float y, uint16_t c, uint16_t bg) {
  float p[2 * 14] = {x + 3, y - 3, x + 23, y - 3, x + 20, y - 7}; int n = 3;
  for (int i = 0; i <= 8; i++, n++) gfx_polar(x + 13, y - 14, 7, -22.5f * i, &p[2 * n], &p[2 * n + 1]);
  p[2 * n] = x + 6; p[2 * n + 1] = y - 7; n++;
  gfx_stroke(cv, p, n, 2.4f, c, true);
  gfx_seg(cv, x + 10, y + 1, x + 16, y + 1, 2.4f, c);
  gfx_seg(cv, x + 2, y - 25, x + 27, y + 2, 7, bg); gfx_seg(cv, x + 1, y - 24, x + 25, y + 1, 2.6f, c);
}

// ------------------------------------------------------------------ furniture
static void ends(Canvas& cv, const char* lo, const char* hi, uint16_t c) { T(cv, 152, 434, lo, BK_24, c, 0, AL_LEFT); T(cv, 328, 434, hi, BK_24, c, 0, AL_RIGHT); }
static void pages(Canvas& cv, int cur, uint16_t c, uint16_t on) {                 // five short pieces of the ring itself
  for (int i = 0; i < UP_COUNT; i++) {
    float a = 90 + ((UP_COUNT - 1) * 0.5f - i) * 4.3f;
    if (i == cur) gfx_sector(cv, C, C, R - 4, R + 3, a - 1.5f, a + 1.5f, gfx_solid(on)); else gfx_sector(cv, C, C, R - 1, R + 1, a - 1.3f, a + 1.3f, gfx_solid(c));
  }
}
static bool toast(Canvas& cv, const UiLocal& L, float y = 403) {
  if (!ui_toast(L)) return false;
  float w = gfx_textf_w(BK_24B, L.toast, 1) + 28; gfx_rbox(cv, C - w / 2, y - 26, w, 34, 17, gfx_solid(WHITE)); T(cv, C, y, L.toast, BK_24B, BLACK, 1);
  return true;
}
static const char* tags(const G3Packet& p) {
  bool can = p.flags & F_CAN_OK;
  if (p.flags & F_SWEEP) return can ? "TEST SWEEP" : "TEST SWEEP / NO CAN";
  if (p.flags & F_TEST_MODE) return can ? "TEST" : "TEST / NO CAN";
  return can ? "" : "NO CAN";
}
static void tag(Canvas& cv, const G3Packet& p, const UiLocal& L, uint16_t c, float y = 403) {
  const char* t = tags(p); if (!t[0] || ui_toast(L)) return;
  float n = gfx_textf_w(BK_24B, t, 1) + 22; gfx_rbox_line(cv, C - n / 2, y - 24, n, 31, 0, 2, c); T(cv, C, y, t, BK_24B, c, 1);
}
static void hint(Canvas& cv, const UiLocal& L, float y, const char* t) { if (!toast(cv, L, y)) T(cv, C, y, t, BK_24, DIM); }
static void selected(Canvas& cv, const G3Packet& p, const UiLocal& L, bool on_amber = false) {
  if (!ui_selected(p, L)) return;
  if (on_amber) gfx_sector(cv, C, C, 224, 243, 0, 360, gfx_solid(BLACK));
  gfx_circle(cv, C, C, 229.5f, 5, WHITE);
}

// An alarm that the page does not show itself: the top of the face fills (muted: only outlined).
static void segment(Canvas& cv, float r, float y, uint16_t c) {
  float b = asinf((C - y) / r) * 57.29578f; gfx_begin(); gfx_arc_to(C, C, r, b - 180, -b); gfx_fill(cv, gfx_solid(c));
}
static void cap(Canvas& cv, const G3Packet& p, const UiLocal& L, const char* text, float y = 112, bool list = false) {
  const float r = R - 12; bool muted = p.flags & F_MUTED, lit = !muted && ui_blink(L);
  if (lit) segment(cv, r, y, AMBER); else { segment(cv, r + 1.25f, y + 1.25f, AMBER); segment(cv, r - 1.25f, y - 1.25f, BLACK); }
  if (muted) { RUN(cv, y - 16, 10, BLACK, {"", nullptr, AMBER, ICON_BELL}, {text, &BK_30B, AMBER, 0}); return; }
  uint16_t c = lit ? BLACK : AMBER;
  if (list && (p.flags & F_TEST_MODE)) { char b[24]; snprintf(b, sizeof b, "TEST: %s", text); T(cv, C, y - 13, b, BK_24B, c); }
  else T(cv, C, y - 15, text, y > 110 ? BK_38H : BK_32H, c, 1);
}
static const char* rail_alarm(const G3Packet& p) { return p.alarms & A_FRP_LOW ? "RAIL LOW" : p.alarms & A_FRP_MM ? "RAIL LAG" : nullptr; }
static const char* gauge_alarm(const G3Packet& p, int role) {      // for the list pages
  if (role == 1) return p.alarms & A_EGT_ALARM ? "EGT HIGH" : nullptr;
  if (role == 2) return p.alarms & A_BOOST_ALARM ? "BOOST HIGH" : p.alarms & A_EBP_ALARM ? "EBP HIGH" : nullptr;
  return rail_alarm(p);
}
static void tag_top(Canvas& cv, const G3Packet& p, bool banner) { if (!banner) T(cv, C, 64, tags(p), BK_24B, WHITE); }

// ------------------------------------------------------------------ the main page of every value
enum Kind { K_EGT, K_BOOST, K_BRAKE, K_RAIL, K_LOAD, K_IAT, K_BATT };
struct Zone { float a, b, w; };                     // part of the scale that is drawn heavier
struct Scale { int v, v2; const char *label, *brief, *unit, *lo_s, *hi_s; float lo, hi; int dec; };
static const Scale SC[] = {
  {V_EGT, -1, "EGT", "EGT", DEG_F, "0", "2000", 0, 2000, 0},
  {V_BOOST, -1, "BOOST", "BOOST", "PSI", "0", "40", 0, 40, 1},
  {V_EBP, -1, "EXHAUST BRAKE", "EXH BRAKE", "PSI", "0", "80", 0, 80, 1},
  {V_FRP_ACT, V_FRP_CMD, "RAIL PRESSURE", "RAIL", "PSI", "0", "30K", 0, 30000, 0},
  {V_LOAD, V_PEDAL, "ENGINE LOAD", "ENGINE LOAD", "%", "0", "100", 0, 100, 0},
  {V_IAT, -1, "INTAKE AIR", "INTAKE AIR", DEG_F, "0", "250", 0, 250, 0},
  {V_BATT, -1, "BATTERY", "BATTERY", "VOLTS", "10", "16", 10, 16, 1},
};
#define RAIL_ZONE 27000.f                            // high zone, a reference and not a limit that the driver sets
static int zones(Kind k, const G3Packet& p, Zone* z) {   // limits come from the driver's own settings
  const float* s = p.set_val; float hi = SC[k].hi, w = 0, a = 0;
  switch (k) {
    case K_EGT: w = s[S_EGT_WARN]; a = s[S_EGT_ALARM]; break;
    case K_BOOST: w = s[S_BOOST_WARN]; a = s[S_BOOST_ALARM]; break;
    case K_BRAKE: w = s[S_EBP_WARN]; a = s[S_EBP_ALARM]; break;
    case K_RAIL: z[0] = {RAIL_ZONE, hi, 9}; return 1;
    case K_IAT: z[0] = {s[S_IAT_WARN], hi, 4}; return 1;
    case K_BATT: z[0] = {SC[k].lo, s[S_BATT_LOW], 4}; return 1;
    default: return 0;
  }
  if (w > a) w = a;                                   // warning set above the alarm: only the alarm zone is left
  z[0] = {w, a, 4}; z[1] = {a, hi, 9}; return 2;
}
static State level(Kind k, const G3Packet& p, const char** word) {
  uint32_t a = p.alarms; State st = QUIET; *word = "";
  auto two = [&](uint32_t al, uint32_t wa) { if (a & al) { st = ALARM; *word = "HIGH"; } else if (a & wa) { st = WARN; *word = "WARN"; } };
  if (k == K_EGT) two(A_EGT_ALARM, A_EGT_WARN);
  else if (k == K_BOOST) two(A_BOOST_ALARM, A_BOOST_WARN);
  else if (k == K_BRAKE) two(A_EBP_ALARM, A_EBP_WARN);
  else if (k == K_RAIL) { if (a & A_FRP_LOW) { st = ALARM; *word = "LOW"; } else if (a & A_FRP_MM) { st = ALARM; *word = "LAG"; } }
  else if (k == K_IAT && (a & A_IAT_WARN)) { st = WARN; *word = "HOT"; }
  else if (k == K_BATT && (a & A_BATT_LOW)) { st = WARN; *word = "LOW"; }
  return st == ALARM && (p.flags & F_MUTED) ? MUTED : st;
}
static void lab(Canvas& cv, const char* label, const char* unit, float y, bool strong) {
  RUN(cv, y, 12, BLACK, {label, strong ? &BK_26B : &BK_26, (uint16_t)(strong ? WHITE : SOFT), 0}, {unit, &BK_24, DIM, 0});
}

static void gauge(Canvas& cv, Kind k, const G3Packet& p, const UiLocal& L) {
  const Scale& S = SC[k]; float v = p.val[S.v], lo = S.lo, hi = S.hi; bool ok = ui_valid(p, S.v), brake = k == K_BRAKE;
  const char* word; State st = ok ? level(k, p, &word) : QUIET; if (!ok) word = "";
  bool alarm = st == ALARM, warn = st == WARN, muted = st == MUTED, heavy = alarm;
  bool lit = alarm && ui_blink(L);                                    // bright half of the blink
  uint16_t bg = lit ? AMBER : BLACK, ink = lit ? BLACK : alarm ? AMBER : WHITE, sub = alarm ? ink : SOFT, dim = alarm ? ink : DIM;
  gfx_clear(cv, bg);

  // an alarm on a value that this page does not show
  const char* hidden = nullptr;
  if (k == K_BOOST && (p.alarms & A_EBP_ALARM)) hidden = "EBP HIGH";
  else if (brake && (p.alarms & A_BOOST_ALARM)) hidden = "BOOST HIGH";
  else if (k >= K_LOAD) hidden = rail_alarm(p);
  const char* banner = st == ALARM || st == MUTED ? nullptr : hidden;  // with an own alarm it goes in the line below the number

  // the scale: a hairline that gets heavier where the value must not go
  Zone z[2]; int nz = zones(k, p, z); uint16_t hair = alarm ? ink : HAIR;
  if (brake) ticks(cv, A0, ang(z[0].a, lo, hi) - 1, R - 9, R + 1, 2, hair); else band(cv, A0, A0 + SPAN, 2, hair);
  for (int i = 0; i < nz; i++) band(cv, ang(z[i].a, lo, hi) + 0.5f, ang(z[i].b, lo, hi) - (z[i].b < hi ? 0.5f : 0), z[i].w, alarm ? ink : ZONE);

  // the travelled part
  float av = ok ? ang(v, lo, hi) : A0, cmd = S.v2 >= 0 ? p.val[S.v2] : 0; bool okc = S.v2 >= 0 && ui_valid(p, S.v2);
  bool gap = k == K_RAIL && st >= ALARM && okc; uint16_t gc = alarm ? ink : AMBER;
  if (ok) {
    if (alarm) { if (brake) ticks(cv, A0, av, R - 17, R + 1, 7, ink); else band(cv, A0, av, 16, ink); }
    else if (warn) { if (brake) ticks(cv, A0, av, R - 13, R + 1, 4.5f, AMBER); else band(cv, A0, av, 9, AMBER); }
    else if (muted) { gfx_sector(cv, C, C, R - 12, R + 4, A0, av, gfx_solid(BLACK)); hollow(cv, A0, av, 11, AMBER, BLACK); }
    else if (brake) ticks(cv, A0, av, R - 13, R + 1, 3, WHITE); else band(cv, A0, av, 3, SOFT);
    if (gap && cmd > v) gfx_sector(cv, C, C, R - 15, R - 11, av, ang(cmd, lo, hi), gfx_solid(gc));   // how far behind
  }
  float x, y;
  if (okc) { float a = ang(cmd, lo, hi); gfx_polar(C, C, R - 13, a, &x, &y); tri(cv, x, y, 15, a, gap ? gc : ink); }

  // the one bright mark
  if (ok) {
    gfx_polar(C, C, R, av, &x, &y);
    if (brake) { radial(cv, av, R - 24, R + 8, 17, bg); radial(cv, av, R - 22, R + 6, 8, warn || muted ? AMBER : ink); }
    else if (alarm) { disc(cv, x, y, 17, bg); disc(cv, x, y, 12, ink); }
    else if (warn) { disc(cv, x, y, 18, BLACK); disc(cv, x, y, 12.5f, AMBER); }
    else if (muted) { disc(cv, x, y, 14, BLACK); gfx_circle(cv, x, y, 8.5f, 3, AMBER); }
    else { disc(cv, x, y, 14, BLACK); disc(cv, x, y, 9, WHITE); }
  }
  if (brake) for (int i = 0; i < 2; i++) chord(cv, i ? 326 : 154, alarm ? 6 : warn ? 4 : 2, R - 34, alarm ? ink : warn || muted ? AMBER : SOFT);   // two rules clamp the number

  // label and state word
  float ly = brake ? 138 : 146;
  if (banner) cap(cv, p, L, banner);
  if (alarm) { char t[28]; snprintf(t, sizeof t, "%s %s", k == K_RAIL ? "RAIL" : brake ? "BRAKE" : S.label, word); T(cv, C, brake ? 136 : 126, t, BK_48H, ink); }
  else if (!ok) {
    const char* t = k == K_EGT && !(p.flags & F_EGT_PROBE) ? "CHECK PROBE" : (p.flags & F_CAN_OK) || k == K_EGT ? "NO DATA" : "NO CAN DATA";
    lab(cv, S.label, S.unit, ly, brake); T(cv, C, 318, t, BK_28, SOFT, 2);
  } else if (muted) {
    lab(cv, S.brief, S.unit, 99, brake);
    RUN(cv, brake ? 140 : 143, 10, BLACK, {word, &BK_30B, AMBER, 0}, {"", nullptr, AMBER, ICON_BELL}, {"MUTED", &BK_30, AMBER, 0});
  } else if (warn && banner) RUN(cv, ly, 12, BLACK, {S.brief, &BK_26, SOFT, 0}, {S.unit, &BK_24, DIM, 0}, {word, &BK_30B, AMBER, 0});
  else if (warn) { lab(cv, S.brief, S.unit, 99, brake); T(cv, C, brake ? 142 : 145, word, BK_42, AMBER, 3); }
  else lab(cv, S.label, S.unit, ly, brake);

  // the number
  if (!ok) { gfx_box(cv, 160, 238, 62, 4, gfx_solid(DIM)); gfx_box(cv, 258, 238, 62, 4, gfx_solid(DIM)); }
  else {
    char b[20]; ui_num(b, sizeof b, v, S.dec, k == K_RAIL); swap_minus(b);
    bool four = k == K_RAIL && v >= 999.5f && v < 9999.5f; float cy = four ? 232 : C, mw = k == K_RAIL ? 346 : 370;   // the comma hangs below, so lift it
    if (heavy) big(cv, b, cy, HEAVY, 4, ink, mw); else if (warn) big(cv, b, cy, MID, 3, AMBER, mw); else big(cv, b, cy, LIGHT, 5, WHITE, mw);
  }

  // one line below it
  const Font *kf = heavy ? &BK_24B : &BK_24, *vf = heavy ? &BK_30B : &BK_30; char t[20], u[24]; float y2 = brake || !ok ? 362 : 352;
  if (k == K_EGT) { ui_num(t, sizeof t, p.peak[V_EGT], 0); RUN(cv, 352, 10, bg, {"PEAK", kf, dim, 0}, {t, vf, sub, 0}); }
  else if (k == K_BOOST || brake) {
    bool own = st >= ALARM && hidden;                                 // both values in alarm: the other one goes here
    if (k == K_BOOST) {
      if (!(p.flags & F_EBP_SUPPORTED)) snprintf(t, sizeof t, "N/A"); else if (ui_valid(p, V_EBP)) ui_num(t, sizeof t, p.val[V_EBP], 0); else snprintf(t, sizeof t, "--");
      RUN(cv, y2, 10, bg, {"EBP", kf, dim, 0}, {t, vf, sub, 0}, {own ? "HIGH" : "", &BK_30B, alarm ? ink : AMBER, 0});
    } else if (own) { ui_num(t, sizeof t, p.val[V_BOOST], 1); RUN(cv, y2, 10, bg, {"BOOST", kf, dim, 0}, {t, vf, sub, 0}, {"HIGH", &BK_30B, alarm ? ink : AMBER, 0}); }
    else {
      if (ui_valid(p, V_BRAKE_HP)) ui_num(t, sizeof t, p.val[V_BRAKE_HP], 0); else snprintf(t, sizeof t, "--");
      RUN(cv, y2, 10, bg, {"BRAKE", kf, dim, 0}, {t, heavy ? &BK_32H : &BK_32, ink, 0}, {"HP", kf, dim, 0});
    }
  } else if (k == K_RAIL || k == K_LOAD) {
    uint16_t tc = gap ? gc : ink;
    if (!okc) snprintf(u, sizeof u, "N/A"); else { ui_num(t, sizeof t, cmd, 0, k == K_RAIL); snprintf(u, sizeof u, k == K_RAIL ? "%s" : "%s%%", t); }
    RUN(cv, gap ? 339 : k == K_RAIL && ok ? 346 : y2, 10, bg, {"", nullptr, tc, ICON_TRI}, {k == K_RAIL ? "CMD" : "PEDAL", kf, dim, 0}, {u, vf, sub, 0});
    if (gap) {
      ui_num(t, sizeof t, v - cmd, 0, true); snprintf(u, sizeof u, "%s%s", v >= cmd ? "+" : "", t); swap_minus(u);
      RUN(cv, 378, 10, bg, {"DIFF", kf, gc, 0}, {u, heavy ? &BK_32H : &BK_30B, gc, 0});
    }
  }
  ends(cv, S.lo_s, S.hi_s, dim);
  if (L.role == 3) pages(cv, p.util_page, dim, ink);
  if (muted) gfx_circle(cv, C, C, 223.5f, 5, AMBER);
  if (ok || (p.flags & F_TEST_MODE) || k == K_EGT) tag(cv, p, L, ink, gap ? 405 : 403);
  toast(cv, L);
  selected(cv, p, L, lit);
}

// ------------------------------------------------------------------ pitch and roll
struct TiltNum { char s[12]; float v, cy, w, ly; const char* name; };
static void tilt(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  gfx_clear(cv, BLACK); gfx_sector(cv, C, C, R - 1, R + 1, 102, 438, gfx_solid(HAIR)); pages(cv, p.util_page, DIM, WHITE);
  const char* b = rail_alarm(p);
  if (!L.imu_ok) {
    T(cv, C, 146, "PITCH / ROLL", BK_26, SOFT, 1); gfx_box(cv, 160, 238, 62, 4, gfx_solid(DIM)); gfx_box(cv, 258, 238, 62, 4, gfx_solid(DIM));
    T(cv, C, 318, "NO TILT SENSOR", BK_28, SOFT, 1);
    if (b) cap(cv, p, L, b);
    tag(cv, p, L, WHITE); toast(cv, L); selected(cv, p, L); return;
  }
  for (int d = -40; d <= 40; d += 10) radial(cv, -90 + d, R - (d % 30 ? 11 : 18), R + 1, 2, d ? ZONE : SOFT);
  radial(cv, 0, R - 14, R + 1, 2, SOFT); radial(cv, 180, R - 14, R + 1, 2, SOFT);            // the truck: fixed level marks
  // the horizon: one line, open in the middle for the numbers, short feet on the ground side
  float pv = L.pitch, rv = L.roll, rr = rv * 0.0174532925f, c = cosf(rr), n = sinf(rr), dy = pv * 4; dy = dy < -46 ? -46 : dy > 46 ? 46 : dy;
  TiltNum N[2]; N[0].v = pv; N[0].cy = 184; N[0].ly = 130; N[0].name = "PITCH"; N[1].v = rv; N[1].cy = 297; N[1].ly = 367; N[1].name = "ROLL";
  for (TiltNum& t : N) { char u[10]; ui_num(u, sizeof u, t.v, 1); snprintf(t.s, sizeof t.s, "%s%s\x7f", u[0] == '-' ? "" : "+", u); swap_minus(t.s); t.w = gfx_textf_w(BK_L78, t.s) * 0.5f; }
  auto at = [&](float x, float y, float* px, float* py) { *px = C + x * c - y * n; *py = C + x * n + y * c + dy; };
  auto clear = [&](float x, float y) { for (TiltNum& t : N) if (fabsf(x - C) < t.w + 9 && fabsf(y - t.cy) < 50) return false; return true; };
  for (int q = -1; q <= 1; q += 2) {
    int first = 0, last = 0;
    for (int d = 126; d < 250; d += 2) {
      float x, y, u, w; at(q * d, 0, &x, &y); at(q * d, 11, &u, &w);
      if (!clear(x, y) || !clear(u, w) || (x - C) * (x - C) + (y - C) * (y - C) > 192.f * 192.f) continue;
      if (!first) first = d;
      last = d;
    }
    if (!first || last < first + 12) continue;                                                // no room beside the numbers: the bead on the roll scale is enough
    int e = last < first + 48 ? last : first + 48; float x, y, u, w;
    at(q * (first - 2), 0, &x, &y); at(q * e, 0, &u, &w); gfx_seg(cv, x, y, u, w, 4, WHITE);
    at(q * first, 0, &x, &y); at(q * first, 11, &u, &w); gfx_seg(cv, x, y, u, w, 4, WHITE);
  }
  float x, y; gfx_polar(C, C, R, -90 + (rv < -60 ? -60 : rv > 60 ? 60 : rv), &x, &y); disc(cv, x, y, 14, BLACK); disc(cv, x, y, 9, WHITE);
  for (TiltNum& t : N) { T(cv, C, t.cy + 39, t.s, BK_L78, WHITE); T(cv, C, t.ly, t.name, BK_24, DIM, 1); }
  bool top = !b, msg = ui_toast(L) || tags(p)[0];                                             // a message uses the free space at the top, or covers the hint
  if (top || !msg) T(cv, C, 405, "HOLD = SET LEVEL", BK_24, DIM);
  if (b) cap(cv, p, L, b, 102);
  tag(cv, p, L, WHITE, top ? 86 : 405); toast(cv, L, top ? 86 : 405); selected(cv, p, L);
}

// ------------------------------------------------------------------ peaks
struct Row { const char* n; char v[12]; const char* u; };
static void table(Canvas& cv, const Row* r, int n, float y, float step) {
  for (int i = 0; i < n; i++, y += step) {
    T(cv, 96, y, r[i].n, BK_24, DIM, 0, AL_LEFT); T(cv, 328, y, r[i].v, BK_36, WHITE, 0, AL_RIGHT); T(cv, 338, y, r[i].u, BK_24, DIM, 0, AL_LEFT);
    if (i) gfx_box(cv, 96, y - step + 11, 288, 1.5f, gfx_solid(RULE));
  }
}
// The last two minutes. Newest at the right. Limits keep their weight: warning thin, alarm thick.
static void graph(Canvas& cv, const UiLocal& L, float warn, float alarm, float x0, float x1, float y0, float y1) {
  float top = (alarm > warn ? alarm : warn) * 1.06f; if (top < 1) top = 1;
  auto Y = [&](float v) { return y1 - (y1 - y0) * ui_frac(v, 0, top); };
  gfx_box(cv, x0, y1 - 1, x1 - x0, 2, gfx_solid(HAIR)); gfx_box(cv, x0, Y(warn) - 0.75f, x1 - x0, 1.5f, gfx_solid(ZONE)); gfx_box(cv, x0, Y(alarm) - 2, x1 - x0, 4, gfx_solid(ZONE));
  int n = L.hist_n; if (n < 2) { T(cv, C, y1 - 20, "COLLECTING\x81", BK_24, SOFT); return; }
  if (n > UI_HIST_N) n = UI_HIST_N;
  static float q[2 * (UI_HIST_N / 2 + 2)]; int m = 0;                                          // every second sample is enough here
  for (int back = (n - 1) & ~1; back >= 0; back -= 2) {
    float v = L.hist[((L.hist_head - 1 - back) % UI_HIST_N + UI_HIST_N) % UI_HIST_N];
    q[2 * m] = x1 - (x1 - x0) * back / (UI_HIST_N - 1); q[2 * m + 1] = Y(v); m++;
  }
  gfx_stroke(cv, q, m, 2.5f, WHITE);
  float yw = Y(warn);
  for (int i = 0; i + 1 < m; i++) {                                                           // over the warning limit: amber and thicker
    float xa = q[2 * i], ya = q[2 * i + 1], xb = q[2 * i + 2], yb = q[2 * i + 3]; if (ya >= yw && yb >= yw) continue;
    if (ya > yw) { xa += (yw - ya) / (yb - ya) * (xb - xa); ya = yw; } else if (yb > yw) { xb += (yw - yb) / (ya - yb) * (xa - xb); yb = yw; }
    gfx_seg(cv, xa, ya, xb, yb, 4, AMBER, CAP_ROUND);
  }
  disc(cv, q[2 * m - 2], q[2 * m - 1], 5, WHITE);
}
static void row(Row& r, const char* n, float v, int dec, bool commas, const char* u) { r.n = n; ui_num(r.v, sizeof r.v, v, dec, commas); r.u = u; }
static void peaks(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  const char* b = gauge_alarm(p, L.role); gfx_clear(cv, BLACK);
  if (L.role == 3) gfx_circle(cv, C, C, R, 2, HAIR);
  const char* head = L.role == 1 ? "EGT PEAK  " DEG_F : "PEAKS";
  if (L.role != 3) {
    Kind k = L.role == 1 ? K_EGT : K_BOOST; const Scale& S = SC[k]; Zone z[2]; zones(k, p, z); float x, y, v = p.val[S.v];
    band(cv, A0, A0 + SPAN, 2, HAIR);
    for (int i = 0; i < 2; i++) band(cv, ang(z[i].a, S.lo, S.hi) + 0.5f, ang(z[i].b, S.lo, S.hi), z[i].w, ZONE);
    ends(cv, S.lo_s, S.hi_s, DIM);
    gfx_polar(C, C, R, ang(p.peak[S.v], S.lo, S.hi), &x, &y); disc(cv, x, y, 13, BLACK); gfx_circle(cv, x, y, 7.5f, 2.5f, WHITE);   // hollow = peak
    if (ui_valid(p, S.v)) { gfx_polar(C, C, R, ang(v, S.lo, S.hi), &x, &y); disc(cv, x, y, 13, BLACK); disc(cv, x, y, 8, WHITE); }   // solid = now
  }
  if (b) cap(cv, p, L, b, 103, true); else T(cv, C, 90, head, BK_26, SOFT, 1);
  if (L.role == 3) {
    Row r[5]; row(r[0], "RAIL", p.peak[V_FRP_ACT], 0, true, "PSI"); row(r[1], "RAIL CMD", p.peak[V_FRP_CMD], 0, true, "PSI"); row(r[2], "LOAD", p.peak[V_LOAD], 0, false, "%");
    row(r[3], "INTAKE AIR", p.peak[V_IAT], 0, false, DEG_F); row(r[4], "BATT MIN", p.peak[V_BATT], 1, false, "V");
    table(cv, r, 5, 146, 50); hint(cv, L, 400, "HOLD = RESET PEAKS");
  } else if (L.role == 1) {
    char t[12]; ui_num(t, sizeof t, p.peak[V_EGT], 0); T(cv, C, 195, t, BK_L84, WHITE);
    graph(cv, L, p.set_val[S_EGT_WARN], p.set_val[S_EGT_ALARM], 112, 368, 212, 292);
    T(cv, 112, 320, MINUS "2 MIN", BK_24, DIM, 0, AL_LEFT); T(cv, 368, 320, "NOW", BK_24, DIM, 0, AL_RIGHT);
    if (ui_valid(p, V_EGT)) ui_num(t, sizeof t, p.val[V_EGT], 0); else snprintf(t, sizeof t, "--");
    RUN(cv, 360, 10, BLACK, {"NOW", &BK_24, DIM, 0}, {t, &BK_30, WHITE, 0}, {DEG_F, &BK_24, DIM, 0}); hint(cv, L, 396, "HOLD = RESET PEAK");
  } else {
    Row r[3]; row(r[0], "BOOST", p.peak[V_BOOST], 1, false, "PSI"); row(r[1], "EBP", p.peak[V_EBP], 1, false, "PSI"); row(r[2], "BRAKE", p.peak[V_BRAKE_HP], 0, false, "HP");
    if (!(p.flags & F_EBP_SUPPORTED)) { snprintf(r[1].v, sizeof r[1].v, "--"); }
    table(cv, r, 3, 138, 46); graph(cv, L, p.set_val[S_BOOST_WARN], p.set_val[S_BOOST_ALARM], 112, 368, 254, 326);
    T(cv, 112, 354, MINUS "2 MIN", BK_24, DIM, 0, AL_LEFT); T(cv, 368, 354, "NOW", BK_24, DIM, 0, AL_RIGHT); hint(cv, L, 394, "HOLD = RESET PEAKS");
  }
  tag_top(cv, p, b); selected(cv, p, L);
}

// ------------------------------------------------------------------ settings: one at a time, its neighbours wait above and below
static void settings(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  int n = g3_settings_count(L.role), k = ui_setting_sel(p, L.role); const char* b = gauge_alarm(p, L.role);
  gfx_clear(cv, BLACK); gfx_circle(cv, C, C, R, 2, HAIR);
  if (b) cap(cv, p, L, b, 103, true); else T(cv, C, 92, L.role == 1 ? "EGT SETUP" : L.role == 2 ? "BOOST / BRAKE SETUP" : "UTILITY SETUP", BK_26, SOFT);
  for (int i = k - 1; i <= k + 1; i += 2) if (i >= 0 && i < n) {
    UiSetting s = ui_setting(p, L.role, i); RUN(cv, i < k ? 138 : 332, 10, BLACK, {s.name, &BK_24, DIM, 0}, {s.value, &BK_24, SOFT, 0}, {s.unit, &BK_24, DIM, 0});
  }
  UiSetting s = ui_setting(p, L.role, k); bool ed = s.editing;
  chord(cv, 156, ed ? 7 : 2, R - 14, WHITE); chord(cv, 302, ed ? 7 : 2, R - 14, WHITE);
  T(cv, C, 196, s.name, ed ? BK_30B : BK_30, WHITE, 1);
  const Font* f = ed ? &BK_M76 : &BK_L78; float base = 286;
  if (s.is_look) { f = &BK_T58; base = 278; if (gfx_textf_w(*f, s.value) > 330) { f = &BK_T40; base = 268; } }
  float w = gfx_textf_w(*f, s.value), u = s.unit[0] ? gfx_textf_w(BK_26, s.unit) + 10 : 0;
  T(cv, C, base, s.value, *f, WHITE); T(cv, C + w / 2 + 10, base, s.unit, BK_26, DIM, 0, AL_LEFT);
  if (ed) { tri(cv, C - w / 2 - 52, 248, 24, 180, WHITE); tri(cv, C + w / 2 + u + 40, 248, 24, 0, WHITE); }          // the knob now moves the number
  const float st = 7; gfx_sector(cv, C, C, R - 6, R + 6, -st * n / 2 - 1, st * n / 2 + 1, gfx_solid(BLACK));             // place in the list
  for (int i = 0; i < n; i++) {
    float a = (i - (n - 1) / 2.f) * st;
    if (i == k) gfx_sector(cv, C, C, R - 5, R + 4, a - 2.6f, a + 2.6f, gfx_solid(WHITE)); else gfx_sector(cv, C, C, R - 1, R + 1, a - 2.4f, a + 2.4f, gfx_solid(DIM));
  }
  T(cv, C, 372, ed ? "TURN = ADJUST   CLICK = SAVE" : "TURN = SCROLL   CLICK = EDIT", BK_24N, SOFT);
  if (toast(cv, L, 412)) {}
  else if (ed) T(cv, C, 406, "HOLD = CANCEL", BK_24, DIM);
  else if (!s.is_look) { T(cv, C, 402, "STARTING VALUES,", BK_24, DIM); T(cv, C, 429, "NOT SPECS", BK_24, DIM); }
  tag_top(cv, p, b); selected(cv, p, L);
}

static void no_signal(Canvas& cv, const UiLocal& L) {
  char t[12]; snprintf(t, sizeof t, "GAUGE %d", L.role); gfx_clear(cv, BLACK);
  for (int i = 0; i < 23; i++) gfx_sector(cv, C, C, R - 1, R + 1, 97.5f + i * 15, 103.5f + i * 15, gfx_solid(HAIR));
  T(cv, C, 146, t, BK_26, SOFT, 1); T(cv, C, 178, L.role == 1 ? "EGT" : L.role == 2 ? "BOOST / EXHAUST BRAKE" : "UTILITY", BK_24, DIM);
  T(cv, C, 264, "NO SIGNAL", BK_T58, WHITE); T(cv, C, 318, "NO DATA FROM HUB FOR 1 S", BK_24, SOFT); T(cv, C, 350, "CHECK HUB POWER", BK_24, SOFT);
  if (ui_blink(L, 1000)) disc(cv, 240, 420, 7, WHITE); else gfx_circle(cv, 240, 420, 6, 2, WHITE);
}

void look_blackout(Canvas& cv, const G3Packet& p, const UiLocal& L) {
  if (!L.link_ok) { no_signal(cv, L); return; }
  int g = L.role >= 1 && L.role <= 3 ? L.role - 1 : 0;
  if (p.page[g] == PAGE_SETTINGS) { settings(cv, p, L); return; }
  if (p.page[g] == PAGE_PEAK) { peaks(cv, p, L); return; }
  if (g == 0) gauge(cv, K_EGT, p, L);
  else if (g == 1) gauge(cv, p.flags & F_G2_EBP ? K_BRAKE : K_BOOST, p, L);
  else if (p.util_page == UP_TILT) tilt(cv, p, L);
  else gauge(cv, p.util_page == UP_LOAD ? K_LOAD : p.util_page == UP_IAT ? K_IAT : p.util_page == UP_BATT ? K_BATT : K_RAIL, p, L);
}
