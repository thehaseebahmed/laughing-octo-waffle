## Summary

<!-- What does this change and why? One or two sentences a reviewer can read first. -->

## Changes

<!-- The notable changes, grouped by area (Launcher, Calculator, macOS, Windows, Linux, Website, CI, ...). -->

-

## Screenshots

<!-- Required for UI changes. Pictures of the real app. Delete rows that don't apply. -->

|         | Dark | Light |
| ------- | ---- | ----- |
| macOS   |      |       |
| Windows |      |       |
| Linux   |      |       |

<!-- Seen running, built in CI only, or not checked. Seen running means that somebody looked at it there. -->

| System         | State |
| -------------- | ----- |
| macOS          |       |
| Windows        |       |
| Linux, X11     |       |
| Linux, Wayland |       |

## How to test

<!-- Steps a reviewer can follow. `out/orlok.exe demo` opens the launcher with sample data. -->

1. `./scripts/check.sh` runs the whole gate. `./scripts/check.sh quick` stops after the tests
2.

## Checklist

<!-- Delete items that don't apply. -->

- [ ] `blood check`, `blood lint`, `blood test` and `blood build` pass
- [ ] The real app was run, and its pictures were looked at in dark and light and compared with `docs/visual-spec.md`
- [ ] Tinycast's test cases for this part are ported and pass
- [ ] Tinycast's invariants for this part are listed under Notes as kept, changed or not applicable, each with a reason
- [ ] Nothing is called working on a system where nobody saw it run
- [ ] New images, icons and fonts are original or properly licensed, and none of Tinycast's name, icon or art is used
- [ ] Code that follows a Tinycast file says so, and new dependencies are named with their licenses
- [ ] No secrets, API keys or personal data in code, pictures or fixtures
- [ ] README and `docs/` updated if setup, behaviour or the plan changed

## Notes for reviewers

<!-- Trade-offs, known limits, follow-ups, which pull request this one is stacked on, anything that needs a closer look. -->
