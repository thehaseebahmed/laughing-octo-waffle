// Where this Mac is and how it writes the time. See place.blood for the words this answers with.
#import <Foundation/Foundation.h>
#include <stdint.h>

uint64_t orlok_place(uint8_t *out, uint64_t room) {
    @autoreleasepool {
        [NSTimeZone resetSystemTimeZone];
        NSTimeZone *zone = NSTimeZone.localTimeZone;
        NSCalendar *calendar = NSCalendar.currentCalendar;
        // The switch for a 24-hour clock is in here too.
        NSString *hour = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:NSLocale.currentLocale];
        int whole_day = [hour rangeOfString:@"a"].location == NSNotFound;
        NSString *text = [NSString stringWithFormat:@"%@\t%ld\t%d\t%lu\t%lu\t%@", zone.name, (long)(zone.secondsFromGMT / 60), whole_day,
            (unsigned long)(calendar.firstWeekday - 1), (unsigned long)calendar.minimumDaysInFirstWeek, NSLocale.currentLocale.currencyCode ?: @""];
        NSData *data = [text dataUsingEncoding:NSUTF8StringEncoding];
        if (data.length <= room) memcpy(out, data.bytes, data.length);
        return data.length;
    }
}
