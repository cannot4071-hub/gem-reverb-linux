#!/bin/sh
set -e
cd "$(dirname "$0")"
VER=$(cat VERSION)
ARCH=$(dpkg --print-architecture)
FLAGS="-std=c++17 -O3 -ffast-math -flto -fPIC -pthread -Wall"
rm -rf build dist; mkdir -p dist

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
  g++ $FLAGS src/$ui.cpp -o $root/usr/bin/$bin $(pkg-config --cflags --libs $mod alsa) -s
  if [ $ui = tui ]; then # same program; it picks the mode from the name it is run as
    ln -s gem-reverb $root/usr/bin/gem-osc
    ln -s gem-reverb $root/usr/bin/gem-oscillator
  fi
  install -D -m 755 gem-audio $root/usr/lib/$name/gem-audio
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
  printf '#!/bin/sh\nmodprobe snd-aloop || true\nupdate-alternatives --install /usr/bin/gem-audio gem-audio /usr/lib/%s/gem-audio 10\n' $name > $root/DEBIAN/postinst
  printf '#!/bin/sh\n[ "$1" = upgrade ] || update-alternatives --remove gem-audio /usr/lib/%s/gem-audio\n' $name > $root/DEBIAN/prerm
  chmod 755 $root/DEBIAN/postinst $root/DEBIAN/prerm
  dpkg-deb --build --root-owner-group $root dist/gem-reverb-linux_${VER}_${ARCH}-$ui.deb
done
