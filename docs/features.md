# Feature matrix

What each Tinycast feature becomes on each system. The verdicts come from reading Tinycast's specs and
what each system offers; each one is checked again when its pull request is built.

- **Yes**: works on shared code, or with a small system layer.
- **Native**: needs its own implementation on that system, and is worth it.
- **Partly**: works with a stated limit.
- **No**: the system does not allow it, or has nothing equivalent.

Linux is split because X11 and Wayland differ more from each other than macOS does from Windows.

## Core

| Feature | macOS | Windows | Linux, X11 | Linux, Wayland | Notes |
|---|---|---|---|---|---|
| Palette and navigation | Yes | Yes | Yes | Yes | On GNOME the compositor places the window. On Wayland a click elsewhere does not close it. Emacs's Control and N, J, P and K: all four on a Mac, elsewhere not where Control is already the main key's |
| App search and launch | Native | Native | Native | Native | Each system lists apps its own way |
| System settings panes | Native | Native | Partly | Partly | macOS: ExtensionKit panes; Windows: build-gated `ms-settings:` table; Linux: `NoDisplay=true` `Categories=Settings` `.desktop` files plus GNOME/KDE panels. Admin-only pages are omitted |
| Favorites, aliases, learning | Yes | Yes | Yes | Yes | |
| Names in other scripts found by their Latin spelling | Yes | Yes | Yes | Yes | Cyrillic by the BGN table, Japanese by its kana. Chinese and other Han names not yet: they need a reading table |
| Compact bar: only the search field until something is typed | Yes | Yes | Yes | Yes | On GNOME's Wayland the compositor may place it again when it grows |
| Quit, Force Quit, Restart and Show in Folder for apps | Native | Native | Native | Partly | Windows: not for Store apps. Linux: not for apps started through `env`, a shell, Python or Flatpak. Linux: Quit and Force Quit have no keys, since Blood's window keeps Control and Q. Wayland: no window to close, so Quit sends `SIGTERM` |
| Global shortcut | Yes | Yes | Native | Partly | Wayland: portal where present. In GNOME it writes the shortcut into GNOME's settings, once keys are picked. Else a desktop shortcut runs `orlok toggle` |
| A shortcut for any app, command or system action | Yes | Yes | Native | No | X11 grabs each one. Wayland lets a program have one shortcut through the desktop, and that one opens the launcher. In GNOME a row's key button is a keyboard icon that opens GNOME's Keyboard settings, where shortcuts are made; on KDE Plasma it opens Shortcuts and on Hyprland, sway and niri their config file; elsewhere on Wayland a row has no key control. A desktop shortcut can run one row with `orlok run <id>`; Quicklinks get theirs with their own form |
| Double-tap and single-modifier shortcuts | Native | Native | Native | No | Wayland hides key events from other apps |
| Tray icon | Native | Native | Native | Partly | GNOME needs an extension, on X11 too |
| Settings window, settings file | Yes | Yes | Yes | Yes | A search above the tabs finds a setting in any of them |
| Onboarding | Yes | Yes | Yes | Yes | Different permissions per system |

## Search and text

| Feature | macOS | Windows | Linux, X11 | Linux, Wayland | Notes |
|---|---|---|---|---|---|
| Calculator, units, dates, zones | Yes | Yes | Yes | Yes | Pure code. Time-zone data is read from the system, or bundled on Windows |
| Currency rates | Yes | Yes | Yes | Yes | From Frankfurter, through the system's curl. It has 13 of Tinycast's 23 coins |
| Emoji and symbols | Yes | Yes | Yes | Yes | Drawn with the system's own emoji font. Windows has no pictures of flags, only their letters, and Linux needs Pango and an emoji font, which desktops bring. English keywords only |
| File search | Native | Native | Native | Native | Names only, never what is inside. Off until switched on. A new list each time the screen opens, and every quarter of an hour. The best five in the launcher too, with a setting. A file copies as itself or as its path. A picture file is its own preview |
| Calculator history | Yes | Yes | Yes | Yes | The last 200 answers that were copied |
| Clipboard history | Native | Native | Native | Partly | Text, pictures, files, and colours drawn as colours. Wayland outside GNOME keeps text only. In GNOME over XWayland |
| Colours | Yes | Yes | Yes | Yes | A typed colour gets a card, and copies as hex, `rgba()`, `hsl()` or `oklch()` |
| Quicklinks | Yes | Yes | Yes | Yes | Web addresses, folders and searches by name. What is selected cannot be filled in yet. Import and export through the system's own file window; on Linux zenity or kdialog, the desktop portal not yet |
| Fallbacks under every search | Yes | Yes | Yes | Yes | Search Files, Define Word on a Mac, and quicklinks that take words, in an order of your own, each can be switched off. The shell command comes with its own issue |
| Snippets from the launcher | Yes | Yes | Yes | Yes | |
| Snippets by typed keyword | Native | Native | Native | No | Wayland hides key events from other apps |
| Paste into the previous app | Native | Native | Native | Partly | Wayland: sway, Hyprland, niri and others made with wlroots. Elsewhere it copies |
| Dictionary | Native | No | No | No | `Define Word`, and a fallback under every search. Reads the dictionaries turned on in Dictionary.app, in another copy of the program, never on the window's thread. Each block of the page is drawn in one colour, and the copy keeps all of it. The Thesaurus switch is left out. Windows and Linux wait on the owner's choice of a word list, so the command is not there |

## Commands and windows

| Feature | macOS | Windows | Linux, X11 | Linux, Wayland | Notes |
|---|---|---|---|---|---|
| Custom commands | Yes | Yes | Yes | Yes | zsh, PowerShell or `$SHELL` |
| System actions | Native | Native | Native | Native | Lock, sleep, volume, the microphone, hidden files, Quit All, trash and so on, one by one. Ejecting every disk, hiding apps, Stage Manager and Bluetooth only on a Mac |
| Deep links | Native | Native | Native | Native | Registers its own scheme |
| Window switcher | Native | Native | Native | Partly | Off until switched on. Last used first, minimised ones last, 200 rows at most. A Mac needs Accessibility and orders windows by their app. Wayland: only compositors with wlr-foreign-toplevel-management, ordered by when each was last in front, and letting go of the keys does not switch there |
| Window management | Native | Native | Native | No | Off until switched on. Halves, quarters, three fourths, thirds, sizes, nudges, edges and other displays, a gap and two kinds of repeat, as Tinycast places them. Restore goes back to before the first move. Sizes of one's own, in points or parts of the display, at one of nine places, from the settings file. Toggle Fullscreen on a Mac and on X11, where a command on a window in full screen takes it out first. A Mac needs Accessibility. Switching spaces with a swipe is left out. Wayland apps cannot move other apps' windows |
| Window layouts, rooms | Native | Native | Native | No | Same |
| Automatic tiling | Native | Native | Native | Partly | Not in Tinycast, see #65. Wayland: only on Hyprland and Sway, through their own commands |
| Menu bar search | Native | Partly | No | No | Windows: only apps with classic menus |
| Uninstall an app | Native | Partly | Partly | Partly | Elsewhere, hand over to the system's uninstaller |

## Larger features

| Feature | macOS | Windows | Linux, X11 | Linux, Wayland | Notes |
|---|---|---|---|---|---|
| Notes | Yes | Yes | Yes | Yes | Plain Markdown files |
| AI chat | Yes | Yes | Yes | Yes | Through Pi, which Orlok finds or sets up in its own folder from Settings ▸ AI. Tab asks what is typed, and the answer arrives in the launcher. The model is chosen from a list in the launcher. API keys are kept in the keychain, the Credential Manager or the keyring (secret-tool on Linux). Ollama and LM Studio are found on their usual addresses when the models are opened, for Orlok's own Pi. A plan someone already pays for, such as ChatGPT or GitHub Copilot, signs in from Sign In… through Pi's own login. Chat History opens an earlier chat again, and Pi goes on in it. The tools of Pi's MCP servers, when turned on, each asked for before use; Pi's own file and shell tools stay off. MCP servers are added, signed in to and removed from Orlok through `pi mcp`, with a server's token in the system's store. No Apple Intelligence. Not on musl Linux, where Node.js has no official build, unless a Pi is already there |
| Quick actions on selected text | Native | Native | Native | Partly | Apple's translator: macOS only |
| MCP servers | Yes | Yes | Yes | Yes | Through Pi, which connects to the servers itself (#62) |
| Widgets | Partly | Partly | Partly | Partly | Card by card; some need calendar or notes first |
| Calendar and meeting join | Native | No | Partly | Partly | Linux: Evolution Data Server. Windows has no calendar a plain app can read |
| Backup | Yes | Yes | Yes | Yes | |
| Raycast import | Yes | Yes | Yes | Yes | Needs AES-GCM and scrypt from the system |
| Updates | Native | Native | Partly | Partly | Linux: the package manager's job |
| Dictation | Native | Native | Native | Partly | Needs a speech engine and a large download; neither is chosen yet. Wayland: pasting limits it |

## Not ported

| Feature | Why |
|---|---|
| Camera | Costs three native parts and is rarely used. The owner left it out |
| Extensions | A platform of its own, about 15,000 lines, and a security risk. The owner left it out |
| Apple Shortcuts | There is no such library outside macOS. Could return as a macOS-only extra |
| iCloud Sync | CloudKit needs an Apple developer identity and works only on Apple systems |
| Support window | It collects money for Tinycast's author. Orlok links to Tinycast in its notices instead |
| Tinycast's "Won't do" list | Followed as is, apart from "Windows or Linux" |
