#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The Krypt's map, 3D sound and live reading, with the game's files but without the game. Nothing is heard.
# Usage: tests/run_krypt_test.sh BUILD_DIR GAME_DIR/Binaries/Retail PROTON_DIR
set -eu
here=$(cd "$(dirname "$0")/.." && pwd); build=$(cd "$1" && pwd)
export PATH="$3/files/bin:$PATH" WINESERVER="$3/files/bin/wineserver" WINEDEBUG=-all
run=$(mktemp -d); WINEPREFIX=$(mktemp -d); export WINEPREFIX WINEDLLOVERRIDES="mscoree,mshtml="
trap 'wineserver -k 2>/dev/null || true; rm -rf "$WINEPREFIX" "$run"' EXIT
trap 'exit 1' INT TERM
unset DISPLAY WAYLAND_DISPLAY
mkdir -p "$run/Binaries/Retail"; ln -s "$2/../../Asset" "$run/Asset"
cd "$run/Binaries/Retail"
cp "$2/oo2core_5_win64.dll" "$here/third_party/steamaudio/bin/phonon.dll" "$build/spatial_test.exe" "$build/krypt_live_test.exe" .
[ -z "${SOUNDS:-}" ] || cp -r "$SOUNDS" sounds  # optional: a folder of .wav files
wine wineboot -i >/dev/null 2>&1
failed=0
wine ./spatial_test.exe . || failed=1
[ -z "${OLD_MAP:-}" ] || cp -p "$OLD_MAP" krypt.map  # optional: a map of an earlier version of the mod
wine ./krypt_live_test.exe . || failed=1
# The map of another version of the mod, and one that is cut off, are made again.
printf 'MAP0' | dd of=krypt.map bs=1 seek=32 conv=notrunc 2>/dev/null
echo "--- map of another version"; wine ./krypt_live_test.exe . >again.txt || { failed=1; cat again.txt; }
truncate -s 1000000 krypt.map
echo "--- damaged map"; wine ./krypt_live_test.exe . >again.txt || { failed=1; cat again.txt; }
cat krypt-live-test.log
exit $failed
