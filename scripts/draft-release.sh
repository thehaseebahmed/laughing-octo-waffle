#!/bin/sh
# Puts the files for all three systems into a draft release on GitHub. Only people who can write to the repository see
# a draft. Publishing it is a person's step, on the page of the draft, and that also makes the tag.
# usage: draft-release.sh DIR COMMIT    Needs gh, signed in, and GH_REPO.
set -eu
dir=$(cd "$1" && pwd); commit=$2
cd "$(dirname "$0")/.."
version=$(sed -n 's/^pub const VERSION: str = "\(.*\)"/\1/p' core/name.blood)
notes="docs/releases/$version.md"
[ -f "$notes" ] || { echo "write $notes first: it is what people read on the release" >&2; exit 1; }
cd "$dir"
set -- "Orlok-$version-mac-arm64.zip" "Orlok-$version-windows-x64.zip" "Orlok-$version-linux-x86_64.tar.gz"
cp "$OLDPWD/install.sh" "$OLDPWD/install.ps1" . 2>/dev/null || { echo "the installers are missing" >&2; exit 1; }
set -- "$@" install.sh install.ps1
for f in "$@"; do [ -s "$f" ] || { echo "$f is missing" >&2; exit 1; }; done
sha256sum "$@" > SHA256SUMS.txt
cd - > /dev/null
# "true" for a draft, "false" for one that is out, nothing when there is none.
draft=$(gh release view "v$version" --json isDraft --jq .isDraft 2>/dev/null || true)
case $draft in
false) echo "v$version is out already. Raise VERSION in core/name.blood" >&2; exit 1 ;;
true) # words that a person changed on the draft stay
    gh release edit "v$version" --draft --target "$commit"
    (cd "$dir" && gh release upload "v$version" "$@" SHA256SUMS.txt --clobber) ;;
*)  (cd "$dir" && gh release create "v$version" "$@" SHA256SUMS.txt --draft --target "$commit" --title "Orlok $version" --notes-file "$OLDPWD/$notes") ;;
esac
gh release view "v$version" --json url --jq .url
