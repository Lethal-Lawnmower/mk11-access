#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Start-up test under Wine in a throwaway prefix. Speaks nothing unless MKA_SPEAK is set.
# Usage: tests/run_load_test.sh BUILD_DIR PROTON_DIR
# Everything is 64-bit.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd); prism=${MKA_PRISM:-$here/third_party/prism}; build=$(cd "$1" && pwd)
export PATH="$2/files/bin:$PATH" WINESERVER="$2/files/bin/wineserver"
run=$(mktemp -d); prefix=$(mktemp -d)
trap 'WINEPREFIX="$prefix" wineserver -k 2>/dev/null || true; rm -rf "$prefix" "$run"' EXIT
trap 'exit 1' INT TERM
mkdir "$run/MK11Access"
cp "$build/dinput8.dll" "$build/load_test.exe" "$build/stop_test.exe" "$run/"
cp "$prism"/bin/*.dll "$run/MK11Access/"
unset DISPLAY WAYLAND_DISPLAY
export WINEDLLOVERRIDES="mscoree,mshtml=;dinput8=n,b" WINEPREFIX="$prefix" WINEDEBUG=-all
[ -n "${MKA_SPEAK:-}" ] || export MKA_SILENT=1
export WINEDLLPATH="$prism/wine"
wine wineboot -i >/dev/null 2>&1
(cd "$run" && wine ./load_test.exe)
(cd "$run" && wine ./stop_test.exe)
cat "$run/MK11Access/mk11-access.log" "$run/MK11Access/stop-test.log"
! grep -q "stop failed" "$run/MK11Access/stop-test.log"
grep -q "using backend" "$run/MK11Access/mk11-access.log"
grep -q "nothing was hooked" "$run/MK11Access/mk11-access.log"
