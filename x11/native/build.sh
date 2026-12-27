#!/data/data/com.termux/files/usr/bin/bash
# Use a fresh, disposable recursive checkout. Only this checkout is patched.
set -euo pipefail
cd "$(dirname "$0")"
umask 077
test "$(uname -m)" = aarch64
test -n "$PREFIX"
test ! -e build && test ! -e demand || { echo "Start with a clean directory"; exit 1; }
test "$(git -C x11 rev-parse HEAD)" = b86f298551269c90e04e56810a448e4666fc670b
test -z "$(git -C x11 status --porcelain --ignore-submodules=none)"
mods=$(git -C x11 submodule status)
test "$(printf '%s\n' "$mods" | grep -c '^ ')" = 15
if printf '%s\n' "$mods" | grep -q '^[^ ]'; then echo "Submodule mismatch"; exit 2; fi
export CC=clang CXX=clang++
cmake --version; ninja --version
mkdir -p interfaces
python -IB - <<'PY'
from pathlib import Path
import re
for a in Path('x11/lorie/src/main/aidl').rglob('*.aidl'):
 name=a.stem;txt=a.read_text();methods=re.findall(r'^\s*\w+\s+(\w+)\([^;]*\);',txt,re.M)
 assert len(methods)==(7 if name=='ICmdEntryInterface' else 1),methods
 codes='\n'.join(f'    {name}_{m} = {i},' for i,m in enumerate(methods,1))
 Path('interfaces',name+'.h').write_text(f'#pragma once\n#define {name}_DESCRIPTOR "com.termux.x11.{name}"\nenum {{\n'+codes+'\n};\n')
PY

sed -i 's/pagesize = SHMLBA;/pagesize = getpagesize();/' x11/lorie/src/main/cpp/xserver/Xext/xf86bigfont.c;
sed -i '1i#define EGL_NO_PLATFORM_SPECIFIC_TYPES 1' x11/lorie/src/main/cpp/lorie/renderer.cpp;
python -IB patch.py
python -IB cursor.py
cmake -S x11/lorie/src/main/cpp -B build -GNinja -DAPPLICATION_ID=io.padwork.x11 -DANDROID_ABI=arm64-v8a -DANDROID=ON -DCMAKE_C_FLAGS=-DANDROID -DCMAKE_CXX_FLAGS=-DANDROID -DCMAKE_POLICY_VERSION_MINIMUM=3.10 -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DLOADER="$PWD/x11/shell-loader/src/main/c/loader.cpp" -DAIDL_HEADERS="$PWD/interfaces" -DCMAKE_OBJCOPY="$PREFIX/bin/llvm-objcopy" -DCMAKE_NM="$PREFIX/bin/llvm-nm" >config.log 2>&1 || { tail -22 config.log;exit 2; }

python -IB termux-link.py
ninja -C build -j3 Xlorie
mkdir -p demand
llvm-strip -o demand/libXlorie.so build/libXlorie.so
llvm-readelf -d demand/libXlorie.so|grep NEEDED | cut -c30-
clang -O2 bridge.c -o demand/pad-x -ldl -Wl,-rpath,'/system/lib64:$ORIGIN:'"$PREFIX/lib"; chmod 700 demand/pad-x
