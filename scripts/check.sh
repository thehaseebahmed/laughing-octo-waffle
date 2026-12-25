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
    Darwin) os=macos ;;
    *) os=windows ;;
esac
ours="core view platform app pictures"
step() { printf '\n== %s\n' "$*"; "$@"; }

step blood pkg fetch # the packages in package.lock, checked against their hashes
step blood check
step blood lint $ours
step blood test $ours
[ "${1:-}" != quick ] || exit 0

rm -rf out
mkdir -p out/drawn
# The .exe ending does no harm elsewhere, and Windows needs it.
step blood build app.main -o out/waffle.exe
step blood build pictures.main -o out/pictures.exe
mkdir -p out/fonts && cp assets/fonts/*.ttf out/fonts/

step ./out/waffle.exe pictures out/drawn
bad=0
step ./out/pictures.exe "tests/pictures/$os" out/drawn || bad=1

case $os in
    linux) step ./tests/drive/linux.sh out/waffle.exe out/driven ;;
    macos) step ./tests/drive/macos.sh out/waffle.exe out/driven ;;
    windows) step pwsh -File tests/drive/windows.ps1 -Bin out/waffle.exe -Out out/driven ;;
esac
[ $bad = 0 ] || { echo "a picture is new or changed: see above"; exit 1; }
printf '\nall checks passed on %s\n' $os
