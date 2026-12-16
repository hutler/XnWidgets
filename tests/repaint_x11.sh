#!/bin/sh
# CTest starts a dedicated Xvfb with -noreset. Do not change the desktop running CTest.
set -eu
for dpi in 120 144 168; do
    printf 'Xft.dpi:\t%s\n' "$dpi" | xrdb -merge
    "$1" "$dpi"
done
