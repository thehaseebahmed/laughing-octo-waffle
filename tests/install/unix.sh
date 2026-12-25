#!/bin/sh
# Installs what pack-release.sh made as a person would, with the pasted line, then updates it, spoils it and removes it.
# On a Mac it puts Orlok among the real applications, so there it only runs in CI.
# usage: unix.sh RELEASE_DIR OUT_DIR    RELEASE_DIR has the one packed file of this system.
set -eu
cd "$(dirname "$0")/../.."
release=$(cd "$1" && pwd); mkdir -p "$2"; out=$(cd "$2" && pwd)
work=$(mktemp -d); kids=
trap 'for k in $kids; do kill "$k" 2>/dev/null || true; done; rm -rf "${work:?}"' EXIT
fail() { echo "FAILED: $*"; cat "$work/said" 2>/dev/null; exit 1; }
sum() { if command -v sha256sum >/dev/null; then sha256sum "$@"; else shasum -a 256 "$@"; fi; }
said() { grep -q "$1" "$work/said" || fail "it did not say '$1'"; }

# A release of our own, as draft-release.sh would make it.
mkdir "$work/www" "$work/www/good" "$work/www/bad" "$work/www/empty"
cp "$release"/Orlok-* install.sh install.ps1 "$work/www/good/"
(cd "$work/www/good" && sum Orlok-* install.sh install.ps1 > SHA256SUMS.txt)
cp "$work"/www/good/* "$work/www/bad/"
for f in "$work"/www/bad/Orlok-*; do printf 'x' >> "$f"; done
port=8791
python3 -m http.server $port --bind 127.0.0.1 --directory "$work/www" >/dev/null 2>&1 & kids="$kids $!"
at=http://127.0.0.1:$port
n=0; until curl -fs -o /dev/null $at/good/install.sh; do n=$((n + 1)); [ $n -lt 50 ] || fail "no server"; sleep 0.1; done
# paste WHERE ARGS...: what a person pastes
paste() { where=$1; shift; curl -fsSL "$at/good/install.sh" | ORLOK_FROM="$at/$where" sh -s -- "$@" > "$work/said" 2>&1; }

case $(uname -s) in
Darwin)
    [ -n "${CI:-}" ] || { echo "not on a person's own Mac: this puts Orlok among the real applications"; exit 0; }
    app=/Applications/Orlok.app; bin=$app/Contents/MacOS/orlok; root=$app; data="$HOME/Library/Application Support/Orlok"
    [ ! -e "$app" ] || fail "there is an Orlok already" ;;
*)
    export HOME="$work/home" XDG_RUNTIME_DIR="$work/run"; mkdir "$HOME"; mkdir -m 700 "$XDG_RUNTIME_DIR"
    unset XDG_DATA_HOME XDG_CONFIG_HOME XDG_CACHE_HOME WAYLAND_DISPLAY 2>/dev/null || true
    root="$HOME/.local"; bin="$root/bin/orlok"; data="$root/share/orlok"
    export DISPLAY=:96
    Xvfb :96 -screen 0 1280x800x24 >/dev/null 2>&1 & kids="$kids $!"
    n=0; until xdpyinfo >/dev/null 2>&1; do n=$((n + 1)); [ $n -lt 100 ] || fail "no X server"; sleep 0.1; done ;;
esac
runs() { pgrep -u "$(id -u)" -x orlok >/dev/null; }
until_true() { n=$1; shift; until "$@"; do n=$((n - 1)); [ $n -gt 0 ] || return 1; sleep 0.1; done; }

echo "-- nothing happens with half a script, a wrong file or no release"
head -c 9000 install.sh | sh > "$work/said" 2>&1 || true
[ ! -e "$bin" ] || fail "half a script installed something"
paste bad && fail "it installed a file with a wrong checksum"; said "is not what the release says"
paste empty && fail "it went on without a release"; said "no release to download"
paste good --unknown && fail "it took a word it does not know"
[ ! -e "$bin" ] || fail "something was installed after all"

echo "-- the first time: it is there and open"
paste good || fail "it did not install"
cat "$work/said"; said "Installed Orlok"; said "Orlok is open"
until_true 100 runs || fail "it did not start"
sleep 2
if [ "$(uname -s)" = Darwin ]; then
    # What a browser marks as a download is what macOS warns about. This shows whether the script's copy is marked.
    echo "marks: $(xattr "$app" | tr '\n' ' ')"; spctl --status || true; spctl --assess -vv "$app" 2>&1 || true
    if xattr "$app" | grep -q quarantine; then fail "macOS would ask about it"; fi
    [ "$(ps -o comm= -p "$(pgrep -x orlok | head -n 1)")" = "$bin" ] || fail "another copy runs"
    screencapture -x "$out/60-installed.png" || true
else
    until_true 200 sh -c 'xdotool search --onlyvisible --name Orlok >/dev/null' || fail "its window did not come"
    sleep 1; import -window root "$out/60-installed.png"
    grep -q "^Exec=\"$bin\"\$" "$root/share/applications/orlok.desktop" || fail "the desktop would not find it"
    desktop-file-validate "$root/share/applications/orlok.desktop"
fi
"$bin" --version

echo "-- again: an update, which keeps the settings and what it remembered"
settings=$("$bin" settings); until_true 50 test -f "$settings" || fail "it wrote no settings"
mkdir -p "$data"; echo kept > "$data/remembered.txt"; before=$(pgrep -x orlok)
if [ "$(uname -s)" != Darwin ]; then echo "share/orlok/from-before.txt" >> "$root/share/orlok/files.txt"; echo old > "$data/from-before.txt"; fi
paste good || fail "it did not update"
said "with your shortcut and settings"
until_true 100 runs || fail "it did not start again"
[ "$(pgrep -x orlok)" != "$before" ] || fail "the old one still runs"
[ "$(pgrep -x orlok | wc -l)" -eq 1 ] || fail "more than one runs"
[ -f "$settings" ] && [ -f "$data/remembered.txt" ] || fail "it lost what was there"
[ ! -e "$data/from-before.txt" ] || fail "a file of the old version stayed"

if [ "$(uname -s)" != Darwin ] && command -v dbus-run-session >/dev/null && command -v gsettings >/dev/null; then
    echo "-- a copy that was unpacked by hand, with its own shortcut in GNOME"
    "$bin" quit; until_true 50 eval '! runs' || fail "it did not quit"
    mkdir "$HOME/by hand"; tar -xzf "$release"/Orlok-*.tar.gz -C "$HOME/by hand" --strip-components=1
    AT="$at" GSETTINGS_BACKEND=dconf dbus-run-session -- sh -eu -c '
        keys=org.gnome.settings-daemon.plugins.media-keys; mine=/org/gnome/settings-daemon/plugins/media-keys/custom-keybindings
        gsettings set $keys custom-keybindings "[\"$mine/custom0/\", \"$mine/custom1/\"]"
        gsettings set $keys.custom-keybinding:$mine/custom0/ command "foot"
        gsettings set $keys.custom-keybinding:$mine/custom1/ command "\"\\\"$HOME/by hand/bin/orlok\\\" toggle\""
        curl -fsSL "$AT/good/install.sh" | ORLOK_QUIET=1 ORLOK_FROM="$AT/good" sh
        echo "now: $(gsettings get $keys.custom-keybinding:$mine/custom1/ command)"
        echo "other: $(gsettings get $keys.custom-keybinding:$mine/custom0/ command)"' > "$work/said" 2>&1 || fail "it did not install beside another copy"
    said "There is another copy of Orlok in $HOME/by hand"; said "now: '$bin toggle'"; said "other: 'foot'"
    [ -x "$HOME/by hand/bin/orlok" ] || fail "it removed a copy without a yes"
fi

echo "-- removed: the program goes, the person's things stay"
paste good --uninstall || fail "it did not uninstall"
cat "$work/said"
runs && fail "it still runs"
[ ! -e "$bin" ] || fail "the program is still there"
[ -f "$settings" ] && [ -f "$data/remembered.txt" ] || fail "it took the person's things too"
if [ "$(uname -s)" = Darwin ]; then [ ! -e "$app" ] || fail "the app is still there"
else
    left=$(find "$root" -type f ! -path "$data/*" ! -name mimeinfo.cache); [ -z "$left" ] || fail "it left $left"
    [ ! -e "$data/fonts" ] || fail "it left the fonts"
fi
paste good --uninstall && fail "it removed nothing twice"
echo "installer: all steps passed"
