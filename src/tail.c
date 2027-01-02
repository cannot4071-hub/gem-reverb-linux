#include <math.h>
#include <string.h>
#include "tail.h"
#define PM 65535u
#define LM 16383u

void tail_run(Tail *restrict t, float *restrict out, int n, float *restrict tap) {
  float len[8], lo[8], hf[8];
  float lp0 = t->lp[0], lp1 = t->lp[1], hp0 = t->hp[0], hp1 = t->hp[1];
  float g0 = t->g[0], g1 = t->g[1], g2 = t->g[2], g3 = t->g[3], env = t->env, lim = t->lim;
  memcpy(len, t->len, sizeof len); memcpy(lo, t->lo, sizeof lo); memcpy(hf, t->hf, sizeof hf);
  for (int f = 0; f < n; f++) {
    float x = 0;
    lp0 += t->ahc * (x - lp0); x = lp0; lp1 += t->ahc * (x - lp1); x = lp1;
    hp0 += t->alc * (x - hp0); x -= hp0;
    hp1 += t->alc * (x - hp1); x -= hp1;
    float *pre = t->pre.b;
    pre[t->pre.w++ & PM] = x;
    const unsigned at = t->pre.w;
    float el = 0, er = 0;
    for (int i = 0; i < 8; i++) {
      float a = 0.6f - 0.06f * i;
      el += pre[(at - t->l[i]) & PM] * a * 0.6f;
      er += pre[(at - t->r[i]) & PM] * (i & 1 ? -a : a) * 0.6f;
    }
    float d = pre[(at - t->pd) & PM];
    d += t->send * (el + er);
    static const unsigned apl[6] = {142,107,379,277,89,53};
    for (int i = 0; i < 6; i++) {
      TailLine *q = &t->ap[i];
      float z = q->b[(q->w - apl[i]) & LM], y = d - t->diff * z;
      q->b[q->w++ & LM] = y; d = z + t->diff * y;
    }
    float o[8], wl = 0, wr = 0;
    for (int i = 0; i < 8; i++) {
      len[i] += t->step[i];
      const float *b = t->fdn[i].b;
      const unsigned w = t->fdn[i].w, k = (unsigned)len[i];
      float u = len[i] - k;
      float a = b[(w - k + 1) & LM], p = b[(w - k) & LM], c = b[(w - k - 1) & LM], e = b[(w - k - 2) & LM];
      float s = p + 0.5f * u * (c - a + u * (2*a - 5*p + 4*c - e + u * (3*(p - c) + e - a)));
      lo[i] += t->ax * (s - lo[i]);
      s = t->gl[i] * lo[i] + t->gh[i] * (s - lo[i]);
      hf[i] += t->ad * (s - hf[i]);
      o[i] = hf[i];
      wl += (i & 1 ? -o[i] : o[i]);
      wr += (i & 2 ? -o[i] : o[i]);
    }
    for (int h = 1; h < 8; h <<= 1)
      for (int i = 0; i < 8; i++)
        if (!(i & h)) { float a = o[i], b = o[i+h]; o[i] = a + b; o[i+h] = a - b; }
    for (int i = 0; i < 8; i++) t->fdn[i].b[t->fdn[i].w++ & LM] = o[i] * 0.35355339f + (i % 3 ? -d : d) * 0.35f;

    g0 += 0.002f * (t->want[0] - g0); g1 += 0.002f * (t->want[1] - g1);
    g2 += 0.002f * (t->want[2] - g2); g3 += 0.002f * (t->want[3] - g3);
    env += 0.00008f * (0 - env);
    float e4 = env * 4, duck = 1 - t->duck * (e4 < 1.f ? e4 : 1.f);
    float ml = g1 * el + g2 * wl * 0.45f, mr = g1 * er + g2 * wr * 0.45f;
    ml *= duck; mr *= duck;
    float mid = 0.5f * (ml + mr), side = 0.5f * (ml - mr) * g3;
    float outL = mid + side, outR = mid - side;
    float aL = fabsf(outL), aR = fabsf(outR), top = aL < aR ? aR : aL, need = top > 0.999f ? 0.999f / top : 1;
    lim = need < lim ? need : lim + 0.0002f * (need - lim);
    out[2*f] = outL * lim; out[2*f+1] = outR * lim;
    if (tap) {
      float *q = tap + 7*f;
      const float step24 = 1.f / 8388608;
      q[0] = 0; q[1] = 0; q[2] = outL; q[3] = outR; q[4] = out[2*f]; q[5] = out[2*f+1];
      q[6] = fabsf(out[2*f]) >= step24 || fabsf(out[2*f+1]) >= step24;
    }
  }
  memcpy(t->len, len, sizeof len); memcpy(t->lo, lo, sizeof lo); memcpy(t->hf, hf, sizeof hf);
  t->lp[0] = lp0; t->lp[1] = lp1; t->hp[0] = hp0; t->hp[1] = hp1;
  t->g[0] = g0; t->g[1] = g1; t->g[2] = g2; t->g[3] = g3; t->env = env; t->lim = lim;
}
