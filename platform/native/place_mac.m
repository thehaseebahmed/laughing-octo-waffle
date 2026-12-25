// Where this Mac is and how it writes the time. See place.blood for the words this answers with.
#import <Foundation/Foundation.h>
#include <stdint.h>

// 1 for dark, 0 for light.
int32_t orlok_dark(void) {
    @autoreleasepool { return [[NSUserDefaults.standardUserDefaults stringForKey:@"AppleInterfaceStyle"] isEqualToString:@"Dark"]; }
}

uint64_t orlok_place(uint8_t *out, uint64_t room) {
    @autoreleasepool {
        [NSTimeZone resetSystemTimeZone];
        NSTimeZone *zone = NSTimeZone.localTimeZone;
        NSCalendar *calendar = NSCalendar.currentCalendar;
        // The switch for a 24-hour clock is in here too.
        NSString *hour = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:NSLocale.currentLocale];
        int whole_day = [hour rangeOfString:@"a"].location == NSNotFound;
        NSNumberFormatter *digits = [NSNumberFormatter new];
        digits.numberStyle = NSNumberFormatterDecimalStyle;
        unsigned long last = digits.groupingSize, others = digits.secondaryGroupingSize ?: last;
        NSString *text = [NSString stringWithFormat:@"%@\t%ld\t%d\t%lu\t%lu\t%@\t%@\t%@\t%lu\t%lu", zone.name, (long)(zone.secondsFromGMT / 60), whole_day,
            (unsigned long)(calendar.firstWeekday - 1), (unsigned long)calendar.minimumDaysInFirstWeek, NSLocale.currentLocale.currencyCode ?: @"",
            digits.decimalSeparator, last ? digits.groupingSeparator : @"", last, others];
        NSData *data = [text dataUsingEncoding:NSUTF8StringEncoding];
        if (data.length <= room) memcpy(out, data.bytes, data.length);
        return data.length;
    }
}
