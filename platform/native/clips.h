// What the clipboard watchers of all three systems share.
#pragma once
#include <stddef.h>
#include <stdint.h>

// How long a text may be, in bytes, as core.CLIP_MOST has it. A picture may be larger, up to PICTURE_MOST.
enum { CLIP_MOST = 262144, PICTURE_MOST = 33554432 };

// What a copy is: a text, a picture in a file of its own, as PNG or as BMP, or the paths of copied files.
enum { COPY_TEXT = 0, COPY_PNG = 1, COPY_BMP = 2, COPY_FILES = 3 };

// Hands a copied text to the launcher, with the name of the app it was copied in, and wakes it.
void orlok_clip_push(const char *app, const char *text, size_t length);

// Remembers a password that was copied, as a number and not as text, and wipes it from `text`. When the password manager
// closes, some desktops copy the text once more without its mark, and then it is not to be handed on either.
void orlok_clip_secret(char *text, size_t length);

// Writes a copied picture into the folder that orlok_clip_folder named, and hands its path to the launcher. On the
// watcher's thread, so that the window never waits for the disk.
void orlok_clip_push_picture(const char *app, const void *bytes, size_t length, int kind);

// Hands the paths of copied files to the launcher, one per line. Only the paths are kept, never what is in the files.
void orlok_clip_push_files(const char *app, const char *paths, size_t length);
