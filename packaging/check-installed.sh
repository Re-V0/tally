#!/bin/sh
# Copyright (c) 2026 re-v0
# SPDX-License-Identifier: MPL-2.0
#
# Checks an installed package the way it is used: its files, ONNX Runtime
# found by the program, and the window (which, with no CLIP model yet, opens
# and asks whether to download it).
set -eu

test -x /usr/bin/tally
test -f /usr/share/applications/io.github.re_v0.Tally.desktop
test -f /usr/share/metainfo/io.github.re_v0.Tally.metainfo.xml
test -f /usr/share/icons/hicolor/scalable/apps/io.github.re_v0.Tally.svg
test -f /usr/share/icons/hicolor/symbolic/apps/io.github.re_v0.Tally-symbolic.svg
test -f /usr/share/tally/translations/tally_pl.qm
test -f /usr/share/licenses/tally/NOTICE.md
# Every library the program needs is there (ONNX Runtime among them).
if ldd /usr/bin/tally | grep -q 'not found'; then
    ldd /usr/bin/tally
    exit 1
fi

home=$(mktemp -d)
export HOME="$home" XDG_DATA_HOME="$home/data" XDG_CONFIG_HOME="$home/config" XDG_CACHE_HOME="$home/cache" LANG=C.UTF-8

# The window opens and stays until it is stopped (124).
cd /
code=0
QT_QPA_PLATFORM=offscreen timeout 15 tally > "$home/out.txt" 2>&1 || code=$?
cat "$home/out.txt"
test "$code" = 124
if grep -qiE 'driver not loaded|cannot open|Could not (find|load) the Qt platform plugin|error while loading' "$home/out.txt"; then
    exit 1
fi
echo "installed and working"
