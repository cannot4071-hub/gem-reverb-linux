#!/bin/sh
set -e
cd "$(dirname "$0")"
VER=$(cat VERSION)
ARCH=$(dpkg --print-architecture)
FLAGS="-std=c++17 -O3 -ffast-math -flto -fPIC -pthread -Wall"
rm -rf build dist; mkdir -p dist

for ui in gtk qt; do
  case $ui in gtk) mod=gtk+-3.0 ;; qt) mod=Qt5Widgets ;; esac
  name=gem-reverb-linux-$ui
  root=build/$ui
  mkdir -p $root/DEBIAN $root/usr/bin $root/usr/share/applications $root/usr/lib/modules-load.d $root/usr/lib/modprobe.d build/deps-$ui/debian
  g++ $FLAGS src/$ui.cpp -o $root/usr/bin/$name $(pkg-config --cflags --libs $mod alsa) -s
  echo snd-aloop > $root/usr/lib/modules-load.d/$name.conf
  # keep Loopback from taking card 0 at boot
  echo 'options snd-aloop index=-2' > $root/usr/lib/modprobe.d/$name.conf
  cat > $root/usr/share/applications/$name.desktop <<EOF
[Desktop Entry]
Type=Application
Name=Gem Reverb Linux
Exec=$name
Icon=audio-card
Categories=AudioVideo;Audio;
EOF
  touch build/deps-$ui/debian/control
  deps=$(cd build/deps-$ui && dpkg-shlibdeps -O ../../$root/usr/bin/$name | sed 's/^shlibs:Depends=//')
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
