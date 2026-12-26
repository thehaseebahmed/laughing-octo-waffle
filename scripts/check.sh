#!/bin/sh
# The gate. Run it before every push; CI runs this same script on Linux, macOS and Windows.
# usage: check.sh            everything
#        check.sh quick      check, lint and test only
#
# Pictures and logs land in out/. When a picture is new or changed, look at it. If it is right, copy it
# from out/drawn into tests/pictures/<system>.
set -eu
cd "$(dirname "$0")/.."
case "$(uname -s)" in
    Linux) os=linux; export BLOOD_CC="${BLOOD_CC:-clang-19}" ;;
    # Meant for the C parts. What Blood links asks for more, and Info.plist says what the program itself says.
    Darwin) os=macos; export MACOSX_DEPLOYMENT_TARGET=13.0 ;;
    *) os=windows ;;
esac
ours="core calc sync link phone view platform app pictures"
# One run takes at most 500 tests, so the sync packages, which never touch a window, go in a run of their own.
launcher="core calc view platform app pictures"
synced="sync link phone"
step() { printf '\n== %s\n' "$*"; "$@"; }

step blood pkg fetch # the packages in package.lock, checked against their hashes
step blood check
step blood lint $ours
step blood test $launcher
step blood test $synced
[ "${1:-}" != quick ] || exit 0

rm -rf out
mkdir -p out/drawn
# The .exe ending does no harm elsewhere, and Windows needs it.
step blood build app.main -o out/orlok.exe
step blood build pictures.main -o out/pictures.exe
mkdir -p out/fonts && cp assets/fonts/*.ttf out/fonts/

# Symbols are drawn with the system's fonts. On Linux those differ per machine, so the pictures use the same two everywhere.
[ $os != linux ] || export FONTCONFIG_FILE="$PWD/tests/fonts.conf"
step ./out/orlok.exe pictures out/drawn
unset FONTCONFIG_FILE
bad=0
step ./out/pictures.exe "tests/pictures/$os" out/drawn || bad=1

# The packaged program is what a person runs, so it is what gets driven.
printf '\n== package\n'
app=$(./scripts/package.sh out/orlok.exe out/package)
echo "$app"
case $os in
    linux) step ./tests/drive/linux.sh "$app" out/driven; step ./tests/drive/linux_tray.sh "$app" out/driven; step ./tests/drive/linux_wayland.sh "$app" out/driven; step ./tests/drive/linux_gnome.sh "$app" out/driven ;;
    macos) step ./tests/drive/macos.sh "$app" out/driven ;;
    windows) step pwsh -File tests/drive/windows.ps1 -Bin "$app" -Out out/driven ;;
esac
[ $bad = 0 ] || { echo "a picture is new or changed: see above"; exit 1; }
printf '\nall checks passed on %s\n' $os
