#!/bin/sh
# Runs the real program on a Mac, takes pictures of it and drives it with System Events.
# usage: macos.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
# A home of its own, so nothing of the person's is touched.
home="$out/home"; rm -rf "$home"; mkdir -p "$home/Applications"
fail() { echo "FAILED: $*"; cat "$out/log.txt"; kill $app 2>/dev/null; exit 1; }
# open ARGS...: starts the program. Its panel takes a moment to appear and to get the keyboard.
open() { HOME="$home" "$bin" "$@" > "$out/log.txt" 2>&1 & app=$!; sleep 3; kill -0 $app 2>/dev/null || fail "it did not stay open"; }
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
# Ourselves, as if installed.
cp -R "$(dirname "$bin")/../.." "$home/Applications/Orlok.app"
HOME="$home" "$bin" apps > "$out/apps.txt"
grep -q "^Orlok	" "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find itself"; }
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
grep -q "^Displays	x-apple.systempreferences:" "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find the Displays settings page"; }

# From here on it is the resident copy, with a folder of its own to be found in.
TMPDIR="$out/run/"; export TMPDIR; rm -rf "$TMPDIR"; mkdir -m 700 "$TMPDIR"
cat > "$out/see.js" <<'END'
// Whether the launcher's panel is on the screen, and which app has the keyboard.
ObjC.import("AppKit"); ObjC.import("CoreGraphics")
function run(argv) {
    const seen = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(1, 0)))
    const ours = seen.filter(w => w.kCGWindowOwnerPID == argv[0] && w.kCGWindowBounds.Width == 750)
    const front = $.NSWorkspace.sharedWorkspace.frontmostApplication
    return (ours.length ? "shown " : "hidden ") + ObjC.unwrap(front.localizedName)
}
END
see() { osascript -l JavaScript "$out/see.js" $app; }
# sees WANTED WHAT: waits until that is what there is to see.
sees() { n=0; until see | grep -qx "$1"; do n=$((n + 1)); [ $n -lt 20 ] || { see; shot failed; fail "$2"; }; sleep 0.1; done; }
wait_for() { why=$1; shift; n=0; until "$@"; do n=$((n + 1)); [ $n -lt 80 ] || fail "$why"; sleep 0.1; done; }
summon() { press 'key code 49 using option down'; }

# Give another app the keyboard, to see that it gets it back.
osascript -e 'tell application "Finder" to activate'; sleep 1
HOME="$home" "$bin" start > "$out/log.txt" 2>&1 & app=$!
n=0; until grep -q "ready, press option+space" "$out/log.txt"; do n=$((n + 1)); [ $n -lt 50 ] || fail "it did not get ready"; sleep 0.1; done
sees "hidden Finder" "start showed the panel, or took the keyboard"
for i in 1 2 3 4; do
    summon; sees "shown Orlok" "the shortcut did not open it, time $i"
    [ $i -lt 4 ] || break
    press "keystroke \"x$i\""
    summon; sees "hidden Finder" "the shortcut did not hide it and give the keyboard back, time $i"
done
shot 9-summoned
press 'keystroke "or"'
shot 8-icon
press 'key code 53'; press 'key code 53'
sees "hidden Finder" "Escape did not hide it and give the keyboard back"

# Another copy hands over what it was asked and ends.
HOME="$home" "$bin" toggle || fail "toggle found no running copy"
sees "shown Orlok" "toggle did not open it"
HOME="$home" "$bin" || fail "a second copy did not hand over"
sleep 0.5; sees "shown Orlok" "opening it again hid it"
HOME="$home" "$bin" toggle; sees "hidden Finder" "toggle did not hide it"

# Open an app from there. It hides, the app gets the keyboard, and it is still ready.
summon; sees "shown Orlok" "the shortcut did not open it before an app"
press 'keystroke "calcu"'
shot 6-apps
press 'key code 36'
sees "hidden Calculator" "Calculator did not open in front"
sleep 2; shot 7-opened
summon; sees "shown Orlok" "the shortcut did not open it over Calculator"
osascript -e 'tell application "Finder" to activate'
sees "hidden Finder" "it did not hide when another app took the keyboard"
pkill -x Calculator || true

# System settings pages: type display, take a picture, press Return, and check System Settings is in front.
summon; sees "shown Orlok" "the shortcut did not open it before settings page"
press 'keystroke "display"'; sleep 0.5
shot 70-settings-page
press 'key code 36'
n=0; until see | grep -qx "hidden System Settings"; do n=$((n + 1)); [ $n -lt 120 ] || { see; shot failed; fail "System Settings did not open in front"; }; sleep 0.1; done
sleep 1; shot 71-settings-opened
osascript -e 'tell application "System Settings" to quit' >/dev/null 2>&1 || pkill -x "System Settings" || true
sleep 0.5
osascript -e 'tell application "Finder" to activate'
sees "hidden Finder" "Finder did not return to the front"

# The item in the menu bar: its menu opens the launcher.
sees "hidden Finder" "it did not stay hidden"
tray() { perl -e 'alarm 15; exec @ARGV' osascript -e "tell application \"System Events\" to tell (first process whose unix id is $app) to $1"; }
tray 'get {name, description} of every menu bar item of every menu bar' > "$out/menu-bar.txt" 2>&1 || true
cat "$out/menu-bar.txt"
shot 11-tray
bar=2; tray 'get menu bar 2' >/dev/null 2>&1 || bar=1
(tray "click menu bar item 1 of menu bar $bar" >/dev/null 2>&1 || true) & clicking=$!
sleep 2; shot 12-tray-menu
press 'key code 125'; press 'key code 36'
wait $clicking
sees "shown Orlok" "Open in the menu bar did not open it"
press 'key code 53'
sees "hidden Finder" "Escape did not hide it after the menu bar"

HOME="$home" "$bin" quit || fail "quit found no running copy"
ended quit

# It remembers a favorite after a restart.
rates="file://$(cd "$(dirname "$0")" && pwd)/rates.json"
remember() { HOME="$home" "$bin" start --rates "$rates" > "$out/log.txt" 2>&1 & app=$!; n=0; until grep -q "ready, press" "$out/log.txt"; do n=$((n + 1)); [ $n -lt 50 ] || fail "it did not get ready again"; sleep 0.1; done; }
remember
summon; sees "shown Orlok" "the shortcut did not open it to pick a favorite"
press 'keystroke "calcu"'; press 'keystroke "f" using {command down, shift down}'; press 'key code 53'; press 'key code 53'
sees "hidden Finder" "Escape did not hide it after a favorite"
HOME="$home" "$bin" quit; ended quit
grep -q 'Calculator.app' "$out/home/Library/Application Support/Orlok/memory.json" || fail "the favorite was not written down"
remember
summon; sees "shown Orlok" "the shortcut did not open it after a restart"
shot 13-remembered
press 'keystroke "1" using command down'
sees "hidden Calculator" "the digit did not open the favorite after a restart"
pkill -x Calculator || true
# A calculation: its answer goes to the clipboard.
sleep 0.5; summon; sees "shown Orlok" "the shortcut did not open it to calculate"
press 'keystroke "(1249 - 20%) * 3"'
shot 14-calculator
press 'key code 36 using command down'; press 'keystroke " / 2"'; press 'key code 36'
sleep 0.5
[ "$(pbpaste)" = 1498.8 ] || fail "the clipboard has '$(pbpaste)' and not the answer"
summon; sees "shown Orlok" "the shortcut did not open it to convert"
press 'keystroke "6 ft 2 in to cm"'
shot 15-units
press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = "187.96 cm" ] || fail "the clipboard has '$(pbpaste)' and not the length"
summon; sees "shown Orlok" "the shortcut did not open it for a date"
press 'keystroke "today + 3 weeks"'
shot 16-date
press 'key code 36'; sleep 0.5
want=$(LC_ALL=C date -v+3w '+%-d %B, %Y'); [ "$(date -v+3w +%Y)" != "$(date +%Y)" ] || want=${want%,*}
[ "$(pbpaste)" = "$want" ] || fail "the clipboard has '$(pbpaste)' and not $want"
summon; sees "shown Orlok" "the shortcut did not open it for a place"
press 'keystroke "5pm london in tokyo"'
shot 17-world
press 'key code 36'; sleep 0.5
want=$(TZ=Asia/Tokyo date -r "$(TZ=Europe/London date -j -f %H:%M:%S 17:00:00 +%s)" +%-I:%M)
[ "$(pbpaste)" = "$want AM" ] || [ "$(pbpaste)" = "0$want" ] || fail "the clipboard has '$(pbpaste)' and not $want"
summon; sees "shown Orlok" "the shortcut did not open it for money"
press 'keystroke "20 eur to pounds"'; sleep 1
shot 18-money
press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = "18.75 GBP" ] || fail "the clipboard has '$(pbpaste)' and not the pounds"
[ -s "$out/home/Library/Caches/Orlok/rates.json" ] || fail "the rates were not kept"
summon; sees "shown Orlok" "the shortcut did not open it for a loan"
# In parts: Blood's window keeps 16 letters while it draws, and a script that types faster than a person loses the rest.
for part in "monthly payment on " "200000 over 30 " "years at 4%"; do press "keystroke \"$part\""; done; sleep 0.3
shot 19-loan
press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = "954.8305909" ] || fail "the clipboard has '$(pbpaste)' and not the payment"
# A colour that is typed: a card with its swatch, and its actions copy it in another notation.
summon; sees "shown Orlok" "the shortcut did not open it for a colour"
press 'keystroke "#FF5733"'; sleep 0.3
shot 46-colour
press 'keystroke "k" using command down'; press 'keystroke "hsl"'; press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = "hsl(10.6deg, 100%, 60%)" ] || fail "the clipboard has '$(pbpaste)' and not the colour as hsl()"
# The history of answers is a screen of its own, with a way back.
history() { summon; sees "shown Orlok" "it did not open for the history"; for part in "calculator h" istory; do press "keystroke \"$part\""; done; press 'key code 36'; sleep 0.5; sees "shown Orlok" "the history did not open inside the launcher"; }
summon; sees "shown Orlok" "it did not open for a sum"
press 'keystroke "6 * 7"'; press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = 42 ] || fail "the clipboard has '$(pbpaste)' and not 42"
shot 29-notice
see | grep -q "Orlok$" && { see; fail "the notice took the keyboard"; }
history; shot 26-history
press 'key code 125'; press 'key code 36'; sleep 0.5
[ "$(pbpaste)" = "954.8305909" ] || fail "the clipboard has '$(pbpaste)' and not the earlier answer"
history; press 'keystroke "zzzz"'; shot 27-history-nothing
press 'key code 53'; sees "shown Orlok" "Escape hid the history instead of clearing its search"
press 'key code 53'; sees "shown Orlok" "Escape hid the history instead of going back"
shot 28-history-back
# The launcher still has its own search, which goes first.
press 'key code 53'; sees "shown Orlok" "going back lost what was typed in the launcher"
press 'key code 53'; sleep 0.5; see | grep -q "^hidden" || { see; fail "Escape did not hide the launcher after the history"; }
# Deleting everything asks first, and Return is a no.
memory="$home/Library/Application Support/Orlok/memory.json"
history; press 'keystroke "x" using {control down, shift down}'; shot 30-question
grep -q '"question":"6' "$memory" || { cat "$memory"; fail "the history is not in its file"; }
press 'key code 36'; sleep 0.4
grep -q '"question":"6' "$memory" || fail "Return deleted the history without a yes"
press 'keystroke "x" using {control down, shift down}'; press 'key code 48'; press 'key code 36'; sleep 0.4
grep -q '"question":"6' "$memory" && fail "the history is still there after a yes"
shot 31-history-deleted
press 'key code 53'; press 'key code 53'; press 'key code 53'; sleep 0.5; see | grep -q "^hidden" || { see; fail "it did not hide after deleting the history"; }
# The settings file: written at the first start, and followed from then on while the program runs.
set="$home/.config/orlok/settings.json"
grep -q '"launcherShortcut": "option+space"' "$set" || { cat "$set"; fail "the first start did not write the settings down"; }
# edit PYTHON: changes the settings the way an editor saves them, with a new file in the old one's place.
edit() { python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); exec(sys.argv[2]); json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set" "$1"; }
said() { n=0; until grep -q "$1" "$out/log.txt"; do n=$((n + 1)); [ $n -lt 50 ] || { cat "$set"; fail "$2"; }; sleep 0.1; done; }
edit 's["general"]["launcherShortcut"] = "ctrl+option+k"; s["general"]["showInTray"] = False; s["appearance"]["theme"] = "light"; s["applications"]["apps"]["/System/Applications/Calculator.app"] = {"alias": "zz"}'
said "ready, press ctrl+option+k" "it did not notice the new shortcut"
login="$home/Library/LaunchAgents/dev.orlok.login.plist"; [ ! -e "$login" ] || fail "it starts at login although nobody asked for that"
edit 's["general"]["launchAtLogin"] = True'; n=0; until [ -e "$login" ]; do n=$((n + 1)); [ $n -lt 50 ] || fail "it was not set to start at login"; sleep 0.1; done
plutil -lint -s "$login" && grep -q "<string>$bin</string><string>start</string>" "$login" || { cat "$login"; fail "the Mac would start something else"; }
edit 's["general"]["launchAtLogin"] = False'; n=0; while [ -e "$login" ]; do n=$((n + 1)); [ $n -lt 50 ] || fail "it still starts at login"; sleep 0.1; done
sleep 0.5; tray 'get menu bar 2' >/dev/null 2>&1 && fail "the icon stayed in the menu bar"
summon; sleep 0.5; see | grep -q "^hidden" || { see; fail "the old shortcut still opens it"; }
again() { press 'key code 40 using {control down, option down}'; sees "shown Orlok" "$1"; }
again "the new shortcut did not open it"
press 'keystroke "zz"'
shot 20-alias
press 'key code 36'; sees "hidden Calculator" "the alias did not open its app"
pkill -x Calculator || true
# Each style, light and dark, over whatever is behind it.
for style in glass fluent material; do
    for theme in dark light; do
        edit "s['appearance']['style'] = '$style'; s['appearance']['theme'] = '$theme'"; sleep 0.7
        again "it did not open in the style $style"; sleep 0.5; shot "44-$style-$theme"
        press 'key code 53'; sleep 0.5
    done
done
edit 's["appearance"]["style"] = "orlok"'; sleep 0.5; again "it did not open in its own style again"; shot 45-orlok-again; press 'key code 53'; sleep 0.5
# A mistake is said, and costs nothing. An editor that writes in place is noticed as well.
python3 -c 'import sys; f = sys.argv[1]; t = open(f).read().replace("\"light\"", "\"blue\"").replace("\"showInTray\": false", "\"showInTray\": true"); open(f, "w").write(t)' "$set"
said "“appearance.theme” has a value" "it did not say what is wrong in the file"
sleep 0.5; tray 'get menu bar 2' >/dev/null 2>&1 || fail "the icon did not come back to the menu bar"
again "it did not open after a mistake in the file"
shot 21-bad-settings
# The settings window: the same things, with the mouse.
cat > "$out/click.js" <<'END'
// Clicks at a place in the settings window, counted from its top left corner: it draws under its title bar.
ObjC.import("CoreGraphics")
function run(argv) {
    const seen = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(1, 0)))
    const w = seen.find(w => w.kCGWindowOwnerPID == argv[0] && w.kCGWindowBounds.Width == 900)
    if (!w) throw "no settings window"
    const at = { x: w.kCGWindowBounds.X + Number(argv[1]), y: w.kCGWindowBounds.Y + Number(argv[2]) }
    for (const kind of [5, 1, 2]) { $.CGEventPost(0, $.CGEventCreateMouseEvent(null, kind, at, 0)); delay(0.1) }
}
END
click() { osascript -l JavaScript "$out/click.js" $app "$1" "$2" || { shot failed; fail "there is no settings window to click in"; }; sleep 0.4; }
press 'keystroke "," using command down'; sleep 1.5
see | grep -qx "hidden Orlok" || { see; shot failed; fail "the settings window did not open in front"; }
shot 22-settings-general
click 800 97; shot 23-settings-recording
press 'key code 38 using {control down, option down}'
said "ready, press ctrl+option+j" "the recorded shortcut does not work"
click 857 444
wait_for "the theme picked in the window is not in the file" grep -q '"theme": "dark"' "$set"
click 60 188; click 480 155; press 'keystroke "calcu"'; sleep 0.5; shot 24-settings-search
click 740 195; press 'keystroke "a" using command down'; press 'keystroke "qq"'; press 'key code 36'
wait_for "the name given in the window is not in the file" grep -q '"alias": "qq"' "$set"
# A row's own keys are recorded beside its other name. The launcher's own are refused, with a way to move them.
click 600 195; press 'key code 38 using {control down, shift down}'
wait_for "the row's own shortcut is not in the file" grep -q '"shortcut": "ctrl+shift+j"' "$set"
click 600 195; press 'key code 38 using {control down, option down}'; sleep 0.4; shot 50-row-shortcut-conflict
grep -q '"shortcut": "ctrl+option+j"' "$set" && fail "a row took the launcher's own keys without asking"
press 'key code 53'
press 'key code 53'; press 'key code 53'; sleep 0.5
see | grep -q "^hidden Orlok" && { shot failed; fail "Escape did not close the settings window and give the keyboard back"; }
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "the recorded shortcut did not open it"
press 'keystroke "qq"'; press 'key code 36'; sees "hidden Calculator" "the name given in the window did not open its app"
pkill -x Calculator || true
# The row's own keys open the app from anywhere, and the launcher stays hidden.
sleep 1; press 'key code 38 using {control down, shift down}'; sees "hidden Calculator" "the app's own shortcut did not open it"
pkill -x Calculator || true
# A screen's shortcut opens it, and pressed again it closes it.
edit 's["commands"]["builtIn"]["orlok.calculator-history"] = {"shortcut": "ctrl+shift+u"}'
sleep 1; press 'key code 32 using {control down, shift down}'; sees "shown Orlok" "a screen's shortcut did not open it"
shot 51-row-shortcut-screen
press 'key code 32 using {control down, shift down}'; sleep 0.5; see | grep -q "^hidden" || { see; fail "pressed again, a screen's shortcut did not close it"; }
# The settings file opens in whatever this Mac has for such files.
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the settings file"
press 'keystroke "settings file"'; press 'key code 36'; sleep 4
see | grep -q "^hidden" || fail "opening the settings file did not hide it"
see; shot 25-settings-file
# Pasting into another app. This needs a permission, which a Mac may not have given.
: > "$out/paper.txt"; /usr/bin/open -a TextEdit "$out/paper.txt"; sees "hidden TextEdit" "TextEdit did not open"; sleep 1
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open over TextEdit"
press 'keystroke "6 * 8"'; press 'key code 36 using option down'; sleep 1.5; shot 32-pasted
got=$(osascript -e 'tell application "System Events" to get value of text area 1 of scroll area 1 of window 1 of process "TextEdit"' 2>&1) || true
if [ "$got" = 48 ]; then echo "pasted into TextEdit"
else
    [ "$(pbpaste)" = 48 ] || fail "nothing was pasted ('$got'), and the clipboard has '$(pbpaste)' and not 48"
    echo "NOT CHECKED: this Mac does not let Orlok paste, so TextEdit has '$got'. The answer is on the clipboard"
fi
# The clipboard history: what other programs copied, newest first, and never a secret.
clips="$home/Library/Application Support/Orlok/clipboard.jsonl"
kept() { n=0; until grep -q "$1" "$clips"; do n=$((n + 1)); [ $n -lt 40 ] || { cat "$clips"; fail "“$1” is not in the clipboard history"; }; sleep 0.1; done; }
kept '"text":"48"'
[ "$(stat -f %Lp "$clips")" = 600 ] || fail "others can read what was copied"
printf 'first from outside' | pbcopy; kept 'first from outside'
printf 'https://example.com/second' | pbcopy; kept 'com/second'
osascript -l JavaScript -e 'ObjC.import("AppKit"); const b = $.NSPasteboard.generalPasteboard; b.clearContents; b.setStringForType("hunter2", $.NSPasteboardTypeString); b.setStringForType("", "org.nspasteboard.ConcealedType")' > /dev/null
[ "$(pbpaste)" = hunter2 ] || fail "nothing was copied as a password manager does it"
sleep 1.2; grep -q hunter2 "$clips" && fail "a password was kept"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the clipboard history"
press 'keystroke "clipboard histo"'; press 'key code 36'; sleep 0.5; shot 33-clipboard
# Control and N moves down as the down arrow does.
press 'key code 45 using control down'; press 'key code 36'; sleep 1.5; shot 34-clipboard-pasted
if [ "$got" = 48 ]; then
    got=$(osascript -e 'tell application "System Events" to get value of text area 1 of scroll area 1 of window 1 of process "TextEdit"' 2>&1) || true
    [ "$got" = "48first from outside" ] || fail "TextEdit has '$got' and not the second newest copy too"
fi
# Tab opens it too, with what is typed. A pin outlives the program.
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open again"
press 'keystroke "second"'; press 'key code 48'; press 'keystroke "." using command down'; sleep 0.5; shot 35-clipboard-pin
grep 'com/second' "$clips" | tail -1 | grep -q '"pinned":0' && fail "it was not pinned"
press 'key code 53'; press 'key code 53'; press 'key code 53'; press 'key code 53'; sleep 0.5
# Emoji: found by name and pasted, then first of those that are used often, and pinned also after a restart.
emoji() { press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the emoji"; press 'keystroke "search emoji"'; press 'key code 36'; sleep 0.8; }
# arrived WORDS: what TextEdit has at its end now, or the clipboard where this Mac lets nobody paste.
arrived() {
    sleep 1.5
    if [ "${got#48}" = "$got" ]; then [ "$(LC_ALL=en_US.UTF-8 pbpaste)" = 🚀 ] || fail "the clipboard has '$(pbpaste)' and not a rocket"; return; fi
    got=$(osascript -e 'tell application "System Events" to get value of text area 1 of scroll area 1 of window 1 of process "TextEdit"' 2>&1) || true
    [ "$got" = "48first from outside$1" ] || fail "TextEdit has '$got' and not '$1' at its end"
}
emoji; shot 60-emoji
press 'keystroke "rocket"'; sleep 0.5; shot 61-emoji-search
press 'key code 36'; arrived 🚀
emoji; shot 62-emoji-used
press 'keystroke "." using command down'; sleep 0.5
grep -q '"emoji_pins":\["🚀"\]' "$memory" || { cat "$memory"; fail "the rocket was not used or not pinned"; }
press 'key code 53'; press 'key code 53'; press 'key code 53'; sees "hidden TextEdit" "it did not hide after the emoji"
HOME="$home" "$bin" quit; ended quit
open; press 'key code 53'; sees "hidden TextEdit" "it did not hide after a restart"
emoji; shot 63-emoji-pinned
press 'key code 36'; arrived 🚀🚀
grep -q '"emoji_pins":\["🚀"\]' "$memory" || { cat "$memory"; fail "the pin is gone after a restart"; }
pkill -x TextEdit || true
# A picture: kept with a small copy, and put back on the clipboard byte for byte.
python3 - "$out/copied.png" <<'END'
import struct, sys, zlib
w, h = 900, 500
rows = b"".join(b"\0" + bytes(v for x in range(w) for v in (59 + (232 - 59) * x // w, 111 + (116 - 111) * x // w, 224 - (224 - 59) * x // w)) for _ in range(h))
chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
END
osascript -e "set the clipboard to (read (POSIX file \"$out/copied.png\") as «class PNGf»)"
# Another copy of the program makes it small, which takes longer than a text. What is in the folder says how far it got.
n=0; until grep -q '"picture":"[0-9a-f]' "$clips"; do n=$((n + 1)); [ $n -lt 150 ] || { ls -la "$(dirname "$clips")/clips" 2>&1; tail -3 "$clips"; fail "a copied picture was not kept"; }; sleep 0.1; done
pictures="$home/Library/Application Support/Orlok/clips"
wait_for "the picture has no small copy" sh -c "ls '$pictures'/*-small.png > /dev/null 2>&1"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the picture"
press 'key code 48'; sleep 0.6; shot 47-clipboard-image
press 'key code 36 using command down'; sleep 0.8
osascript -e "set f to open for access POSIX file \"$out/pasted.png\" with write permission" -e 'write (the clipboard as «class PNGf») to f' -e 'close access f'
cmp -s "$out/copied.png" "$out/pasted.png" || fail "the clipboard does not have the picture that was copied"
# A file, as the Finder copies it: kept by its path, put back as a file, and when it is gone that is said.
mkdir -p "$home/Documents"; printf 'quarterly\n' > "$home/Documents/Quarterly Report.txt"
# A file goes on the clipboard as the Finder's Copy puts it there: its file URL, written at once. AppleScript's own
# "set the clipboard to (POSIX file ...)" only promises the URL, and the promise goes with osascript when it quits, so
# the clipboard was empty again unless the launcher happened to look in that moment.
copy_file() { osascript -l JavaScript - "$1" > /dev/null <<'END' || echo "osascript could not set the clipboard"
ObjC.import("AppKit")
function run(argv) {
  const board = $.NSPasteboard.generalPasteboard
  board.clearContents
  if (!board.writeObjects($([$.NSURL.fileURLWithPath(argv[0])]))) throw new Error("the clipboard did not take the file")
}
END
}
copied_file() { osascript -l JavaScript -e 'ObjC.import("AppKit"); const u = $.NSPasteboard.generalPasteboard.readObjectsForClassesOptions($([$.NSURL]), $({})); u.count ? ObjC.unwrap(u.objectAtIndex(0).path) : ""'; }
# The picture's own step put things on the clipboard a moment ago, so this waits until the watcher has looked once more.
sleep 1; copy_file "$home/Documents/Quarterly Report.txt"
[ "$(copied_file)" = "$home/Documents/Quarterly Report.txt" ] || fail "the copied file did not stay on the clipboard: '$(copied_file)'"
# What the clipboard holds says why, when the file is not kept.
n=0; until grep -q 'Quarterly Report.txt' "$clips"; do n=$((n + 1)); [ $n -lt 80 ] || { echo "the clipboard holds: $(osascript -e 'clipboard info' 2>&1)"; tail -2 "$clips"; fail "the copied file is not in the clipboard history"; }; sleep 0.1; done
grep -q quarterly "$clips" && fail "what is in a copied file was kept"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the file"
press 'key code 48'; sleep 0.5; shot 48-clipboard-file
press 'key code 36 using command down'; sleep 0.8
[ "$(copied_file)" = "$home/Documents/Quarterly Report.txt" ] || fail "the clipboard has '$(copied_file)' and not the file"
rm "$home/Documents/Quarterly Report.txt"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the file that is gone"
press 'key code 48'; sleep 0.3; press 'key code 36 using command down'; sleep 0.4; shot 49-file-gone
# Files: Return switches the search on, the list is made, and what it finds opens or goes to the trash.
finder() { press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the files"; press 'keystroke "search files"'; press 'key code 36'; }
mkdir -p "$home/Documents/letters"; for i in 1 2 3 4 5 6 7 8 9; do echo "$i" > "$home/Documents/letters/letter $i.txt"; done
echo quarterly > "$home/Documents/Quarterly Report.txt"
python3 -c 'import struct, sys, zlib
w, h = 640, 360
rows = b"".join(b"\0" + bytes(v for x in range(w) for v in (40 + x * 200 // w, 90 + y * 120 // h, 200, 255)) for y in range(h))
chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))' "$home/Documents/Holiday Photo.png"
index="$home/Library/Caches/Orlok/files.index"; [ ! -e "$index" ] || fail "it made a list although the search is off"
finder; shot 36-files-off; press 'key code 36'; wait_for "Return did not switch the search on" [ -e "$index" ]
[ "$(stat -f %Lp "$index")" = 600 ] || fail "others can read the list of files"
press 'keystroke "quarterly"'; sleep 0.7; shot 37-files
[ "$(HOME="$home" "$bin" files quarterly)" = "$home/Documents/Quarterly Report.txt" ] || { HOME="$home" "$bin" files quarterly; fail "it found something else"; }
press 'key code 36'; wait_for "the file did not open" pgrep -qx TextEdit; sleep 1.5; shot 38-file-opened; pkill -x TextEdit || true
finder; press 'keystroke "letter 7"'; press 'keystroke "x" using control down'; shot 39-files-trash
[ -e "$home/Documents/letters/letter 7.txt" ] || fail "it went to the trash without a yes"
press 'key code 48'; press 'key code 36'; wait_for "it did not go to the trash" [ ! -e "$home/Documents/letters/letter 7.txt" ]
for i in 1 2 3 4; do press 'key code 53'; done; sleep 0.5
# A picture file shows itself in the preview, and the small copy goes when the screen closes.
previews="$home/Library/Caches/Orlok/previews"
finder; press 'keystroke "holiday"'
wait_for "the picture file has no preview" sh -c "ls '$previews'/preview-*.png > /dev/null 2>&1"
sleep 0.5; shot 53-file-preview
for i in 1 2 3 4; do press 'key code 53'; done
wait_for "the preview stayed after the screen closed" sh -c "! ls '$previews'/preview-*.png > /dev/null 2>&1"
# A file is copied as itself, and with that setting on the launcher finds files too.
finder; press 'keystroke "quarterly"'; sleep 0.7; press 'keystroke "c" using command down'; sleep 0.8
[ "$(copied_file)" = "$home/Documents/Quarterly Report.txt" ] || fail "the clipboard has '$(copied_file)' and not the file"
edit 's["fileSearch"]["showInLauncher"] = True'; sleep 1
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for files in the launcher"
press 'keystroke "quarterly"'; sleep 0.7; shot 52-launcher-files
press 'key code 36'; wait_for "a file in the launcher did not open" pgrep -qx TextEdit; pkill -x TextEdit || true
# An app that runs: its actions quit it.
sleep 1; /usr/bin/open -a TextEdit; wait_for "TextEdit did not open" pgrep -qx TextEdit; sleep 1.5
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open to quit an app"
press 'keystroke "textedit"'; sleep 0.5; press 'keystroke "k" using command down'; sleep 0.4; shot 54-app-actions
press 'key code 53'; press 'key code 12 using {control down, shift down}'
wait_for "Quit did not end TextEdit" sh -c '! pgrep -qx TextEdit'
# Quicklinks: a folder by name, and what is typed goes to a web search.
links="$home/Library/Application Support/Orlok/quicklinks.json"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the quicklinks"
press 'keystroke "new quicklink"'; press 'key code 36'; press 'keystroke "~/Documents"'; press 'key code 48'; press 'keystroke "My Papers"'; shot 40-quicklink-form
press 'key code 36'; wait_for "the quicklink was not written down" grep -q "My Papers" "$links"
press 'key code 53'; press 'key code 53'; sleep 0.5
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the web search"
press 'keystroke "orlok b"'; shot 41-web-search; press 'key code 36'; wait_for "the web search did not open" pgrep -qx Safari; sleep 3; shot 42-web-search-opened
pkill -x Safari || true
# The volume, and a restart that is only asked about. Nothing here restarts a real computer.
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the volume"
press 'keystroke "volume 25"'; press 'key code 36'; sleep 1; shot 43-volume
got=$(osascript -e 'output volume of (get volume settings)' 2>/dev/null || echo none)
case $got in 2[3-7]) ;; *) echo "NOT CHECKED: this Mac says its volume is '$got'" ;; esac
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the restart"
press 'keystroke "restart"'; press 'key code 36'; shot 44-restart
press 'key code 53'; press 'key code 53'; press 'key code 53'; sleep 0.5
# Switching windows needs Accessibility, which a Mac may not have given. Then the screen says so, and nothing is asked.
edit 's["windows"]["enabled"] = True'; sleep 1
for t in alpha-notes beta-list; do : > "$out/$t.txt"; /usr/bin/open -a TextEdit "$out/$t.txt"; sleep 1; done
sees "hidden TextEdit" "TextEdit did not open for the windows"
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the windows"
press 'keystroke "switch windows"'; press 'key code 36'; sleep 1.5; shot 72-windows
if grep -q "switching windows needs Accessibility" "$out/log.txt"; then
    echo "NOT CHECKED: this Mac does not let Orlok use Accessibility, so the screen of windows asks for it"
    press 'key code 53'; press 'key code 53'
else
    press 'keystroke "alpha"'; press 'key code 36'; sleep 1
    front=$(osascript -e 'tell application "System Events" to get name of window 1 of process "TextEdit"' 2>&1) || true
    case $front in alpha-notes*) echo "switched to the window that was found" ;; *) fail "Return did not switch to alpha-notes, TextEdit's front window is '$front'" ;; esac
    # Moving windows: Left Half puts TextEdit's window on the left of what the menu bar and the Dock leave free, Right
    # Half on the right, and Restore back where it began, each read from System Events.
    edit 's.setdefault("windowManagement", {})["enabled"] = True'; sleep 1
    placed() { osascript -e 'tell application "System Events" to tell window 1 of process "TextEdit" to get (position & size)' | tr -d ','; }
    free=$(osascript -l JavaScript -e 'ObjC.import("AppKit"); var s = $.NSScreen.screens.objectAtIndex(0), f = s.frame, v = s.visibleFrame; [v.origin.x, f.size.height - v.origin.y - v.size.height, v.size.width, v.size.height].join(" ")')
    near() { python3 -c 'import sys; a, b = sys.argv[1].split(), sys.argv[2].split(); sys.exit(0 if len(a) == len(b) == 4 and all(abs(float(x) - float(y)) <= 1 for x, y in zip(a, b)) else 1)' "$1" "$2"; }
    move() { press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open to move a window"; press "keystroke \"$1\""; press 'key code 36'; sleep 1.2; }
    began=$(placed)
    set -- $free; mid=$(python3 -c "import math; print(math.floor($1 + $3 / 2 + 0.5))")
    move "left half"; shot 73-left-half
    near "$(placed)" "$1 $2 $((mid - $1)) $4" || fail "Left Half put the window at $(placed), not $1 $2 $((mid - $1)) $4"
    move "right half"
    near "$(placed)" "$mid $2 $(($1 + $3 - mid)) $4" || fail "Right Half put the window at $(placed), not $mid $2 $(($1 + $3 - mid)) $4"
    shot 74-right-half
    move "restore"
    near "$(placed)" "$began" || fail "Restore put the window at $(placed), not back at $began"
    shot 75-restored
    echo "moved TextEdit's window to the left half, the right half and back"
fi
# Menu items: TextEdit's menus, read through Accessibility. Return on File > New opens one more window. Without
# Accessibility the screen asks for it, and that is all there is to check.
osascript -e 'tell application "TextEdit" to activate'; sees "hidden TextEdit" "TextEdit did not come in front for its menus"
windows_before=$(osascript -e 'tell application "System Events" to count windows of process "TextEdit"' 2>&1) || true
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open over TextEdit for its menus"
press 'keystroke "search menu bar items"'; press 'key code 36'; sleep 2; shot 91-menu-items
if grep -q "searching menus needs Accessibility" "$out/log.txt"; then
    echo "NOT CHECKED: this Mac does not let Orlok use Accessibility, so the screen of menu items asks for it"
    press 'key code 53'; press 'key code 53'
else
    press 'keystroke "new"'; sleep 0.5; shot 92-menu-items-search; press 'key code 36'; sleep 1.5
    windows_after=$(osascript -e 'tell application "System Events" to count windows of process "TextEdit"' 2>&1) || true
    [ "$windows_after" -gt "$windows_before" ] 2>/dev/null || { shot failed; fail "File > New did not open a window: TextEdit had $windows_before and has $windows_after"; }
    echo "pressed File > New in TextEdit's menus"
fi
pkill -x TextEdit || true
# The dictionary: Define Word, then a word. Return copies the page that the command line prints too. A Mac with no
# dictionary turned on says so on the screen, and that is all there is to check.
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for the dictionary"
press 'keystroke "define word"'; press 'key code 36'; sleep 0.5; press 'keystroke "window"'; sleep 2; shot 90-dictionary
if page=$(HOME="$home" "$bin" define window 2>&1); then
    press 'key code 36'; sleep 0.8
    [ "$(pbpaste)" = "$page" ] || fail "the clipboard has '$(pbpaste)' and not the page for window"
    echo "copied the page for window"
else
    echo "NOT CHECKED: this Mac's dictionaries do not know window: $page"
    press 'key code 53'; press 'key code 53'; press 'key code 53'
fi
HOME="$home" "$bin" quit; ended quit
# Uninstalling: a made-up app in the home of its own, with a cache, its settings and a folder named after it. The list
# finds all four, and after the question they are in the trash and gone from where they were.
fixture="$home/Applications/Orlok Fixture.app"
mkdir -p "$fixture/Contents/MacOS" "$home/Library/Caches/dev.orlok.fixture" "$home/Library/Application Support/Orlok Fixture" "$home/Library/Preferences"
cat > "$fixture/Contents/Info.plist" <<'END'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>dev.orlok.fixture</string>
<key>CFBundleName</key><string>Orlok Fixture</string>
<key>CFBundleExecutable</key><string>fixture</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
END
printf '#!/bin/sh\n' > "$fixture/Contents/MacOS/fixture"; chmod +x "$fixture/Contents/MacOS/fixture"
echo cache > "$home/Library/Caches/dev.orlok.fixture/cache.db"
echo '<plist/>' > "$home/Library/Preferences/dev.orlok.fixture.plist"
echo data > "$home/Library/Application Support/Orlok Fixture/data.txt"
open
press 'key code 38 using {control down, option down}'; sees "shown Orlok" "it did not open for uninstalling"
press 'keystroke "orlok fixture"'; sleep 0.5; press 'keystroke "k" using command down'; press 'keystroke "uninstall"'; press 'key code 36'; sleep 2; shot 93-uninstall
press 'key code 36'; sleep 0.5; shot 94-uninstall-question
# The question starts on Cancel, since files go. Tab moves to Move to Trash.
press 'key code 48'; press 'key code 36'; sleep 3; shot 95-uninstalled
for left in "$fixture" "$home/Library/Caches/dev.orlok.fixture" "$home/Library/Preferences/dev.orlok.fixture.plist" "$home/Library/Application Support/Orlok Fixture"; do
    [ -e "$left" ] && { shot failed; fail "$left is still there after uninstalling"; }
done
ls "$HOME/.Trash" 2>/dev/null | grep -q "Orlok Fixture" && echo "the made-up app is in the trash" || echo "NOT CHECKED: the made-up app is gone, but this Mac does not let the trash be listed"
echo "uninstalled the made-up app and its three leftovers"
HOME="$home" "$bin" quit; ended quit
# The very first start says welcome, and the launcher comes when that is done.
rm "$set"; open; shot 45-welcome; see | grep -q "^shown" && fail "the launcher is in front of the welcome"
press 'key code 53'; sees "shown Orlok" "the launcher did not come after the welcome"
HOME="$home" "$bin" quit; ended quit
echo "drove the real window: opens, searches, opens a menu, runs a row, comes and goes with the shortcut and other copies, gives the keyboard back, finds and opens apps"
