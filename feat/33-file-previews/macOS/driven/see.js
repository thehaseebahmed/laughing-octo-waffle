// Whether the launcher's panel is on the screen, and which app has the keyboard.
ObjC.import("AppKit"); ObjC.import("CoreGraphics")
function run(argv) {
    const seen = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(1, 0)))
    const ours = seen.filter(w => w.kCGWindowOwnerPID == argv[0] && w.kCGWindowBounds.Width == 750)
    const front = $.NSWorkspace.sharedWorkspace.frontmostApplication
    return (ours.length ? "shown " : "hidden ") + ObjC.unwrap(front.localizedName)
}
