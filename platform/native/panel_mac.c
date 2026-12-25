// macOS: Blood's ui already gives a frameless, see-through panel.
#include <stdint.h>

uint32_t waffle_prepare_panel(void) { return 0; }

// Showing the panel already gives it the keyboard here.
uint32_t waffle_focus_panel(void) { return 1; }
