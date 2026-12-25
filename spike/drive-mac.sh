#!/bin/sh
# Runs the spike's real window on a Mac and drives it with System Events.
set -u
bin=$1; out=$2; mkdir -p "$out"
"$bin" window 20 2> "$out/log.txt" & app=$!
i=0; until grep -q ready "$out/log.txt" || [ $i -ge 100 ]; do sleep 0.1; i=$((i + 1)); done
sleep 1
screencapture -x "$out/1-open.png" || echo "no screen capture"
key() { perl -e 'alarm 5; exec @ARGV' osascript -e "tell application \"System Events\" to key code $1 $2" || echo "no key $1"; sleep 0.5; }
key 125 ""; key 125 ""; key 36 ""
screencapture -x "$out/2-selected.png"
key 53 ""; screencapture -x "$out/3-hidden.png"
key 49 "using {option down, shift down}"; sleep 0.5; screencapture -x "$out/4-summoned.png"
key 126 ""
wait $app; echo "exit $?" >> "$out/log.txt"
cat "$out/log.txt"
