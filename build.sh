#!/bin/sh
# Builds every Gem app for GTK, Qt and the terminal. All packages share the version in VERSION.
set -e
cd "$(dirname "$0")"
VER=$(cat VERSION)
ARCH=$(dpkg --print-architecture)
FLAGS="-std=c++17 -O3 -ffast-math -flto -fPIC -pthread -Wall -DGEM_VERSION=\"$VER\""
rm -rf build dist; mkdir -p dist build

# Default: settings in C, A/B in C++. IMPL=c|cpp forces both; SETTINGS= and AB= pick one.
SETTINGS=${SETTINGS:-${IMPL:-c}} AB=${AB:-${IMPL:-cpp}}
for part in settings.$SETTINGS ab.$AB; do
  case $part in *.c) cc="gcc -std=gnu11" ;; *) cc="g++ -std=c++17" ;; esac
  $cc -O3 -ffast-math -flto -fPIC -Wall -c src/$part -o build/${part%.*}.o
done
gcc -std=gnu11 -O3 -ffast-math -flto -fPIC -Wall -c src/eq/eq.c -o build/eq.o
gcc -std=gnu11 -O3 -ffast-math -flto -fPIC -Wall $(pkg-config --cflags cairo) -c src/draw.c -o build/draw.o
gcc -std=gnu11 -O3 -ffast-math -flto -fPIC -Wall -DDRAW_NO_CAIRO -c src/draw.c -o build/pixels.o
for a in braille_sse2 braille_avx2 blend_sse2 blend_avx2; do gcc -c src/$a.S -o build/$a.o; done
engine=
for a in src/engine/*.S; do o=build/engine_$(basename $a .S).o; gcc -c $a -o $o; engine="$engine $o"; done
gcc -c src/eq/eq_x86.S -o build/eq_x86.o
common="build/settings.o build/ab.o build/eq.o build/eq_x86.o"

for ui in gtk qt tui; do
  case $ui in
    gtk) mod=gtk+-3.0 ;;
    qt) mod=Qt5Widgets ;;
    tui) mod=ncursesw ;;
  esac
  for app in dj reverb eq chorus; do
    case $app in dj) Title="Gem DJ Linux" ;; reverb) Title="Gem Reverb Linux" ;; eq) Title="Gem EQ Linux" ;; chorus) Title="Gem 60 Chorus DJ-Linux" ;; esac
    name=gem-$app-linux-$ui bin=gem-$app-linux-$ui term=false title=$Title
    if [ $ui = tui ]; then bin=gem-$app term=true title="$Title (TUI)"; fi
    src=src/$app/$ui.cpp extra=
    if [ $app = reverb ]; then
      src=src/$ui.cpp
      case $ui in
        gtk) extra="build/draw.o build/blend_sse2.o build/blend_avx2.o" ;;
        qt) extra="build/pixels.o build/blend_sse2.o build/blend_avx2.o" ;;
        tui) extra="build/braille_sse2.o build/braille_avx2.o" ;;
      esac
    fi
    [ $app = dj ] && extra="$engine"
    root=build/$app-$ui
    mkdir -p $root/DEBIAN $root/usr/bin $root/usr/share/applications build/deps-$app-$ui/debian
    g++ $FLAGS $src $extra $common -o $root/usr/bin/$bin $(pkg-config --cflags --libs $mod alsa) -s
    if [ $app-$ui = reverb-tui ]; then # same program; it picks the mode from the name it is run as
      ln -s gem-reverb $root/usr/bin/gem-osc
      ln -s gem-reverb $root/usr/bin/gem-oscillator
    fi
    cat > $root/usr/share/applications/$name.desktop <<EOT
[Desktop Entry]
Type=Application
Name=$title
Exec=$bin
Terminal=$term
Icon=audio-card
Categories=AudioVideo;Audio;
EOT
    touch build/deps-$app-$ui/debian/control
    deps=$(cd build/deps-$app-$ui && dpkg-shlibdeps -O ../../$root/usr/bin/$bin | sed 's/^shlibs:Depends=//')
    if [ $app = dj ]; then # only Gem DJ touches ALSA routing, so only it needs the loopback
      mkdir -p $root/usr/lib/modules-load.d $root/usr/lib/modprobe.d
      echo snd-aloop > $root/usr/lib/modules-load.d/$name.conf
      # keep Loopback from taking card 0 at boot
      echo 'options snd-aloop index=-2' > $root/usr/lib/modprobe.d/$name.conf
      printf '#!/bin/sh\nmodprobe snd-aloop || true\n' > $root/DEBIAN/postinst
      chmod 755 $root/DEBIAN/postinst
    else # a tool needs one Gem DJ of the same version, any toolkit (the matching one is preferred)
      dj="gem-dj-linux-$ui (= $VER)"
      for other in gtk qt tui; do [ $other = $ui ] || dj="$dj | gem-dj-linux-$other (= $VER)"; done
      deps="$deps, $dj"
    fi
    cat > $root/DEBIAN/control <<EOT
Package: $name
Version: $VER
Architecture: $ARCH
Maintainer: Gem DJ Linux <noreply@example.com>
Section: sound
Priority: optional
Depends: $deps
Description: $Title ($ui)
 Real-time ALSA audio tools built around Gem DJ Linux.
EOT
    dpkg-deb --build --root-owner-group $root dist/gem-$app-linux_${VER}_${ARCH}-$ui.deb
  done
done
