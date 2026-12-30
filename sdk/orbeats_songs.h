// The songs that the app has installed, and what BeatSaver and the map say about each one: the map-info.json next to it. For a thread beside the game.
// Songs can also come while the game runs, from Song Downloader. When songs_came() says so, each_new_song() has the ones that were not there before.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"
#include "orbeats_live.h"
#ifndef JSON_NODES
#define JSON_NODES 16384
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "orbeats_json.h"

enum { MOST_SONGS = 500, LEVEL_ID = 37, MOST_INFO = 2000001 };
#define SONG_FILES ORB_HOME "/songs"
static struct json_reader g_json;  // One text at a time.

// `text` has room for MOST_INFO. The file is read with one more byte, a 0, behind it. *written: seconds since 1970, 0 when not known.
static bool read_info(const char *level, char *text, int64_t *written) {
    char path[160];
    snprintf(path, sizeof(path), SONG_FILES "/%s-media/map-info.json", level);
    *written = 0;
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    size_t size = 0;
    int64_t n, info[32] = { 0 };
    while (size < MOST_INFO - 1 && (n = (int64_t)sceKernelRead(fd, text + size, MOST_INFO - 1 - size)) > 0) size += (size_t)n;
    sceKernelClose(fd);
    text[size] = 0;
    if (sceKernelStat(path, (OrbisKernelStat *)info) >= 0)
        for (int at = 9; at <= 10; at++)  // The toolkit's header and the system's own structure put the size 8 bytes apart. The times are in front of it in both.
            if (info[at] == (int64_t)size) { *written = info[at - 4]; break; }
    return size < MOST_INFO - 1;
}
// Calls `use` for each song that is not `known`, sorted by its level ID and numbered from `first`. info: NULL without a readable map-info.json. Returns the number
// behind the last one. Only one thread at a time.
static int each_new_song(int first, bool (*known)(const char *level), void (*use)(int i, const char *level, struct json *info, int64_t written)) {
    static char names[4096], level[MOST_SONGS][LEVEL_ID + 1];
    static const char ending[] = "-media";
    int count = 0, got;
    const int fd = sceKernelOpen(SONG_FILES, 0x20000, 0);
    while (fd >= 0 && (got = sceKernelGetdents(fd, names, sizeof(names))) > 0)
        for (int at = 0; at + 8 < got;) {
            const int step = *(uint16_t *)(names + at + 4), length = *(uint8_t *)(names + at + 7), id = length - (int)sizeof(ending) + 1;
            const char *name = names + at + 8;
            at += step ? step : got;
            if (id != LEVEL_ID || strncmp(name, "bsd_additive_", 13) || memcmp(name + id, ending, sizeof(ending) - 1) || first + count == MOST_SONGS) continue;
            memcpy(level[count], name, LEVEL_ID), level[count][LEVEL_ID] = 0;
            count += !known || !known(level[count]);
        }
    if (fd >= 0) sceKernelClose(fd);
    qsort(level, (size_t)count, sizeof(*level), (int (*)(const void *, const void *))strcmp);
    void *text = NULL;
    if (count && sceKernelMmap(0, MOST_INFO, 3, 0x1000 | 0x2, -1, 0, &text) < 0) text = NULL;
    for (int i = 0; i < count; i++) {
        int64_t written = 0;
        const bool read = text && read_info(level[i], text, &written);
        use(first + i, level[i], read ? json_parse(&g_json, text) : NULL, written);
    }
    if (text) sceKernelMunmap(text, MOST_INFO);
    return first + count;
}
static int each_song(void (*use)(int i, const char *level, struct json *info, int64_t written)) { return each_new_song(0, NULL, use); }
#pragma clang diagnostic pop
