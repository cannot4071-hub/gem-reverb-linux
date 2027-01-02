#include <math.h>
#include <string.h>
#include "eq.h"

#define FS 48000.f
#define TAU_ 6.28318531f
const float EQ_HZ[EQ_BANDS] = {20,25,31.5f,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,
                               2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000};

typedef void bands_fn(float *io, long n, const float *k, float *z);
typedef void an_fn(const float *io, long n, const float *k, float *z, float *sum);
bands_fn eq_bands_sse2, eq_bands_avx2;
an_fn eq_an_sse2, eq_an_avx2;
void eq_out(float *io, long n, float *lim, float g, float step);
int eq_avx2 = -1; /* -1: ask the CPU */
static int fast(void) {
  if (eq_avx2 < 0) eq_avx2 = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
  return eq_avx2;
}

static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* one shape of the morph, read at a fractional band position (after Shift) */
static float shaped(const float *s, int pan, float morph, float pos) {
  if (pos < 0 || pos > EQ_BANDS - 1) return 0;
  int bank = (int)morph, b = (int)pos;
  if (bank > 7) bank = 7;
  if (b > EQ_BANDS - 2) b = EQ_BANDS - 2;
  float fm = morph - bank, fb = pos - b, r[2];
  for (int i = 0; i < 2; i++) {
    int k = bank + i; /* morph 1..8 */
    const float *x = s + (pan ? EQ_PANAT(k, 0) : EQ_VOLAT(k, 0));
    r[i] = x[b] + fb * (x[b + 1] - x[b]);
  }
  return r[0] + fm * (r[1] - r[0]);
}

void eq_target(const float *s, EqTarget *t) {
  float morph = clampf(s[EQ_MORPH], 1, 8), mix = s[EQ_MIX] / 100;
  for (int b = 0; b < EQ_BANDS; b++) {
    float v = 0, pan = 0;
    if (s[EQ_STAT(b)] > 0.5f) {
      float pos = b - s[EQ_SHIFT];
      v = clampf(mix * shaped(s, 0, morph, pos) + s[EQ_VOLAT(0, b)], -EQ_RANGE, EQ_RANGE);
      pan = clampf(shaped(s, 1, morph, pos) + s[EQ_PANAT(0, b)], -1, 1);
    }
    /* panning a band turns down the opposite side */
    t->db[0][b] = v + (pan > 0 ? fmaxf(-24, 20 * log10f(fmaxf(1 - pan, 0.063f))) : 0);
    t->db[1][b] = v + (pan < 0 ? fmaxf(-24, 20 * log10f(fmaxf(1 + pan, 0.063f))) : 0);
  }
  t->vol = s[EQ_VOL];
  t->bw = s[EQ_BW];
  t->tau = 0.005f * powf(200, s[EQ_SMOOTH] / 100); /* 5 ms .. 1 s */
}

void eq_reset(Eq *e) {
  memset(e, 0, sizeof *e);
  e->lim = 1;
  e->bw = -1;
  e->k[7][0][6] = e->k[7][0][7] = 1;
  for (int b = 0; b < EQ_BANDS; b++) {
    float w = TAU_ * EQ_HZ[b] / FS, al = sinf(w) / (2 * 4.3f), nn = 1 / (1 + al);
    e->ak[0][b] = al * nn; e->ak[1][b] = -2 * cosf(w) * nn; e->ak[2][b] = (1 - al) * nn;
  }
}

static void peak(float *c, float hz, float db, float q) {
  float A = powf(10, db / 40), w = TAU_ * hz / FS, al = sinf(w) / (2 * q), cw = cosf(w), n = 1 / (1 + al / A);
  c[0] = (1 + al * A) * n; c[8] = -2 * cw * n; c[16] = (1 - al * A) * n; c[24] = -2 * cw * n; c[32] = (1 - al / A) * n;
}

void eq_process(Eq *e, float *io, int n, const float *state, int enabled) {
  if (!enabled && !e->active) return;
  EqTarget t;
  eq_target(state, &t);
  if (!enabled) { memset(t.db, 0, sizeof t.db); t.vol = 0; t.tau = 0.01f; }
  float k = 1 - expf(-n / (FS * t.tau)), q = 8 * powf(0.125f, t.bw / 100);
  int moved = fabsf(t.bw - e->bw) > 1e-3f, active = 0;
  e->bw = t.bw;
  for (int ch = 0; ch < 2; ch++)
    for (int b = 0; b < EQ_BANDS; b++) {
      float d = t.db[ch][b] - e->cur[ch][b], *c = &e->k[b >> 2][0][(b & 3) * 2 + ch];
      if (d != 0 || moved) {
        e->cur[ch][b] = fabsf(d) < 0.005f ? t.db[ch][b] : e->cur[ch][b] + k * d;
        peak(c, EQ_HZ[b], e->cur[ch][b], q);
      } else if (!*c) peak(c, EQ_HZ[b], 0, q);
      active |= e->cur[ch][b] != 0;
    }
  (fast() ? eq_bands_avx2 : eq_bands_sse2)(io, n, &e->k[0][0][0], &e->z[0][0][0]);
  float from = e->vol, dv = t.vol - e->vol;
  e->vol = fabsf(dv) < 0.005f ? t.vol : e->vol + k * dv;
  active |= e->vol != 0;
  float g = powf(10, from / 20), step = (powf(10, e->vol / 20) - g) / n;
  eq_out(io, n, &e->lim, g, step); /* volume and a safety limiter */
  e->active = active || enabled;
}

void eq_analyze(Eq *e, const float *io, int n, float *energy) {
  float sum[32] = {0};
  (fast() ? eq_an_avx2 : eq_an_sse2)(io, n, &e->ak[0][0], &e->az[0][0], sum);
  for (int b = 0; b < EQ_BANDS; b++) energy[b] += sum[b];
}
