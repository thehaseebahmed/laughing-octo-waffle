// The dictionaries turned on in Dictionary.app, read as Tinycast's DictionaryService.swift reads them. The public
// DCSCopyTextDefinition gives one unbroken line, so the records' XHTML comes from the calls Dictionary.app itself
// uses. No header declares them, so they are found at run time: a macOS without one loses the layout, not the launch.
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>

typedef CFArrayRef (*ActiveDictionaries)(void);
typedef CFArrayRef (*CopyRecords)(CFTypeRef dictionary, CFStringRef term, const void *a, const void *b);
typedef CFStringRef (*CopyData)(CFTypeRef record, CFIndex version);

// The XHTML version of a record. The plain one is what the public call returns.
static const CFIndex XHTML = 0;

uint32_t orlok_dictionary_able(void) { return 1; }

// Groups of records, one per dictionary that knows the word, in Dictionary.app's own order, then the public call's
// plain text. core/dictionary_screen.blood names the bytes between them.
uint64_t orlok_define(const uint8_t *term, uint64_t term_len, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSString *word = [[NSString alloc] initWithBytes:term length:(NSUInteger)term_len encoding:NSUTF8StringEncoding];
        if (word.length == 0) return 0;
        NSMutableString *text = [NSMutableString string];
        ActiveDictionaries active = (ActiveDictionaries)dlsym(RTLD_DEFAULT, "DCSGetActiveDictionaries");
        CopyRecords records = (CopyRecords)dlsym(RTLD_DEFAULT, "DCSCopyRecordsForSearchString");
        CopyData data = (CopyData)dlsym(RTLD_DEFAULT, "DCSRecordCopyData");
        if (active && records && data) {
            CFArrayRef dictionaries = active();
            CFIndex count = dictionaries ? CFArrayGetCount(dictionaries) : 0;
            BOOL first_group = YES;
            for (CFIndex i = 0; i < count; i++) {
                CFArrayRef found = records(CFArrayGetValueAtIndex(dictionaries, i), (__bridge CFStringRef)word, NULL, NULL);
                if (!found) continue;
                if (!first_group) [text appendString:@"\x1e"];
                first_group = NO;
                CFIndex n = CFArrayGetCount(found);
                for (CFIndex j = 0; j < n; j++) {
                    CFStringRef page = data(CFArrayGetValueAtIndex(found, j), XHTML);
                    if (!page) continue;
                    if (j > 0) [text appendString:@"\x1f"];
                    [text appendString:(__bridge NSString *)page];
                    CFRelease(page);
                }
                CFRelease(found);
            }
        }
        [text appendString:@"\x1d"];
        CFStringRef plain = DCSCopyTextDefinition(NULL, (__bridge CFStringRef)word, CFRangeMake(0, (CFIndex)word.length));
        if (plain) {
            [text appendString:(__bridge NSString *)plain];
            CFRelease(plain);
        }
        const char *bytes = text.UTF8String;
        size_t n = strlen(bytes);
        if (n <= room) memcpy(out, bytes, n);
        return n;
    }
}
