#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"

static inline float lof(float a, float b) { return a < b ? a : b; }
static inline float hif(float a, float b) { return a > b ? a : b; }

/* coverage (0..255) of the shape being drawn; GUI thread only */
static uint8_t *cov;
static size_t cap;
static int reserve(int W, int H) {
  size_t n = (size_t)W * H;
  if (n <= cap) return 1;
  uint8_t *p = calloc(n, 1);
  if (!p) return 0;
  free(cov); cov = p; cap = n;
  return 1;
}
/* add an anti-aliased rectangle to the coverage */
static inline void add(float x0, float y0, float x1, float y1, int W, int H) {
  x0 = hif(x0, 0); y0 = hif(y0, 0); x1 = lof(x1, W); y1 = lof(y1, H);
  for (int x = (int)x0; x < x1; x++) {
    float wx = (lof(x1, x + 1) - hif(x0, x)) * 255;
    for (int y = (int)y0; y < y1; y++) {
      int v = cov[(size_t)y * W + x] + (int)(wx * (lof(y1, y + 1) - hif(y0, y)) + .5f);
      cov[(size_t)y * W + x] = v > 255 ? 255 : v;
    }
  }
}
/* paint one covered pixel, then clear its coverage */
static inline void paint(uint32_t *d, uint8_t *c8, uint32_t col) {
  unsigned a = *c8;
  uint32_t out = 0;
  unsigned keep = 255 - ((col >> 24) * a + 127) / 255;
  *c8 = 0;
  for (int s = 0; s < 32; s += 8) {
    unsigned c = (((col >> s) & 255) * a + 127) / 255 + (((*d >> s) & 255) * keep + 127) / 255;
    out |= (c > 255 ? 255 : c) << s;
  }
  *d = out;
}
/* blend_avx2.S, blend_sse2.S: paint() for n pixels at once, n a multiple of 32 */
typedef void blend_fn(uint32_t *d, uint8_t *cov, size_t n, uint32_t col);
#ifdef __x86_64__
blend_fn blend_avx2, blend_sse2;
#endif
/* paint premultiplied ARGB `col` through the coverage, then clear it */
static void blend(uint32_t *px, int stride, int W, int y0, int y1, uint32_t col) {
  size_t end = 0;
#ifdef __x86_64__
  static blend_fn *fast;
  if (!fast) fast = __builtin_cpu_supports("avx2") ? blend_avx2 : blend_sse2;
  end = (size_t)W & ~(size_t)31;
#endif
  for (int y = y0; y < y1; y++) {
    uint8_t *row = cov + (size_t)y * W;
    uint32_t *d = px + (size_t)y * stride;
#ifdef __x86_64__
    fast(d, row, end, col);
#endif
    for (size_t x = end; x < (size_t)W; x++)
      if (row[x]) paint(d + x, row + x, col);
  }
}
static void fill(uint32_t *px, int stride, int W, int H, int x0, int y0, int w, int h, uint32_t col) {
  for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < H; y++)
    for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < W; x++) px[(size_t)y * stride + x] = col;
}
#ifndef DRAW_NO_CAIRO
/* an image the size of the widget, kept between frames */
static cairo_surface_t *image(cairo_surface_t **keep, int W, int H) {
  if (!*keep || cairo_image_surface_get_width(*keep) != W || cairo_image_surface_get_height(*keep) != H) {
    if (*keep) cairo_surface_destroy(*keep);
    *keep = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
  }
  return cairo_surface_status(*keep) ? NULL : *keep;
}
static void show(cairo_t *cr, cairo_surface_t *sf) {
  cairo_set_source_surface(cr, sf, 0, 0);
  cairo_paint(cr);
}

/* indices into the parameter array, as in core.hpp */
enum { PRE = 2, SIZE = 3, DEC = 8, ER = 13, WET = 14 };

void draw_graph(cairo_t *cr, int w, int h, int s, const float *v, double r, double g, double b, double a) {
  static cairo_surface_t *keep;
  int W = w * s, H = h * s;
  cairo_surface_t *sf = image(&keep, W, H);
  if (!sf || !reserve(W, H)) return;
  cairo_surface_flush(sf);
  uint32_t *px = (uint32_t *)cairo_image_surface_get_data(sf);
  int st = cairo_image_surface_get_stride(sf) / 4;
  memset(px, 0, (size_t)st * H * 4);
  float span = hif(1, v[PRE] / 1000 + v[DEC]);
  for (int x = 0; x < w; x += 4) {
    float t = span * x / w - v[PRE] / 1000, y = 0;
    if (t >= 0) { /* same curve as shape() in core.hpp */
      float tail = v[WET] <= -59.9f ? 0 : 1 + v[WET] / 60 - t / v[DEC];
      float early = (t < 0.1f * (0.3f + v[SIZE] / 70) && v[ER] > -59.9f) ? 1 + v[ER] / 60 : 0;
      y = lof(1, hif(0, hif(tail, early)));
    }
    add(x * s, H - H * y, (x + 2) * s, H, W, H);
  }
  uint32_t col = (uint32_t)lround(a * 255) << 24 | (uint32_t)lround(r * a * 255) << 16 |
                 (uint32_t)lround(g * a * 255) << 8 | (uint32_t)lround(b * a * 255);
  blend(px, st, W, 0, H, col);
  cairo_surface_mark_dirty(sf);
  cairo_surface_set_device_scale(sf, s, s);
  show(cr, sf);
}

#endif

void scope_pixels(uint32_t *px, int st, int w, int h_all, int s, const void *lo_, const void *hi_, int ring, int cols,
                  unsigned end, const int on[3]) {
  const _Atomic float *lo = lo_, *hi = hi_;
  const uint32_t grid = 0xff005926, green = 0xff00ff00;
  int W = w * s, Hall = h_all * s;
  if (!reserve(W, Hall)) return;
  fill(px, st, W, Hall, 0, 0, W, Hall, 0xff000000);
  int shown = on[0] + on[1] + on[2], H = h_all / (shown ? shown : 1);
  float cw = hif(1, (float)w / cols);
  for (int t = 0, slot = 0; t < 3; t++) {
    if (!on[t]) continue;
    int top = slot++ * H + 2, th = H - 4;
    float mid = top + th / 2.f;
    for (int k = 0; k <= 4; k++) fill(px, st, W, Hall, 0, (int)(top + th * k / 4.0) * s, W, s, grid);
    for (int c = 0; c < cols; c++)
      if ((end + c) % 25 == 0) fill(px, st, W, Hall, (int)(1.0 * c * w / cols) * s, top * s, s, th * s, grid);
    for (int c = 0; c < cols; c++) {
      int i = t * ring + (end - cols + c) % ring;
      float x = (float)c * w / cols;
      float y0 = mid - atomic_load_explicit(&hi[i], memory_order_relaxed) * th / 2;
      float y1 = mid - atomic_load_explicit(&lo[i], memory_order_relaxed) * th / 2;
      add(x * s, y0 * s, (x + cw) * s, (y0 + hif(1, y1 - y0)) * s, W, Hall);
    }
    int from = (top - 1) * s, to = (top + th + 2) * s;
    blend(px, st, W, from < 0 ? 0 : from, to > Hall ? Hall : to, green);
  }
}

#ifndef DRAW_NO_CAIRO
void draw_scope(cairo_t *cr, int w, int h_all, int s, const void *lo, const void *hi, int ring, int cols,
                unsigned end, const int on[3]) {
  static cairo_surface_t *keep;
  cairo_surface_t *sf = image(&keep, w * s, h_all * s);
  if (!sf) return;
  cairo_surface_flush(sf);
  scope_pixels((uint32_t *)cairo_image_surface_get_data(sf), cairo_image_surface_get_stride(sf) / 4,
               w, h_all, s, lo, hi, ring, cols, end, on);
  int shown = on[0] + on[1] + on[2], H = h_all / (shown ? shown : 1);
  cairo_surface_mark_dirty(sf);
  cairo_surface_set_device_scale(sf, s, s);
  cairo_t *tc = cairo_create(sf);
  static const char *names[3] = {"DRY", "WET", "MIX"};
  cairo_set_source_rgb(tc, 0, 1, 0);
  for (int t = 0, slot = 0; t < 3; t++)
    if (on[t]) { cairo_move_to(tc, 6, slot++ * H + 14); cairo_show_text(tc, names[t]); }
  cairo_destroy(tc);
  show(cr, sf);
}
#endif
