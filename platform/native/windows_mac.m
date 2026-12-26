// macOS: the open windows of every app, for the screen that switches to one, as Tinycast's WindowSwitchSweep and
// WindowZOrder find them. The order of apps comes from the window server, which needs no permission. The windows and
// their titles come from Accessibility, which does.
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

uint32_t orlok_windows_able(void) { return 1; }

// The windows of the last list, by their place in it. They live until the next list.
enum { MOST = 1024 };
static AXUIElementRef listed[MOST];
static pid_t owners[MOST];
static int listed_count;

static void forget(void) {
    for (int i = 0; i < listed_count; i++) if (listed[i]) CFRelease(listed[i]);
    listed_count = 0;
}

static CFTypeRef copy_value(AXUIElementRef e, CFStringRef name) {
    CFTypeRef v = NULL;
    if (AXUIElementCopyAttributeValue(e, name, &v) != kAXErrorSuccess) return NULL;
    return v;
}

static BOOL flag(AXUIElementRef e, CFStringRef name) {
    CFTypeRef v = copy_value(e, name);
    BOOL yes = v && CFGetTypeID(v) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)v);
    if (v) CFRelease(v);
    return yes;
}

// Where each app is from the front: the first place one of its windows has in the window server's list.
static NSDictionary<NSNumber *, NSNumber *> *app_ranks(void) {
    NSMutableDictionary *ranks = [NSMutableDictionary dictionary];
    CFArrayRef all = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!all) return ranks;
    NSArray *windows = (__bridge NSArray *)all;
    NSUInteger next = 0;
    for (NSDictionary *w in windows) {
        if ([w[(id)kCGWindowLayer] intValue] != 0) continue;
        NSNumber *pid = w[(id)kCGWindowOwnerPID];
        if (pid && !ranks[pid]) ranks[pid] = @(next++);
    }
    CFRelease(all);
    return ranks;
}

static void clean(char *text) { for (char *c = text; *c; c++) if (*c == '\t' || *c == '\n' || *c == '\r') *c = ' '; }

// Every window that can be switched to: one line each, its number, its process, 1 when minimised, its app's place from
// the front, the app's name and the title, apart by tabs. Answers how many bytes that is, and writes them only when
// they all fit. Without Accessibility it answers 1 << 62 and lists nothing.
uint64_t orlok_window_list(uint8_t *out, uint64_t room) {
    if (!AXIsProcessTrusted()) return 1ull << 62;
    forget();
    uint64_t used = 0;
    @autoreleasepool {
        NSDictionary *ranks = app_ranks();
        pid_t own = getpid();
        for (NSRunningApplication *app in NSWorkspace.sharedWorkspace.runningApplications) {
            if (app.activationPolicy != NSApplicationActivationPolicyRegular || app.terminated || app.processIdentifier == own) continue;
            pid_t pid = app.processIdentifier;
            AXUIElementRef ax = AXUIElementCreateApplication(pid);
            if (!ax) continue;
            // One app that hangs may not stall the screen.
            AXUIElementSetMessagingTimeout(ax, 0.2f);
            CFTypeRef windows = copy_value(ax, kAXWindowsAttribute);
            NSNumber *rank = ranks[@(pid)];
            char name[256] = "";
            [(app.localizedName ?: @"") getCString:name maxLength:sizeof name encoding:NSUTF8StringEncoding];
            clean(name);
            if (windows && CFGetTypeID(windows) == CFArrayGetTypeID()) {
                CFArrayRef list = windows;
                for (CFIndex i = 0; i < CFArrayGetCount(list) && listed_count < MOST; i++) {
                    AXUIElementRef w = (AXUIElementRef)CFArrayGetValueAtIndex(list, i);
                    AXUIElementSetMessagingTimeout(w, 0.2f);
                    CFTypeRef subrole = copy_value(w, kAXSubroleAttribute);
                    BOOL standard = subrole && CFGetTypeID(subrole) == CFStringGetTypeID() && CFEqual(subrole, kAXStandardWindowSubrole);
                    if (subrole) CFRelease(subrole);
                    BOOL minimized = flag(w, kAXMinimizedAttribute);
                    // The Finder calls a minimised window a dialog. Its minimise button tells it from a real one.
                    CFTypeRef button = minimized && !standard ? copy_value(w, kAXMinimizeButtonAttribute) : NULL;
                    BOOL offered = standard || (minimized && button != NULL);
                    if (button) CFRelease(button);
                    if (!offered) continue;
                    char title[512] = "";
                    CFTypeRef t = copy_value(w, kAXTitleAttribute);
                    if (t && CFGetTypeID(t) == CFStringGetTypeID()) CFStringGetCString(t, title, sizeof title, kCFStringEncodingUTF8);
                    if (t) CFRelease(t);
                    clean(title);
                    int handle = listed_count;
                    listed[handle] = (AXUIElementRef)CFRetain(w);
                    owners[handle] = pid;
                    listed_count++;
                    // Windows of one app come front to back, so the order within one app keeps that.
                    unsigned long long place = rank ? rank.unsignedLongLongValue * 1000 + (unsigned long long)i : 18446744073709551615ull;
                    char line[1000];
                    int len = snprintf(line, sizeof line, "%d\t%d\t%d\t%llu\t%s\t%s\n", handle, pid, minimized ? 1 : 0, place, name, title);
                    if (len < 0) continue;
                    if (used + (uint64_t)len <= room) memcpy(out + used, line, (size_t)len);
                    used += (uint64_t)len;
                }
            }
            if (windows) CFRelease(windows);
            CFRelease(ax);
        }
    }
    return used;
}

static AXUIElementRef window_at(uint64_t handle, pid_t pid) {
    if (handle >= (uint64_t)listed_count || owners[handle] != pid) return NULL;
    return listed[handle];
}

// Un-minimises, raises it among its app's windows, makes the app frontmost and brings it forward, from another Space
// too. Each step may fail quietly. Answers 0 when its app has quit.
uint32_t orlok_window_raise(uint64_t handle, uint64_t pid) {
    NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)pid];
    if (!app || app.terminated) return 0;
    AXUIElementRef w = window_at(handle, (pid_t)pid);
    if (w) {
        if (flag(w, kAXMinimizedAttribute)) AXUIElementSetAttributeValue(w, kAXMinimizedAttribute, kCFBooleanFalse);
        AXUIElementPerformAction(w, kAXRaiseAction);
        AXUIElementRef ax = AXUIElementCreateApplication((pid_t)pid);
        if (ax) { AXUIElementSetAttributeValue(ax, kAXFrontmostAttribute, kCFBooleanTrue); CFRelease(ax); }
    }
    [app activateWithOptions:NSApplicationActivateIgnoringOtherApps];
    return 1;
}

uint32_t orlok_window_minimize(uint64_t handle) {
    if (handle >= (uint64_t)listed_count) return 0;
    AXUIElementRef w = listed[handle];
    // A window in full screen cannot be minimised.
    if (flag(w, CFSTR("AXFullScreen"))) return 1;
    return AXUIElementSetAttributeValue(w, kAXMinimizedAttribute, kCFBooleanTrue) == kAXErrorSuccess;
}

uint32_t orlok_window_close(uint64_t handle) {
    if (handle >= (uint64_t)listed_count) return 0;
    CFTypeRef button = copy_value(listed[handle], kAXCloseButtonAttribute);
    if (!button) return 0;
    AXError e = AXUIElementPerformAction((AXUIElementRef)button, kAXPressAction);
    CFRelease(button);
    return e == kAXErrorSuccess;
}

// Hides the app, and asks Accessibility when it will not hide.
uint32_t orlok_app_hide(uint64_t pid) {
    NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:(pid_t)pid];
    if (!app || app.terminated) return 0;
    if ([app hide]) return 1;
    AXUIElementRef ax = AXUIElementCreateApplication((pid_t)pid);
    if (!ax) return 0;
    AXError e = AXUIElementSetAttributeValue(ax, kAXHiddenAttribute, kCFBooleanTrue);
    CFRelease(ax);
    return e == kAXErrorSuccess;
}

// The system asks the person for Accessibility, and opens its page in System Settings.
void orlok_windows_allow(void) {
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{ (__bridge NSString *)kAXTrustedCheckOptionPrompt : @YES });
}

// The modifier keys held now: 1 Shift, 2 Control, 4 Option, 8 Command.
uint32_t orlok_mods_held(void) {
    NSEventModifierFlags f = NSEvent.modifierFlags;
    uint32_t held = 0;
    if (f & NSEventModifierFlagShift) held |= 1;
    if (f & NSEventModifierFlagControl) held |= 2;
    if (f & NSEventModifierFlagOption) held |= 4;
    if (f & NSEventModifierFlagCommand) held |= 8;
    return held;
}

// ---- Moving the window in front ----
// As Tinycast's WindowPlacementEngine applies a frame: by Accessibility, in points from the top left of the main
// display, which is how Accessibility counts. The window lives until the next look.

static AXUIElementRef front_ref;
static uint64_t front_key;

uint32_t orlok_window_moves_able(void) { return 1; }

static BOOL frame_of(AXUIElementRef w, CGRect *r) {
    CFTypeRef p = copy_value(w, kAXPositionAttribute), s = copy_value(w, kAXSizeAttribute);
    BOOL ok = p && s && AXValueGetValue((AXValueRef)p, kAXValueTypeCGPoint, &r->origin) && AXValueGetValue((AXValueRef)s, kAXValueTypeCGSize, &r->size);
    if (p) CFRelease(p);
    if (s) CFRelease(s);
    return ok;
}

// The window in front, then each display with the part the menu bar and the Dock leave free, as Linux answers.
// 1 << 62 while Orlok may not use Accessibility.
uint64_t orlok_front_window(uint8_t *out, uint64_t room) {
    if (!AXIsProcessTrusted()) return 1ull << 62;
    @autoreleasepool {
        NSRunningApplication *app = NSWorkspace.sharedWorkspace.frontmostApplication;
        if (!app || app.processIdentifier == getpid()) return 0;
        AXUIElementRef owner = AXUIElementCreateApplication(app.processIdentifier);
        AXUIElementRef w = (AXUIElementRef)copy_value(owner, kAXFocusedWindowAttribute);
        if (!w) w = (AXUIElementRef)copy_value(owner, kAXMainWindowAttribute);
        CFRelease(owner);
        CGRect f;
        if (!w || !frame_of(w, &f)) { if (w) CFRelease(w); return 0; }
        if (front_ref) CFRelease(front_ref);
        front_ref = w;
        // The same window answers the same number from one press to the next, so that Restore and the cycles find it:
        // the process in the high half, Accessibility's hash of the window in the low.
        pid_t owner_pid = 0;
        AXUIElementGetPid(w, &owner_pid);
        front_key = ((uint64_t)(uint32_t)owner_pid << 32) | (uint64_t)(uint32_t)CFHash(w);
        if (front_key == 0) front_key = 1;
        NSMutableString *text = [NSMutableString stringWithFormat:@"%llu\t%.0f\t%.0f\t%.0f\t%.0f\t%d\n", front_key, f.origin.x, f.origin.y, f.size.width, f.size.height, flag(w, CFSTR("AXFullScreen")) ? 1 : 0];
        NSArray<NSScreen *> *screens = NSScreen.screens;
        CGFloat top = screens.count ? NSMaxY(screens[0].frame) : 0;
        for (NSScreen *s in screens) {
            NSRect a = s.frame, v = s.visibleFrame;
            unsigned id = [s.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
            [text appendFormat:@"%u\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\n", id ? id : 1, a.origin.x, top - NSMaxY(a), a.size.width, a.size.height, v.origin.x, top - NSMaxY(v), v.size.width, v.size.height];
        }
        const char *bytes = text.UTF8String;
        size_t n = strlen(bytes);
        if (n <= room) memcpy(out, bytes, n);
        return n;
    }
}

// Size, then place, then size again: a window keeps a size that will not fit where it is until it has moved.
uint32_t orlok_window_place(uint64_t handle, int64_t x, int64_t y, int64_t w, int64_t h) {
    if (!front_ref || handle != front_key || w <= 0 || h <= 0) return 0;
    pid_t pid = 0;
    AXUIElementGetPid(front_ref, &pid);
    AXUIElementRef owner = AXUIElementCreateApplication(pid);
    // An app that helps a screen reader animates every change, and lands somewhere between.
    CFTypeRef helping = copy_value(owner, CFSTR("AXEnhancedUserInterface"));
    BOOL was = helping && CFGetTypeID(helping) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)helping);
    if (helping) CFRelease(helping);
    if (was) AXUIElementSetAttributeValue(owner, CFSTR("AXEnhancedUserInterface"), kCFBooleanFalse);
    CGSize size = CGSizeMake((CGFloat)w, (CGFloat)h);
    CGPoint place = CGPointMake((CGFloat)x, (CGFloat)y);
    AXValueRef sv = AXValueCreate(kAXValueTypeCGSize, &size), pv = AXValueCreate(kAXValueTypeCGPoint, &place);
    AXUIElementSetAttributeValue(front_ref, kAXSizeAttribute, sv);
    AXError moved = AXUIElementSetAttributeValue(front_ref, kAXPositionAttribute, pv);
    AXUIElementSetAttributeValue(front_ref, kAXSizeAttribute, sv);
    CFRelease(sv);
    CFRelease(pv);
    if (was) AXUIElementSetAttributeValue(owner, CFSTR("AXEnhancedUserInterface"), kCFBooleanTrue);
    CFRelease(owner);
    return moved == kAXErrorSuccess;
}

uint32_t orlok_window_full_able(void) { return 1; }

// As Tinycast's WindowMover does: AXFullScreen, or its green button where that cannot be set. Waits up to two seconds
// for the state, polling every 0.1 s, and then for the animation, which the state does not wait for.
uint32_t orlok_window_fullscreen(uint64_t handle, uint32_t on) {
    if (!front_ref || handle != front_key) return 0;
    if (flag(front_ref, CFSTR("AXFullScreen")) == (on != 0)) return 1;
    Boolean settable = false;
    AXUIElementIsAttributeSettable(front_ref, CFSTR("AXFullScreen"), &settable);
    AXError asked = kAXErrorFailure;
    if (settable) asked = AXUIElementSetAttributeValue(front_ref, CFSTR("AXFullScreen"), on ? kCFBooleanTrue : kCFBooleanFalse);
    if (asked != kAXErrorSuccess) {
        AXUIElementRef button = (AXUIElementRef)copy_value(front_ref, kAXFullScreenButtonAttribute);
        if (!button) return 0;
        asked = AXUIElementPerformAction(button, kAXPressAction);
        CFRelease(button);
        if (asked != kAXErrorSuccess) return 0;
    }
    AXUIElementSetMessagingTimeout(front_ref, 0.5f);
    BOOL done = NO;
    for (int i = 0; i < 20 && !done; i++) { usleep(100000); done = flag(front_ref, CFSTR("AXFullScreen")) == (on != 0); }
    AXUIElementSetMessagingTimeout(front_ref, 0);
    if (done) usleep(750000);
    return done;
}

// Any window of the last list, as the measuring tool in spikes/ moves them: size, place, size again.
uint32_t orlok_window_place_listed(uint64_t handle, uint64_t pid, int64_t x, int64_t y, int64_t w, int64_t h) {
    AXUIElementRef win = window_at(handle, (pid_t)pid);
    if (!win || w <= 0 || h <= 0) return 0;
    CGSize size = CGSizeMake((CGFloat)w, (CGFloat)h);
    CGPoint place = CGPointMake((CGFloat)x, (CGFloat)y);
    AXValueRef sv = AXValueCreate(kAXValueTypeCGSize, &size), pv = AXValueCreate(kAXValueTypeCGPoint, &place);
    AXUIElementSetAttributeValue(win, kAXSizeAttribute, sv);
    AXError moved = AXUIElementSetAttributeValue(win, kAXPositionAttribute, pv);
    AXUIElementSetAttributeValue(win, kAXSizeAttribute, sv);
    CFRelease(sv);
    CFRelease(pv);
    return moved == kAXErrorSuccess;
}

// Tiling (#65) comes to this system in a later pull request: nothing is reported or watched yet.
uint64_t orlok_tiling_report(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }
uint32_t orlok_tiling_watch(uint32_t on) { (void)on; return 0; }
uint32_t orlok_tiling_border(int64_t x, int64_t y, int64_t w, int64_t h, uint32_t width, uint32_t rgb) { (void)x; (void)y; (void)w; (void)h; (void)width; (void)rgb; return 0; }
