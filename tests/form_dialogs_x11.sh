#!/usr/bin/env bash
set -euo pipefail
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
find_window() { xdotool search --pid "$pid" --name "$1" | head -n1; }
visible() { xdotool search --onlyvisible --sync --name "$1" | head -n1; }
w=$(visible '^Form commands$')
xdotool windowfocus --sync "$w" key F10 Return
d=$(visible '^Edit value$')
xdotool windowfocus --sync "$d" key ctrl+a; xdotool type draft; xdotool key Escape
visible '^0 unchanged$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+e
d=$(visible '^Edit value$')
xdotool windowfocus --sync "$d" key ctrl+a; xdotool type saved; xdotool key Return
visible '^17 saved$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+k
d=$(visible '^Color$')
xdotool windowfocus --sync "$d" key Escape
visible '^Color cancelled$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+q
wait "$pid"; trap - EXIT
