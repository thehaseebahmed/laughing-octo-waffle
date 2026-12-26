// Linux: other programs do these, and Blood starts them.
#include <stdint.h>

uint32_t orlok_show_file(const uint8_t *path, uint64_t len) { (void)path; (void)len; return 0; }
uint32_t orlok_trash_file(const uint8_t *path, uint64_t len) { (void)path; (void)len; return 0; }

// Linux has no window of its own for this: the launcher asks zenity or kdialog.
uint64_t orlok_choose_file(uint32_t save, const uint8_t *name, uint64_t name_len, uint8_t *out, uint64_t room) {
    (void)save; (void)name; (void)name_len; (void)out; (void)room;
    return (uint64_t)1 << 32;
}
