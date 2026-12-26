# Orlok

A keyboard launcher for macOS, Windows and Linux, written in [Blood](https://blood-lang.org). Press a shortcut, type a few
letters, press Return.

<picture>
  <source media="(prefers-color-scheme: light)" srcset="tests/pictures/linux/clipboard-light.png">
  <img alt="Orlok's clipboard history: pinned and recent texts on the left, the picked one in full on the right" src="tests/pictures/linux/clipboard-dark.png" width="750">
</picture>

**This is a first version.** It runs on all three systems and is tested on each with every change. Few people have used it on
their own computer yet, so [tell us](https://github.com/thehaseebahmed/laughing-octo-waffle/issues) what goes wrong.

## Get it

Paste one line. It installs Orlok for you alone and opens it. Run it again to update.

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

[More about installing](docs/install.md): what the line does, how to remove Orlok, and how to do it by hand.

Then press **Option+Space** on a Mac, or **Alt+Space** on Windows and Linux.

## What it does

| | Try |
|---|---|
| **Open apps** | A part of the name. What you use often comes first, and favorites stay on top |
| **Open system settings** | `display`, `sound`, `bluetooth`, or `wifi` for Network. Pages that need an administrator are left out |
| **Calculate** | `20% off 1,249`, `72 f to c`, `5'10" in cm`, `average of 3, 9 and 12` |
| **Dates and places** | `days until christmas`, `9:15 to 17:45`, `time in tokyo`, `5pm london in sf` |
| **Money** | `$20 in euros`, `monthly payment on $200,000 over 30 years at 4%` |
| **Clipboard history** | Tab, or Tab twice with AI on. Return pastes what you pick into the app you came from, pictures and files included |
| **Ask AI** | Turn it on under Settings ▸ AI, then type a question and press Tab. Return asks a follow-up, or stops the answer while it arrives. Answers come from a model through [Pi](https://pi.dev/). Chat History… (main key and Y) opens an earlier chat, where Pi goes on. With Let the model use tools on, the model can use the tools of the MCP servers Pi knows, and Orlok asks before each server's first use in a chat. MCP Servers… adds a server by its command or address, with a token kept in the same store as the keys, signs in to it, or removes it. Sign In… signs in to a plan you already pay for, such as ChatGPT or GitHub Copilot, in your browser. Change Model… in the actions lists what Pi offers, with the models of Ollama or LM Studio first when one runs on this computer, and API Keys… keeps a key for Anthropic, OpenAI, Gemini and others in your keychain, the Credential Manager or, through `secret-tool`, your keyring |
| **Colours** | `#FF5733` or `rgb(255 87 51)`. The actions copy it as hex, `rgba()`, `hsl()` or `oklch()` |
| **Emoji and symbols** | `Search Emoji & Symbols`, then `rocket` or `:+1:`. Return pastes it, and the main key with a period pins it |
| **Find files** | `Search Files`. By name, and off until you switch it on. In the launcher too, if you like |
| **Search the web** | Anything you type. Google, Wikipedia and YouTube are under the results |
| **Quicklinks** | `New Quicklink`. Your own names for addresses, folders and searches, with `{argument}`, `{clipboard}` and `{date}` in them. `Export Quicklinks` and `Import Quicklinks` take them to and from a file. Under every search, `Use “…” with…` offers Search Files and each quicklink that takes words, in the order set under Settings ▸ Fallbacks |
| **Dictionary** | `Define Word`, then a word, on a Mac. Its page comes from the dictionaries turned on in Dictionary.app. Return copies it, the main key with Return opens Dictionary.app, and it is a fallback under every search too |
| **Switch windows** | `Switch Windows`, once switched on under Settings ▸ Commands. Every open window, last used first, found by title or app. Give it a shortcut, and pressing it again steps down the list as Alt and Tab do; letting go switches |
| **Move windows** | `Left Half`, `Center Third`, `Maximize`, `Next Display`, `Toggle Fullscreen`, `Restore` and 31 more for the window in front, once switched on under Settings ▸ Windows. Each can have its own shortcut, and so can sizes of your own, written in the settings file. A gap between windows, and a half pressed again can step through thirds or on to the next display. Not on Wayland |
| **System actions** | `lock`, `sleep`, `restart`, `volume 25`, `mute`, `microphone`, `hidden files`, `quit all`, `dark`, `empty trash`, and on a Mac `eject`, `hide others`, `stage manager` and `bluetooth`. Whatever ends or deletes something asks first |

Escape goes back or closes it. The main key (Command on a Mac, Control elsewhere) with K shows what else you can do with a row,
and with a comma it opens the settings. Control with N or J moves down and with P or K up, as the arrows do, except where
Control is the main key and already does something else with that letter: K for the actions, N for a new quicklink and P for the filter.
Several lines pasted into the search become one.
An app that runs has a dot beside its name, and its actions can restart it, quit it or force it to quit.
An app named in Cyrillic or Japanese kana is also found by its Latin spelling: `telegram` finds Телеграм.
The search field above the settings' tabs finds a setting in any of them.
In the settings, Window mode can be Compact: then only the search field shows until you type or press the down arrow.

<picture>
  <source media="(prefers-color-scheme: light)" srcset="tests/pictures/linux/money-light.png">
  <img alt="Orlok turning 20 euros into pounds" src="tests/pictures/linux/money-dark.png" width="750">
</picture>

## Settings

The settings window has the shortcut, the theme, the style, other names and shortcuts of their own for apps, commands
and system settings pages, what to leave out of
the search, how numbers are written and the skin tone of emoji. The style is Orlok's own, or one after Apple's Liquid Glass,
Microsoft's Fluent or Google's Material. Everything counts at once. It is also one file, if you prefer that: `orlok settings` prints where it is.

```json
{
  "general": { "launcherShortcut": "ctrl+space" },
  "applications": { "apps": { "firefox.desktop": { "alias": "ff", "shortcut": "ctrl+shift+f" }, "org.gnome.Maps.desktop": { "showInLauncher": false } } },
  "systemSettings": { "enabled": true, "panes": { "ms-settings:sound": { "alias": "vol" } } }
}
```

## Your data

What Orlok remembers stays on your computer: what you open, your answers, what you copied. It never keeps a password that its
manager marks as one. It goes online by itself for one thing only. When you turn money into other money, it asks
[Frankfurter](https://frankfurter.dev), an open project that gathers the rates of central banks, for all of today's rates. It does not
send what you typed.

## On Linux

- **Ubuntu, and others with GNOME,** keep Alt+Space for a window menu. The welcome and the settings let you pick the keys, and Orlok
  sets them up there. [What it changes](docs/install.md#the-shortcut-on-ubuntu), and how to do it by hand.
- Other desktops with X11 may use Alt+Space themselves too. Orlok then says so, and you pick other keys in the settings.
- On Wayland the desktop decides who gets a shortcut. Make one in the desktop's own settings that runs `orlok toggle`. In sway that is
  `bindsym $mod+space exec orlok toggle`. In GNOME, a row's key button in the settings is a keyboard icon that opens GNOME's
  Keyboard settings, where shortcuts are made; on KDE Plasma it opens Shortcuts, and on Hyprland, sway and niri it opens their
  config file. Elsewhere on Wayland a row has no key control. For a shortcut to one row, such as Clipboard History, use a desktop
  shortcut that runs `orlok run orlok.clipboard-history` — any row's entry id works, the same ones the settings file uses.
- On Wayland it was seen running in sway and in GNOME 46, which Ubuntu 24.04 has. KDE and Hyprland still need somebody to try them.
- GNOME shows copies to no Wayland app, so there the clipboard history hears them over XWayland, which Ubuntu has. Orlok
  cannot press keys in another app there, so picking an old copy puts it on the clipboard, and you press Ctrl+V.
- GNOME shows tray icons only with an extension.

## From a terminal

```sh
orlok                          # open it, and stay ready
orlok start                    # only get ready, as at login. A switch in the settings does this for you
orlok start --shortcut ctrl+f9 # with other keys
orlok toggle                   # open or hide the copy that is running
orlok run orlok.clipboard-history # run one row, as its own shortcut does
orlok quit
orlok unhook                   # end starting with the computer, and give GNOME its keys back
```

`orlok files report 2026` prints the best matching files, and `orlok rates` prints the exchange rates. `--rates URL` takes those from a
server or a file of your own.

`orlok ai-setup` downloads Node.js and [Pi](https://pi.dev/), about 60 to 90 MB, and sets up Orlok's own copy of Pi, as
Settings ▸ AI does. Nothing downloads it unless you run this or press Set Up there.

## Work on it

- [How to build a feature](CONTRIBUTING.md), and [the open issues](https://github.com/thehaseebahmed/laughing-octo-waffle/issues)
- [Set up, run and test it](docs/development.md)
- [Plan and order of work](docs/plan.md)
- [Feature matrix, per system](docs/features.md)
- [Architecture](docs/architecture.md)
- [Visual spec](docs/visual-spec.md)
- [What the feasibility test found](docs/feasibility.md)

## Where it comes from

Orlok is a port of [Tinycast](https://github.com/abue-ammar/tinycast) by Abue Ammar, a macOS launcher written in Swift. It keeps
Tinycast's layout, spacing, states and keyboard flow. Its colours, type and texture take after blood-lang.org.

[AGPL-3.0](LICENSE), because Tinycast is AGPL-3.0 and this is a derivative work. See
[NOTICE.md](NOTICE.md) for attribution.
