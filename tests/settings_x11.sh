#!/usr/bin/env bash
set -euo pipefail
if [[ ${1:-} != --private-display ]]; then exec xvfb-run -a bash "$0" --private-display "$@"; fi
shift
export LC_ALL=C.UTF-8
config=$(mktemp -d)
export XDG_CONFIG_HOME="$config"
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; rm -rf "$config"' EXIT
w=
for ((i=0;i<80;i++)); do
    w=$(xwininfo -root -children | awk '/XnWidgets/ {print $1; exit}')
    [[ -n $w ]] && break
    kill -0 "$pid" || { echo "Settings exited during startup" >&2; exit 1; }
    sleep .05
done
[[ -n $w ]] || { xwininfo -root -tree >&2; exit 1; }
click() { xdotool mousemove --window "$w" "$1" "$2" click 1; }
value() { xdotool key ctrl+a; xdotool type --clearmodifiers "$1"; }
xdotool windowfocus "$w" windowsize "$w" 370 200
for ((i=0;i<80;i++)); do
    [[ $(xwininfo -id "$w" | awk '/Height:/ {print $2; exit}') == 200 ]] && break
    sleep .03
done
# With a 200px client the viewport is 48px tall. Tab reveals each field.
click 50 35
xdotool key Tab
value Compact
xdotool key Tab space
# Wheel to the bottom of General. The scale field is the last control in its group.
xdotool mousemove --window "$w" 60 80 click --repeat 12 5
click 70 82
value 115
click 150 35
xdotool key Tab space space space Tab
value '#123ABC'
# Return to General, then Appearance. The edits must survive both switches.
click 50 35
click 150 35
click 307 163
for ((i=0;i<80;i++)); do
    [[ $(xdotool getwindowname "$w") == Compact ]] && break
    sleep .05
done
if [[ $(xdotool getwindowname "$w") != Compact ]]; then
    echo "Expected Apply to commit Compact at 370x200; title=$(xdotool getwindowname "$w")" >&2
    if [[ -f $config/XnWidgets/settings ]]; then cat "$config/XnWidgets/settings" >&2; fi
    exit 1
fi
file="$config/XnWidgets/settings"
grep -Fx '"Compact"' "$file"
grep -Fx '115 1 3 1194684' "$file"
