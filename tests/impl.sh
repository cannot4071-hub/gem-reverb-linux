#!/bin/sh
# tests both implementations, checks they read each other's files, prints latency
set -e
cd "$(dirname "$0")/.."
d=$(mktemp -d)
F="-O3 -ffast-math -fPIC -Wall"
for i in c cpp; do
  case $i in c) cc="gcc -std=gnu11" ;; *) cc="g++ -std=c++17" ;; esac
  $cc $F -flto -c src/settings.$i -o $d/s_$i.o
  $cc $F -flto -c src/ab.$i -o $d/a_$i.o
  g++ -std=c++17 $F -flto tests/impl.cpp $d/s_$i.o $d/a_$i.o -o $d/$i
done
$d/c $d/from_c write && $d/cpp $d/from_c read
$d/cpp $d/from_cpp write && $d/c $d/from_cpp read
echo "C and C++ read each other's files: ok"
for run in 1 2; do for i in c cpp; do echo "== $i (run $run)"; $d/$i $d/bench bench; done; done
rm -rf $d
