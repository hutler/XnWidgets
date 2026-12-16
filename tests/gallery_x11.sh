#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C.UTF-8
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
visible() {
    for ((i=0;i<80;i++)); do
        id=$(xwininfo -root -tree | awk -v title="$1" 'index($0,"\"" title "\"") {print $1; exit}')
        if [[ -n $id ]] && xwininfo -id "$id" | grep -q 'Map State: IsViewable'; then echo "$id"; return 0; fi
        sleep .04
    done
    echo "Missing window $1" >&2; xwininfo -root -tree >&2; return 1
}
w=$(visible 'Gallery probe')
next() { xdotool windowfocus "$w" key ctrl+g; }
edit() {
    local d; d=$(visible "$1")
    xdotool windowfocus "$d" key ctrl+a
    xdotool type "$2"; xdotool key Return
}
next; edit 'Добавить документ' AddedDocument
visible 'Added' >/dev/null
next; edit 'Изменить документ' RenamedDocument
visible 'Renamed' >/dev/null
xdotool windowfocus "$w" key F2
sleep .15
xdotool key ctrl+a
xdotool type InlineDocument
xdotool key Tab Shift+Tab
sleep .12
xdotool key Return
sleep .1
# Return to row 1, select names and statuses of two rows and exercise the X11 clipboard.
xdotool key Home Left Left Right shift+Right shift+Down
check_block() {
    xdotool key ctrl+c sleep .12
    local actual
    actual=$(timeout 3s xclip -selection clipboard -o)
    [[ "$actual" == "$1" ]] || { echo "Expected '$1', got '$actual'" >&2; exit 1; }
}
paste_block() {
    printf '%s' "$1" | xclip -selection clipboard -i
    xdotool key ctrl+v sleep .2
}
original=$'Документ 1\tЧерновик\r\nДокумент 2\tГотов'
check_block "$original"
paste_block $'Alpha\tГотов\nBeta\tUnknown'
check_block "$original"
accepted=$'Alpha\tГотов\r\nBeta\tЧерновик'
paste_block "$accepted"
check_block "$accepted"
next
d=$(visible 'Изменить документ')
xdotool windowfocus "$d" key ctrl+a ctrl+c
[[ $(xclip -selection clipboard -o) == InlineDocument ]]
xdotool key Escape
wait "$pid"; trap - EXIT
