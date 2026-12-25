// macOS: hides the opaque sheet Blood's ui lays behind every window but a HUD. It is square, so it
// shows as grey corners behind the panel's rounded ones, and it keeps the desktop from showing through.
#import <Cocoa/Cocoa.h>

uint32_t waffle_prepare_panel(void) {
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
uint32_t waffle_focus_panel(void) { return 1; }
