#!/bin/sh
# Everything Ubuntu 24.04 needs to build the app and run the whole gate.
set -eu
sudo apt-get update -q
sudo apt-get install -yq clang-19 lld-19 mesa-vulkan-drivers xvfb xdotool xclip x11-utils openbox picom feh imagemagick desktop-file-utils dbus libglib2.0-bin \
    xfce4-panel librsvg2-common patchelf sway foot grim wtype wl-clipboard \
    libwayland-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libxkbcommon-dev libxcb1-dev libxcb-randr0-dev libxcb-xtest0-dev libxcb-xfixes0-dev xterm \
    libpango-1.0-0 libpangocairo-1.0-0 fonts-noto-color-emoji fonts-dejavu-core
# Ubuntu's own desktop, to try the shortcut in it. Only what it cannot start without.
sudo apt-get install -yq --no-install-recommends gnome-shell xwayland gjs gnome-settings-daemon gsettings-desktop-schemas dconf-gsettings-backend
"$(dirname "$0")/install-wgpu.sh"
