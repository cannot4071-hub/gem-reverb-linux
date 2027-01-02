// What the three front ends share for remembered settings and A/B
#pragma once
#include "core.hpp"
#include "ab.h"
static_assert(NP == ST_NP, "settings.h is out of step with core.hpp");

inline std::string settingsPath() { return presetDir() + "/settings.txt"; }
// Defaults, then whatever was saved, with every value forced into its range.
inline Settings loadState() {
  Settings s{};
  std::memcpy(s.v, FACTORY[0].v, sizeof s.v);
  std::snprintf(s.preset, sizeof s.preset, "%s", FACTORY[0].name.c_str());
  s.traces[0] = s.traces[1] = s.traces[2] = 1; s.width = 720; s.height = 420;
  settings_load(settingsPath().c_str(), &s);
  for (int i = 0; i < NP; i++) {
    unsigned bits; std::memcpy(&bits, &s.v[i], 4); // -ffast-math makes isfinite() unreliable
    if ((bits & 0x7f800000u) == 0x7f800000u) s.v[i] = FACTORY[0].v[i];
    if (i < SIDE) s.v[i] = std::max(P[i].lo, std::min(P[i].hi, s.v[i]));
  }
  s.width = std::max(320, std::min(8000, s.width)); s.height = std::max(200, std::min(8000, s.height));
  return s;
}
inline void saveState(const Settings &s) { settings_save(settingsPath().c_str(), &s); }
