// New songs while the game runs: what SongCore and Song Downloader offer to other mods. Everything here is for the game's thread and returns at once.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <orbis/libkernel.h>
#include <stdbool.h>
#include <string.h>

// ---- SongCore: shows the songs that were installed since the game has started. refresh() loads the game's list of songs again, so not in the middle of a song.
#define ORB_LIVE_SYMBOL "orbeats_live_songs_v1"
#define ORB_LIVE_MARK "orbeats-live-1"
struct orb_live {
    char mark[16];
    bool (*refresh)(void);
    bool (*has)(const char *level);  // Whether the game shows the song with this ID.
    unsigned (*times)(void);         // How often songs were added while the game runs.
    unsigned (*works)(void);         // The mods for maps that run, as bits: 1 Noodle Extensions, 2 Mapping Extensions, 4 Chroma.
};

// Which of the mods in works() a map means. Maps write "Mapping Extensions", "MappingExtensions-Precision Placement" and so on. 0: none of them.
static inline unsigned orb_map_mod(const char *need) {
    static const char *const names[] = { "noodleextensions", "mappingextensions", "chroma" };
    for (unsigned i = 0; i < 3; i++) {
        const char *want = names[i];
        for (const char *at = need; *at && *want; at++) {
            const char c = *at >= 'A' && *at <= 'Z' ? (char)(*at + 32) : *at;
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) continue;
            if (c != *want) break;
            want++;
        }
        if (!*want) return 1u << i;
    }
    return 0;
}

// ---- Song Downloader: gets maps from BeatSaver.
#define ORB_MAPS_SYMBOL "orbeats_maps_v1"
#define ORB_MAPS_MARK "orbeats-maps-1"
enum orb_map_step { ORB_MAP_NONE, ORB_MAP_WAITING, ORB_MAP_LOADING, ORB_MAP_CONVERTING, ORB_MAP_ADDING, ORB_MAP_READY, ORB_MAP_FAILED };
struct orb_map {
    enum orb_map_step step;
    int percent;      // While it loads. -1 when that is not known.
    bool again;       // It failed, and could work at another time.
    char level[38];   // Its ID in the game, when it is ready.
    char title[128];  // Empty until BeatSaver has answered.
    char why[200];    // It failed: a sentence for the player.
};
struct orb_maps {
    char mark[16];
    bool (*ready)(void);             // Whether it works in this game at all.
    bool (*want)(const char *hash);  // 40 hexadecimal digits. False when it can't work now: map() may say why.
    bool (*map)(const char *hash, struct orb_map *out);  // False when nobody has asked for it.
};

// What another mod offers, or NULL. GoldHEN loads all mods before the first one starts, so look once.
static inline const void *orb_from_other(const char *symbol, const char *mark) {
    for (int h = 0; h < 1024; h++) {
        void *found = NULL;
        if (sceKernelDlsym(h, symbol, &found) == 0 && found && !memcmp(found, mark, strlen(mark) + 1)) return found;
    }
    return NULL;
}
// On the game's thread: whether songs were added since the last question.
static inline bool songs_came(void) {
    static const struct orb_live *live;
    static bool looked;
    static unsigned seen;
    if (!looked) live = (const struct orb_live *)orb_from_other(ORB_LIVE_SYMBOL, ORB_LIVE_MARK), looked = true;
    const unsigned now = live ? live->times() : 0;
    return now != seen ? seen = now, true : false;
}
