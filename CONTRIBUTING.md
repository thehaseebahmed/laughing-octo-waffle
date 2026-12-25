# Contributing to Orlok

Read this before you take an issue. It is written so that somebody who has never seen this project can finish a feature alone.

## What this is

Orlok is a keyboard launcher for macOS, Windows and Linux. It is a port of [Tinycast](https://github.com/abue-ammar/tinycast), a Mac launcher in Swift, to the [Blood](https://github.com/anomalyco/blood) language.

- **Layout, sizes, states and keys** come from Tinycast.
- **Colours, type and texture** come from blood-lang.org. `docs/visual-spec.md` has every number.
- Tinycast's name, icon and art are never used. Its code is AGPL-3.0, and so is this repository.
- Follow Tinycast commit `d86200bc53eb5a7a34c52b66bd664e31023f9579`, not its newest version.

## Set up

```sh
git clone https://github.com/thehaseebahmed/laughing-octo-waffle orlok && cd orlok
git clone https://github.com/abue-ammar/tinycast ../tinycast && git -C ../tinycast checkout d86200bc53eb5a7a34c52b66bd664e31023f9579
git clone --branch v0.0.23 --depth 1 https://github.com/anomalyco/blood ../blood   # the language's own source, to look things up
./scripts/install-linux-tools.sh        # Linux only
export PATH="$(./scripts/install-blood.sh):$PATH"
export BLOOD_CC=clang-19                # Linux only
./scripts/check.sh quick                # check, lint and test
./scripts/check.sh                      # everything, about three minutes
```

The compiler is pinned to 0.0.23. Do not move it.

## Where to start from

The pull requests are stacked: each branch starts from the one before it. Until everything is merged, `main` does **not** have the code. Start from the newest open feature branch, which is the one with the highest number in its name (`feat/16-settings-window` when this was written):

```sh
gh api 'repos/thehaseebahmed/laughing-octo-waffle/pulls?state=open&per_page=100' -q '.[] | "\(.number) \(.head.ref) <- \(.base.ref)"'
git switch -c feat/17-your-feature origin/feat/16-settings-window
```

If all of them are merged, start from `main`.

## How the code is laid out

| Folder | What belongs there | May it touch the system? |
| --- | --- | --- |
| `core/` | Every decision: matching, ranking, parsing, state, what a key does. Pure functions and plain structs | No. `caps: []` makes the compiler refuse it |
| `calc/` | The calculator | No |
| `view/` | Drawing. State in, picture out | No |
| `platform/` | One small service per need, over C or Objective-C in `platform/native/` | Yes |
| `app/` | The program: command line, window loop, wiring | Yes |
| `tests/drive/` | Scripts that drive the real, packaged app with real key events | |
| `tests/pictures/<system>/` | Reference pictures | |

`docs/architecture.md` says more. The important types are:

- `core.Palette` in `core/palette.blood`: the whole state of the launcher. `Palette.on(event) -> Outcome` is the only way to change it. The app carries out the `Outcome`.
- `core.Entry` and `core.Kind` in `core/entry.blood`: one row of the launcher and what kind of thing it is.
- `core/builtin.blood`: Orlok's own commands. A new command starts here.
- `core.Menu`, `core.MenuItem` and `core.Action` in `core/menu.blood`: the actions menu.
- `core.Settings` in `core/settings.blood`: every setting, with reading and writing `settings.json`. `core/preferences.blood` puts the settings in the window.
- `core.Saved` in `core/saved.blood`: what outlives the program without being a setting.
- `State`, `Msg` and `Win` in `app/main.blood`: the program's own state, its messages and its windows.
- `view/sample.blood`: the made-up screens that become reference pictures.

## How to add a feature, always in this order

1. Read the Tinycast files that the issue names. Copy its **behaviour**, not its Swift structure.
2. Write the decisions in `core/` with their tests. Port Tinycast's test cases that apply, in `core/tinycast_<feature>_tests.blood` or `core/<feature>_tests.blood`. Say on the first line which file they follow.
3. Add the drawing in `view/`, with a scene test that sends keys and clicks (`view/preferences_tests.blood` shows how), and add sample screens to `view/sample.blood`.
4. Add the system part in `platform/`: one `pub extern service` in Blood, one small file per system in `platform/native/`, listed in `platform/package.blood`. Every C function starts with `orlok_`. Give it an in-memory version for tests.
5. Wire it in `app/main.blood`. Slow work never runs on the window's thread: use a thread in the C file that posts a wake, as `watch_linux.c` does, or a child process that is looked at now and then, as `platform/download.blood` does.
6. Add its settings to `core/settings.blood` **and** to `core/preferences.blood`. Use Tinycast's key names in `settings.json`.
7. Add steps to `tests/drive/linux.sh`, `macos.sh` and `windows.ps1`.
8. Run `./scripts/check.sh`, look at every new picture, copy the right ones from `out/drawn/` to `tests/pictures/<system>/`, and update the docs.

## Rules of this repository

- The visible order is the selection order: one flat index over the rows. Section titles never take an index.
- One function activates a row, whether by Return, click or shortcut.
- While the launcher is hidden nothing runs: no timer and no polling, unless the issue says so (watching the clipboard is one).
- A system that cannot do something says so. The row is hidden or explains why. It never fails silently.
- Red (`Colors.blood`) marks one thing at a time: what Return acts on.
- Draw code holds no numbers of its own. Sizes go in `view/sizes.blood`, colours come from `view.Colors` by role.
- The app's name is written only in `core/name.blood`.
- Never delete what a person wrote. A file that cannot be read is kept under another name first, as `platform.keep_broken` does.
- Files are written beside the old one and then moved into its place (`put_at` in `platform/store.blood`).
- Never edit `pkg/`, `core/fold_table.blood` or a reference picture by hand.
- Do not add a dependency without asking the owner. Blood's own packages are fine, but its TLS and cryptography are unaudited, so use the system's.
- Never skip, weaken or delete a test to make a check pass.

## Traps in Blood 0.0.23

- No imports: write the package name, as in `core.Entry`. No semicolons.
- `$` starts a value inside a string. A real dollar sign is `$$`.
- Strings and structs move when they are used. Keep one with `.clone()`. A field cannot be moved out of a borrowed struct.
- Two files of one package cannot declare the same name, even with `priv`. Test helpers share names too.
- A closure that captures something cannot be stored in a `let`. Pass it straight in.
- `.Some(x) == y` needs a left side whose type is known. Use `is .Some(x)` to look inside.
- A struct literal in an `if` condition or a `for ... in` must be put in a `let` first.
- `let x: Option<T> = try f()` turns any error into `.None`. `f() ?? return` works too.
- A closure for a function that returns nothing must not end in a value. End it with `let _ = ...`.
- No assertion inside an `if` or a loop that may not run: the linter calls it `conditional_assert`. Count first, and assert after the loop.
- A public function with two `bool` parameters is a lint finding. Pass a struct or an enum.
- `View.on_key` listens only while its own node has the focus. `View.key` listens in the whole window. `View.on_input` gets raw keys.
- An uploaded picture belongs to one window. A second window needs its own copy.
- `calc`, `core` and `view` with a hidden clock or file read do not compile. That is on purpose.
- To find how something is done, search `../blood/std` and `../blood/pkg` first: `rg 'pub fn .*read_link' ../blood/std`.

One test: `blood test 'core.name of the test'`. One package: `blood test core`. `blood lint` must report 0 findings.

## Checking the C files for systems you do not have

```sh
clang-19 -std=c23 -D_GNU_SOURCE -Wall -Wextra -fsyntax-only platform/native/FILE_linux.c
clang-19 --target=x86_64-w64-mingw32 -isystem /usr/x86_64-w64-mingw32/include -std=c23 -Wall -Wextra -fsyntax-only platform/native/FILE_win.c   # needs mingw-w64
```

Objective-C can only be checked by the Mac in CI.

## Driving the real app

- Only one run of `check.sh` at a time on one Linux machine: the drivers share display `:97`.
- On Linux the first key after the X server starts can get lost. Press `shift` first.
- `xdotool getwindowgeometry` counts the frame twice. Use `xwininfo -name 'Title'` for where a window is.
- On a Mac, Blood keeps only 16 letters while it draws. Type long text in parts, with a pause.
- On Windows, Alt+Space opens a window's own menu when nobody took that shortcut. Press Escape after it.
- After hiding, the app in front on the Mac runner is not always the Finder. Ask only whether the panel is hidden.

## Delivering it

1. One feature is one pull request. If an issue names several, open them in that order, each on top of the one before.
2. Commits and titles are [Conventional Commits](https://www.conventionalcommits.org) with a scope: `feat(clipboard): keep a history of copied text`.
3. Push, then open a **draft** pull request against the branch you started from. Fill in `.github/pull_request_template.md` completely.
4. CI runs the same gate on `macos-15`, `windows-2025` and `ubuntu-24.04`, and puts its pictures on the branch `screenshots`, in `<your branch>/<macOS|Windows|Linux>/{drawn,driven}`, even when it fails. The first run always fails on macOS and Windows, because the new pictures have no reference yet. Look at them, copy the good ones from `drawn` to `tests/pictures/{macos,windows}/`, and push again. `driven/failed.png` shows where a driver stopped.
5. A Mac run can wait 20 minutes for a machine. If GitHub cancels it, the next push starts it again.
6. Never write that something works on a system where nobody looked at a picture of it running. Write "built in CI only" or "not checked".
7. Do not merge, force-push or rewrite pushed commits. The owner merges, by squashing.

## Order of work

The [open issues](https://github.com/thehaseebahmed/laughing-octo-waffle/issues) are written so that one is enough to start from. Each says what it needs first. This is the order that makes sense:

- **First, one after the other:** #23, #24, #25, #26, #27, #28
- **Then the daily features:** #29, #30, #31, #34, #35, #36, #37, #38, #40, #32, #33, #41, #42, #39
- **Windows, notes and links:** #43, #44, #45, #46, #48, #47
- **Any time:** #49, #50
- **Later:** #51, #52, #53, #54, #55, #56, #57, #58, #59
- **Only after the owner said yes:** #60, #61, #62, #63
