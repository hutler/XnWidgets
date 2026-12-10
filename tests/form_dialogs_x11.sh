#!/usr/bin/env bash
set -euo pipefail
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
visible() {
    for ((i=0;i<80;i++)); do
        if id=$(xdotool search --onlyvisible --name "$1" | head -n1); then echo "$id"; return 0; fi
        sleep .04
    done
    echo "Missing window $1" >&2; xwininfo -root -tree >&2; return 1
}
popup() {
    for id in $(xwininfo -root -children | awk '$1 ~ /^0x/ {print $1}'); do
        if xprop -id "$id" _NET_WM_WINDOW_TYPE 2>/dev/null | grep -q '_NET_WM_WINDOW_TYPE_POPUP_MENU'; then return 0; fi
    done
    return 1
}
w=$(visible '^Form commands$')
xdotool windowfocus "$w" key F10
for ((i=0;i<80;i++)); do if popup; then break; fi; sleep .04; done
popup || { echo "F10 did not open the menu" >&2; exit 1; }
xdotool key Return
d=$(visible '^Edit value$')
xdotool windowfocus --sync "$d" key ctrl+a; xdotool type draft; xdotool key Escape
visible '^0 unchanged$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+e
d=$(visible '^Edit value$')
xdotool windowfocus --sync "$d" key ctrl+a; xdotool type saved; xdotool key Return
visible '^17 saved$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+k
d=$(visible '^Color$')
xdotool windowfocus --sync "$d" key Escape
visible '^Color cancelled$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+q
wait "$pid"; trap - EXIT
