// The actions that no program on a Mac does: locking, and the keys that music players listen to.
#import <AppKit/AppKit.h>
#include <dlfcn.h>

static uint32_t media_key(int key) {
    if (!AXIsProcessTrusted()) return 0;
    for (int state = 0xA; state <= 0xB; state++) {
        NSEvent *press = [NSEvent otherEventWithType:NSEventTypeSystemDefined location:NSZeroPoint modifierFlags:0 timestamp:0
                                        windowNumber:0 context:nil subtype:8 data1:(key << 16) | (state << 8) data2:-1];
        CGEventPost(kCGHIDEventTap, press.CGEvent);
    }
    return 1;
}

uint32_t orlok_act(uint32_t number, uint32_t value) {
    (void)value;
    @autoreleasepool {
        switch (number) {
            case 1: {
                // Apple has no public call for this. It is looked up, so a Mac without it says so and goes on.
                void *login = dlopen("/System/Library/PrivateFrameworks/login.framework/Versions/Current/login", RTLD_NOW);
                int (*lock)(void) = login ? (int (*)(void))dlsym(login, "SACLockScreenImmediate") : NULL;
                if (!lock) return 0;
                lock();
                return 1;
            }
            case 8: return media_key(16);
            case 9: return media_key(17);
            case 10: return media_key(18);
            default: return 0;
        }
    }
}
