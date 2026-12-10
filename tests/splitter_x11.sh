#!/usr/bin/env bash
set -euo pipefail
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
w=$(xdotool search --onlyvisible --sync --name '^Split probe$' | head -n1)
xdotool windowsize --sync "$w" 600 360 windowfocus --sync "$w"
move() { xdotool mousemove --sync --window "$w" "$1" "$2"; }
expect() {
    for ((i=0;i<60;i++)); do
        [[ $(xdotool getwindowname "$w") == "$1" ]] && return 0
        sleep .03
    done
    echo "Expected $1, got $(xdotool getwindowname "$w")" >&2
    return 1
}
move 300 90; xdotool mousedown 1; move 359 90; expect 600/500
xdotool key Escape mouseup 1; expect 500/500
xdotool key Right; expect 517/500
move 450 180; xdotool mousedown 1; move 450 215; xdotool mouseup 1; expect 517/600
xdotool key Up; expect 517/571
xdotool windowsize --sync "$w" 800 440
move 620 330; xdotool click 1; expect 500/500
