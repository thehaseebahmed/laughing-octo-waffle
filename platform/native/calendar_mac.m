// macOS: the calendars of the Calendar app, from EventKit, which also has those of the accounts added in System
// Settings. macOS asks the person once whether Orlok may read them. EventKit works out every time a repeating event
// happens, so each occurrence is handed back as an event of its own, as iCalendar text after a line that names its
// calendar, which `core.system_calendars` reads.
#import <EventKit/EventKit.h>
#include <stdatomic.h>
#include <stdint.h>

// The address that stands for the person among a meeting's guests, since EventKit says "you" and not who that is.
#define ME "self@orlok.invalid"

static dispatch_queue_t queue;
static EKEventStore *store;
static atomic_bool reading;
static NSData *done;

static NSDateFormatter *formatter(NSString *format, NSTimeZone *zone) {
    NSDateFormatter *f = [[NSDateFormatter alloc] init];
    f.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    f.timeZone = zone;
    f.dateFormat = format;
    return f;
}

// Text as iCalendar writes it: backslashes, commas, semicolons and line breaks escaped.
static NSString *escaped(NSString *s) {
    NSMutableString *out = [NSMutableString stringWithCapacity:s.length];
    for (NSUInteger i = 0; i < s.length; i++) {
        unichar c = [s characterAtIndex:i];
        if (c == '\\') [out appendString:@"\\\\"];
        else if (c == ';') [out appendString:@"\\;"];
        else if (c == ',') [out appendString:@"\\,"];
        else if (c == '\n') [out appendString:@"\\n"];
        else if (c != '\r') [out appendFormat:@"%C", c];
    }
    return out;
}

// A name on a line of its own, with nothing that would break the line apart.
static NSString *one_line(NSString *s) {
    return [[s stringByReplacingOccurrencesOfString:@"\r" withString:@" "] stringByReplacingOccurrencesOfString:@"\n" withString:@" "];
}

static void finish(NSString *text) {
    @synchronized([NSObject class]) { done = [text dataUsingEncoding:NSUTF8StringEncoding]; }
    atomic_store(&reading, false);
}

static void read_events(NSDate *from, NSDate *to) {
    NSDateFormatter *utc = formatter(@"yyyyMMdd'T'HHmmss'Z'", [NSTimeZone timeZoneWithName:@"UTC"]);
    NSDateFormatter *day = formatter(@"yyyyMMdd", [NSTimeZone localTimeZone]);
    NSArray<EKEvent *> *events = [store eventsMatchingPredicate:[store predicateForEventsWithStartDate:from endDate:to calendars:nil]];
    NSMutableArray<NSString *> *order = [NSMutableArray array];
    NSMutableDictionary<NSString *, NSMutableString *> *calendars = [NSMutableDictionary dictionary];
    for (EKEvent *e in events) {
        if (!e.startDate || !e.endDate) continue;
        NSString *key = e.calendar.calendarIdentifier ?: @"";
        NSMutableString *text = calendars[key];
        if (!text) {
            text = [NSMutableString stringWithFormat:@"X-ORLOK-CALENDAR:%@\r\nX-ORLOK-ME:%s\r\n", one_line(e.calendar.title ?: @"Calendar"), ME];
            calendars[key] = text;
            [order addObject:key];
        }
        [text appendFormat:@"BEGIN:VEVENT\r\nUID:%@\r\nSUMMARY:%@\r\n", escaped(e.eventIdentifier ?: @""), escaped(e.title ?: @"")];
        if (e.allDay) {
            // An all-day event ends at the last second of its last day; iCalendar names the day after.
            [text appendFormat:@"DTSTART;VALUE=DATE:%@\r\nDTEND;VALUE=DATE:%@\r\n", [day stringFromDate:e.startDate], [day stringFromDate:[e.endDate dateByAddingTimeInterval:1]]];
        } else {
            [text appendFormat:@"DTSTART:%@\r\nDTEND:%@\r\n", [utc stringFromDate:e.startDate], [utc stringFromDate:e.endDate]];
        }
        if (e.URL.absoluteString.length) [text appendFormat:@"URL:%@\r\n", escaped(e.URL.absoluteString)];
        if (e.location.length) [text appendFormat:@"LOCATION:%@\r\n", escaped(e.location)];
        if (e.notes.length) [text appendFormat:@"DESCRIPTION:%@\r\n", escaped(e.notes)];
        if (e.status == EKEventStatusCanceled) [text appendString:@"STATUS:CANCELLED\r\n"];
        for (EKParticipant *guest in e.attendees) {
            if (guest.isCurrentUser && guest.participantStatus == EKParticipantStatusDeclined) [text appendString:@"ATTENDEE;PARTSTAT=DECLINED:mailto:" ME "\r\n"];
        }
        [text appendString:@"END:VEVENT\r\n"];
    }
    NSMutableString *all = [NSMutableString string];
    for (NSString *key in order) [all appendString:calendars[key]];
    finish(all);
}

static void allowed(BOOL yes, NSDate *from, NSDate *to) {
    if (!yes) { finish(@"X-ORLOK-DENIED\r\n"); return; }
    dispatch_async(queue, ^{
        // A store made before access was given sees no calendars.
        store = [[EKEventStore alloc] init];
        read_events(from, to);
    });
}

uint32_t orlok_calendar_able(void) { return 1; }

// Starts reading the events between two UTC times like 20261226T000000Z. The first time, macOS asks the person.
uint32_t orlok_calendar_begin(const uint8_t *from, uint64_t from_len, const uint8_t *to, uint64_t to_len) {
    if (atomic_exchange(&reading, true)) return 1;
    @autoreleasepool {
        NSDateFormatter *utc = formatter(@"yyyyMMdd'T'HHmmss'Z'", [NSTimeZone timeZoneWithName:@"UTC"]);
        NSDate *start = [utc dateFromString:[[NSString alloc] initWithBytes:from length:from_len encoding:NSUTF8StringEncoding]];
        NSDate *end = [utc dateFromString:[[NSString alloc] initWithBytes:to length:to_len encoding:NSUTF8StringEncoding]];
        if (!start || !end) { finish(@""); return 1; }
        if (!queue) queue = dispatch_queue_create("orlok.calendar", DISPATCH_QUEUE_SERIAL);
        dispatch_async(queue, ^{
            EKEventStore *asker = [[EKEventStore alloc] init];
            EKAuthorizationStatus status = [EKEventStore authorizationStatusForEntityType:EKEntityTypeEvent];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            if (@available(macOS 14.0, *)) {
                if (status == EKAuthorizationStatusFullAccess) allowed(YES, start, end);
                else if (status == EKAuthorizationStatusNotDetermined) [asker requestFullAccessToEventsWithCompletion:^(BOOL granted, NSError *error) { (void)error; (void)asker; allowed(granted, start, end); }];
                else allowed(NO, start, end);
            } else {
                if (status == EKAuthorizationStatusAuthorized) allowed(YES, start, end);
                else if (status == EKAuthorizationStatusNotDetermined) [asker requestAccessToEntityType:EKEntityTypeEvent completion:^(BOOL granted, NSError *error) { (void)error; (void)asker; allowed(granted, start, end); }];
                else allowed(NO, start, end);
            }
#pragma clang diagnostic pop
        });
    }
    return 1;
}

// The last events read, as `core.system_calendars` reads them. Answers how many bytes, and writes them only when they
// all fit; 1 << 63 while they are still being read.
uint64_t orlok_calendar_read(uint8_t *out, uint64_t room) {
    if (atomic_load(&reading)) return 1ull << 63;
    NSData *text;
    @synchronized([NSObject class]) { text = done; }
    uint64_t used = text.length;
    if (used && used <= room) memcpy(out, text.bytes, used);
    return used;
}
