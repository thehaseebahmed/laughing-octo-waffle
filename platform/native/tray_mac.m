// macOS: the item in the menu bar. A click opens its menu, as Tinycast's does.
#import <AppKit/AppKit.h>
#include <stdint.h>

uint32_t orlok_tell(uint32_t number);

@interface OrlokTray : NSObject
@property(strong) NSStatusItem *item;
- (void)pick:(NSMenuItem *)row;
@end
@implementation OrlokTray
- (void)pick:(NSMenuItem *)row { orlok_tell((uint32_t)row.tag); }
@end

static OrlokTray *tray;

uint32_t orlok_show_tray(const uint8_t *what, uint64_t len) {
    @autoreleasepool {
        NSString *all = [[NSString alloc] initWithBytes:what length:len encoding:NSUTF8StringEncoding];
        NSArray<NSString *> *words = [all componentsSeparatedByString:@"\0"];
        if (words.count < 3) return 0;
        NSImage *picture = [[NSImage alloc] initWithSize:NSMakeSize(18, 18)];
        for (NSString *file in @[@"orlokTemplate.png", @"orlokTemplate@2x.png"]) {
            NSImageRep *rep = [NSImageRep imageRepWithContentsOfFile:[words[0] stringByAppendingPathComponent:file]];
            rep.size = NSMakeSize(18, 18);
            if (rep) [picture addRepresentation:rep];
        }
        picture.template = YES; // black on clear, which the menu bar draws in its own colour
        tray = [OrlokTray new];
        tray.item = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
        if (picture.representations.count) tray.item.button.image = picture; else tray.item.button.title = [words[1] substringToIndex:1];
        tray.item.button.toolTip = words[1];
        tray.item.button.accessibilityLabel = words[1];
        NSMenu *menu = [NSMenu new];
        for (NSUInteger i = 2; i + 1 < words.count; i++) {
            NSInteger number = [words[i] substringToIndex:1].integerValue;
            if (number == 0) { [menu addItem:NSMenuItem.separatorItem]; continue; }
            NSMenuItem *row = [[NSMenuItem alloc] initWithTitle:[words[i] substringFromIndex:1] action:@selector(pick:) keyEquivalent:@""];
            row.target = tray;
            row.tag = number;
            [menu addItem:row];
        }
        tray.item.menu = menu;
        return 1;
    }
}

void orlok_hide_tray(void) {
    if (tray) [NSStatusBar.systemStatusBar removeStatusItem:tray.item];
    tray = nil;
}

// The workspace in view, for tiling (#65): beside the mark in the menu bar, and in its tooltip. Empty takes it away.
static void label_now(NSString *label) {
    if (!tray) return;
    tray.item.length = label.length ? NSVariableStatusItemLength : NSSquareStatusItemLength;
    tray.item.button.title = label;
    tray.item.button.imagePosition = label.length ? NSImageLeft : NSImageOnly;
    tray.item.button.toolTip = label.length ? [NSString stringWithFormat:@"Orlok, workspace %@", label] : @"Orlok";
}

uint32_t orlok_tray_label(const uint8_t *what, uint64_t len) {
    NSString *label = [[NSString alloc] initWithBytes:what length:len encoding:NSUTF8StringEncoding] ?: @"";
    if (NSThread.isMainThread) label_now(label); else dispatch_async(dispatch_get_main_queue(), ^{ label_now(label); });
    return tray ? 1 : 0;
}
