#!/usr/bin/env bash
set -Eeuo pipefail
if [[ $1 != --private ]]; then
    exec xvfb-run -a -s '-screen 0 1280x1024x24 -noreset' bash "$0" --private "$@"
fi
shift
export LC_ALL=C.UTF-8
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
trap 'echo "Hierarchy test failed at line $LINENO" >&2; xwininfo -root -tree >&2' ERR
for ((i=0;i<90;i++)); do
    if [[ $(xdotool search --onlyvisible --name '^XnWidgets$' | wc -l) -eq 2 ]]; then break; fi
    sleep .05
done
w=$(xdotool search --onlyvisible --name '^XnWidgets$' | sort -n | head -1)
xdotool windowsize --sync "$w" 800 520 windowmove "$w" 50 50 windowraise "$w" windowfocus "$w"
xdotool mousemove --window "$w" 185 38 click 1
sleep .15
# Menu, tab strip, padding, one row of buttons, gap and half of the first row.
at() { xdotool mousemove --window "$w" "$1" "$((111+22*$2))"; }
click() { at "$1" "$2"; xdotool click 1; }
drag() {
    at 105 "$1"
    xdotool mousedown 1 sleep .06
    at 118 "$2"
    xdotool sleep .07 mouseup 1 sleep .12
}
expect_name() {
    xdotool key F2 sleep .1 key ctrl+a ctrl+c
    local text
    text=$(timeout 3s xclip -selection clipboard -o)
    [[ $text == "$1" ]] || { echo "Expected $1, got $text" >&2; exit 1; }
}
click 95 1
xdotool keydown ctrl
click 95 2
xdotool keyup ctrl
drag 1 4
# The two moved rows now follow Light and Environment.
click 130 3
expect_name 'Платформа'
xdotool type Platform
xdotool key Return sleep .1
expect_name Platform
xdotool key Escape
click 130 4
expect_name 'Точка старта'
xdotool key Escape
xdotool keydown shift
click 125 3
xdotool keyup shift
drag 4 0
click 140 1
expect_name Platform
xdotool key Escape
click 140 2
expect_name 'Точка старта'
xdotool key Escape
