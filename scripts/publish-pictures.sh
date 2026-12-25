#!/bin/sh
# Puts DIR's pictures and logs on the `screenshots` branch under NAME, so pull requests can show them.
# usage: publish-pictures.sh DIR NAME   (runs in CI, in a checkout that may push)
set -eu
dir=$(cd "$1" && pwd); name=$2
url=$(git remote get-url origin)
auth=$(git config --get http.https://github.com/.extraheader || true)

publish() {
    work=$(mktemp -d)
    git init -q -b screenshots "$work"
    git -C "$work" remote add origin "$url"
    [ -z "$auth" ] || git -C "$work" config http.https://github.com/.extraheader "$auth"
    git -C "$work" config core.autocrlf false
    git -C "$work" config user.name "github-actions[bot]"
    git -C "$work" config user.email "41898282+github-actions[bot]@users.noreply.github.com"
    if git -C "$work" fetch -q --depth 1 origin screenshots 2>/dev/null; then
        git -C "$work" reset -q --hard FETCH_HEAD
    else
        echo "Screenshots taken by CI, one folder per branch. Pull requests link to them." > "$work/README.md"
    fi
    rm -rf "${work:?}/$name"
    mkdir -p "$work/$name"
    cp -R "$dir"/. "$work/$name/"
    git -C "$work" add -A
    git -C "$work" commit -qm "$name" || { echo "no change"; return 0; }
    git -C "$work" push -q origin screenshots
}

# Each system publishes on its own, so another job can win the push. Start over from its result.
for try in 1 2 3 4 5 6 7 8 9 10 11 12; do
    if publish; then exit 0; fi
    echo "publish try $try lost the race or failed" >&2
    sleep $((try + $$ % 7)) # not in step with the others
done
exit 1
