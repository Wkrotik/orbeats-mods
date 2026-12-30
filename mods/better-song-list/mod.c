// BetterSongList: sorting, filters and more for the list of songs.
// After BetterSongList for Quest by RedBrumbler and Pink (GPL-3.0, LICENSE.upstream), d38cc7b80911e510dbae2f08534c5c5ad664fa7c, which follows Kinsi55's mod for the PC.
// Its data about ranked songs comes from the internet; here it is what BeatSaver said when the app installed the song, so it needs no connection.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_ui.h"

ORB_SWITCH(remember, "Go back to the last song", true)
ORB_SWITCH(fresh, "Do not sort playlists and packs", true)
ORB_CHOICE(row, "More about a song", 1, "Off", "ScoreSaber stars", "BeatLeader stars")
ORB_SWITCH(fast, "More scroll buttons", true)
ORB_SWITCH(search, "Better search", true)
ORB_SWITCH(owned, "Search only songs you own", false)
ORB_SWITCH(any, "Dice: from all of your songs", true)

#define TABLE "LevelCollectionTableView"
#define SONGS "LevelCollectionViewController"
#define NAV "LevelCollectionNavigationController"
#define LISTS "LevelFilteringNavigationController"
#define FLOW "LevelSelectionFlowCoordinator"
#define STATE "LevelSelectionFlowCoordinator/State"
#define VIEW "StandardLevelDetailView"
#define NUMBERS "LevelParamsPanel"
#define FIELDS(X) \
    X(level_id, "BeatmapLevel", "levelID") X(title, "BeatmapLevel", "songName") X(subtitle, "BeatmapLevel", "songSubName") X(artist, "BeatmapLevel", "songAuthorName") X(mappers, "BeatmapLevel", "allMappers") \
    X(bpm, "BeatmapLevel", "beatsPerMinute") X(seconds, "BeatmapLevel", "songDuration") X(pack_id, "BeatmapLevelPack", "packID") \
    X(cells, TABLE, "_tableView") X(letters, TABLE, "_alphabetScrollbar") X(ready, TABLE, "_isInitialized") X(levels, TABLE, "_beatmapLevels") X(line, TABLE, "_selectedRow") X(selected, TABLE, "_selectedBeatmapLevel") \
    X(header, TABLE, "_showLevelPackHeader") X(favorites, TABLE, "_favoriteLevelIds") X(letter_texts, "HMUI.AlphabetScrollbar", "_texts") X(letter, "AlphabetScrollInfo/Data", "character") X(letter_at, "AlphabetScrollInfo/Data", "cellIdx") \
    X(scroll, "HMUI.TableView", "_scrollView") X(up, "HMUI.ScrollView", "_pageUpButton") X(table, SONGS, "_levelCollectionTableView") X(player, SONGS, "_playerDataModel") X(songs, NAV, "_levelCollectionViewController") \
    X(detail, NAV, "_levelDetailViewController") X(view, "StandardLevelDetailViewController", "_standardLevelDetailView") X(practice, VIEW, "_practiceButton") X(panel, VIEW, "_levelParamsPanel") X(view_level, VIEW, "_beatmapLevel") \
    X(view_key, VIEW, "<beatmapKey>k__BackingField") X(cell_speed, NUMBERS, "_notesPerSecondText") X(cell_notes, NUMBERS, "_notesCountText") X(cell_walls, NUMBERS, "_obstaclesCountText") X(cell_bombs, NUMBERS, "_bombsCountText") \
    X(hint_control, "HMUI.HoverHint", "_hoverHintController") X(mode_name, "BeatmapCharacteristicSO", "_serializedName") X(basic_speed, "BeatmapBasicData", "noteJumpMovementSpeed") \
    X(player_data, "PlayerDataModel", "_playerData") X(stats, "PlayerData", "<levelsStatsData>k__BackingField") X(stat_level, "PlayerLevelStatsData", "_levelID") X(stat_valid, "PlayerLevelStatsData", "_validScore") \
    X(categories, LISTS, "_selectLevelCategoryViewController") X(model, LISTS, "_beatmapLevelsModel") X(wanted_pack, LISTS, "_levelPackIdToBeSelectedAfterPresent") X(shown_tabs, "SelectLevelCategoryViewController", "_levelCategoryInfos") \
    X(tab_icons, "SelectLevelCategoryViewController", "_levelFilterCategoryIconSegmentedControl") X(tab_before, "SelectLevelCategoryViewController", "_prevSelectedLevelCategory") X(tab_category, "SelectLevelCategoryViewController/LevelCategoryInfo", "levelCategory") \
    X(flow_page, FLOW, "levelSelectionNavigationController") X(flow_player, FLOW, "playerDataModel") X(flow_start, FLOW, "_startState") X(page_lists, "LevelSelectionNavigationController", "_levelFilteringNavigationController") \
    X(state_category, STATE, "levelCategory") X(state_level, STATE, "beatmapLevel") \
    X(find, "LevelSearchViewController", "_currentSearchFilter") X(find_owned, "LevelFilter", "songOwned") X(find_other, "LevelFilter", "songNotOwned")
#define METHODS(X) \
    X(select, TABLE, "SelectLevel", 1) X(first_cell, "HMUI.TableView", "GetMinVisibleIdx", 0) X(select_cell, "HMUI.TableView", "SelectCellWithIdx", 2) X(scroll_to, "HMUI.TableView", "ScrollToCellWithIdx", 3) \
    X(cell_count, "HMUI.TableView", "get_numberOfCells", 0) X(letters_set, "HMUI.AlphabetScrollbar", "SetData", 1) X(rect, "UnityEngine.RectTransform", "get_rect", 0) \
    X(offset_min, "UnityEngine.RectTransform", "set_offsetMin", 1) X(offset_max, "UnityEngine.RectTransform", "set_offsetMax", 1) X(get_size, "UnityEngine.RectTransform", "get_sizeDelta", 0) \
    X(get_position, "UnityEngine.RectTransform", "get_anchoredPosition", 0) X(get_anchor_min, "UnityEngine.RectTransform", "get_anchorMin", 0) X(get_anchor_max, "UnityEngine.RectTransform", "get_anchorMax", 0) \
    X(tr_turn, "UnityEngine.Transform", "set_localEulerAngles", 1) X(tr_find, "UnityEngine.Transform", "Find", 1) X(tr_place, "UnityEngine.Transform", "set_localPosition_Injected", 1) \
    X(comp_above, "UnityEngine.Component", "GetComponentInParent", 2) X(interactable, "UnityEngine.UI.Selectable", "set_interactable", 1) X(alpha, "UnityEngine.CanvasGroup", "set_alpha", 1) \
    X(hint, "HMUI.HoverHint", "set_text", 1) X(basic, "BeatmapLevel", "GetDifficultyBeatmapData", 2) X(speed, "BeatmapDifficultyMethods", "NoteJumpMovementSpeed", 3) \
    X(category, "SelectLevelCategoryViewController", "get_selectedLevelCategory", 0) X(show_tab, LISTS, "UpdateSecondChildControllerContent", 1) X(select_tab, "HMUI.SegmentedControl", "SelectCellWithNumber", 1) X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(is_favorite, "PlayerData", "IsLevelUserFavorite", 1)
#define CLASSES(X) \
    X(level, "BeatmapLevel") X(letter, "AlphabetScrollInfo/Data") X(stats, "PlayerLevelStatsData") X(state, STATE) X(solo, "SoloFreePlayFlowCoordinator") X(party, "PartyFreePlayFlowCoordinator") \
    X(numbers, NUMBERS) X(group, "UnityEngine.CanvasGroup") X(hint, "HMUI.HoverHint") X(localized_hint, "LocalizedHoverHint") X(sprite, "UnityEngine.Sprite")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
CLASSES(X)
#undef X
static const char *(*il2cpp_class_get_name)(BsClass *);
static int32_t (*il2cpp_array_element_size)(BsClass *);

#include "extra.h"
#include "search.h"

enum { PACKS = 1, OWN_SONGS = 2, FAVORITES = 3, EVERYTHING = 4 };  // The tabs of the song selection.
static const char g_all_own[] = "bsd_additive_stock_proof_v1";     // SongCore's pack with all of your songs.
enum { MOST_ID = 128 };
static struct { enum sort sort; enum filter filter; bool reversed; int category; char pack[MOST_ID], level[MOST_ID]; } g_saved;
static enum sort g_sort;      // What the list has now. A playlist starts without, and the saved ones come back after it.
static enum filter g_filter;
struct kept { void *object; uint32_t handle; };
static struct kept g_table, g_levels, g_songs_view, g_nav, g_lists, g_start;  // What came last: the table, the list it was given, and the pages around it.
static bool g_given_sorted, g_given_sort, g_waits, g_new_page;
static BsMethod *g_method;

static void keep(struct kept *k, void *object) {
    if (k->object == object) return;
    if (k->handle) il2cpp_gchandle_free(k->handle);
    k->object = object, k->handle = object ? il2cpp_gchandle_new(object, false) : 0;
}
static void id_of(char out[MOST_ID], void *string) {  // Empty when it is not a plain one.
    const struct text t = text_of(string);
    out[0] = 0;
    if (t.n >= MOST_ID) return;
    for (int i = 0; i < t.n; i++) { if (t.at[i] < 33 || t.at[i] > 126) { out[0] = 0; return; } out[i] = (char)t.at[i], out[i + 1] = 0; }
}
static void *const *items_of(void *list, int *n) {  // Of an array or a List. NULL for anything else.
    const char *name = list ? il2cpp_class_get_name(BS_FIELD(BsClass *, list, 0)) : "";
    const size_t length = strlen(name);
    *n = 0;
    if (length > 2 && !strcmp(name + length - 2, "[]")) return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, list, 0x20);
    if (strcmp(name, "List`1") || !BS_FIELD(void *, list, 0x10)) return NULL;
    return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, BS_FIELD(void *, list, 0x10), 0x20);
}

// ---------------------------------------------------------------- what is saved

static void load(void) {
    char text[600], *line[6] = { 0 }, *at = text;
    memset(&g_saved, 0, sizeof(g_saved));
    if (!orb->option_read("better-song-list.txt", text, sizeof(text))) return;
    for (int i = 0; i < 6 && at; i++) if (line[i] = at, (at = strchr(at, '\n'))) *at++ = 0;
    if (!line[5]) return;
    for (int i = 0; i < SORTS; i++) if (!strcmp(line[0], g_sort_names[i])) g_saved.sort = (enum sort)i;
    for (int i = 0; i < FILTERS; i++) if (!strcmp(line[1], g_filter_names[i])) g_saved.filter = (enum filter)i;
    g_saved.reversed = !strcmp(line[2], "up"), g_saved.category = atoi(line[3]);
    snprintf(g_saved.pack, MOST_ID, "%s", line[4]), snprintf(g_saved.level, MOST_ID, "%s", line[5]);
}
static void save(void) {
    static char before[600];
    char text[600];
    snprintf(text, sizeof(text), "%s\n%s\n%s\n%d\n%s\n%s\n", g_sort_names[g_saved.sort], g_filter_names[g_saved.filter], g_saved.reversed ? "up" : "down", g_saved.category, g_saved.pack, g_saved.level);
    if (!strcmp(text, before)) return;
    orb->option_write("better-song-list.txt", strcpy(before, text));
}

// ---------------------------------------------------------------- songs with a score

enum { MOST_PLAYED = 8192 };  // shortcut: a power of two; of a longer history, the rest counts as not played
static uint64_t g_played[MOST_PLAYED];
static uint64_t *place_of(void *id, uint64_t *hash) {  // Where this level is, or an empty place for it.
    const struct text t = text_of(id);
    *hash = 0xcbf29ce484222325u;
    for (int i = 0; i < t.n; i++) *hash = (*hash ^ t.at[i]) * 0x100000001b3u;
    if (!*hash) *hash = 1;
    size_t at = (*hash ^ *hash >> 32) % MOST_PLAYED;
    while (g_played[at] && g_played[at] != *hash) at = (at + 1) % MOST_PLAYED;
    return &g_played[at];
}
static bool is_played(void *level) { uint64_t hash; return *place_of(BS_FIELD(void *, level, f_level_id), &hash) != 0; }
static void read_played(void) {
    enum { ENTRY = 40, KEY = 24 };  // Of Dictionary<BeatmapKey, PlayerLevelStatsData>: a hash and the next one, the key, and the value.
    memset(g_played, 0, sizeof(g_played));
    void *model = bs_alive(g_songs_view.object) ? BS_FIELD(void *, g_songs_view.object, f_player) : NULL, *data = bs_alive(model) ? BS_FIELD(void *, model, f_player_data) : NULL;
    void *stats = data ? BS_FIELD(void *, data, f_stats) : NULL, *all = stats ? BS_FIELD(void *, stats, 0x18) : NULL;
    if (!all) return;
    if (il2cpp_array_element_size(BS_FIELD(BsClass *, all, 0)) != ENTRY) { bs_log("the scores have an unknown form"); return; }
    const int n = BS_FIELD(int, stats, 0x20), room = BS_FIELD(int, all, 0x18);
    for (int i = 0, used = 0; i < n && i < room && used < MOST_PLAYED * 3 / 4; i++) {
        char *entry = &BS_FIELD(char, all, 0x20 + ENTRY * i);
        void *one = BS_FIELD(int, entry, 0) >= 0 ? BS_FIELD(void *, entry, 8 + KEY) : NULL;
        if (!one || BS_FIELD(BsClass *, one, 0) != k_stats || !BS_FIELD(bool, one, f_stat_valid)) continue;
        uint64_t hash, *place = place_of(BS_FIELD(void *, one, f_stat_level), &hash);
        used += !*place, *place = hash;
    }
}

// ---------------------------------------------------------------- the list

static void write_bar(void) {
    char text[80];
    if (!bs_alive(g_bar.page)) return;
    snprintf(text, sizeof(text), "Sort: %s", g_sort_names[g_sort]), write_on(g_bar.sort.label, text);
    snprintf(text, sizeof(text), "Filter: %s", g_filter_names[g_filter]), write_on(g_bar.filter.label, text);
    if (g_bar.way.image_tr) turn(g_bar.way.image_tr, g_saved.reversed ? 0 : 180);
}
static void show_letters(void *table, int count) {
    struct letter letter[MOST_LETTERS];
    const int n = letters_of(letter, count, g_sort, seconds_now()), above = BS_FIELD(bool, table, f_header);
    void *bar = BS_FIELD(void *, table, f_letters), *cells = BS_FIELD(void *, table, f_cells);
    if (!bs_alive(bar) || !bs_alive(cells)) return;
    void *go = CALL(comp_go, void *, (void *), bar);
    if (!n) { activate(go, false); return; }
    void *all = il2cpp_array_new(k_letter, (uintptr_t)n);
    for (int i = 0; i < n; i++) {
        void *one = il2cpp_object_new(k_letter);
        BS_FIELD(uint16_t, one, f_letter) = '?', BS_FIELD(int, one, f_letter_at) = letter[i].at + above;
        BS_SET_ITEM(all, i, one);
    }
    CALL(letters_set, void, (void *, void *), bar, all);
    int texts;  // The game only has room for one letter each, so the real ones are written afterwards.
    void *const *text = items_of(BS_FIELD(void *, bar, f_letter_texts), &texts);
    for (int i = 0; text && i < n && i < texts; i++) write_on(text[i], letter[i].text);
    struct box { float x, y, w, h; };
    const struct box box = CALL(rect, struct box, (void *), CALL(comp_tr, void *, (void *), bar));
    place(m_offset_min, CALL(comp_tr, void *, (void *), cells), box.w + 1, 0);
    activate(go, true);
}
static void (*o_set)(void *, void *, void *, bool, bool, BsMethod *);
// `again`: the same songs with another order or filter, so the chosen song stays chosen.
static void show_songs(void *table, void *list, void *favorites, bool sorted, bool sort, bool again, BsMethod *method) {
    static uint64_t before;
    static int category;
    int n, count = 0;
    void *const *levels = items_of(list, &n), *shown = list, *cells = BS_FIELD(void *, table, f_cells);
    read_new_songs();
    g_waits = asks_files(g_sort, g_filter) && !g_songs_read;
    const bool ours = levels && n <= MOST_LEVELS && (g_sort || g_filter) && !g_waits;
    uint64_t now = 0xcbf29ce484222325u + (uint64_t)n;
    for (int i = 0; levels && i < n; i++) now = (now ^ (uintptr_t)levels[i]) * 0x100000001b3u;
    if (ours) {
        if (g_filter == PLAYED || g_filter == UNPLAYED) read_played();
        count = choose_levels(levels, n, g_sort, g_saved.reversed, g_filter, is_played);
        shown = il2cpp_array_new(k_level, (uintptr_t)count);
        for (int i = 0; i < count; i++) BS_SET_ITEM(shown, i, g_key[i].level);
        if (g_sort) sorted = sort = false;  // The game would sort it by name again.
    }
    const bool same = !again && g_table.object == table && (now == before || (g_saved.category == FAVORITES && category == FAVORITES));
    const int first = same && bs_alive(cells) && BS_FIELD(bool, table, f_ready) && BS_FIELD(void *, table, f_levels) ? CALL(first_cell, int, (void *), cells) : 0;
    void *chosen = again ? BS_FIELD(void *, table, f_selected) : NULL;
    before = now, category = g_saved.category;
    keep(&g_table, table);
    o_set(table, shown, favorites, sorted, sort, method);
    if (ours && (g_sort || !count)) show_letters(table, count);
    if (!bs_alive(cells)) return;
    if (first > 0 && first < CALL(cell_count, int, (void *), cells)) CALL(scroll_to, void, (void *, int, int, bool), cells, first, 0, false);
    if (!chosen) return;
    void *const *there = items_of(BS_FIELD(void *, table, f_levels), &n);
    for (int i = 0; there && i < n; i++) {
        if (there[i] != chosen) continue;
        const int line = i + BS_FIELD(bool, table, f_header);
        BS_FIELD(int, table, f_line) = line;
        BS_SET(table, f_selected, chosen);
        CALL(select_cell, void, (void *, int, bool), cells, line, false);  // Without starting its music again.
        CALL(scroll_to, void, (void *, int, int, bool), cells, line, 1, false);
        break;
    }
}
static void hk_set(void *self, void *list, void *favorites, bool sorted, bool sort, BsMethod *method) {
    keep(&g_levels, list), g_given_sorted = sorted, g_given_sort = sort, g_method = method;
    show_songs(self, list, favorites, sorted, sort, false, method);
}
static void show_again(void) {
    void *table = g_table.object;
    write_bar();
    if (bs_alive(table) && g_levels.object) show_songs(table, g_levels.object, BS_FIELD(void *, table, f_favorites), g_given_sorted, g_given_sort, true, g_method);
}
static int category_now(void) {
    void *tabs = bs_alive(g_lists.object) ? BS_FIELD(void *, g_lists.object, f_categories) : NULL;
    return bs_alive(tabs) && BS_FIELD(void *, tabs, f_shown_tabs) ? CALL(category, int, (void *), tabs) : 0;
}
// Another list is shown. Playlists and packs keep their own order; all of your songs, the favorites and a search get the saved one.
static void (*o_nav)(void *, void *, bool, bool, void *, bool, void *, int, void *, bool, BsMethod *);
static void hk_nav(void *self, void *pack, bool header, bool practice, void *action, bool sort, void *nothing, int difficulties, void *modes, bool filtered, BsMethod *method) {
    static char last[MOST_ID];
    char id[MOST_ID];
    const int category = category_now();
    id_of(id, pack ? BS_FIELD(void *, pack, f_pack_id) : NULL);
    keep(&g_nav, self), keep(&g_songs_view, BS_FIELD(void *, self, f_songs));
    if (category != g_saved.category || strcmp(id, last)) {
        const bool own_order = orb_on(&fresh) && category != FAVORITES && category != EVERYTHING && !(category == OWN_SONGS && !strcmp(id, g_all_own));
        g_sort = own_order ? BY_DEFAULT : g_saved.sort, g_filter = own_order ? ALL_SONGS : g_saved.filter;
        close_choices(), write_bar();
    }
    strcpy(last, id), g_saved.category = category;
    if (category == PACKS || category == OWN_SONGS) strcpy(g_saved.pack, id);
    o_nav(self, pack, header, practice, action, sort, nothing, difficulties, modes, filtered, method);
}

static void set_sort(int i) { g_sort = g_saved.sort = (enum sort)i, save(), show_again(); }
static void set_filter(int i) { g_filter = g_saved.filter = (enum filter)i, save(), show_again(); }
// One of the songs in the list.
static void choose_shown(void) {
    static uint64_t state;
    int n;
    void *table = g_table.object;
    void *const *levels = bs_alive(table) ? items_of(BS_FIELD(void *, table, f_levels), &n) : NULL;
    if (!levels || !n) return;
    state = (state ^ sceKernelGetProcessTime()) * 0x9E3779B97F4A7C15u + 1;
    const int at = (int)((state >> 33) % (uint64_t)n);
    void *level = levels[at];
    if (level == BS_FIELD(void *, table, f_selected)) level = levels[(at + 1) % n];  // Another one than now.
    if (level) CALL(select, void, (void *, void *), table, level);
}
static bool all_own_shown(void) { return category_now() == OWN_SONGS && g_saved.category == OWN_SONGS && !strcmp(g_saved.pack, g_all_own); }
static bool show_all_own(void) {  // As if the tab was pressed. False when it is not there.
    void *lists = g_lists.object, *tabs = bs_alive(lists) ? BS_FIELD(void *, lists, f_categories) : NULL, *icons = bs_alive(tabs) ? BS_FIELD(void *, tabs, f_tab_icons) : NULL;
    int n, at = 0;
    void *const *tab = bs_alive(icons) ? items_of(BS_FIELD(void *, tabs, f_shown_tabs), &n) : NULL;
    while (tab && at < n && BS_FIELD(int, tab[at], f_tab_category) != OWN_SONGS) at++;
    if (!tab || at == n) return false;
    if (category_now() != OWN_SONGS) {
        BS_FIELD(int, tabs, f_tab_before) = OWN_SONGS;  // The game ignores a press on the tab that it has here.
        CALL(select_tab, void, (void *, int), icons, at);
    }
    BS_SET(lists, f_wanted_pack, il2cpp_string_new(g_all_own));
    CALL(show_tab, void, (void *, int), lists, OWN_SONGS);
    return true;
}
enum { DICE_REST = 5, DICE_WAIT = 600 };  // Frames: for the page to settle, and at most for the songs to come. The first time the game loads them.
static int g_dice_rest, g_dice_wait;
static void choose_random(void) {
    if (!orb_on(&any) || all_own_shown() || !show_all_own()) { choose_shown(); return; }
    g_dice_rest = DICE_REST, g_dice_wait = DICE_WAIT;
}
static void dice_frame(void) {
    if (!g_dice_wait) return;
    if (category_now() != OWN_SONGS || !--g_dice_wait) { g_dice_wait = 0; return; }  // You went somewhere else.
    if (all_own_shown() && !--g_dice_rest) g_dice_wait = 0, choose_shown();
}
static void scroll(int button) {  // A tenth of the list, or all of it.
    void *cells = BS_FIELD(void *, g_scroll.table, f_cells);
    if (!bs_alive(cells)) return;
    const int n = CALL(cell_count, int, (void *), cells), step = n / 10 > 1 ? n / 10 : 1, now = button == 0 || button == 3 ? CALL(first_cell, int, (void *), cells) : 0;
    int to = button == 0 ? now - step : button == 1 ? 0 : button == 2 ? n - 1 : now + step;
    to = to > n - 1 ? n - 1 : to;
    if (n > 0) CALL(scroll_to, void, (void *, int, int, bool), cells, to < 0 ? 0 : to, 0, true);
}
static void (*o_click)(void *, void *, BsMethod *);
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (!bs_alive(self)) return;
    if (bs_alive(g_scroll.table)) for (int i = 0; i < 4; i++) if (self == g_scroll.button[i].button) { scroll(i); return; }
    if (!bs_alive(g_bar.page)) return;
    if (self == g_bar.sort.button) open_choices(OF_SORT, g_sort_names, SORTS, g_sort);
    else if (self == g_bar.filter.button) open_choices(OF_FILTER, g_filter_names, FILTERS, g_filter);
    else if (self == g_bar.dice.button) close_choices(), choose_random();
    else if (self == g_bar.way.button) { close_choices(); if (g_sort) g_saved.reversed = !g_saved.reversed, save(), show_again(); }
    else for (int i = 0; g_bar.open && i < (g_bar.open == OF_SORT ? (int)SORTS : (int)FILTERS); i++) {
        if (self != g_bar.choice[i].button) continue;
        const int open = g_bar.open;
        close_choices();
        if (open == OF_SORT) set_sort(i); else set_filter(i);
        break;
    }
}

// ---------------------------------------------------------------- the page

static void (*o_nav_shown)(void *, bool, bool, bool, BsMethod *);
static void hk_nav_shown(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_nav_shown(self, first, added, enabling, method);
    keep(&g_nav, self), g_new_page = true;
}
static void (*o_late)(void *, BsMethod *);
static void hk_late(void *self, BsMethod *method) {  // Each frame while the list is there. The page has its place only now.
    o_late(self, method);
    if (g_waits && g_songs_read) show_again();
    dice_frame();
    if (!g_new_page) return;
    g_new_page = false;
    void *nav = g_nav.object, *detail = bs_alive(nav) ? BS_FIELD(void *, nav, f_detail) : NULL, *view = bs_alive(detail) ? BS_FIELD(void *, detail, f_view) : NULL;
    if (!bs_alive(view) || BS_FIELD(void *, nav, f_songs) != self) return;
    void *tr = CALL(comp_tr, void *, (void *), nav), *page = CALL(tr_parent, void *, (void *), tr);
    const struct vec3 lower = { 0, -7, 0 };
    if (!bs_alive(page)) return;
    CALL(tr_place, void, (void *, const struct vec3 *), tr, &lower);
    if ((g_bar.page != page || !bs_alive(g_bar.panel)) && !make_bar(page, BS_FIELD(void *, view, f_practice))) bs_log("no button to copy");
    close_choices(), write_bar();
    void *table = BS_FIELD(void *, self, f_table), *cells = bs_alive(table) ? BS_FIELD(void *, table, f_cells) : NULL, *scroll_view = bs_alive(cells) ? BS_FIELD(void *, cells, f_scroll) : NULL;
    void *up = bs_alive(scroll_view) ? BS_FIELD(void *, scroll_view, f_up) : NULL;
    if (orb_on(&fast) && bs_alive(up) && (g_scroll.table != table || !bs_alive(g_scroll.button[0].go)) && !make_scroll(table, cells, up)) bs_log("no room for scroll buttons");
    if (g_scroll.table == table) for (int i = 0; i < 4; i++) activate(g_scroll.button[i].go, orb_on(&fast));
}
static void (*o_view)(void *, BsMethod *);
static void hk_view(void *self, BsMethod *method) { o_view(self, method), show_row(self, row.now); }

// ---------------------------------------------------------------- back to the last song

static void (*o_flow)(void *, bool, bool, bool, BsMethod *);
static void hk_flow(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    void *page = BS_FIELD(void *, self, f_flow_page), *lists = bs_alive(page) ? BS_FIELD(void *, page, f_page_lists) : NULL, *model = bs_alive(lists) ? BS_FIELD(void *, lists, f_model) : NULL, *start = BS_FIELD(void *, self, f_flow_start);
    const bool alone = BS_FIELD(BsClass *, self, 0) == k_solo || BS_FIELD(BsClass *, self, 0) == k_party;  // The others do not have all tabs.
    keep(&g_lists, lists);
    // When the game wants to start somewhere, it knows better. An older one of ours does not count.
    if (added && alone && orb_on(&remember) && model && g_saved.category >= PACKS && g_saved.category <= EVERYTHING && (!start || start == g_start.object)) {
        void *level = g_saved.level[0] ? CALL(level_of, void *, (void *, void *), model, il2cpp_string_new(g_saved.level)) : NULL;
        void *player = BS_FIELD(void *, self, f_flow_player), *data = bs_alive(player) ? BS_FIELD(void *, player, f_player_data) : NULL;
        int category = g_saved.category;
        if (category == FAVORITES && !(level && data && CALL(is_favorite, bool, (void *, void *), data, level))) category = EVERYTHING;
        if (category != OWN_SONGS || level) {  // Without your songs there is no tab for them.
            void *state = il2cpp_object_new(k_state);
            BS_FIELD(bool, state, f_state_category) = true, BS_FIELD(int, state, f_state_category + 4) = category;  // A Nullable: whether there is one, and which.
            if (level) BS_SET(state, f_state_level, level);
            BS_SET(self, f_flow_start, state);
            keep(&g_start, state);
        }
    }
    o_flow(self, first, added, enabling, method);
}
static void (*o_flow_left)(void *, bool, bool, BsMethod *);
static void hk_flow_left(void *self, bool removed, bool disabling, BsMethod *method) {
    void *chosen = bs_alive(g_table.object) ? BS_FIELD(void *, g_table.object, f_selected) : NULL;
    if (chosen) id_of(g_saved.level, BS_FIELD(void *, chosen, f_level_id));
    save();
    o_flow_left(self, removed, disabling, method);
}
static void (*o_packs)(void *, void *, BsMethod *);
static void hk_packs(void *self, void *packs, BsMethod *method) {
    const int category = category_now();
    int n;
    void *const *pack = items_of(packs, &n);
    if (orb_on(&remember) && self == g_lists.object && (category == PACKS || category == OWN_SONGS) && g_saved.pack[0] && !BS_FIELD(void *, self, f_wanted_pack))
        for (int i = 0; pack && i < n; i++) {
            char id[MOST_ID];
            id_of(id, BS_FIELD(void *, pack[i], f_pack_id));
            if (!strcmp(id, g_saved.pack)) { BS_SET(self, f_wanted_pack, BS_FIELD(void *, pack[i], f_pack_id)); break; }
        }
    o_packs(self, packs, method);
}

// ---------------------------------------------------------------- the game's search

static bool g_all_reset;  // Another tab, which has the saved filter. The button that clears the filters clears this one, too.
static void (*o_reset_all)(void *, bool, BsMethod *), (*o_reset)(void *, bool, BsMethod *), (*o_find)(void *, BsMethod *);
static void hk_reset_all(void *self, bool favorites, BsMethod *method) { g_all_reset = true, o_reset_all(self, favorites, method), g_all_reset = false; }
static void hk_reset(void *self, bool favorites, BsMethod *method) {
    if (!g_all_reset) g_filter = ALL_SONGS, close_choices(), write_bar();
    o_reset(self, favorites, method);
}
static void hk_find(void *self, BsMethod *method) {
    enum { HEAD = 0x10 };  // Offsets in a struct count from before it.
    if (orb_on(&owned)) BS_FIELD(bool, self, f_find + f_find_owned - HEAD) = true, BS_FIELD(bool, self, f_find + f_find_other - HEAD) = false;
    o_find(self, method);
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && (*(void **)&il2cpp_class_get_name = orb->runtime("il2cpp_class_get_name")) && (*(void **)&il2cpp_array_element_size = orb->runtime("il2cpp_array_element_size")) && ORB_HAS(option_write);
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
#define X(id, name) ok = ok && (k_##id = bs_class(name));
    CLASSES(X)
#undef X
    if (!ok || !bs_hook(TABLE, "SetData", 4, (void *)hk_set, (void **)&o_set) || !bs_hook(NAV, "SetData", 9, (void *)hk_nav, (void **)&o_nav) || !bs_hook(NAV, "DidActivate", 3, (void *)hk_nav_shown, (void **)&o_nav_shown)
        || !bs_hook(SONGS, "LateUpdate", 0, (void *)hk_late, (void **)&o_late) || !bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click)
        || !bs_hook(VIEW, "RefreshContent", 0, (void *)hk_view, (void **)&o_view) || !bs_hook(FLOW, "DidActivate", 3, (void *)hk_flow, (void **)&o_flow) || !bs_hook(FLOW, "DidDeactivate", 2, (void *)hk_flow_left, (void **)&o_flow_left)
        || !bs_hook(LISTS, "ShowPacksInSecondChildController", 1, (void *)hk_packs, (void **)&o_packs) || !bs_hook("LevelFilter", "FilterLevelByText", 2, (void *)hk_search, (void **)&o_search)
        || !bs_hook("LevelSearchViewController", "ResetAllFilterSettings", 1, (void *)hk_reset_all, (void **)&o_reset_all) || !bs_hook("LevelSearchViewController", "ResetOptionFilterSettings", 1, (void *)hk_reset, (void **)&o_reset)
        || !bs_hook("LevelSearchViewController", "RefreshAsync", 0, (void *)hk_find, (void **)&o_find)) return false;
    load(), g_sort = g_saved.sort, g_filter = g_saved.filter;
    OrbisPthread reader;
    if (scePthreadCreate(&reader, NULL, read_songs, NULL, "BetterSongList") == 0) scePthreadDetach(reader); else read_songs(NULL);
    return true;
}
ORB_MOD("BetterSongList", start, &remember, &fresh, &row, &fast, &search, &owned, &any)
