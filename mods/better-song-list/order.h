// The ways to sort and filter, and the letters beside the list. After src/SortMethods.cpp, src/FilterMethods.cpp and shared/Utils/SongListLegendBuilder.hpp
// of BetterSongList. What is not known about a song puts it at the end, in both directions.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "songs.h"

enum sort { BY_DEFAULT, BY_TITLE, BY_ARTIST, BY_MAPPER, BY_INSTALLED, BY_SS, BY_BL, BY_LENGTH, BY_BPM, BY_UPLOADED, SORTS };
enum filter { ALL_SONGS, PLAYED, UNPLAYED, NEEDS_MODS, NEEDS_NOTHING, SS_RANKED, BL_RANKED, BL_QUALIFIED, UNRANKED, FILTERS };
static const char *const g_sort_names[SORTS] = { "Default", "Song Name", "Song Author Name", "Mapper Name", "Download Date", "SS Stars", "BL Stars", "Song Length", "BPM", "BeatSaver Date" };
static const char *const g_filter_names[FILTERS] = { "All", "Played", "Unplayed", "Requirements", "No Requirements", "SS Ranked", "BL Ranked", "BL Qualified", "Unranked" };
enum { MOST_LEVELS = 4096, MOST_LETTERS = 28, LETTER = 12 };

struct text { const uint16_t *at; int n; };
struct key { void *level; const struct song *song; double number; bool unknown; struct text first, second; };
static struct key g_key[MOST_LEVELS], g_spare[MOST_LEVELS];

static struct text text_of(void *string) { return string ? (struct text){ &BS_FIELD(uint16_t, string, 0x14), BS_FIELD(int, string, 0x10) } : (struct text){ 0 }; }
static unsigned low(unsigned c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x410 && c <= 0x42F) ? c + 32 : c; }
static int compare_text(struct text a, struct text b) {
    for (int i = 0; i < a.n && i < b.n; i++) if (low(a.at[i]) != low(b.at[i])) return low(a.at[i]) < low(b.at[i]) ? -1 : 1;
    return (a.n > b.n) - (a.n < b.n);
}
static struct text first_mapper(void *level) {
    void *all = BS_FIELD(void *, level, f_mappers);
    return all && BS_FIELD(int, all, 0x18) > 0 ? text_of(BS_FIELD(void *, all, 0x20)) : (struct text){ 0 };
}
static struct key key_of(void *level, enum sort sort, bool reversed) {
    struct key k = { .level = level, .song = song_of(BS_FIELD(void *, level, f_level_id)) };
    const int board = sort == BY_BL ? BL : SS;
    switch (sort) {
        case BY_TITLE: k.first = text_of(BS_FIELD(void *, level, f_title)); break;
        case BY_ARTIST:
            k.first = text_of(BS_FIELD(void *, level, f_artist)), k.second = text_of(BS_FIELD(void *, level, f_title));
            if (!k.first.n) k.first = first_mapper(level);
            break;
        case BY_MAPPER: k.first = first_mapper(level), k.second = text_of(BS_FIELD(void *, level, f_title)); break;
        case BY_INSTALLED: k.number = k.song ? (double)k.song->installed : 0; break;
        case BY_UPLOADED: k.number = k.song ? (double)k.song->uploaded : 0; break;
        case BY_SS: case BY_BL: k.number = !k.song ? 0 : reversed ? k.song->most[board] : k.song->least[board]; break;
        case BY_LENGTH: k.number = BS_FIELD(float, level, f_seconds); break;
        case BY_BPM: k.number = BS_FIELD(float, level, f_bpm); break;
        default: return k;
    }
    k.unknown = sort <= BY_MAPPER ? !k.first.n : !(k.number > 0);
    return k;
}
static bool goes_before(const struct key *a, const struct key *b, bool reversed) {
    if (a->unknown != b->unknown) return b->unknown;
    int d = a->unknown ? 0 : a->number != b->number ? (a->number < b->number ? -1 : 1) : compare_text(a->first, b->first);
    if (!d) d = compare_text(a->second, b->second);
    return reversed ? d > 0 : d < 0;
}
static void sort_keys(int n, bool reversed) {  // Equal ones keep their order.
    for (int width = 1; width < n; width *= 2) {
        for (int from = 0; from < n; from += 2 * width) {
            const int middle = from + width < n ? from + width : n, end = middle + width < n ? middle + width : n;
            for (int a = from, b = middle, to = from; to < end; to++) g_spare[to] = b < end && (a == middle || goes_before(&g_key[b], &g_key[a], reversed)) ? g_key[b++] : g_key[a++];
        }
        memcpy(g_key, g_spare, (size_t)n * sizeof(*g_key));
    }
}
static bool passes(const struct key *k, enum filter filter, bool (*played)(void *level)) {
    const struct song *s = k->song;
    switch (filter) {
        case PLAYED: return played(k->level);
        case UNPLAYED: return !played(k->level);
        case NEEDS_MODS: return s && s->needs;
        case NEEDS_NOTHING: return !s || !s->needs;
        case SS_RANKED: return s && s->ranked[SS];
        case BL_RANKED: return s && s->ranked[BL];
        case BL_QUALIFIED: return s && s->qualified[BL];
        case UNRANKED: return s && s->known && !s->ranked[SS] && !s->qualified[SS];
        default: return true;
    }
}
static bool asks_files(enum sort sort, enum filter filter) { return sort == BY_INSTALLED || sort == BY_UPLOADED || sort == BY_SS || sort == BY_BL || filter >= NEEDS_MODS; }
// Leaves the levels in g_key and returns how many there are.
static int choose_levels(void *const *levels, int n, enum sort sort, bool reversed, enum filter filter, bool (*played)(void *level)) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (!levels[i]) continue;
        g_key[count] = key_of(levels[i], sort, reversed);
        if (passes(&g_key[count], filter, played)) count++;
    }
    if (sort) sort_keys(count, reversed);
    return count;
}

struct letter { char text[LETTER]; int at; };
static void letter_of(char out[LETTER], const struct key *k, enum sort sort, int64_t now) {
    out[0] = 0;
    if (sort == BY_SS || sort == BY_BL) { if (k->unknown) strcpy(out, "N/A"); else snprintf(out, LETTER, "%.1f", k->number); return; }
    if (k->unknown) return;
    if (sort <= BY_MAPPER) {
        unsigned c = low(k->first.at[0]);
        if (c >= 0xD800 && c < 0xE000) return;  // Half of a character.
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 0x80) out[0] = (char)c, out[1] = 0;
        else if (c < 0x800) out[0] = (char)(0xC0 | c >> 6), out[1] = (char)(0x80 | (c & 63)), out[2] = 0;
        else out[0] = (char)(0xE0 | c >> 12), out[1] = (char)(0x80 | (c >> 6 & 63)), out[2] = (char)(0x80 | (c & 63)), out[3] = 0;
    } else if (sort == BY_LENGTH) {
        if (k->number < 60) strcpy(out, "<1"); else snprintf(out, LETTER, "%d", (int)(k->number / 60 + 0.5));
    } else if (sort == BY_BPM) snprintf(out, LETTER, "%d", (int)(k->number + 0.5));
    else if (sort == BY_INSTALLED) {
        const int months = (int)(((double)now - k->number) / (86400 * 30.4));
        if (months < 1) strcpy(out, "<1 M"); else snprintf(out, LETTER, "%d M", months);
    } else if (sort == BY_UPLOADED) {  // The quarter and the year.
        int64_t day = (int64_t)k->number / 86400 + 719468, of_era = day % 146097, year = (of_era - of_era / 1460 + of_era / 36524 - of_era / 146096) / 365;
        const int64_t of_year = of_era - (365 * year + year / 4 - year / 100), month = (5 * of_year + 2) / 153;  // 0 is March.
        year += day / 146097 * 400 + (month >= 10);
        snprintf(out, LETTER, "Q%d %02d", (int)((month + 2) % 12 / 3 + 1), (int)(year % 100));
    }
}
// Each text once, where it comes first. At most 28 of them, spread evenly; none when there would be only one.
static int letters_of(struct letter out[MOST_LETTERS], int count, enum sort sort, int64_t now) {
    static struct letter all[MOST_LEVELS];
    int n = 0;
    for (int i = 0; sort && i < count; i++) {
        char text[LETTER];
        letter_of(text, &g_key[i], sort, now);
        bool there = !text[0];
        for (int k = n - 1; k >= 0 && !there; k--) there = !strcmp(all[k].text, text);
        if (!there) strcpy(all[n].text, text), all[n++].at = i;
    }
    const int shown = n < MOST_LETTERS ? n : MOST_LETTERS;
    if (shown < 2) return 0;
    for (int i = 0; i < shown; i++) out[i] = all[(int)((float)(n - 1) / (float)(shown - 1) * (float)i + 0.5f)];
    return shown;
}
