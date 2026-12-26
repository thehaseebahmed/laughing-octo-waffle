#!/bin/sh
# Looks for the tray icon in a real desktop panel, Xfce's, and uses it with the mouse.
# usage: linux_tray.sh PROGRAM OUT_DIR
set -eu
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); mkdir -p "$2"; out=$(cd "$2" && pwd)
if [ -z "${ORLOK_TRAY_TEST:-}" ]; then
    # A session bus and settings of its own, so nothing of the person's is touched.
    home="$out/tray"; rm -rf "$home"; mkdir -p "$home/config/xfce4/xfconf/xfce-perchannel-xml" "$home/data"; mkdir -m 700 "$home/run"
    export ORLOK_TRAY_TEST=1 XDG_RUNTIME_DIR="$home/run" XDG_CONFIG_HOME="$home/config" XDG_CACHE_HOME="$home/cache" XDG_DATA_HOME="$home/data"
    cp "$(dirname "$0")/xfce4-panel.xml" "$home/config/xfce4/xfconf/xfce-perchannel-xml/"
    exec dbus-run-session -- "$0" "$bin" "$out" 2>/dev/null
fi
app=; kids=
trap 'kill $app $kids 2>/dev/null || true' EXIT
fail() { echo "FAILED: $*"; cat "$out/tray.txt" 2>/dev/null; exit 1; }
until_true() { n=$1; shift; until "$@" >/dev/null 2>&1; do n=$((n - 1)); [ $n -gt 0 ] || return 1; sleep 0.1; done; }
shot() { sleep 0.4; import -window root "$out/$1.png"; }
on_screen() { xdotool search --onlyvisible --name '^Orlok$'; }
registered() { gdbus call --session -d org.kde.StatusNotifierWatcher -o /StatusNotifierWatcher -m org.freedesktop.DBus.Properties.Get org.kde.StatusNotifierWatcher RegisteredStatusNotifierItems | grep -q "StatusNotifierItem-$app-1"; }

export DISPLAY=:98; unset WAYLAND_DISPLAY || true
Xvfb :98 -screen 0 1280x800x24 >/dev/null 2>&1 & kids="$kids $!"
until_true 100 xdpyinfo || fail "no X server"
openbox >/dev/null 2>&1 & kids="$kids $!"
# The program starts before the panel, as at login.
"$bin" start --shortcut ctrl+f9 > "$out/tray.txt" 2>&1 & app=$!
until_true 100 grep -q ready "$out/tray.txt" || fail "it did not get ready"
xfce4-panel --disable-wm-check >/dev/null 2>&1 & kids="$kids $!"
until_true 200 registered || fail "the panel does not know the icon"
# Taken away and put back in the settings, while it runs.
settings="$XDG_CONFIG_HOME/orlok/settings.json"
sed -i 's/"showInTray": true/"showInTray": false/' "$settings"
until_true 30 sh -c "! $(command -v gdbus) call --session -d org.kde.StatusNotifierWatcher -o /StatusNotifierWatcher -m org.freedesktop.DBus.Properties.Get org.kde.StatusNotifierWatcher RegisteredStatusNotifierItems | grep -q $app-1" || fail "the icon stayed when the settings said no"
sed -i 's/"showInTray": false/"showInTray": true/' "$settings"
until_true 50 registered || fail "the icon did not come back"
sleep 1.5
shot 11-tray

front() { [ "$(xdotool getactivewindow getwindowname 2>/dev/null)" = Orlok ]; }

# The icon is the rightmost thing on the panel. Dark ink there means that it was found and drawn.
ink=$(convert "$out/11-tray.png" -crop 28x28+1250+2 +repage -colorspace Gray -threshold 40% -format '%[fx:int(w*h*(1-mean))]' info:)
[ "$ink" -gt 40 ] || fail "the panel shows no picture for the icon ($ink dark pixels)"
xdotool mousemove 1262 14; sleep 0.5; xdotool click 3; sleep 0.6
shot 12-tray-menu
# The first row opens it, and so does a click on the icon.
xdotool key Down Return
until_true 30 on_screen || fail "Open in the menu did not open it"
until_true 30 front || fail "it has no keyboard"
sleep 0.3; xdotool key Escape
until_true 30 sh -c "! xdotool search --onlyvisible --name '^Orlok\$'" || fail "Escape did not hide it"
xdotool mousemove 1262 14 click 1
until_true 30 on_screen || fail "a click on the icon did not open it"
until_true 30 front || fail "it has no keyboard"
sleep 0.3; xdotool key Escape; sleep 0.4
# With tiling on, the tray says which workspace is in view, beside the icon where it can and in its tooltip.
label() { gdbus call --session -d "org.kde.StatusNotifierItem-$app-1" -o /StatusNotifierItem -m org.freedesktop.DBus.Properties.Get org.kde.StatusNotifierItem XAyatanaLabel; }
xmessage -title tiled -geometry 300x200+300+300 tiled >/dev/null 2>&1 & kids="$kids $!"
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["tiling"]["enabled"] = True; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$settings"
until_true 50 sh -c "$(command -v gdbus) call --session -d org.kde.StatusNotifierItem-$app-1 -o /StatusNotifierItem -m org.freedesktop.DBus.Properties.Get org.kde.StatusNotifierItem XAyatanaLabel | grep -q \"'1'\"" || fail "the tray does not say workspace 1: $(label)"
python3 -c 'import json, os, sys; f = sys.argv[1]; s = json.load(open(f)); s["tiling"]["enabled"] = False; json.dump(s, open(f + "~", "w"), indent=2); os.replace(f + "~", f)' "$settings"
until_true 50 sh -c "$(command -v gdbus) call --session -d org.kde.StatusNotifierItem-$app-1 -o /StatusNotifierItem -m org.freedesktop.DBus.Properties.Get org.kde.StatusNotifierItem XAyatanaLabel | grep -q \"''\"" || fail "the tray still says a workspace after tiling was switched off: $(label)"
xdotool mousemove 1262 14; sleep 0.2
xdotool click 3; sleep 0.6; xdotool key Up Return
until_true 30 sh -c "! kill -0 $app" || fail "Quit in the menu did not end it"
app=
echo "drove the tray icon: shown in a real panel, opens the launcher by click and by menu, says the workspace while tiling, and quits it"
