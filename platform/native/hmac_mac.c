// HMAC-SHA256 from CommonCrypto.
#include <CommonCrypto/CommonHMAC.h>
#include <stddef.h>
#include <stdint.h>

uint32_t orlok_hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *msg, size_t msg_len, uint8_t *out, size_t out_len) {
    if (out_len < CC_SHA256_DIGEST_LENGTH || key_len == 0) return 0;
    CCHmac(kCCHmacAlgSHA256, key, key_len, msg, msg_len, out);
    return CC_SHA256_DIGEST_LENGTH;
}
