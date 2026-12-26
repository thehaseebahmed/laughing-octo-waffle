# Install Orlok

Paste one line, for yourself alone. The same line updates Orlok later, and keeps your settings.

**macOS**, in Terminal:

```sh
curl -fsSL https://orlok.thehaseebahmed.com/install.sh | sh
```

**Linux**, in a terminal:

```sh
wget -qO- https://orlok.thehaseebahmed.com/install.sh | sh
```

**Windows**, in PowerShell:

```powershell
irm https://orlok.thehaseebahmed.com/install.ps1 | iex
```

Without `wget`, the line for macOS works on Linux too.

| | Goes into | You need |
| --- | --- | --- |
| macOS | your Applications folder | A Mac with Apple silicon and macOS 15 or later |
| Linux | `~/.local` | A 64-bit PC, glibc 2.38 or later (Ubuntu 24.04, Debian 13, Fedora 39) and a Vulkan driver |
| Windows | `%LOCALAPPDATA%\Programs\Orlok`, and the Start menu | 64-bit Windows. Checked on Windows Server 2025, and should run on Windows 11 |

The line gets the newest [release](https://github.com/thehaseebahmed/laughing-octo-waffle/releases) from GitHub, and installs nothing when its
checksum is wrong. It needs no administrator, with one exception: when Ubuntu or Debian lacks a package that Orlok needs, it runs
`sudo apt-get install`, which asks for your password. You can read both scripts before you run them:
[install.sh](../install.sh) and [install.ps1](../install.ps1).

If you unpacked Orlok by hand before, the line quits that copy, points your shortcut at the new one, and on Linux offers to remove the old one.

**Orlok is not signed yet,** which costs money every year. So macOS and Windows cannot tell you who made it. They warn about unsigned
programs that a browser downloaded, and not about what this line installs. Where Windows has Smart App Control on, it may refuse any
program that is not signed. Leave it on, and wait for a signed Orlok.

On a Mac, look for Orlok's icon in the menu bar: it has no place in the Dock. Pasting into other apps needs a permission, under Privacy & Security, **Accessibility**.
Orlok asks for it when you first paste. Because it is not signed, macOS may ask again after an update.

## The shortcut on Ubuntu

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

- **macOS:** `curl -fsSL https://orlok.thehaseebahmed.com/install.sh | sh -s -- --uninstall`
- **Linux:** `wget -qO- https://orlok.thehaseebahmed.com/install.sh | sh -s -- --uninstall`
- **Windows:** Settings, **Apps**, **Installed apps**, Orlok, **Uninstall**

That also ends starting with the computer, and gives GNOME its keys back. Your settings and what Orlok remembered stay, and it says where.

## By hand

The [releases page](https://github.com/thehaseebahmed/laughing-octo-waffle/releases) has a file for each system, and `SHA256SUMS.txt` with a
checksum for each. A browser marks what it downloads, so here macOS and Windows warn you the first time. Below is how to allow Orlok alone.
Never turn off a protection of your whole computer for it.

### macOS

1. Open the `.zip` file, and move **Orlok** into your Applications folder before you start it.
2. Open Orlok. macOS says that it could not check it. Close that message.
3. Open System Settings, then **Privacy & Security**. Scroll down and click **Open Anyway** beside Orlok.
4. Open Orlok once more and confirm.

[Apple describes the same steps](https://support.apple.com/en-us/102445).

### Windows

1. Right-click the `.zip` file, choose **Extract All**, and keep the folder somewhere it can stay.
2. Start `orlok.exe` in it.
3. If Windows says that it protected your PC, choose **More info**, then **Run anyway**.

### Linux

On Ubuntu and Debian:

```sh
sudo apt install mesa-vulkan-drivers libxcb-xtest0 libxcb-randr0 libxcb-xfixes0 libxkbcommon0 libwayland-client0 libfontconfig1 libfreetype6 libharfbuzz0b \
  libpangocairo-1.0-0 fonts-noto-color-emoji
```

Unpack it into `~/.local`, for yourself alone:

```sh
mkdir -p ~/.local
tar -xzf Orlok-*-linux-x86_64.tar.gz -C ~/.local --strip-components=1
~/.local/bin/orlok
```

If `~/.local/bin` is on your `PATH`, Orlok is in your desktop's menu after the next login.

To remove it, run `orlok quit`, then `orlok unhook`, which ends starting with the computer and gives GNOME its keys back. Then delete what you unpacked. `orlok settings` prints
where your settings are.

On Linux that is `~/.local/bin/orlok`, `~/.local/lib/orlok`, `~/.local/share/orlok` and
`~/.local/share/applications/orlok.desktop`. What Orlok remembers is in `~/.local/share/orlok` as well.
