// Linux keeps API keys through secret-tool, which platform/secrets.blood runs, so these are never called there.
#include <stdint.h>

uint32_t orlok_secret_put(const uint8_t *who, uint64_t who_length, const uint8_t *secret, uint64_t length) { (void)who; (void)who_length; (void)secret; (void)length; return 0; }
uint64_t orlok_secret_get(const uint8_t *who, uint64_t who_length, uint8_t *out, uint64_t room) { (void)who; (void)who_length; (void)out; (void)room; return 0; }
uint32_t orlok_secret_drop(const uint8_t *who, uint64_t who_length) { (void)who; (void)who_length; return 0; }
