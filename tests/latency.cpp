// Built by latency.sh, once per source tree being measured.
//   latency run OUT.f32 [sse2]   process a fixed signal, save it, print timings
//   latency cmp OLD NEW          how close two outputs are
#include "core.hpp"
#include <chrono>
static const int BLOCKS = 750; // 4 s of audio per preset
int main(int argc, char **argv) {
  if (argc == 4 && std::string(argv[1]) == "cmp") {
    std::ifstream a(argv[2], std::ios::binary), b(argv[3], std::ios::binary);
    double diff = 0, ref = 0, worst = 0; float x, y; long count = 0;
    while (a.read((char *)&x, 4) && b.read((char *)&y, 4)) {
      diff += (double)(x - y) * (x - y); ref += (double)x * x; worst = std::max<double>(worst, std::fabs(x - y)); count++; }
    if (!count || ref == 0) return 1;
    printf("similarity %.4f%%  (largest sample difference %.6f)\n", 100 * (1 - std::sqrt(diff / ref)), worst);
    return 0;
  }
  if (argc > 3) rvAvx2 = false;
  __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | 0x8040);
  std::ofstream out(argv[2], std::ios::binary);
  std::vector<double> us;
  for (int n = 0; n < NFACTORY; n++) {
    static Scope scope; Reverb rv; float v[NP], b[512]; unsigned seed = 1;
    std::copy_n(FACTORY[n].v, NP, v);
    for (int k = 0; k < BLOCKS; k++) {
      if (k == BLOCKS / 2) v[SIZE] = v[SIZE] > 50 ? v[SIZE] - 20 : v[SIZE] + 20; // covers glide and crossfade
      for (int i = 0; i < 512; i++) { seed = seed * 1664525u + 1013904223u; b[i] = k % 200 < 60 ? (int)seed / 8589934592.f : 0; }
      auto t = std::chrono::steady_clock::now();
      rv.process(b, 256, v, false, false, &scope); // the app always records the scope
      us.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count());
      out.write((char *)b, sizeof b);
    }
  }
  std::sort(us.begin(), us.end());
  double sum = 0; for (double u : us) sum += u;
  double mean = sum / us.size(), worst = us[us.size() * 999 / 1000];
  printf("engine per block: mean %.2f us, 99.9%% %.2f us\n", mean, worst);
}
