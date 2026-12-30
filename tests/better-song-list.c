// The files of the songs, every way to sort and filter, the search, and the page with its buttons.
#define MOD_ID "better-song-list"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/better-song-list/mod.c"
#include "live.h"

#define OWN(n) "bsd_additive_00000000000000000000000" #n
static void write_file(const char *path, const char *text) {
    char folder[200];
    snprintf(folder, sizeof(folder), "%.*s", (int)(strrchr(path, (int)0x2f) - path), path), sceKernelMkdir(folder, 0777);
    const int fd = sceKernelOpen(path, 0x601, 0666);
    assert(fd >= 0 && write(fd, text, strlen(text)) == (ssize_t)strlen(text)), sceKernelClose(fd);
}
static void *level(const char *id, const char *title, const char *artist, const char *mapper, float seconds, float bpm) {
    void *l = game_new("BeatmapLevel"), *mappers = AT(l, "BeatmapLevel", "allMappers", void *) = game_array(NULL, mapper ? 1 : 0);
    AT(l, "BeatmapLevel", "levelID", void *) = game_string(id), AT(l, "BeatmapLevel", "songName", void *) = game_string(title), AT(l, "BeatmapLevel", "songAuthorName", void *) = game_string(artist);
    AT(l, "BeatmapLevel", "songDuration", float) = seconds, AT(l, "BeatmapLevel", "beatsPerMinute", float) = bpm;
    if (mapper) ITEM(mappers, 0, void *) = game_string(mapper);
    return l;
}

// The game's side of the page.
static void *shown, *letters, *selected;
static bool shown_sorted, shown_sort;
static int cell_selected = -1, scrolled = -1, scrolls, first_visible, scroll_place, state_seen;
static void *table_of;
static void set_data(void *table, void *list, void *favorites, bool sorted, bool sort) {
    (void)favorites;
    shown = list, shown_sorted = sorted, shown_sort = sort, table_of = table;
    AT(table, TABLE, "_beatmapLevels", void *) = list, AT(table, TABLE, "_isInitialized", bool) = true;
}
static void nav_data(void *nav, void *pack, bool header, bool practice, void *action, bool sort, void *nothing, int difficulties, void *modes, bool filtered) {
    assert(nav && header && !practice && !action && sort && !nothing && difficulties == 31 && !modes && filtered);
    void *songs = AT(nav, NAV, "_levelCollectionViewController", void *);
    GAME(TABLE, "SetData", (void *, void *, void *, bool, bool, void *), AT(songs, SONGS, "_levelCollectionTableView", void *), AT(pack, "BeatmapLevelPack", "_beatmapLevels", void *), nav, true, false, NULL);
}
static int cell_count(void *cells) { assert(cells); return (int)ORB_FIELD(uint64_t, shown, 0x18); }
static int first_cell(void *cells) { assert(cells); return first_visible; }
static void select_cell(void *cells, int i, bool tells) { assert(cells && !tells); cell_selected = i; }
static void scroll_to(void *cells, int i, int place_, bool animated) { assert(cells); (void)animated; scrolled = i, scroll_place = place_, scrolls++; }
static void set_letters(void *bar, void *data) {
    static void *text[MOST_LETTERS];
    void *list = AT(bar, "HMUI.AlphabetScrollbar", "_texts", void *) = game_new("System.Collections.Generic.List`1"), *all = game_array(NULL, MOST_LETTERS);
    letters = data;
    for (int i = 0; i < MOST_LETTERS; i++) ITEM(all, i, void *) = text[i] = text[i] ? text[i] : game_new("text");
    ORB_FIELD(void *, list, 0x10) = all, ORB_FIELD(int, list, 0x18) = MOST_LETTERS;
}
static struct { void *tmp; char text[100]; } written[60];
static void write_text(void *tmp, void *text) {
    int i = 0;
    while (written[i].tmp && written[i].tmp != tmp) i++;
    assert(i < 60), written[i].tmp = tmp, snprintf(written[i].text, 100, "%s", game_text(text));
}
static const char *says(void *tmp) { for (int i = 0; i < 60; i++) if (written[i].tmp == tmp) return written[i].text; return ""; }
static struct box { float x, y, w, h; } bar_box(void *tr) { assert(tr); return (struct box){ 0, 0, 5, 40 }; }
static float left_side;
static void set_left(void *tr, struct pair p) { (void)tr; left_side = p.x; }
static struct pair get_place(void *o) { return (struct pair){ MENU(o).x, MENU(o).y }; }
static struct pair get_size(void *o) { return (struct pair){ MENU(o).w, MENU(o).h }; }
static struct pair no_anchor(void *o) { (void)o; return (struct pair){ 0.1f, 0.2f }; }
static void *menu_parent(void *o) { return MENU(o).parent; }
static void select_level(void *table, void *l) { assert(table == table_of && l); selected = l; }
static int tab;
static int get_tab(void *self) { (void)self; return tab; }
static void *all_levels[16];
static void *level_of(void *model, void *id) {
    char want[80];
    assert(model), strcpy(want, game_text(id));
    for (int i = 0; i < 16 && all_levels[i]; i++) if (!strcmp(game_text(AT(all_levels[i], "BeatmapLevel", "levelID", void *)), want)) return all_levels[i];
    return NULL;
}
static void *all_songs, *dice_nav;
static bool songs_come_later;
static int tabs_shown;
static void show_tab(void *self, int category) {  // The game opens the pack that is asked for.
    assert(category == OWN_SONGS && !strcmp(game_text(AT(self, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *)), g_all_own));
    tabs_shown++;
    if (songs_come_later) return;
    AT(self, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *) = NULL;
    GAME(NAV, "SetData", (void *, void *, bool, bool, void *, bool, void *, int, void *, bool, void *), dice_nav, all_songs, true, false, NULL, true, NULL, 31, NULL, true, NULL);
}
static void select_tab(void *icons, int at) { assert(icons && at == 1), tab = OWN_SONGS; }  // The game's own tabs are 1, 2, 3 and 4.
static bool favorite;
static bool is_favorite(void *data, void *l) { assert(data && l); return favorite; }
static void packs_shown(void *self, void *packs) { (void)self, (void)packs; }
static void flow(void *self, bool first, bool added, bool enabling) { (void)first, (void)added, (void)enabling; void *s = AT(self, FLOW, "_startState", void *); state_seen = s ? AT(s, STATE, "levelCategory", int) : 0; }
static bool found_owned, found_other;
static void find(void *self) { void *f = (char *)&AT(self, "LevelSearchViewController", "_currentSearchFilter", char) - 0x10; found_owned = AT(f, "LevelFilter", "songOwned", bool), found_other = AT(f, "LevelFilter", "songNotOwned", bool); }
static void reset_all(void *self, bool f) { GAME("LevelSearchViewController", "ResetOptionFilterSettings", (void *, bool, void *), self, f, NULL); }
static float jump_speed(int difficulty, float speed, bool quick) { assert(difficulty == 4 && !quick); return speed; }
static void *basic;
static void *basic_of(void *l, void *mode, int difficulty) { assert(l && mode && difficulty == 4); return basic; }
static void *above(void *o, void *type, bool all) { assert(o && all); static void *hint; return strstr(type, "Localized") ? NULL : hint ? hint : (hint = game_new("HMUI.HoverHint")); }

static char listed[300];
static const char *titles(void) {
    listed[0] = 0;
    for (int i = 0; i < (int)ORB_FIELD(uint64_t, shown, 0x18); i++) sprintf(listed + strlen(listed), "%s ", game_text(AT(ITEM(shown, i, void *), "BeatmapLevel", "songName", void *)));
    return listed;
}
static const char *sides(void) {
    static char out[300];
    out[0] = 0;
    for (int i = 0; i < (int)ORB_FIELD(uint64_t, letters, 0x18); i++) {
        void *list = AT(AT(table_of, TABLE, "_alphabetScrollbar", void *), "HMUI.AlphabetScrollbar", "_texts", void *);
        sprintf(out + strlen(out), "%s@%d ", says(ITEM(ORB_FIELD(void *, list, 0x10), i, void *)), AT(ITEM(letters, i, void *), "AlphabetScrollInfo/Data", "cellIdx", int));
    }
    return out;
}
static void click(void *button) { assert(button); GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), button, NULL, NULL); }
static const char *sorted_by(int sort) { letters = game_array(NULL, 0), click(g_bar.sort.button), assert(g_bar.open == OF_SORT && MENU(g_bar.panel).on), click(g_bar.choice[sort].button), assert(!g_bar.open && !MENU(g_bar.panel).on); return titles(); }
static const char *filtered_by(int filter) { click(g_bar.filter.button), assert(g_bar.open == OF_FILTER), click(g_bar.choice[filter].button); return titles(); }

static void *search_for(const char *a, const char *b, void *levels) {
    void *terms = game_array(NULL, b ? 2 : 1);
    ITEM(terms, 0, void *) = game_string(a);
    if (b) ITEM(terms, 1, void *) = game_string(b);
    shown = game_array(NULL, 0);
    void *found = ((void *(*)(void *, void *, void *))game_code("LevelFilter", "FilterLevelByText"))(levels, terms, NULL);
    if (found) { const int n = ORB_FIELD(int, found, 0x18); shown = game_array(NULL, (uintptr_t)n); memcpy(&ITEM(shown, 0, void *), &ITEM(ORB_FIELD(void *, found, 0x10), 0, void *), (size_t)n * 8); }
    return found;
}

int main(void) {
    assert(mkdtemp(disk));
    orb = &game_api, game_menus(), module_symbol = live_symbol;
    DEF(TABLE, "SetData", 4, set_data), DEF(NAV, "SetData", 9, nav_data), DEF("HMUI.TableView", "get_numberOfCells", 0, cell_count), DEF("HMUI.TableView", "GetMinVisibleIdx", 0, first_cell), DEF("HMUI.TableView", "SelectCellWithIdx", 2, select_cell);
    DEF("HMUI.TableView", "ScrollToCellWithIdx", 3, scroll_to), DEF("HMUI.AlphabetScrollbar", "SetData", 1, set_letters), DEF("TMPro.TMP_Text", "set_text", 1, write_text), DEF("UnityEngine.RectTransform", "get_rect", 0, bar_box);
    DEF("UnityEngine.RectTransform", "set_offsetMin", 1, set_left), DEF("UnityEngine.RectTransform", "get_anchoredPosition", 0, get_place), DEF("UnityEngine.RectTransform", "get_sizeDelta", 0, get_size);
    DEF("UnityEngine.RectTransform", "get_anchorMin", 0, no_anchor), DEF("UnityEngine.RectTransform", "get_anchorMax", 0, no_anchor), DEF("UnityEngine.Transform", "get_parent", 0, menu_parent), DEF(TABLE, "SelectLevel", 1, select_level);
    DEF("SelectLevelCategoryViewController", "get_selectedLevelCategory", 0, get_tab), DEF("BeatmapLevelsModel", "GetBeatmapLevel", 1, level_of), DEF("PlayerData", "IsLevelUserFavorite", 1, is_favorite), DEF(LISTS, "UpdateSecondChildControllerContent", 1, show_tab), DEF("HMUI.SegmentedControl", "SelectCellWithNumber", 1, select_tab), DEF(LISTS, "ShowPacksInSecondChildController", 1, packs_shown);
    DEF(FLOW, "DidActivate", 3, flow), DEF("LevelSearchViewController", "RefreshAsync", 0, find), DEF("LevelSearchViewController", "ResetAllFilterSettings", 1, reset_all), DEF("BeatmapDifficultyMethods", "NoteJumpMovementSpeed", 3, jump_speed);
    DEF("BeatmapLevel", "GetDifficultyBeatmapData", 2, basic_of), DEF("UnityEngine.Component", "GetComponentInParent", 2, above);

    // Files: a ranked map, one with a requirement, one that is no JSON, and things that are no songs.
    sceKernelMkdir("/data", 0777), sceKernelMkdir("/data/orbeats", 0777), sceKernelMkdir(SONG_FILES, 0777), sceKernelMkdir(SONG_FILES "/other-media", 0777);
    write_file(SONG_FILES "/" OWN(1) "-media/map-info.json", "{\"uploaded\":\"2021-05-16T10:20:30.123Z\",\"ranked\":true,\"blRanked\":true,\"versions\":[{\"diffs\":[{\"characteristic\":\"Standard\",\"difficulty\":\"ExpertPlus\",\"stars\":7.5,\"blStars\":8.25},"
        "{\"characteristic\":\"Standard\",\"difficulty\":\"Hard\",\"stars\":2.5},{\"characteristic\":\"OneSaber\",\"difficulty\":\"Expert\",\"stars\":9}]}]}");
    write_file(SONG_FILES "/" OWN(2) "-media/map-info.json", "{\"uploaded\":\"2024-12-31T23:59:59Z\",\"blQualified\":true,\"versions\":[{\"diffs\":[{\"characteristic\":\"Standard\",\"difficulty\":\"ExpertPlus\",\"stars\":0,\"blStars\":3}]}],"
        "\"songcore\":{\"characteristics\":{\"Standard\":{\"difficulties\":{\"Easy\":{\"requirements\":[]},\"ExpertPlus\":{\"requirements\":[\"Noodle Extensions\"]}}}}}}");
    write_file(SONG_FILES "/" OWN(3) "-media/map-info.json", "{ not a map");
    game_write("better-song-list.txt", "BPM\nPlayed\nup\n9\nsome-pack\n" OWN(1) "\n");
    no_thread = true, assert(start()), assert(g_songs_read && g_songs == 3 && g_saved.sort == BY_BPM && g_saved.filter == PLAYED && g_saved.reversed && g_saved.category == 9 && !strcmp(g_saved.pack, "some-pack"));
    const struct song *one = song_of(game_string(OWN(1))), *two = song_of(game_string(OWN(2))), *three = song_of(game_string(OWN(3)));
    assert(one->uploaded == 1621160430 && one->ranked[SS] && one->ranked[BL] && one->stars[SS][4] == 7.5f && one->stars[BL][4] == 8.25f && one->stars[SS][3] == 0 && one->least[SS] == 2.5f && one->most[SS] == 9 && !one->needs && one->installed > 1600000000);
    assert(two->uploaded == 1735689599 && two->needs && two->qualified[BL] && !two->ranked[SS] && two->most[SS] == 0 && !three->known && three->installed && !song_of(game_string("OstLevel")) && !song_of(NULL));
    assert(!date_of("yesterday") && !date_of("2021-13-01T00:00:00Z") && date_of("2000-02-29T00:00:00Z") == 951782400);
    g_song[0].installed = 1735000000, g_song[1].installed = 1700000000, g_song[2].installed = 1735600000, date_now = 1735700000;
    g_saved.sort = BY_DEFAULT, g_saved.filter = ALL_SONGS, g_saved.reversed = false;

    // The page.
    void *lists = game_new(LISTS), *tabs = AT(lists, LISTS, "_selectLevelCategoryViewController", void *) = game_new("tabs"), *nav = game_new(NAV), *songs = game_new(SONGS), *table = game_new(TABLE), *cells = game_new("HMUI.TableView");
    void *infos = AT(tabs, "SelectLevelCategoryViewController", "_levelCategoryInfos", void *) = game_array(game_class("LevelCategoryInfo"), 4);
    for (int i = 0; i < 4; i++) AT(ITEM(infos, i, void *) = game_new("info"), "SelectLevelCategoryViewController/LevelCategoryInfo", "levelCategory", int) = i + 1;
    AT(tabs, "SelectLevelCategoryViewController", "_levelFilterCategoryIconSegmentedControl", void *) = game_new("icons"), AT(lists, LISTS, "_beatmapLevelsModel", void *) = game_new("model");
    void *page = menu_new(NULL, NULL), *outer = menu_new(page, NULL), *holder = menu_new(outer, NULL), *bar = menu_new(table, NULL), *up = menu_new(bar, NULL);
    MENU(nav).parent = page, MENU(songs).parent = outer, MENU(table).parent = songs, MENU(cells).parent = holder;
    AT(nav, NAV, "_levelCollectionViewController", void *) = songs, AT(songs, SONGS, "_levelCollectionTableView", void *) = table, AT(table, TABLE, "_tableView", void *) = cells, AT(table, TABLE, "_alphabetScrollbar", void *) = menu_new(table, NULL);
    void *scroll_view = AT(cells, "HMUI.TableView", "_scrollView", void *) = game_new("HMUI.ScrollView"), *detail = AT(nav, NAV, "_levelDetailViewController", void *) = game_new("detail"), *view = AT(detail, "StandardLevelDetailViewController", "_standardLevelDetailView", void *) = game_new(VIEW);
    AT(scroll_view, "HMUI.ScrollView", "_pageUpButton", void *) = up, AT(view, VIEW, "_practiceButton", void *) = menu_new(page, NULL);
    void *flows = game_new("SoloFreePlayFlowCoordinator"), *selection = AT(flows, FLOW, "levelSelectionNavigationController", void *) = game_new("selection"), *player = AT(songs, SONGS, "_playerDataModel", void *) = AT(flows, FLOW, "playerDataModel", void *) = game_new("PlayerDataModel");
    AT(selection, "LevelSelectionNavigationController", "_levelFilteringNavigationController", void *) = lists;
    void *data = AT(player, "PlayerDataModel", "_playerData", void *) = game_new("PlayerData"), *stats = AT(data, "PlayerData", "<levelsStatsData>k__BackingField", void *) = game_new("Dictionary"), *entries = ORB_FIELD(void *, stats, 0x18) = game_array(game_class("Entry"), 20);
    ORB_FIELD(int, stats, 0x20) = 3;
    static const char *const scores[3] = { OWN(2), "Ost", OWN(1) };
    for (int i = 0; i < 3; i++) {  // The second one was removed, and the last one was only started.
        char *entry = (char *)entries + 0x20 + 40 * i;
        void *stat = ORB_FIELD(void *, entry, 32) = game_new("PlayerLevelStatsData");
        AT(stat, "PlayerLevelStatsData", "_levelID", void *) = game_string(scores[i]), AT(stat, "PlayerLevelStatsData", "_validScore", bool) = i < 2, ORB_FIELD(int, entry, 0) = i == 1 ? -1 : 77;
    }
    void *pack = game_new("BeatmapLevelPack"), *all = AT(pack, "BeatmapLevelPack", "_beatmapLevels", void *) = game_array(game_class("BeatmapLevel"), 5);
    AT(pack, "BeatmapLevelPack", "packID", void *) = game_string(g_all_own);
    void *b = all_levels[0] = level(OWN(1), "beta", "Zed", "Mia", 200, 180), *a = all_levels[1] = level(OWN(2), "Alpha", "", "Bob", 45, 90), *c = all_levels[2] = level(OWN(3), "Gamma", "abel", NULL, 100, 128);
    void *d = all_levels[3] = level("OstOne", "delta", "Abel", "zoe", 125, 180), *e = all_levels[4] = level("OstTwo", "42", "", NULL, 100, 0);
    for (int i = 0; i < 5; i++) ITEM(all, i, void *) = all_levels[i];
#define OPEN(pack_) GAME(NAV, "SetData", (void *, void *, bool, bool, void *, bool, void *, int, void *, bool, void *), nav, pack_, true, false, NULL, true, NULL, 31, NULL, true, NULL)
#define SHOWN() GAME(NAV, "DidActivate", (void *, bool, bool, bool, void *), nav, true, true, false, NULL)
#define FRAME() GAME(SONGS, "LateUpdate", (void *, void *), songs, NULL)
    tab = OWN_SONGS;
    GAME(FLOW, "DidActivate", (void *, bool, bool, bool, void *), flows, true, true, false, NULL), assert(!state_seen);  // Nothing useful was saved.
    OPEN(pack), assert(shown == all && shown_sorted && !shown_sort);  // As the game has it.
    SHOWN(), assert(!g_bar.page), FRAME(), assert(g_bar.page == page && MENU(g_bar.sort.go).parent == page && MENU(g_bar.sort.go).on && !MENU(g_bar.panel).on && MENU(g_scroll.button[3].go).on && MENU(g_bar.panel).sprite);
    assert(!strcmp(says(g_bar.sort.label), "Sort: Default") && !strcmp(says(g_bar.filter.label), "Filter: All") && MENU(outer).w == 4 && MENU(holder).w == -2);
    const int made = menu_count;
    SHOWN(), FRAME(), assert(menu_count == made && MENU(outer).w == 4);  // Only once.

    // Sorting, and the texts at the side.
    AT(table, TABLE, "_selectedBeatmapLevel", void *) = b, AT(table, TABLE, "_showLevelPackHeader", bool) = true;
    assert(!strcmp(sorted_by(BY_TITLE), "42 Alpha beta delta Gamma ") && !strcmp(sides(), "4@1 A@2 B@3 D@4 G@5 ") && !shown_sorted && !shown_sort && left_side == 6 && cell_selected == 3 && scrolled == 3 && scroll_place == 1 && !strcmp(says(g_bar.sort.label), "Sort: Song Name"));
    assert(ITEM(all, 0, void *) == b);  // The pack keeps its own order.
    assert(!strcmp(sorted_by(BY_ARTIST), "delta Gamma Alpha beta 42 ") && !strcmp(sides(), "A@1 B@3 Z@4 "));
    assert(!strcmp(sorted_by(BY_MAPPER), "Alpha beta delta 42 Gamma "));
    assert(!strcmp(sorted_by(BY_INSTALLED), "Alpha beta Gamma delta 42 ") && !strcmp(sides(), "13 M@1 <1 M@2 "));
    assert(!strcmp(sorted_by(BY_UPLOADED), "beta Alpha Gamma delta 42 ") && !strcmp(sides(), "Q2 21@1 Q4 24@2 "));
    assert(!strcmp(sorted_by(BY_LENGTH), "Alpha Gamma 42 delta beta ") && !strcmp(sides(), "<1@1 2@2 3@5 "));
    assert(!strcmp(sorted_by(BY_BPM), "Alpha Gamma beta delta 42 ") && !strcmp(sides(), "90@1 128@2 180@3 "));
    assert(!strcmp(sorted_by(BY_BL), "Alpha beta Gamma delta 42 ") && !strcmp(sides(), "3.0@1 8.2@2 N/A@3 "));
    assert(!strcmp(sorted_by(BY_SS), "beta Alpha Gamma delta 42 ") && !strcmp(sides(), "2.5@1 N/A@2 "));
    click(g_bar.way.button), titles(), assert(g_saved.reversed && !strcmp(listed, "beta Alpha Gamma delta 42 ") && !strcmp(sides(), "9.0@1 N/A@2 "));  // Now the hardest one.
    assert(!strcmp(sorted_by(BY_TITLE), "Gamma delta beta Alpha 42 "));
    assert(strstr(game_option[1], "Song Name\nAll\nup\n2\n") == game_option[1]);
    click(g_bar.way.button), sorted_by(BY_DEFAULT), assert(shown == all && shown_sorted), click(g_bar.way.button), assert(!g_saved.reversed);

    // Filters.
    assert(!strcmp(filtered_by(PLAYED), "Alpha ") && !strcmp(filtered_by(UNPLAYED), "beta Gamma delta 42 ") && !strcmp(filtered_by(NEEDS_MODS), "Alpha ") && !strcmp(filtered_by(NEEDS_NOTHING), "beta Gamma delta 42 "));
    assert(!strcmp(filtered_by(SS_RANKED), "beta ") && !strcmp(filtered_by(BL_RANKED), "beta ") && !strcmp(filtered_by(BL_QUALIFIED), "Alpha ") && !strcmp(filtered_by(UNRANKED), "Alpha ") && shown_sorted);
    ORB_FIELD(int, stats, 0x20) = 0, MENU(AT(table, TABLE, "_alphabetScrollbar", void *)).on = true, assert(!strcmp(filtered_by(PLAYED), "") && !MENU(AT(table, TABLE, "_alphabetScrollbar", void *)).on);
    sorted_by(BY_TITLE), filtered_by(NEEDS_NOTHING), assert(!strcmp(titles(), "42 beta delta Gamma "));
    void *find_page = game_new("LevelSearchViewController");
    GAME("LevelSearchViewController", "ResetAllFilterSettings", (void *, bool, void *), find_page, false, NULL), assert(g_filter == NEEDS_NOTHING);
    GAME("LevelSearchViewController", "ResetOptionFilterSettings", (void *, bool, void *), find_page, false, NULL), assert(g_filter == ALL_SONGS && !strcmp(says(g_bar.filter.label), "Filter: All"));
    GAME("LevelSearchViewController", "RefreshAsync", (void *, void *), find_page, NULL), assert(!found_owned);
    owned.now = 1, GAME("LevelSearchViewController", "RefreshAsync", (void *, void *), find_page, NULL), assert(found_owned && !found_other);

    // A playlist has an order of its own. The saved one comes back.
    void *playlist = game_new("BeatmapLevelPack"), *few = AT(playlist, "BeatmapLevelPack", "_beatmapLevels", void *) = game_array(game_class("BeatmapLevel"), 2);
    AT(playlist, "BeatmapLevelPack", "packID", void *) = game_string("bsd_pack_7"), ITEM(few, 0, void *) = c, ITEM(few, 1, void *) = a;
    OPEN(playlist), assert(shown == few && !strcmp(says(g_bar.sort.label), "Sort: Default") && g_saved.sort == BY_TITLE);
    sorted_by(BY_LENGTH), assert(!strcmp(titles(), "Alpha Gamma ")), OPEN(playlist), assert(g_sort == BY_LENGTH);  // Until another one is opened.
    sorted_by(BY_TITLE), OPEN(pack), assert(!strcmp(titles(), "42 beta delta Gamma ") && g_filter == NEEDS_NOTHING);
    filtered_by(ALL_SONGS), fresh.now = 0, OPEN(playlist), assert(g_sort == BY_TITLE), fresh.now = 1;

    // The same list keeps its place, another one starts at the top.
    first_visible = 2, OPEN(pack), scrolled = -1, OPEN(pack), assert(scrolled == 2 && scroll_place == 0), scrolled = -1, OPEN(playlist), assert(scrolled == -1);
    OPEN(pack), first_visible = 0;
    click(g_scroll.button[2].button), assert(scrolled == 4), click(g_scroll.button[1].button), assert(scrolled == 0), first_visible = 4, click(g_scroll.button[0].button), assert(scrolled == 3), click(g_scroll.button[3].button), assert(scrolled == 4);
    filtered_by(SS_RANKED), click(g_bar.dice.button), assert(selected == b), filtered_by(ALL_SONGS);
    const struct button *const every = (const struct button *)&g_bar.sort;
    for (int i = 0; i < 4 + MOST_CHOICES; i++) assert(game_kept(every[i].button) && game_kept(every[i].go) && (!every[i].label || game_kept(every[i].label)));
    assert(game_kept(g_bar.page) && game_kept(g_bar.panel) && game_kept(g_scroll.table) && game_kept(g_scroll.button[3].go));
    fast.now = 0, SHOWN(), FRAME(), assert(!MENU(g_scroll.button[0].go).on);

    // Until the files are read, the list is the game's own.
    g_songs_read = false, sorted_by(BY_SS), assert(shown == AT(pack, "BeatmapLevelPack", "_beatmapLevels", void *) && g_waits), FRAME(), assert(g_waits), g_songs_read = true, FRAME(), assert(!g_waits && !strcmp(titles(), "beta Alpha Gamma delta 42 "));
    sorted_by(BY_DEFAULT);

    // A song that was installed while the game runs has its place at once. The others are not read again.
    const int64_t date = g_song[1].installed;
    write_file(SONG_FILES "/" OWN(0) "-media/map-info.json", "{\"uploaded\":\"2022-01-01T00:00:00Z\",\"versions\":[{\"diffs\":[]}]}"), OPEN(pack), assert(g_songs == 3 && !song_of(game_string(OWN(0))));
    songs_added = 1, OPEN(pack), assert(g_songs == 4 && song_of(game_string(OWN(0))) == g_song && g_song->uploaded == 1640995200 && song_of(game_string(OWN(2)))->installed == date), OPEN(pack), assert(g_songs == 4);

    // Search.
    void *levels = game_new("System.Collections.Generic.List`1");
    ORB_FIELD(void *, levels, 0x10) = all, ORB_FIELD(int, levels, 0x18) = 5;
    AT(d, "BeatmapLevel", "songSubName", void *) = game_string("(Don't Stop)"), AT(e, "BeatmapLevel", "songSubName", void *) = game_string("alphabet song");
    search_for("ALPHA", NULL, levels), assert(!strcmp(titles(), "Alpha 42 "));
    search_for("mia", "beta", levels), assert(!strcmp(titles(), "beta ")), search_for("dont", NULL, levels), assert(!strcmp(titles(), "delta ")), search_for("beta", "bob", levels), assert(!strcmp(titles(), ""));
    assert(ORB_FIELD(int, levels, 0x18) == 5 && !search_for("!?", NULL, levels)), search.now = 0, assert(!search_for("alpha", NULL, levels)), search.now = 1;  // The game's own answers.

    // Back to the last song, in the order that was saved.
    GAME(FLOW, "DidDeactivate", (void *, bool, bool, void *), flows, true, false, NULL), assert(strstr(game_option[1], "\n2\nbsd_additive_stock_proof_v1\n" OWN(1) "\n"));
    load(), assert(!strcmp(g_saved.level, OWN(1)) && g_saved.category == OWN_SONGS);
#define FLOW_SHOWN(flow_, added_) GAME(FLOW, "DidActivate", (void *, bool, bool, bool, void *), flow_, false, added_, false, NULL)
    FLOW_SHOWN(flows, true);
    void *state = AT(flows, FLOW, "_startState", void *);
    assert(state_seen && ORB_FIELD(int, &AT(state, STATE, "levelCategory", int), 4) == OWN_SONGS && AT(state, STATE, "beatmapLevel", void *) == b);
    FLOW_SHOWN(flows, true), assert(AT(flows, FLOW, "_startState", void *) != state);  // An older one of ours is replaced, one of the game is not.
    AT(flows, FLOW, "_startState", void *) = state, FLOW_SHOWN(flows, true), assert(AT(flows, FLOW, "_startState", void *) == state);
    AT(flows, FLOW, "_startState", void *) = NULL, FLOW_SHOWN(flows, false), assert(!state_seen), strcpy(g_saved.level, "gone"), FLOW_SHOWN(flows, true), assert(!state_seen);
    strcpy(g_saved.level, OWN(2)), g_saved.category = FAVORITES, FLOW_SHOWN(flows, true), state = AT(flows, FLOW, "_startState", void *), assert(ORB_FIELD(int, &AT(state, STATE, "levelCategory", int), 4) == EVERYTHING);
    favorite = true, FLOW_SHOWN(flows, true), state = AT(flows, FLOW, "_startState", void *), assert(ORB_FIELD(int, &AT(state, STATE, "levelCategory", int), 4) == FAVORITES), AT(flows, FLOW, "_startState", void *) = NULL;
    void *online = game_new("MultiplayerLevelSelectionFlowCoordinator");
    AT(online, FLOW, "levelSelectionNavigationController", void *) = selection, FLOW_SHOWN(online, true), assert(!state_seen);
    void *packs = game_array(game_class("BeatmapLevelPack"), 2);
    ITEM(packs, 0, void *) = pack, ITEM(packs, 1, void *) = playlist, strcpy(g_saved.pack, "bsd_pack_7");
#define PACKS_SHOWN() (AT(lists, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *) = NULL, GAME(LISTS, "ShowPacksInSecondChildController", (void *, void *, void *), lists, packs, NULL), game_text(AT(lists, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *)))
    assert(!strcmp(PACKS_SHOWN(), "bsd_pack_7")), strcpy(g_saved.pack, "gone"), assert(!*PACKS_SHOWN()), tab = 5, strcpy(g_saved.pack, "bsd_pack_7"), assert(!*PACKS_SHOWN());

    // The dice: from any tab and any playlist to all of your songs, unless that is turned off. Not the song that is chosen already.
#define FRAMES(n) ({ for (int f_ = 0; f_ < (n); f_++) FRAME(); })
#define CHOSEN AT(table_of, TABLE, "_selectedBeatmapLevel", void *)
#define TAB_BEFORE AT(tabs, "SelectLevelCategoryViewController", "_prevSelectedLevelCategory", int)
    static const int tabs_[] = { OWN_SONGS, PACKS, FAVORITES, EVERYTHING, 5 };
    all_songs = pack, dice_nav = nav, CHOSEN = NULL;
    for (int i = 0, seen = 0; i < 300 || (assert(seen == 31), 0); i++) {
        tab = TAB_BEFORE = tabs_[i % 5], songs_come_later = i % 3 == 0, tabs_shown = 0;
        OPEN(playlist), selected = NULL, click(g_bar.dice.button);
        assert(!selected && tab == OWN_SONGS && TAB_BEFORE == OWN_SONGS && tabs_shown == 1);
        if (songs_come_later) FRAMES(100), assert(!selected), AT(lists, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *) = NULL, OPEN(pack);
        FRAMES(DICE_REST - 1), assert(!selected), FRAME(), assert(selected && !strcmp(g_saved.pack, g_all_own));
        void *const five[] = { a, b, c, d, e };
        for (int k = 0; k < 5; k++) seen |= (selected == five[k]) << k;
        selected = NULL, FRAMES(20), assert(!selected);  // Once.
    }
    tabs_shown = 0, click(g_bar.dice.button), assert(selected && !tabs_shown);  // They are there already.
    songs_come_later = true, tab = PACKS, OPEN(playlist), selected = NULL, click(g_bar.dice.button), tab = PACKS, OPEN(playlist), FRAME(), tab = OWN_SONGS, OPEN(pack), FRAMES(20), assert(!selected);  // You went back in between.
    tab = PACKS, OPEN(playlist), click(g_bar.dice.button), FRAMES(DICE_WAIT), OPEN(pack), FRAMES(20), assert(!selected);  // They never came.
    songs_come_later = false, AT(lists, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *) = NULL;
    AT(ITEM(infos, 1, void *), "SelectLevelCategoryViewController/LevelCategoryInfo", "levelCategory", int) = 9, tab = PACKS, OPEN(playlist), click(g_bar.dice.button), assert((selected == a || selected == c) && tab == PACKS);  // No tab for them.
    AT(ITEM(infos, 1, void *), "SelectLevelCategoryViewController/LevelCategoryInfo", "levelCategory", int) = OWN_SONGS, tab = OWN_SONGS;
    any.now = 0, OPEN(playlist), selected = NULL, click(g_bar.dice.button), assert((selected == a || selected == c) && !strcmp(g_saved.pack, "bsd_pack_7"));
    for (int i = 0; i < 50; i++) { void *now = CHOSEN = selected; click(g_bar.dice.button), assert(selected != now); }
    CHOSEN = NULL, any.now = 1, OPEN(pack);

    // More about a song.
    void *panel = AT(view, VIEW, "_levelParamsPanel", void *) = menu_new(view, NULL), *mode = game_new("mode"), *key = &AT(view, VIEW, "<beatmapKey>k__BackingField", char);
    static const char *const number[4] = { "_notesPerSecondText", "_notesCountText", "_obstaclesCountText", "_bombsCountText" };
    void *copied = game_new("copy");
    for (int i = 0; i < 4; i++) AT(panel, NUMBERS, number[i], void *) = menu_new(menu_new(panel, NULL), NULL);
    (void)copied, basic = game_new("BeatmapBasicData"), AT(basic, "BeatmapBasicData", "noteJumpMovementSpeed", float) = 18, AT(mode, "BeatmapCharacteristicSO", "_serializedName", void *) = game_string("Standard");
    ORB_FIELD(void *, key, 0) = mode, ORB_FIELD(int, key, 8) = 4, AT(view, VIEW, "_beatmapLevel", void *) = b, MENU(panel).y = 10;
#define VIEW_SHOWN() GAME(VIEW, "RefreshContent", (void *, void *), view, NULL)
    VIEW_SHOWN(), assert(g_row.go && MENU(g_row.go).on && MENU(panel).y == 13.5f && MENU(g_row.go).y == 9);
    for (int i = 0; i < 4; i++) g_row.cell[i] = game_new("cell");  // A copy here has no parts of its own.
    VIEW_SHOWN(), assert(!strcmp(says(g_row.cell[PP]), "408 <size=2.5>(96.9%)</size>") && !strcmp(says(g_row.cell[STARS]), "7.5") && !strcmp(says(g_row.cell[SPEED]), "18.0") && !strcmp(says(g_row.cell[AGE]), "43"));
    row.now = 2, VIEW_SHOWN(), assert(!strcmp(says(g_row.cell[PP]), "?") && !strcmp(says(g_row.cell[STARS]), "8.2"));
    AT(mode, "BeatmapCharacteristicSO", "_serializedName", void *) = game_string("OneSaber"), VIEW_SHOWN(), assert(!strcmp(says(g_row.cell[STARS]), "-")), AT(view, VIEW, "_beatmapLevel", void *) = d, VIEW_SHOWN(), assert(!strcmp(says(g_row.cell[STARS]), "?") && !strcmp(says(g_row.cell[AGE]), "?"));
    row.now = 0, VIEW_SHOWN(), assert(!MENU(g_row.go).on && MENU(panel).y == 10);
    assert(part_of_pp(0) == 0 && part_of_pp(1) == 7 && part_of_pp(0.95f) > 0.999f && part_of_pp(0.95f) < 1.001f);

    // Many songs: the texts at the side are spread evenly.
    static struct letter side[MOST_LETTERS];
    for (int i = 0; i < 100; i++) g_key[i] = (struct key){ .number = 60 + i };
    assert(letters_of(side, 100, BY_BPM, 0) == 28 && !strcmp(side[0].text, "60") && !strcmp(side[27].text, "159") && side[27].at == 99 && letters_of(side, 1, BY_BPM, 0) == 0);
    puts("files, order, filters, search and page: all good");
}
