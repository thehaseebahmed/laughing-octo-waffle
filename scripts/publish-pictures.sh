#!/bin/sh
# Puts DIR's pictures and logs on the `screenshots` branch under NAME, so pull requests can show them.
# usage: publish-pictures.sh DIR NAME   (runs in CI, in a checkout that may push)
set -eu
dir=$(cd "$1" && pwd); name=$2
url=$(git remote get-url origin)
auth=$(git config --get http.https://github.com/.extraheader || true)

work=$(mktemp -d)
git init -q -b screenshots "$work"
here() { git -C "$work" "$@"; }
here remote add origin "$url"
# The list of what is on the branch is enough. The pictures of the others stay where they are, so a try takes a second or two.
here config remote.origin.promisor true
here config remote.origin.partialclonefilter blob:none
[ -z "$auth" ] || here config http.https://github.com/.extraheader "$auth"
here config core.autocrlf false
here config user.name "github-actions[bot]"
here config user.email "41898282+github-actions[bot]@users.noreply.github.com"
mkdir -p "$work/$name"
cp -R "$dir"/. "$work/$name/"
here add -- "$name"
ours=$(here write-tree --prefix="$name/")

publish() {
    if here fetch -q --depth 1 --filter=blob:none origin screenshots; then
        before=$(here rev-parse FETCH_HEAD) && here read-tree "$before" &&
            here rm -r -q -f --cached --ignore-unmatch -- "$name" &&
            here read-tree --prefix="$name/" "$ours" && all=$(here write-tree --missing-ok) || return 1
        [ "$all" != "$(here rev-parse "$before^{tree}")" ] || { echo "no change"; return 0; }
        now=$(here commit-tree -p "$before" -m "$name" "$all") || return 1
    elif here ls-remote --exit-code origin screenshots >/dev/null; then
        return 1
    else
        now=$(here commit-tree -m "$name" "$(here write-tree)") || return 1
    fi
    here push -q origin "$now:refs/heads/screenshots"
}

# Each job publishes on its own, so another one can win the push. Start over from its result.
for try in $(seq 40); do
    if publish; then exit 0; fi
    echo "publish try $try lost the race or failed" >&2
    sleep $((1 + ($$ + try * 7) % 5)) # not in step with the others
done
exit 1
