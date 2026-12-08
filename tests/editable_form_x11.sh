#!/usr/bin/env bash
set -eu
compose=$(mktemp)
printf '<F8> <e> : "Y"\n' > "$compose"
LC_ALL=C.UTF-8 XMODIFIERS=@im=none XCOMPOSEFILE="$compose" "$1" "$2" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; rm -f "$compose"' EXIT
hosts() { xdotool search --onlyvisible --name '^Editable form test$' || true; }
wait_hosts() {
    for ((attempt=0;attempt<130;attempt++)); do
        if [[ $(hosts | wc -l) -eq $1 ]]; then return; fi
        kill -0 "$pid" || return 1
        sleep .05
    done
    echo "Expected $1 visible host(s), focused XID $(xdotool getwindowfocus)" >&2
    xwininfo -root -tree >&2
    for win in $(xdotool search --name '^Editable form test$'); do xwininfo -id "$win" >&2; done
    xprop -root _NET_CLIENT_LIST _NET_ACTIVE_WINDOW >&2
    return 1
}
wait_hosts 1
main=$(hosts)
echo "Mounted in $main"
bar=0
if [[ $2 == docked ]]; then bar=28; fi
click() { xdotool mousemove --window "$main" 35 "$((bar + $1))" click 1; }
# Copy the Unicode value from the focused multiline editor, then select
# the freshly typed suffix in the other field.
click 22
xdotool key ctrl+a ctrl+c
click 58
xdotool key End
xdotool type cd
xdotool key shift+Left shift+Left
if [[ $2 == docked ]]; then
    read -r screen_width screen_height < <(xdotool getdisplaygeometry)
    xdotool mousemove --window "$main" 45 12 mousedown 1 \
        mousemove "$((screen_width - 2))" "$((screen_height - 2))" mouseup 1
    wait_hosts 2
    echo "Floated, keyboard focus is $(xdotool getwindowfocus)"
fi
# No clicks in the editor between typing, floating and redocking.
xdotool type X
xdotool key Left
if [[ $2 == docked ]]; then
    xdotool key ctrl+r
    wait_hosts 1
fi
xdotool key ctrl+v
# Allow the asynchronous selection exchange to complete before changing fields.
sleep .15
click 105
xdotool key ctrl+End Return F8 e
xdotool key Tab space
wait "$pid"
