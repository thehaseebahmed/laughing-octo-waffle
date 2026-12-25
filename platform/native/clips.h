// What the clipboard watchers of all three systems share.
#pragma once
#include <stddef.h>
#include <stdint.h>

// How long a text may be, in bytes, as core.CLIP_MOST has it.
enum { CLIP_MOST = 262144 };

// Hands a copied text to the launcher, with the name of the app it was copied in, and wakes it.
void orlok_clip_push(const char *app, const char *text, size_t length);

// Remembers a password that was copied, as a number and not as text, and wipes it from `text`. When the password manager
// closes, some desktops copy the text once more without its mark, and then it is not to be handed on either.
void orlok_clip_secret(char *text, size_t length);
