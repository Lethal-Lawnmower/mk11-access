#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Prism always runs Microsoft's midl.exe for its NVDA backend. Our Linux build
# leaves that backend out, so this only writes the two empty files it expects.
set -eu
while [ $# -gt 0 ]; do
    case $1 in /cstub | /header) echo "/* NVDA backend not built */" > "$2"; shift ;; esac
    shift
done
