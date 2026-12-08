#!/usr/bin/env bash
set -euo pipefail
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
w=$(xdotool search --onlyvisible --sync --name '^Content Browser$' | head -n1)
xdotool windowfocus --sync "$w"
# The form has 20px margins. At 610px four tiles fit; at 340px two fit.
xdotool windowsize --sync "$w" 610 600
xdotool mousemove --window "$w" 44 260 click 1 key Return
xdotool search --onlyvisible --sync --name '^Sandstone — Content Browser$' >/dev/null
xdotool windowsize --sync "$w" 340 600
xdotool mousemove --window "$w" 44 260 click 1 key ctrl+r Return
xdotool search --onlyvisible --sync --name '^Steel — Content Browser$' >/dev/null
xdotool key Home Return
xdotool search --onlyvisible --sync --name '^Arch — Content Browser$' >/dev/null
