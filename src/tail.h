/* The silent tail: the reverb loop for a block whose input is all zeros, in C.
   It works directly on the C++ engine's delay lines, so there is no second copy of the sound. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { float *b; unsigned w; } TailLine;
typedef struct {
  TailLine pre, ap[6], fdn[8];
  float len[8], lo[8], hf[8], lp[2], hp[2], g[4], env, lim;
  /* fixed for the block */
  float step[8], gl[8], gh[8], want[4], ahc, alc, ax, ad, diff, send, duck, width;
  unsigned pd, l[8], r[8];
} Tail;
/* out: n stereo frames. tap (may be NULL): 7 values per frame, for the oscilloscope. */
void tail_run(Tail *, float *out, int n, float *tap);
#ifdef __cplusplus
}
#endif
