#!/usr/bin/env bash
set -euo pipefail
if [[ ${1:-} != --private-display ]]; then exec xvfb-run -a bash "$0" --private-display "$@"; fi
shift
export LC_ALL=C.UTF-8
config=$(mktemp -d)
export XDG_CONFIG_HOME="$config"
export GTK_THEME=Adwaita:dark
exe=$1
start() {
    "$exe" &
    pid=$!
    for ((i=0;i<80;i++)); do
        w=$(xwininfo -root -children | awk '/XnWidgets|"Compact"/ {print $1; exit}')
        if [[ -n $w ]]; then return 0; fi
        kill -0 "$pid" || return 1
        sleep .05
    done
    xwininfo -root -tree >&2; return 1
}
start
trap 'kill "$pid" 2>/dev/null || true; rm -rf "$config"' EXIT
expect_number() {
    xdotool key ctrl+a ctrl+c
    local actual
    actual=$(timeout 2s xclip -selection clipboard -o)
    [[ $actual == "$1" ]] || { echo "Expected numeric field '$1', got '$actual'" >&2; exit 1; }
}
expect_background() {
    local actual
    for ((attempt=0;attempt<30;attempt++)); do
        actual=$(import -window "$w" -crop 1x1+2+2 -depth 8 txt:- | awk '/^0,0:/ {print toupper(substr($3,2,6))}')
        [[ $actual == "$1" ]] && return 0
        sleep .03
    done
    echo "Expected background #$1, got #$actual" >&2; return 1
}
expect_header_accent() {
    # The active page has an accent border outside the picker and its swatch.
    for ((attempt=0;attempt<25;attempt++)); do
        if import -window "$w" -crop 330x38+12+14 -depth 8 -format '%c' histogram:info:- |
            awk -v rgb="#$1" 'index(toupper($0),rgb){found=1} END{exit !found}'; then return 0; fi
        sleep .03
    done
    echo "Missing accent #$1 on the active tab" >&2; return 1
}
popup_id() {
    local id
    for id in $(xwininfo -root -children | awk '$1 ~ /^0x/ {print $1}'); do
        if xprop -id "$id" _NET_WM_WINDOW_TYPE 2>/dev/null | grep -q '_NET_WM_WINDOW_TYPE_POPUP_MENU'; then
            echo "$id"; return 0
        fi
    done
    return 1
}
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
xdotool mousemove --window "$w" 70 82 mousedown 1 mousemove --window "$w" 315 82 mouseup 1 key Tab
expect_number 150
value '112,5'
# A fractional draft of 112.5 positions the thumb at 113. One arrow step sets both to 114.
xdotool key shift+Tab Right Tab
expect_number 114
xdotool key Up
xdotool type '.5'
expect_number 115.5
value '112,5'
[[ ! -e $config/XnWidgets/settings ]]
click 150 35
# The System theme follows GTK_THEME. Cancel a highlighted choice, then click Light.
expect_background 1A1E23
xdotool key Tab space Down Escape
expect_background 1A1E23
xdotool key space
menu=$(popup_id)
xdotool mousemove --window "$menu" 20 48 click 1
expect_background F3F5F6
# Select Dark, then Custom. Only Apply may write preferences.
xdotool key space Down Return
expect_background 1A1E23
xdotool key space Down Return
expect_background 231E2B
[[ ! -e $config/XnWidgets/settings ]]
xdotool key Tab
value '#1039BB'
expect_header_accent 1039BB
# Drag the red thumb all the way right. Observe the independent tab border while the mouse is still down.
xdotool key Tab
read -r thumb_x thumb_y < <(import -window "$w" -depth 8 txt:- | awk '
    !seen && toupper($3)=="#D45050" { split($1,p,"[,:]"); x=p[1]; y=p[2]; seen=1 }
    END { if (seen) print x,y; else exit 1 }')
xdotool mousemove --window "$w" "$thumb_x" "$thumb_y" mousedown 1 mousemove --window "$w" 368 "$thumb_y"
expect_header_accent FF39BB
xdotool mouseup 1 key shift+Tab
expect_number '#FF39BB'
value '#1039BB'
xdotool key Tab Right Right Tab Right Tab Right
expect_header_accent 123ABC
xdotool key shift+Tab shift+Tab shift+Tab
expect_number '#123ABC'
# An incomplete hex draft never replaces the last RGB choice.
value '#F'
xdotool key Tab shift+Tab
expect_number '#123ABC'
[[ ! -e $config/XnWidgets/settings ]]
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
grep -Fx '112.5 1 3 1194684' "$file"
# A new process must initialize both widgets from the saved fractional setting.
xdotool key shift+Tab space
wait "$pid"
start
[[ $(xdotool getwindowname "$w") == Compact ]]
xdotool windowfocus "$w"
click 48 36
xdotool key Tab Tab Tab Tab
expect_number 112.5
xdotool key shift+Tab Left Tab
expect_number 112
expect_background 231E2B
click 160 36
expect_header_accent 123ABC
xdotool key Tab Tab
expect_number '#123ABC'
xdotool key shift+Tab
# Up from the restored Custom option must select Dark.
xdotool key space Up Return
expect_background 1A1E23
grep -Fx '112.5 1 3 1194684' "$file"
