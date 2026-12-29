// The game's search, with mappers. After src/Patches/ImproveBasegameSearch.cpp of BetterSongList, which only finds words that follow each other;
// here they can be anywhere, and songs where they do come first.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "order.h"

struct words { uint16_t at[600]; int n; };
static void add_words(struct words *to, struct text from) {  // Without punctuation, in small letters, with one space between.
    if (to->n && to->n < 599 && to->at[to->n - 1] != ' ') to->at[to->n++] = ' ';
    for (int i = 0; i < from.n && to->n < 599; i++) {
        const unsigned c = low(from.at[i]);
        if (c == ' ' ? to->n && to->at[to->n - 1] != ' ' : c >= 0x80 || c == '-' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')) to->at[to->n++] = (uint16_t)c;
    }
}
static int find_words(const struct words *in, const uint16_t *what, int n) {  // 0: not there, 1: inside a word, 2: starts one, 3: starts the title.
    int best = 0;
    for (int i = 0; n && i + n <= in->n && best < 2; i++) {
        if (memcmp(in->at + i, what, (size_t)n * 2)) continue;
        const int here = !i ? 3 : in->at[i - 1] == ' ' ? 2 : 1;
        if (here > best) best = here;
    }
    return best;
}
static int score_of(void *level, const struct words *wanted) {
    struct words all = { .n = 0 };
    add_words(&all, text_of(BS_FIELD(void *, level, f_title))), add_words(&all, text_of(BS_FIELD(void *, level, f_subtitle))), add_words(&all, text_of(BS_FIELD(void *, level, f_artist)));
    void *mappers = BS_FIELD(void *, level, f_mappers);
    for (int i = 0; mappers && i < BS_FIELD(int, mappers, 0x18); i++) add_words(&all, text_of(BS_FIELD(void *, mappers, 0x20 + 8 * i)));
    int score = 0;
    for (int from = 0; from < wanted->n;) {
        int end = from;
        while (end < wanted->n && wanted->at[end] != ' ') end++;
        const int found = find_words(&all, wanted->at + from, end - from);
        if (!found) return 0;
        score += found, from = end + 1;
    }
    return score + 100 * find_words(&all, wanted->at, wanted->n);
}
static void *(*o_search)(void *, void *, BsMethod *);
static void *hk_search(void *levels, void *terms, BsMethod *method) {  // It can run beside the game's own thread, so nothing here is shared.
    struct words wanted = { .n = 0 };
    for (int i = 0; terms && i < BS_FIELD(int, terms, 0x18); i++) add_words(&wanted, text_of(BS_FIELD(void *, terms, 0x20 + 8 * i)));
    while (wanted.n && wanted.at[wanted.n - 1] == ' ') wanted.n--;
    void *from = levels ? BS_FIELD(void *, levels, 0x10) : NULL;
    const int n = from ? BS_FIELD(int, levels, 0x18) : 0;
    if (!orb_on(&search) || !wanted.n || !n) return o_search(levels, terms, method);
    void *result = il2cpp_object_new(BS_FIELD(void *, levels, 0)), *found = il2cpp_array_new(k_level, (uintptr_t)n), *scores = il2cpp_array_new(k_byte, (uintptr_t)n * 4);
    int count = 0;
    for (int i = 0; i < n; i++) {
        void *level = BS_FIELD(void *, from, 0x20 + 8 * i);
        const int score = level ? score_of(level, &wanted) : 0;
        if (!score) continue;
        int at = count++;
        for (; at && BS_FIELD(int, scores, 0x20 + 4 * (at - 1)) < score; at--) {
            BS_FIELD(int, scores, 0x20 + 4 * at) = BS_FIELD(int, scores, 0x20 + 4 * (at - 1));
            BS_SET_ITEM(found, at, BS_FIELD(void *, found, 0x20 + 8 * (at - 1)));
        }
        BS_FIELD(int, scores, 0x20 + 4 * at) = score;
        BS_SET_ITEM(found, at, level);
    }
    BS_SET(result, 0x10, found);  // A List: its array, and how much of that is used.
    BS_FIELD(int, result, 0x18) = count;
    return result;
}
