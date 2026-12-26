# Architecture

Tinycast keeps its decisions in pure `Model/` files and its effects behind them. Blood makes that split
part of the language: a function lists the services it `needs`, and a test provides fake ones. The port
leans on it.

## Layers

```text
app/        the program: command line, window loop, wiring
view/       everything drawn: colours, sizes, type, draw functions. State in, view out
core/       every decision: matching, ranking, parsing, placement, state. No files, clock or window
calc/       the calculator: a query and a place's clock in, an answer out
platform/   Blood services for the operating system, over small C or Objective-C files in native/
tools/      programs for the checks, not shipped
pkg/        Blood's ui package, copied
```

Dependencies point down only: `app` uses all three, `view` uses `core`, `core` uses
`calc`, and none of those three uses `platform`. The compiler enforces it. Each folder is its own Blood package, and `calc`,
`core` and `view` declare `caps: []`, so a file read or a clock in any of them does not compile.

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
- **The name lives in one constant**, `core.NAME`.

## The window

One long-lived process owns one hidden panel. Summoning shows it, hiding keeps it warm.

- `ui.SurfaceMode.FloatingPanel` gives a borderless, topmost panel on all three systems.
- A second launch hands what it was asked to the first and exits: over a local socket on macOS and Linux,
  as a window message on Windows. `orlok toggle` is the same path, and it is what a Wayland desktop shortcut runs.
- `core.Presence` decides when it comes and goes. While it is hidden nothing runs: no timer and no polling,
  apart from the 2.4 seconds of a notice.
- It opens as if for the first time, and looks for new apps right after it is on the screen.
- Placement is Tinycast's: centred, its top 18% of the way down the display that has the pointer,
  resolved once per summon.

## Screens

The launcher and every list that a command opens share one panel and one search field. `core/screen.blood` has them:
`Mode` is the screen that is open, and `Palette.below` the ones under it, each with what was typed and selected there.
A command pushes its screen when the panel is open, and Escape or Backspace in an empty field goes back. What differs
per screen is asked in one place each: its rows, its prompt, what an empty list says, its actions, what Return does.

The first one is the calculator's history. Closing the panel keeps the screen for as long as it keeps the search.

A step that cannot be taken back asks first. `core/question.blood` says which ones do and what they ask, and
`Palette.carry_out` is the one place that goes ahead. The question lies over the launcher, which keeps the keyboard. When
something was done after the launcher is gone, or could not be done, `core.Notice` says so for 2.4 seconds. It has a
window of its own that never takes the keyboard.

## On Wayland

`WAYLAND_DISPLAY` decides at the start. Then the X11 files hand every question over to `platform/native/wayland.c`,
which has a connection and a thread of its own, or to `shortcut_portal.c`. A desktop offers what it wants to:

| Part | How | Where |
| --- | --- | --- |
| The panel above everything, with the keyboard | layer-shell, in `ui`. We ask for all keys, or some desktops would wait for a click | sway, Hyprland, niri, KDE. Elsewhere it is a window without a frame, and the desktop places it |
| The shortcut | the portal for global shortcuts. The desktop asks the person, and may pick other keys | meant for KDE, GNOME from 48 and Hyprland, and seen only with a stand-in. KDE 5.27 answered without any keys. Elsewhere, and when the portal does not say which keys, the settings show the command to bind: `orlok toggle` |
| The shortcut in GNOME before 48 | GNOME's own settings, through `gsettings`: a custom shortcut, and the same keys taken from GNOME's own list. `core/gnome.blood` reads and writes them, only when a person picks keys | GNOME 46, seen running. On X11 too, when GNOME has the keys |
| Messages | a layer over everything. Where there are none, a notification of the desktop, because a window would take the keyboard | GNOME |
| What is copied | data-control, under its old or its new name | sway, Hyprland, niri, KDE |
| What is copied in GNOME | XWayland: GNOME hands every copy on to X11 for older apps, and there anybody may listen. It keeps XWayland running, about 60 MB | GNOME 46 |
| The app in front, and pasting | the list of windows and a virtual keyboard, as wlroots has them | sway, Hyprland, niri. Elsewhere it copies, and says so |

A layer with all keys keeps them when somebody clicks elsewhere, so there a click does not close the launcher. Escape
and the shortcut do. A blink without the keyboard, as when a second keyboard is used, does not close it either.
The files in `platform/native/protocols` are made by `wayland-scanner` from the desktops' public descriptions.

## Pasting into another app

The launcher notes which app is in front before it shows itself. To paste, it puts the words on the clipboard, hides,
brings that app back and presses the system's own paste keys there. `core/paste.blood` decides when: only once that app
is in front, for at most half a second. In every other case the words stay on the clipboard and a notice says why.
Nothing asks for a permission before a person chose to paste.

| System | Keys | What it needs |
| --- | --- | --- |
| macOS | ⌘V, to that process only | Accessibility. A build that is not signed can lose it with every update |
| Windows | Ctrl+V | An app with no more rights than Orlok |
| Linux, X11 | Ctrl+V, and Ctrl+Shift+V in a terminal | The XTest extension |
| Linux, Wayland | The same, through a virtual keyboard | A desktop made with wlroots. Elsewhere it copies, and says so |

## The clipboard history

A watcher on a thread of its own notices what other programs copy and wakes the window's loop. `core/clipboard.blood`
keeps the texts, `core/clips.blood` is their screen, and `core/clip_form.blood` tells links and addresses from prose each
time they are drawn, so a better rule needs no new file.

- **A secret is never read.** Password managers mark what they copy: `org.nspasteboard.ConcealedType` and its two
  relatives on macOS, `ExcludeClipboardContentFromMonitorProcessing` or `CanIncludeInClipboardHistory` on Windows, and
  `x-kde-passwordManagerHint` on Linux. The mark is looked at before the text.
- **It stays on the machine,** in `clipboard.jsonl` beside `memory.json`, which only its owner can read. Each change adds
  a line, and the file is written anew once more than half of it is out of date. A line that a crash cut off costs
  itself only.
- **The same text is there once.** What Orlok puts on the clipboard itself does not count as a new copy.
- **Its limits:** 5000 entries besides the pinned ones, and 256 KB a text. A longer one is not kept, because half a text
  would be worse than none.
- macOS never says that something was copied, so there it looks twice a second. On Windows and X11 it sleeps until then.
- To leave out an app, put its name under `clipboard.disabledApps` in `settings.json`, as the history shows it.

A copied picture never passes through the window's thread. The watcher writes it as it came into `clips/` beside the
history, as PNG, or as BMP from a Windows bitmap, and hands on only the file's name. Another copy of this program
(`orlok picture`) then decodes it, names it after its pixels so that the same picture is there once, keeps a PNG byte for
byte, and writes a small copy of at most 520 pixels for the row and the preview. Deleting an entry deletes its picture,
and only names that this program gives are ever deleted. A picture copied before "Delete All Entries" is not kept when it
is ready. Putting one back on the clipboard offers PNG everywhere, with TIFF on macOS and a bitmap on Windows; on X11 the
watcher's own window hands it out, in parts when it is large. On Wayland outside GNOME only text is seen for now.

Copied files are kept by their paths, never by what is in them: `text/uri-list` (and GNOME's own form) on X11, `CF_HDROP`
on Windows, file URLs on macOS. Up to 32 files copied at once become one entry each. A file in a temporary folder is
left out when the app that copied it also offered text or a picture, since that file is only a way to carry them.
Putting one back offers the file itself, as Explorer and the Finder copy it, so pasting into a folder copies the file;
when the file is gone by then, a notice says so and the clipboard is left as it was.

`core/colour.blood` reads the colours that people copy (the four lengths of hex, and `rgb()`, `hsl()` and `oklch()` with
or without alpha) into sRGB, and writes each notation from those four numbers alone. A colour is refused rather than
guessed: `hsl(120, 100, 50)` without `%` is not one, six digits without `#` are a colour only with a letter among them,
and no colour has a name. The clipboard history draws a copied colour as a swatch, and the launcher answers a typed one
with a card, unless it is a calculation too. `view/colour.blood` is the one place a colour is drawn, over squares when it
lets light through.

## Emoji and symbols

`core/emoji.blood` reads the table and searches it, `core/emoji_screen.blood` is the screen, and `core/grid.blood` moves
through its cells. `scripts/make-emoji-table.py` makes the table from Unicode's own files.

- **The system draws every glyph.** Blood's `ui` draws letters in one colour, and on Linux it showed boxes, outlines and
  families that fall apart. So `platform/native/glyphs_*` asks Core Text, DirectWrite, or Pango with Cairo for a picture.
- **Never on the window's thread.** One thread draws and sleeps in between. A cell is empty until its picture is there.
- **Only what is on the panel.** A window has room for 256 pictures, so `app/glyphs.blood` keeps 140, lets the oldest go,
  and gives all of them back when the panel hides.
- **Linux loads Pango and Cairo when they are there.** Without them it draws the letters like any text.
- **Used often** is by when, two rows of it. In a search, use decides only between two that match equally well.
- **The history and the pins** are in `memory.json`. A pin that the table does not know is kept there and not shown.
- Switched off, the command is gone and the table is let go. It is read when the screen opens, never before.

## File search

It is off until somebody switches it on. Then Orlok starts itself once more as `orlok index`, a program that goes
through the folders in `fileSearch.scopes`, writes one file of names and ends, so the window never waits for a disk.

- **Names only.** Nothing looks inside a file. The list is `files.index` in the cache folder, which only its owner can
  read. Switching the search off deletes it.
- **One flat piece of memory.** Each name is a record of 32 bytes that points to its folder. The window reads the file
  as it is, without taking it apart. A word in half a million names takes a few milliseconds.
- **What is left out:** hidden files, `node_modules`, build folders, caches and the trash (`SKIPPED` in
  `core/ignore.blood`). `ignorePatterns` adds to them and `removedDefaultPatterns` takes some back.
- **How fresh it is.** A new list is made when the screen opens and the last is a minute old, and otherwise every
  quarter of an hour. There are no watchers: they need one handle per folder on Linux, and a big home runs out of them.
- **The trash, never a delete.** `NSFileManager`, `IFileOperation` and `gio trash` do it, and only after a question.
- **The file itself, or its path.** The main key with C puts the file on the clipboard as the system's file manager
  does, the same way a copied file in the clipboard history goes back. With Shift it is the path.
- **A picture shows itself.** Another copy of this program (`orlok preview`) reads a picture file of up to 32 MB and
  draws a small copy of at most 520 pixels into `previews/` in the cache folder, for only its owner to read. The
  person's file is only read. The small copies go when the screen closes.
- **In the launcher too,** with `fileSearch.showInLauncher`, off at first: the best five files under "Files", after what
  was ranked, once three letters or a whole path are typed. Their rows are `Line.File` and count in `Palette.found`,
  so no entry is taken for a file, and they have the actions of the screen.

## Quicklinks and places to fill in

`core/template.blood` fills in `{argument}`, `{clipboard}`, `{date}`, `{uuid}` and their like. It reads nothing itself: all
that can be filled in is handed to it. What it cannot understand stays as it was written. Month and day names are English.

- **A value cannot end an address or add to it.** Whatever goes into a web address is encoded, after `| uppercase` and the
  others, unless the link says `| raw`. A path is taken as it is.
- **What a link is** follows from its shape alone (`core.destination`). `javascript:` and `data:` lead nowhere.
- **The file is never lost.** When `quicklinks.json` cannot be read, Orlok leaves it as it is, writes nothing and says so.
- **Values are asked for beside the search,** only for the selected row, and drawing the fields reads neither the
  clipboard nor the clock.
- Three searches are there until somebody changes one. Nothing is sent before Return.
- **Import and export** (`core/quicklinks_file.blood`) use the same document as `quicklinks.json`, and a bare list
  imports too. An entry whose name, in any case, or link is there already is skipped, also within the same file, and
  each new one gets a new id. The file is picked in the system's own window (`orlok_choose_file`: `NSOpenPanel` and
  `NSSavePanel`, `IFileOpenDialog` and `IFileSaveDialog`), and on Linux in zenity's or kdialog's, which ask before a
  file is replaced.
- **Fallbacks** (`core/fallback.blood`) stand under every result in a section `Use “…” with…`, the words cut in the
  middle past 50 letters: Search Files while file search is on, and each quicklink whose first value without a
  default of its own is free text. A fallback is the row it opens, by that row's id; nothing about it is learned,
  pinned or hidden from it, and its actions menu has only its verb. The words fill that first value and open the link
  at once when nothing else is owed; otherwise its own screen opens with them filled in. Until somebody orders them, quicklinks that need only the words come first, so that Return
  on words that found nothing still searches the web, then the other quicklinks, then Search Files. Settings ▸ Fallbacks orders
  them with ↑ and ↓ and switches each off. The order and the switches are kept with what the launcher remembers
  (`Saved.fallbacks`, `Saved.fallbacks_off`), stored ids first and new ones after them, and a backup must leave them
  out: a list that grows can arm what runs from the launcher.

## Names in other scripts

`core/romanize.blood` spells a name in Latin letters when it has Cyrillic (by the BGN/PCGN table) or Japanese kana in it
(Hepburn, with kanji left out, since a Han reading would be Mandarin). `Entry.names` adds that spelling to the names that
rank like the title, so `telegram` finds Телеграм and `memo` finds メモ帳, and typing in the name's own script still
finds it as before. A name in Han alone has no spelling yet: that needs a reading for each of thousands of characters.

## The compact bar

With `appearance.compactMode`, `Palette.compact` says when only the search field shows: nothing typed, nothing else open,
and the down arrow not pressed since the launcher opened. `Palette.height` is then 56, and the panel's window takes that
height. Blood places a floating panel by its top edge again whenever its height changes, so the top edge stays put. One
Escape goes back to the compact bar and the next hides it. Return does nothing there, since no row shows.

## Apps that run

`core/app_actions.blood` gives an app's row Show in Folder (the main key and Return), and, only while the app runs,
Restart (main key and R), Quit (Control, Shift and Q) and Force Quit (with Option or Alt too). On Linux Blood's window
takes Control and Q with any other key as its own Quit, so there Quit and Force Quit are in the actions only. `core/running.blood` tells
which apps run from the system's list of the person's programs, which `orlok_running_list` in `platform/native/apps_*`
gives: on a Mac by the bundle, on Windows by the program that the Start menu's entry starts (a Store app has none, so it
gets none of these), and on Linux by the desktop file's program, its file name or its 15-byte short name. A program that
only starts another, as `env`, `sh`, `python3` or `flatpak` do, says nothing, so such apps get none of them either.

- **Quit asks.** A Mac app gets `terminate`, a Windows app `WM_CLOSE` on each of its windows, and a Linux app
  `_NET_CLOSE_WINDOW` on each of its X11 windows, or `SIGTERM` when it has none. Only Force Quit ends it at once.
- **Restart waits at most five seconds** for every one of the app's processes to end, and opens it again only then.
- The launcher looks at what runs when it opens and after it finds new apps, which takes a few milliseconds.

## Switching windows

`core/window_list.blood` is the screen: an `OpenWindow` each, the order `(minimised, place from the front, app, number)`
so that the order the system listed them in never matters, a search over the title with the app's name below it, at
most 200 rows, and the steps of the shortcut. It knows no window: `orlok_window_list` in `platform/native/windows_*`
writes a line per window, which `core.windows_in` reads, and the app puts the launcher's entry for each window's app on
it, by its process, or on Wayland by the app's name.

| System | The list | Switching |
| --- | --- | --- |
| macOS | the window server's front-to-back list for the order of apps, which needs no permission, and Accessibility for the windows and titles, 0.2 s per app. A minimised Finder window calls itself a dialog, so its minimise button decides | un-minimise, raise, make the app frontmost, activate it. Without Accessibility the screen says so, and Return asks for it |
| Windows | `EnumWindows` with Alt and Tab's rules: visible, a title, no tool window, not cloaked, the last active popup of its owner | restore, then `SetForegroundWindow`, with the input of the thread in front shared for a moment where the system refuses |
| Linux, X11 | `_NET_CLIENT_LIST_STACKING`, normal windows and dialogs that are not left out of the taskbar, `_NET_WM_STATE_HIDDEN` for minimised | `_NET_ACTIVE_WINDOW` from a pager, `WM_CHANGE_STATE` to minimise, `_NET_CLOSE_WINDOW` to close |
| Linux, Wayland | wlr-foreign-toplevel-management in `wayland.c`, ordered by when each window was last in front. Without it the command is hidden | activate, set minimised, close |

- **The list is read afresh each time the screen opens**, and the numbers in it last only until the next list.
- **Pressed again, the shortcut steps down**, and Switch Windows Backwards opens on the last window and steps up. A step
  made with the shortcut's modifiers held arms a look at them every 20 ms (`orlok_mods_held`), and letting go of any of
  them switches. Escape hides the launcher and switches to nothing. Wayland tells no app which keys are held, so there
  only Return switches.
- **Switching happens before the launcher hides**, while Orlok may still give the front away, and the launcher does not
  give the keyboard back to the app before. A window that is gone by then says so.
- Minimise marks the row at once, since the system can still call it open for a moment. Close and Quit read the list
  again a moment later, so a window that asks about unsaved work stays.
- The launcher is left out of the list, and so is its notice. The settings window is in it.

## Moving windows

`core/window_command.blood` lists the 36 commands, `core/tiles.blood` works out where one puts a window, and
`core/window_memory.blood` keeps what each press needs from the last, all three ported from Tinycast's
`WindowPlacementEngine` and `WindowActionMemory` with their tests. None of them knows a real window: places are
`Rect`s in pixels or points from the top left of the main display, y downwards, and a display is its whole place and the
part that panels, the taskbar, the menu bar and the Dock leave free.

- **Where it goes depends on where it is.** The display is the one that shows most of the window. Thirds and three
  fourths stack on a display taller than wide. A tile keeps its outer edge on the gap and halves it between neighbours,
  so two tiles side by side have exactly the gap between them, and odd widths still meet on a whole pixel.
- **A press depends on the last one.** The memory keeps, per window, where it was before Orlok first moved it, where it
  really landed (read back, since a terminal keeps to whole letters), the command, the display, and the step of the
  cycle. The same half pressed again on the same window and display goes round its cycle; anything else, or a window
  moved by hand since, starts over. 64 windows at most.
- **Sizes of one's own** (`core/window_size.blood`, after Tinycast's `CustomWindowSize`) are `customSizes` in the
  settings file: a name, which is also its id, a width and a height in points (a number) or as a part of the display
  (`"60%"`), one of nine places and an offset in points. A size stays on the display the window is on, inside the gap as
  Reasonable Size is, and is held on that display after its offset. The memory keeps it with no command, so it never
  cycles and is never a tile, and Restore undoes it.
- **Full screen is the system's own**: `AXFullScreen` (or the green button) on a Mac, `_NET_WM_STATE_FULLSCREEN` on
  X11; Windows has none, so Toggle Fullscreen is hidden there. A command on a window in full screen works out where it
  would go first, and leaves full screen only if it goes somewhere; then it asks again where the window is and places
  it. A window in full screen moved to another display goes back into full screen there. The memory knows whether a
  chain began in full screen, so Restore goes back into it, and whether Orlok left the window so, so full screen
  entered by hand starts over.
- **The app asks after the launcher hides**: `orlok_front_window` in `platform/native/windows_*` gives the window in
  front and every display as lines that `core.front_in` reads, and `orlok_window_place` moves it.

| System | Reading | Moving |
| --- | --- | --- |
| macOS | Accessibility's focused window of the frontmost app, `NSScreen` for the displays, flipped to count from the top | size, place, size again by Accessibility, with an app's help for screen readers switched off meanwhile so that it does not animate |
| Windows | `GetForegroundWindow`, what DWM says shows of it, `EnumDisplayMonitors` and each monitor's work area, in real pixels | out of maximized, then `SetWindowPos` with the unseen borders added back, twice where a display of another scale changes them |
| Linux, X11 | `_NET_ACTIVE_WINDOW`, its place with `_NET_FRAME_EXTENTS`, RandR monitors cut to `_NET_WORKAREA` | out of maximized, then `_NET_MOVERESIZE_WINDOW` from a pager, and up to 0.4 s for the window manager to answer |
| Linux, Wayland | none: no app may move another's windows, so the commands are hidden | |

## How fast windows move, for tiling

`spikes/moves` (`out/moves.exe`) moves up to six open windows ten times each, one after another as a layout would, and
prints how long each move took and how long a round of six took. The drives run it after they open their windows, and
it only prints. The numbers decide the limits of tiling (#65): a round of six has to be in place within 50 ms.

| System | One move | A round of six | Where |
| --- | --- | --- | --- |
| Linux, X11 | 1.5 ms, a terminal 8 ms | 16 ms | Xvfb and Openbox, five `xmessage` windows and one `xterm` |
| macOS | 2 to 3 ms, slowest 10 ms | 8 ms for a round of two, slowest 14 ms | the CI Mac, two TextEdit windows (Dec 26) |
| Windows | about 1 ms, now and then 30 to 46 ms | 8 to 13 ms, slowest 52 ms | the CI machine, three PowerShell and three Windows Terminal windows (Dec 26) |

Every system keeps within 50 ms for a usual round. On Windows one move in about 60 now and then takes 30 to 46 ms,
which can push a round of six just past 50 ms.

A move counts until the window is where it was sent, or on X11 until it has stood still for 5 ms, since a terminal keeps
to whole letters and never lands exactly.

## Tiling: the layouts

`core/tree.blood` is the first piece of tiling (#65), and knows no real window. A `Tree` holds windows and splits as a
list of nodes without holes, so that two trees of the same shape are equal and removing a window just put in gives back
the tree before. `places` turns it into a place for each window on a display:

- **Dwindle**, Hyprland's first layout: a new window splits the one with the focus. Whether a split is side by side or
  one above the other is decided when the places are worked out, from the part of the display it has, so the same tree
  is right on a wide and a tall display.
- **Master**: the first window takes 55% along the long side, and the rest share the other part evenly.
- **Places are parts of the display until the end**, and `core.tile` rounds the four edges, so neighbours share an
  edge exactly and the gap is whole at the display's edges and the same between windows.
- **Focus and moves go by places**, not by the tree: the window that way is the nearest whose place lies past the
  edge and shares the most of it, which works across displays too. Resizing moves the edge that faces that way, of the
  nearest split that has one, and leaves each side at least 10% of its split.

## Tiling: workspaces

`core/spaces.blood` puts trees on displays, and knows no real window either. A `Desk` has nine workspaces and a
scratchpad, each with a tree, the windows that float and where, and one that may fill the display. `arrange` gives every
window once: its place, whether it is in view, and whether it is over the tiled ones.

- **A workspace is on one display at most.** Going to one that another display shows moves the focus there instead.
- **Displays come and go.** A workspace remembers the display it belongs to. When that display goes away its
  workspaces wait on the first one left, and when it comes back they go home.
- **Dialogs, tool windows, pop-ups and windows that cannot be resized float** where they are, and so does an app whose
  rule says so. A rule can also name the workspace an app opens on.
- **The scratchpad** is a tenth workspace that comes over the one in view on the display with the focus.

## Apps that run

`core/app_actions.blood` gives an app's row Show in Folder (the main key and Return), and, only while the app runs,
Restart (main key and R), Quit (Control, Shift and Q) and Force Quit (with Option or Alt too). On Linux Blood's window
takes Control and Q with any other key as its own Quit, so there Quit and Force Quit are in the actions only. `core/running.blood` tells
which apps run from the system's list of the person's programs, which `orlok_running_list` in `platform/native/apps_*`
gives: on a Mac by the bundle, on Windows by the program that the Start menu's entry starts (a Store app has none, so it
gets none of these), and on Linux by the desktop file's program, its file name or its 15-byte short name. A program that
only starts another, as `env`, `sh`, `python3` or `flatpak` do, says nothing, so such apps get none of them either.

- **Quit asks.** A Mac app gets `terminate`, a Windows app `WM_CLOSE` on each of its windows, and a Linux app
  `_NET_CLOSE_WINDOW` on each of its X11 windows, or `SIGTERM` when it has none. Only Force Quit ends it at once.
- **Restart waits at most five seconds** for every one of the app's processes to end, and opens it again only then.
- The launcher looks at what runs when it opens and after it finds new apps, which takes a few milliseconds.

## The system's own actions

`core/system_action.blood` has the list, what is asked first, and the programs that do each one on a Mac and on Linux. On
Windows, and where no program does it, `platform/native/acts_*` asks the system.

- **One way in.** Return, a click, a digit and the actions menu all go through `Palette.run`, so no question can be skipped.
- **Nothing is forced.** Restart, shut down and log out let every app ask to save.
- **Tests never do the real thing.** On Linux stand-ins write down what they are called with. On a Mac and on Windows only
  the question is looked at.
- macOS asks once whether Orlok may control System Events or the Finder, and the media keys need Accessibility.
- Linux has no screen saver or "show desktop" that all desktops share, so those two rows are not there. Log Out works on
  GNOME, KDE Plasma, Xfce, Cinnamon and MATE.
- **What came of it is said** (`core.ActAnswer`): done, failed and why, a switch that is on or off now, or how many it did
  something to. `Act.told` turns that into the notice.
- **The microphone** is muted on the default input: on a Mac through Core Audio, step by step in
  `core/microphone.blood` as Tinycast does it, and only called done once the same device says so; on Windows through
  `IAudioEndpointVolume` on the default input; on Linux with `wpctl`, else `pactl`.
- **Hidden files** follow the Finder's `AppleShowAllFiles` (and the Finder starts again), Explorer's `Hidden` (and its
  windows look again), or GTK's `show-hidden`, which GNOME's Files reads.
- **Quit All** counts the apps that run when it asks, but Orlok and the file manager (the Finder, Explorer, Nautilus,
  Dolphin, Thunar, Nemo, Caja, PCManFM), and asks each one as Quit does. It looks again before it asks them.
- **Only on a Mac:** ejecting every disk at once, hiding the other apps and showing all again, Stage Manager and
  Bluetooth. Bluetooth's power has no public call, so it is looked up at run time, as Tinycast does. Bluetooth is left
  out on Windows and Linux, and so is ejecting, for now. Dismissing notifications is not done on any system: on a Mac it
  walks Notification Center's accessibility tree, which changes with each macOS version, and nobody here could see it
  run.

## The first start, and every login

- The first time somebody opens Orlok it says welcome in the settings window: the shortcut and three switches. It is there
  once: a `settings.json` means that it is not shown, and `orlok start` never shows it.
- **Start with the computer** is off until somebody turns it on. It is a launch agent on macOS, a value under `Run` on
  Windows and a file in `~/.config/autostart` on Linux, each of which runs `orlok start`. When the program has moved, the
  next start writes the new place down.

## What it remembers

`core.Saved` is everything that outlives the program without being a setting: the favorites, the answers that
were copied, and what was opened when and after typing what. It is one JSON file, written the moment something changes, beside the old one and then in its
place. A file that cannot be read is kept as `memory.json.broken`.

What a person sets is in a file of its own, `settings.json`, which is theirs to edit, link to or keep with their
other dotfiles: in `~/.config/orlok` on macOS and Linux, and `%APPDATA%\Orlok` on Windows. The keys are Tinycast's.
`core/settings.blood` reads it on top of the settings there are, so what is wrong in it is said and costs nothing.
A thread per system sleeps until the file changes (`inotify`, `kqueue`, `ReadDirectoryChangesW`), waits until the
editor is done, and sends the same kind of call as another copy of the program would. The launcher also looks
again whenever it opens, for a folder that cannot be watched. A change made in the launcher rewrites the whole
file, with a line for every setting.

The settings window is drawn from the same `core.Settings`. Its search above the tabs is `Settings.found`: every row of every tab whose title, note, group, tab or a few other words for it hold each word typed. `core/preferences.blood` says which rows it has and
what a click does, and each change goes the way of an edited file. It is a second window of the same program, with
a frame and a place among the others, and it exists only while it is open. While it waits for a new shortcut, the
old one is given back to the system, so that its keys reach the window.

Apps, commands and system actions can each have keys of their own, kept with their other name in `settings.json` as
`"shortcut"`. `core/row_keys.blood` says who holds which keys and moves them from one row to another; the window
offers to move keys that another row or the launcher has, and the file refuses a second owner. The app takes them with
numbers from 100 on, through `ui` on macOS and Windows and as more X11 grabs on Linux, and only for rows whose feature
is on, hidden from the search or not. A press goes through the same function as Return on the row: an app opens
without the launcher, and a screen opens in the launcher and closes when its keys are pressed again. Quit cannot have
keys, so that nothing ends the program by mistake. While any shortcut is recorded, all of them are given back.

| System | Folder |
|---|---|
| macOS | `~/Library/Application Support/Orlok` |
| Windows | `%APPDATA%\Orlok` |
| Linux | `$XDG_DATA_HOME/orlok`, or `~/.local/share/orlok` |

## Exchange rates

The only thing it asks the network for. `core.Exchange` decides when: a question about money that stands for a fifth
of a second asks for a table when the last one is a day old. After trouble it waits half an hour, or a minute without a
connection, and goes on with the old table, whose age is on the card. The table is in `rates.json` in the system's
cache folder. `platform.Download` runs curl, which every Mac and Windows 10 bring along: Blood's own TLS says not
to rely on it yet. The question itself never leaves the machine.

## AI, through Pi

Orlok does not talk to AI providers. It runs [Pi](https://pi.dev/) as a child process and speaks Pi's RPC protocol: one
JSON object per line on Pi's standard input and output. Issue #60 builds it in parts. So far the decisions, the system's
part, the set-up in Settings ▸ AI and the chat in the launcher are there, and `orlok ai-setup` runs the set-up from a
terminal, the model is chosen in the launcher, API keys are kept in the system's store, and Ollama and LM Studio are
found, an account can be signed in, and earlier chats can be opened again:

- `core/pi.blood` writes the commands, reads Pi's records and matches each answer to its command by id, not by order.
  Only a line feed ends a line, since U+2028 is text inside a JSON string.
- `core/chat.blood` is one chat: a question is asking, answering, stopping, stopped, failed or done, and a chat is busy
  until Pi says `agent_settled`, not `agent_end`, since Pi may still retry. Stopping keeps what arrived.
- `core/chat_screen.blood` is the chat inside the launcher, as Tinycast's Quick AI: Tab asks what is typed, the search
  field is where the next question is typed, Return sends it or stops the answer on its way, and the actions copy and
  start over. It never talks to Pi: it leaves each line in `Palette.to_pi`, and the app sends it. When Pi has ended,
  say after ten minutes with nothing asked, the next question brings the earlier ones along, so the new Pi knows them.
  `view/chat.blood` wraps each line to the panel itself, so that it knows how tall the chat is and keeps the newest
  line at the bottom.
- `core/model_screen.blood` lists the models Pi offers (`get_available_models`), by provider and searchable, and
  Return keeps the one picked as `ai.model` (`provider/id`) and tells Pi with `set_model`. Each new Pi is told it before
  anything else. With none chosen, Pi uses its own default.
- `core/local_models.blood` and `platform/local_models.blood`: opening the models has one curl ask Ollama
  (`127.0.0.1:11434/api/tags`) and LM Studio (`127.0.0.1:1234/v1/models`), two seconds at most each, and what they
  list goes into the `models.json` of Orlok's own Pi, under the providers `ollama` and `lmstudio`. A server that does
  not answer keeps the models it had. Pi reads that file only when it starts, so a Pi that runs is ended once it is
  idle and the list is asked again. A linked Pi keeps its own file. Its models come first in the list.
- `core/sign_in.blood` and `ai/pi/orlok-sign-in.js`: account sign-in uses Pi's own login flows. Pi's RPC has no login
  command and `pi auth login` needs a terminal, so Orlok ships a small Pi extension that a separate Pi in RPC mode loads
  with `--no-extensions --extension …` while the sign-in screen is open or a sign-in is under way. It adds
  `/orlok-sign-ins`, `/orlok-sign-in <provider>` and `/orlok-sign-out <provider>`, which call `ModelRuntime.login` and
  `logout`, so Pi keeps the credential in its own `auth.json`, as `pi auth login` would. Each step reaches Orlok as an
  extension UI notification whose message is `{"orlok": …}`; Pi's questions come as its own `select` and `input`
  dialogs. Orlok opens only `https://` pages, copies a device code on Return, and starts the chat's Pi again after a
  sign-in or sign-out.
- `core/chat_history.blood` and `platform/chat_history.blood`: with Keep chats on, Pi keeps each chat as a session file
  in `ai/sessions` (`--session-dir`). Chat History reads the newest 200 files, takes each one's questions and answers
  from its `message` entries, and lists them by their first question. Return shows the chat and sends `switch_session`,
  so Pi goes on in that file. The chat asks `get_state` for its file after its first question, and a Pi that starts
  again opens that file with `switch_session` before anything else, so a chat stays in one file. Without a file, as
  with Keep chats off, the next question brings the earlier ones along as before.
- `core/tool_ask.blood` and `ai/pi/orlok-ask.js`: with Let the model use tools on, Pi starts with
  `--no-extensions -e builtin:mcp -e builtin:codemode -e builtin:tool-search -e orlok-ask.js` and
  `--no-builtin-tools`, so it has the tools of the MCP servers it knows and never its own file or shell tools. The
  extension stops every tool call, a call from a codemode script too, at Pi's `tool_call` event and asks with a
  `select` dialog whose title is `{"orlok_tool": {name, input}}`. The chat shows the question with Allow This Chat,
  Always Allow and Decline; only an `Allow` answer lets the call run, and anything else blocks it with a reason the
  model reads. A server allowed for the chat is answered without asking until the chat ends; Always Allow keeps the
  server's name in `ai.toolsAllowed`. Any other dialog, or a question while nothing is asked, is declined. Each call
  shows as a line under the question from Pi's `tool_execution_start` and `tool_execution_end` events, which opens to
  what the tool was given and what it answered.
- `core/mcp_servers.blood` and `platform/mcp_servers.blood`: the MCP servers' screen, opened from Settings ▸ AI or
  the chat's actions. It runs `pi mcp list --json`, `add`, `remove`, `login` and `logout` on the Pi in use, one at a
  time, so Orlok never writes `mcp.json`. A server is added by a command, split as a shell would, or by an `https://`
  address (plain `http://` only on this computer). A token typed for an address is never drawn, goes to the system's
  store under `mcp-<name>`, and reaches Pi only in `ORLOK_MCP_TOKEN_<NAME>`, which the entry names with
  `--bearer-token-env-var`. The settings file names the servers that have a token (`ai.mcpTokens`), never a token.
  `pi mcp login` opens the sign-in page itself and waits for the browser. After a change the list is asked for again,
  and an idle chat Pi starts again to see it.
- `core/ai_keys.blood` is the screen of API keys. A key typed there is never drawn: the field's letters take the
  panel's colour, and the list says only how many there are. Return hands it to the app, which runs
  `pi auth check --provider … --json` with the key in that one variable, and keeps it only when Pi says ready. The
  settings file names the providers (`ai.keys`), never a key.
- `platform/secrets.blood` keeps keys under the provider's id: the login keychain on macOS
  (`native/secrets_mac.m`, Security.framework), the Credential Manager on Windows (`native/secrets_win.c`), and the
  desktop's keyring through `secret-tool` on Linux, which takes the key on its input. The app reads the kept keys
  once, the first time Pi could need them, and gives them to Pi as its variables (`ANTHROPIC_API_KEY` and the like).
  A copy of a key in the clipboard history is deleted once the key is kept.
- `core/ai_setup.blood` is turning AI on, as a state machine that does nothing itself: look for a Pi, link it, or fetch,
  check, unpack, install and verify Orlok's own copy of Node.js and Pi, each a step that the platform reports back on.
  Node.js's archive is checked against a SHA-256 written in that file, and Pi's packages against `ai/pi/package-lock.json`.
  An update of that copy is set up beside the old one, which keeps working until the new one answers.

- `platform/ai_setup.blood` carries out each step. Every slow one is a child process that is looked at now and then:
  `pi --version` for a Pi on `PATH` or in npm's global folder, curl for the download (no time limit, only a limit on
  stalling, and retries that go on where they stopped), `shasum`, `certutil` or `sha256sum` for the hash, the system's
  own `tar` for the archive, which on Windows reads zip files, and `npm ci --ignore-scripts` run by that Node.js itself,
  so that nothing depends on a shell or on `PATH`. A copy is put together in `ai/.part-runtime-…` and renamed into
  place only after its Pi answered, so a cancel, a failure or a crash leaves what was there.
- `platform/pi.blood` starts Pi with `std.sys.spawn_io`, writes lines, takes the whole lines it wrote since the last
  look, reads its error output only so that a full pipe never stops it, and ends it by closing its input, stopping it
  after three seconds. `core.pi_start` says how: `--mode rpc` with no tools, no MCP, no extensions, skills, templates
  or project files, a launcher's system prompt instead of Pi's coding one, and for Orlok's own copy
  `PI_CODING_AGENT_DIR=ai/agent`, `PI_SKIP_VERSION_CHECK=1` and `PI_OFFLINE=1`. API keys go in its environment only.
  `app/ai.blood` starts it for the first question, reads it every 30 ms while an answer comes, and ends it when AI
  is turned off, when how it has to start changes, after ten minutes with nothing asked, and when Orlok quits.
- Settings ▸ AI (`core/ai_settings.blood`) shows where the set-up stands, from a `core.AiView` that the app keeps up to
  date, and asks the app for each step with `core.Then.Ai`. `app/ai.blood` holds the set-up while the window runs: the
  switch turns it on or off, the loop starts each step and looks at it ten times a second while one runs, and Remove AI
  stops it and deletes `ai/`. The settings file has `ai.enabled`, Tinycast's key, and `ai.keepsChats` and `ai.pi`.
- `ai/` is `ai` in the memory folder on macOS and Linux, and `%LOCALAPPDATA%\Orlok\ai` on Windows, because it is large:
  about 360 MB once set up. The package carries `ai/pi/package.json` and its lock file, which npm installs from.

`tests/fixtures/pi-rpc.jsonl` is what a real Pi 1.12 wrote, and its README says how it was recorded.

## Native code

| Need | macOS | Windows | Linux |
|---|---|---|---|
| Global shortcut | `ui` | `ui` | X11 key grab; GlobalShortcuts portal on Wayland |
| Tray icon | `NSStatusItem` | `Shell_NotifyIcon`, on its own thread | StatusNotifierItem and dbusmenu over D-Bus, on its own thread |
| Time zone, clock, weeks, number format | `NSTimeZone`, `NSCalendar`, `NSNumberFormatter` | ICU, `GetLocaleInfoEx` | the zone link, `nl_langinfo` |
| Dark or light | `AppleInterfaceStyle` | `AppsUseLightTheme` | the desktop portal's `color-scheme` over D-Bus |
| App list | Tinycast's folders, names from `NSFileManager` | the system's `AppsFolder` | `.desktop` files |
| System settings pages | ExtensionKit `com.apple.Settings.extension.ui` panes, opened via `x-apple.systempreferences:` | build-gated `ms-settings:` table via `CurrentBuildNumber` | `NoDisplay=true` `Categories=Settings` `.desktop` files, plus `gnome-control-center` / `kcmshell6` |
| Opening an app | `NSWorkspace` | `ShellExecute` | a child in its own session |
| Icons | `NSWorkspace` | `IShellItemImageFactory` | icon themes; SVG through librsvg where it is installed |
| Clipboard watching | `NSPasteboard` | `AddClipboardFormatListener` | XFixes; data-control on Wayland, and in GNOME XFixes over XWayland |
| Paste into another app | Accessibility | `SendInput` | XTest; a virtual keyboard on Wayland |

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
| Installer | each system's CI runner, and fresh Ubuntu, Debian and Fedora in containers | the pasted line against what was just packed: first time, update, wrong file, remove. After a release, the same lines from orlok.thehaseebahmed.com |

## Gates

`blood check`, `blood lint`, `blood test` and `blood build` must pass on Linux, macOS and Windows before a
pull request is opened for review. CI runs the same commands from the same script, so a local pass and a
CI pass mean the same thing.
