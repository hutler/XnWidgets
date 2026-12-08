#!/usr/bin/env bash
# Reserve a private display even when this test is launched from an interactive shell.
set -Eeuo pipefail
if [[ ${1:-} != --private-display ]]; then
    exec xvfb-run -a -s '-screen 0 1280x1024x24 -noreset' bash "$0" --private-display "$@"
fi
shift
trap 'echo "Notes check failed at line $LINENO: $BASH_COMMAND" >&2' ERR
app=$1
profile=$(mktemp -d)
export LC_ALL=C.UTF-8 XDG_STATE_HOME="$profile/состояние"
mkdir -p "$profile/home"
layout="$XDG_STATE_HOME/XnWidgets/Notes/layout.xndock"
wm=
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; fi
    if [[ -n $wm ]]; then kill "$wm" 2>/dev/null || true; fi
    rm -rf "$profile"
}
trap cleanup EXIT
# This display belongs to the test. RandR monitor objects partition its root coordinate space.
xrandr --setmonitor NotesLeft 640/170x1024/270+0+0 screen
xrandr --setmonitor NotesRight 640/125x1024/200+640+0 none
xrandr --listmonitors
xrandr --listmonitors | grep -q 'NotesRight'
xrandr --listmonitors | grep -q 'NotesLeft'
XN_WM_READY="$profile/openbox-ready" HOME="$profile/home" \
    openbox --startup 'sh -c "touch \"$XN_WM_READY\""' >"$profile/openbox.log" 2>&1 &
wm=$!
until_ok() {
    for ((attempt=0;attempt<100;attempt++)); do
        if "$@"; then return 0; fi
        sleep .05
    done
    echo "Timed out waiting for $*" >&2
    cat "$profile/openbox.log" >&2
    xprop -root _NET_CLIENT_LIST _NET_ACTIVE_WINDOW >&2
    xwininfo -root -tree >&2
    return 1
}
wm_ready() { [[ -f $profile/openbox-ready ]] && xprop -root _NET_SUPPORTING_WM_CHECK | grep -q 'window id'; }
until_ok wm_ready
hosts() {
    for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-fA-F]+' || true); do
        if xprop -id "$w" -f _NET_WM_NAME 8u _NET_WM_NAME 2>/dev/null | grep -Fq 'Заметки' &&
           xwininfo -id "$w" 2>/dev/null | grep -q 'Map State: IsViewable'; then echo "$((w))"; fi
    done | sort -n
}
host_count() { [[ $(hosts | wc -l) -eq $1 ]]; }
start_notes() {
    echo "Launch Notes, expecting $1 visible host(s)"
    "$app" &
    pid=$!
    until_ok host_count "$1"
    mapfile -t windows < <(hosts)
    main=${windows[0]}
}
close_notes() {
    xdotool windowactivate --sync "$main" key alt+F4
    wait "$pid"
    pid=
    [[ -s $layout ]]
}
geometry() {
    xwininfo -id "$1" | awk '/Absolute upper-left X:/ {x=$NF} /Absolute upper-left Y:/ {y=$NF}
                            / Width:/ {w=$NF} / Height:/ {h=$NF} END {print x,y,w,h}'
}
resize_move() {
    xdotool windowsize --sync "$1" "$4" "$5" windowmove --sync "$1" "$2" "$3"
}
field() { xdotool windowactivate --sync "$1" mousemove --window "$1" "$2" 120 click 1; }
paste() {
    printf '%s' "$1" | xclip -selection clipboard -i >/dev/null 2>&1
    xdotool key ctrl+v
}
selected_text() {
    xdotool key ctrl+a ctrl+c
    timeout 2s xclip -selection clipboard -o
}
menu() {
    xdotool windowactivate --sync "$1" mousemove --window "$1" 12 12 click 1
    xdotool key Down
    if [[ $2 == reset ]]; then xdotool key Down; fi
    xdotool key Return
}
drag() {
    xdotool mousemove --window "$1" "$2" 37 mousedown 1
    shift 2
    xdotool mousemove "$@" mouseup 1
}
guide() { xdotool search --onlyvisible --name "^XnDock$1$" | head -n1; }
no_guides() { ! xdotool search --onlyvisible --name '^XnDock' >/dev/null; }
highlight() {
    local w
    w=$(guide "$1") && [[ $(import -window "$w" -crop 1x1+4+4 -depth 8 rgb:- | od -An -tx1 | tr -d ' \n') == 096657 ]]
}
# The count label is painted with Xft. Compare its pixels to the three-word
# initial caption while editing a fresh two-word and then three-word draft.
count_image() {
    import -window "$info" -crop 230x24+20+144 +repage -depth 8 rgb:- | sha256sum
}
count_changed() { [[ $(count_image) != "$three" ]]; }
count_restored() { [[ $(count_image) == "$three" ]]; }

start_notes 2
info=${windows[1]}
resize_move "$main" 30 55 580 420
resize_move "$info" 700 90 410 320
three=$(count_image)
field "$main" 70
xdotool key ctrl+a
paste $'Первая\nстрока'
until_ok count_changed
paste ' 猫'
until_ok count_restored
[[ $(selected_text) == $'Первая\nстрока 猫' ]]

# Capture the real overlay over the editor and match its frame to the eventual split.
read -r mx my mw mh < <(geometry "$main")
read -r ix iy iw ih < <(geometry "$info")
(( mx + mw <= 640 && ix >= 640 ))
guide_region() { import -window "$main" -crop 36x36+312+218 +repage -depth 8 rgb:- | sha256sum; }
clean=$(guide_region)
old_edge() { import -window "$main" -crop 2x24+319+224 +repage -depth 8 rgb:- | sha256sum; }
# The language button centers its caption as the editor resizes. Sample the
# uncovered pixels at the same width used for the post-resize comparison.
xdotool windowsize --sync "$main" 600 420
draft_width() {
    local w
    for w in $(xwininfo -id "$main" -children | awk '$1 ~ /^0x/ {print $1}'); do
        [[ $(geometry "$w" | awk '{print $3}') == "$1" ]] && return 0
    done
    return 1
}
until_ok draft_width 600
background=$(old_edge)
xdotool windowsize --sync "$main" 580 420
until_ok draft_width 580
xdotool mousemove --window "$info" 35 37 mousedown 1 mousemove --window "$main" 330 236
until_ok highlight Right
xdotool key Escape mouseup 1
until_ok no_guides
clean_after_cancel() { [[ $(guide_region) == "$clean" ]]; }
until_ok clean_after_cancel
host_count 2
xdotool mousemove --window "$info" 35 37 mousedown 1 mousemove --window "$main" 330 236
until_ok highlight Right
# Resizing while the tab is held must relocate the frame and guide cross.
xdotool windowsize --sync "$main" 600 420 mousemove --window "$main" 340 236
until_ok highlight Right
frame_matches_width() {
    read -r fx fy fw fh < <(geometry "$(guide FrameTop)")
    (( fx+fw == mx+600 ))
}
until_ok frame_matches_width
old_edge_repainted() { [[ $(old_edge) == "$background" ]]; }
until_ok old_edge_repainted
read -r fx fy fw fh < <(geometry "$(guide FrameTop)")
read -r bx by bw bh < <(geometry "$(guide FrameBottom)")
xdotool mouseup 1
until_ok host_count 1
until_ok no_guides
right_pane_matches() {
    for w in $(xwininfo -id "$main" -children | awk '$1 ~ /^0x/ {print $1}'); do
        read -r px py pw ph < <(geometry "$w")
        if (( px==fx && pw==fw && py==fy+28 && py+ph==by+bh )); then return 0; fi
    done
    return 1
}
until_ok right_pane_matches
echo "NotesRight to NotesLeft: highlighted right tile, frame and docked panel agree"
xdotool windowsize --sync "$main" 580 420
# Select the title suffix, then float via the tab. The
# following key must reach the same selection without a click in the editor.
field "$main" 400
xdotool key ctrl+a
paste 'Узел-abc'
xdotool key End shift+Left shift+Left shift+Left
wmctrl -ir "$(printf '0x%x' "$main")" -b add,maximized_horz,maximized_vert
maximized() { xprop -id "$main" _NET_WM_STATE | grep -q MAXIMIZED_HORZ; }
until_ok maximized
read -r _ _ mw mh < <(geometry "$main")
drag "$main" "$((mw/2+35))" --window "$main" "$((mw*3/4))" "$((mh/2))"
until_ok host_count 2
xdotool key ctrl+shift+l
english_hosts() { [[ $(xdotool search --onlyvisible --name '^Notes$' | wc -l) -eq "$1" ]]; }
until_ok english_hosts 2
xdotool type Z
# Close the localized tab, invoke the first item of the English View menu and
# continue at the old caret in the same detached editor.
info=$(xdotool search --onlyvisible --name '^Notes$' | awk -v main="$main" '$0 != main {print; exit}')
xdotool mousemove --window "$info" 126 38 click 1
until_ok english_hosts 1
menu "$main" toggle
until_ok english_hosts 2
xdotool windowactivate --sync "$info"
xdotool type X
[[ $(selected_text) == 'Узел-ZX' ]]
xdotool key ctrl+shift+l
until_ok host_count 2
wmctrl -ir "$(printf '0x%x' "$main")" -b remove,maximized_horz,maximized_vert
normal() { ! maximized; }
until_ok normal
info=$(hosts | tail -n1)
resize_move "$info" 660 170 445 347
saved=$(geometry "$info")
close_notes

start_notes 2
info=${windows[1]}
same_frame() { [[ $(geometry "$info") == "$saved" ]]; }
until_ok same_frame
xdotool windowactivate --sync "$info"
close_mark() { import -window "$info" -crop 22x22+115+27 +repage -depth 8 rgb:- | sha256sum; }
released=$(close_mark)
mark_pressed() { [[ $(close_mark) != "$released" ]]; }
mark_released() { [[ $(close_mark) == "$released" ]]; }
xdotool mousemove --window "$info" 126 38 mousedown 1
until_ok mark_pressed
xdotool mousemove --window "$info" 35 38
until_ok mark_released
xdotool mouseup 1
until_ok host_count 2
xdotool mousemove --window "$info" 126 38 mousedown 1
until_ok mark_pressed
xdotool key Escape
until_ok mark_released
xdotool mouseup 1
until_ok host_count 2
xdotool mousemove --window "$info" 126 38 click 1
until_ok host_count 1
close_notes

start_notes 1
menu "$main" toggle
until_ok host_count 2
info=$(hosts | tail -n1)
until_ok same_frame
drag "$info" 35 --window "$main" 570 200
until_ok host_count 1
panes() {
    for w in $(xwininfo -id "$main" -children | awk '$1 ~ /^0x/ {print $1}'); do
        if xwininfo -id "$w" | grep -q 'Map State: IsViewable'; then geometry "$w"; fi
    done | sort -n
}
initial_split=$(panes)
xdotool mousemove --window "$main" 290 200 mousedown 1 mousemove --window "$main" 365 200 mouseup 1
resized_split() { [[ $(panes) != "$initial_split" ]]; }
until_ok resized_split
split=$(panes)
[[ $(wc -l <<<"$split") == 2 ]]
close_notes

start_notes 1
restored_split() { [[ $(panes) == "$split" ]]; }
until_ok restored_split
field "$main" 60
xdotool key ctrl+a
paste 'После сброса'
field "$main" 430
xdotool key ctrl+a
paste 'Мой заголовок'
# Close the docked split, then reopen it in place with the live edit intact.
read -r mx my _ _ < <(geometry "$main")
read -r rx ry _ _ < <(panes | tail -n1)
xdotool mousemove --window "$main" "$((rx-mx+126))" 38 click 1
one_pane() { [[ $(panes | wc -l) == 1 ]]; }
until_ok one_pane
menu "$main" toggle
until_ok restored_split
field "$main" 430
[[ $(selected_text) == 'Мой заголовок' ]]
menu "$main" reset
until_ok host_count 2
info=$(hosts | tail -n1)
field "$info" 60
[[ $(selected_text) == 'Мой заголовок' ]]
field "$main" 60
[[ $(selected_text) == 'После сброса' ]]
resize_move "$main" 30 55 580 420
resize_move "$info" 700 90 410 320
xdotool mousemove --window "$main" 35 37 mousedown 1 mousemove --window "$info" 245 186
until_ok highlight Right
xdotool mouseup 1
empty_primary() { [[ -z $(panes) ]] && host_count 2; }
until_ok empty_primary
until_ok no_guides
close_notes
