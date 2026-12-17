#!/usr/bin/env bash
set -Eeuo pipefail
if [[ $1 != --private ]]; then
    exec xvfb-run -a -s '-screen 0 1280x1024x24 -noreset' bash "$0" --private "$@"
fi
shift
export LC_ALL=C.UTF-8
"$1" & pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
trap 'echo "Document tabs failed at line $LINENO" >&2; xwininfo -root -tree >&2' ERR
visible() {
    for ((i=0;i<80;i++)); do
        id=$(xwininfo -root -tree | awk -F'"' -v title="$1" '$2==title {split($1,f," ");print f[1];exit}')
        if [[ -n $id ]] && xwininfo -id "$id" | grep -q 'Map State: IsViewable'; then echo "$id"; return 0; fi
        sleep .04
    done
    return 1
}
drag() {
    xdotool mousemove --window "$w" "$1" 38 mousedown 1 sleep .06 \
        mousemove --window "$w" "$2" 38 sleep .06 mouseup 1
}
w=$(visible XnDocumentTabs)
xdotool windowfocus "$w" mousemove --window "$w" 130 130 click 1 key ctrl+a
xdotool type abcdef
xdotool key Left Left shift+Left shift+Left
drag 315 38
drag 175 315
# Three tabs share the left half, excluding the splitter.
width=$(xdotool getwindowgeometry --shell "$w" | sed -n 's/^WIDTH=//p')
xdotool mousemove --window "$w" "$(( (width-10)/6*3-14 ))" 38 click 1
d=$(visible 'Закрыть «Сцена»?')
xdotool windowfocus --sync "$d" key Escape
for ((i=0;i<60;i++)); do
    if ! xwininfo -id "$d" >/dev/null 2>&1; then break; fi
    sleep .04
done
# No extra click or focus operation. Replace exactly the selected characters.
xdotool type x
xdotool key ctrl+a ctrl+c
actual=$(timeout 3s xclip -selection clipboard -o)
[[ $actual == abxef ]] || { echo "Expected abxef, got $actual" >&2; exit 1; }
