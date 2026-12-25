#!/bin/sh
# Runs the spike's real window on a virtual X11 display and drives it with real key events.
# usage: drive-x11.sh SPIKE_BINARY OUT_DIR
set -eu
bin=$1; out=$2; mkdir -p "$out"
export DISPLAY=:97; unset WAYLAND_DISPLAY || true
Xvfb :97 -screen 0 1280x800x24 >/dev/null 2>&1 & xvfb=$!
trap 'kill $app $other $wm $comp $xvfb 2>/dev/null || true' EXIT
app=; other=; wm=; comp=
i=0; until xdpyinfo >/dev/null 2>&1 || [ $i -ge 100 ]; do sleep 0.1; i=$((i + 1)); done
convert -size 1280x800 gradient:'#d08040'-'#3060c0' "$out/wall.png"; openbox >/dev/null 2>&1 & wm=$!
picom --backend xrender --config /dev/null >/dev/null 2>&1 & comp=$!
sleep 0.5
# Another program, full screen, that the panel has to appear over and hand focus back to.
feh -F "$out/wall.png" >/dev/null 2>&1 & other=$!
sleep 1
"$bin" window 12 2> "$out/log.txt" & app=$!
i=0; until grep -q ready "$out/log.txt" || [ $i -ge 50 ]; do sleep 0.1; i=$((i + 1)); done
sleep 1
import -window root "$out/1-open.png"
xdotool key Down; xdotool key Down; sleep 0.4; xdotool key Return; sleep 0.4
import -window root "$out/2-selected.png"
xdotool key Escape; sleep 0.6; import -window root "$out/3-hidden.png"
echo "active after hiding: $(xdotool getactivewindow getwindowname)" > "$out/focus.txt"
xdotool key super+space; sleep 0.8; import -window root "$out/4-summoned.png"
xdotool key Up; sleep 0.4
xdotool search --name '^spike$' | while read -r w; do xprop -id "$w" WM_CLASS _NET_WM_WINDOW_TYPE _NET_WM_STATE _MOTIF_WM_HINTS; xwininfo -id "$w" | grep -E 'Depth|Absolute|Width|Height|Override'; done > "$out/window.txt" 2>&1 || true
wait $app || true; app=
cat "$out/log.txt" "$out/window.txt" "$out/focus.txt"
