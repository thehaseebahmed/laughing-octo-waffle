// What macOS knows about an app, and opening one.
#import <AppKit/AppKit.h>
#include <stdint.h>

static NSString *text_of(const uint8_t *bytes, uint64_t len) {
    return [[NSString alloc] initWithBytes:bytes length:len encoding:NSUTF8StringEncoding];
}

static NSString *clean(id value) {
    if (![value isKindOfClass:NSString.class]) return @"";
    NSArray *lines = [value componentsSeparatedByCharactersInSet:NSCharacterSet.controlCharacterSet];
    return [lines componentsJoinedByString:@" "];
}

// 'of' is an app's path. Writes its name as Finder shows it, bundle id, version, the name it declares,
// and any other names, with tabs between. Answers how many bytes that is, even when there is no room.
uint64_t orlok_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSString *path = text_of(of, of_len);
        NSDictionary *info = path ? [NSBundle bundleWithPath:path].infoDictionary : nil;
        if (!info) return 0;
        NSString *name = clean([NSFileManager.defaultManager displayNameAtPath:path]);
        if ([name.pathExtension isEqualToString:@"app"]) name = name.stringByDeletingPathExtension;
        NSMutableArray *fields = [NSMutableArray arrayWithObjects:name, clean(info[@"CFBundleIdentifier"]),
            clean(info[@"CFBundleShortVersionString"]), clean(info[@"CFBundleDisplayName"] ?: info[@"CFBundleName"]), nil];
        id others = info[@"CFBundleAlternateNames"];
        if ([others isKindOfClass:NSArray.class]) for (id other in others) [fields addObject:clean(other)];
        NSData *data = [[fields componentsJoinedByString:@"\t"] dataUsingEncoding:NSUTF8StringEncoding];
        if (data.length <= room) memcpy(out, data.bytes, data.length);
        return data.length;
    }
}

// Opens the app at exactly this path, even while another copy of it runs. Answers 1 once it is open.
uint32_t orlok_open_app(const uint8_t *what, uint64_t len) {
    @autoreleasepool {
        if (len > 1 && !what[0]) {
            NSURL *file = [NSURL fileURLWithPath:text_of(what + 1, len - 1) ?: @"/"];
            if ([NSWorkspace.sharedWorkspace openURL:file]) return 1;
            // Nothing is set to open such files. Every Mac has TextEdit.
            NSURL *editor = [NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:@"com.apple.TextEdit"];
            if (!editor) return 0;
            [NSWorkspace.sharedWorkspace openURLs:@[file] withApplicationAtURL:editor configuration:[NSWorkspaceOpenConfiguration configuration] completionHandler:nil];
            return 1;
        }
        if (len > 1 && what[0] == 1) {
            NSURL *address = [NSURL URLWithString:text_of(what + 1, len - 1) ?: @""];
            return address && [NSWorkspace.sharedWorkspace openURL:address];
        }
        NSString *path = text_of(what, len);
        if (!path) return 0;
        NSWorkspaceOpenConfiguration *how = [NSWorkspaceOpenConfiguration configuration];
        how.allowsRunningApplicationSubstitution = NO;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block uint32_t opened = 0;
        [NSWorkspace.sharedWorkspace openApplicationAtURL:[NSURL fileURLWithPath:path] configuration:how
            completionHandler:^(NSRunningApplication *app, NSError *error) {
                opened = app != nil && error == nil;
                dispatch_semaphore_signal(done);
            }];
        // A slow app may take a while to say so. It is on its way by then, so that counts as opened.
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) != 0) return 1;
        return opened;
    }
}

// Draws the icon of the app at 'of' into side * side RGBA pixels, in the style the Mac is set to.
uint32_t orlok_draw_icon(const uint8_t *of, uint64_t of_len, uint64_t side, uint8_t *out, uint64_t room) {
    if (side == 0 || side > 1024 || room < side * side * 4) return 0;
    @autoreleasepool {
        NSString *path = text_of(of, of_len);
        NSImage *icon = path ? [NSWorkspace.sharedWorkspace iconForFile:path] : nil;
        CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        memset(out, 0, side * side * 4);
        CGContextRef to = CGBitmapContextCreate(out, side, side, 8, side * 4, srgb, (uint32_t)kCGImageAlphaPremultipliedLast | (uint32_t)kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(srgb);
        if (!icon || !to) { CGContextRelease(to); return 0; }
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:to flipped:NO];
        NSGraphicsContext.currentContext.imageInterpolation = NSImageInterpolationHigh;
        [icon drawInRect:NSMakeRect(0, 0, side, side) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
        [NSGraphicsContext restoreGraphicsState];
        CGContextRelease(to);
        // The Mac multiplies colours by their alpha; ours stay as they are.
        for (uint64_t i = 0; i < side * side * 4; i += 4) {
            uint32_t a = out[i + 3];
            for (int c = 0; c < 3; c++) {
                uint32_t v = a ? (out[i + c] * 255 + a / 2) / a : 0;
                out[i + c] = v > 255 ? 255 : (uint8_t)v;
            }
        }
        return 1;
    }
}

// Looking for apps is quick here, so it happens when somebody asks for them.
void orlok_begin_apps(void) { }
uint32_t orlok_apps_ready(void) { return 1; }
uint32_t orlok_icon_ready(const uint8_t *of, uint64_t of_len, uint64_t side, uint32_t wait) { (void)of; (void)of_len; (void)side; (void)wait; return 1; }

// The apps that run: one line each, the process id, a tab, the path of its bundle (or program), a tab,
// and the name of its program. Answers how many bytes that is, and writes them only when they all fit.
uint64_t orlok_running_list(uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSMutableString *text = [NSMutableString string];
        for (NSRunningApplication *app in NSWorkspace.sharedWorkspace.runningApplications) {
            NSString *path = app.bundleURL.path ?: app.executableURL.path;
            if (!path || app.processIdentifier <= 0) continue;
            NSString *name = app.executableURL.lastPathComponent ?: @"";
            [text appendFormat:@"%d\t%@\t%@\n", app.processIdentifier, clean(path), clean(name)];
        }
        NSData *data = [text dataUsingEncoding:NSUTF8StringEncoding];
        if (data.length <= room) memcpy(out, data.bytes, data.length);
        return data.length;
    }
}

// Asks the app with this process id to quit, as its own Quit would, or with 'force' ends it at once.
// Answers 1 when the app was there to ask.
uint32_t orlok_running_end(uint64_t pid, uint32_t force) {
    @autoreleasepool {
        NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)pid];
        if (!app) return 0;
        return force ? [app forceTerminate] : [app terminate];
    }
}

// Whether a process with this id still runs.
uint32_t orlok_running_alive(uint64_t pid) {
    @autoreleasepool {
        NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)pid];
        return app != nil && !app.terminated;
    }
}
