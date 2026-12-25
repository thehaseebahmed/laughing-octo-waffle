#!/bin/sh
# Runs the real program on a Mac, takes pictures of it and drives it with System Events.
# usage: macos.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
fail() { echo "FAILED: $*"; cat "$out/log.txt"; kill $app 2>/dev/null; exit 1; }
"$bin" > "$out/log.txt" 2>&1 & app=$!
sleep 3
kill -0 $app 2>/dev/null || fail "it did not stay open"
screencapture -x "$out/open.png" || echo "this Mac allows no screen capture"
# The panel's square corner looks like the desktop beside it, so the corner is round.
if [ -f "$out/open.png" ]; then
    eval "$(python3 "$(dirname "$0")/panel_corner.py" "$out/open.png")"
    [ "$inside" = "$outside" ] || fail "something fills the panel's corner ($inside, desktop $outside)"
fi
perl -e 'alarm 10; exec @ARGV' osascript -e 'tell application "System Events" to key code 53' || fail "this Mac allows no key events"
n=0; while kill -0 $app 2>/dev/null; do n=$((n + 1)); [ $n -lt 30 ] || fail "Escape did not close it"; sleep 0.1; done
code=0; wait $app || code=$?
[ $code = 0 ] || fail "it ended with code $code"
echo "drove the real window: opens, closes on Escape"
