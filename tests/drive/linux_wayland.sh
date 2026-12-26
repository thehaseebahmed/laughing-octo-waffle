#!/bin/sh
# Runs the real program in a Wayland session without a screen: sway, which has layer-shell. Drives it with key
# presses from wtype, and fails if it does not do what a person would see it do.
# usage: linux_wayland.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
app=; kids=
trap 'kill $app $kids 2>/dev/null || true' EXIT
fail() { cat "$out/wayland-log.txt" 2>/dev/null || true; echo "FAILED: $*"; exit 1; }
until_true() { n=$1; shift; until "$@" >/dev/null 2>&1; do n=$((n - 1)); [ $n -gt 0 ] || return 1; sleep 0.1; done; }

run=$(mktemp -d); chmod 700 "$run"
unset DISPLAY WAYLAND_DISPLAY SWAYSOCK || true
export XDG_RUNTIME_DIR="$run" XDG_CONFIG_HOME="$run/config" XDG_CACHE_HOME="$run/cache" XDG_DATA_HOME="$run/data" LC_ALL=C.UTF-8
printf 'output * resolution 1280x800 background #3a6ea5 solid_color\ndefault_border none\nxwayland disable\n' > "$run/sway.conf"
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$run/sway.conf" > "$out/sway.txt" 2>&1 & kids="$kids $!"
until_true 50 sh -c "ls '$run' | grep -q '^wayland-[0-9]*$'" || fail "no Wayland session"
WAYLAND_DISPLAY=$(ls "$run" | grep '^wayland-[0-9]*$' | head -1); export WAYLAND_DISPLAY
# The program finds Sway by its socket, as on a real desktop, and only this session's own.
until_true 50 sh -c "ls '$run'/sway-ipc.*.sock" || fail "no Sway socket"
SWAYSOCK=$(ls "$run"/sway-ipc.*.sock); export SWAYSOCK
# bus NAME: a session bus of its own, which starts no other programs, so a real portal on this machine stays out.
bus() {
    printf '<busconfig><type>session</type><listen>unix:path=%s</listen><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$run/$1" > "$run/$1.conf"
    dbus-daemon --config-file="$run/$1.conf" --nofork > /dev/null 2>&1 & kids="$kids $!"
    until_true 50 [ -S "$run/$1" ] || fail "no session bus"
    export DBUS_SESSION_BUS_ADDRESS="unix:path=$run/$1"
}
bus bus
# A keyboard that stays, as a real one does. The ones of the other calls come and go.
wtype -s 1000000 -k Shift_L & kids="$kids $!"
# A program that the launcher has to appear over and paste into.
foot --app-id=foot sh -c "cat > '$run/typed.txt'" > /dev/null 2>&1 & kids="$kids $!"
sleep 1

shot() { grim "$out/$1.png"; }
# The launcher is dark, or light, over a middle that is the terminal's grey. Its search line is where nothing else draws.
colour() { grim -g '620,170 1x1' -t ppm - | tail -c 3 | od -An -tu1 | tr -s ' '; }
bare=$(colour)
on_screen() { [ "$(colour)" != "$bare" ]; }
gone() { ! on_screen; }
said() { grep -qF "$1" "$out/wayland-log.txt"; }
key() { wtype -k "$1"; sleep 0.3; }
# begin ARGS...: starts it and waits until it knows who takes the shortcut.
begin() { "$bin" "$@" > "$out/wayland-log.txt" 2>&1 & app=$!; until_true 150 said "ready, " || fail "it did not get ready"; }

# No portal for shortcuts here, so a person makes one, and the welcome says how.
begin; sleep 1; shot 50-wayland-welcome
said "make a shortcut in your desktop's settings that runs: $bin toggle" || fail "it did not say how to open it"
gone || fail "the launcher is in front of the welcome"
key Escape; until_true 50 on_screen || fail "the launcher did not come after the welcome"
key Escape; until_true 30 gone || fail "Escape did not hide it"

"$bin" toggle; until_true 50 on_screen || fail "toggle did not open it"
wtype '12*4'; sleep 0.5; shot 51-wayland-sum
on_screen || fail "it went away while somebody typed"
wtype -M alt -k Return -m alt; until_true 30 gone || fail "it stayed after pasting"
sleep 0.7; key Return
until_true 30 grep -qx 48 "$run/typed.txt" || { cat "$run/typed.txt"; fail "the answer did not arrive in the terminal"; }

# Return only copies, and a notice near the lower edge says so.
"$bin" toggle; until_true 50 on_screen || fail "it did not open for another sum"
wtype -M ctrl -k a -m ctrl; wtype '7*6'; sleep 0.4; key Return; until_true 30 gone || fail "it stayed after copying"
shot 55-wayland-notice
[ "$(timeout 5 wl-paste --no-newline)" = 42 ] || fail "the clipboard has something else than the answer"

# The clipboard history sees what other programs copy.
printf 'first from outside' | wl-copy; sleep 0.4
printf 'https://example.com/second' | wl-copy; sleep 0.4
clips="$XDG_DATA_HOME/orlok/clipboard.jsonl"
"$bin" toggle; until_true 50 on_screen || fail "it did not open again"
key Tab; sleep 0.4; shot 52-wayland-clipboard
grep -q "first from outside" "$clips" && grep -q "example.com/second" "$clips" || { cat "$clips"; fail "it did not notice what was copied"; }
key Down; key Return; until_true 30 gone || fail "it stayed after pasting an older copy"
sleep 0.7; key Return
until_true 30 grep -qx "first from outside" "$run/typed.txt" || { cat "$run/typed.txt"; fail "the older copy did not arrive in the terminal"; }

# Switching windows: the desktop's list of windows has two terminals of their own, and Return brings the one found.
set="$XDG_CONFIG_HOME/orlok/settings.json"
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["windows"]["enabled"] = True; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
for t in alpha-notes beta-list; do foot --app-id=foot --title=$t sleep 600 > /dev/null 2>&1 & kids="$kids $!"; sleep 0.7; done
"$bin" toggle; until_true 50 on_screen || fail "it did not open for the windows"
wtype 'switch windows'; sleep 0.4; key Return; sleep 0.8; shot 56-wayland-windows
wtype alpha; sleep 0.4; key Return; until_true 30 gone || fail "it stayed after switching to a window"
focused() { swaymsg -s "$(ls "$run"/sway-ipc.*.sock)" -t get_tree | python3 -c 'import json, sys
def walk(n):
    if n.get("focused"): print(n.get("name")); return
    for k in n.get("nodes", []) + n.get("floating_nodes", []): walk(k)
walk(json.load(sys.stdin))'; }
n=30; until [ "$(focused)" = alpha-notes ]; do n=$((n - 1)); [ $n -gt 0 ] || fail "Return did not switch to the window that was found, $(focused) has the keyboard"; sleep 0.1; done

# On Sway, Orlok does no tiling of its own: once tiling is on, its tiling rows are Sway's own commands, sent over Sway's socket.
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s.setdefault("tiling", {})["enabled"] = True; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$set"
workspace() { swaymsg -t get_workspaces | python3 -c 'import json, sys; print([w["name"] for w in json.load(sys.stdin) if w["focused"]][0])'; }
sleep 1
"$bin" toggle; until_true 50 on_screen || fail "it did not open for a tiling row"
wtype 'go to workspace 2'; sleep 0.5; shot 57-wayland-sway-tiling; key Return
# Workspace 2 is empty, so the desktop's own colour shows where the launcher was: that it went is seen back on 1.
n=30; until [ "$(workspace)" = 2 ]; do n=$((n - 1)); [ $n -gt 0 ] || fail "Sway did not go to workspace 2, it shows $(workspace)"; sleep 0.1; done
swaymsg workspace number 1 > /dev/null; until_true 30 gone || fail "it stayed after a tiling row"
said "did not take" && fail "it says that Sway did not take the command"

# The settings are an ordinary window.
"$bin" toggle; until_true 50 on_screen; wtype -M ctrl -k comma -m ctrl; sleep 1; shot 53-wayland-settings
swaymsg -s "$(ls "$run"/sway-ipc.*.sock)" -t get_tree | grep -q '"app_id": "orlok-settings"' || fail "the settings did not open"
key Escape; "$bin" quit; until_true 30 sh -c "! kill -0 $app" || fail "it did not quit"; app=

# With a portal the desktop takes the shortcut, and says with which keys.
bus portal-bus
"${BLOOD_CC:-clang-19}" -std=c23 -D_GNU_SOURCE "$here/portal.c" -o "$run/portal"
"$run/portal" "Meta+Space" > "$out/portal.txt" & kids="$kids $!"
until_true 50 sh -c "dbus-send --session --dest=org.freedesktop.DBus --print-reply / org.freedesktop.DBus.ListNames | grep -q portal.Desktop" || fail "the stand-in for the portal did not start"
begin start
said "your desktop opens it with Meta+Space" || fail "it did not hear which keys the desktop took"
grep -qx "preferred_trigger=ALT+space" "$out/portal.txt" || { cat "$out/portal.txt"; fail "it asked for other keys"; }
gone || fail "it opened by itself"
press() { dbus-send --session --dest=org.freedesktop.portal.Desktop --print-reply /org/freedesktop/portal/desktop orlok.Test.Press > /dev/null; }
press; until_true 50 on_screen || fail "the desktop's shortcut did not open it"
press; until_true 30 gone || fail "the desktop's shortcut did not close it"
press; until_true 50 on_screen; wtype -M ctrl -k comma -m ctrl; sleep 1; shot 54-wayland-portal
key Escape; "$bin" quit; until_true 30 sh -c "! kill -0 $app" || fail "it did not quit"; app=
echo "drove the real window on Wayland: opens over other apps by command and by the desktop's shortcut, takes keys, pastes into a terminal, keeps what is copied, and sends Sway its own tiling commands"
