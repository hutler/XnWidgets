#!/usr/bin/env bash
set -euo pipefail
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
visible() {
    for ((i=0;i<80;i++)); do
        # Match UTF-8 titles directly, including the clipboard round trip.
        id=$(xwininfo -root -tree | awk -F'"' -v title="$1" '$2 ~ title {split($1,f," ");print f[1];exit}')
        if [[ -n $id ]] && xwininfo -id "$id" | grep -q 'Map State: IsViewable'; then echo "$id"; return 0; fi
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
for scale in 150 100; do
    xdotool windowfocus --sync "$w" key ctrl+l
    visible "^Scale $scale$" >/dev/null
    xdotool key F10
    for ((i=0;i<80;i++)); do if popup; then break; fi; sleep .04; done
    popup || { echo "Missing menu at scale $scale" >&2; exit 1; }
    xdotool key Escape
done
xdotool windowfocus --sync "$w" key ctrl+u
visible '^Copy source$' >/dev/null
xdotool key ctrl+a ctrl+c ctrl+e
d=$(visible '^Edit value$')
# A separate X client must also be able to read the parent selection during the dialog.
[[ "$(timeout 3s xclip -selection clipboard -o)" == "Привет Ω" ]]
xdotool windowfocus --sync "$d" key ctrl+a BackSpace ctrl+v Return
visible '^17 Привет Ω$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+e
d=$(visible '^Edit value$')
xdotool windowfocus --sync "$d" key ctrl+a ctrl+v Escape
visible '^0 Привет Ω$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+j Return
visible '^Activated 1 row 0$' >/dev/null
height=$(xdotool getwindowgeometry --shell "$w" | sed -n 's/^HEIGHT=//p')
xdotool mousemove --window "$w" 70 "$((height-87))" click --repeat 2 --delay 80 1
visible '^Activated 2 row 1$' >/dev/null
xdotool windowfocus --sync "$w" key ctrl+q
wait "$pid"; trap - EXIT
