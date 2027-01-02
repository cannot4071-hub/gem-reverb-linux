/* Direct-to-pixel drawing for the GTK oscilloscope and response graph (draw.c).
   w, h are widget sizes; scale is the HiDPI factor. */
#pragma once
#include <stdint.h>
#ifndef DRAW_NO_CAIRO
#include <cairo.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* the oscilloscope into premultiplied ARGB pixels, (w*scale) x (h*scale); stride in pixels */
void scope_pixels(uint32_t *px, int stride, int w, int h, int scale, const void *lo, const void *hi, int ring, int cols,
                  unsigned end, const int on[3]);
#ifndef DRAW_NO_CAIRO
/* v: the engine's parameter array; r, g, b, a: the theme's text colour */
void draw_graph(cairo_t *, int w, int h, int scale, const float *v, double r, double g, double b, double a);
/* lo, hi: 3 rings of `ring` atomic floats; end: one past the rightmost column; on: DRY, WET, MIX */
void draw_scope(cairo_t *, int w, int h, int scale, const void *lo, const void *hi, int ring, int cols, unsigned end, const int on[3]);
#endif
#ifdef __cplusplus
}
#endif
