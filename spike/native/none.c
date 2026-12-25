// On macOS and Windows, Blood's ui does all of this.
#include <stdint.h>

int32_t spike_hotkey_open(uint32_t keysym, uint32_t mods) { (void)keysym; (void)mods; return -1; }
uint32_t spike_hotkey_take(void) { return 0; }
uint32_t spike_frameless(void) { return 0; }
