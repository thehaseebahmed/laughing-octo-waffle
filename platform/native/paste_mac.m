// macOS: gives the keyboard back to an app and presses Command V there. Needs the Accessibility permission.
#import <ApplicationServices/ApplicationServices.h>
#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

uint64_t orlok_front(void) {
    @autoreleasepool {
        NSRunningApplication *front = NSWorkspace.sharedWorkspace.frontmostApplication;
        return front && ![front isEqual:NSRunningApplication.currentApplication] ? (uint64_t)front.processIdentifier : 0;
    }
}

uint32_t orlok_paste_permit(uint64_t target) {
    (void)target;
    if (!AXIsProcessTrusted()) return 2;
    return IsSecureEventInputEnabled() ? 3 : 1;
}

void orlok_paste_ask(void) {
    @autoreleasepool {
        AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{ (__bridge NSString *)kAXTrustedCheckOptionPrompt : @YES });
    }
}

void orlok_bring(uint64_t target) {
    @autoreleasepool {
        [[NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)target] activateWithOptions:0];
    }
}

// The event carries its own modifiers, so a key that the person still holds does not change it.
uint32_t orlok_press_paste(uint64_t target) {
    CGEventSourceRef from = CGEventSourceCreate(kCGEventSourceStateCombinedSessionState);
    uint32_t sent = 0;
    for (int down = 1; from && down >= 0; down--) {
        CGEventRef key = CGEventCreateKeyboardEvent(from, kVK_ANSI_V, down == 1);
        if (!key) break;
        CGEventSetFlags(key, kCGEventFlagMaskCommand);
        CGEventPostToPid((pid_t)target, key);
        CFRelease(key);
        sent++;
    }
    if (from) CFRelease(from);
    return sent == 2;
}

uint64_t orlok_app_name(uint64_t target, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        const char *name = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)target].localizedName.UTF8String;
        return name && strlcpy((char *)out, name, room) < room ? strlen(name) : 0;
    }
}
