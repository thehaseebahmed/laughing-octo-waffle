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
# Its own settings, so that it leaves the launcher's shortcut alone.
mkdir -p "$out/openbox"; grep -v 'xbel' /etc/xdg/openbox/rc.xml | sed 's/key="A-space"/key="A-F20"/' > "$out/openbox/rc.xml"
openbox --config-file "$out/openbox/rc.xml" >/dev/null 2>&1 & kids="$kids $!"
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
export XDG_DATA_HOME="$out/data" XDG_CACHE_HOME="$out/cache" XDG_CONFIG_HOME="$out/config"
rm -rf "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_CONFIG_HOME"; mkdir -p "$XDG_DATA_HOME/applications" "$XDG_CONFIG_HOME/orlok" "$out/bin"
# As if it had run before, so that the launcher opens and not the welcome.
echo "{}" > "$XDG_CONFIG_HOME/orlok/settings.json"
printf '#!/bin/sh\necho "$@" > "%s"\n' "$out/settings-page.txt" > "$out/bin/gnome-control-center"; chmod +x "$out/bin/gnome-control-center"
# GNOME only for the settings pages: what comes after them has shortcuts of its own, not GNOME's.
plain_path=$PATH plain_desktop=${XDG_CURRENT_DESKTOP-}
export XDG_CURRENT_DESKTOP=GNOME PATH="$out/bin:$PATH"
cat > "$XDG_DATA_HOME/applications/proof.desktop" <<END
[Desktop Entry]
Type=Application
Name=Quite Unlikely Notes
GenericName=Proof Keeper
Exec=sh -c "pwd > '$out/opened.txt'; sleep 1; echo still here >> '$out/opened.txt'"
Path=/usr
END
cat > "$XDG_DATA_HOME/applications/custom-panel.desktop" <<END
[Desktop Entry]
Type=Application
Name=Custom Panel
Categories=Settings;
NoDisplay=true
Exec=sh -c "echo custom-panel > '$out/settings-page.txt'"
END
# Ourselves, as if installed.
cp -r "$(dirname "$bin")/../share/." "$XDG_DATA_HOME/"
desktop-file-validate "$XDG_DATA_HOME/applications/orlok.desktop" || fail "the desktop file has mistakes"
"$bin" apps > "$out/apps.txt"
grep -q '^Orlok.orlok.desktop$' "$out/apps.txt" || fail "it did not find itself"
grep -q '^Quite Unlikely Notes.proof.desktop$' "$out/apps.txt" || fail "it did not find the app"
grep -q '^Displays	setting:gnome:display$' "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find the Displays settings page"; }
grep -q '^Custom Panel	setting:custom-panel.desktop$' "$out/apps.txt" || { cat "$out/apps.txt"; fail "it did not find the custom settings page"; }

# From here on it is the resident copy, with a folder of its own to be found in.
export XDG_RUNTIME_DIR="$out/run"; rm -rf "$XDG_RUNTIME_DIR"; mkdir -m 700 "$XDG_RUNTIME_DIR"
on_screen() { xdotool search --onlyvisible --name '^Orlok$'; }
gone() { ! on_screen; }
front() { [ "$(xdotool getactivewindow getwindowname)" = "$1" ]; }
wall() { xdotool getactivewindow getwindowname | grep -q wall.png; }

# Our own icon, read from where a package puts it. Escape clears the search, then hides, and it stays.
open
xdotool type --delay 30 orlok
shot 8-icon
xdotool key Escape Escape
until_true 30 gone || fail "Escape did not hide it"
until_true 20 wall || fail "focus did not go back to the other window"
kill -0 $app || fail "it did not stay for the shortcut"

# The shortcut opens it empty and ready to type in, and pressed again hides it. Many times over.
for i in 1 2 3 4 5 6; do
    xdotool key alt+space
    until_true 30 on_screen || fail "the shortcut did not open it, time $i"
    until_true 20 front Orlok || fail "it has no keyboard, time $i"
    [ $i -lt 6 ] || break
    xdotool type --delay 30 "x$i"
    xdotool key alt+space
    until_true 30 gone || fail "the shortcut did not hide it, time $i"
    until_true 20 wall || fail "focus did not go back, time $i"
done
shot 9-summoned
# Held down, a key repeats. That must not make it flicker.
xdotool key Escape; until_true 30 gone || fail "Escape did not hide it"
xdotool keydown alt keydown space; sleep 1; xdotool keyup space keyup alt
on_screen >/dev/null || fail "holding the shortcut down hid it again"
until_true 20 front Orlok; sleep 0.3

# Open an app from there. It hides, the app outlives it, and it is still ready.
xdotool type --delay 30 qun
shot 6-apps
xdotool key Return
until_true 30 gone || fail "opening an app did not hide it"
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the app did not open"
grep -qx /usr "$out/opened.txt" || fail "the app did not start in its own folder"

# System settings pages: type display, take a picture, press Return, and check the stand-in was called.
rm -f "$out/settings-page.txt"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 display; sleep 0.4
shot 70-settings-page
xdotool key Return
until_true 30 gone || fail "opening a settings page did not hide it"
until_true 30 grep -qx display "$out/settings-page.txt" || { cat "$out/settings-page.txt" 2>/dev/null; fail "gnome-control-center display was not called"; }
export XDG_CURRENT_DESKTOP="$plain_desktop" PATH="$plain_path"

# Another copy hands over what it was asked and ends.
"$bin" toggle || fail "toggle found no running copy"
until_true 30 on_screen || fail "toggle did not open it"
"$bin" || fail "a second copy did not hand over"
sleep 0.5; on_screen >/dev/null || fail "opening it again hid it"
"$bin" toggle; until_true 30 gone || fail "toggle did not hide it"
[ "$(pgrep -fc "^$bin")" = 1 ] || fail "more than one copy is running"

# A click elsewhere hides it, and the clicked window keeps the keyboard.
"$bin" toggle; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool mousemove 40 700 click 1
until_true 30 gone || fail "a click elsewhere did not hide it"
until_true 20 wall || fail "the clicked window lost the keyboard"

# An app installed meanwhile is there the next time.
sed 's/Quite Unlikely Notes/Brand New Zither/' "$XDG_DATA_HOME/applications/proof.desktop" > "$XDG_DATA_HOME/applications/new.desktop"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.5
xdotool type --delay 30 zither
shot 10-new-app
"$bin" quit || fail "quit found no running copy"
ended 0 quit

# It remembers the favorite, the theme and what was opened, also after a restart.
open
xdotool type --delay 30 zither; xdotool key ctrl+shift+f; sleep 0.2; xdotool key Escape Escape
until_true 30 gone || fail "Escape did not hide it after a favorite"
grep -q '"favorites":\["new.desktop"\]' "$XDG_DATA_HOME/orlok/memory.json" || { cat "$XDG_DATA_HOME/orlok/memory.json"; fail "the favorite was not written down"; }
grep -q '"id":"proof.desktop"' "$XDG_DATA_HOME/orlok/memory.json" || fail "opening an app was not written down"
"$bin" quit; ended 0 quit
rm "$out/opened.txt"
open
shot 13-remembered
xdotool key ctrl+1
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the digit did not open the favorite after a restart"
until_true 30 gone || fail "opening a favorite did not hide it"

# A calculation: its answer goes to the clipboard, for other programs to paste, while it stays hidden.
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 '(1249 - 20%) * 3'
shot 14-calculator
xdotool key ctrl+Return; sleep 0.2; xdotool type --delay 30 ' / 2'; sleep 0.2; xdotool key Return
until_true 30 gone || fail "copying an answer did not hide it"
copied() { [ "$(timeout 2 xclip -o -selection clipboard)" = "$1" ]; }
until_true 10 copied 1498.8 || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the answer"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 '6 ft 2 in to cm'
shot 15-units
xdotool key Return
until_true 30 gone || fail "copying a length did not hide it"
until_true 10 copied "187.96 cm" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the length"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'today + 3 weeks'
shot 16-date
xdotool key Return
until_true 30 gone || fail "copying a date did not hide it"
want=$(LC_ALL=C date -d '+3 weeks' '+%-d %B, %Y'); [ "$(date -d '+3 weeks' +%Y)" != "$(date +%Y)" ] || want=${want%,*}
until_true 10 copied "$want" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not $want"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 '5pm london in tokyo'
shot 17-world
xdotool key Return
until_true 30 gone || fail "copying a time did not hide it"
want=$(TZ=Asia/Tokyo date -d "@$(TZ=Europe/London date -d 17:00 +%s)" +%H:%M)
until_true 10 copied "$want" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not $want"
"$bin" quit; ended 0 quit

# Money, with rates from a server here that takes its time, so nothing depends on somebody else's.
cat > "$out/server.py" <<'END'
import http.server, sys, time
class Slow(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        time.sleep(1.5)
        self.send_response(200); self.end_headers(); self.wfile.write(open(sys.argv[1], "rb").read())
http.server.HTTPServer(("127.0.0.1", 8797), Slow).serve_forever()
END
python3 "$out/server.py" "$(dirname "$0")/rates.json" 2> "$out/asked.txt" & server=$!; kids="$kids $server"
open --rates http://127.0.0.1:8797/
xdotool type --delay 30 '10 kg to lb'; sleep 0.5
grep -q GET "$out/asked.txt" && fail "it asked for rates when nobody mentioned money"
xdotool key ctrl+a; xdotool type --delay 30 '20 eur to pounds'; sleep 0.4
shot 18-fetching
until_true 40 test -s "$XDG_CACHE_HOME/orlok/rates.json" || fail "the rates were not kept"
shot 19-money
xdotool key Return
until_true 30 gone || fail "copying money did not hide it"
until_true 10 copied "18.75 GBP" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the pounds"
"$bin" quit; ended 0 quit
[ "$(grep -c GET "$out/asked.txt")" = 1 ] || fail "it asked for rates $(grep -c GET "$out/asked.txt") times"
kill $server
# The day after, with nobody to ask, it uses the ones it has and says how old they are.
python3 - "$XDG_CACHE_HOME/orlok/rates.json" <<'END'
import json, sys
rates = json.load(open(sys.argv[1])); rates["taken"] -= 90000; json.dump(rates, open(sys.argv[1], "w"))
END
open --rates http://127.0.0.1:8797/
xdotool type --delay 30 '20 eur to pounds'
until_true 40 grep -q '"retry_at":1' "$XDG_CACHE_HOME/orlok/rates.json" || { cat "$XDG_CACHE_HOME/orlok/rates.json"; fail "it did not notice that nobody answers"; }
shot 20-old-rates
"$bin" quit; ended 0 quit
# A question in words.
open
xdotool type --delay 30 'monthly payment on 200000 over 30 years at 4%'; sleep 0.4
shot 21-loan
xdotool key Return
until_true 30 gone || fail "copying the payment did not hide it"
until_true 10 copied "954.8305909" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the payment"
# The history of answers is a screen of its own, with a way back.
summon() { xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3; }
# A colour that is typed: a card with its swatch, and its actions copy it in another notation.
summon; xdotool type --delay 30 '#FF5733'; sleep 0.3
shot 50-colour
xdotool key ctrl+k; sleep 0.2; xdotool type --delay 30 hsl; sleep 0.2; xdotool key Return
until_true 30 gone || fail "copying the colour did not hide it"
until_true 10 copied "hsl(10.6deg, 100%, 60%)" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the colour as hsl()"
summon; xdotool type --delay 30 '6 * 7'; sleep 0.2; xdotool key Return
until_true 30 gone; until_true 10 copied 42 || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not 42"
# A notice says so for a moment, and leaves the keyboard where it is.
notice() { xdotool search --onlyvisible --name '^Orlok Notice$'; }
until_true 20 notice || fail "nothing said that it was copied"
front "Orlok Notice" && fail "the notice took the keyboard"
shot 30-notice
no_notice() { ! notice; }
until_true 40 no_notice || fail "the notice stayed"
summon; xdotool type --delay 30 'calculator history'; sleep 0.2; xdotool key Return; sleep 0.3
on_screen || fail "the history did not open inside the launcher"
shot 27-history
xdotool key Down Return
until_true 30 gone || fail "copying an earlier answer did not hide it"
until_true 10 copied "954.8305909" || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the earlier answer"
summon; xdotool type --delay 30 'calculator history'; sleep 0.2; xdotool key Return; sleep 0.3
xdotool type --delay 30 'zzzz'; sleep 0.2; shot 28-history-nothing
xdotool key Escape; sleep 0.3; on_screen || fail "Escape hid the history instead of clearing its search"
xdotool key Escape; sleep 0.3; on_screen || fail "Escape hid the history instead of going back"
shot 29-history-back
# The launcher still has its own search, which goes first.
xdotool key Escape; sleep 0.3; on_screen || fail "going back lost what was typed in the launcher"
xdotool key Escape; until_true 30 gone || fail "Escape did not hide the launcher after the history"
# Deleting everything asks first, and Return is a no.
summon; xdotool type --delay 30 'calculator history'; sleep 0.2; xdotool key Return; sleep 0.3
xdotool key ctrl+shift+x; sleep 0.3; shot 31-question
grep -q '"question":"6' "$XDG_DATA_HOME/orlok/memory.json" || { cat "$XDG_DATA_HOME/orlok/memory.json"; fail "the history is not in its file"; }
xdotool key Return; sleep 0.4
grep -q '"question":"6' "$XDG_DATA_HOME/orlok/memory.json" || fail "Return deleted the history without a yes"
xdotool key ctrl+shift+x; sleep 0.2; xdotool key Tab Return; sleep 0.4
grep -q '"question":"6' "$XDG_DATA_HOME/orlok/memory.json" && fail "the history is still there after a yes"
shot 32-history-deleted
xdotool key Escape Escape Escape; until_true 30 gone || fail "it did not hide after deleting the history"
# Pasting: into an ordinary app, and into a terminal, where the paste keys are others.
# paper CLASS KEYS: a window that writes down what is pasted into it with KEYS.
paper() {
    rm -f "$out/paper.txt"
    LC_ALL=C.UTF-8 xterm -T Paper -class "$1" -xrm "*VT100.translations: #override $2: insert-selection(CLIPBOARD)" -e sh -c "stty -icanon -echo; cat > '$out/paper.txt'" & paper=$!
    until_true 50 front Paper || fail "there is no window to paste into"
    until_true 30 [ -e "$out/paper.txt" ]
}
pasted() { [ "$(cat "$out/paper.txt")" = "$1" ]; }
paper Editor 'Ctrl <Key>v'
summon; xdotool type --delay 30 '6 * 8'; sleep 0.2
# Alt stays down for a while, as a finger does.
xdotool keydown alt key Return; until_true 30 pasted 48 || { shot failed; fail "the app got '$(cat "$out/paper.txt")' and not 48"; }
xdotool keyup alt; gone || fail "it is still there after pasting"
notice && fail "it says something although all went well"
kill $paper
paper XTerm 'Ctrl Shift <Key>v'
summon; xdotool type --delay 30 '6 * 9'; sleep 0.2; xdotool key alt+Return
until_true 30 pasted 54 || { shot failed; fail "the terminal got '$(cat "$out/paper.txt")' and not 54"; }
# With that app gone meanwhile, the answer is on the clipboard and nothing is pressed anywhere.
summon; kill $paper; xdotool type --delay 30 '6 * 5'; sleep 0.2; xdotool key alt+Return
until_true 30 notice || fail "it did not say that nothing was pasted"
until_true 10 copied 30 || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not 30"
shot 33-not-pasted
# The clipboard history: what other programs copied, newest first, and never a secret.
clips="$XDG_DATA_HOME/orlok/clipboard.jsonl"
[ "$(stat -c %a "$clips")" = 600 ] || fail "others can read what was copied: $(stat -c %a "$clips")"
grep -q '"text":"30"' "$clips" || { cat "$clips"; fail "an answer that was copied is not in the history"; }
printf 'first from outside' | xclip -i -selection clipboard; until_true 30 grep -q 'first from outside' "$clips" || fail "a copy was not noticed"
printf 'https://example.com/second' | xclip -i -selection clipboard; until_true 30 grep -q 'com/second' "$clips" || fail "the second copy was not noticed"
"${BLOOD_CC:-clang-19}" -std=c23 "$(dirname "$0")/copy.c" -lxcb -o "$out/copy"
"$out/copy" secret 'hunter2 is a secret' & kids="$kids $!"; sleep 0.6
grep -q hunter2 "$clips" && fail "a password was kept"
"$out/copy" parts 'a long text that comes in parts' & kids="$kids $!"; until_true 30 grep -q 'a long text that comes in parts' "$clips" || fail "a copy in parts was not noticed"
paper Editor 'Ctrl <Key>v'
summon; xdotool type --delay 30 'clipboard history'; sleep 0.2; xdotool key Return; sleep 0.3; shot 34-clipboard
# Control and N or J move down as the arrows do, here where Control and P is the filter.
xdotool key ctrl+n ctrl+j Return
until_true 30 pasted 'first from outside' || { shot failed; fail "the app got '$(cat "$out/paper.txt")' and not the third copy"; }
# Pinning, and pasting while the launcher stays.
summon; xdotool key Tab; sleep 0.2; xdotool type --delay 30 second; sleep 0.2; xdotool key ctrl+period; sleep 0.3
grep 'com/second' "$clips" | tail -1 | grep -q '"pinned":0' && fail "it was not pinned"
xdotool key alt+Return; until_true 30 pasted 'first from outsidehttps://example.com/second' || { shot failed; fail "the app got '$(cat "$out/paper.txt")'"; }
until_true 30 front Orlok || fail "the launcher did not come back after pasting"
sleep 0.3; shot 35-clipboard-stays
kill $paper; xdotool key Escape Escape Escape; until_true 30 gone || fail "it did not hide after the clipboard history"
# A picture: kept with a small copy, and put back on the clipboard byte for byte, in parts since it is large.
convert -size 900x500 gradient:'#3B6FE0'-'#E8743B' "$out/copied.png"
xclip -i -selection clipboard -t image/png "$out/copied.png"
until_true 100 grep -q '"picture":"[0-9a-f]' "$clips" || { cat "$clips"; fail "a copied picture was not kept"; }
pictures="$XDG_DATA_HOME/orlok/clips"
until_true 50 sh -c "ls '$pictures'/*-small.png" || fail "the picture has no small copy"
[ "$(stat -c %a "$(ls "$pictures"/*.png | grep -v small | head -1)")" = 600 ] || fail "others can read a copied picture"
summon; xdotool key Tab; sleep 0.6; shot 51-clipboard-image
xdotool key ctrl+Return; until_true 30 gone || fail "copying the picture did not hide it"
until_true 30 sh -c "timeout 2 xclip -o -selection clipboard -t image/png > '$out/pasted.png' && cmp -s '$out/copied.png' '$out/pasted.png'" || fail "the clipboard does not have the picture that was copied"
# A file, as a file manager copies it: kept by its path, put back as a link, and when it is gone that is said.
printf 'quarterly\n' > "$out/Quarterly Report.txt"
printf 'file://%s\r\n' "$(printf '%s' "$out/Quarterly Report.txt" | sed 's/ /%20/g')" | xclip -i -selection clipboard -t text/uri-list
until_true 100 grep -q 'Quarterly Report.txt' "$clips" || { cat "$clips"; fail "a copied file was not kept"; }
grep -q 'quarterly' "$clips" && fail "what is in a copied file was kept"
summon; xdotool key Tab; sleep 0.5; shot 52-clipboard-file
xdotool key ctrl+Return; until_true 30 gone || fail "copying the file did not hide it"
until_true 30 sh -c "timeout 2 xclip -o -selection clipboard -t text/uri-list | grep -q 'Quarterly%20Report.txt'" || fail "the clipboard has no link to the file"
rm "$out/Quarterly Report.txt"
summon; xdotool key Tab; sleep 0.3; xdotool key ctrl+Return; until_true 30 gone || fail "it did not hide for a file that is gone"
until_true 20 notice || fail "nothing said that the file is gone"
shot 53-file-gone
[ -e "$out/copied.png" ] || fail "a file of the person's own went"
"$bin" quit; ended 0 quit; "$bin" > "$out/log.txt" 2>&1 & app=$!
until_true 100 on_screen; until_true 20 front Orlok; sleep 0.5
xdotool key Tab; sleep 0.3; shot 36-clipboard-next-run
xdotool key Escape; sleep 0.2; xdotool key Escape; until_true 30 gone || fail "it did not hide in the next run"
# Emoji: found by name and pasted, then first of those that are used often, and pinned also after a restart.
memory="$XDG_DATA_HOME/orlok/memory.json"
emoji() { summon; xdotool type --delay 30 'search emoji'; sleep 0.2; xdotool key Return; sleep 0.5; }
paper Editor 'Ctrl <Key>v'
emoji; shot 60-emoji
xdotool type --delay 30 rocket; sleep 0.4; shot 61-emoji-search
xdotool key Return; until_true 30 pasted 🚀 || { shot failed; fail "the app got '$(cat "$out/paper.txt")' and not a rocket"; }
until_true 30 gone || fail "pasting an emoji did not hide it"
emoji; shot 62-emoji-used
xdotool key ctrl+period; sleep 0.3
grep -q '"emoji_pins":\["🚀"\]' "$memory" || { cat "$memory"; fail "the rocket was not used or not pinned"; }
xdotool key Escape Escape Escape; until_true 30 gone || fail "it did not hide after the emoji"
"$bin" quit; ended 0 quit; "$bin" > "$out/log.txt" 2>&1 & app=$!
until_true 100 on_screen; until_true 20 front Orlok; sleep 0.5; xdotool key Escape; until_true 30 gone
emoji; shot 63-emoji-pinned
xdotool key Return; until_true 30 pasted 🚀🚀 || { shot failed; fail "the app got '$(cat "$out/paper.txt")', so the rocket is not first after a restart"; }
grep -q '"emoji_pins":\["🚀"\]' "$memory" || { cat "$memory"; fail "the pin is gone after a restart"; }
kill $paper
"$bin" quit; ended 0 quit

# The settings file: written at the first start, and followed from then on while the program runs.
set="$XDG_CONFIG_HOME/orlok/settings.json"
[ "$("$bin" settings)" = "$set" ] || fail "it looks for its settings in $("$bin" settings)"
# The very first start says welcome, and the launcher comes when that is done. A second one does not.
rm "$set"; "$bin" > "$out/log.txt" 2>&1 & app=$!
until_true 100 xdotool search --name '^Orlok Settings$' || { cat "$out/log.txt"; fail "the first start did not say welcome"; }
sleep 1; on_screen && fail "the launcher is in front of the welcome"; shot 49-welcome
until_true 10 xdotool search --name '^Orlok Settings$' windowactivate --sync || fail "the welcome cannot be activated"
xdotool key Escape; until_true 50 on_screen || fail "the launcher did not come after the welcome"
until_true 30 front Orlok || fail "the launcher has no keyboard after the welcome"
xdotool key Escape; until_true 30 gone || fail "Escape did not hide the launcher after the welcome"; "$bin" quit; ended 0 quit
grep -q '"launcherShortcut": "option+space"' "$set" || { cat "$set"; fail "the first start did not write the settings down"; }
[ "$(python3 -c 'import json, sys; print(sum(len(s) for s in json.load(open(sys.argv[1])).values()))' "$set")" = 46 ] || fail "some settings are not in the file"
# edit PYTHON: changes the settings the way an editor saves them, with a new file in the old one's place.
edit() { python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); exec(sys.argv[2]); json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set" "$1"; }
said() { grep -q "$1" "$out/log.txt"; }
PATH="$out/bin:$PATH" "$bin" start > "$out/log.txt" 2>&1 & app=$!
until_true 50 said "ready, press alt+space" || { cat "$out/log.txt"; fail "it did not get ready"; }
edit 's["general"]["launcherShortcut"] = "ctrl+f8"; s["appearance"]["theme"] = "light"; s["calculator"]["numberStyle"] = "english"; s["applications"]["apps"]["proof.desktop"] = {"alias": "zz"}'
until_true 30 said "ready, press ctrl+f8" || { cat "$out/log.txt"; fail "it did not notice the new shortcut"; }
login="$XDG_CONFIG_HOME/autostart/orlok.desktop"; [ ! -e "$login" ] || fail "it starts at login although nobody asked for that"
edit 's["general"]["launchAtLogin"] = True'; until_true 30 [ -e "$login" ] || fail "it was not set to start at login"
desktop-file-validate "$login" && grep -qxF "Exec=\"$bin\" start" "$login" || { cat "$login"; fail "the desktop would start something else"; }
edit 's["general"]["launchAtLogin"] = False'; until_true 30 [ ! -e "$login" ] || fail "it still starts at login"
xdotool key alt+space; sleep 0.5; gone || fail "the old shortcut still opens it"
xdotool key ctrl+F8; until_true 30 on_screen || fail "the new shortcut did not open it"
until_true 20 front Orlok; sleep 0.3; xdotool type --delay 30 zz
shot 22-alias
rm "$out/opened.txt"; xdotool key Return
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the alias did not open its app"
# Each style, while the program runs, and one that there is not.
for style in glass fluent material; do
    edit "s['appearance']['style'] = '$style'"; sleep 0.5
    xdotool key ctrl+F8; until_true 30 on_screen || fail "it did not open in the style $style"
    until_true 20 front Orlok; sleep 0.3; shot "49-$style"; xdotool key Escape; until_true 30 gone
done
edit 's["appearance"]["style"] = "aqua"'; until_true 30 said "“appearance.style” has a value" || { cat "$out/log.txt"; fail "it did not say that there is no such style"; }
edit 's["appearance"]["style"] = "orlok"'
# Switched off, nothing that is copied is kept, and switched on again it is.
edit 's["clipboard"]["enabled"] = False'; sleep 0.6
printf 'copied while it is off' | xclip -i -selection clipboard; sleep 0.5
grep -q 'while it is off' "$clips" && fail "a copy was kept although the history is off"
edit 's["clipboard"]["enabled"] = True'; sleep 0.6
printf 'copied after that' | xclip -i -selection clipboard; until_true 30 grep -q 'copied after that' "$clips" || fail "switched on again, it does not notice copies"
# Files: switched on, the list is made, kept fresh and used. This program opens them, and says what.
mkdir -p "$out/bin" "$out/files/letters" "$out/files/node_modules"
printf '#!/bin/sh\necho "$1" >> "%s"\n' "$out/xdg.txt" > "$out/bin/xdg-open"; chmod +x "$out/bin/xdg-open"; rm -f "$out/xdg.txt"
for i in $(seq 200); do echo "$i" > "$out/files/letters/letter $i.txt"; done
echo quarterly > "$out/files/Quarterly Report.pdf"; echo no > "$out/files/node_modules/quarterly.js"
# A picture, drawn here so that nothing more needs installing.
python3 -c 'import struct, sys, zlib
w, h = 640, 360
rows = b"".join(b"\0" + bytes(v for x in range(w) for v in (40 + x * 200 // w, 90 + y * 120 // h, 200, 255)) for y in range(h))
chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))' "$out/files/Holiday Photo.png"
photo=$(sha256sum < "$out/files/Holiday Photo.png")
"$bin" files quarterly 2>/dev/null && fail "it found files although the search is off"
index="$XDG_CACHE_HOME/orlok/files.index"
XDG_CONFIG_HOME="$out/config" "$bin" index 2>/dev/null && fail "it made a list although the search is off"
edit 's["fileSearch"]["scopes"] = ["'"$out"'/files"]'; sleep 0.6
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'search files'; sleep 0.2; xdotool key Return; sleep 0.3; shot 37-files-off
xdotool key Return; until_true 50 [ -e "$index" ] || fail "Return did not switch the search on"
grep -q '"enabled": true' "$set" && [ "$(stat -c %a "$index")" = 600 ] || fail "others can read the list, or it is not in the settings"
sleep 0.5; shot 38-files-recent
xdotool type --delay 30 'quarterly'; sleep 0.4; shot 39-files
[ "$("$bin" files quarterly)" = "$out/files/Quarterly Report.pdf" ] || { "$bin" files quarterly; fail "it found something else"; }
until_true 10 gone && fail "it hid while somebody was looking for a file"
xdotool key Return; until_true 30 gone || fail "opening a file did not hide it"
until_true 30 grep -qx "$out/files/Quarterly Report.pdf" "$out/xdg.txt" || { cat "$out/xdg.txt"; fail "another file was opened"; }
# A file that is new since then is found once the list is a minute old, and one goes to the trash after a question.
echo new > "$out/files/letters/brand new.txt"; touch -d '2 minutes ago' "$index"
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'search files'; sleep 0.2; xdotool key Return
until_true 50 sh -c "\"$bin\" files brand new | grep -q brand" || fail "a new file was not noticed"
sleep 0.4; xdotool type --delay 30 'brand new'; sleep 0.4; xdotool key ctrl+Return
until_true 60 grep -qx "$out/files/letters" "$out/xdg.txt" || { cat "$out/xdg.txt"; fail "the folder did not open"; }
until_true 30 gone || fail "showing a file did not hide it"
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'search files'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool type --delay 30 'brand new'; sleep 0.4
xdotool key ctrl+x; sleep 0.3; shot 40-files-trash; xdotool key Return; sleep 0.3
[ -e "$out/files/letters/brand new.txt" ] || fail "it went to the trash without a yes"
xdotool key ctrl+x; sleep 0.2; xdotool key Tab Return
until_true 30 [ ! -e "$out/files/letters/brand new.txt" ] || fail "it did not go to the trash"
[ -e "$XDG_DATA_HOME/Trash/files/brand new.txt" ] || { find "$XDG_DATA_HOME" "$out/files" -maxdepth 3 -name '*rash*'; fail "it is gone, and not in the trash"; }
sleep 0.3; shot 41-files-trashed
xdotool key Escape Escape Escape Escape; until_true 30 gone || fail "it did not hide after the search for files"
# A picture file shows itself in the preview, drawn small by another copy, and that copy goes when the screen closes.
previews="$XDG_CACHE_HOME/orlok/previews"
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'search files'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool type --delay 30 'holiday'
until_true 50 sh -c "ls '$previews'/preview-*.png > /dev/null 2>&1" || fail "the picture file has no preview"
sleep 0.4; shot 57-file-preview
[ "$(stat -c %a "$previews"/preview-*.png)" = 600 ] || fail "others can read the preview"
[ "$(sha256sum < "$out/files/Holiday Photo.png")" = "$photo" ] || fail "the picture file itself changed"
xdotool key Escape Escape Escape Escape; until_true 30 gone || fail "it did not hide after the preview"
until_true 30 sh -c "! ls '$previews'/preview-*.png > /dev/null 2>&1" || fail "the preview stayed after the screen closed"
# A file is copied as itself, and with that setting on the launcher finds files too.
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'search files'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool type --delay 30 'quarterly'; sleep 0.4
xdotool key ctrl+c; until_true 30 gone || fail "copying a file did not hide it"
until_true 30 sh -c "timeout 2 xclip -o -selection clipboard -t text/uri-list | grep -q 'Quarterly%20Report.pdf'" || fail "the clipboard has no link to the file"
edit 's["fileSearch"]["showInLauncher"] = True'; sleep 0.6
opened=$(grep -c "Quarterly Report.pdf" "$out/xdg.txt")
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'quarterly'; sleep 0.5; shot 56-launcher-files
xdotool key Return; until_true 30 gone || fail "opening a file from the launcher did not hide it"
until_true 30 sh -c "[ \$(grep -c 'Quarterly Report.pdf' '$out/xdg.txt') -gt $opened ]" || { cat "$out/xdg.txt"; fail "a file in the launcher did not open"; }
edit 's["fileSearch"]["enabled"] = False'; until_true 30 [ ! -e "$index" ] || fail "switched off, the list is still there"
# Quicklinks: what is typed goes to a web search, and one made in the form asks for its value.
again() { xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3; }
opened() { until_true 30 gone || fail "opening $1 did not hide it"; until_true 30 grep -qxF "$1" "$out/xdg.txt" || { cat "$out/xdg.txt"; fail "$1 was not opened"; }; }
links="$XDG_DATA_HOME/orlok/quicklinks.json"; [ ! -e "$links" ] || fail "it wrote quicklinks before anybody changed one"
again; xdotool type --delay 30 'zqx b&c'; sleep 0.3; shot 42-web-search; xdotool key Return
opened 'https://www.google.com/search?q=zqx%20b%26c'
# Nothing is found for zzz, and the second fallback takes it.
again; xdotool type --delay 30 'zzz'; sleep 0.3; xdotool key Down; sleep 0.2; shot 64-fallbacks; xdotool key Return
opened 'https://en.wikipedia.org/w/index.php?search=zzz'
# Several lines pasted into the search field become one.
printf 'zqx\nlines' | xclip -i -selection clipboard; again; xdotool key ctrl+v; sleep 0.3; xdotool key Return
opened 'https://www.google.com/search?q=zqx%20lines'
# An app that runs: its actions show it in its folder, restart it, quit it and force it to quit.
cat > "$XDG_DATA_HOME/applications/quitme.desktop" <<END
[Desktop Entry]
Type=Application
Name=Quitting Proof
Exec=xterm -T QuitMe -e sleep 600
END
# Our own shell is its parent, so an ended app waits as a zombie until the shell collects it.
ended_pid() { ! kill -0 "$1" 2>/dev/null || ps -o stat= -p "$1" | grep -q Z; }
xterm -T QuitMe -e sleep 600 & first=$!
until_true 50 front QuitMe || fail "the app to quit did not open"
# The first time it opens it finds the new app, and looks again at what runs.
again; sleep 1; xdotool key Escape Escape; until_true 30 gone
again; xdotool type --delay 30 'quitting proof'; sleep 0.4; xdotool key ctrl+k; sleep 0.3; shot 58-app-actions
xdotool key Escape; sleep 0.2; xdotool key ctrl+Return
until_true 30 grep -qxF "$XDG_DATA_HOME/applications" "$out/xdg.txt" || { cat "$out/xdg.txt"; fail "Show in Folder did not show the desktop file's folder"; }
until_true 30 gone || fail "showing an app did not hide it"
again; xdotool type --delay 30 'quitting proof'; sleep 0.4; xdotool key ctrl+r
until_true 60 ended_pid $first || fail "restarting did not quit the app"
until_true 80 sh -c "xdotool search --name '^QuitMe\$' >/dev/null" || fail "restarting did not open the app again"
# Blood's window keeps Control and Q for its own Quit, so here Quit and Force Quit are picked from the actions.
again; xdotool type --delay 30 'quitting proof'; sleep 0.4; xdotool key ctrl+k; sleep 0.2; xdotool type --delay 30 'quit app'; sleep 0.2; xdotool key Return
until_true 60 sh -c "! xdotool search --name '^QuitMe\$' >/dev/null" || fail "Quit did not close the app's window"
xterm -T QuitMe -e sleep 600 & first=$!
until_true 50 front QuitMe || fail "the app to force to quit did not open"
again; xdotool type --delay 30 'quitting proof'; sleep 0.4; xdotool key ctrl+k; sleep 0.2; xdotool type --delay 30 'force'; sleep 0.2; xdotool key Return
until_true 60 ended_pid $first || fail "Force Quit did not end the app"
# Quit All asks first, with how many, and then asks each app nicely, as Quit does.
xterm -T QuitMe -e sleep 600 & first=$!
until_true 50 front QuitMe || fail "the app for Quit All did not open"
again; xdotool type --delay 30 'quit all'; sleep 0.4; xdotool key Return; sleep 0.3; shot 66-quit-all
xdotool key Escape; sleep 0.5; xdotool search --name '^QuitMe$' >/dev/null || fail "Escape on Quit All quit the app"
xdotool key Escape Escape; until_true 30 gone
again; xdotool type --delay 30 'quit all'; sleep 0.4; xdotool key Return; sleep 0.3; xdotool key Tab Return
until_true 60 sh -c "! xdotool search --name '^QuitMe\$' >/dev/null" || fail "Quit All did not close the app's window"
pgrep -f "^$bin" >/dev/null || fail "Quit All ended the launcher too"
rm "$XDG_DATA_HOME/applications/quitme.desktop"
# A name in another script is found by its Latin spelling.
cat > "$XDG_DATA_HOME/applications/cyrillic.desktop" <<END
[Desktop Entry]
Type=Application
Name=Телеграм
Exec=sh -c "echo opened > '$out/cyrillic.txt'"
END
again; sleep 1; xdotool key Escape Escape; until_true 30 gone
again; xdotool type --delay 30 'telegram'; sleep 0.4; shot 61-latin-spelling; xdotool key Return
until_true 50 [ -e "$out/cyrillic.txt" ] || fail "typing its Latin spelling did not open the app with a Cyrillic name"
rm "$XDG_DATA_HOME/applications/cyrillic.desktop"
# The compact bar: the search field alone, 56 high, which grows downwards once something is typed.
edit 's["appearance"]["compactMode"] = True'; sleep 1
panel() { xdotool search --onlyvisible --name '^Orlok$' | head -1; }
high() { eval "$(xdotool getwindowgeometry --shell "$(panel)")"; [ "$HEIGHT" = "$1" ]; }
again; until_true 30 high 56 || fail "the compact bar is not 56 high"
eval "$(xdotool getwindowgeometry --shell "$(panel)")"; top=$Y; shot 59-compact
xdotool type --delay 30 'ca'; until_true 30 high 475 || fail "typing did not open the whole panel"
eval "$(xdotool getwindowgeometry --shell "$(panel)")"; [ "$Y" = "$top" ] || fail "the top edge moved from $top to $Y as it grew"
shot 60-compact-search
xdotool key Escape; until_true 30 high 56 || fail "Escape did not go back to the compact bar"
xdotool key Down; until_true 30 high 475 || fail "the down arrow did not open the compact bar"
xdotool key Escape Escape; until_true 30 gone || fail "the second Escape did not hide it"
edit 's["appearance"]["compactMode"] = False'; sleep 1
again; xdotool type --delay 30 'new quicklink'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool key Return; sleep 0.2; shot 43-quicklink-form-empty
xdotool type --delay 30 'https://example.com/?q={argument}'; xdotool key Tab; xdotool type --delay 30 'Mail Archive'; sleep 0.2; shot 44-quicklink-form
xdotool key Return; until_true 30 [ -e "$links" ] || fail "the quicklink was not written down"
python3 -c 'import json, sys; q = json.load(open(sys.argv[1]))["quicklinks"]; assert len(q) == 4 and any(l["name"] == "Mail Archive" and l["link"] == "https://example.com/?q={argument}" for l in q)' "$links" || { cat "$links"; fail "something else was written down"; }
xdotool key ctrl+a; xdotool type --delay 30 'mail arch'; sleep 0.2; xdotool key Return; sleep 0.3; on_screen || fail "it opened without its value"
shot 45-quicklink-missing
xdotool type --delay 30 'a b&c'; sleep 0.2; xdotool key Return; opened 'https://example.com/?q=a%20b%26c'
# Exported to a file, one deleted, and the file imported again: exactly that one comes back. A stand-in for zenity
# picks the file, as a person would in its window.
printf '#!/bin/sh\necho "$*" >> "%s"\necho "%s"\n' "$out/zenity.txt" "$out/exported.json" > "$out/bin/zenity"; chmod +x "$out/bin/zenity"
again; xdotool type --delay 30 'export quicklinks'; sleep 0.3; xdotool key Return
until_true 50 grep -q 'Mail Archive' "$out/exported.json" || fail "the quicklinks were not exported"
grep -q -- '--save --confirm-overwrite' "$out/zenity.txt" || fail "the export did not ask zenity to ask before it replaces a file"
again; xdotool type --delay 30 'search quicklinks'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool type --delay 30 mail; sleep 0.3; shot 46-quicklinks
xdotool key ctrl+x; sleep 0.2; xdotool key Tab Return; sleep 0.4
grep -q 'Mail Archive' "$links" && fail "it was not deleted"
xdotool key Escape Escape Escape Escape; until_true 30 gone || fail "it did not hide after the quicklinks"
again; xdotool type --delay 30 'import quicklinks'; sleep 0.3; xdotool key Return
until_true 50 grep -q 'Mail Archive' "$links" || fail "importing did not bring the deleted quicklink back"
[ "$(grep -c '"name"' "$links")" = "$(grep -c '"name"' "$out/exported.json")" ] || { cat "$links"; fail "importing added more than the one that was missing"; }
sleep 0.3; shot 63-quicklinks-imported
# A file with a mistake in it is left as it is.
printf '{ "quicklinks": [ oops' > "$links"; again; until_true 30 said "quicklinks.json in" || fail "it did not say that the quicklinks cannot be read"
xdotool type --delay 30 'search quicklinks'; sleep 0.2; xdotool key Return; sleep 0.3; xdotool key ctrl+n; sleep 0.2; xdotool type --delay 20 'x.dev'; xdotool key Tab; xdotool type x; xdotool key Return; sleep 0.4
[ "$(cat "$links")" = '{ "quicklinks": [ oops' ] || fail "it wrote over a file that it could not read"
xdotool key ctrl+Escape Escape; until_true 30 gone || fail "it did not hide after the broken file"; rm "$links"
# The system's own actions, with stand-ins for the programs that do them: a restart only after a yes, the volume at once.
for tool in systemctl wpctl; do printf '#!/bin/sh\necho "%s $*" >> "%s"\n' $tool "$out/acts.txt" > "$out/bin/$tool"; chmod +x "$out/bin/$tool"; done; : > "$out/acts.txt"
again; xdotool type --delay 30 'volume 50'; sleep 0.3; xdotool key Return; until_true 30 gone || fail "changing the volume did not hide it"
until_true 30 grep -qxF 'wpctl set-volume @DEFAULT_AUDIO_SINK@ 50%' "$out/acts.txt" || { cat "$out/acts.txt"; fail "the volume was not set"; }
sleep 0.3; shot 47-volume
again; xdotool type --delay 30 'restart'; sleep 0.3; xdotool key Return; sleep 0.3; shot 48-restart
xdotool key Return; sleep 0.4; grep -q systemctl "$out/acts.txt" && fail "Return restarted the computer without a yes"
xdotool key Return; sleep 0.2; xdotool key Escape; sleep 0.3; grep -q systemctl "$out/acts.txt" && fail "Escape restarted the computer"
xdotool key Return; sleep 0.2; xdotool key Tab Return; until_true 30 gone || fail "restarting did not hide it"
sleep 0.3; [ "$(grep -c systemctl "$out/acts.txt")" = 1 ] && grep -qx 'systemctl reboot' "$out/acts.txt" || { cat "$out/acts.txt"; fail "it did something else than restart once"; }
# The microphone is muted at once, and the notice says what it is now.
printf '#!/bin/sh\necho "wpctl $*" >> "%s"\n[ "$1" != get-volume ] || echo "Volume: 0.40 [MUTED]"\n' "$out/acts.txt" > "$out/bin/wpctl"
again; xdotool type --delay 30 'microphone'; sleep 0.3; xdotool key Return; until_true 30 gone || fail "muting the microphone did not hide it"
until_true 30 grep -qxF 'wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle' "$out/acts.txt" || { cat "$out/acts.txt"; fail "the microphone was not muted"; }
sleep 0.3; shot 65-microphone
# Hidden files: GTK's own setting, as GNOME's Files reads it, the other way round.
printf '#!/bin/sh\necho "gsettings $*" >> "%s"\n[ "$1" != get ] || echo false\n' "$out/acts.txt" > "$out/bin/gsettings"; chmod +x "$out/bin/gsettings"
again; xdotool type --delay 30 'hidden files'; sleep 0.3; xdotool key Return; until_true 30 gone || fail "showing hidden files did not hide it"
until_true 30 grep -qxF 'gsettings set org.gtk.gtk4.Settings.FileChooser show-hidden true' "$out/acts.txt" || { cat "$out/acts.txt"; fail "hidden files were not shown"; }
rm "$out/bin/gsettings"
# Hidden from inside, it is gone from the search and noted in the file.
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 zither; xdotool key ctrl+shift+h; sleep 0.4
python3 -c 'import json, sys; s = json.load(open(sys.argv[1])); a = s["applications"]["apps"]; assert a["new.desktop"]["showInLauncher"] is False and a["proof.desktop"]["alias"] == "zz" and s["appearance"]["theme"] == "light"' "$set" || { cat "$set"; fail "hiding an app was not written down"; }
xdotool key Escape Escape; until_true 30 gone
# A mistake is said, and costs nothing. An editor that writes in place is noticed as well.
python3 -c 'import sys; f = sys.argv[1]; t = open(f).read().replace("\"light\"", "\"blue\""); open(f, "w").write(t)' "$set"
until_true 30 said "“appearance.theme” has a value" || { cat "$out/log.txt"; fail "it did not say what is wrong in the file"; }
xdotool key ctrl+F8; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3; xdotool key Down
shot 23-bad-settings
xdotool key Escape; until_true 30 gone
# In a folder of dotfiles, with a link to it.
mkdir -p "$out/config/dotfiles"; mv "$set" "$out/config/dotfiles/orlok.json"; ln -s ../dotfiles/orlok.json "$set"
python3 -c 'import sys; f = sys.argv[1]; t = open(f).read().replace("\"blue\"", "\"dark\"").replace("ctrl+f8", "ctrl+f7"); open(f, "w").write(t)' "$out/config/dotfiles/orlok.json"
until_true 30 said "ready, press ctrl+f7" || { cat "$out/log.txt"; fail "it did not notice a change behind a link"; }
xdotool key ctrl+F7; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 30 'files'; xdotool key ctrl+shift+h; sleep 0.4; xdotool key Escape Escape
[ -L "$set" ] || fail "writing the settings replaced the link"
"$bin" quit; ended 0 quit
rm -r "$out/config"

# The settings window: the same things, with the mouse. Everything in it counts at once.
PATH="$out/bin:$PATH" "$bin" start > "$out/log.txt" 2>&1 & app=$!
until_true 50 said "ready, press alt+space" || { cat "$out/log.txt"; fail "it did not get ready for the settings window"; }
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool key ctrl+comma
until_true 30 front "Orlok Settings" || fail "the settings window did not open in front"
gone || fail "the launcher stayed open over the settings"
sleep 0.5
eval "$(xwininfo -name 'Orlok Settings' | sed -n 's/.*Absolute upper-left X: */SX=/p; s/.*Absolute upper-left Y: */SY=/p')"
xprop -name 'Orlok Settings' _NET_FRAME_EXTENTS | grep -q '= 0, 0, 0, 0' && fail "the settings window has no frame"
press() { xdotool mousemove $((SX + $1)) $((SY + $2)); sleep 0.1; xdotool click 1; sleep 0.3; }
press 800 97
shot 24-settings-recording
# The old keys reach the window now, and not the launcher.
xdotool key alt+space; until_true 30 said "ready, press alt+space"; sleep 0.3; gone || fail "recording a shortcut opened the launcher"
press 800 97; xdotool key ctrl+shift+k
until_true 30 said "ready, press ctrl+shift+k" || { cat "$out/log.txt"; fail "the recorded shortcut does not work"; }
press 800 444
until_true 50 grep -q '"theme": "light"' "$set" || { cat "$set"; fail "the theme picked in the window is not in the file"; }
shot 25-settings-general
# The search above the tabs finds a setting in any tab, and Escape leaves it.
press 120 82; xdotool type --delay 30 'dark'; sleep 0.4; shot 62-settings-find; xdotool key Escape; sleep 0.3
press 60 160
press 480 155; xdotool type --delay 30 quite; sleep 0.4; shot 26-settings-search
press 740 195; xdotool type --delay 30 zz; xdotool key Return; sleep 0.3
# A row's own keys are recorded beside its other name. The launcher's own are refused, with a way to move them.
press 600 195; xdotool key ctrl+shift+j
until_true 50 grep -q '"shortcut": "ctrl+shift+j"' "$set" || { cat "$set"; fail "the row's own shortcut is not in the file"; }
press 600 195; xdotool key ctrl+shift+k; sleep 0.4; shot 54-row-shortcut-conflict
grep -q '"shortcut": "ctrl+shift+k"' "$set" && fail "a row took the launcher's own keys without asking"
xdotool key Escape
xdotool key Escape Escape
until_true 30 sh -c "! xdotool search --onlyvisible --name 'Orlok Settings'" || fail "Escape did not close the settings window"
xdotool key ctrl+shift+k; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
rm "$out/opened.txt"; xdotool type --delay 30 zz; xdotool key Return
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the name given in the window did not open its app"
# The row's own keys open the app from anywhere, and the launcher stays hidden.
sleep 0.5; rm "$out/opened.txt"; xdotool key ctrl+shift+j
until_true 30 grep -q "still here" "$out/opened.txt" || fail "the app's own shortcut did not open it"
gone || fail "the app's own shortcut showed the launcher"
# A screen's shortcut opens it, and pressed again it closes it.
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["commands"]["builtIn"]["orlok.calculator-history"] = {"shortcut": "ctrl+shift+u"}; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
sleep 1; xdotool key ctrl+shift+u; until_true 30 on_screen || fail "a screen's shortcut did not open it"
until_true 20 front Orlok; sleep 0.3; shot 55-row-shortcut-screen
xdotool key ctrl+shift+u; until_true 30 gone || fail "pressed again, a screen's shortcut did not close it"
# Windows: three terminals with titles of their own, one minimised. A search switches to one by its title, Return brings
# back the minimised one, and pressing the shortcut again with its keys held steps, and letting go switches.
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["windows"]["enabled"] = True; s["commands"]["builtIn"]["orlok.switch-windows"] = {"shortcut": "ctrl+shift+y"}; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
for t in alpha-notes beta-list gamma-log; do xterm -T $t -e sleep 600 >/dev/null 2>&1 & kids="$kids $!"; done
until_true 50 xdotool search --name '^gamma-log$' || fail "the terminals did not open"
sleep 1
# How fast windows move here, for tiling (#65). It only prints.
[ -x ./out/moves.exe ] && ./out/moves.exe || echo "moves: not measured"
xdotool windowminimize "$(xdotool search --name '^beta-list$' | head -1)"; sleep 1
xdotool key ctrl+shift+y; until_true 30 on_screen || fail "the shortcut of the windows did not open them"
until_true 20 front Orlok; sleep 0.8; shot 67-windows
xdotool type --delay 30 alpha; sleep 0.3; xdotool key Return
until_true 30 front alpha-notes || fail "Return did not switch to the window that was found"
gone || fail "the launcher stayed after switching"
xdotool key ctrl+shift+y; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.8
xdotool type --delay 30 beta; sleep 0.3; xdotool key Return
until_true 30 front beta-list || fail "the minimised window did not come back"
xdotool keydown ctrl shift; xdotool key y; until_true 30 on_screen; sleep 0.8; xdotool key y; sleep 0.3; xdotool keyup shift ctrl
until_true 30 front alpha-notes || fail "letting go of the keys did not switch to the window behind"
# Moving windows: Left Half puts the window in front on the left of what the panel leaves free, Right Half on the
# right, and Restore back where it began. Each place is read from the window manager with xwininfo, frame and all.
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s.setdefault("windowManagement", {})["enabled"] = True; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
xmessage -title move-me -geometry 420x260+150+120 "Orlok moves this" >/dev/null 2>&1 & kids="$kids $!"
until_true 50 xdotool search --name '^move-me$' || fail "the window to move did not open"
mover=$(xdotool search --name '^move-me$' | head -1)
sleep 1; xdotool windowactivate --sync "$mover"; until_true 30 front move-me || fail "the window to move did not come to the front"
# placed: its frame as x y w h, from where its inside is and the frame's sides that the window manager gives
placed() {
    e=$(xprop -id "$mover" _NET_FRAME_EXTENTS | sed 's/.*= //; s/,//g')
    xwininfo -id "$mover" | awk -v e="$e" 'BEGIN {split(e, s, " ")} /Absolute upper-left X/ {x=$NF} /Absolute upper-left Y/ {y=$NF} /Width:/ {w=$NF} /Height:/ {h=$NF} END {print x - s[1], y - s[3], w + s[1] + s[2], h + s[3] + s[4]}'
}
began=$(placed)
set -- $(xprop -root _NET_WORKAREA | sed 's/.*= //; s/,//g'); wx=$1; wy=$2; ww=$3; wh=$4
mid=$(( wx + (ww + 1) / 2 ))
move() { xdotool key ctrl+shift+k; until_true 30 on_screen || fail "the launcher did not open to move a window"; until_true 20 front Orlok; xdotool type --delay 30 "$1"; sleep 0.3; xdotool key Return; until_true 30 gone || fail "the launcher stayed after $1"; sleep 0.8; }
move "left half"
[ "$(placed)" = "$wx $wy $((mid - wx)) $wh" ] || fail "Left Half put the window at $(placed), not $wx $wy $((mid - wx)) $wh"
shot 73-left-half
move "right half"
[ "$(placed)" = "$mid $wy $((wx + ww - mid)) $wh" ] || fail "Right Half put the window at $(placed), not $mid $wy $((wx + ww - mid)) $wh"
shot 74-right-half
move "restore"
[ "$(placed)" = "$began" ] || fail "Restore put the window at $(placed), not back at $began"
shot 75-restored
# A size of one's own, from the settings file: 600 wide, half the free height, in the top left corner.
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["windowManagement"]["customSizes"] = [{"name": "Writing Desk", "width": 600, "height": "50%", "position": "top-left"}]; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
sleep 1; move "writing desk"
[ "$(placed)" = "$wx $wy 600 $(( (wh + 1) / 2 ))" ] || fail "the size of one's own put the window at $(placed), not $wx $wy 600 $(( (wh + 1) / 2 ))"
shot 76-own-size
move "restore"
[ "$(placed)" = "$began" ] || fail "Restore after a size of one's own put the window at $(placed), not back at $began"
# Toggle Fullscreen asks the window manager for full screen. Left Half then takes the window out of it first, and
# Restore goes back to where it began, since Orlok put it in full screen.
full() { xprop -id "$mover" _NET_WM_STATE | grep -q _NET_WM_STATE_FULLSCREEN; }
move "toggle fullscreen"
full || fail "Toggle Fullscreen did not put the window in full screen"
shot 77-fullscreen
move "left half"
full && fail "Left Half left the window in full screen"
[ "$(placed)" = "$wx $wy $((mid - wx)) $wh" ] || fail "Left Half from full screen put the window at $(placed), not $wx $wy $((mid - wx)) $wh"
move "restore"
[ "$(placed)" = "$began" ] || fail "Restore after full screen put the window at $(placed), not back at $began"
"$bin" quit; ended 0 quit
rm -r "$out/config"
"$bin" toggle 2>/dev/null && fail "toggle answered with no copy running"

# AI: a Pi on PATH, here a stand-in, is offered when AI is turned on, and Use It links it. Nothing is downloaded.
# The stand-in says its version, and in RPC mode answers each question with one line, writing down what it was sent.
cat > "$out/bin/pi" <<'PI'
#!/bin/sh
[ "$1" = --version ] && { echo 1.12.3; exit 0; }
heard="$(dirname "$0")/../pi-heard.txt"
if [ "$1" = auth ]; then
  [ -n "$ANTHROPIC_API_KEY" ] && { echo '{"status":"ready","provider":"anthropic"}'; exit 0; }
  echo '{"status":"not_ready","reason":"credentials_not_configured"}'; exit 1
fi
# Pi's mcp commands, as the stand-in plays them: one server once it is added.
if [ "$1" = mcp ]; then
  echo "mcp: $*" >> "$heard"
  case $2 in
    list) if [ -f "$heard.added" ]; then echo '{"servers":[{"name":"adder","transport":"node adder.js","state":"connected","tools":["add"]}],"errors":[]}'; else echo '{"servers":[],"errors":[]}'; fi ;;
    add) touch "$heard.added"; echo "Added global MCP server" ;;
  esac
  exit 0
fi
echo "started, key ${ANTHROPIC_API_KEY:+given}" >> "$heard"
echo "args: $*" >> "$heard"
while IFS= read -r line; do
  printf '%s\n' "$line" >> "$heard"
  id=$(printf '%s' "$line" | sed -n 's/.*"id":"\([^"]*\)".*/\1/p')
  case "$line" in
    # Orlok's sign-in extension, as the stand-in plays it: the steps arrive as notifications, the question as a dialog.
    *'"message":"/orlok-sign-ins"'*)
      printf '%s\n' '{"type":"extension_ui_request","id":"n1","method":"notify","message":"{\"orlok\":{\"type\":\"list\",\"providers\":[]}}"}' ;;
    *'"message":"/orlok-sign-in openai"'*)
      printf '%s\n' '{"type":"extension_ui_request","id":"n2","method":"notify","message":"{\"orlok\":{\"type\":\"auth_url\",\"url\":\"https://auth.example.invalid/authorize?client=orlok\"}}"}'
      printf '%s\n' '{"type":"extension_ui_request","id":"q1","method":"input","title":"Complete login in your browser, or paste the final redirect URL here:","placeholder":"http://127.0.0.1:1455/auth/callback"}' ;;
    # Orlok's ask extension, as the stand-in plays it: a tool call waits for the person's answer.
    *'"message":"use the tool"'*)
      printf '{"id":"%s","type":"response","command":"prompt","success":true,"data":{"disposition":"started"}}\n' "$id"
      printf '%s\n' '{"type":"tool_execution_start","toolCallId":"c1","toolName":"mcp__adder__add","args":{"a":2,"b":3}}'
      printf '%s\n' '{"type":"extension_ui_request","id":"t1","method":"select","title":"{\"orlok_tool\":{\"name\":\"mcp__adder__add\",\"input\":{\"a\":2,\"b\":3}}}","options":["Allow","Decline"]}' ;;
    *'"type":"extension_ui_response","id":"t1","value":"Allow"'*)
      printf '%s\n' '{"type":"tool_execution_end","toolCallId":"c1","toolName":"mcp__adder__add","result":{"content":[{"type":"text","text":"5"}]},"isError":false}'
      printf '%s\n' '{"type":"message_start","message":{"role":"assistant","content":[]}}'
      printf '%s\n' '{"type":"message_end","message":{"role":"assistant","content":[{"type":"text","text":"2 plus 3 is 5."}],"stopReason":"stop"}}'
      printf '%s\n' '{"type":"agent_settled","aborted":false}' ;;
    *'"type":"extension_ui_response","id":"q1"'*)
      printf '%s\n' '{"type":"extension_ui_request","id":"n3","method":"notify","message":"{\"orlok\":{\"type\":\"done\",\"provider\":\"openai\"}}"}'
      printf '%s\n' '{"type":"extension_ui_request","id":"n4","method":"notify","message":"{\"orlok\":{\"type\":\"list\",\"providers\":[\"openai\"]}}"}' ;;
    *'"type":"prompt"'*)
      printf '{"id":"%s","type":"response","command":"prompt","success":true,"data":{"disposition":"started"}}\n' "$id"
      printf '{"type":"message_start","message":{"role":"assistant","content":[]}}\n'
      printf '{"type":"message_update","assistantMessageEvent":{"type":"text_delta","contentIndex":0,"delta":"A stand-in answer."}}\n'
      printf '{"type":"message_end","message":{"role":"assistant","content":[{"type":"text","text":"A stand-in answer."}],"stopReason":"stop"}}\n'
      printf '{"type":"agent_settled","aborted":false}\n' ;;
    *'"type":"get_available_models"'*)
      printf '{"id":"%s","type":"response","command":"get_available_models","success":true,"data":{"models":[{"id":"echo-one","name":"Echo One","provider":"fake"},{"id":"echo-two","name":"Echo Two","provider":"fake"}]}}\n' "$id" ;;
    *) printf '{"id":"%s","type":"response","command":"other","success":true}\n' "$id" ;;
  esac
done
PI
chmod +x "$out/bin/pi"
PATH="$out/bin:$PATH" "$bin" start > "$out/log.txt" 2>&1 & app=$!
until_true 50 said "ready, press alt+space" || { cat "$out/log.txt"; fail "it did not get ready for AI"; }
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool key ctrl+comma
until_true 30 front "Orlok Settings" || fail "the settings window did not open for AI"
sleep 0.5
eval "$(xwininfo -name 'Orlok Settings' | sed -n 's/.*Absolute upper-left X: */SX=/p; s/.*Absolute upper-left Y: */SY=/p')"
press 60 448
shot 78-settings-ai-off
press 850 102
ai_is() { python3 -c 'import json, sys; s = json.load(open(sys.argv[1])); sys.exit(0 if s.get("ai", {}).get(sys.argv[2]) == json.loads(sys.argv[3]) else 1)' "$set" "$1" "$2"; }
until_true 50 ai_is enabled true || { cat "$set"; fail "turning AI on is not in the file"; }
sleep 1; shot 79-ai-found
press 838 196
until_true 50 ai_is pi '"linked"' || { cat "$set"; fail "Use It did not link the Pi that was found"; }
sleep 0.5; shot 80-ai-linked
[ -e "$XDG_DATA_HOME/orlok/ai" ] && fail "linking a Pi made AI's own folder"
xdotool key Escape Escape
# Tab asks what is typed, and the answer arrives in the launcher. Return then sends a follow-up.
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool type --delay 20 "hello pi"; sleep 0.3
shot 81-ai-hint
xdotool key Tab
heard() { grep -q "$1" "$out/pi-heard.txt" 2>/dev/null; }
until_true 50 heard '"type":"prompt","message":"hello pi"' || { cat "$out/pi-heard.txt"; fail "Tab did not ask Pi what was typed"; }
sleep 0.5; shot 82-chat-answered
xdotool type --delay 20 "and more"; xdotool key Return
until_true 50 heard '"message":"and more"' || { cat "$out/pi-heard.txt"; fail "Return did not send the follow-up"; }
sleep 0.5; shot 83-chat-follow-up
# The actions open the models that Pi offers, and Return uses one: in Pi, and in the file.
xdotool key ctrl+k; sleep 0.3; xdotool type --delay 20 "model"; xdotool key Return
until_true 50 heard '"type":"get_available_models"' || { cat "$out/pi-heard.txt"; fail "the models were not asked of Pi"; }
sleep 0.5; shot 84-ai-models
xdotool type --delay 20 "two"; sleep 0.3; xdotool key Return
until_true 50 ai_is model '"fake/echo-two"' || { cat "$set"; fail "the chosen model is not in the file"; }
until_true 50 heard '"type":"set_model","provider":"fake","modelId":"echo-two"' || { cat "$out/pi-heard.txt"; fail "Pi was not told to use the chosen model"; }
# An API key is checked by Pi and kept by the keyring, here a stand-in secret-tool that writes it to a file. The settings
# file names the provider only, and the next Pi has the key in its environment.
cat > "$out/bin/secret-tool" <<'TOOL'
#!/bin/sh
for a; do last=$a; done
f="$(dirname "$0")/../keyring-$last"
case $1 in store) cat > "$f" ;; lookup) [ -f "$f" ] && cat "$f" ;; clear) rm -f "$f" ;; esac
TOOL
chmod +x "$out/bin/secret-tool"
xdotool key ctrl+k; sleep 0.3; xdotool type --delay 20 "keys"; xdotool key Return; sleep 0.5
xdotool key Return; sleep 0.3
xdotool type --delay 20 "sk-drive-made-up"; sleep 0.3
shot 85-ai-key-typed
xdotool key Return
until_true 50 ai_is keys '["anthropic"]' || { cat "$set"; fail "the kept key is not named in the file"; }
[ "$(cat "$out/keyring-anthropic")" = sk-drive-made-up ] || fail "the key did not reach the keyring"
grep -q sk-drive-made-up "$set" "$out/log.txt" && fail "the key is in the settings file or the log"
sleep 0.5; shot 86-ai-keys
xdotool key Escape; sleep 0.3
xdotool type --delay 20 "with a key"; xdotool key Return
until_true 50 heard 'started, key given' || { cat "$out/pi-heard.txt"; fail "the next Pi did not get the key"; }
xdotool key ctrl+shift+c
until_true 10 copied "A stand-in answer." || fail "the clipboard has '$(timeout 2 xclip -o -selection clipboard)' and not the answer"
# With tools on, Pi starts again with Orlok's ask extension and without its own file and shell tools. A tool call
# waits for the person, and Return allows it for this chat.
python3 -c 'import json, sys; f = sys.argv[1]; s = json.load(open(f)); s.setdefault("ai", {})["tools"] = True; json.dump(s, open(f, "w"), indent=2)' "$set"
sleep 1
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool key Tab; sleep 0.3; xdotool key ctrl+n; sleep 0.3
xdotool type --delay 20 "use the tool"; xdotool key Return
until_true 50 heard 'args: .*--no-builtin-tools.*orlok-ask.js' || { cat "$out/pi-heard.txt"; fail "Pi did not start with Orlok's ask extension"; }
heard 'args: .*--no-builtin-tools.*--no-tools' && fail "Pi has tools both on and off"
sleep 0.5; shot 87-mcp-question
xdotool key Return
until_true 50 heard '"type":"extension_ui_response","id":"t1","value":"Allow"' || { cat "$out/pi-heard.txt"; fail "Return did not allow the tool call"; }
sleep 0.5; shot 88-chat-tool
# With tools on, the chat's actions open the servers Pi knows, and a server is added by its name and command through
# `pi mcp add`. Orlok never writes Pi's file of servers.
xdotool key ctrl+k; sleep 0.3; xdotool type --delay 20 "mcp servers"; xdotool key Return
until_true 50 heard 'mcp: mcp list --json' || { cat "$out/pi-heard.txt"; fail "Pi was not asked for its servers"; }
sleep 0.5; xdotool key Return; sleep 0.3
xdotool type --delay 20 "adder"; xdotool key Return; sleep 0.3
xdotool type --delay 10 "node adder.js"; xdotool key Return
until_true 50 heard 'mcp: mcp add adder -- node adder.js' || { cat "$out/pi-heard.txt"; fail "the server was not added through Pi"; }
until_true 50 sh -c "[ \$(grep -c 'mcp: mcp list' '$out/pi-heard.txt') -ge 2 ]" || fail "Pi was not asked for its servers again"
sleep 0.5; shot 89-settings-mcp
xdotool key Escape Escape Escape
# Chat History lists the chats in the files Pi keeps, here one written as Pi would, and Return opens it in Pi.
mkdir -p "$XDG_DATA_HOME/orlok/ai/sessions"
past="$XDG_DATA_HOME/orlok/ai/sessions/2026-12-20T09-00-00-000Z_drive.jsonl"
printf '%s\n' '{"type":"session","version":3,"id":"drive","timestamp":"2026-12-20T09:00:00.000Z","cwd":"/"}' \
  '{"type":"message","id":"a1","parentId":null,"timestamp":"2026-12-20T09:00:01.000Z","message":{"role":"user","content":[{"type":"text","text":"An earlier question"}]}}' \
  '{"type":"message","id":"a2","parentId":"a1","timestamp":"2026-12-20T09:00:02.000Z","message":{"role":"assistant","content":[{"type":"text","text":"An earlier answer."}]}}' > "$past"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool key Tab; sleep 0.3
xdotool key ctrl+k; sleep 0.3; xdotool type --delay 20 "history"; xdotool key Return
sleep 0.5; shot 90-chat-history
xdotool key Return
until_true 50 heard "\"type\":\"switch_session\",\"sessionPath\":\"$past\"" || { cat "$out/pi-heard.txt"; fail "Return did not open the earlier chat in Pi"; }
sleep 0.5; shot 91-chat-reopened
xdotool key Escape Escape
# Sign In in the actions lists the plans. Return on one opens the provider's page, here caught by a stand-in xdg-open,
# and the address the browser ends on can be pasted when it cannot come back.
printf '#!/bin/sh\necho "$@" >> "$(dirname "$0")/../opened.txt"\n' > "$out/bin/xdg-open"; chmod +x "$out/bin/xdg-open"
xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3
xdotool key Tab; sleep 0.3
xdotool key ctrl+k; sleep 0.3; xdotool type --delay 20 "sign in"; xdotool key Return
until_true 50 heard '"message":"/orlok-sign-ins"' || { cat "$out/pi-heard.txt"; fail "the plans did not ask Pi which are signed in"; }
sleep 0.5; shot 92-ai-sign-in
xdotool key Return
until_true 50 heard '"message":"/orlok-sign-in openai"' || { cat "$out/pi-heard.txt"; fail "Return did not start the sign-in"; }
until_true 50 grep -q 'https://auth.example.invalid/authorize?client=orlok' "$out/opened.txt" || fail "the provider's page was not opened"
on_screen || { xdotool key alt+space; until_true 30 on_screen; until_true 20 front Orlok; sleep 0.3; }
xdotool type --delay 10 "http://127.0.0.1:1455/auth/callback?code=made-up"; sleep 0.3
shot 93-ai-sign-in-paste
xdotool key Return
until_true 50 heard '"type":"extension_ui_response","id":"q1","value":"http://127.0.0.1:1455/auth/callback?code=made-up"' || { cat "$out/pi-heard.txt"; fail "the pasted address did not reach Pi"; }
sleep 0.5; shot 94-ai-signed-in
"$bin" quit; ended 0 quit
# Quitting ends Pi too.
sleep 0.5; pgrep -f "$out/bin/pi --mode rpc" > /dev/null && fail "Pi still runs after quitting"
rm -f "$out/pi-heard.txt.added"; rm "$out/bin/pi" "$out/pi-heard.txt" "$out/bin/secret-tool" "$out/keyring-anthropic" "$out/bin/xdg-open" "$out/opened.txt"

# Held by another program, the shortcut is refused in words, and another one works. It can start unseen.
"$bin" start --shortcut ctrl+f9 > "$out/log.txt" 2>&1 & app=$!
until_true 50 grep -q "ready, press ctrl+f9" "$out/log.txt" || { cat "$out/log.txt"; fail "it did not get ready"; }
sleep 0.3; gone || fail "start showed the panel"
XDG_RUNTIME_DIR="$out" "$bin" start --shortcut ctrl+f9 > "$out/second.txt" 2>&1 & kids="$kids $!"
until_true 50 grep -q "another program has ctrl+f9" "$out/second.txt" || { cat "$out/second.txt"; fail "it did not say that the shortcut is taken"; }
kill $!
xdotool key ctrl+F9; until_true 30 on_screen || fail "the other shortcut did not open it"
kill -9 $app; wait $app 2>/dev/null || true; app=
# After a crash the next one starts as if nothing happened.
open
"$bin" quit; ended 0 quit
echo "drove the real window: opens over other apps, hovers, scrolls, searches, opens a menu, runs a row, comes and goes with the shortcut and other copies, finds and opens apps"
