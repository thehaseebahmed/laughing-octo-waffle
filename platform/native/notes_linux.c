// Linux: the desktop's notification service is asked over D-Bus from Blood, in platform/notes.blood. These two are
// here so that the same names link on every system.
#include <stddef.h>
#include <stdint.h>

void orlok_notes_ask(void) {}

uint32_t orlok_notes_show(const uint8_t *title, size_t title_len, const uint8_t *subtitle, size_t subtitle_len,
                          const uint8_t *body, size_t body_len, const uint8_t *key, size_t key_len) {
    (void)title; (void)title_len; (void)subtitle; (void)subtitle_len; (void)body; (void)body_len; (void)key; (void)key_len;
    return 0;
}
