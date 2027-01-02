#!/bin/sh
# Engine time per block, 3 rounds. Run on an idle x86-64 PC.
#   sh tests/latency.sh [OLD_TREE]   OLD_TREE: an earlier copy of the project to compare against
set -e
old=; [ -z "$1" ] || old=$(cd "$1" && pwd)
cd "$(dirname "$0")/.."
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
F="-std=c++17 -O3 -ffast-math -flto -pthread"
libs=$(pkg-config --cflags --libs alsa)
g++ $F -Isrc tests/latency.cpp src/engine/*.S -o $d/new $libs
# the same harness for both, so only the engine differs
if [ "$old" ]; then
  mkdir $d/tree; cp -r "$old/src" $d/tree; mkdir $d/tree/tests; cp tests/latency.cpp $d/tree/tests
  g++ $F -I$d/tree/src $d/tree/tests/latency.cpp $d/tree/src/engine/*.S -o $d/old $libs
fi
modes=sse2; grep -qw avx2 /proc/cpuinfo && modes="sse2 avx2"
for round in 1 2 3; do
  echo "== round $round"
  for m in $modes; do
    flag=; [ $m = avx2 ] || flag=sse2
    for b in old new; do
      [ -x $d/$b ] || continue
      printf '%s %s  ' $b $m; $d/$b run $d/$b-$m.f32 $flag
    done
  done
done
[ -z "$old" ] || for m in $modes; do printf '\n%s new vs old: ' $m; $d/new cmp $d/old-$m.f32 $d/new-$m.f32; cmp -s $d/old-$m.f32 $d/new-$m.f32 && echo "$m: byte-identical" || echo "$m: files differ"; done
