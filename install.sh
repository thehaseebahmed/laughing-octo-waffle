#!/bin/sh
# Installs Orlok for the person who runs it, on macOS and Linux. Run it again to update.
#
#   curl -fsSL https://orlok.thehaseebahmed.com/install.sh | sh
#   wget -qO- https://orlok.thehaseebahmed.com/install.sh | sh
#
# With `sh -s -- --uninstall` at the end of that line, it removes Orlok again. Settings stay.
#
# It needs no administrator, but for one thing: on Ubuntu and Debian it asks for your password when a package of the system
# is missing that Orlok needs. ORLOK_FROM is another place to download from, and with ORLOK_QUIET=1 it does not open Orlok.
set -eu

# Everything is in functions and starts on the last line, so half a download does nothing.
from=${ORLOK_FROM:-https://github.com/thehaseebahmed/laughing-octo-waffle/releases/latest/download}

say() { printf '%s\n' "$*"; }
stop() { printf 'orlok: %s\n' "$*" >&2; exit 1; }
has() { command -v "$1" >/dev/null 2>&1; }

# get URL FILE
get() {
    if has curl; then curl -fsSL --retry 2 -o "$2" "$1"
    elif has wget; then wget -qO "$2" "$1"
    else stop "this needs curl or wget"; fi
}

sum_of() { if has sha256sum; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d ' ' -f 1; }

# download ENDING: fetches the newest file with this ending, and checks it. Its path is in $file.
download() {
    get "$from/SHA256SUMS.txt" "$work/sums" || stop "there is no release to download at $from"
    line=$(grep -E "^[0-9a-f]{64} [ *]Orlok-[0-9A-Za-z.]+-$1\$" "$work/sums" | head -n 1)
    [ -n "$line" ] || stop "the newest release has nothing for this computer ($1)"
    name=${line#* ?}; file="$work/$name"
    version=${name#Orlok-}; version=${version%-"$1"}
    say "Downloading Orlok $version"
    get "$from/$name" "$file" || stop "$name could not be downloaded"
    [ "$(sum_of "$file")" = "${line%% *}" ] || stop "$name is not what the release says it is, so nothing was installed"
}

# The person's own Orlok that is running, as its number. There is at most one.
running() { pgrep -u "$(id -u)" -x orlok 2>/dev/null | head -n 1; }

# end PROGRAM: asks the running copy to end, and waits for it.
end() {
    pid=$(running)
    [ -n "$pid" ] || return 0
    "$1" quit >/dev/null 2>&1 </dev/null || true
    n=0
    while kill -0 "$pid" 2>/dev/null; do
        n=$((n + 1))
        [ $n -lt 50 ] || stop "Orlok is still running. Quit it, then run this again"
        sleep 0.1
    done
}

# ask QUESTION: yes or no, and no where nobody can answer. The script itself comes in where answers would.
ask() {
    (: </dev/tty) 2>/dev/null || return 1
    printf '%s [y/N] ' "$1" >/dev/tty
    read -r answer </dev/tty || return 1
    case $answer in [yY]*) return 0 ;; *) return 1 ;; esac
}

# ---- Linux: everything goes into ~/.local, where desktops look for a person's own programs ----

# lacks PROGRAM: what this system still lacks to run it, one per line.
lacks() {
    ldd "$1" 2>&1 | sed -n 's/^[[:space:]]*\(lib[^ ]*\) => not found.*/\1/p' | sort -u
    ls /usr/share/vulkan/icd.d/*.json >/dev/null 2>&1 || ls /etc/vulkan/icd.d/*.json >/dev/null 2>&1 || say "a Vulkan driver"
    PATH="$PATH:/sbin:/usr/sbin" ldconfig -p 2>/dev/null | grep -q 'libvulkan\.so\.1' || say "libvulkan.so.1"
}

complete_system() {
    missing=$(lacks "$1")
    [ -n "$missing" ] || return 0
    if has apt-get && { [ "$(id -u)" = 0 ] || has sudo; }; then
        as=sudo; [ "$(id -u)" != 0 ] || as=
        set -- "$1" mesa-vulkan-drivers libvulkan1 libxcb-xtest0 libxcb-randr0 libxcb-xfixes0 libxkbcommon0 libwayland-client0 libfontconfig1 libfreetype6 libharfbuzz0b
        program=$1; shift
        say "Your system lacks something that Orlok needs: $(printf '%s' "$missing" | tr '\n' ' ')"
        say "Running: ${as:+sudo }apt-get install $*"
        # The lists of packages may be old, or empty. Nothing here may read this script as an answer.
        $as apt-get install -y --no-install-recommends "$@" </dev/null ||
            { $as apt-get update </dev/null && $as apt-get install -y --no-install-recommends "$@" </dev/null; } ||
            stop "that did not work, so Orlok was not installed"
        missing=$(lacks "$program")
        [ -n "$missing" ] || return 0
    fi
    stop "this system lacks: $(printf '%s' "$missing" | tr '\n' ' '). Install that with your system's packages, then run this again"
}

# The files of the program under a folder, one per line. In ~/.local the person's own data is beside some of them.
files_in() { (cd "$1" && find . -type f | sed 's|^\./||' | sort); }

# take_out ROOT LIST: removes these files under a root, and the folders that are empty then. Nothing else.
take_out() {
    while IFS= read -r f; do
        case $f in ''|/*|*..*) continue ;; esac
        rm -f "${1:?}/${f:?}"
        d=$(dirname "$f")
        while [ "$d" != . ] && rmdir "${1:?}/${d:?}" 2>/dev/null; do d=$(dirname "$d"); done
    done < "$2"
}

own_keys=org.gnome.settings-daemon.plugins.media-keys
# The shortcuts that a person made in GNOME, one per line: its place, a space, and its command without quotes.
gnome_shortcuts() {
    has gsettings || return 0
    for p in $(gsettings get $own_keys custom-keybindings 2>/dev/null | tr -d "[]'," ); do
        case $p in /*) say "$p $(gsettings get "$own_keys.custom-keybinding:$p" command 2>/dev/null | tr -d "'\"")" ;; esac
    done
}

# other_copies NUMBER: copies that somebody unpacked elsewhere: the one that runs, those that a shortcut opens, and the one on
# the PATH. Only what is packed as we pack it, and not what a package manager looks after.
other_copies() {
    {
        [ -z "$1" ] || readlink "/proc/$1/exe" 2>/dev/null | sed 's/ (deleted)$//'
        gnome_shortcuts | sed -n 's|^[^ ]* \(/.*/orlok\) toggle$|\1|p'
        command -v orlok 2>/dev/null || true
    } | while IFS= read -r p; do
        [ -x "$p" ] || continue
        p=$(readlink -f "$p"); r=${p%/bin/orlok}
        case $r in "$p"|"$root"|/usr|'') continue ;; esac
        [ ! -f "$r/lib/orlok/libwgpu_native.so" ] || say "$r"
    done | sort -u
}

quoted() { case $1 in *' '*) printf '"%s"' "$1" ;; *) printf '%s' "$1" ;; esac; }

install_linux() {
    [ "$(uname -m)" = x86_64 ] || stop "there is only a version for 64-bit PCs so far, and this is $(uname -m)"
    root="$HOME/.local"; bin="$root/bin/orlok"; list="$root/share/orlok/files.txt"
    download "linux-x86_64.tar.gz"
    new="$work/new"; mkdir "$new"
    tar -xzf "$file" -C "$new" --strip-components=1 </dev/null
    if ldd "$new/bin/orlok" 2>&1 | grep -q "GLIBC_.* not found"; then
        stop "this Linux is too old for Orlok. It needs glibc 2.38 or later, as in Ubuntu 24.04, Debian 13 and Fedora 39"
    fi
    complete_system "$new/bin/orlok"
    "$new/bin/orlok" --version >/dev/null 2>&1 </dev/null || stop "Orlok does not start on this system, so it was not installed"
    # A desktop hides an app whose program is not on its PATH, and ~/.local/bin often is not.
    sed "s|^Exec=orlok\$|Exec=\"$bin\"|" "$new/share/applications/orlok.desktop" > "$work/desktop"
    mv "$work/desktop" "$new/share/applications/orlok.desktop"

    pid=$(running); others=$(other_copies "$pid"); first=true
    if [ -e "$bin" ] || [ -n "$others" ]; then first=false; fi
    end "$new/bin/orlok"
    files_in "$new" > "$work/files"
    # What an older version had and this one has not.
    if [ -f "$list" ]; then
        grep -Fxv -f "$work/files" "$list" | grep -Fxv share/orlok/files.txt > "$work/gone" || true
        take_out "$root" "$work/gone"
    fi
    while IFS= read -r f; do
        mkdir -p "$root/$(dirname "$f")"
        # Beside the old one first and then in its place, so there is never half a file.
        { cp -p "$new/$f" "$root/$f.new" && mv -f "$root/$f.new" "$root/$f"; } || stop "$root/$f could not be written"
    done < "$work/files"
    { cat "$work/files"; say share/orlok/files.txt; } > "$list"
    ! has update-desktop-database || update-desktop-database "$root/share/applications" >/dev/null 2>&1 || true

    # A shortcut that opened another copy opens this one now.
    gnome_shortcuts > "$work/shortcuts"
    while IFS=' ' read -r place command; do
        case $command in
        "$bin toggle") ;;
        "orlok toggle"|*/orlok\ toggle)
            # In single quotes for gsettings, which reads double ones itself.
            if gsettings set "$own_keys.custom-keybinding:$place" command "'$(quoted "$bin") toggle'" 2>/dev/null; then say "Your shortcut in GNOME opens this copy now"
            else say "Your shortcut in GNOME opens another copy still. Pick the keys again in Orlok's settings"; fi ;;
        esac
    done < "$work/shortcuts"
    printf '%s\n' "$others" > "$work/others"
    while IFS= read -r r; do
        [ -n "$r" ] || continue
        if ask "There is another copy of Orlok in $r. Remove it?" && take_out "$r" "$work/files" && [ ! -e "$r/bin/orlok" ]; then
            say "Removed the copy in $r"
        else say "There is another copy of Orlok in $r. This one does not need it."; fi
    done < "$work/others"

    say "Installed Orlok $version in $root"
    if [ -n "${ORLOK_QUIET:-}" ]; then return; fi
    if [ -z "${WAYLAND_DISPLAY:-}${DISPLAY:-}" ]; then say "Start it from your desktop's menu"; return; fi
    # With its welcome the first time, and quietly after that.
    if $first; then
        setsid "$bin" >/dev/null 2>&1 </dev/null &
        say "Orlok is open. Its window asks which shortcut you want"
    else
        setsid "$bin" start >/dev/null 2>&1 </dev/null &
        say "Orlok is running, with your shortcut and settings"
    fi
}

uninstall_linux() {
    root="$HOME/.local"; bin="$root/bin/orlok"; list="$root/share/orlok/files.txt"
    [ -f "$list" ] || stop "there is no Orlok here that this installed"
    settings=$("$bin" settings </dev/null 2>/dev/null) || settings=
    end "$bin"
    "$bin" unhook </dev/null || true
    cp "$list" "$work/files"
    take_out "$root" "$work/files"
    ! has update-desktop-database || update-desktop-database "$root/share/applications" >/dev/null 2>&1 || true
    say "Removed Orlok. Your settings are still in $(dirname "$settings"), and what it remembered is in $root/share/orlok"
}

# ---- macOS ----

# Where Orlok is, or where it goes: beside the other apps when this person may put one there.
mac_app() {
    for a in /Applications "$HOME/Applications"; do
        if [ -d "$a/Orlok.app" ]; then say "$a/Orlok.app"; return; fi
    done
    if [ -w /Applications ]; then say /Applications/Orlok.app; else say "$HOME/Applications/Orlok.app"; fi
}

install_mac() {
    # A terminal that runs translated says x86_64 on Apple silicon too.
    [ "$(uname -m)" = arm64 ] || [ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ] || stop "there is only a version for Macs with Apple silicon so far"
    download "mac-arm64.zip"
    mkdir "$work/new"
    ditto -x -k "$file" "$work/new"
    new="$work/new/Orlok.app"; app=$(mac_app)
    codesign --verify --strict "$new" 2>/dev/null || stop "the app in $name is damaged"
    oldest=$(plutil -extract LSMinimumSystemVersion raw "$new/Contents/Info.plist"); this=$(sw_vers -productVersion)
    [ "$(printf '%s\n%s\n' "$oldest" "$this" | sort -t . -k 1,1n -k 2,2n | head -n 1)" = "$oldest" ] ||
        stop "Orlok needs macOS $oldest or later, and this is $this"
    first=true; [ ! -d "$app" ] || first=false
    end "$new/Contents/MacOS/orlok"
    mkdir -p "$(dirname "$app")"
    # The old one waits in the work folder until the new one is there.
    if [ -d "$app" ]; then mv "$app" "$work/old.app" || stop "$app is not yours to replace. Drag it to the trash, then run this again"; fi
    if ! ditto "$new" "$app"; then
        [ ! -d "$work/old.app" ] || ditto "$work/old.app" "$app" || true
        stop "$app could not be written"
    fi
    say "Installed Orlok $version in $(dirname "$app")"
    if [ -n "${ORLOK_QUIET:-}" ]; then return; fi
    if $first; then
        open "$app"
        say "Orlok is open. Its icon is in the menu bar, and its window asks which shortcut you want"
    else
        open "$app" --args start
        say "Orlok is running, with your shortcut and settings. If it cannot paste now, allow it under Accessibility once more"
    fi
}

uninstall_mac() {
    app=$(mac_app); bin="$app/Contents/MacOS/orlok"
    [ -d "$app" ] || stop "there is no Orlok in your applications"
    settings=$("$bin" settings </dev/null) || settings=
    end "$bin"
    "$bin" unhook </dev/null || true
    # Into the work folder, which goes when this ends.
    mv "$app" "$work/old.app" || stop "$app is not yours to remove. Drag it to the trash"
    say "Removed Orlok. Your settings and what it remembered are still in $(dirname "$settings")"
}

main() {
    what=install
    case ${1:-} in '') ;; --uninstall) what=uninstall ;; *) stop "it takes --uninstall, or nothing" ;; esac
    [ -n "${HOME:-}" ] || stop "HOME is not set"
    work=$(mktemp -d)
    trap 'rm -rf "${work:?}"' EXIT
    trap 'exit 1' INT TERM HUP
    case $(uname -s) in
    Linux) ${what}_linux ;;
    Darwin) ${what}_mac ;;
    *) stop "this is for macOS and Linux. On Windows, use install.ps1 in PowerShell" ;;
    esac
}

main "$@"
