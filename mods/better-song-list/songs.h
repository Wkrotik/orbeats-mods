// What BeatSaver and the map say about your songs, from the map-info.json that the app keeps next to each one. Read once, beside the game.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_songs.h"

enum { DIFFS = 5, SS = 0, BL = 1 };
struct song {
    char level[40];
    int64_t installed, uploaded;            // Seconds since 1970; 0: not known.
    float stars[2][DIFFS], least[2], most[2];  // Of ScoreSaber and BeatLeader, on the day it was installed. The first ones are of the Standard mode.
    bool known, needs, ranked[2], qualified[2];
};
static struct song g_song[MOST_SONGS];
static int g_songs;
static _Atomic bool g_songs_read;

static int64_t date_of(const char *s) {  // 2021-05-16T01:02:03.456Z
    int part[6] = { 0 };
    for (int i = 0; i < 6; i++) {
        char *end;
        part[i] = (int)strtol(s, &end, 10);
        if (end == s || part[i] < 0) return 0;
        s = *end ? end + 1 : end;
    }
    const int y = part[0] - (part[1] <= 2), era = y / 400, of_era = y - era * 400, day = (153 * (part[1] + (part[1] > 2 ? -3 : 9)) + 2) / 5 + part[2] - 1;
    if (part[0] < 1970 || part[0] > 9999 || part[1] < 1 || part[1] > 12) return 0;
    return ((int64_t)era * 146097 + of_era * 365 + of_era / 4 - of_era / 100 + day - 719468) * 86400 + part[3] * 3600 + part[4] * 60 + part[5];
}
static void read_song(int i, const char *level, struct json *all, int64_t written) {
    struct song *to = &g_song[i];
    static const char *const names[DIFFS] = { "Easy", "Normal", "Hard", "Expert", "ExpertPlus" }, *const keys[2] = { "stars", "blStars" };
    strcpy(to->level, level), to->installed = written;
    struct json *uploaded = json_get(all, "uploaded"), *versions = json_get(all, "versions"), *modes = json_get(json_get(all, "songcore"), "characteristics");
    if (uploaded && uploaded->type == 's') to->uploaded = date_of(uploaded->str);
    to->known = versions && versions->type == '[' && versions->child;
    to->ranked[SS] = json_true(all, "ranked", false), to->ranked[BL] = json_true(all, "blRanked", false);
    to->qualified[SS] = json_true(all, "qualified", false), to->qualified[BL] = json_true(all, "blQualified", false);
    struct json *diffs = to->known ? json_get(versions->child, "diffs") : NULL;
    for (struct json *d = diffs && diffs->type == '[' ? diffs->child : NULL; d; d = d->next) {
        struct json *mode = json_get(d, "characteristic"), *name = json_get(d, "difficulty");
        for (int k = 0; k < 2; k++) {
            const float stars = (float)json_num(d, keys[k], 0);
            if (!(stars > 0 && stars < 100)) continue;
            if (!to->least[k] || stars < to->least[k]) to->least[k] = stars;
            if (stars > to->most[k]) to->most[k] = stars;
            for (int i = 0; i < DIFFS; i++)
                if (mode && name && mode->type == 's' && name->type == 's' && !strcmp(mode->str, "Standard") && !strcmp(name->str, names[i])) to->stars[k][i] = stars;
        }
    }
    for (struct json *m = modes && modes->type == '{' ? modes->child : NULL; m; m = m->next) {
        struct json *list = json_get(m, "difficulties");
        for (struct json *d = list && list->type == '{' ? list->child : NULL; d; d = d->next) {
            struct json *needs = json_get(d, "requirements");
            to->needs |= needs && needs->type == '[' && needs->child;
        }
    }
}
static int by_level(const void *a, const void *b) { return strcmp(((const struct song *)a)->level, ((const struct song *)b)->level); }
static void *read_songs(void *nothing) {
    g_songs = each_song(read_song);
    g_songs_read = true;
    return nothing;
}
static bool known_song(const char *level) { for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].level, level)) return true; return false; }
static void read_new_songs(void) {  // On the game's thread, before a list is shown.
    if (!g_songs_read || !songs_came()) return;
    g_songs = each_new_song(g_songs, known_song, read_song);
    qsort(g_song, (size_t)g_songs, sizeof(*g_song), by_level);
}
// Of the level with this ID, a System.String. NULL for the game's own songs, and until the files are read.
static const struct song *song_of(void *id) {
    struct song want = { 0 };
    if (!g_songs_read || !id || BS_FIELD(int, id, 0x10) != 37) return NULL;
    for (int i = 0; i < 37; i++) want.level[i] = (char)BS_FIELD(uint16_t, id, 0x14 + 2 * i);
    return bsearch(&want, g_song, (size_t)g_songs, sizeof(*g_song), by_level);
}
static int64_t seconds_now(void) {
    int (*clock)(int, int64_t *);
    int64_t now[2] = { 0 };
    *(void **)&clock = (void *)sceKernelClockGettime;  // The toolkit's header has no arguments for it.
    return clock(0, now) < 0 ? 0 : now[0];
}
