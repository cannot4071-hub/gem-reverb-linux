// The reverb engine, included by core.hpp. Works on a block at a time: input filters, early
// reflections, allpasses, the 8-line delay network in hand-written SSE2/AVX2, then gains and limiter.
// x86-64 builds carry a plain version and an AVX2+FMA one; the CPU picks at startup.
#pragma once
#include "engine/kernels.h"

typedef float v4 __attribute__((vector_size(16)));
typedef float v8 __attribute__((vector_size(32)));
typedef int i4 __attribute__((vector_size(16)));
typedef int i8 __attribute__((vector_size(32)));
#define PM 65535u
#define LM 16383u
#if defined(__x86_64__)
#define CLONES __attribute__((target_clones("arch=x86-64-v3", "default")))
#else
#define CLONES
#endif

struct Taps { unsigned pd, l[8], r[8]; };
struct ReverbState {
  float pre[65536], ap[6][16384], fdn[8][16384 + 3]; // +3: copy of the start, so 4 samples load at once
  float len[8], lo[8], hf[8], g[4], lp0, lp1, hp0, hp1, phase, env, lim, fade;
  unsigned w;
  Taps from, to;
};

#define EARLY(T, at, a, b, c) do { a = 0; b = 0; for (int i = 0; i < 8; i++) { float k = (0.6f - 0.06f * i) * 0.6f; \
  a += s->pre[((at) + 1 - (T).l[i]) & PM] * k; b += s->pre[((at) + 1 - (T).r[i]) & PM] * (i & 1 ? -k : k); } c = s->pre[((at) + 1 - (T).pd) & PM]; } while (0)
#define SHUF8(x,...) __builtin_shuffle(x, (i8){__VA_ARGS__})

static inline float coef(float hz) { return 1 - std::exp(-6.2831853f * hz / 48000); }

CLONES static void reverbRun(ReverbState *s, float *__restrict io, int n, const float *v, int flags, Scope *sc) {
  static const int base[8] = {1559,1931,2333,2791,3209,3671,4177,4759};
  static const float erms[8] = {4.3f,7.9f,12.7f,17.9f,23.3f,31.1f,41.9f,53.7f};
  static const unsigned apl[6] = {142,107,379,277,89,53};
  const float TAU = 6.2831853f, FS = 48000;
  const int freeze = flags & 1, bypass = flags & 2;
  float scale = 0.3f + v[3] / 70; v8 step, gl, gh, len, lo, hf;
  s->phase = fmodf(s->phase + TAU * v[6] * n / FS, TAU);
  for (int i = 0; i < 8; i++) {
    float target = base[i] * scale + v[5] * 0.24f * (1 + sinf(s->phase + i * TAU / 8));
    if (s->len[i] == 0) s->len[i] = target;
    float st = std::max<float>(-0.25f, std::min<float>(0.25f, (target - s->len[i]) / n));
    step[i] = freeze ? 0 : st; len[i] = s->len[i]; lo[i] = s->lo[i]; hf[i] = s->hf[i];
    gh[i] = powf(10.f, -3 * s->len[i] / (FS * v[8]));
    gl[i] = powf(10.f, -3 * s->len[i] / (FS * v[8] * v[10]));
  }
  const float ahc = coef(v[0]), alc = coef(v[1]), ax = coef(v[11]);
  const float ad = v[9] > 19900 ? 1 : coef(v[9]), diff = 0.0075f * v[4], send = v[7] * 0.0015f, dk = v[16] * 0.01f;
  const float want[4] = {bypass ? 1 : gain(v[12]), bypass ? 0 : gain(v[13]), bypass ? 0 : gain(v[14]), v[15] / 100};
  Taps t; t.pd = (unsigned)(v[2] * FS / 1000) + 1;
  for (int i = 0; i < 8; i++) { t.l[i] = t.pd + (unsigned)(erms[i] * scale * FS / 1000); t.r[i] = t.pd + (unsigned)(erms[i] * 1.13f * scale * FS / 1000); }
  if (!s->to.pd) s->to = t; else if (s->fade >= 1 && memcmp(&t, &s->to, sizeof t)) { s->from = s->to; s->to = t; s->fade = 0; }
  const unsigned w = s->w;
  float el[256], er[256], d[256];
  /* 1: input filters into the pre-delay (Assembly) */
  { float st[4] = {s->lp0, s->lp1, s->hp0, s->hp1};
    (rvAvx2 ? input_avx2 : input_sse2)(s->pre, io, n, w, st, v[17] > 0.5f, ahc, alc);
    s->lp0 = st[0]; s->lp1 = st[1]; s->hp0 = st[2]; s->hp1 = st[3]; }
  /* 2: early reflections, all 8 taps in one pass (Assembly); C only splits at ring wraps */
  if (s->fade >= 1) {
    float *const dst[2] = {el, er};
    for (int side = 0; side < 2; side++) {
      const unsigned *tap = side ? s->to.r : s->to.l;
      float gain8[8];
      for (int i = 0; i < 8; i++) { float k = (0.6f - 0.06f * i) * 0.6f; gain8[i] = side && (i & 1) ? -k : k; }
      for (int f = 0; f < n;) {
        const float *src[8]; int c = n - f;
        for (int i = 0; i < 8; i++) { unsigned r = (w + f + 1 - tap[i]) & PM; src[i] = &s->pre[r]; c = std::min<int>(c, PM + 1 - r); }
        (rvAvx2 ? early_avx2 : early_sse2)(dst[side] + f, src, gain8, c);
        f += c;
      }
    }
    for (int f = 0; f < n; f++) d[f] = s->pre[(w + f + 1 - s->to.pd) & PM];
  } else for (int f = 0; f < n; f++) { // crossfade after a size or pre-delay change (rare)
    float a, b, c; EARLY(s->to, w + f, a, b, c);
    if (s->fade < 1) { float a0, b0, c0; EARLY(s->from, w + f, a0, b0, c0);
      a = a0 + s->fade * (a - a0); b = b0 + s->fade * (b - b0); c = c0 + s->fade * (c - c0); s->fade += 1.f / 1024; }
    el[f] = a; er[f] = b; d[f] = c;
  }
  for (int f = 0; f < n; f++) d[f] += send * (el[f] + er[f]);
  /* 3: allpasses; every delay is at least 53 samples, so runs vectorise */
  for (int i = 0; i < 6; i++)
    for (int f = 0; f < n;) {
      unsigned wi = (w + f) & LM, ri = (w + f - apl[i]) & LM;
      int c = n - f;
      if (c > (int)apl[i]) c = apl[i];
      if (c > (int)(LM + 1 - wi)) c = LM + 1 - wi;
      if (c > (int)(LM + 1 - ri)) c = LM + 1 - ri;
      (rvAvx2 ? allpass_avx2 : allpass_sse2)(&d[f], &s->ap[i][wi], &s->ap[i][ri], c, diff);
      f += c;
    }
  /* 4: delay network, 8 lines at once */
  float wl[256], wr[256];
  if (__builtin_expect(!freeze, 1)) {
    FdnArgs q;
    for (int i = 0; i < 8; i++) { q.len[i] = len[i]; q.step[i] = step[i]; q.lo[i] = lo[i]; q.hf[i] = hf[i]; q.gl[i] = gl[i]; q.gh[i] = gh[i]; }
    q.ax = ax; q.ad = ad; q.fdn = &s->fdn[0][0]; q.d = d; q.wl = wl; q.wr = wr; q.w = w; q.n = n;
    (rvAvx2 ? fdn_avx2 : fdn_sse2)(&q);
    for (int i = 0; i < 8; i++) { s->len[i] = q.len[i]; s->lo[i] = q.lo[i]; s->hf[i] = q.hf[i]; }
  } else { // frozen tail: no input, no filtering
    const v8 alt = {1,-1,1,-1,1,-1,1,-1}, two = {1,1,-1,-1,1,1,-1,-1}, four = {1,1,1,1,-1,-1,-1,-1};
    for (int f = 0; f < n; f++) {
      const unsigned at = w + f;
      len += step;
      v8 o;
      for (int i = 0; i < 8; i++) o[i] = s->fdn[i][(at - (unsigned)lroundf(len[i])) & LM];
      const v8 l = o * alt, r = o * two;
      wl[f] = l[0] + l[1] + l[2] + l[3] + l[4] + l[5] + l[6] + l[7];
      wr[f] = r[0] + r[1] + r[2] + r[3] + r[4] + r[5] + r[6] + r[7];
      o = SHUF8(o, 1,0,3,2,5,4,7,6) + o * alt;
      o = SHUF8(o, 2,3,0,1,6,7,4,5) + o * two;
      o = SHUF8(o, 4,5,6,7,0,1,2,3) + o * four;
      const v8 put = o * 0.35355339f; // no input while frozen
      const unsigned wi = at & LM;
      for (int i = 0; i < 8; i++) s->fdn[i][wi] = put[i];
      if (__builtin_expect(wi < 3, 0)) for (int i = 0; i < 8; i++) s->fdn[i][wi + LM + 1] = put[i];
    }
  }
  /* 5: gains, ducking, width, limiter (Assembly) */
  { float in[512], dryT[512], wetT[512];
    if (sc) memcpy(in, io, n * 2 * sizeof(float));
    OutArgs o{{s->g[0], s->g[1], s->g[2], s->g[3]}, {want[0], want[1], want[2], want[3]}, s->env, s->lim, dk, n,
              io, el, er, wl, wr, dryT, wetT};
    (rvAvx2 ? out_avx2 : out_sse2)(&o);
    if (sc) { const float *const trace[3] = {dryT, wetT, io}; sc->block(trace, in, n); }
    for (int i = 0; i < 4; i++) s->g[i] = o.g[i];
    s->env = o.env; s->lim = o.lim; }
  s->w = w + n;
}

class Reverb {
  std::unique_ptr<ReverbState> s{new ReverbState()};
public:
  Reverb() { s->lim = s->fade = 1; }
  // io: interleaved stereo, processed in place, at most 256 frames
  void process(float *io, int n, const float *v, bool bypass, bool freeze = false, Scope *sc = nullptr) {
    reverbRun(s.get(), io, n, v, (freeze ? 1 : 0) | (bypass ? 2 : 0), sc);
  }
};
#undef PM
#undef LM
#undef CLONES
#undef EARLY
#undef SHUF8
