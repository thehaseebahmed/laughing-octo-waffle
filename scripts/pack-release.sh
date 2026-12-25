#!/bin/sh
# Makes the one file a person downloads for this system, then unpacks it again and runs what is inside.
# usage: pack-release.sh PACKAGE_DIR OUT_DIR    PACKAGE_DIR is what package.sh made. Prints the file.
set -eu
mkdir -p "$2"
pack=$(cd "$1" && pwd); out=$(cd "$2" && pwd)
cd "$(dirname "$0")/.."
version=$(sed -n 's/^pub const VERSION: str = "\(.*\)"/\1/p' core/name.blood)
[ -n "$version" ] || { echo "no version in core/name.blood" >&2; exit 1; }
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir "$work/in" "$work/back"
case "$(uname -s)" in
Linux)
    file="$out/Orlok-$version-linux-$(uname -m).tar.gz"
    cp -R "$pack" "$work/in/orlok-$version"
    tar -C "$work/in" --owner=0 --group=0 -czf "$file" "orlok-$version"
    # As docs/install.md says to unpack it.
    tar -C "$work/back" --strip-components=1 -xzf "$file"
    program="$work/back/bin/orlok"
    ;;
Darwin)
    file="$out/Orlok-$version-mac-$(uname -m).zip"; rm -f "$file"
    # ditto keeps what the signature covers.
    ditto -c -k --keepParent "$pack/Orlok.app" "$file"
    ditto -x -k "$file" "$work/back"
    codesign --verify --strict "$work/back/Orlok.app"
    program="$work/back/Orlok.app/Contents/MacOS/orlok"
    ;;
*)
    file="$out/Orlok-$version-windows-x64.zip"; rm -f "$file"
    cp -R "$pack" "$work/in/Orlok"
    FROM=$(cygpath -w "$work/in/Orlok") TO=$(cygpath -w "$file") pwsh -NoProfile -Command '$ErrorActionPreference = "Stop"; Compress-Archive -LiteralPath $env:FROM -DestinationPath $env:TO'
    FROM=$(cygpath -w "$file") TO=$(cygpath -w "$work/back") pwsh -NoProfile -Command '$ErrorActionPreference = "Stop"; Expand-Archive -LiteralPath $env:FROM -DestinationPath $env:TO'
    program="$work/back/Orlok/orlok.exe"
    ;;
esac
# The licences go with every copy, and the program finds its own libraries where it was unpacked.
[ "$(find "$work/back" -name LICENSE | wc -l)" -eq 1 ] || { echo "no licence in $file" >&2; exit 1; }
"$program" settings | grep -q "settings.json" || { echo "what is in $file does not run" >&2; exit 1; }
echo "$file"
