#!/bin/sh
# Puts DIR's pictures and logs on the `screenshots` branch under NAME, so pull requests can show them.
# usage: publish-pictures.sh DIR NAME   (runs in CI, in a checkout that may push)
set -eu
dir=$(cd "$1" && pwd); name=$2
work=$(mktemp -d)
url=$(git remote get-url origin)
auth=$(git config --get http.https://github.com/.extraheader || true)
git -c ${auth:+http.https://github.com/.extraheader="$auth"} clone -q --depth 1 --branch screenshots "$url" "$work" 2>/dev/null || {
    git init -q -b screenshots "$work"
    git -C "$work" remote add origin "$url"
    echo "Screenshots taken by CI, one folder per branch. Pull requests link to them." > "$work/README.md"
}
rm -rf "${work:?}/$name"
mkdir -p "$work/$name"
cp -R "$dir"/. "$work/$name/"
cd "$work"
git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
[ -z "$auth" ] || git config http.https://github.com/.extraheader "$auth"
git add -A
git commit -qm "$name" || { echo "no change"; exit 0; }
git push -q origin screenshots
