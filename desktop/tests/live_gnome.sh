#!/usr/bin/env bash
# Runs the GNOME extension in a real GNOME Shell with no screen, and plays Orlok's side against it.
# Needs gnome-shell 45 or later, gjs and GTK 4. Nothing of the person's own session is touched: it runs on a
# bus and in a home of its own. Usage: desktop/tests/live_gnome.sh
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
ext="$here/../gnome/orlok-bridge@orlok.dev"
uuid="orlok-bridge@orlok.dev"

home="$(mktemp -d)"
trap 'rm -rf "$home"' EXIT
mkdir -p "$home/.local/share/gnome-shell/extensions" "$home/run"
chmod 700 "$home/run"
cp -r "$ext" "$home/.local/share/gnome-shell/extensions/$uuid"

export HOME="$home" XDG_RUNTIME_DIR="$home/run" XDG_CONFIG_HOME="$home/.config" XDG_DATA_HOME="$home/.local/share"
export GSETTINGS_BACKEND=keyfile

dbus-run-session -- bash -c '
set -euo pipefail
gsettings set org.gnome.shell enabled-extensions "[\"'"$uuid"'\"]"
gsettings set org.gnome.shell disable-user-extensions false
gnome-shell --headless --wayland --no-x11 --virtual-monitor 1920x1080 --wayland-display=orlok-test >"$HOME/shell.log" 2>&1 &
shell=$!
for _ in $(seq 100); do
    gdbus introspect --session --dest dev.orlok.Shell --object-path /dev/orlok/Shell >/dev/null 2>&1 && break
    sleep 0.2
done
status=0
WAYLAND_DISPLAY=orlok-test GDK_BACKEND=wayland GSK_RENDERER=cairo GTK_A11Y=none gjs -m "'"$here"'/live_gnome_client.js" || status=$?
# Switching the extension off and on again must leave nothing behind and raise nothing.
gnome-extensions disable "'"$uuid"'" && sleep 0.5 && gnome-extensions enable "'"$uuid"'" && sleep 0.5 && gnome-extensions disable "'"$uuid"'" && sleep 0.5
if gdbus introspect --session --dest dev.orlok.Shell --object-path /dev/orlok/Shell >/dev/null 2>&1; then
    echo "FAIL - the bus name is still there after switching the extension off"; status=1
else
    echo "ok - switching it off takes its name off the bus"
fi
if grep -E "JS ERROR|JS WARNING|Gjs-CRITICAL" "$HOME/shell.log" | grep -i "orlok" >/dev/null; then
    echo "FAIL - GNOME Shell logged errors from the extension"; status=1
else
    echo "ok - no errors from the extension in GNOME Shell'"'"'s log"
fi
kill "$shell" 2>/dev/null || true
wait "$shell" 2>/dev/null || true
if [ "$status" != 0 ]; then grep -iE "orlok|JS ERROR|extension" "$HOME/shell.log" | tail -40; fi
exit "$status"
'
