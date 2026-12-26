// Windows and Linux: no dictionary of the system that Orlok reads. WordNet, which comes with Orlok, answers there instead.
#include <stdint.h>

uint64_t orlok_define(const uint8_t *term, uint64_t term_len, uint8_t *out, uint64_t room) {
    (void)term; (void)term_len; (void)out; (void)room;
    return 0;
}

uint32_t orlok_dictionary_able(void) { return 0; }
