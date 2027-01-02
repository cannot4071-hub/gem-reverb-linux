#include <algorithm>
#include "ab.h"
extern "C" void ab_init(AB *a, const float *live) {
  for (auto &s : a->slot) std::copy_n(live, ST_NP, s);
  a->cur = 0;
}
extern "C" void ab_flip(AB *a, float *live) {
  std::copy_n(live, ST_NP, a->slot[a->cur]);
  a->cur ^= 1;
  std::copy_n(a->slot[a->cur], ST_NP, live);
}
extern "C" void ab_copy(AB *a, const float *live) { std::copy_n(live, ST_NP, a->slot[a->cur ^ 1]); }
