#!/usr/bin/env bash
# Runs the KWin script in a real KWin with no screen, and plays Orlok's side against it.
# Needs kwin_wayland (5.27 or 6), KDE's shortcut service (kglobalaccel), gjs and GTK 4. It runs on a bus and in
# a home of its own, so the person's own session is not touched. Usage: desktop/tests/live_kwin.sh
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
script="$(cd "$here/../kde/orlok-bridge/contents/code" && pwd)/main.js"

home="$(mktemp -d)"
trap 'rm -rf "$home"' EXIT
mkdir -p "$home/run"
chmod 700 "$home/run"
export HOME="$home" XDG_RUNTIME_DIR="$home/run" XDG_CONFIG_HOME="$home/.config" XDG_DATA_HOME="$home/.local/share"
export QT_QPA_PLATFORM=offscreen

dbus-run-session -- bash -c '
set -euo pipefail
kwin_wayland --virtual --no-lockscreen --width 1920 --height 1080 --socket orlok-test >"$HOME/kwin.log" 2>&1 &
kwin=$!
for _ in $(seq 100); do
    gdbus introspect --session --dest org.kde.KWin --object-path /Scripting >/dev/null 2>&1 && break
    sleep 0.2
done
status=0
WAYLAND_DISPLAY=orlok-test GDK_BACKEND=wayland GSK_RENDERER=cairo GTK_A11Y=none QT_QPA_PLATFORM= \
    gjs -m "'"$here"'/live_kwin_client.js" "'"$script"'" || status=$?
if grep -iE "main.js.*(error|TypeError|ReferenceError)" "$HOME/kwin.log" >/dev/null; then
    echo "FAIL - KWin logged errors from the script"; grep -iE "main.js" "$HOME/kwin.log" | tail -20; status=1
else
    echo "ok - no errors from the script in KWin'"'"'s log"
fi
kill "$kwin" 2>/dev/null || true
wait "$kwin" 2>/dev/null || true
if [ "$status" != 0 ]; then tail -40 "$HOME/kwin.log"; fi
exit "$status"
'
