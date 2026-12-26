// macOS: API keys in the login keychain, as generic passwords of the service "Orlok", one account per provider.
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <stdint.h>
#include <string.h>

static NSMutableDictionary *item(const uint8_t *who, uint64_t length) {
    NSString *account = [[NSString alloc] initWithBytes:who length:length encoding:NSUTF8StringEncoding];
    if (!account) return nil;
    return [@{ (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword, (__bridge id)kSecAttrService: @"Orlok", (__bridge id)kSecAttrAccount: account } mutableCopy];
}

uint32_t orlok_secret_put(const uint8_t *who, uint64_t who_length, const uint8_t *secret, uint64_t length) {
    @autoreleasepool {
        NSMutableDictionary *query = item(who, who_length);
        if (!query || length == 0) return 0;
        NSData *data = [NSData dataWithBytes:secret length:length];
        OSStatus status = SecItemUpdate((__bridge CFDictionaryRef)query, (__bridge CFDictionaryRef)@{ (__bridge id)kSecValueData: data });
        if (status == errSecItemNotFound) {
            query[(__bridge id)kSecValueData] = data;
            query[(__bridge id)kSecAttrLabel] = @"Orlok: an API key for AI";
            status = SecItemAdd((__bridge CFDictionaryRef)query, NULL);
        }
        return status == errSecSuccess;
    }
}

uint64_t orlok_secret_get(const uint8_t *who, uint64_t who_length, uint8_t *out, uint64_t room) {
    @autoreleasepool {
        NSMutableDictionary *query = item(who, who_length);
        if (!query) return 0;
        query[(__bridge id)kSecReturnData] = @YES;
        query[(__bridge id)kSecMatchLimit] = (__bridge id)kSecMatchLimitOne;
        CFTypeRef found = NULL;
        if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &found) != errSecSuccess || !found) return 0;
        NSData *data = (__bridge_transfer NSData *)found;
        uint64_t length = data.length;
        if (length <= room) memcpy(out, data.bytes, length);
        return length;
    }
}

uint32_t orlok_secret_drop(const uint8_t *who, uint64_t who_length) {
    @autoreleasepool {
        NSMutableDictionary *query = item(who, who_length);
        if (!query) return 0;
        OSStatus status = SecItemDelete((__bridge CFDictionaryRef)query);
        return status == errSecSuccess || status == errSecItemNotFound;
    }
}
