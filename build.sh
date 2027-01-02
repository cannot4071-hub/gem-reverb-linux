#!/bin/sh
set -e
cd "$(dirname "$0")"
VER=$(cat VERSION)
ARCH=$(dpkg --print-architecture)
FLAGS="-std=c++17 -O3 -ffast-math -flto -fPIC -pthread -Wall"
rm -rf build dist; mkdir -p dist build

# Default: settings in C, A/B in C++. IMPL=c|cpp forces both; SETTINGS= and AB= pick one.
SETTINGS=${SETTINGS:-${IMPL:-c}} AB=${AB:-${IMPL:-cpp}}
for part in settings.$SETTINGS ab.$AB; do
  case $part in *.c) cc="gcc -std=gnu11" ;; *) cc="g++ -std=c++17" ;; esac
  $cc -O3 -ffast-math -flto -fPIC -Wall -c src/$part -o build/${part%.*}.o
done
gcc -std=gnu11 -O3 -ffast-math -flto -fPIC -Wall $(pkg-config --cflags cairo) -c src/draw.c -o build/draw.o
gcc -std=gnu11 -O3 -ffast-math -flto -fPIC -Wall -DDRAW_NO_CAIRO -c src/draw.c -o build/pixels.o
for a in braille_sse2 braille_avx2 blend_sse2 blend_avx2; do gcc -c src/$a.S -o build/$a.o; done
engine=
for a in src/engine/*.S; do o=build/engine_$(basename $a .S).o; gcc -c $a -o $o; engine="$engine $o"; done

for ui in gtk qt tui; do
  bin=gem-reverb-linux-$ui term=false title="Gem Reverb Linux"
  case $ui in
    gtk) mod=gtk+-3.0 ;;
    qt) mod=Qt5Widgets ;;
    tui) mod=ncursesw bin=gem-reverb term=true title="Gem Reverb Linux (TUI)" ;;
  esac
  name=gem-reverb-linux-$ui
  root=build/$ui
  mkdir -p $root/DEBIAN $root/usr/bin $root/usr/share/applications $root/usr/lib/modules-load.d $root/usr/lib/modprobe.d build/deps-$ui/debian
  blend="build/blend_sse2.o build/blend_avx2.o"
  case $ui in
    gtk) extra="build/draw.o $blend" ;;
    qt) extra="build/pixels.o $blend" ;;
    tui) extra="build/braille_sse2.o build/braille_avx2.o" ;;
  esac
  g++ $FLAGS src/$ui.cpp $extra $engine build/settings.o build/ab.o -o $root/usr/bin/$bin $(pkg-config --cflags --libs $mod alsa) -s
  if [ $ui = tui ]; then # same program; it picks the mode from the name it is run as
    ln -s gem-reverb $root/usr/bin/gem-osc
    ln -s gem-reverb $root/usr/bin/gem-oscillator
  fi
  echo snd-aloop > $root/usr/lib/modules-load.d/$name.conf
  # keep Loopback from taking card 0 at boot
  echo 'options snd-aloop index=-2' > $root/usr/lib/modprobe.d/$name.conf
  cat > $root/usr/share/applications/$name.desktop <<EOF
[Desktop Entry]
Type=Application
Name=$title
Exec=$bin
Terminal=$term
Icon=audio-card
Categories=AudioVideo;Audio;
EOF
  touch build/deps-$ui/debian/control
  deps=$(cd build/deps-$ui && dpkg-shlibdeps -O ../../$root/usr/bin/$bin | sed 's/^shlibs:Depends=//')
  cat > $root/DEBIAN/control <<EOF
Package: $name
Version: $VER
Architecture: $ARCH
Maintainer: Gem Reverb Linux <noreply@example.com>
Section: sound
Priority: optional
Depends: $deps
Description: Gem Reverb Linux ($ui)
 Real-time ALSA reverb for system audio.
EOF
  printf '#!/bin/sh\nmodprobe snd-aloop || true\n' > $root/DEBIAN/postinst
  chmod 755 $root/DEBIAN/postinst
  dpkg-deb --build --root-owner-group $root dist/gem-reverb-linux_${VER}_${ARCH}-$ui.deb
done
