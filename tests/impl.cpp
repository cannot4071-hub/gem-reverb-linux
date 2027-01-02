// Built once against the C code and once against the C++ code
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../src/ab.h"
using clk = std::chrono::steady_clock;

// median and 99th percentile of the time for one call, in ns
template <class F> static void bench(const char *name, int samples, int batch, F f) {
  std::vector<double> t(samples);
  for (auto &x : t) {
    auto a = clk::now();
    for (int i = 0; i < batch; i++) { f(); asm volatile("" ::: "memory"); }
    x = std::chrono::duration<double, std::nano>(clk::now() - a).count() / batch;
  }
  std::sort(t.begin(), t.end());
  std::printf("%-14s median %10.1f ns   p99 %10.1f ns\n", name, t[samples / 2], t[samples * 99 / 100]);
}
int main(int argc, char **argv) {
  assert(argc > 2);
  const char *path = argv[1];
  Settings s{};
  for (int i = 0; i < ST_NP; i++) s.v[i] = i * 1234.567f + 0.1f;
  std::strcpy(s.device, "plughw:CARD=PCH,DEV=0"); std::strcpy(s.preset, "My warm hall");
  s.scope_open = 1; s.traces[0] = s.traces[2] = 1; s.width = 900; s.height = 500;
  auto same = [&](const Settings &r) {
    return !std::memcmp(r.v, s.v, sizeof s.v) && !std::strcmp(r.device, s.device) && !std::strcmp(r.preset, s.preset)
      && r.scope_open == 1 && r.traces[0] && !r.traces[1] && r.traces[2] && r.width == 900 && r.height == 500;
  };
  Settings r{};
  if (!std::strcmp(argv[2], "read")) { assert(settings_load(path, &r) && same(r)); return 0; }
  assert(settings_save(path, &s) && settings_load(path, &r) && same(r));
  r = s; assert(!settings_load("/nonexistent", &r) && same(r));
  if (!std::strcmp(argv[2], "write")) return 0;

  AB ab; float live[ST_NP];
  std::copy_n(s.v, ST_NP, live); ab_init(&ab, live);
  live[0] = 1; ab_flip(&ab, live); assert(ab.cur == 1 && live[0] == s.v[0]);
  ab_flip(&ab, live); assert(ab.cur == 0 && live[0] == 1);
  ab_copy(&ab, live); ab_flip(&ab, live); assert(live[0] == 1);
  std::puts("tests ok");

  bench("settings save", 3000, 1, [&] { settings_save(path, &s); });
  bench("settings load", 5000, 1, [&] { settings_load(path, &r); });
  bench("A/B flip", 5000, 1000, [&] { ab_flip(&ab, live); });
  bench("A/B copy", 5000, 1000, [&] { ab_copy(&ab, live); });
}
