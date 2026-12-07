#!/usr/bin/env bash
set -eu
tmp=$(mktemp -d)
"$1" "$2" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; rm -f "$tmp/colors"; rmdir "$tmp"' EXIT
w=$(xdotool search --onlyvisible --sync --name '^Skin preview$' | head -n1)
xdotool windowfocus --sync "$w"
xdotool mousemove --window "$w" 1 1
colors() { import -window "$w" -depth 8 ppm:- | convert ppm:- -format %c histogram:info:"$tmp/colors"; }
check() {
    for i in $(seq 1 30); do
        colors
        if grep -Fqi "#$1" "$tmp/colors"; then found=yes; else found=no; fi
        if [[ $found == "$2" ]]; then return; fi
        sleep .05
    done
    echo "Expected color $1 present=$2" >&2; return 1
}
if [[ ${GTK_THEME:-} == HighContrast ]]; then
    check 8C9DA7 no
else
    check 8C9DA7 yes # disabled row
    check 86C2D0 yes # normal row
    xdotool mousemove --window "$w" 45 63
    check A1E2E4 yes # hover row
    xdotool mousedown 1
    check 163846 yes # pressed row
    xdotool mouseup 1
    check 8C9DA7 no  # switched back to the base theme
    xdotool key space
    check 8C9DA7 yes
fi
# Enlarge the form. The normal button's second source row now spans two scanlines.
xdotool key Tab Tab Return
if [[ ${GTK_THEME:-} != HighContrast ]]; then
    check 8C9DA7 yes
    # padding=30, label=36, gap=12, the first button begins at y=78.
    pixel=$(import -window "$w" -depth 8 ppm:- | convert ppm:- -crop 1x1+150+80 txt:-)
    if ! grep -iq '#86C2D0' <<<"$pixel"; then echo "150% top edge: $pixel" >&2; exit 1; fi
fi
xdotool key Tab Return
wait "$pid"
trap - EXIT
rm -f "$tmp/colors"
rmdir "$tmp"
