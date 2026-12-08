#!/usr/bin/env bash
set -euo pipefail
if [[ ${1:-} != --private-display ]]; then
    exec xvfb-run -a bash "$0" --private-display "$@"
fi
shift
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
w=$(xdotool search --onlyvisible --sync --name '^Content Browser$' | head -n1)
export LC_ALL=C.UTF-8
xdotool windowfocus --sync "$w"
wait_title() {
    local actual
    for ((attempt=0;attempt<80;++attempt)); do
        actual=$(xprop -id "$w" -f _NET_WM_NAME 8u _NET_WM_NAME)
        [[ $actual == *"\"$1 — Content Browser\""* ]] && return 0
        sleep .04
    done
    echo "Expected activated asset $1; got $actual; focus $(xdotool getwindowfocus)" >&2
    xwininfo -id "$w" -tree >&2
    return 1
}
resize() {
    xdotool windowsize --sync "$w" "$1" 850
    for ((attempt=0;attempt<80;++attempt)); do
        xwininfo -id "$w" -children | grep -Eq "[[:space:]]${1}x[0-9]+[+]" && return 0
        sleep .04
    done
    xwininfo -id "$w" -tree >&2
    return 1
}
# The form has 20px margins. At 610px four tiles fit; at 340px two fit.
resize 610
xdotool mousemove --window "$w" 44 260 click 1 key Return
wait_title Sandstone
resize 340
xdotool mousemove --window "$w" 44 260 click 1 key ctrl+r Return
wait_title Steel
xdotool key Home Return
wait_title Arch
resize 610
xdotool key ctrl+r
# Select Oak..Crate, then toggle Steel out. Refresh reverses the order.
xdotool mousemove --window "$w" 180 140 click 1 keydown Shift mousemove --window "$w" 450 140 click 1 keyup Shift
xdotool keydown ctrl mousemove --window "$w" 320 140 click 1 keyup ctrl key ctrl+r
xdotool mousemove --window "$w" 44 610 mousedown 1 mousemove --window "$w" 44 140 mouseup 1
wait_title 'Crate, Oak → Arch'
xdotool key Home Return
wait_title Crate
# Start in the six-pixel gap after Crate. Sweep through Oak and Arch.
xdotool mousemove --window "$w" 156 140 mousedown 1 mousemove --window "$w" 320 165 mouseup 1
xdotool mousemove --window "$w" 180 140 mousedown 1 mousemove --window "$w" 44 140 mouseup 1
wait_title 'Oak, Arch → Crate'
# Crate is the third tile. Its editor follows it to row two during reflow.
xdotool mousemove --window "$w" 320 140 click 1 key ctrl+e
# Locate the rendered name from the native field, then open it again with real pointer events.
field=$(xdotool getwindowfocus -f)
field_bounds=$(xwininfo -id "$field")
label_x=$(awk '/Absolute upper-left X:/ {print $NF+8}' <<<"$field_bounds")
label_y=$(awk '/Absolute upper-left Y:/ {print $NF+8}' <<<"$field_bounds")
xdotool key Escape
xdotool mousemove "$label_x" "$label_y" click --repeat 2 --delay 80 1
[[ $(xdotool getwindowfocus -f) == "$field" ]]
wait_title 'Oak, Arch → Crate'
xdotool type Oak
xdotool key Return
edit=$(xdotool getwindowfocus -f)
geometry=$(xdotool getwindowgeometry --shell "$edit")
old_y=$(sed -n 's/^Y=//p' <<<"$geometry")
resize 340
for ((attempt=0;attempt<80;++attempt)); do
    new_y=$(xdotool getwindowgeometry --shell "$edit" | sed -n 's/^Y=//p')
    if ((new_y>old_y)); then break; fi
    sleep .04
done
if [[ $(xdotool getwindowfocus -f) != "$edit" || $new_y -le $old_y ]]; then
    echo "Expected focused editor $edit to move down from $old_y, got $new_y, focus $(xdotool getwindowfocus -f)" >&2
    xwininfo -id "$w" -tree >&2
    exit 1
fi
xdotool type 2
xdotool key Return Return
wait_title Oak2
xdotool key ctrl+e
xdotool type discard
xdotool key Escape Return
wait_title Oak2
xdotool key ctrl+e
xdotool type discard
xdotool mousemove --window "$w" 180 140 click 1 key Return
wait_title Arch
xdotool mousemove --window "$w" 44 260 click 1 key Return
wait_title Oak2
