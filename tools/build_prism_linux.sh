#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Builds the Prism files a mod needs, for Orca only, from the official source.
# Usage: build_prism_linux.sh WORK_DIR   (result: WORK_DIR/out; copy it into third_party/prism)
# Needs git, CMake, Ninja, MinGW-w64 x86_64, GCC, the D-Bus library and Wine's build tools
# (set WINE_TOOLS to Wine's "usr" folder if it is not installed). Taken from Injustice Access, 64-bit part only.
set -eu
revision=2819206318c3e9040f5f5bae840ddff9a40294fb  # v0.18.4
here=$(cd "$(dirname "$0")/.." && pwd)
bits=64; cpu=x86_64; toolchain="$here/tools/mingw-x86_64.cmake"; libraries=/usr/lib; unix=x86_64-unix; align=
mkdir -p "$1"; cd "$1"; work=$PWD
if [ -n "${WINE_TOOLS:-}" ]; then PATH="$WINE_TOOLS/bin:$PATH"; wine_flags="-B$WINE_TOOLS/bin -L$WINE_TOOLS/$([ $bits = 64 ] && echo lib || echo lib32)/wine/$unix"; else wine_flags=; fi

rm -rf src build bridge out
git clone -q --depth 1 -b v0.18.4 https://github.com/ethindp/prism src
[ "$(git -C src rev-parse HEAD)" = "$revision" ] || { echo "unexpected Prism revision" >&2; exit 1; }
git -C src apply "$here/third_party/prism/patches/mingw-without-sapi.patch"

# prism.dll. Prism links XAudio2 even when nothing uses it, and MinGW has no library of that name.
mkdir -p build/lib out/bin out/wine bridge
$cpu-w64-mingw32-ar rcs build/lib/libxaudio2.a
cmake -G Ninja -S src -B build -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release \
    -DPRISM_MIDL_COMPILER="$here/tools/midl-not-needed.sh" -DCMAKE_SHARED_LINKER_FLAGS="-static -s -L$work/build/lib" \
    -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$work=." -DCMAKE_C_FLAGS="-ffile-prefix-map=$work=." \
    -DPRISM_BACKEND_DEFAULT=OFF -DPRISM_ENABLE_SAPI_BACKEND=OFF -DPRISM_ENABLE_ORCA_BACKEND=ON -DPRISM_ENABLE_POWER_MANAGEMENT=OFF -DPRISM_IPO=OFF
cmake --build build
find build -maxdepth 2 -name '*prism.dll' -exec cp {} out/bin/prism.dll \;

# The bridge: a Wine library that passes text on to Orca over D-Bus. Windows code calls it with
# the 32-bit stack aligned to 4 bytes only; without saying so, libdbus crashes on its first SSE instruction.
for file in winelibs/orca/bridge source/dbus/client source/dbus/bus source/dbus/orca; do
    g++ -m$bits -fPIC -O2 -std=c++23 -Wall -fvisibility=hidden $align -ffile-prefix-map="$work"=. -Isrc/source/backends/raw \
        $(PKG_CONFIG_LIBDIR=$libraries/pkgconfig pkg-config --cflags dbus-1) -c "src/$file.cpp" -o "bridge/$(echo "$file" | tr / _).o"
done
winegcc -m$bits -shared $wine_flags bridge/*.o src/winelibs/orca/exports.spec -L$libraries -ldbus-1 \
    "$(g++ -m$bits -print-file-name=libstdc++.a)" -static-libgcc -s -o out/wine/prism_orca_bridge.dll
winebuild --dll --fake-module -m$bits -E src/winelibs/orca/exports.spec -F prism_orca_bridge.dll -o out/bin/prism_orca_bridge.dll
find out -type f -exec sha256sum {} +
