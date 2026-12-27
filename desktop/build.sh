#!/usr/bin/env bash
# Build in a checkout under Termux private storage.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PREFIX:?Run in Termux with Qt 6 development files}"
make libpadtouch.so
mkdir -p build/desktop
cat desktop/shell.cpp desktop/main.inc > build/desktop/combined.cpp
"${MOC:-$PREFIX/lib/qt6/moc}" -Idesktop -I. build/desktop/combined.cpp -o build/desktop/shell.moc
gui="$PREFIX/include/qt6/QtGui/$(pkg-config --modversion Qt6Gui)/QtGui"
flags=$(pkg-config --cflags --libs Qt6Quick x11 xcomposite xrender xi xtst)
# shellcheck disable=SC2086
"${CXX:-clang++}" -std=c++20 -fPIC -O2 -Idesktop -I. -I"$gui" \
    build/desktop/combined.cpp -o build/desktop/pad-shell.new $flags -Wl,-rpath,"$PREFIX/lib"
cp libpadtouch.so build/desktop/libpadtouch.so.new
mv -f build/desktop/libpadtouch.so.new build/desktop/libpadtouch.so
mv -f build/desktop/pad-shell.new build/desktop/pad-shell
printf 'Built %s\n' "$PWD/build/desktop/pad-shell"
