#!/bin/sh
# Old C++ engine against the Assembly one, 3 rounds. Run on an idle x86-64 PC.
set -e
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
F="-std=c++17 -O3 -ffast-math -flto -pthread -Isrc"
libs=$(pkg-config --cflags --libs alsa)
g++ $F -DGEM_REFERENCE_ENGINE tests/latency.cpp -o $d/old $libs
g++ $F tests/latency.cpp src/engine/*.S -o $d/new $libs
avx2=; grep -qw avx2 /proc/cpuinfo && avx2=1
for round in 1 2 3; do
  echo "== round $round"
  printf 'old C++       '; $d/old run $d/old.f32
  printf 'asm SSE2      '; $d/new run $d/sse2.f32 sse2
  if [ $avx2 ]; then printf 'asm AVX2      '; $d/new run $d/avx2.f32; fi
done
printf '\nSSE2 vs old: '; $d/old cmp $d/old.f32 $d/sse2.f32
if [ $avx2 ]; then printf 'AVX2 vs old: '; $d/old cmp $d/old.f32 $d/avx2.f32; fi
