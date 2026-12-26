// orlok:// links on macOS. The system names the app in its Info.plist and sends it an Apple event for each link. The event
// is written where `orlok open` leaves a link, and the running copy is told, so that both ways end in the same place.
#import <AppKit/AppKit.h>
#include <stdint.h>
#include <time.h>

uint32_t orlok_tell(uint32_t number);

@interface OrlokLinks : NSObject
- (void)link:(NSAppleEventDescriptor *)event reply:(NSAppleEventDescriptor *)reply;
@end

static OrlokLinks *links;

@implementation OrlokLinks
- (void)link:(NSAppleEventDescriptor *)event reply:(NSAppleEventDescriptor *)reply {
    (void)reply;
    NSString *text = [[event paramDescriptorForKeyword:keyDirectObject] stringValue];
    const char *home = getenv("HOME");
    if (!text.length || !home) return;
    // The folder of platform.cache_folder(), and a name that sorts after every link before it.
    NSString *dir = [NSString stringWithFormat:@"%s/Library/Caches/Orlok/links", home];
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:@{ NSFilePosixPermissions: @0700 } error:nil];
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    NSString *name = [NSString stringWithFormat:@"%@/%lld%09ld-mac", dir, (long long)now.tv_sec, now.tv_nsec];
    NSString *part = [name stringByAppendingString:@".part"];
    if (![text writeToFile:part atomically:NO encoding:NSUTF8StringEncoding error:nil]) return;
    if (rename(part.fileSystemRepresentation, [name stringByAppendingString:@".link"].fileSystemRepresentation) != 0) return;
    orlok_tell(7);
}
@end

// Again once the app has started, in case AppKit took the event for itself in between.
uint32_t orlok_listen_links(void) {
    if (!links) links = [OrlokLinks new];
    [[NSAppleEventManager sharedAppleEventManager] setEventHandler:links andSelector:@selector(link:reply:) forEventClass:kInternetEventClass andEventID:kAEGetURL];
    return 1;
}

// Before anything else, so that the link that starts the app is not missed.
__attribute__((constructor)) static void listen_early(void) { @autoreleasepool { orlok_listen_links(); } }
