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
w=$(visible '^Gallery probe$')
next() { xdotool windowfocus "$w" key ctrl+g; }
edit() {
    local d; d=$(visible "$1")
    xdotool windowfocus "$d" key ctrl+a
    xdotool type "$2"; xdotool key Return
}
next; edit '^Добавить документ$' AddedDocument
visible '^Added$' >/dev/null
next; edit '^Изменить документ$' RenamedDocument
visible '^Renamed$' >/dev/null
next
d=$(visible '^Изменить документ$')
xdotool windowfocus "$d" key ctrl+a ctrl+c
[[ $(xclip -selection clipboard -o) == RenamedDocument ]]
xdotool key Escape
wait "$pid"; trap - EXIT
