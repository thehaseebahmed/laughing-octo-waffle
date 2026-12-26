// macOS: a paired phone's notifications in Notification Center, through UserNotifications.
// It works only from inside Orlok.app, which has a bundle identifier. Run from anywhere else, it shows nothing.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdint.h>

static NSString *text_of(const uint8_t *p, size_t n) {
    NSString *s = [[NSString alloc] initWithBytes:p length:n encoding:NSUTF8StringEncoding];
    return s ? s : @"";
}

static UNUserNotificationCenter *center(void) {
    // The center raises an exception for a process that is not in a bundle.
    if (![[NSBundle mainBundle] bundleIdentifier]) return nil;
    return [UNUserNotificationCenter currentNotificationCenter];
}

void orlok_notes_ask(void) {
    UNUserNotificationCenter *c = center();
    if (!c) return;
    [c requestAuthorizationWithOptions:(UNAuthorizationOptionAlert | UNAuthorizationOptionSound)
                     completionHandler:^(BOOL granted, NSError *error) { (void)granted; (void)error; }];
}

uint32_t orlok_notes_show(const uint8_t *title, size_t title_len, const uint8_t *subtitle, size_t subtitle_len,
                          const uint8_t *body, size_t body_len, const uint8_t *key, size_t key_len) {
    UNUserNotificationCenter *c = center();
    if (!c) return 0;
    UNMutableNotificationContent *n = [[UNMutableNotificationContent alloc] init];
    n.title = text_of(title, title_len);
    n.subtitle = text_of(subtitle, subtitle_len);
    n.body = text_of(body, body_len);
    // The phone has already made its sound.
    NSString *name = key_len ? [@"phone." stringByAppendingString:text_of(key, key_len)] : [[NSUUID UUID] UUIDString];
    UNNotificationRequest *r = [UNNotificationRequest requestWithIdentifier:name content:n trigger:nil];
    [c addNotificationRequest:r withCompletionHandler:nil];
    return 1;
}
