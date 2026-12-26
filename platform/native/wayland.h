// What the parts made for X11 ask before they start, and hand over to on Wayland.
#pragma once
#include <stdint.h>

// Whether this is a Wayland desktop. An X server may be there too, for old programs, but it reaches only those.
bool orlok_on_wayland(void);
uint64_t orlok_wayland_front(void);
uint32_t orlok_wayland_can_paste(uint64_t target);
void orlok_wayland_bring(uint64_t target);
uint32_t orlok_wayland_press_paste(uint64_t target);
uint64_t orlok_wayland_app_name(uint64_t target, uint8_t *out, uint64_t room);
uint32_t orlok_wayland_watch_copies(uint32_t start);
uint32_t orlok_wayland_lists_windows(void);
uint64_t orlok_wayland_windows(uint8_t *out, uint64_t room);
uint32_t orlok_wayland_window_do(uint64_t number, uint32_t what);
// Asks the desktop for a shortcut. Its answer comes later, see shortcut_portal.c.
void orlok_ask_desktop(uint32_t keysym, uint32_t mods);

// Whether an app with this name, in small letters, is a terminal. Control V means something else there.
bool orlok_is_terminal(const char *name);
