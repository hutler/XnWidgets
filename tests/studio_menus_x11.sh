#!/usr/bin/env bash
set -euo pipefail
if [[ ${1:-} != --private ]]; then
    # Keep the display alive when the first xdotool probe disconnects before the app opens.
    exec xvfb-run -a -s '-screen 0 1280x1024x24 -noreset' bash "$0" --private "$@"
fi
shift
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
wait_for() {
    for ((attempt=0;attempt<80;attempt++)); do
        if "$@"; then return 0; fi
        if ! kill -0 "$pid" 2>/dev/null; then
            status=0
            wait "$pid" || status=$?
            echo "Studio Menus exited with status $status while waiting for $*" >&2
            return 1
        fi
        sleep .04
    done
    echo "Timed out: $*" >&2
    xwininfo -root -tree >&2
    return 1
}
host() { w=$(xdotool search --onlyvisible --name '^Studio Menus$' | head -1) && [[ -n $w ]]; }
title() { [[ $(xdotool getwindowname "$w") == *"$1"* ]]; }
popup() {
    for id in $(xwininfo -root -children | awk '$1 ~ /^0x/ {print $1}'); do
        if xprop -id "$id" _NET_WM_WINDOW_TYPE 2>/dev/null | grep -q '_NET_WM_WINDOW_TYPE_POPUP_MENU'; then return 0; fi
    done
    return 1
}
closed() { ! popup; }
popup_color() {
    local pixels
    popup || return 1
    pixels=$(import -silent -window "$id" png:- 2>/dev/null | convert - -depth 8 -format %c histogram:info:-) || return 1
    grep -qi "#$1" <<<"$pixels"
}
wait_for host
xdotool windowfocus "$w"
# Each heading opens a popup at its own position; Escape closes it.
for x in 14 64 115 174; do
    xdotool mousemove --window "$w" "$x" 10 click 1
    wait_for popup
    xdotool key Escape
    wait_for closed
done
# Cancel inside the child menu, then commit its second command.
for key in Escape Return; do
    xdotool mousemove --window "$w" 70 150 click 3
    wait_for popup
    if command -v import >/dev/null; then wait_for popup_color 369c8a; fi
    xdotool key Down Right
    if command -v import >/dev/null; then wait_for popup_color 548fd1; fi
    xdotool key Down "$key"
    wait_for closed
    if [[ $key == Escape ]]; then [[ $(xdotool getwindowname "$w") == 'Studio Menus' ]]; fi
done
wait_for title 'Texture 301'
# Tools button opens the same popup on the current panel.
xdotool mousemove --window "$w" 75 84 click 1
wait_for popup
xdotool key Down Down Return
wait_for closed
# The floated browser has its own working button anchor and tile context menu.
floating() { [[ $(xdotool search --onlyvisible --name 'Studio Menus' | wc -l) -ge 2 ]]; }
wait_for floating
for candidate in $(xdotool search --onlyvisible --name 'Studio Menus'); do
    if [[ $candidate != "$w" ]]; then float=$candidate; fi
done
xdotool windowfocus "$float" mousemove --window "$float" 75 84 click 1
wait_for popup
xdotool key Escape
wait_for closed
xdotool mousemove --window "$float" 68 156 click 1 key shift+F10
wait_for popup
xdotool key Escape
wait_for closed
# The toolbar and shortcut must each create exactly one more asset.
xdotool mousemove --window "$float" 148 84 click 1
wait_for title 'Texture 302'
# From Texture, tab past Large Tiles to Name prefix regardless of the icon width.
xdotool key Tab Tab t ctrl+t
wait_for title 't 303'

palette() { xdotool search --onlyvisible --name '^Command Palette$' >/dev/null; }
owner_focused() { ! palette && [[ $(xdotool getwindowfocus -f) == "$before" ]]; }
before=$(xdotool getwindowfocus -f)
xdotool key ctrl+a o a k Home Right ctrl+p
wait_for palette
xdotool key z z z Return
palette # Empty results must not execute a command.
xdotool key Escape
wait_for owner_focused
xdotool key x ctrl+t
wait_for title 'oxak 304'

xdotool key ctrl+a BackSpace ctrl+p
wait_for palette
printf 'тЕкСтУр' | xclip -selection clipboard -i >/dev/null 2>&1
xdotool key ctrl+v
# Append a character and read back a different value from the active dialog.
xdotool key End
xdotool key space ctrl+a ctrl+c
copied() { [[ $(timeout 2s xclip -selection clipboard -o) == 'тЕкСтУр ' ]]; }
wait_for copied
xdotool key Return
wait_for title 'Texture 305'
xdotool key ctrl+p
wait_for palette
xdotool key n e w space a s s e t Down Up Down Return
wait_for title 'Texture 306'

# Read-only Reference blocks creation by both button and shortcut in the float.
xdotool key ctrl+2
wait_for title 'Reference'
xdotool mousemove --window "$float" 148 84 click 1 key ctrl+t ctrl+l
wait_for title 'Small tiles'
xdotool key ctrl+0
wait_for title 'No document'
xdotool key ctrl+l ctrl+t ctrl+1
wait_for title 'Workshop'
xdotool key ctrl+t
wait_for title 'Texture 307'
