// macOS: hides the opaque sheet Blood's ui lays behind every window but a HUD. It is square, so it
// shows as grey corners behind the panel's rounded ones, and it keeps the desktop from showing through.
#import <Cocoa/Cocoa.h>

uint32_t orlok_prepare_panel(void) {
    uint32_t count = 0;
    @autoreleasepool {
        for (NSWindow *w in NSApp.windows) {
            if (![w isKindOfClass:NSPanel.class] || w.opaque) continue;
            for (NSView *v in w.contentView.subviews) {
                if ([v isMemberOfClass:NSView.class] && v.layer.opaque && !v.hidden) { v.hidden = YES; count++; }
            }
        }
    }
    return count;
}

// Showing the panel already gives it the keyboard here.
uint32_t orlok_focus_panel(void) { return 1; }

// A program without a Dock icon does not come to the front by itself.
uint32_t orlok_focus_settings(void) {
    @autoreleasepool {
        for (NSWindow *w in NSApp.windows) {
            if ([w isKindOfClass:NSPanel.class] || !w.visible || ![w.title hasSuffix:@" Settings"]) continue;
            [NSApp activateIgnoringOtherApps:YES];
            [w makeKeyAndOrderFront:nil];
            return 1;
        }
        return 0;
    }
}

int32_t orlok_app_in_front(void) {
    @autoreleasepool {
        NSRunningApplication *front = NSWorkspace.sharedWorkspace.frontmostApplication;
        return front && ![front isEqual:NSRunningApplication.currentApplication] ? front.processIdentifier : 0;
    }
}

// Blood's ui takes shortcuts itself here.
int32_t orlok_grab_keys(uint32_t keysym, uint32_t mods) { (void)keysym; (void)mods; return -2; }
void orlok_release_keys(void) { }
uint32_t orlok_key_presses(void) { return 0; }

// The room that the menu bar and the Dock leave on the main display, in points.
uint32_t orlok_main_display(int32_t out[5], uint64_t room) {
    NSScreen *main = NSScreen.screens.firstObject;
    if (room < 5 || !main) return 0;
    NSRect r = main.visibleFrame;
    int32_t at[5] = { (int32_t)r.origin.x, (int32_t)r.origin.y, (int32_t)r.size.width, (int32_t)r.size.height, 100 };
    memcpy(out, at, sizeof at);
    return 1;
}
