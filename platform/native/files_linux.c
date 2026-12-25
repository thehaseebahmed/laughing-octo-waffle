// Linux: other programs do these, and Blood starts them.
#include <stdint.h>

uint32_t orlok_show_file(const uint8_t *path, uint64_t len) { (void)path; (void)len; return 0; }
uint32_t orlok_trash_file(const uint8_t *path, uint64_t len) { (void)path; (void)len; return 0; }
