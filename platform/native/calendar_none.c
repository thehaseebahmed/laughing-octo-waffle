// macOS and Windows: no system calendar is read here yet. Windows takes an .ics address instead, which the app fetches.
#include <stdint.h>

uint32_t orlok_calendar_able(void) { return 0; }
uint32_t orlok_calendar_begin(const uint8_t *from, uint64_t from_len, const uint8_t *to, uint64_t to_len) { (void)from; (void)from_len; (void)to; (void)to_len; return 0; }
uint64_t orlok_calendar_read(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }
