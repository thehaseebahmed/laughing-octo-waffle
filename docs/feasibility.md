# Can Blood carry a launcher?

**On Linux with X11 and on Windows: yes**, with a small native file on each for what Blood's `ui` leaves
out. **On macOS: not known yet.** `ui` offers every piece there and we build for it, but no Mac has run
the test program so far.

Tested on 25 December 2026 with Blood 0.0.23, using the program in `spike/`: a 750 by 475 panel with a
header, two sections and six rows. A script drove it with real key events while it took screenshots.

## Results

| A launcher needs | Linux, X11 | Windows Server 2025 | macOS 15 |
|---|---|---|---|
| Builds, and tests pass with no window | yes | yes | not checked |
| Draws a picture with no window, for screenshots | yes | yes | not checked |
| Frameless panel over other apps | yes, **with our file** | yes | not checked |
| See-through with rounded corners | yes, needs a compositor | yes, **with our file** | not checked |
| Arrow keys, Return, Escape | yes | yes | not checked |
| Hide, and give focus back | yes | yes | not checked |
| Global shortcut brings it back | yes, **with our file** | yes | not checked |
| Blur behind the panel | no | no | offered by `ui`, not checked |
| Tray icon | not in `ui`, not tried | not in `ui`, not tried | not in `ui`, not tried |

"Yes" means it was seen in a screenshot or in the program's own log, not only built. Linux ran on Xvfb
with openbox and picom, here and in CI. Windows ran on GitHub's runner. **Wayland was not tried.**

The pictures and logs are on the
[`screenshots` branch](https://github.com/thehaseebahmed/laughing-octo-waffle/tree/screenshots/spike/feasibility).

## What needed fixing, and how

| Found | Fix |
|---|---|
| `ui` does not build on Linux as a downloaded package. Blood turns inline assembly off for those, and `ui` uses it to name its libraries | `ui` is copied into `pkg/` by `scripts/vendor-ui.sh`, unchanged except that its tests are left out |
| Linux: the window manager puts a title bar on the panel | Our file asks for none, before the panel is shown |
| Linux: `ui` has no global shortcut | Our file grabs the key. If another program holds it, the grab fails cleanly and says so |
| Linux: a panel shown a second time is no longer kept above other windows | Our file has to ask again before every show. Not done in the spike |
| Windows: a grey square shows behind the rounded corners. Blood asks Windows for a backdrop on every window | Our file turns the backdrop off |
| Windows: spaced-out letters are drawn without the spacing, and "FAVORITES" was cut to "FAVORIT…" | No letter spacing anywhere |
| Linux: letters our font lacks come from one other font, so Chinese, Japanese and Korean names show as boxes | Not fixed. It needs a change to `ui`, ours or upstream |
| Without blur, text behind a 94% panel shows through enough to distract | The panel is nearly opaque where there is no blur |

## What this does not show

- **Speed and memory.** Both machines drew in software, with no graphics card, so their numbers mean
  nothing for real use.
- **A person using it.** Shortcuts, focus and permissions on a real Mac or Windows desktop still need
  somebody to try them.
- **Wayland.** GNOME on Wayland will not let an app place its own window or take a global shortcut
  directly. The plan there is a desktop shortcut that runs `waffle toggle`.
- **Input methods and screen readers.** `ui` reports support on Windows. Nobody has tried either.

## Verdict

Go on. Nothing found so far needs another language or framework. The open risk is macOS: if a Mac shows
something `ui` cannot do, the plan changes there before more is built on it.
