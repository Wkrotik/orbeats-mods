// Between songs.cpp and mod.c.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
bool songs_want_tab(void);  // The player's choice. Known once the mod has started.
void songs_early(void (*log)(const char *line));
void songs_loaded(void *model, unsigned works);
bool songs_changed(void);
bool songs_has(const char *level);  // Whether the game shows it.
bool songs_in_tab(void);
void songs_remove(void);
void *extra_characteristic(const char *name);  // "Lawless" or "Lightshow", which only SongCore has. NULL when it could not be made.
#ifdef __cplusplus
}
#endif
