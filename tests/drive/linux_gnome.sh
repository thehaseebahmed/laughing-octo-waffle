#!/bin/bash
# Runs the packaged app in GNOME, as Ubuntu has it, on no screen: the welcome gives it Alt+Space, the settings give it other
# keys, and GNOME gets back what it used them for.
# usage: linux_gnome.sh PROGRAM OUT_DIR
set -eu
if [ -z "${ORLOK_IN_GNOME:-}" ]; then
    program=$(realpath "$1"); mkdir -p "$2"; out=$(realpath "$2")
    home=$(mktemp -d); mkdir -m 700 "$home/run"
    # A home and a bus of its own, before the bus starts what writes GNOME's settings.
    exec env ORLOK_IN_GNOME=1 HOME="$home" XDG_RUNTIME_DIR="$home/run" XDG_DATA_HOME="$home/data" XDG_CONFIG_HOME="$home/config" XDG_CACHE_HOME="$home/cache" \
        XDG_CURRENT_DESKTOP=ubuntu:GNOME XDG_SESSION_TYPE=wayland GSETTINGS_BACKEND=dconf NO_AT_BRIDGE=1 LC_ALL=C.UTF-8 dbus-run-session -- "$0" "$program" "$out"
fi
program=$1; out=$2; kids=""
unset DISPLAY WAYLAND_DISPLAY
trap 'kill $kids 2>/dev/null || true' EXIT
fail() { shot failed || true; echo "FAILED: $1"; tail -n 20 "$HOME/orlok.txt" 2>/dev/null; exit 1; }
until_true() { local n=$1; shift; for _ in $(seq "$n"); do "$@" && return 0; sleep 0.1; done; return 1; }

# GNOME looks for services that only a whole computer has. An empty bus in their place is enough.
export DBUS_SYSTEM_BUS_ADDRESS="unix:path=$HOME/run/system"
dbus-daemon --session --nofork --address="$DBUS_SYSTEM_BUS_ADDRESS" >/dev/null 2>&1 & kids="$kids $!"
until_true 50 test -S "$HOME/run/system" || fail "there is no bus"
gsettings set org.gnome.shell welcome-dialog-last-shown-version 999
gsettings set org.gnome.desktop.notifications show-banners false
gsettings set org.gnome.mutter center-new-windows true # as Ubuntu has it
gnome-shell --headless --wayland --no-x11 --virtual-monitor 1280x800 --unsafe-mode > "$HOME/shell.txt" 2>&1 & kids="$kids $!"
ask() { gdbus call --session --dest org.gnome.Shell --object-path /org/gnome/Shell --method org.gnome.Shell.Eval "$1" 2>/dev/null; }
ready() { [ -S "$HOME/run/wayland-0" ] && ask "Main.layoutManager._startingUp" | grep -q "'false'"; }
until_true 200 ready || { tail "$HOME/shell.txt"; fail "GNOME did not start"; }
export WAYLAND_DISPLAY=wayland-0
/usr/libexec/gsd-media-keys > "$HOME/keys.txt" 2>&1 & kids="$kids $!"
ask "Main.overview.hide(); let C = imports.gi.Clutter, seat = C.get_default_backend().get_default_seat();
     global.keys = seat.create_virtual_device(C.InputDeviceType.KEYBOARD_DEVICE); global.mouse = seat.create_virtual_device(C.InputDeviceType.POINTER_DEVICE);
     global.t = () => imports.gi.GLib.get_monotonic_time(); 1" > /dev/null

# press KEY...: X11's numbers, held together
press() {
    local down="" up=""
    for k in "$@"; do down="$down global.keys.notify_keyval(global.t(), $k, 1);"; up="global.keys.notify_keyval(global.t(), $k, 0); $up"; done
    ask "$down 1" > /dev/null; sleep 0.05; ask "$up 1" > /dev/null; sleep 0.1
}
click() { ask "global.mouse.notify_absolute_motion(global.t(), $1, $2); 1" > /dev/null; sleep 0.2; ask "global.mouse.notify_button(global.t(), 1, 1); 1" > /dev/null; sleep 0.1; ask "global.mouse.notify_button(global.t(), 1, 0); 1" > /dev/null; sleep 0.3; }
shot() { ask "const {Shell, Gio} = imports.gi; let f = Gio.File.new_for_path('$out/$1.png').replace(null, false, 0, null), s = new Shell.Screenshot(); s.screenshot(false, f, (o, r) => { s.screenshot_finish(r); f.close(null); }); 1" > /dev/null; sleep 1; }
# Where the window in front stands: left and top.
place() { read -r left top <<< "$(ask "let r = global.display.focus_window.get_frame_rect(); r.x + ' ' + r.y" | sed 's/[^0-9 ]//g')"; }
front() { ask "global.display.focus_window ? global.display.focus_window.get_title() : ''" | grep -q "\"$1\""; }
behind() { ! front "$1"; }
own() { gsettings get org.gnome.desktop.wm.keybindings "$1"; }
own_is() { [ "$(own "$1")" = "$2" ]; }
said() { grep -q "$1" "$HOME/orlok.txt"; }
alt=0xffe9; super=0xffeb; control=0xffe3; space=0x20; escape=0xff1b

foot --title=Work > /dev/null 2>&1 & kids="$kids $!"
until_true 100 front Work || fail "the terminal did not come"
menu=$(own activate-window-menu); languages=$(own switch-input-source)

# The first start. The welcome proposes the keys, and nothing is changed before Start.
"$program" > "$HOME/orlok.txt" 2>&1 & kids="$kids $!"
until_true 200 front "Orlok Settings" || fail "the welcome did not come"
until_true 50 said "pick a shortcut in the settings" || fail "it did not see that this is GNOME"
sleep 1; shot 56-gnome-welcome
own_is activate-window-menu "$menu" || fail "GNOME's keys were changed without a question"
place
click $((left + 841)) $((top + 413))
until_true 100 front Orlok || fail "the launcher did not come after the welcome"
until_true 50 said "GNOME opens it with <Alt>space" || fail "GNOME did not get the shortcut"
own_is activate-window-menu "[]" || own_is activate-window-menu "@as []" || fail "GNOME kept Alt+Space for itself"
press $escape; until_true 50 front Work || fail "Escape did not close it"
sleep 1

# What the person who found this pressed.
press $alt $space
until_true 50 front Orlok || fail "Alt+Space did not open it"
for k in 0x36 0x2a 0x38; do press $k; done
sleep 0.5; shot 57-gnome-opened
press $alt $space; until_true 50 front Work || fail "Alt+Space did not close it"
press $alt $space; until_true 50 front Orlok || fail "Alt+Space did not open it again"

# Other keys, picked in the settings. The window menu gets its own back.
press $escape; press $escape; until_true 50 front Work || fail "it did not close"
press $alt $space; until_true 50 front Orlok || fail "Alt+Space did not open it a third time"
press $control 0x2c; until_true 100 front "Orlok Settings" || fail "the settings did not open"
sleep 1; shot 58-gnome-settings
place
click $((left + 734)) $((top + 107))
until_true 50 said "GNOME opens it with <Super>space" || fail "the other keys were not set"
own_is activate-window-menu "$menu" || fail "GNOME did not get its window menu back: $(own activate-window-menu)"
own_is switch-input-source "['XF86Keyboard']" || fail "GNOME kept Super+Space for itself"
# GNOME puts no title bar on the window, so it has a button of its own.
click $((left + 853)) $((top + 26)); until_true 50 front Work || fail "the settings did not close"
sleep 1; press $super $space; until_true 50 front Orlok || fail "Super+Space did not open it"
press $escape; until_true 50 front Work

# Without a shortcut, GNOME is as it was.
"$program" toggle; until_true 50 front Orlok || fail "toggle did not open it"
press $control 0x2c; until_true 100 front "Orlok Settings" || fail "the settings did not open again"
sleep 1; place; click $((left + 585)) $((top + 107))
until_true 50 own_is switch-input-source "$languages" || fail "GNOME did not get its other keys back: $(own switch-input-source)"
gsettings get org.gnome.settings-daemon.plugins.media-keys custom-keybindings | grep -q orlok && fail "the shortcut is still there"
"$program" quit
echo "gnome: all steps passed"
