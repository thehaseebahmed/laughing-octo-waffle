#!/bin/sh
# Runs the real program on a Mac, takes pictures of it and drives it with System Events.
# usage: macos.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
fail() { echo "FAILED: $*"; cat "$out/log.txt"; kill $app 2>/dev/null; exit 1; }
# open ARGS...: starts the program. Its panel takes a moment to appear and to get the keyboard.
open() { "$bin" "$@" > "$out/log.txt" 2>&1 & app=$!; sleep 3; kill -0 $app 2>/dev/null || fail "it did not stay open"; }
shot() { sleep 0.5; screencapture -x "$out/$1.png" || echo "this Mac allows no screen capture"; }
press() { perl -e 'alarm 10; exec @ARGV' osascript -e "tell application \"System Events\" to $1" || fail "this Mac allows no key events"; sleep 0.3; }
ended() {
    n=0; while kill -0 $app 2>/dev/null; do n=$((n + 1)); [ $n -lt 30 ] || fail "$1 did not close it"; sleep 0.1; done
    code=0; wait $app || code=$?
    [ $code = 0 ] || fail "it ended with code $code"
}

open demo
shot 1-open
# The panel's square corner looks like the desktop beside it, so the corner is round.
if [ -f "$out/1-open.png" ]; then
    eval "$(python3 "$(dirname "$0")/panel_corner.py" "$out/1-open.png")"
    [ "$inside" = "$outside" ] || fail "something fills the panel's corner ($inside, desktop $outside)"
fi
# Search, move, open the actions, close them, and open what is selected.
press 'keystroke "ca"'; press 'key code 125'
shot 4-search
press 'keystroke "k" using command down'
shot 5-actions
press 'key code 53'; press 'key code 36'
ended Return
grep -qx app.Calendar "$out/log.txt" || fail "Return did not open what was selected"

# Real apps.
# Ourselves, as if installed. Only on a Mac made for this run: elsewhere it could replace somebody's own copy.
if [ -n "${CI:-}" ]; then mkdir -p ~/Applications; cp -R "$(dirname "$bin")/../.." ~/Applications/Orlok.app; fi
"$bin" apps > "$out/apps.txt"
[ -z "${CI:-}" ] || grep -q "^Orlok	" "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find itself"; }
# The icon Finder shows for the app.
osascript -l JavaScript - "$(dirname "$bin")/../.." "$out/icon.png" > /dev/null <<'END' || fail "the app has no icon to read"
ObjC.import("AppKit")
function run(argv) {
    const path = $(argv[0]).stringByStandardizingPath
    const image = $.NSWorkspace.sharedWorkspace.iconForFile(path)
    const bitmap = $.NSBitmapImageRep.imageRepWithData(image.TIFFRepresentation)
    if (!bitmap.representationUsingTypeProperties($.NSBitmapImageFileTypePNG, $()).writeToFileAtomically($(argv[1]), true)) throw "not written"
}
END
for app_name in Safari Finder Calculator "System Settings"; do
    grep -q "^$app_name	" "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find $app_name"; }
done
open
press 'keystroke "calcu"'
shot 6-apps
press 'key code 36'
ended "Opening an app"
n=0; until pgrep -x Calculator >/dev/null; do n=$((n + 1)); [ $n -lt 50 ] || fail "Calculator did not open"; sleep 0.1; done
shot 7-opened
pkill -x Calculator

# Icons that this Mac draws, our own among them.
open
press 'keystroke "or"'
shot 8-icon
press 'key code 53'; press 'key code 53'
ended Escape
echo "drove the real window: opens, searches, opens a menu, runs a row, finds and opens an app, closes on Escape"
