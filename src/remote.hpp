// Gem Reverb's view of one reverb in the patch that Gem DJ runs.
#pragma once
#include "link.hpp"

struct Remote {
  Link link;
  int slot = SPARE;
  std::atomic<float> *p; std::atomic<bool> *bypass, *freeze, *wetOn; Scope *scope;
  Remote() { bind(pickSlot(*link.m, P_REVERB, -1)); }
  // like 1.1, bypass, freeze and the WET mute are not remembered after the app closes
  ~Remote() { for (auto &q : link.m->plug) { q.bypass = q.freeze = false; q.wetOn = true; } savePatch(*link.m); }
  // Show another reverb (or the first one left, if this one was removed). true if it changed.
  bool follow(int want) {
    want = pickSlot(*link.m, P_REVERB, want);
    if (want == slot) return false;
    bind(want);
    return true;
  }
  void read(float *v) const { for (int i = 0; i < NP; i++) v[i] = p[i]; }
private:
  void bind(int s) { slot = s; Plugin &q = link.m->plug[s]; p = q.rv; bypass = &q.bypass; freeze = &q.freeze; wetOn = &q.wetOn; scope = &q.scope; }
};
