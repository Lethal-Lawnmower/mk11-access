#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Steam launch option for Mortal Kombat 11 with the mod installed:
#   sh "PATH/TO/mk11-access-proton.sh" %command%
# Lets Wine load the mod and lets Prism find the Linux screen reader bridge.
# The folder comes from this script's own place: which program Steam starts (MK11.exe, MK11_DX12.exe or a launcher) does not matter.
mod=$(cd "$(dirname "$0")" && pwd)
# Without the mod, start the unmodified game.
[ -f "$mod/prism.dll" ] && [ -f "$mod/../dinput8.dll" ] || exec "$@"
export WINEDLLOVERRIDES="dinput8=n,b${WINEDLLOVERRIDES:+;$WINEDLLOVERRIDES}"
export WINEDLLPATH="$mod/wine${WINEDLLPATH:+:$WINEDLLPATH}"
exec "$@"
