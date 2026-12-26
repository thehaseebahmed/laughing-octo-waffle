# The desktop bridge: tiling on GNOME and KDE under Wayland

Part of #65. On Wayland a program may not move another program's windows. Hyprland and Sway take commands over a
socket, but GNOME and KDE take them only from code that runs inside them. So Orlok ships that code, and this
page is the contract between it and the rest of Orlok:

| Desktop | What runs inside it | Where it lives |
| --- | --- | --- |
| GNOME 45 and later | A GNOME Shell extension, `orlok-bridge@orlok.dev` | `desktop/gnome/orlok-bridge@orlok.dev/` |
| KDE Plasma 5.27 and 6 | A KWin script, `orlok-bridge` | `desktop/kde/orlok-bridge/` |

Both only list, move, focus, hide, show and close windows, and say what happened to them. Every decision (the
tree, workspaces, rules) stays in `core/`, as for the other systems. Both speak the same JSON, so Orlok has one
reader for both.

## Who may talk to it

Both sides answer only to the program that owns the bus name `dev.orlok.Orlok`, and send their events to that
program alone. On GNOME a call from anyone else gets `org.freedesktop.DBus.Error.AccessDenied`; on KDE the
script only ever calls that name. So no other program learns window titles from the bridge. Sandboxed apps
(Flatpak, Snap) cannot reach either name.

## The bus

### GNOME

The extension owns `dev.orlok.Shell` on the session bus:

| Object | Interface | Member | |
| --- | --- | --- | --- |
| `/dev/orlok/Shell` | `dev.orlok.Bridge1` | `Call(s request) -> s answer` | One call, or an array of calls |
| | | signal `Event(s event)` | Sent to the owner of `dev.orlok.Orlok` only |
| | | property `Version` (u) | `1` |

### KDE

A KWin script can call out over the bus but cannot be called. So **Orlok** serves, as `dev.orlok.Orlok`:

| Object | Interface | Member | |
| --- | --- | --- | --- |
| `/dev/orlok/KWin` | `dev.orlok.Bridge1` | `Take() -> s calls` | The calls Orlok holds, as a JSON array, maybe `[]`. Taking them empties the list |
| | | `Answer(s answers)` | A JSON array of answers, one for each call taken |
| | | `Event(s event)` | One event |

To have its calls carried out, Orlok holds them and rings the script through KDE's shortcut service. The script
registers a shortcut named `orlok-bridge-wake` with no keys, so nothing is taken from the keyboard:

```sh
gdbus call --session --dest org.kde.kglobalaccel --object-path /component/kwin \
  --method org.kde.kglobalaccel.Component.invokeShortcut orlok-bridge-wake
```

The script then calls `Take`, carries the calls out in order and calls `Answer` once. Neither side has a timer:
while nothing happens, nothing runs.

## Calls

A call is a JSON object with a number `id` and a name `do`. Several calls may be sent as one array, and the
answers come back as an array in the same order. Every answer has the call's `id` and `ok`; when `ok` is false
it has `error`.

| `do` | Arguments | Answer |
| --- | --- | --- |
| `hello` | | `version` (1), `desktop` (`"gnome"` or `"kde"`), `desktop_version` |
| `windows` | | `windows`: a list of windows, below |
| `displays` | | `displays`: a list of `{id, x, y, w, h, work: {x, y, w, h}, scale, primary}`. `work` is the part that panels and docks leave free |
| `place` | `window`, `x`, `y`, `w`, `h` | Moves and sizes the window's frame, in logical pixels and global coordinates, without shadows. Leaves full screen and maximized first. The window may take another size: the `moved` event that follows says what it took |
| `focus` | `window` | Raises the window and gives it the focus, showing it first if it was hidden |
| `close` | `window` | Asks the window to close, as its close button does. It may ask the person first |
| `hide` | `window` | Minimizes it, for workspaces and the scratchpad. GNOME leaves out the animation; KDE plays it |
| `show` | `window` | Brings a hidden window back |
| `fullscreen` | `window`, `on` (bool) | |
| `border` | `window` (or `null`), `color` (`"#rrggbb"`), `width` (1 to 32), `radius` (0 to 64) | Draws a border around the window, above it and following it. `null` removes it. One window at a time. **GNOME only**: KDE answers `"unsupported"`, and shows the focus in its own window decorations |

Errors: `"not JSON"`, `"bad call"`, `"unknown call"`, `"bad arguments"`, `"no such window"`, `"unsupported"`,
and `"failed: …"` when the desktop itself refused.

### A window

```json
{
  "id": 42, "pid": 1234, "app": "org.gnome.Nautilus", "title": "Home",
  "x": 100, "y": 120, "w": 640, "h": 480, "display": 0,
  "kind": "normal", "parent": null,
  "resizable": true, "minimized": false, "fullscreen": false, "maximized": false,
  "focused": true, "skip_taskbar": false
}
```

- `id` stays the same for as long as the window lives, and is not used again by the same bridge while it runs.
- `app` is the Wayland app id or the X11 class.
- `kind` is `normal`, `dialog`, `utility` (tool windows and palettes), `popup` (menus, tooltips, notifications),
  `splash` or `other`. Following #65, everything but `normal` floats.
- `parent` is the window a dialog belongs to.
- The desktop's own windows (its background and its panels and docks) are never listed.
- KDE 5 cannot say whether a window is maximized, and answers `false`.

## Events

| `event` | Fields | When |
| --- | --- | --- |
| `ready` | `version` | The bridge has started, or Orlok's name has appeared on the bus. Ask for `windows` and `displays` again |
| `opened` | `window`: a whole window | A window is on screen for the first time |
| `closed` | `window` | It is gone |
| `focused` | `window` or `null` | Another window has the focus. `null`: none of the listed ones |
| `moved` | `window`, `x`, `y`, `w`, `h` | Its frame changed, by a `place` or by the app. Not sent while a person drags it |
| `grab_end` | `window`, `op` (`"move"` or `"resize"`), `x`, `y`, `w`, `h` | A person finished dragging or resizing it. The tree takes this in, and never undoes it |
| `minimized`, `shown` | `window` | It was hidden or came back |
| `fullscreen` | `window`, `on` | |
| `title` | `window`, `title` | |
| `displays` | | A display came or went, or the free part of one changed. Ask for `displays` again |

## Putting it in place

Orlok installs it itself, when the person switches tiling on, and says what it did:

- **GNOME**: copy `desktop/gnome/orlok-bridge@orlok.dev/` to
  `~/.local/share/gnome-shell/extensions/orlok-bridge@orlok.dev/`, then
  `gnome-extensions enable orlok-bridge@orlok.dev`. GNOME on Wayland only finds a new extension after the person
  logs out and in once; until then Orlok says so instead of tiling. Updating the files also takes a log out.
- **KDE**: load it for this session without a log out, through KWin's own bus:
  `org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript(<path to main.js>, "orlok-bridge")`, then
  `org.kde.kwin.Scripting.start()`. To keep it after a log out, copy `desktop/kde/orlok-bridge/` to
  `~/.local/share/kwin/scripts/orlok-bridge/` and set `orlok-bridgeEnabled=true` in the `[Plugins]` group of
  `kwinrc`. Switching tiling off unloads it with `unloadScript("orlok-bridge")`.

Nothing here talks to the network, and neither side keeps anything on disk.

## Tests

```sh
node --test desktop/tests/*.mjs     # the calls, and the KWin script against a made-up KWin 5 and 6
desktop/tests/live_gnome.sh         # the extension in a real GNOME Shell with no screen
desktop/tests/live_kwin.sh          # the script in a real KWin with no screen
```

The two live tests start the desktop on a bus and in a home of their own, open a GTK window, and go through
every call and event that a headless desktop can show. They need `gnome-shell` or `kwin_wayland`, `gjs` and
GTK 4. In a container, also a system bus (`dbus-daemon --system`).

What was seen working, and where:

| Desktop | Seen |
| --- | --- |
| GNOME 46, Wayland, headless | Every call and event in `live_gnome.sh`, and switching the extension off and on |
| KDE 5.27, Wayland, headless | Every call and event in `live_kwin.sh` |
| GNOME 45, 47, 48, 49 | Not seen. GNOME 49 renamed the maximize calls, and the extension asks for both names |
| KDE 6 | Only against the made-up KWin 6 in `kwin_tests.mjs` |
| Dragging by hand, several displays, a real screen | Not seen anywhere: a headless desktop has no pointer and one display |
