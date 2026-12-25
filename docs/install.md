# Install Orlok

The downloads are on the [releases page](https://github.com/thehaseebahmed/laughing-octo-waffle/releases), once the first
release is out. `SHA256SUMS.txt` beside them has a checksum for each file.

Orlok is not signed yet, which costs money every year. So macOS and Windows cannot tell you who made it, and they warn you
the first time. Below is how to allow Orlok alone. Never turn off a protection of your whole computer for it.

## macOS

You need a Mac with Apple silicon and macOS 15 or later.

1. Open the `.zip` file, and move **Orlok** into your Applications folder before you start it.
2. Open Orlok. macOS says that it could not check it. Close that message.
3. Open System Settings, then **Privacy & Security**. Scroll down and click **Open Anyway** beside Orlok.
4. Open Orlok once more and confirm.

[Apple describes the same steps](https://support.apple.com/en-us/102445). Orlok has no window of its own and no place in the
Dock: look for its icon in the menu bar, or press Option+Space.

Pasting into other apps needs a permission, under Privacy & Security, **Accessibility**. Orlok asks for it when you
first paste. Because it is not signed, macOS may ask again after you put a newer version in its place.

## Windows

You need 64-bit Windows. Orlok was checked on Windows Server 2025, and should run on Windows 11.

1. Right-click the `.zip` file, choose **Extract All**, and keep the folder somewhere it can stay.
2. Start `orlok.exe` in it.
3. If Windows says that it protected your PC, choose **More info**, then **Run anyway**.

Then press Alt+Space. Where Smart App Control is on, Windows may refuse any program that is not signed. Leave it on, and wait
for a signed Orlok.

## Linux

You need a 64-bit PC, glibc 2.38 or later (Ubuntu 24.04, Debian 13, Fedora 39) and a Vulkan driver. On Ubuntu and Debian:

```sh
sudo apt install mesa-vulkan-drivers libxcb-xtest0 libxcb-randr0 libxcb-xfixes0 libxkbcommon0 libwayland-client0 libfontconfig1 libfreetype6 libharfbuzz0b
```

Unpack it into `~/.local`, for yourself alone:

```sh
mkdir -p ~/.local
tar -xzf Orlok-*-linux-x86_64.tar.gz -C ~/.local --strip-components=1
~/.local/bin/orlok
```

If `~/.local/bin` is on your `PATH`, Orlok is in your desktop's menu after the next login. Then press Alt+Space. On Wayland, see
the [README](../README.md) for the shortcut.

### The shortcut on Ubuntu

Ubuntu keeps Alt+Space for a menu of the window in front, and other systems with GNOME do the same. So Orlok asks you: the welcome
proposes Alt+Space, and **Global shortcut** in the settings has other keys. When you press **Start** or pick keys, Orlok

- makes a shortcut called Orlok in GNOME's own settings, where you can see and change it,
- takes the same keys from what GNOME used them for: the window menu for Alt+Space, or the switch between keyboard languages for Super+Space.

Pick **None** to undo both.

By hand, for keys that are not in the list: open **Settings**, **Keyboard**, **View and Customize Shortcuts**, **Custom Shortcuts**, and add one
called Orlok. Its command is the full path of the program and `toggle`, like `/home/you/.local/bin/orlok toggle`. Press the keys you want,
and choose **Replace** if Ubuntu says that they are taken.

Turn on **Start with the computer** too, or the shortcut has nothing to open after the next login.

## Remove it

Turn off **Start with the computer** if you had turned it on, and on Ubuntu pick **None** as the shortcut. Then quit Orlok from its icon or
with `orlok quit`.
Delete what you unpacked. `orlok settings` prints where your settings are, if you want those gone too.

On Linux that is `~/.local/bin/orlok`, `~/.local/lib/orlok`, `~/.local/share/orlok` and
`~/.local/share/applications/orlok.desktop`. What Orlok remembers is in `~/.local/share/orlok` as well.
