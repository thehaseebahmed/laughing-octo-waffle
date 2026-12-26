// The actions that no program on a Mac does: locking, the keys that music players listen to, the microphone, disks,
// hiding apps and Bluetooth.
#import <AppKit/AppKit.h>
#import <CoreAudio/CoreAudio.h>
#include <dlfcn.h>
#include <unistd.h>

static uint32_t media_key(int key) {
    if (!AXIsProcessTrusted()) return 0;
    for (int state = 0xA; state <= 0xB; state++) {
        NSEvent *press = [NSEvent otherEventWithType:NSEventTypeSystemDefined location:NSZeroPoint modifierFlags:0 timestamp:0
                                        windowNumber:0 context:nil subtype:8 data1:(key << 16) | (state << 8) data2:-1];
        CGEventPost(kCGHIDEventTap, press.CGEvent);
    }
    return 1;
}

// Every disk that can be ejected and is no part of this Mac, as Tinycast picks them. 65536 more than how many went.
static uint32_t eject_disks(void) {
    NSArray<NSURLResourceKey> *keys = @[ NSURLVolumeIsEjectableKey, NSURLVolumeIsInternalKey, NSURLVolumeIsLocalKey, NSURLVolumeIsRootFileSystemKey, NSURLVolumeIsRemovableKey ];
    NSArray<NSURL *> *all = [NSFileManager.defaultManager mountedVolumeURLsIncludingResourceValuesForKeys:keys options:NSVolumeEnumerationSkipHiddenVolumes] ?: @[];
    uint32_t ejected = 0, tried = 0;
    for (NSURL *volume in all) {
        NSDictionary<NSURLResourceKey, id> *is = [volume resourceValuesForKeys:keys error:nil];
        if (!is || [is[NSURLVolumeIsLocalKey] isEqual:@NO] || [is[NSURLVolumeIsInternalKey] isEqual:@YES] || [is[NSURLVolumeIsRootFileSystemKey] isEqual:@YES]) continue;
        if (![is[NSURLVolumeIsEjectableKey] boolValue] && ![is[NSURLVolumeIsRemovableKey] boolValue]) continue;
        tried++;
        if ([NSWorkspace.sharedWorkspace unmountAndEjectDeviceAtURL:volume error:nil]) ejected++;
    }
    return tried > 0 && ejected == 0 ? 0 : 65536 + ejected;
}

// Hides every app that has a window but the one in front, which the launcher gave the keyboard back to.
static uint32_t hide_others(void) {
    NSRunningApplication *front = NSWorkspace.sharedWorkspace.frontmostApplication;
    pid_t own = NSProcessInfo.processInfo.processIdentifier;
    for (NSRunningApplication *app in NSWorkspace.sharedWorkspace.runningApplications) {
        if (app.activationPolicy == NSApplicationActivationPolicyRegular && app.processIdentifier != own && app.processIdentifier != front.processIdentifier) [app hide];
    }
    return 1;
}

static uint32_t unhide_all(void) {
    uint32_t shown = 0;
    for (NSRunningApplication *app in NSWorkspace.sharedWorkspace.runningApplications) {
        if (app.hidden && [app unhide]) shown++;
    }
    return 65536 + shown;
}

// Apple has no public call for Bluetooth's power. Its own framework's is looked up, so a Mac without it says so.
static uint32_t bluetooth(void) {
    void *handle = dlopen("/System/Library/Frameworks/IOBluetooth.framework/IOBluetooth", RTLD_NOW);
    if (!handle) return 0;
    int (*available)(void) = (int (*)(void))dlsym(handle, "IOBluetoothPreferencesAvailable");
    int (*get)(void) = (int (*)(void))dlsym(handle, "IOBluetoothPreferenceGetControllerPowerState");
    void (*set)(int) = (void (*)(int))dlsym(handle, "IOBluetoothPreferenceSetControllerPowerState");
    uint32_t answer = 0;
    if (available && get && set && available()) {
        int wanted = get() == 0 ? 1 : 0;
        set(wanted);
        for (int i = 0; i < 20 && answer == 0; i++) {
            usleep(100000);
            if (get() == wanted) answer = wanted ? 2 : 3;
        }
    }
    dlclose(handle);
    return answer;
}

// One question for Core Audio, as core.MicAsk.number has them. The status goes in the high half, the value in the low.
uint64_t orlok_mic(uint32_t op, uint32_t device, uint32_t value) {
    AudioObjectPropertyAddress mute = { kAudioDevicePropertyMute, kAudioDevicePropertyScopeInput, kAudioObjectPropertyElementMain };
    OSStatus status = noErr;
    UInt32 got = 0;
    switch (op) {
        case 1: {
            AudioObjectPropertyAddress input = { kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
            AudioDeviceID id = kAudioObjectUnknown;
            UInt32 size = sizeof id;
            status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &input, 0, NULL, &size, &id);
            got = id;
            break;
        }
        case 2: got = AudioObjectHasProperty(device, &mute) ? 1 : 0; break;
        case 3: {
            Boolean settable = false;
            status = AudioObjectIsPropertySettable(device, &mute, &settable);
            got = settable ? 1 : 0;
            break;
        }
        case 4: {
            UInt32 size = sizeof got;
            status = AudioObjectGetPropertyData(device, &mute, 0, NULL, &size, &got);
            break;
        }
        case 5: {
            UInt32 muted = value;
            status = AudioObjectSetPropertyData(device, &mute, 0, NULL, sizeof muted, &muted);
            break;
        }
        default: status = 1;
    }
    return ((uint64_t)(uint32_t)status << 32) | got;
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
            case 20: return eject_disks();
            case 22: return hide_others();
            case 23: return unhide_all();
            case 26: return bluetooth();
            default: return 0;
        }
    }
}
