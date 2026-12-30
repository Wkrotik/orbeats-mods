// A SongCore that has added `songs_added` songs since the game has started. Set module_symbol to live_symbol before the mod looks for it.
#pragma once
#include "orbeats_live.h"
static unsigned songs_added, songs_work;
static bool songs_refreshed(void) { return songs_added++, true; }
static bool songs_have(const char *level) { return level[0]; }
static unsigned songs_times(void) { return songs_added; }
static unsigned songs_works(void) { return songs_work; }
static struct orb_live songs_live = { ORB_LIVE_MARK, songs_refreshed, songs_have, songs_times, songs_works };
static void *live_symbol(int module, const char *name) { return module == 77 && !strcmp(name, ORB_LIVE_SYMBOL) ? &songs_live : NULL; }
