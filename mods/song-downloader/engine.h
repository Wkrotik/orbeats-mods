// Downloads and converts maps on a thread of its own, beside the game. Between mod.c and engine.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { MAP_HASH = 40, MOST_MAPS = 32 };
enum step { STEP_NONE, STEP_WAITING, STEP_LOOKING, STEP_LOADING, STEP_CONVERTING, STEP_SAVED, STEP_FAILED };
struct map_state {
    enum step step;
    int percent;      // While it loads. -1 when the server doesn't say how large it is.
    bool again;       // It failed, and may work later.
    char level[38];   // The ID of the song on this PS4, from STEP_SAVED on.
    char title[128];  // As soon as BeatSaver has answered.
    char why[200];    // It failed.
};
// All of these can be called from the game's thread and return at once. hash: 40 hexadecimal digits, capital or small.
bool engine_start(void (*log)(const char *line));   // False when the PS4 has no memory for it.
bool engine_want(const char *hash, unsigned map_mods);  // The next one, unless it is done or on its way already. map_mods: the ones that run, as in struct map_mods.
bool engine_state(const char *hash, struct map_state *out);  // False when nobody has asked for it.
bool engine_nth(int i, struct map_state *out);       // Every place from 0 to MOST_MAPS - 1, also an empty one: STEP_NONE.
bool engine_saved(void);                              // Whether a song was saved since the last question.
#ifdef __cplusplus
}
#endif
