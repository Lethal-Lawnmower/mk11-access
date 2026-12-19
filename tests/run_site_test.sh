#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Checks all hook sites in src/hooks.cpp against the game's files. The game is not run or changed.
# Usage: tests/run_site_test.sh BUILD_DIR GAME_DIR/Binaries/Retail PROTON_DIR
set -eu
here=$(cd "$(dirname "$0")/.." && pwd); build=$(cd "$1" && pwd)
export PATH="$3/files/bin:$PATH" WINESERVER="$3/files/bin/wineserver" WINEDEBUG=-all
WINEPREFIX=$(mktemp -d); export WINEPREFIX WINEDLLOVERRIDES="mscoree,mshtml="
trap 'wineserver -k 2>/dev/null || true; rm -rf "$WINEPREFIX"' EXIT
trap 'exit 1' INT TERM
unset DISPLAY WAYLAND_DISPLAY
wine wineboot -i >/dev/null 2>&1
# The table has two addresses for each place: first MK11.exe (DirectX 11), then MK11_DX12.exe.
failed=0
for program in MK11.exe:2 MK11_DX12.exe:3; do
    echo "${program%:*}"
    sed -n 's/^    {"\([A-Za-z]*\)", {0x\([0-9A-F]*\), 0x\([0-9A-F]*\)}, "\([0-9A-F ]*\)".*/\1 \2 \3 \4/p' "$here/src/hooks.cpp" |
        awk -v at="${program#*:}" '{ printf "%s %s", $1, $at; for (i = 4; i <= NF; ++i) printf " %s", $i; print "" }' |
        wine "$build/site_test.exe" "Z:$2/${program%:*}" || failed=1
done
exit $failed
