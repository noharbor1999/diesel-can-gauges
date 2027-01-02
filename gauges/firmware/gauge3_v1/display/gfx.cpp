// gfx.cpp - see gfx.h
#include "gfx.h"
#include <math.h>
#include <string.h>

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

uint16_t gfx_blend(uint16_t d, uint16_t s, uint8_t a) {
  if (a >= 250) return s;
  if (a <= 4) return d;
  uint32_t a5 = (a + 4) >> 3;  // 0..32
  uint32_t dd = (d | ((uint32_t)d << 16)) & 0x07E0F81F;
  uint32_t ss = (s | ((uint32_t)s << 16)) & 0x07E0F81F;
  uint32_t r = ((((ss - dd) * a5) >> 5) + dd) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}
uint16_t gfx_scale(uint16_t c, uint8_t k) { return gfx_blend(0, c, k); }

static inline void plot(Canvas& cv, int x, int y, uint16_t c, float cov) {
  if ((unsigned)x >= (unsigned)cv.w || (unsigned)y >= (unsigned)cv.h || cov <= 0.02f) return;
  if (cv.clip && (x < cv.clip->l[y] || x >= cv.clip->r[y])) return;
  uint16_t* p = &cv.px[y * cv.w + x];
  *p = cov >= 0.98f ? c : gfx_blend(*p, c, (uint8_t)(cov * 255));
}

void gfx_clear(Canvas& cv, uint16_t c) {
  if (c == 0) { memset(cv.px, 0, (size_t)cv.w * cv.h * 2); return; }
  for (int i = 0; i < cv.w * cv.h; i++) cv.px[i] = c;
}

void gfx_fill_rect(Canvas& cv, int x, int y, int w, int h, uint16_t c) {
  int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
  int x1 = x + w > cv.w ? cv.w : x + w, y1 = y + h > cv.h ? cv.h : y + h;
  for (int yy = y0; yy < y1; yy++) {
    int a = x0, b = x1;
    if (cv.clip) { if (cv.clip->l[yy] > a) a = cv.clip->l[yy]; if (cv.clip->r[yy] < b) b = cv.clip->r[yy]; }
    uint16_t* p = &cv.px[yy * cv.w]; for (int xx = a; xx < b; xx++) p[xx] = c;
  }
}

// signed distance to a rounded rectangle (negative inside)
static float rr_dist(float px, float py, float x, float y, float w, float h, float r) {
  float cx = x + w * 0.5f, cy = y + h * 0.5f;
  float qx = fabsf(px - cx) - (w * 0.5f - r), qy = fabsf(py - cy) - (h * 0.5f - r);
  float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
  float in = qx > qy ? qx : qy; if (in > 0) in = 0;
  return sqrtf(ox * ox + oy * oy) + in - r;
}
void gfx_round_rect(Canvas& cv, int x, int y, int w, int h, float r, uint16_t c) {
  for (int yy = y - 1; yy <= y + h; yy++)
    for (int xx = x - 1; xx <= x + w; xx++) {
      float d = rr_dist(xx + 0.5f, yy + 0.5f, x, y, w, h, r);
      plot(cv, xx, yy, c, clamp01(0.5f - d));
    }
}
void gfx_round_rect_outline(Canvas& cv, int x, int y, int w, int h, float r, float t, uint16_t c) {
  for (int yy = y - 1; yy <= y + h; yy++)
    for (int xx = x - 1; xx <= x + w; xx++) {
      float d = rr_dist(xx + 0.5f, yy + 0.5f, x, y, w, h, r);
      plot(cv, xx, yy, c, clamp01(0.5f - d) * clamp01(d + t + 0.5f));
    }
}

float gfx_atan2_deg(float y, float x) {
  float ax = fabsf(x), ay = fabsf(y);
  float mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx < 1e-6f) return 0;
  float a = mn / mx, s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = 3.14159274f - r;
  if (y < 0) r = -r;
  float d = r * 57.2957795f;
  return d < 0 ? d + 360.f : d;
}

// Iterate pixels of the annulus [r0-1, r1+1]; fn(x, y, r, angle_deg).
template <typename F>
static void annulus(Canvas& cv, float cx, float cy, float r0, float r1, F fn) {
  float ro = r1 + 1.f, ri = r0 - 1.f; if (ri < 0) ri = 0;
  int ya = (int)floorf(cy - ro), yb = (int)ceilf(cy + ro);
  if (ya < 0) ya = 0;
  if (yb > cv.h - 1) yb = cv.h - 1;
  for (int y = ya; y <= yb; y++) {
    float dy = y + 0.5f - cy;
    float wo2 = ro * ro - dy * dy; if (wo2 <= 0) continue;
    float wo = sqrtf(wo2);
    float wi2 = ri * ri - dy * dy; float wi = wi2 > 0 ? sqrtf(wi2) : -1.f;
    int xa = (int)floorf(cx - wo), xb = (int)ceilf(cx + wo);
    if (xa < 0) xa = 0;
    if (xb > cv.w - 1) xb = cv.w - 1;
    for (int x = xa; x <= xb; x++) {
      float dx = x + 0.5f - cx;
      if (wi > 0 && fabsf(dx) < wi - 1.f) { x = (int)floorf(cx + wi - 1.f); continue; }
      float r = sqrtf(dx * dx + dy * dy);
      if (r < r0 - 1.f || r > r1 + 1.f) continue;
      fn(x, y, r, dx, dy);
    }
  }
}

void gfx_ring(Canvas& cv, float cx, float cy, float r0, float r1, uint16_t c) {
  annulus(cv, cx, cy, r0, r1, [&](int x, int y, float r, float, float) {
    plot(cv, x, y, c, clamp01(r - r0 + 0.5f) * clamp01(r1 - r + 0.5f));
  });
}
void gfx_disc(Canvas& cv, float cx, float cy, float r, uint16_t c) {
  int ya = (int)(cy - r - 1), yb = (int)(cy + r + 1);
  for (int y = ya; y <= yb; y++) {
    if (y < 0 || y >= cv.h) continue;
    float dy = y + 0.5f - cy; float w2 = (r + 1) * (r + 1) - dy * dy; if (w2 <= 0) continue;
    float w = sqrtf(w2);
    for (int x = (int)(cx - w); x <= (int)(cx + w); x++) {
      float dx = x + 0.5f - cx; float d = sqrtf(dx * dx + dy * dy);
      plot(cv, x, y, c, clamp01(r - d + 0.5f));
    }
  }
}

void gfx_arc(Canvas& cv, float cx, float cy, float r0, float r1, float a0, float a1, uint16_t c) {
  float sweep = a1 - a0; if (sweep <= 0) return;
  if (sweep >= 360.f) { gfx_ring(cv, cx, cy, r0, r1, c); return; }
  float st = fmodf(a0, 360.f); if (st < 0) st += 360.f;
  annulus(cv, cx, cy, r0, r1, [&](int x, int y, float r, float dx, float dy) {
    float a = gfx_atan2_deg(dy, dx) - st; if (a < 0) a += 360.f;
    float k = 0.0174533f * r;                     // px per degree
    float ca;
    if (a <= sweep) ca = clamp01(a * k + 0.5f) * clamp01((sweep - a) * k + 0.5f);
    else { float d = fminf(a - sweep, 360.f - a); ca = clamp01(0.5f - d * k); }
    plot(cv, x, y, c, ca * clamp01(r - r0 + 0.5f) * clamp01(r1 - r + 0.5f));
  });
}

void gfx_seg_arc(Canvas& cv, const SegArc& s) {
  float rmax = s.r1;
  for (int z = 0; z < 3; z++) if (s.r1_zone[z] > rmax) rmax = s.r1_zone[z];
  float span = s.sweep / s.n;
  float st = fmodf(s.start, 360.f); if (st < 0) st += 360.f;
  annulus(cv, s.cx, s.cy, s.r0, rmax, [&](int x, int y, float r, float dx, float dy) {
    float a = gfx_atan2_deg(dy, dx) - st; if (a < 0) a += 360.f;
    if (a > s.sweep) return;
    int idx = (int)(a / span); if (idx >= s.n) idx = s.n - 1;
    float f = a - idx * span;                       // degrees into this segment
    float k = 0.0174533f * r;
    float half = s.gap * 0.5f;
    float ca = clamp01((f - half) * k + 0.5f) * clamp01((span - half - f) * k + 0.5f);
    int z = idx >= s.alarm_from ? 2 : (idx >= s.warn_from ? 1 : 0);
    float r1 = s.r1_zone[z] > 0 ? s.r1_zone[z] : s.r1;
    float cr = clamp01(r - s.r0 + 0.5f) * clamp01(r1 - r + 0.5f);
    plot(cv, x, y, idx < s.lit ? s.on[z] : s.off[z], ca * cr);
  });
}

void gfx_line(Canvas& cv, float x0, float y0, float x1, float y1, float wdt, uint16_t c) {
  float hw = wdt * 0.5f;
  int xa = (int)floorf(fminf(x0, x1) - hw - 1), xb = (int)ceilf(fmaxf(x0, x1) + hw + 1);
  int ya = (int)floorf(fminf(y0, y1) - hw - 1), yb = (int)ceilf(fmaxf(y0, y1) + hw + 1);
  float vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy; if (l2 < 1e-6f) l2 = 1e-6f;
  for (int y = ya; y <= yb; y++)
    for (int x = xa; x <= xb; x++) {
      float px = x + 0.5f - x0, py = y + 0.5f - y0;
      float t = (px * vx + py * vy) / l2; t = t < 0 ? 0 : (t > 1 ? 1 : t);
      float ex = px - t * vx, ey = py - t * vy;
      float d = sqrtf(ex * ex + ey * ey);
      plot(cv, x, y, c, clamp01(hw - d + 0.5f));
    }
}

void gfx_tri(Canvas& cv, float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
  int xa = (int)floorf(fminf(x0, fminf(x1, x2))) - 1, xb = (int)ceilf(fmaxf(x0, fmaxf(x1, x2))) + 1;
  int ya = (int)floorf(fminf(y0, fminf(y1, y2))) - 1, yb = (int)ceilf(fmaxf(y0, fmaxf(y1, y2))) + 1;
  float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  float sgn = area < 0 ? -1.f : 1.f;
  float ex[3] = {x0, x1, x2}, ey[3] = {y0, y1, y2};
  for (int y = ya; y <= yb; y++)
    for (int x = xa; x <= xb; x++) {
      float px = x + 0.5f, py = y + 0.5f, cov = 1.f;
      for (int i = 0; i < 3; i++) {
        float ax = ex[i], ay = ey[i], bx = ex[(i + 1) % 3], by = ey[(i + 1) % 3];
        float lx = bx - ax, ly = by - ay, ll = sqrtf(lx * lx + ly * ly); if (ll < 1e-6f) continue;
        float d = sgn * ((px - ax) * ly - (py - ay) * lx) / ll;   // >0 outside
        cov *= clamp01(0.5f - d);
      }
      plot(cv, x, y, c, cov);
    }
}

// ---------------------------------------------------------------- text
#ifdef GFX_HOST
int gfx_missing = 0, gfx_overflow = 0; char gfx_missing_what = 0;
#endif
static const Glyph* glyph(const Font& f, char ch) {
  unsigned u = (unsigned char)ch, n = f.n ? f.n : 96; if (u < 32 || u >= 32 + n) u = '?';
  const Glyph* g = &f.g[u - 32];
#ifdef GFX_HOST
  if (!g->adv && !g->w) { gfx_missing++; gfx_missing_what = ch; }
#endif
  return g;
}
static inline uint16_t* row_clip(Canvas& cv, int y, int& a, int& b) {   // usable x range of a row
  a = 0; b = cv.w;
  if (cv.clip) { if (cv.clip->l[y] > a) a = cv.clip->l[y]; if (cv.clip->r[y] < b) b = cv.clip->r[y]; }
  return &cv.px[y * cv.w];
}
static void draw_glyph(Canvas& cv, const Font& f, const Glyph* g, int x, int y, uint16_t c) {
  static const uint8_t A[16] = {0, 17, 34, 51, 68, 85, 102, 119, 136, 153, 170, 187, 204, 221, 238, 255};
  if (!g->w || x >= cv.w || x + g->w <= 0 || y >= cv.h || y + g->h <= 0) return;
  const uint8_t* b = f.bmp + g->off;
  if (!f.enc) {
    int n = 0;
    for (int yy = 0; yy < g->h; yy++) {
      int py = y + yy; if ((unsigned)py >= (unsigned)cv.h) { n += g->w; continue; }
      int lo, hi; uint16_t* row = row_clip(cv, py, lo, hi);
      for (int xx = 0; xx < g->w; xx++, n++) {
        uint8_t v = b[n >> 1]; v = (n & 1) ? (v & 15) : (v >> 4);
        int px = x + xx;
        if (v && px >= lo && px < hi) row[px] = v == 15 ? c : gfx_blend(row[px], c, A[v]);
      }
    }
    return;
  }
  // run-length rows. Byte: 00nnnnnn skip n+1, 01nnnnnn solid n+1, 10nnnnnn = n+1 grey pixels follow, two per byte
  for (int yy = 0; yy < g->h; yy++) {
    int py = y + yy, px = x, end = x + g->w, lo = 0, hi = 0; uint16_t* row = nullptr;
    if ((unsigned)py < (unsigned)cv.h) row = row_clip(cv, py, lo, hi);
    while (px < end) {
      uint8_t t = *b++; int n = (t & 63) + 1;
      if (t & 128) {
        for (int i = 0; i < n; i++) {
          uint8_t v = b[i >> 1]; v = (i & 1) ? (v & 15) : (v >> 4);
          int q = px + i; if (row && q >= lo && q < hi) row[q] = gfx_blend(row[q], c, A[v]);
        }
        b += (n + 1) >> 1;
      } else if ((t & 64) && row) {
        int p0 = px < lo ? lo : px, p1 = px + n > hi ? hi : px + n;
        for (int q = p0; q < p1; q++) row[q] = c;
      }
      px += n;
    }
  }
}
int gfx_text_w(const Font& f, const char* s) {
  int w = 0; for (; *s; s++) w += glyph(f, *s)->adv;
  return f.sub ? (w + (1 << (f.sub - 1))) >> f.sub : w;
}
void gfx_text(Canvas& cv, const Font& f, int x, int base, const char* s, uint16_t c, int align) {
  if (align == AL_CENTER) x -= gfx_text_w(f, s) / 2;
  else if (align == AL_RIGHT) x -= gfx_text_w(f, s);
  int acc = 0, half = f.sub ? 1 << (f.sub - 1) : 0;
  for (; *s; s++) {
    const Glyph* g = glyph(f, *s);
    draw_glyph(cv, f, g, x + ((acc + half) >> f.sub) + g->xo, base + g->yo, c);
    acc += g->adv;
  }
}
static int mono_w(const Font& f) { int m = 0; for (char d = '0'; d <= '9'; d++) { int a = f.g[d - 32].adv; if (a > m) m = a; } return m; }
float gfx_textf_w(const Font& f, const char* s, float track, int flags) {
  float k = 1.f / (1 << f.sub), w = 0; int m = (flags & TX_MONO) ? mono_w(f) : 0;
  if (!*s) return 0;
  for (; *s; s++) w += (m && *s >= '0' && *s <= '9' ? m : glyph(f, *s)->adv) * k + track;
  return w - track;
}
void gfx_textf(Canvas& cv, const Font& f, float x, float base, const char* s, uint16_t c, int align, float track, int flags) {
  float k = 1.f / (1 << f.sub); int m = (flags & TX_MONO) ? mono_w(f) : 0, by = (int)floorf(base + 0.5f);
  if (align != AL_LEFT) { float w = gfx_textf_w(f, s, track, flags); x -= align == AL_CENTER ? w * 0.5f : w; }
  for (; *s; s++) {
    const Glyph* g = glyph(f, *s); int a = g->adv; float pad = 0;
    if (m && *s >= '0' && *s <= '9') { pad = (m - a) * 0.5f * k; a = m; }
    draw_glyph(cv, f, g, (int)floorf(x + pad + 0.5f) + g->xo, by + g->yo, c);
    x += a * k + track;
  }
}

// ---------------------------------------------------------------- clip regions
void gfx_clip_all(GfxClip& k) { for (int y = 0; y < GFX_MAX; y++) { k.l[y] = 0; k.r[y] = GFX_MAX; } }
static inline void clip_row(GfxClip& k, int y, float a, float b) {      // pixel centres in a..b stay
  a = a < 0 ? 0 : a > GFX_MAX ? GFX_MAX : a; b = b < 0 ? 0 : b > GFX_MAX ? GFX_MAX : b;
  int l = (int)ceilf(a - 0.5f), r = (int)ceilf(b - 0.5f);
  if (l > k.l[y]) k.l[y] = (int16_t)l;
  if (r < k.r[y]) k.r[y] = (int16_t)r;
}
void gfx_clip_rect(GfxClip& k, float x0, float y0, float x1, float y1) {
  for (int y = 0; y < GFX_MAX; y++) { if (y + 0.5f < y0 || y + 0.5f >= y1) k.r[y] = 0; else clip_row(k, y, x0, x1); }
}
void gfx_clip_circle(GfxClip& k, float cx, float cy, float r) {
  for (int y = 0; y < GFX_MAX; y++) { float d = y + 0.5f - cy, h = r * r - d * d; if (h <= 0) k.r[y] = 0; else { h = sqrtf(h); clip_row(k, y, cx - h, cx + h); } }
}
void gfx_clip_half(GfxClip& k, float x, float y, float nx, float ny) {
  for (int yy = 0; yy < GFX_MAX; yy++) {
    float d = (yy + 0.5f - y) * ny;                         // keep where (px - x) * nx + d >= 0
    if (fabsf(nx) < 1e-4f) { if (d < 0) k.r[yy] = 0; }
    else { float e = x - d / nx; if (nx > 0) clip_row(k, yy, e, GFX_MAX); else clip_row(k, yy, 0, e); }
  }
}

// ---------------------------------------------------------------- paint
struct RowPaint { const Paint* p; uint16_t c[4]; int off; };            // a paint made ready for one row
static void row_paint(RowPaint& r, const Paint& p, int y) {
  r.p = &p; r.off = 0;
  if (p.kind == 1) {
    static const uint8_t BAY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    int span = p.b - p.a, t = span ? (y - p.a) * 256 / span : 0; t = t < 0 ? 0 : t > 256 ? 256 : t;
    int a0 = p.c >> 11, a1 = (p.c >> 5) & 63, a2 = p.c & 31, b0 = p.c2 >> 11, b1 = (p.c2 >> 5) & 63, b2 = p.c2 & 31;
    int v0 = a0 * 256 + (b0 - a0) * t, v1 = a1 * 256 + (b1 - a1) * t, v2 = a2 * 256 + (b2 - a2) * t;
    for (int i = 0; i < 4; i++) { int d = BAY[y & 3][i] * 16 + 7; r.c[i] = (uint16_t)((((v0 + d) >> 8) << 11) | (((v1 + d) >> 8) << 5) | ((v2 + d) >> 8)); }
  } else if (p.kind == 2) { int per = p.a < 1 ? 1 : p.a, o = (p.dir * y - p.p) % per; r.off = o < 0 ? o + per : o; }
}
static inline void put(uint16_t* d, uint16_t c, int a) { *d = a >= 250 ? c : gfx_blend(*d, c, (uint8_t)a); }
// pixels x0..x1-1 (already clipped), all with coverage a (0..255)
static void fill_row(uint16_t* row, int x0, int x1, const RowPaint& r, int a) {
  if (x0 >= x1) return;
  const Paint& p = *r.p; if (p.alpha != 255) a = a * p.alpha / 255;
  if (a <= 4) return;
  if (p.kind == 0) {
    uint16_t c = p.c;
    if (a < 250) { for (int x = x0; x < x1; x++) row[x] = gfx_blend(row[x], c, (uint8_t)a); return; }
    for (int x = x0; x < x1; x++) row[x] = c;
  } else if (p.kind == 1) { for (int x = x0; x < x1; x++) put(&row[x], r.c[x & 3], a); }
  else {
    int per = p.a < 1 ? 1 : p.a, q = (x0 + r.off) % per;
    for (int x = x0; x < x1; x++) {          // at 45 degrees the stripe's edge halves one pixel on each side
      int k = (q == 0 || q == p.b) ? 128 : q < p.b ? 255 : 0;
      if (p.clear) { if (k) put(&row[x], p.c, a * k / 255); }
      else put(&row[x], k == 255 ? p.c : k ? gfx_blend(p.c2, p.c, 128) : p.c2, a);
      if (++q == per) q = 0;
    }
  }
}

// ---------------------------------------------------------------- paths
struct Edge { float x0, y0, x1, y1; int16_t next; int8_t sgn; };        // y0 < y1
#define MAX_EDGE 640
static Edge E[MAX_EDGE]; static int nE = 0;
static float curx, cury, startx, starty; static bool is_open = false;
static float Xc = 1, Xs = 0, Xx = 0, Xy = 0;
static float ymin_, ymax_;

static void edge(float x0, float y0, float x1, float y1) {
  if (y0 == y1) return;
  if (nE >= MAX_EDGE) {
#ifdef GFX_HOST
    gfx_overflow++;
#endif
    return;
  }
  Edge& e = E[nE++];
  if (y0 < y1) { e.x0 = x0; e.y0 = y0; e.x1 = x1; e.y1 = y1; e.sgn = 1; }
  else { e.x0 = x1; e.y0 = y1; e.x1 = x0; e.y1 = y0; e.sgn = -1; }
  if (e.y0 < ymin_) ymin_ = e.y0;
  if (e.y1 > ymax_) ymax_ = e.y1;
}
static void line_raw(float x, float y) { edge(curx, cury, x, y); curx = x; cury = y; }
void gfx_begin() { nE = 0; is_open = false; Xc = 1; Xs = Xx = Xy = 0; ymin_ = 1e9f; ymax_ = -1e9f; }
void gfx_xform(float tx, float ty, float deg, float scale) { float a = deg * 0.0174532925f; Xc = cosf(a) * scale; Xs = sinf(a) * scale; Xx = tx; Xy = ty; }
void gfx_close() { if (is_open) { line_raw(startx, starty); is_open = false; } }
void gfx_move(float x, float y) {
  gfx_close();
  curx = startx = Xx + x * Xc - y * Xs; cury = starty = Xy + x * Xs + y * Xc; is_open = true;
}
void gfx_to(float x, float y) { if (!is_open) { gfx_move(x, y); return; } line_raw(Xx + x * Xc - y * Xs, Xy + x * Xs + y * Xc); }
void gfx_arc_to(float cx, float cy, float r, float a0, float a1) {
  float d = (a1 - a0) * 0.0174532925f, a = a0 * 0.0174532925f;
  if (r < 0.01f) { gfx_to(cx, cy); return; }
  float rr = r * sqrtf(Xc * Xc + Xs * Xs), step = rr > 1 ? 0.64f / sqrtf(rr) : 0.64f;   // chord error about 0.05 px
  int n = (int)ceilf(fabsf(d) / step); if (n < 1) n = 1;
  if (n > 160) n = 160;
  float c = cosf(a), s = sinf(a), dc = cosf(d / n), ds = sinf(d / n);
  gfx_to(cx + r * c, cy + r * s);
  for (int i = 0; i < n; i++) { float t = c * dc - s * ds; s = s * dc + c * ds; c = t; gfx_to(cx + r * c, cy + r * s); }
}
void gfx_curve(float x1, float y1, float x2, float y2, float x, float y) {
  float det = Xc * Xc + Xs * Xs, ux = curx - Xx, uy = cury - Xy, x0 = (ux * Xc + uy * Xs) / det, y0 = (uy * Xc - ux * Xs) / det;
  for (int i = 1; i <= 12; i++) {
    float t = i / 12.f, u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    gfx_to(a * x0 + b * x1 + c * x2 + d * x, a * y0 + b * y1 + c * y2 + d * y);
  }
}

static float acc[GFX_MAX + 3];
#define MAX_ISLE 48
struct Isle { int16_t a, b; };                       // pixels a..b of this row were touched by an edge
static inline void isle_add(Isle* L, int& n, int a, int b) {
  if (n == MAX_ISLE) {                               // very busy row: one wide island is still right, only slower
    for (int i = 0; i < n; i++) { if (L[i].a < a) a = L[i].a; if (L[i].b > b) b = L[i].b; }
    L[0].a = (int16_t)a; L[0].b = (int16_t)b; n = 1; return;
  }
  int i = n++;
  while (i > 0 && L[i - 1].a > a) { L[i] = L[i - 1]; i--; }
  L[i].a = (int16_t)a; L[i].b = (int16_t)b;
}
static inline int cov255(float sum) { float c = fabsf(sum); return c >= 0.98f ? 255 : (int)(c * 255.f + 0.5f); }
void gfx_fill(Canvas& cv, const Paint& paint) {
  gfx_close();
  int H = cv.h > GFX_MAX ? GFX_MAX : cv.h, W = cv.w > GFX_MAX ? GFX_MAX : cv.w;
  if (!nE || ymax_ <= 0 || ymin_ >= H) { nE = 0; return; }
  int ya = ymin_ < 0 ? 0 : (int)ymin_, yb = ymax_ > H ? H : (int)ceilf(ymax_);
  static int16_t head[GFX_MAX];
  for (int y = ya; y < yb; y++) head[y] = -1;
  for (int i = 0; i < nE; i++) {
    if (E[i].y1 <= ya || E[i].y0 >= yb) continue;
    int y = E[i].y0 <= ya ? ya : (int)E[i].y0; E[i].next = head[y]; head[y] = (int16_t)i;
  }
  int active = -1; Isle L[MAX_ISLE];
  for (int y = ya; y < yb; y++) {
    for (int i = head[y]; i >= 0;) { int nx = E[i].next; E[i].next = (int16_t)active; active = i; i = nx; }
    int n = 0, prev = -1;
    for (int i = active; i >= 0;) {
      Edge& e = E[i]; int nx = e.next;
      if (e.y1 <= y) { if (prev < 0) active = nx; else E[prev].next = (int16_t)nx; i = nx; continue; }
      prev = i; i = nx;
      float t0 = e.y0 > y ? e.y0 : y, t1 = e.y1 < y + 1 ? e.y1 : y + 1, dy = (t1 - t0) * e.sgn;
      if (t1 <= t0) continue;
      float k = (e.x1 - e.x0) / (e.y1 - e.y0), xa = e.x0 + (t0 - e.y0) * k, xb = e.x0 + (t1 - e.y0) * k;
      if (xa > xb) { float t = xa; xa = xb; xb = t; }
      if (xa < 0) xa = 0;
      if (xb < 0) xb = 0;
      if (xa > W) xa = W;
      if (xb > W) xb = W;
      int ia = (int)xa, ib = (int)xb;
      if (ia == ib) {                                // inside one pixel column
        float m = (xa + xb) * 0.5f - ia; acc[ia] += dy * (1 - m); acc[ia + 1] += dy * m; isle_add(L, n, ia, ia + 1);
      } else {                                       // spread over columns ia..ib: each gets the area right of the edge
        float s = dy / (xb - xa), f = ia + 1 - xa, sum = 0.5f * f * f * s; acc[ia] += sum;
        for (int x = ia + 1; x < ib; x++) { float v = s * (x + 0.5f - xa); acc[x] += v - sum; sum = v; }
        float g = xb - ib, v = s * (ib - xa) + s * g * (1 - 0.5f * g); acc[ib] += v - sum; acc[ib + 1] += dy - v;
        isle_add(L, n, ia, ib + 1);
      }
    }
    if (!n) continue;
    int lo, hi; uint16_t* row = row_clip(cv, y, lo, hi); if (hi > W) hi = W;
    RowPaint rp; row_paint(rp, paint, y);
    float sum = 0; int x = L[0].a;
    for (int i = 0; i < n;) {
      int b = L[i++].b;
      while (i < n && L[i].a <= b + 1) { if (L[i].b > b) b = L[i].b; i++; }
      for (; x <= b; x++) {
        sum += acc[x]; acc[x] = 0;
        if (x >= lo && x < hi) { int a = cov255(sum); if (a > 4) fill_row(row, x, x + 1, rp, a); }
      }
      if (i < n) {                                   // nothing changes until the next island: one plain span
        int a = cov255(sum), e = L[i].a;
        if (a > 4) fill_row(row, x < lo ? lo : x, e > hi ? hi : e, rp, a);
        x = e;
      }
    }
  }
  nE = 0;
}

void gfx_polar(float cx, float cy, float r, float deg, float* x, float* y) { float a = deg * 0.0174532925f; *x = cx + r * cosf(a); *y = cy + r * sinf(a); }
void gfx_poly(Canvas& cv, const float* xy, int n, const Paint& p) {
  gfx_begin(); for (int i = 0; i < n; i++) { if (i) gfx_to(xy[2 * i], xy[2 * i + 1]); else gfx_move(xy[0], xy[1]); }
  gfx_fill(cv, p);
}
static void quad(float x0, float y0, float x1, float y1, float w, int cap) {     // adds one always clockwise box
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
  if (l < 1e-4f) { if (cap != CAP_SQUARE) return; dx = 1; dy = 0; l = 1; x1 = x0; y1 = y0; }
  float k = w * 0.5f / l, nx = -dy * k, ny = dx * k, ex = cap == CAP_SQUARE ? dx * k : 0, ey = cap == CAP_SQUARE ? dy * k : 0;
  gfx_move(x0 - ex - nx, y0 - ey - ny); gfx_to(x1 + ex - nx, y1 + ey - ny); gfx_to(x1 + ex + nx, y1 + ey + ny); gfx_to(x0 - ex + nx, y0 - ey + ny); gfx_close();
}
static void blob(float x, float y, float r) { gfx_move(x + r, y); gfx_arc_to(x, y, r, 0, 360); gfx_close(); }
void gfx_seg(Canvas& cv, float x0, float y0, float x1, float y1, float w, uint16_t c, int cap) {
  gfx_begin(); quad(x0, y0, x1, y1, w, cap);
  if (cap == CAP_ROUND) { blob(x0, y0, w * 0.5f); blob(x1, y1, w * 0.5f); }
  gfx_fill(cv, gfx_solid(c));
}
void gfx_stroke(Canvas& cv, const float* p, int n, float w, uint16_t c, bool closed, int cap) {
  Paint q = gfx_solid(c); int m = closed ? n : n - 1; gfx_begin();
  for (int i = 0; i < m; i++) {
    int j = (i + 1) % n; quad(p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], w, CAP_BUTT);
    bool end = !closed && j == n - 1;
    if (w > 1.5f && (!end || cap == CAP_ROUND)) blob(p[2 * j], p[2 * j + 1], w * 0.5f);
    if (!closed && !i && cap == CAP_ROUND) blob(p[0], p[1], w * 0.5f);
    if (nE > MAX_EDGE - 200) { gfx_fill(cv, q); gfx_begin(); }       // long line: in parts
  }
  gfx_fill(cv, q);
}
void gfx_box(Canvas& cv, float x, float y, float w, float h, const Paint& p) {
  if (w <= 0 || h <= 0) return;
  gfx_begin(); gfx_move(x, y); gfx_to(x + w, y); gfx_to(x + w, y + h); gfx_to(x, y + h); gfx_fill(cv, p);
}
static void rbox(float x, float y, float w, float h, float r, bool back) {
  if (r > w * 0.5f) r = w * 0.5f;
  if (r > h * 0.5f) r = h * 0.5f;
  if (r < 0) r = 0;
  if (!back) { gfx_move(x + r, y); gfx_arc_to(x + w - r, y + r, r, -90, 0); gfx_arc_to(x + w - r, y + h - r, r, 0, 90); gfx_arc_to(x + r, y + h - r, r, 90, 180); gfx_arc_to(x + r, y + r, r, 180, 270); }
  else { gfx_move(x + r, y); gfx_arc_to(x + r, y + r, r, 270, 180); gfx_arc_to(x + r, y + h - r, r, 180, 90); gfx_arc_to(x + w - r, y + h - r, r, 90, 0); gfx_arc_to(x + w - r, y + r, r, 0, -90); }
  gfx_close();
}
void gfx_rbox(Canvas& cv, float x, float y, float w, float h, float r, const Paint& p) { if (w <= 0 || h <= 0) return; gfx_begin(); rbox(x, y, w, h, r, false); gfx_fill(cv, p); }
void gfx_rbox_line(Canvas& cv, float x, float y, float w, float h, float r, float t, uint16_t c) {
  float u = t * 0.5f; gfx_begin(); rbox(x - u, y - u, w + t, h + t, r > 0 ? r + u : 0, false);
  if (w > t && h > t) rbox(x + u, y + u, w - t, h - t, r - u, true);
  gfx_fill(cv, gfx_solid(c));
}
void gfx_sector(Canvas& cv, float cx, float cy, float r0, float r1, float a0, float a1, const Paint& p, bool round_ends) {
  if (a1 <= a0 || r1 <= r0) return;
  if (r0 < 0) r0 = 0;
  gfx_begin();
  if (a1 - a0 >= 359.99f) { blob(cx, cy, r1); if (r0 > 0) { gfx_move(cx + r0, cy); gfx_arc_to(cx, cy, r0, 360, 0); } gfx_fill(cv, p); return; }
  float x, y, rm = (r0 + r1) * 0.5f, h = (r1 - r0) * 0.5f;
  gfx_arc_to(cx, cy, r1, a0, a1);
  if (round_ends) { gfx_polar(cx, cy, rm, a1, &x, &y); gfx_arc_to(x, y, h, a1, a1 + 180); }
  if (r0 > 0) gfx_arc_to(cx, cy, r0, a1, a0); else gfx_to(cx, cy);
  if (round_ends) { gfx_polar(cx, cy, rm, a0, &x, &y); gfx_arc_to(x, y, h, a0 + 180, a0 + 360); }
  gfx_fill(cv, p);
}
void gfx_dot(Canvas& cv, float cx, float cy, float r, const Paint& p) { if (r <= 0) return; gfx_begin(); blob(cx, cy, r); gfx_fill(cv, p); }
void gfx_circle(Canvas& cv, float cx, float cy, float r, float w, uint16_t c) { gfx_sector(cv, cx, cy, r - w * 0.5f, r + w * 0.5f, 0, 360, gfx_solid(c)); }
