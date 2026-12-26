# Working on it

## Set up

| System | Needs |
|---|---|
| macOS | Xcode Command Line Tools |
| Linux | `scripts/install-linux-tools.sh` on Ubuntu 24.04, or the same packages elsewhere |
| Windows | Visual Studio's C++ tools and Git Bash |

Then `scripts/install-blood.sh` downloads the pinned compiler, checks it and prints the folder to put on
`PATH`.

## Run it

```sh
export BLOOD_CC=clang-19 # Linux only
blood pkg fetch          # once, and after package.lock changes
blood run app.main
blood run app.main demo  # on made-up entries; picking one prints it
```

## The gate

```sh
scripts/check.sh        # everything CI runs
scripts/check.sh quick  # check, lint and test
```

It checks, lints, tests and builds. Then it draws every sample screen and compares it with its reference
picture, and runs the real program and drives it with real key events. CI runs the same script on Linux,
macOS and Windows.

## Packages

`scripts/package.sh out/orlok.exe out/package` puts the program, its fonts and its icon together: an
`Orlok.app` on a Mac, a folder with `orlok.exe` on Windows, and `bin/` and `share/` on Linux, to copy into
`~/.local`. The gate drives that packaged app. `scripts/pack-release.sh` makes the file to download from it, and CI
keeps that with each run, as `orlok-<system>`.

None of them is signed, so macOS and Windows [warn before the first start](install.md).

## Making a release

1. Raise `VERSION` in `core/name.blood`, and write `docs/releases/VERSION.md`. That text goes on the release.
2. Merge that. On GitHub, open Actions, then **release**, and press **Run workflow**. Pushing a branch called
   `release/VERSION` does the same.
3. It runs the whole gate on all three systems and puts the three files and their checksums into a **draft**. If there is a
   draft of that version already, its files are replaced and its words stay.
4. Try the files from the draft. Then press **Publish** on its page. Only that makes it public, and it makes the tag.

A version that is out is never changed. The script stops, and you raise the number.

## Reference pictures

`tests/pictures/<system>/` holds one set per system, because each one draws text its own way. The screens
are the ones in `view/sample.blood`.

A new or changed picture fails the gate until somebody has looked at it. If it is right, copy it from
`out/drawn/` to the references. CI puts its pictures on the `screenshots` branch, under the branch's name,
which is how to get the ones for a system you do not have.

A comparison ignores small rounding differences and up to 24 stray pixels. A changed letter is well over
a hundred.

## Rules that are easy to miss

- `core.NAME` is the only place in the program where the app's name is written. `scripts/package.sh` has it too.
- Colours come from `view.Colors` by role, and corners and fonts from it too (`c.skin.row`, `c.font(.Regular, 13.0)`), so that every style has its own. Sizes come from `view/sizes.blood`. Draw code holds no numbers
  of its own.
- `core/fold_table.blood` is never edited by hand. `scripts/make-fold-table.py` makes it.
- Blood calls the main key `cmd` on every system: Command on a Mac, Control on Windows and Linux.
- `pkg/` is never edited by hand. `scripts/vendor-ui.sh` makes it.
- A file that follows a Tinycast file says so on its first line.
