// macOS: what an app bundle says about itself, and whether Orlok has Full Disk Access, found without asking for it.
// Windows has the uninstaller; a Mac has none to start.
#import <Foundation/Foundation.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static uint64_t put(NSString *s, uint8_t *out, uint64_t room) {
    const char *b = s.UTF8String;
    size_t n = strlen(b);
    if (n <= room) memcpy(out, b, n);
    return n;
}

// The system refuses to open either database without the grant, silently: no prompt. A Mac without the per-user one
// still has the system's.
uint32_t orlok_full_disk_access(void) {
    NSString *own = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/com.apple.TCC/TCC.db"];
    for (NSString *path in @[own, @"/Library/Application Support/com.apple.TCC/TCC.db"]) {
        int fd = open(path.fileSystemRepresentation, O_RDONLY);
        if (fd >= 0) { close(fd); return 1; }
    }
    return 0;
}

// "id\tCFBundleName" of a bundle.
uint64_t orlok_bundle_info(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSString *p = [[NSString alloc] initWithBytes:path length:(NSUInteger)n encoding:NSUTF8StringEncoding];
        NSBundle *b = p ? [NSBundle bundleWithPath:p] : nil;
        if (!b) return 0;
        NSString *name = [b objectForInfoDictionaryKey:@"CFBundleName"];
        NSString *line = [NSString stringWithFormat:@"%@\t%@", b.bundleIdentifier ?: @"", [name isKindOfClass:NSString.class] ? name : @""];
        return put(line, out, room);
    }
}

// "id\tpath" of the running copy, so that it refuses to uninstall itself.
uint64_t orlok_own_bundle(uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSBundle *b = NSBundle.mainBundle;
        return put([NSString stringWithFormat:@"%@\t%@", b.bundleIdentifier ?: @"", b.bundlePath ?: @""], out, room);
    }
}

uint64_t orlok_uninstaller(const uint8_t *place, uint64_t pn, const uint8_t *title, uint64_t tn, uint8_t *out, uint64_t room) { (void)place; (void)pn; (void)title; (void)tn; (void)out; (void)room; return 0; }
uint32_t orlok_start_uninstaller(const uint8_t *command, uint64_t n) { (void)command; (void)n; return 0; }
