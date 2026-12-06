#!/usr/bin/env bash
set -eu
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
window=$(xdotool search --onlyvisible --sync --name '^Icon toolbar$' | head -n1)
xdotool windowfocus --sync "$window"
xdotool mousemove --window "$window" 36 36 click 1
xdotool search --onlyvisible --sync --name '^Count: 1$' >/dev/null
xdotool key space
xdotool search --onlyvisible --sync --name '^Count: 2$' >/dev/null
xdotool mousemove --window "$window" 72 36 click 1
xdotool search --onlyvisible --sync --name '^Count: 0$' >/dev/null
xdotool key ctrl+d
xdotool search --onlyvisible --sync --name '^Count: 1$' >/dev/null
xdotool key Tab Return
wait "$pid"
trap - EXIT
