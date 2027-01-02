#!/bin/sh
# engine test, then launch both builds on a virtual display and screenshot them
set -e
cd "$(dirname "$0")/.."
export XDG_CONFIG_HOME=$(mktemp -d)
g++ -std=c++17 -O2 -pthread -Wall tests/dsp.cpp src/engine/*.S -o /tmp/dsp $(pkg-config --cflags --libs alsa)
/tmp/dsp
sh tests/impl.sh
mkdir -p shots
for ui in gtk qt; do
  xvfb-run -a -s "-screen 0 900x800x24" sh -c '
    build/reverb-$0/usr/bin/gem-reverb-linux-$0 & pid=$!
    sleep 4
    kill -0 $pid || exit 1
    import -window root shots/$0.png
    kill $pid' $ui
  test $(identify -format %k shots/$ui.png) -gt 8   # not a blank window
  GEM_SCOPE=1 xvfb-run -a -s "-screen 0 900x1000x24" sh -c '
    build/reverb-$0/usr/bin/gem-reverb-linux-$0 & pid=$!
    sleep 4
    kill -0 $pid || exit 1
    import -window root shots/$0-scope.png
    kill $pid' $ui
  echo "$ui rendered"
done
