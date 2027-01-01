#include <cassert>
#include "../src/core.hpp"
int main() {
  for (auto &p : FACTORY) {
    Reverb rv; float buf[512], early = 0, late = 0;
    for (int i = 0; i < SIDE; i++) assert(p.v[i] >= P[i].lo && p.v[i] <= P[i].hi);
    for (int b = 0; b < 1500; b++) { // 8 s: 0.25 s of signal, then the tail
      for (int f = 0; f < 256; f++) buf[2*f] = buf[2*f+1] = b < 47 ? 0.5f * std::sin(f * 0.17f + b) : 0;
      rv.process(buf, 256, p.v, false);
      for (float s : buf) { assert(std::isfinite(s) && std::fabs(s) <= 1); if (b >= 47 && b < 400) early += s*s; if (b >= 1147) late += s*s / 1; }
    }
    assert(early > 0);
    if (p.v[DEC] < 6) assert(late < early);
    for (int b = 0; b < 400; b++) { for (float &s : buf) s = 0; rv.process(buf, 256, p.v, false, true); for (float s : buf) assert(std::isfinite(s)); }
    std::printf("ok %s\n", p.name.c_str());
  }
  { Reverb rv; Scope sc; float buf[512];
    for (int b = 0; b < 400; b++) { for (float &s : buf) s = 0.5f; rv.process(buf, 256, FACTORY[0].v, false, false, &sc); }
    assert(sc.pos == 400 * 256 / Scope::PER);
    for (int t = 0; t < 3; t++) assert(sc.hi[t][(sc.pos - 1) % Scope::COLS] != 0 || sc.lo[t][(sc.pos - 1) % Scope::COLS] != 0 || t == 1);
    std::puts("scope ok"); }
  assert(storePreset("mine", FACTORY[3].v) && presets().size() == NFACTORY + 1u);
  assert(presets().back().v[DEC] == FACTORY[3].v[DEC]);
  assert(!storePreset("Default", FACTORY[0].v));
  assert(storePreset("mine", nullptr) && presets().size() == (size_t)NFACTORY);
  std::puts("presets ok");
}
