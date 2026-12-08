#!/usr/bin/env bash
set -euo pipefail
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
w=$(xdotool search --onlyvisible --sync --name '^Nested form$' | head -n1)
xdotool windowfocus --sync "$w"
title() {
    for ((i=0;i<60;i++)); do
        [[ $(xdotool getwindowname "$w") == "$1" ]] && return 0
        sleep .03
    done
    echo "Expected '$1', got '$(xdotool getwindowname "$w")'" >&2
    return 1
}
type_value() { xdotool key ctrl+a; xdotool type "$1"; }
click() { xdotool mousemove --window "$w" "$1" "$2" click 1; }
# Probe both edges of the field columns with real clicks, then activate Preview.
for width in 640 400; do
    xdotool windowsize --sync "$w" "$width" 200
    click "$((width/2-10))" 62; type_value "Name$width"
    click "$((width-25))" 62; type_value "Folder$width"
    click 48 104
    title "Folder$width/Name$width"
done
# Start in the first field, narrow the form while the second field holds focus.
click 48 62
type_value First
xdotool key Tab
xdotool windowsize --sync "$w" 360 200
type_value Second
xdotool key Tab space
title Second/First
# Preview -> Close -> Name -> Close -> Preview -> Folder -> Name.
xdotool key Tab Tab shift+Tab shift+Tab shift+Tab
type_value Back
xdotool key shift+Tab
type_value Start
xdotool key Tab Tab space
title Back/Start
click 330 104
wait "$pid"
trap - EXIT
