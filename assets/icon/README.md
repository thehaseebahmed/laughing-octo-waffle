# The Orlok icon

The vampire's shadow presses a key. Original artwork. `draw.py` draws every file here:
`python3 draw.py OUTDIR`, with shapely, numpy, resvg-py and pillow installed.

Each size has its own drawing: full from 64 px, mid from 40, small from 20, tiny below that.

| System | App icon | Tray or menu bar, used once there is one |
|---|---|---|
| macOS | `macos/Orlok.icns` | `macos/orlokTemplate.png` and `@2x`, black on clear |
| Windows | `windows/orlok.ico` | `windows/orlok-tray-*-taskbar.ico` |
| Linux | `linux/hicolor/` | `orlok-symbolic.svg`, in the same tree |

`scripts/package.sh` puts them in the packages.
