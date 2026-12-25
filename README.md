# Orlok

A keyboard launcher for macOS, Linux and Windows, written in [Blood](https://blood-lang.org).

Orlok is a port of [Tinycast](https://github.com/abue-ammar/tinycast) by Abue Ammar, a macOS launcher
written in Swift. It keeps Tinycast's layout, spacing, states and keyboard flow. Its colours, type and
texture take after blood-lang.org.

**Status: it opens your apps from the keyboard.** Start it, and it stays ready in the background. Option+Space
(Alt+Space on Windows and Linux) opens it from anywhere. Type part of a name and press Return. The same keys, Escape, or
a click elsewhere hide it. Features arrive one pull request at a time, in the order of the [plan](docs/plan.md).

```sh
orlok                          # open it, and stay ready
orlok start                    # only get ready, as at login. A switch in the settings does this for you
orlok start --shortcut ctrl+f9 # with other keys
orlok toggle                   # open or hide the copy that is running
orlok quit
```

It learns what you open: often used apps come first, and so does whatever you opened after typing the same
letters. The actions menu keeps favorites on top, in your order, and a digit with the main key opens one. All of
that stays in one file on your machine.

It calculates as you type: `20% off 1,249`, `0xff to binary`, `average of 3, 9 and 12`. It knows units too:
`72 f to c`, `5'10" in cm`, `how many feet in a mile`, `500 GB / 100 Mbps`.
And dates: `days until christmas`, `today + 3 weeks`, `9:15 to 17:45`, `week number`. And other places: `time in tokyo`,
`5pm london in sf`, `9am-5pm et in cet`, `diff sydney`. And money: `$20 in euros`, `€5 + $10`, `25 USD/hr to EUR/hr`.
And questions in words: `monthly payment on $200,000 over 30 years at 4%`, `is 97 prime`, `1 cup of flour in grams`,
`molar mass of CO2`, `speed of light in mph`, `length of "hello"`. Return copies the answer, and the main key with
Return puts it back in the search field for the next step. **Calculator History** has the last 200 answers you copied, in the
same file on your machine. Escape goes back from there, and the main key with Escape goes straight to an empty launcher.

**What it sends.** Nothing, until you turn money into other money. Then it asks [Frankfurter](https://frankfurter.dev),
an open project that gathers the rates of central banks, for all of today's rates, at most once a day unless you
press the arrow for newer ones. It never sends what you typed. `--rates URL` takes them from a server or a file of your own, and `orlok rates` prints them.

**Clipboard History** keeps the text you copy anywhere, on your machine only and never a password that its manager marks.
Tab in the launcher opens it. Return pastes what you picked into the app you came from.

**Search Files** finds files and folders by name, once you switch it on. Return opens one, the main key with Return
shows it in its folder, and Control+X moves it to the trash after a question. In a terminal, `orlok files report 2026` prints
the best matches.

**Search the web** from the launcher: under what it finds are Google, Wikipedia and YouTube, and Return on one of them looks
there for what you typed. **New Quicklink** makes your own: a name for a web address, a folder or another app's link. With
`{argument}` in it, as in `https://github.com/search?q={argument}`, a field for it appears beside the search. `{clipboard}` and
`{date}` fill in themselves. They are in `quicklinks.json`, beside what the launcher remembers.

**System actions** are rows too: lock, sleep, restart, shut down, log out, volume, mute, play and skip, show the desktop,
dark or light, open and empty the trash. Whatever ends something or throws something away asks first.

**Settings** have a window, which the main key with a comma opens from the launcher: the shortcut, the theme, other
names for apps, what to leave out of the search, how numbers are written. Everything in it counts at once. All of it
is one file, and a change there counts as soon as you save. **Open Settings File** in the launcher opens it, and
`orlok settings` prints where it is. If something in it is wrong, the launcher says what, and keeps the setting you had.

```json
{
  "general": { "launcherShortcut": "ctrl+space" },
  "applications": { "apps": { "firefox.desktop": { "alias": "ff" }, "org.gnome.Maps.desktop": { "showInLauncher": false } } }
}
```

Its icon in the menu bar or tray opens it too, and quits it. GNOME shows tray icons only with an extension.

On Linux, many desktops use Alt+Space themselves. Orlok then says so, and you pick other keys in the settings. On
Wayland the desktop decides. KDE, Hyprland and GNOME from 48 should ask you about the shortcut, which nobody has seen working there yet. Elsewhere, make one in the
desktop's own settings that runs `orlok toggle`. In sway that is `bindsym $mod+space exec orlok toggle`.

- [Install it](docs/install.md)
- [Plan and order of work](docs/plan.md)
- [Feature matrix, per system](docs/features.md)
- [Architecture](docs/architecture.md)
- [Visual spec](docs/visual-spec.md)
- [What the feasibility test found](docs/feasibility.md)
- [Working on it](docs/development.md)

## License

[AGPL-3.0](LICENSE), because Tinycast is AGPL-3.0 and this is a derivative work. See
[NOTICE.md](NOTICE.md) for attribution.
