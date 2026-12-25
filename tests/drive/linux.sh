#!/bin/sh
# Runs the real program on a virtual X11 display, drives it with real key events, and fails if it
# does not do what a person would see it do.
# usage: linux.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
app=; kids=
trap 'kill $app $kids 2>/dev/null || true' EXIT
fail() { echo "FAILED: $*"; exit 1; }
# until_true SECONDS_X10 COMMAND...: waits for a command to succeed.
until_true() { n=$1; shift; until "$@" >/dev/null 2>&1; do n=$((n - 1)); [ $n -gt 0 ] || return 1; sleep 0.1; done; }

export DISPLAY=:97; unset WAYLAND_DISPLAY || true
Xvfb :97 -screen 0 1280x800x24 >/dev/null 2>&1 & kids="$kids $!"
until_true 100 xdpyinfo || fail "no X server"
convert -size 1280x800 gradient:'#d08040'-'#3060c0' "$out/wall.png"
openbox >/dev/null 2>&1 & kids="$kids $!"
picom --backend xrender --config /dev/null >/dev/null 2>&1 & kids="$kids $!"
sleep 0.5
# Another program, full screen, that the panel has to appear over and give focus back to.
feh -F "$out/wall.png" >/dev/null 2>&1 & kids="$kids $!"
until_true 50 xdotool search --name wall.png || fail "no other window to appear over"

# open ARGS...: starts the program and waits for its panel.
open() {
    "$bin" "$@" > "$out/log.txt" 2>&1 & app=$!
    until_true 100 xdotool search --onlyvisible --name '^Orlok$' || { cat "$out/log.txt"; fail "the panel never appeared"; }
    win=$(xdotool search --onlyvisible --name '^Orlok$' | head -1)
    sleep 0.7
}
# ended CODE WHAT: the program has to end by itself, with that code.
ended() {
    until_true 30 sh -c "! kill -0 $app" || fail "$2 did not close it"
    code=0; wait $app || code=$?; app=
    [ $code = "$1" ] || fail "it ended with code $code"
}
shot() { sleep 0.3; import -window root "$out/$1.png"; }

open demo
shot 1-open
xprop -id "$win" _NET_WM_STATE _MOTIF_WM_HINTS _NET_FRAME_EXTENTS > "$out/window.txt"
xwininfo -id "$win" | grep -E 'Depth|Width|Height' >> "$out/window.txt"
grep -q 'Width: 750' "$out/window.txt" || fail "wrong width"
grep -q 'Height: 475' "$out/window.txt" || fail "wrong height"
grep -q 'Depth: 32' "$out/window.txt" || fail "not see-through"
grep -q '_NET_FRAME_EXTENTS.*= 0, 0, 0, 0' "$out/window.txt" || fail "the window manager framed it"
grep -q '_NET_WM_STATE_ABOVE' "$out/window.txt" || fail "not kept above other windows"
[ "$(xdotool getactivewindow)" = "$win" ] || fail "the panel has no keyboard focus"
# The wallpaper shows at the panel's square corner, so the corner is round.
eval "$(xdotool getwindowgeometry --shell "$win")"
[ "$X" = 265 ] && [ "$Y" = 144 ] || fail "opened at $X,$Y, not centred and 18% down"
pixel=$(convert "$out/1-open.png" -format "%[fx:int(255*p{$((X + 2)),$((Y + 2))}.r)]" info:)
[ "$pixel" -gt 100 ] || fail "something fills the panel's corner (red $pixel)"

# The mouse: rows light up under it, and the wheel scrolls.
xdotool mousemove $((X + 300)) $((Y + 180)); sleep 0.1; xdotool mousemove $((X + 320)) $((Y + 186))
shot 2-hover
xdotool click 5 click 5 click 5
shot 3-scrolled
cmp -s "$out/2-hover.png" "$out/3-scrolled.png" && fail "the wheel did nothing"
xdotool mousemove 5 5
# The keyboard: search, move, open the actions, close them, and open what is selected.
xdotool type --delay 30 ca; xdotool key Down
shot 4-search
xdotool key ctrl+k
shot 5-actions
xdotool key Escape; sleep 0.2; xdotool key Return
ended 0 Return
grep -qx app.Calendar "$out/log.txt" || { cat "$out/log.txt"; fail "Return did not open what was selected"; }

# Real apps: one that this machine does not have otherwise, which leaves a file behind when it opens.
export XDG_DATA_HOME="$out/data"
rm -rf "$XDG_DATA_HOME"; mkdir -p "$XDG_DATA_HOME/applications"
cat > "$XDG_DATA_HOME/applications/proof.desktop" <<END
[Desktop Entry]
Type=Application
Name=Quite Unlikely Notes
GenericName=Proof Keeper
Exec=sh -c "pwd > '$out/opened.txt'; sleep 1; echo still here >> '$out/opened.txt'"
Path=/usr
END
# Ourselves, as if installed.
cp -r "$(dirname "$bin")/../share/." "$XDG_DATA_HOME/"
desktop-file-validate "$XDG_DATA_HOME/applications/orlok.desktop" || fail "the desktop file has mistakes"
"$bin" apps > "$out/apps.txt"
grep -q '^Orlok.orlok.desktop$' "$out/apps.txt" || fail "it did not find itself"
grep -q '^Quite Unlikely Notes.proof.desktop$' "$out/apps.txt" || fail "it did not find the app"
# Our own icon, read from where a package puts it.
open
xdotool type --delay 30 orlok
shot 8-icon
xdotool key Escape Escape
ended 0 Escape

open
xdotool type --delay 30 qun
shot 6-apps
xdotool key Return
ended 0 "Opening an app"
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the app did not open, or ended with the launcher"
grep -qx /usr "$out/opened.txt" || fail "the app did not start in its own folder"

open
xdotool key Escape
ended 0 Escape
xdotool getactivewindow getwindowname | grep -q wall.png || fail "focus did not go back to the other window"
echo "drove the real window: opens over other apps, hovers, scrolls, searches, opens a menu, runs a row, finds and opens an app, closes on Escape"
