#!/bin/sh
# Installs the pinned wgpu-native release into /usr/local, where Blood's ui looks for it on Linux.
set -eu
version=v29.0.1.1
sum=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
curl -fsSL --retry 3 -o "$tmp/wgpu.zip" \
    "https://github.com/gfx-rs/wgpu-native/releases/download/$version/wgpu-linux-x86_64-release.zip"
echo "$sum  $tmp/wgpu.zip" | sha256sum -c - >/dev/null
unzip -q "$tmp/wgpu.zip" -d "$tmp/wgpu"
sudo=; [ "$(id -u)" = 0 ] || sudo=sudo
$sudo mkdir -p /usr/local/include
$sudo cp -R "$tmp/wgpu/include/webgpu" /usr/local/include/
$sudo cp "$tmp/wgpu/lib/libwgpu_native.so" /usr/local/lib/
$sudo ldconfig
