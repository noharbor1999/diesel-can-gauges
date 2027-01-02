// gfx.h - tiny software renderer for a 480x480 RGB565 frame buffer.
// Pure C++ (no Arduino calls) so the same code runs on the ESP32-S3 and on a
// PC (tools/render_previews) to draw every screen.
#pragma once
#include <stdint.h>

struct Glyph { uint32_t off; int16_t w, h, xo, yo, adv; };
// Codes 32..126 = ASCII, 127 = degree sign, 128 = true minus, 129 = ellipsis, 130.. = extra glyphs of that font.
// n = number of glyphs from code 32 (0 means 96). sub: adv is in 1/2^sub px. enc 0 = packed 4-bit, 1 = run-length.
// A glyph that a font does not hold has w = h = adv = 0 and draws nothing (the PC test reports it).
struct Font  { const uint8_t* bmp; const Glyph* g; int16_t ascent, descent; uint8_t n = 0, sub = 0, enc = 0; };

// Clip region: one span per row, l[y] <= x < r[y]. Hard pixel edge. Enough for a rectangle, a circle, a half
// plane or the inside of a V. For two-tone numbers draw the text once, then again with a clip and the other colour.
#define GFX_MAX 480
struct GfxClip { int16_t l[GFX_MAX], r[GFX_MAX]; };
struct Canvas { uint16_t* px; int w, h; const GfxClip* clip = nullptr; };
void gfx_clip_all(GfxClip& k);                                            // everything
void gfx_clip_rect(GfxClip& k, float x0, float y0, float x1, float y1);   // these three INTERSECT with what is there
void gfx_clip_circle(GfxClip& k, float cx, float cy, float r);
void gfx_clip_half(GfxClip& k, float x, float y, float nx, float ny);     // keep the side of point x,y that n points to

static inline uint16_t RGB(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
uint16_t gfx_scale(uint16_t c, uint8_t k);            // c * k/255 (dim a colour)
uint16_t gfx_blend(uint16_t dst, uint16_t src, uint8_t a);

void gfx_clear(Canvas& cv, uint16_t c);
void gfx_fill_rect(Canvas& cv, int x, int y, int w, int h, uint16_t c);
void gfx_round_rect(Canvas& cv, int x, int y, int w, int h, float r, uint16_t c);
void gfx_round_rect_outline(Canvas& cv, int x, int y, int w, int h, float r, float t, uint16_t c);
void gfx_disc(Canvas& cv, float cx, float cy, float r, uint16_t c);
void gfx_ring(Canvas& cv, float cx, float cy, float r0, float r1, uint16_t c);
// Angles in degrees, 0 = 3 o'clock, positive = clockwise. a1 > a0.
void gfx_arc(Canvas& cv, float cx, float cy, float r0, float r1, float a0, float a1, uint16_t c);
void gfx_line(Canvas& cv, float x0, float y0, float x1, float y1, float width, uint16_t c);
void gfx_tri(Canvas& cv, float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c);

// Segmented gauge arc. Zone 0 = normal, 1 = warn, 2 = alarm.
struct SegArc {
  float cx, cy, r0, r1;          // inner / outer radius of the normal segments
  float r1_zone[3];              // outer radius per zone (shape cue: taller = worse)
  float start, sweep;            // degrees
  int n;                         // number of segments
  float gap;                     // gap between segments, degrees
  int lit;                       // number of lit segments (0..n)
  int warn_from, alarm_from;     // first segment index of warn / alarm zone (n = none)
  uint16_t on[3], off[3];        // lit / unlit colour per zone
};
void gfx_seg_arc(Canvas& cv, const SegArc& s);

enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };
int  gfx_text_w(const Font& f, const char* s);
void gfx_text(Canvas& cv, const Font& f, int x, int baseline, const char* s, uint16_t c, int align);
float gfx_atan2_deg(float y, float x);   // 0..360, clockwise on screen

// ============================================================================ v3: paths, paint, better text
// Exact-area anti-aliasing, worked out per row; the inside is filled as plain spans, so size costs little.
// Not reentrant (one static edge list). No heap. Everything obeys cv.clip.

// How a shape is filled. Make one with the helpers below, then set .alpha (0..255) if it must be see-through.
struct Paint { uint8_t kind = 0, alpha = 255; uint16_t c = 0, c2 = 0; int16_t a = 0, b = 0, p = 0; int8_t dir = 1; bool clear = false; };
static inline Paint gfx_solid(uint16_t c) { Paint p; p.c = c; return p; }
// Vertical gradient from c0 at y0 to c1 at y1 (clamped outside), dithered so RGB565 shows no bands.
static inline Paint gfx_vgrad(uint16_t c0, int y0, uint16_t c1, int y1) { Paint p; p.kind = 1; p.c = c0; p.c2 = c1; p.a = (int16_t)y0; p.b = (int16_t)y1; return p; }
// 45 degree stripes. period and width are measured ALONG x (perpendicular width x 1.414). dir +1 leans like a slash,
// -1 like a backslash.
static inline Paint gfx_hatch(uint16_t c, int period, int width, int dir = 1, int phase = 0) { Paint p; p.kind = 2; p.c = c; p.a = (int16_t)period; p.b = (int16_t)width; p.dir = (int8_t)dir; p.p = (int16_t)phase; p.clear = true; return p; }
static inline Paint gfx_hatch2(uint16_t c, uint16_t between, int period, int width, int dir = 1, int phase = 0) { Paint p = gfx_hatch(c, period, width, dir, phase); p.c2 = between; p.clear = false; return p; }

// Path: begin, then contours (move, to/arc/curve ..., close), then fill. Overlaps stay filled; a contour that runs
// the OTHER way round cuts a hole. Angles as above: degrees, clockwise on screen, 0 = 3 o'clock, -90 = top.
void gfx_begin();
void gfx_xform(float tx, float ty, float deg = 0, float scale = 1);   // for the points that follow, until gfx_begin
void gfx_move(float x, float y);
void gfx_to(float x, float y);
void gfx_arc_to(float cx, float cy, float r, float a0, float a1);     // line to the start, then the arc; a1 < a0 runs back
void gfx_curve(float x1, float y1, float x2, float y2, float x, float y);   // cubic, like SVG C
void gfx_close();
void gfx_fill(Canvas& cv, const Paint& p);

enum { CAP_BUTT = 0, CAP_ROUND = 1, CAP_SQUARE = 2 };
void gfx_poly(Canvas& cv, const float* xy, int n, const Paint& p);                       // n points
void gfx_stroke(Canvas& cv, const float* xy, int n, float w, uint16_t c, bool closed = false, int cap = CAP_BUTT);   // round joins
void gfx_seg(Canvas& cv, float x0, float y0, float x1, float y1, float w, uint16_t c, int cap = CAP_BUTT);
void gfx_box(Canvas& cv, float x, float y, float w, float h, const Paint& p);            // fractional edges allowed
void gfx_rbox(Canvas& cv, float x, float y, float w, float h, float r, const Paint& p);
void gfx_rbox_line(Canvas& cv, float x, float y, float w, float h, float r, float t, uint16_t c);   // line of width t, centred on the edge like SVG
void gfx_sector(Canvas& cv, float cx, float cy, float r0, float r1, float a0, float a1, const Paint& p, bool round_ends = false);
void gfx_dot(Canvas& cv, float cx, float cy, float r, const Paint& p);
void gfx_circle(Canvas& cv, float cx, float cy, float r, float w, uint16_t c);           // line of width w, centred on r like SVG
void gfx_polar(float cx, float cy, float r, float deg, float* x, float* y);              // point on a circle

// Text with letter spacing. MONO gives all digits the width of the widest, so a number does not jitter.
enum { TX_MONO = 1 };
float gfx_textf_w(const Font& f, const char* s, float track = 0, int flags = 0);
void gfx_textf(Canvas& cv, const Font& f, float x, float baseline, const char* s, uint16_t c, int align = AL_CENTER, float track = 0, int flags = 0);

#ifdef GFX_HOST
extern int gfx_missing;      // PC test: characters drawn that the font does not hold
extern char gfx_missing_what;
extern int gfx_overflow;     // PC test: paths with more edges than fit
#endif
