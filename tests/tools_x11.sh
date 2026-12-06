#!/usr/bin/env bash
# Exercise the shipped demo with real pointer grabs under a window manager.
set -eu
"$1" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
hosts() {
    # Read the EWMH UTF-8 title. The legacy WM_NAME encoding depends on the client locale.
    for window in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-fA-F]+'); do
        if xprop -id "$window" -f _NET_WM_NAME 8u _NET_WM_NAME | grep -Fq 'Инструменты' &&
           xwininfo -id "$window" | grep -q 'Map State: IsViewable'; then
            echo "$((window))"
        fi
    done | sort -n
}
wait_hosts() {
    for ((i=0;i<60;i++)); do
        if [[ $(hosts | wc -l) -eq $1 ]]; then echo "$1 visible XnTools windows"; return 0; fi
        if ! kill -0 "$pid" 2>/dev/null; then echo "XnTools exited during the menu check" >&2; return 1; fi
        sleep .05
    done
    echo "Expected $1 visible XnTools windows" >&2
    xprop -root _NET_CLIENT_LIST >&2
    xwininfo -root -tree >&2
    return 1
}
popup() {
    for ((attempt=0;attempt<30;attempt++)); do
        for win in $(xwininfo -root -children | awk '$1 ~ /^0x/ {print $1}'); do
            if xprop -id "$win" _NET_WM_WINDOW_TYPE 2>/dev/null | grep -q '_NET_WM_WINDOW_TYPE_POPUP_MENU'; then
                echo "$win"
                return 0
            fi
        done
        sleep .03
    done
    echo "Expected an open popup menu" >&2
    return 1
}
wait_hosts 2
mapfile -t windows < <(hosts)
graph=${windows[0]}
xdotool windowactivate --sync "$graph"
xdotool mousemove --window "$graph" 300 240 click 3
popup >/dev/null
xdotool key Escape
xdotool mousemove --window "$graph" 310 250 click 3
menu=$(popup)
xdotool mousemove --window "$menu" 36 12 click 1
for count in 1 2; do
    xdotool mousemove --window "$graph" 15 12 click 1
    menu=$(popup)
    xdotool mousemove --window "$menu" 36 36 click 1
    wait_hosts "$count"
done
xdotool windowactivate --sync "$graph" key alt+F4
wait "$pid"
trap - EXIT
