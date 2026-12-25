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
