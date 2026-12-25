#!/bin/sh
# Installs what pack-release.sh made on fresh systems that have nothing of what Orlok needs, with the line for Linux.
# usage: fresh.sh RELEASE_DIR    Needs docker. Ubuntu and Debian get what is missing. Others say what it is.
set -eu
cd "$(dirname "$0")/../.."
release=$(cd "$1" && pwd)
work=$(mktemp -d); server=
trap 'kill $server 2>/dev/null || true; rm -rf "${work:?}"' EXIT
cp "$release"/Orlok-*.tar.gz install.sh "$work/"
(cd "$work" && sha256sum Orlok-*.tar.gz install.sh > SHA256SUMS.txt)
python3 -m http.server 8792 --bind 127.0.0.1 --directory "$work" >/dev/null 2>&1 & server=$!
at=http://127.0.0.1:8792
# try IMAGE GETS_READY: a person who may use sudo, on that system
try() {
    echo "-- $1"
    docker run --rm --network host -e AT=$at "$1" sh -euc "$2"'
        useradd -m person; echo "person ALL=(ALL) NOPASSWD: ALL" > /etc/sudoers.d/person
        su person -c "cd; wget -qO- $AT/install.sh | ORLOK_FROM=$AT sh && ~/.local/bin/orlok --version && ~/.local/bin/orlok apps >/dev/null"' 2>&1 | tail -n "${3:-6}" | tee "$work/said"
}
apt='export DEBIAN_FRONTEND=noninteractive; apt-get update -qq; apt-get install -yqq wget sudo >/dev/null 2>&1;'
for image in ubuntu:24.04 debian:13; do
    try $image "$apt"
    grep -q '^orlok [0-9]' "$work/said" || { echo "FAILED: it does not run on $image"; exit 1; }
done
try ubuntu:22.04 "$apt"
grep -q "too old for Orlok" "$work/said" || { echo "FAILED: it did not say why not"; exit 1; }
try fedora:latest 'dnf install -yq wget sudo util-linux shadow-utils >/dev/null 2>&1;'
grep -q "this system lacks: .*Vulkan driver" "$work/said" || { echo "FAILED: it did not say what is missing"; exit 1; }
echo "fresh systems: all steps passed"
