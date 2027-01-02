/* Direct-to-pixel drawing for the GTK oscilloscope and response graph (draw.c).
   w, h are widget sizes; scale is the HiDPI factor. */
#pragma once
#include <cairo.h>
#ifdef __cplusplus
extern "C" {
#endif
/* v: the engine's parameter array; r, g, b, a: the theme's text colour */
void draw_graph(cairo_t *, int w, int h, int scale, const float *v, double r, double g, double b, double a);
/* lo, hi: 3 rings of `ring` atomic floats; end: one past the rightmost column; on: DRY, WET, MIX */
void draw_scope(cairo_t *, int w, int h, int scale, const void *lo, const void *hi, int ring, int cols, unsigned end, const int on[3]);
#ifdef __cplusplus
}
#endif
