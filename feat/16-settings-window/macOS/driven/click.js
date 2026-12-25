// Clicks at a place in the settings window, counted from its top left corner: it draws under its title bar.
ObjC.import("CoreGraphics")
function run(argv) {
    const seen = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(1, 0)))
    const w = seen.find(w => w.kCGWindowOwnerPID == argv[0] && w.kCGWindowBounds.Width == 900)
    if (!w) throw "no settings window"
    const at = { x: w.kCGWindowBounds.X + Number(argv[1]), y: w.kCGWindowBounds.Y + Number(argv[2]) }
    for (const kind of [5, 1, 2]) { $.CGEventPost(0, $.CGEventCreateMouseEvent(null, kind, at, 0)); delay(0.1) }
}
