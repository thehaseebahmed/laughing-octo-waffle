#!/bin/sh
# Installs the pinned Blood release into DIR (default ~/.local/blood) after checking its SHA-256.
# Prints the folder to put on PATH. CI and people use this same script, so everyone builds with the
# same compiler.
set -eu
version=0.0.23
dir=${1:-$HOME/.local/blood}
case "$(uname -sm)" in
    "Linux x86_64")  host=linux-x86_64.tar.gz sum=22bc7b4896607dfc0d69dab91db54416b94367b81646e77d12054f682866ec9a ;;
    "Linux aarch64") host=linux-arm64.tar.gz  sum=d91624e00ac7560d213b17b6e0e44bd147710971a15a4fbd6985bf6efb506d7e ;;
    "Darwin arm64")  host=macos-arm64.tar.gz  sum=f211878a859e2c230a952092a10b07979783afc18d68ab321f4ea927c3e34355 ;;
    MINGW*x86_64|MSYS*x86_64) host=windows-x86_64.zip sum=5db3eb5c56217271f373b0000e5e6f8943a2eb22bf043af9d9da8aa95a2869dc ;;
    *) echo "Blood $version has no release for $(uname -sm)" >&2; exit 1 ;;
esac
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
file=$tmp/blood-$version-$host
curl -fsSL --retry 3 -o "$file" "https://github.com/anomalyco/blood/releases/download/v$version/blood-$version-$host"
if command -v sha256sum >/dev/null; then got=$(sha256sum "$file"); else got=$(shasum -a 256 "$file"); fi
got=${got%% *}; got=${got#\\}
[ "$got" = "$sum" ] || { echo "checksum mismatch for $host: $got" >&2; exit 1; }
rm -rf "$dir"
mkdir -p "$dir"
case "$host" in
    # Git Bash on Windows has no unzip; the system's own tar reads zip files.
    *.zip) "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -xf "$(cygpath -w "$file")" -C "$(cygpath -w "$dir")" ;;
    *) tar -xzf "$file" -C "$dir" ;;
esac
[ -d "$dir/bin" ] && dir=$dir/bin
echo "$dir"
