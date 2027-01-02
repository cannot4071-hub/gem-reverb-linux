// Gem 60 Chorus settings, as stored in the patch. Ranges and defaults are GEM 60 CHORUS's own.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

enum { CH_ON, CH_TYPE, CH_MIX, CH_OUT, CH_MONO, CH_LEVEL, CH_SPEED, CH_SPEEDON, CH_N };
struct ChorusParam { float lo, hi, step, def; };
static const ChorusParam CHP[CH_N] = {
  {0, 1, 1, 1}, {0, 1, 1, 0}, {0, 100, 1, 50}, {-24, 6, 0.1f, 0},
  {0, 1, 1, 0}, {0, 1, 1, 0}, {0.5f, 2, 0.1f, 1}, {0, 1, 1, 1}};

inline float chorusSnap(int i, float v) {
  const ChorusParam &p = CHP[i];
  unsigned bits; __builtin_memcpy(&bits, &v, 4); // -ffast-math makes isfinite() unreliable
  if ((bits & 0x7f800000u) == 0x7f800000u) return p.def;
  v = p.lo + std::round((v - p.lo) / p.step) * p.step;
  return std::max(p.lo, std::min(p.hi, v));
}
inline std::string chorusText(int i, float v) {
  char s[24];
  std::snprintf(s, sizeof s, i == CH_MIX ? "%.0f %%" : i == CH_OUT ? "%.1f dB" : "%.1fx", v);
  return s;
}
