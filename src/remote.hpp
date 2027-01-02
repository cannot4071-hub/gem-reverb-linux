// Gem Reverb's view of the engine that Gem DJ runs.
#pragma once
#include "link.hpp"

struct Remote {
  Link link;
  std::atomic<float> (&p)[NP] = link.m->rv;
  std::atomic<bool> &bypass = link.m->bypass, &freeze = link.m->freeze;
  Scope &scope = link.m->scope;
  // like 1.1, these are not remembered after the app closes
  ~Remote() { bypass = false; freeze = false; link.m->wetOn = true; }
  void read(float *v) const { for (int i = 0; i < NP; i++) v[i] = p[i]; }
};
