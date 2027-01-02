// Hand-written x86-64 kernels for the reverb. Each has an SSE2 and an AVX2+FMA version.
#pragma once
#include <cstddef>
// dst[j] = sum over 8 taps of src[t][j] * gain[t]
typedef void early_fn(float *dst, const float *const *src, const float *gain, long n);
// one allpass run: y = d - g*in; out = y; d = in + g*y   (n must not exceed the delay)
typedef void allpass_fn(float *d, float *out, const float *in, long n, float g);
// 8-line delay network for one block. The Assembly relies on these offsets.
struct alignas(32) FdnArgs {
  float len[8], step[8], lo[8], hf[8], gl[8], gh[8], ax, ad;
  float *fdn; const float *d; float *wl, *wr; unsigned w; int n;
};
static_assert(offsetof(FdnArgs, ax) == 192 && offsetof(FdnArgs, fdn) == 200 && offsetof(FdnArgs, n) == 236, "layout");
typedef void fdn_fn(FdnArgs *);
extern "C" { early_fn early_sse2, early_avx2; allpass_fn allpass_sse2, allpass_avx2; fdn_fn fdn_sse2, fdn_avx2; }
inline bool rvAvx2 = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma"); // tests may clear it
