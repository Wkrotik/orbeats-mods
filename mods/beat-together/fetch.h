// A song of the room that is not here: Song Downloader gets it from BeatSaver, as MultiplayerCore does it on PC and Quest (src/Objects/MpLevelDownloader.cpp, MpEntitlementChecker.cpp
// and MpLevelLoader.cpp of EnderdracheLP/MultiplayerCore.Quest ead38e4, MIT, LICENSE.upstream). Without that mod, the player only watches such a song.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

ORB_SWITCH(fetching, "Get missing songs from BeatSaver", true)
enum { PATIENCE = 20000 };  // Milliseconds after the countdown. The servers throw out whoever is not ready after 30 seconds.
static const struct orb_maps *g_maps;
static char g_fetch[HASH + 1];  // The song that is on its way for this room.

// The ID that this PS4 has for a song of the others. Every other ID stays as it is.
static const char *here(const char *level) {
    char hash[HASH + 1];
    const struct own_song *s = hash_of_id(hash, level) ? song_of(NULL, hash) : NULL;
    return s ? s->level : level;
}
// Whether it can be here soon. Whoever picked the song has said which difficulties need a mod: those are only watched, also when the song is here.
static bool can_fetch(const char *level, const struct chart *which) {
    char hash[HASH + 1];
    struct orb_map map;
    if (!g_maps || !g_maps->ready() || !orb_on(&fetching) || !songs_on() || !hash_of_id(hash, level)) return false;
    const struct other *o = other_of(level);
    if (o && which && which->difficulty >= 0 && which->difficulty < 8 && o->song.needs_mods >> which->difficulty & 1 && !strcmp(o->song.mode, which->mode)) return false;
    return !g_maps->map(hash, &map) || (map.step == ORB_MAP_FAILED ? map.again : map.step != ORB_MAP_READY);
}
static bool fetch(const char *level, const struct chart *which) {
    char hash[HASH + 1];
    if (!can_fetch(level, which) || !hash_of_id(hash, level) || !g_maps->want(hash)) return false;
    if (strcmp(g_fetch, hash)) strcpy(g_fetch, hash), bs_log("the room's song comes from BeatSaver: %s", hash);
    return true;
}
// After songs were added while the game runs, by whatever mod. The game has made its list anew, without the stand-ins.
static void find_new_songs(void) {
    if (!songs_came()) return;
    g_songs = -1, find_songs();
    for (int i = 0; i < OTHERS; i++) if (g_other[i].level) g_other[i].listed = false, list_song(&g_other[i], true);
    const char *level = here(g_room.level);
    if (level != g_room.level) snprintf(g_room.level, sizeof(g_room.level), "%s", level);
}
