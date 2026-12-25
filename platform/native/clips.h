// What the clipboard watchers of all three systems share.
#pragma once
#include <stddef.h>
#include <stdint.h>

// How long a text may be, in bytes, as core.CLIP_MOST has it.
enum { CLIP_MOST = 262144 };

// Hands a copied text to the launcher, with the name of the app it was copied in, and wakes it.
void orlok_clip_push(const char *app, const char *text, size_t length);
