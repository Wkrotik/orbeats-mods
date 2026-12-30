// Looks for maps on BeatSaver on a thread of its own, beside the one that installs them. Between page.h and find.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { COVER = 96, ON_A_PAGE = 5, MOST_CARDS = 1000 };  // The sides of a cover in pixels. | What the page shows at once.
struct find_state {
    int cards;      // Found so far.
    bool busy, more;  // On its way. | BeatSaver has further ones: find_more() asks for them.
    char why[200];  // It did not work: a sentence for the player. find_more() tries again.
};
struct find_card {
    char hash[41], level[38];  // level: the ID of the song on this PS4, empty when it is not installed.
    char title[256], words[600];  // For the game's texts, with their tags: the artist, the mapper and the mods.
    bool ranked;
};
// All of these can be called from the game's thread and return at once. engine_start() comes first.
const char *find_sort(int i);    // Their names. NULL after the last one.
const char *find_filter(int i);
void find_start(const char *words, int sort, int filter, unsigned map_mods);  // What was found before goes away. map_mods: the ones that run, as in struct map_mods.
void find_more(void);
void find_end(void);             // The page was closed: nothing is kept.
void find_now(struct find_state *out);
bool find_nth(int i, struct find_card *out);
void find_first(int i);          // The first card on the page: its cover is loaded first, then those of the others there, the next page and the one before.
bool find_cover(int *i, uint32_t *pixels);  // One that has arrived, only once: COVER * COVER pixels as in the game's Color32, the lowest row first.
void find_forget(int i);         // Its cover is not there any more, and is loaded again when it is needed.
#ifdef __cplusplus
}
#endif
