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
    for (int t = 0; t < 3; t++) assert(sc.hi[t][(sc.pos - 1) % Scope::RING] != 0 || sc.lo[t][(sc.pos - 1) % Scope::RING] != 0 || t == 1);
    std::puts("scope ok"); }
  { // pause: only true silence stops the scope
    Reverb rv; Scope sc; float buf[512];
    auto run = [&](int blocks, float level) {
      for (int b = 0; b < blocks; b++) { for (float &s : buf) s = level; rv.process(buf, 256, FACTORY[0].v, false, false, &sc); } };
    run(400, 0); assert(sc.pos == 0); // nothing played yet
    run(1, 1.f / 2147483648.f); assert(sc.pos > 0); // one step of the 32-bit input still counts
    run(2000, 0.5f); run(100, 0); unsigned a = sc.pos; run(100, 0); assert(sc.pos > a); // tail still sounding
    run(3000, 0); a = sc.pos; run(400, 0); assert(sc.pos == a); // tail gone
    run(10, 0.5f); assert(sc.pos > a); // and it resumes
    std::puts("pause ok"); }
  { // columns on screen stay put while much more audio arrives
    Scope sc;
    auto column = [&](float x) { for (int i = 0; i < Scope::PER; i++) { sc.add(0, x, x); sc.tick(true); } };
    for (int c = 0; c < 10000; c++) column(0);
    unsigned end = sc.pos;
    for (int c = 0; c < Scope::RING - Scope::COLS; c++) column(1);
    for (int c = 0; c < Scope::COLS; c++) assert(sc.hi[0][(end - Scope::COLS + c) % Scope::RING] == 0);
    std::puts("no wrap-around ok"); }
  { // bursts of audio in, steady scrolling out, dead stop when the audio stops
    ScopeClock k; unsigned written = 0, last = 0; double t = 0, data = 0;
    for (int f = 0; f < 600; f++) {
      t += 1.0 / 60;
      while (data + 1024 / 48000.0 <= t) { data += 1024 / 48000.0; written = (unsigned)(data * 250); }
      k.advance(written, 1.0 / 60);
      assert(k.end <= written && k.end >= last);
      if (f > 60) assert(k.end - last >= 3 && k.end - last <= 6 && written - k.end <= 12);
      last = k.end;
    }
    for (int f = 0; f < 10; f++) k.advance(written, 1.0 / 60);
    assert(k.end == written && !k.advance(written, 1.0 / 60));
    std::puts("clock ok"); }
  assert(storePreset("mine", FACTORY[3].v) && presets().size() == NFACTORY + 1u);
  assert(presets().back().v[DEC] == FACTORY[3].v[DEC]);
  assert(!storePreset("Default", FACTORY[0].v));
  assert(storePreset("mine", nullptr) && presets().size() == (size_t)NFACTORY);
  std::puts("presets ok");
}
