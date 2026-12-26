// Linux: no common way to read another app's menus exists, so the command is not offered.
#include <stdint.h>

uint32_t orlok_menus_able(void) { return 0; }
uint32_t orlok_menu_bar(uint64_t target) { (void)target; return 0; }
uint32_t orlok_menus_allowed(void) { return 1; }
void orlok_menus_allow(void) {}
uint64_t orlok_menu_read(uint64_t target, uint8_t *out, uint64_t room) { (void)target; (void)out; (void)room; return 0; }
uint32_t orlok_menu_press(uint64_t target, const uint8_t *path, uint64_t path_len, uint64_t command) {
    (void)target; (void)path; (void)path_len; (void)command;
    return 0;
}
