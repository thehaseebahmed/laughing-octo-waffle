# Architecture

Tinycast keeps its decisions in pure `Model/` files and its effects behind them. Blood makes that split
part of the language: a function lists the services it `needs`, and a test provides fake ones. The port
leans on it.

## Layers

```text
app/        main, wiring, the window loop
ui/         draw functions and design tokens; state in, view out
features/   one folder per feature: model (pure) and its messages
platform/   Blood services for the operating system, with one layer per system and one fake
native/     small C or Objective-C files, only where Blood's ui package has no answer
```

Dependencies point down only. `features/` never imports `platform/` layers, only the services they
implement. `ui/` never does I/O.

## Rules

- **Decisions are pure.** Ranking, matching, parsing, layout and placement take every fact as an
  argument, the clock included. They declare no `needs`.
- **Effects are services.** `Apps`, `Launch`, `Hotkeys`, `Tray`, `Clipboard`, `Store` and the rest are
  Blood services. Each has a live layer per system and an in-memory layer for tests.
- **A system that cannot do something says so.** A layer returns `Unsupported`, and the feature hides its
  row or explains why. It never fails silently.
- **The visible order is the selection order.** As in Tinycast, one flat index runs over the rows the
  list shows. Section headers never take an index.
- **One place resolves one thing.** One function activates a row, whether by Return, click or shortcut.
- **The name lives in one constant**, `app.NAME`.

## The window

One long-lived process owns one hidden panel. Summoning shows it, hiding keeps it warm.

- `ui.SurfaceMode.FloatingPanel` gives a borderless, topmost panel on all three systems.
- A second launch sends its arguments to the first over a local socket and exits. `waffle toggle` is the
  same path, and it is what a Wayland desktop shortcut runs.
- Placement is Tinycast's: centred, a little above the middle of the display that has the pointer,
  resolved once per summon.

## Native code

| Need | macOS | Windows | Linux |
|---|---|---|---|
| Global shortcut | `ui` | `ui` | X11 key grab; GlobalShortcuts portal on Wayland |
| Tray icon | `NSStatusItem` | `Shell_NotifyIcon` | StatusNotifierItem over D-Bus |
| App list and icons | `NSWorkspace` | Start menu, `AppsFolder` | `.desktop` files, icon themes |
| Clipboard watching | `NSPasteboard` | `AddClipboardFormatListener` | XFixes; data-control on Wayland |
| Paste into another app | Accessibility | `SendInput` | XTest; portal on Wayland |

Each file stays small, exposes a flat C interface, and is tested by a C smoke test as well as through
its Blood service.

## Tests

| Kind | Runs | Covers |
|---|---|---|
| Model tests | everywhere, headless | ranking, parsing, state, ported Tinycast cases |
| Property tests | everywhere, headless | selection never leaves the list, matching never crashes, and similar rules |
| Scene tests | everywhere, headless | the real `draw` and `on` against a fake shell: keys in, rows and focus out |
| Layout tests | everywhere, headless | every frame, inset and height in the visual spec |
| Screenshots | each system's CI runner | the real renderer, compared with a stored picture within a tolerance |
| End to end | Linux in CI | the real program under Xvfb, driven by real key events |

## Gates

`blood check`, `blood lint`, `blood test` and `blood build` must pass on Linux, macOS and Windows before a
pull request is opened for review. CI runs the same commands from the same script, so a local pass and a
CI pass mean the same thing.
