#!/bin/sh
# Copies Blood's `ui` package and its dependencies into pkg/, from the tag the project pins.
#
# Why a copy: Blood compiles a downloaded package's C with inline assembly turned off, and `ui` 0.0.23
# uses inline assembly on Linux to name the libraries it links, so it does not build there as a
# downloaded package. A workspace member does not have that limit. Never edit pkg/ by
# hand. The folder is called pkg/ because the packages' own manifests name their files that way.
set -eu
tag=${1:-v0.0.23}
root=$(cd "$(dirname "$0")/.." && pwd)
src=$(mktemp -d)
trap 'rm -rf "$src"' EXIT
git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" --filter=blob:none --sparse https://github.com/anomalyco/blood "$src/blood"
git -C "$src/blood" sparse-checkout set pkg/ui pkg/abi
out="$root/pkg"
rm -rf "$out"
mkdir -p "$out"
cp "$root/scripts/pkg-README.md" "$out/README.md"
cp "$src/blood/LICENSE" "$out/LICENSE"
cp -R "$src/blood/pkg/ui" "$src/blood/pkg/abi" "$out/"
# Parts for other platforms and tools, and Blood's own tests.
rm -rf "$out/ui/android" "$out/ui/web" "$out/ui/terminal" "$out/ui/examples" "$out/ui/inbox"
find "$out" -name '*_tests.blood' -delete
find "$out" -name 'smoke_*' -delete
find "$out" -name 'AGENTS.md' -delete
rm -rf "$out/abi/export_tests"
# The manifests name the tests, so those lines go too.
find "$out" -name package.blood | while read -r m; do
    sed -i.bak -e '/test_deps: \[Dep { name: "verify" }\]/d' -e '/Batch { name: "tests"/d' "$m"
    rm "$m.bak"
done
git -C "$src/blood" rev-parse HEAD > "$out/COMMIT"
echo "vendored ui from $tag ($(cat "$out/COMMIT"))"
