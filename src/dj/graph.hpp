// Runs the patch. Every plugin in it is processed, wired or not, so tails ring out naturally.
#pragma once
#include "../link.hpp"
#include "../chorus/dsp.h"

class Patch {
  struct Node { std::unique_ptr<Reverb> rv; std::unique_ptr<Eq> eq; std::unique_ptr<Chorus> ch; unsigned gen = 0; int kind = P_NONE; unsigned quiet = 0; };
  static constexpr unsigned SLEEP = 96000; // 2 s of silence in and out: nothing left to ring
  static constexpr float RAMP = 1.f / 480; // wires fade over 10 ms, so rewiring does not click
  Node node[PLUGS];
  float buf[NODES][512] = {}, gain[NODES][NODES] = {}, ev[EQ_N];

  static float peak(const float *x, int n) { float p = 0; for (int i = 0; i < 2 * n; i++) p = std::max(p, std::fabs(x[i])); return p; }
  bool feeding(int src) const { for (int d = 0; d < NODES; d++) if (gain[d][src] > 0) return true; return false; }

  void mix(int d, int n, unsigned wires) {
    std::memset(buf[d], 0, 2 * n * sizeof(float));
    for (int s = 0; s < NODES; s++) {
      const float want = wires >> s & 1 ? 1 : 0;
      float g = gain[d][s];
      if (g == want) { if (g > 0) for (int i = 0; i < 2 * n; i++) buf[d][i] += buf[s][i]; continue; }
      const float step = want > g ? RAMP : -RAMP;
      for (int f = 0; f < n; f++) {
        g = std::max(0.f, std::min(1.f, g + step));
        buf[d][2 * f] += g * buf[s][2 * f]; buf[d][2 * f + 1] += g * buf[s][2 * f + 1];
      }
      gain[d][s] = g;
    }
  }
  void run(int i, int n, Live &m) {
    Node &x = node[i]; Plugin &p = m.plug[i];
    float *io = buf[i + 1];
    const bool silent = peak(io, n) == 0;
    bool audible = true; // only an audible plugin can be judged as rung out
    if (x.kind == P_REVERB) {
      float v[NP];
      for (int k = 0; k < NP; k++) v[k] = p.rv[k];
      if (!p.wetOn) v[WET] = -60;
      const bool on = m.reverbOn && p.on, bypass = !on || p.bypass, freeze = on && p.freeze;
      audible = !bypass && !freeze && v[WET] > -59.9f;
      if (silent && audible && x.quiet >= SLEEP) return;
      x.rv->process(io, n, v, bypass, freeze, &p.scope); // off = the engine's click-free bypass
    } else if (x.kind == P_CHORUS) {
      if (silent && x.quiet >= SLEEP) return;
      float v[CH_N];
      for (int k = 0; k < CH_N; k++) v[k] = p.ch[k];
      x.ch->process(io, n, v, m.chorusOn && p.on);
    } else {
      if (p.analyze) {
        float e[EQ_BANDS] = {};
        eq_analyze(x.eq.get(), io, n, e);
        for (int b = 0; b < EQ_BANDS; b++) p.energy[b] = p.energy[b] + e[b];
        p.frames += n;
      }
      if (silent && x.quiet >= SLEEP) return;
      for (int k = 0; k < EQ_N; k++) ev[k] = p.eq[k];
      eq_process(x.eq.get(), io, n, ev, m.eqOn && p.on && !p.eqBypass); // off = passes straight through
    }
    x.quiet = silent && audible && peak(io, n) < 1e-6f ? std::min(x.quiet + n, SLEEP) : 0;
  }
  float lim = 1;

public:
  // Creates and drops DSP state as plugins are added and removed
  void prepare(Live &m) {
    for (int i = 0; i < PLUGS; i++) {
      Node &x = node[i];
      const int type = m.plug[i].type;
      const unsigned gen = m.plug[i].gen;
      if (type != P_NONE && (type != x.kind || gen != x.gen)) {
        x = Node();
        x.kind = type; x.gen = gen;
        if (type == P_REVERB) x.rv.reset(new Reverb);
        else if (type == P_CHORUS) x.ch.reset(new Chorus);
        else { x.eq.reset(new Eq); eq_reset(x.eq.get()); }
        for (int s = 0; s < NODES; s++) gain[i + 1][s] = gain[s][i + 1] = 0;
      } else if (type == P_NONE && x.kind != P_NONE && !feeding(i + 1)) { // removed, and faded out
        x = Node();
        std::memset(buf[i + 1], 0, sizeof buf[0]);
      }
    }
  }
  // io: interleaved stereo in place, at most 256 frames. Unwired input leaves the output silent.
  void process(float *io, int n, Live &m) {
    prepare(m);
    unsigned pending = 1u << NODE_OUT, wires[NODES], deps[NODES];
    for (int i = 0; i < PLUGS; i++) if (node[i].kind != P_NONE) pending |= 1u << (i + 1);
    for (int d = 0; d < NODES; d++) {
      wires[d] = m.route[d];
      deps[d] = wires[d];
      for (int s = 0; s < NODES; s++) if (gain[d][s] > 0) deps[d] |= 1u << s;
    }
    std::memcpy(buf[NODE_IN], io, 2 * n * sizeof(float));
    while (pending) {
      int next = -1;
      for (int d = 1; d < NODES && next < 0; d++) if (pending >> d & 1 && !(deps[d] & pending)) next = d;
      if (next < 0) next = __builtin_ctz(pending); // a loop only exists while wires cross-fade
      pending &= ~(1u << next);
      mix(next, n, wires[next]);
      if (next != NODE_OUT) run(next - 1, n, m);
    }
    for (int f = 0; f < n; f++) { // parallel paths add up, so limit the sum
      const float a = buf[NODE_OUT][2 * f], b = buf[NODE_OUT][2 * f + 1], top = std::max(std::fabs(a), std::fabs(b));
      const float need = top > 0.999f ? 0.999f / top : 1;
      lim = need < lim ? need : lim + 0.0002f * (need - lim);
      io[2 * f] = a * lim; io[2 * f + 1] = b * lim;
    }
  }
};
