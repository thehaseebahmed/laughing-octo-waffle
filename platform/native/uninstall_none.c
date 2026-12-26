// Linux: an app is uninstalled by its package, so there is no Full Disk Access, no bundle and no uninstaller of its
// own to start from here. platform/uninstall.blood asks the package tools instead.
#include <stdint.h>

uint32_t orlok_full_disk_access(void) { return 0; }
uint64_t orlok_bundle_info(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) { (void)path; (void)n; (void)out; (void)room; return 0; }
uint64_t orlok_own_bundle(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }
uint64_t orlok_uninstaller(const uint8_t *place, uint64_t pn, const uint8_t *title, uint64_t tn, uint8_t *out, uint64_t room) { (void)place; (void)pn; (void)title; (void)tn; (void)out; (void)room; return 0; }
uint32_t orlok_start_uninstaller(const uint8_t *command, uint64_t n) { (void)command; (void)n; return 0; }
