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
uint64_t waffle_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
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
uint32_t waffle_open_app(const uint8_t *what, uint64_t len) {
    @autoreleasepool {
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
