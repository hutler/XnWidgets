#!/usr/bin/env bash
set -eu
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
window=$(xdotool search --onlyvisible --sync --name '^XnWidgets counter$' | head -n1)
xdotool windowfocus --sync "$window"
# Hit the first button after a resize. Its right edge must track the window.
xdotool windowsize --sync "$window" 500 250
xdotool mousemove --window "$window" 460 65 click 1
xdotool search --onlyvisible --sync --name '^Count: 1$' >/dev/null
xdotool key space
xdotool search --onlyvisible --sync --name '^Count: 2$' >/dev/null
xdotool key Tab Return
wait "$pid"
trap - EXIT
