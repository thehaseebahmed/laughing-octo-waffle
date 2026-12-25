# Plan

Port Tinycast to macOS, Linux and Windows in Blood, one feature per pull request.

## Size of the job

Tinycast is large. At the commit this port follows, its feature code alone is about 121,000 lines of
Swift, with about 3,400 tests across 33 feature folders. Four of those folders hold more than 40% of it:
AI, Extensions, Window Management and Notes. A useful launcher needs far less, so the order below puts
the daily-use core first and the large, optional features last.

## Order of work

| # | Pull request | Done when |
|---|---|---|
| 0 | This plan, and the license change | You merge it |
| 1 | Feasibility spike | A window is drawn, tested and screenshotted, with a yes or no per system for each piece below |
| 2 | Foundation | Scaffold, pinned compiler, gates, and CI on three systems with screenshots as artifacts |
| 3 | Palette shell | Search field, sections, rows, selection, footer, action menu, dark and light, all on sample data |
| 4 | App search and launching, then real icons | Real apps on each system, ranked as Tinycast ranks them, open with Return |
| 5 | Summoning, then the tray icon | Global shortcut, single instance, `orlok toggle`, placement, focus return, and a tray icon on each system |
| 6 | Favorites, suggestions, learning | Launcher state survives a restart |
| 7 | Calculator, in six steps: arithmetic and percentages, units, dates, time zones, money, then the rest of its phrases | Tinycast's own cases pass, and each step says which |
| 8 | Settings window and settings file, with aliases and hiding | Every setting so far can be changed and reloads live |
| 9 | Clipboard history | |
| 10 | Emoji and symbols | |
| 11 | File search | |
| 12 | Quicklinks | |
| 13 | Custom commands | |
| 14 | System actions | |
| 15 | Snippets | |
| 16 | Window switcher | |
| 17 | Window management, then layouts, then rooms | |
| 18 | Notes | |
| 19 | Deep links | |
| 20 | Widgets, calendar, dictionary | |
| 21 | AI chat, quick actions, MCP | |
| 22 | Uninstall, backup, Raycast import, updates, onboarding | |
| 23 | Camera, extensions | Not ported, see "Open choices" |
| 24 | Automatic tiling in the spirit of Hyprland | Not in Tinycast. Asked for by the owner, for later: #65 |
| 25 | Dictation | Left out at first, see "Open choices" |

Pull requests stack: each branch starts from the one before, so work goes on while earlier ones wait for
review. Merge from the bottom up.

## The gate for every feature

1. The relevant invariants from Tinycast's `docs/features/*.md` are listed in the pull request, each
   marked kept, changed or not applicable, with the reason.
2. Its relevant test cases are ported and pass, next to new tests for per-system behaviour.
3. `blood check`, `blood lint`, `blood test` and `blood build` pass.
4. The real app is run, its main states are screenshotted, and the pictures are compared with
   [the visual spec](visual-spec.md) and Tinycast's screenshot. They go in the pull request.
5. The pull request says, for each system: **seen running**, **built in CI only**, or **not checked**.
6. Commits and pull request titles read like `feat(calculator): convert units`: a
   [Conventional Commits](https://www.conventionalcommits.org) type, the part it changes, and what it does.

Nothing is called verified on a system where nobody saw it run.

## What decides whether this works

These come from reading Blood's source. [The spike](feasibility.md) then ran them on Linux and Windows.

| A launcher needs | macOS | Windows | Linux, X11 | Linux, Wayland |
|---|---|---|---|---|
| Borderless, always-on-top panel | in `ui` | in `ui` | in `ui` | in `ui` where the compositor has layer-shell; not GNOME |
| See-through window | in `ui` | in `ui` | in `ui`, needs a compositor | in `ui` |
| Blur behind the window | in `ui` | not in `ui` | not in `ui` | not in `ui` |
| Global shortcut | in `ui` | in `ui` | **not in `ui`**: we grab the key ourselves | **not in `ui`**: portal, or a desktop shortcut that runs `orlok toggle` |
| Tray icon | not in `ui` | not in `ui` | not in `ui` | not in `ui` |

A missing piece gets a small native file per system behind one Blood service. The look does not depend
on blur: the panel is almost opaque, as blood-lang.org is, so a system without it loses very little.

## Risks

- **Blood is early pre-alpha.** It promises no compatibility before 1.0. The compiler is pinned, and
  moving the pin is always a pull request of its own.
- **Windows support is experimental.** Blood's own docs say its `ui` tests passed on Windows with an
  earlier compiler and have not been run since. Expect to hit bugs nobody has reported.
- **The ownership checker has known gaps**, so a passing check is not proof of memory safety. Native
  code is run under sanitizers in CI.
- **Its cryptography and TLS are unaudited.** Features that need them (AI, updates, Raycast import) use
  the system's own libraries, or wait.
- **Wayland leaves some features to the desktop**: placing a window, reading other apps' windows, watching the
  clipboard and typing into other apps. The matrix marks each.
- **No Mac or Windows machine is in the loop.** CI builds, tests and screenshots both, but real use of
  shortcuts, focus and permissions there needs a person.

## Open choices

1. **License.** The repository started as MIT. A port of AGPL code cannot stay MIT.
2. **Row 23.** Extensions (about 15,000 lines), dictation and camera cost the most for the least
   everyday use.
   **Settled on 25 December 2026:** the owner left out all three. Later that day the owner put dictation
   back, as row 25.
