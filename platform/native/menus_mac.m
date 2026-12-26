// macOS: the menu bar of an app through Accessibility, as Tinycast's AXMenuAccess.swift reads it. The bar is read cold:
// a submenu that the app has not built yet has no children and gives no rows, since opening it would flash its menus.
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

// A hung app must not hold the walk, and a huge bar is cut short rather than waited for.
static const float SWEEP = 0.2f;
static const double BUDGET = 1.0;

uint32_t orlok_menus_able(void) { return 1; }
uint32_t orlok_menus_allowed(void) { return AXIsProcessTrusted() ? 1 : 0; }

void orlok_menus_allow(void) {
    NSDictionary *ask = @{(__bridge NSString *)kAXTrustedCheckOptionPrompt: @YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)ask);
}

// Only apps in the Dock have a menu bar of their own.
uint32_t orlok_menu_bar(uint64_t target) {
    @autoreleasepool {
        NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)target];
        return app && app.activationPolicy == NSApplicationActivationPolicyRegular ? 1 : 0;
    }
}

static double seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static CFTypeRef value_of(AXUIElementRef e, CFStringRef name) {
    CFTypeRef v = NULL;
    return AXUIElementCopyAttributeValue(e, name, &v) == kAXErrorSuccess ? v : NULL;
}

static NSString *string_of(AXUIElementRef e, CFStringRef name) {
    CFTypeRef v = value_of(e, name);
    if (!v) return nil;
    NSString *s = CFGetTypeID(v) == CFStringGetTypeID() ? [(__bridge NSString *)v copy] : nil;
    CFRelease(v);
    return s;
}

// -1 when the app does not say.
static int bool_of(AXUIElementRef e, CFStringRef name) {
    CFTypeRef v = value_of(e, name);
    if (!v) return -1;
    int b = CFGetTypeID(v) == CFBooleanGetTypeID() ? (CFBooleanGetValue(v) ? 1 : 0) : -1;
    CFRelease(v);
    return b;
}

static NSArray *children_of(AXUIElementRef e) {
    CFTypeRef v = value_of(e, kAXChildrenAttribute);
    if (!v) return @[];
    NSArray *a = CFGetTypeID(v) == CFArrayGetTypeID() ? [(__bridge NSArray *)v copy] : @[];
    CFRelease(v);
    return a;
}

static BOOL can_press(AXUIElementRef e) {
    CFArrayRef names = NULL;
    if (AXUIElementCopyActionNames(e, &names) != kAXErrorSuccess || !names) return NO;
    BOOL found = [(__bridge NSArray *)names containsObject:(__bridge NSString *)kAXPressAction];
    CFRelease(names);
    return found;
}

// A tab or a line break in a name would break the line.
static NSString *one_line(NSString *s) {
    if (!s) return @"";
    return [[s stringByReplacingOccurrencesOfString:@"\t" withString:@" "] stringByReplacingOccurrencesOfString:@"\n" withString:@" "];
}

static void walk(NSArray *nodes, int depth, double until, NSMutableString *out) {
    for (id node in nodes) {
        if (seconds() >= until) return;
        AXUIElementRef e = (__bridge AXUIElementRef)node;
        AXUIElementSetMessagingTimeout(e, SWEEP);
        NSArray *nested = children_of(e);
        NSString *title = one_line(string_of(e, kAXTitleAttribute));
        if (nested.count > 0) {
            [out appendFormat:@"%d\t0\t0\t\t0\t%@\n", depth, title];
            walk(nested, depth + 1, until, out);
            continue;
        }
        unsigned flags = 0;
        if (bool_of(e, kAXEnabledAttribute) == 0) flags |= 1;
        if (bool_of(e, CFSTR("AXHidden")) == 1) flags |= 2;
        if (!can_press(e)) flags |= 8;
        NSString *key = one_line(string_of(e, kAXMenuItemCmdCharAttribute));
        long bits = 0;
        CFTypeRef m = value_of(e, kAXMenuItemCmdModifiersAttribute);
        if (m) {
            if (CFGetTypeID(m) == CFNumberGetTypeID()) CFNumberGetValue(m, kCFNumberLongType, &bits);
            CFRelease(m);
        }
        [out appendFormat:@"%d\t%u\t0\t%@\t%ld\t%@\n", depth, flags, key, bits, title];
    }
}

uint64_t orlok_menu_read(uint64_t target, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        if (!AXIsProcessTrusted()) return 0;
        AXUIElementRef app = AXUIElementCreateApplication((pid_t)target);
        AXUIElementSetMessagingTimeout(app, SWEEP);
        NSMutableString *text = [NSMutableString string];
        CFTypeRef bar = value_of(app, kAXMenuBarAttribute);
        if (bar && CFGetTypeID(bar) == AXUIElementGetTypeID()) walk(children_of((AXUIElementRef)bar), 0, seconds() + BUDGET, text);
        if (bar) CFRelease(bar);
        CFRelease(app);
        const char *bytes = text.UTF8String;
        size_t n = strlen(bytes);
        if (n <= room) memcpy(out, bytes, n);
        return n;
    }
}

// Mirrors the walk level for level, so that a row that was shown is found again, or nothing is.
static AXUIElementRef find(NSArray *nodes, NSMutableArray *trail, NSArray *path, NSString *title) {
    for (id node in nodes) {
        AXUIElementRef e = (__bridge AXUIElementRef)node;
        NSString *name = one_line(string_of(e, kAXTitleAttribute));
        NSArray *nested = children_of(e);
        if (nested.count == 0) {
            if ([trail isEqualToArray:path] && [name isEqualToString:title]) return (AXUIElementRef)CFRetain(e);
            continue;
        }
        BOOL named = [name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length > 0;
        if (named) [trail addObject:name];
        BOOL fits = trail.count <= path.count && [[path subarrayWithRange:NSMakeRange(0, trail.count)] isEqualToArray:trail];
        AXUIElementRef found = fits ? find(nested, trail, path, title) : NULL;
        if (named) [trail removeLastObject];
        if (found) return found;
    }
    return NULL;
}

uint32_t orlok_menu_press(uint64_t target, const uint8_t *path, uint64_t path_len, uint64_t command) {
    (void)command;
    @autoreleasepool {
        if (!AXIsProcessTrusted()) return 0;
        NSString *all = [[NSString alloc] initWithBytes:path length:(NSUInteger)path_len encoding:NSUTF8StringEncoding];
        NSArray *parts = [all componentsSeparatedByString:@"\x1f"];
        if (parts.count == 0) return 0;
        NSArray *menus = [parts subarrayWithRange:NSMakeRange(0, parts.count - 1)];
        NSRunningApplication *running = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)target];
        if (!running || running.terminated) return 0;
        AXUIElementRef app = AXUIElementCreateApplication((pid_t)target);
        AXUIElementSetMessagingTimeout(app, SWEEP);
        CFTypeRef bar = value_of(app, kAXMenuBarAttribute);
        AXUIElementRef item = NULL;
        if (bar && CFGetTypeID(bar) == AXUIElementGetTypeID()) item = find(children_of((AXUIElementRef)bar), [NSMutableArray array], menus, parts.lastObject);
        if (bar) CFRelease(bar);
        CFRelease(app);
        if (!item) return 0;
        // Still there, enabled, shown and pressable right now.
        BOOL ready = bool_of(item, kAXEnabledAttribute) != 0 && bool_of(item, CFSTR("AXHidden")) != 1 && can_press(item);
        if (ready) {
            [running activateWithOptions:0];
            ready = AXUIElementPerformAction(item, kAXPressAction) == kAXErrorSuccess;
        }
        CFRelease(item);
        return ready ? 1 : 0;
    }
}
