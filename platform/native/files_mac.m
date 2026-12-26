// macOS: shows a file in Finder, and moves one to the Trash.
#import <Cocoa/Cocoa.h>

static NSURL *url_of(const uint8_t *path, uint64_t len) {
    NSString *text = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
    return text.length ? [NSURL fileURLWithPath:text] : nil;
}

uint32_t orlok_show_file(const uint8_t *path, uint64_t len) {
    @autoreleasepool {
        NSURL *file = url_of(path, len);
        if (![file checkResourceIsReachableAndReturnError:nil]) return 0;
        [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[file]];
        return 1;
    }
}

uint32_t orlok_trash_file(const uint8_t *path, uint64_t len) {
    @autoreleasepool {
        NSURL *file = url_of(path, len);
        return file && [NSFileManager.defaultManager trashItemAtURL:file resultingItemURL:nil error:nil];
    }
}

// The Finder's own window to open a JSON file, or to save one as 'name', which asks before replacing a file.
uint64_t orlok_choose_file(uint32_t save, const uint8_t *name, uint64_t name_len, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        __block NSString *path = nil;
        void (^ask)(void) = ^{
            [NSApp activateIgnoringOtherApps:YES];
            // allowedFileTypes needs no framework of its own, unlike UTType.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            if (save) {
                NSSavePanel *panel = [NSSavePanel savePanel];
                panel.nameFieldStringValue = [[NSString alloc] initWithBytes:name length:name_len encoding:NSUTF8StringEncoding] ?: @"Quicklinks.json";
                panel.allowedFileTypes = @[ @"json" ];
                if ([panel runModal] == NSModalResponseOK) path = panel.URL.path;
            } else {
                NSOpenPanel *panel = [NSOpenPanel openPanel];
                panel.canChooseDirectories = NO;
                panel.allowsMultipleSelection = NO;
                panel.allowedFileTypes = @[ @"json" ];
                if ([panel runModal] == NSModalResponseOK) path = panel.URL.path;
            }
#pragma clang diagnostic pop
        };
        if (NSThread.isMainThread) ask(); else dispatch_sync(dispatch_get_main_queue(), ask);
        if (!path) return 0;
        NSData *bytes = [path dataUsingEncoding:NSUTF8StringEncoding];
        if (bytes.length <= room) memcpy(out, bytes.bytes, bytes.length);
        return bytes.length ? bytes.length : 0;
    }
}
