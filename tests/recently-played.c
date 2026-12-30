// The list of songs and its file, then the category in the game's page.
#define MOD_ID "recently-played"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/recently-played/mod.c"

static int shown_tabs, shown_category = -1, stock_contents, scrolls;
static void *pack_levels, *pack_id;
static void setup(void *self, int selected, void *enabled) { (void)self, (void)selected; shown_tabs = (int)ORB_FIELD(uint64_t, enabled, 0x18); }
static void content(void *self, int category) { (void)self; assert(category >= 0 && category <= 4); shown_category = category, stock_contents++; }
static void *level_of(void *model, void *id) {  // One that was deleted is not found.
    static void *known[2000];
    const char *name = game_text(id);
    int n = atoi(name + 5);
    assert(model && !strncmp(name, "song-", 5));
    if (n == 3) return NULL;
    if (!known[n]) known[n] = game_new("BeatmapLevel"), AT(known[n], "BeatmapLevel", "levelID", void *) = id;
    return known[n];
}
static void new_pack(void *pack, void *id, void *name, void *small, void *cover, void *small_cover, int buy, void *levels, int rating) {
    assert(pack && name == small && cover && cover == small_cover && buy == 7 && rating == 2 && !strcmp(game_text(name), "Recently Played"));
    pack_id = id, pack_levels = levels;
}
static void show_packs(void *self, void *packs) {
    assert(self && ORB_FIELD(uint64_t, packs, 0x18) == 1);
    GAME("HMUI.ScrollView", "ScrollTo", (void *, float, bool, void *), self, 0.f, false, NULL);  // As the game's list does.
}
static void scroll(void *self, float to, bool animated) { (void)self, (void)to, (void)animated; scrolls++; }
static struct vec2 tabs_pivot = { 0, 1 };
static struct vec3 put_at;
static struct vec2 pivot_now(void *tr) { return assert(tr), tabs_pivot; }
static void put_there(void *tr, const struct vec3 *at) { assert(tr), put_at = *at; }
static int selected_tab;
static int get_selected(void *self) { (void)self; return selected_tab; }
static void play(const char *id) {
    void *installer = game_new("GameplayCoreInstaller"), *data = AT(installer, "GameplayCoreInstaller", "_sceneSetupData", void *) = game_new("setup"), *level = AT(data, "GameplayCoreSceneSetupData", "beatmapLevel", void *) = game_new("BeatmapLevel");
    AT(level, "BeatmapLevel", "levelID", void *) = id ? game_string(id) : NULL;
    GAME("GameplayCoreInstaller", "InstallBindings", (void *, void *), installer, NULL);
}
static char listed[400];
static const char *list(void *lists, int category) {
    listed[0] = 0, pack_levels = NULL;
    GAME(LISTS, "UpdateSecondChildControllerContent", (void *, int, void *), lists, category, NULL);
    for (int i = 0; pack_levels && i < (int)ORB_FIELD(uint64_t, pack_levels, 0x18) && i < 20; i++) sprintf(listed + strlen(listed), "%s ", game_text(AT(ITEM(pack_levels, i, void *), "BeatmapLevel", "levelID", void *)) + 5);
    return listed;
}

int main(void) {
    orb = &game_api, game_menus();
    DEF(TABS, "Setup", 2, setup), DEF(LISTS, "UpdateSecondChildControllerContent", 1, content), DEF("BeatmapLevelsModel", "GetBeatmapLevel", 1, level_of), DEF("BeatmapLevelPack", ".ctor", 8, new_pack);
    DEF("UnityEngine.RectTransform", "get_pivot", 0, pivot_now), DEF("UnityEngine.Transform", "set_localPosition_Injected", 1, put_there);
    DEF(LISTS, "ShowPacksInSecondChildController", 1, show_packs), DEF("HMUI.ScrollView", "ScrollTo", 2, scroll), DEF(TABS, "get_selectedLevelCategory", 0, get_selected);
    game_write("recently-played.txt", "song-1\r\nsong-2\n\nsong-3\nthis-name-is-far-too-long-for-a-song-and-was-never-written-by-this-mod-at-all\nsong-1");
    assert(start() && g_count == 4);

    // The tab: once in the list of all, and always among the ones that are shown.
    void *tabs = game_new(TABS), *all = AT(tabs, TABS, "_allLevelCategoryInfos", void *) = game_array(NULL, 4), *enabled = game_array(NULL, 3);
    AT(tabs, TABS, "_levelFilterCategoryIconSegmentedControl", void *) = game_new("icons");
    for (int i = 0; i < 4; i++) AT(ITEM(all, i, void *) = game_new(TAB), TAB, "levelCategory", int) = i + 1;
#define SETUP(list_) GAME(TABS, "Setup", (void *, int, void *, void *), tabs, OURS, list_, NULL)
#define TABS_SHOWN() GAME(TABS, "DidActivate", (void *, bool, bool, bool, void *), tabs, true, true, true, NULL)
    SETUP(enabled), assert(shown_tabs == 4), TABS_SHOWN(), assert(MENU(tabs).w == 0);  // Room enough without your own songs.
    SETUP(game_array(NULL, 4)), assert(shown_tabs == 5), TABS_SHOWN(), assert(MENU(tabs).w == 45 && put_at.x == 45 && put_at.y == -7.5f);
    tabs_pivot = (struct vec2){ 0.5f, 0.5f };  // Opened with four tabs before, as in a room: the game has moved its middle.
    void *second = game_new(TABS);
    AT(second, TABS, "_allLevelCategoryInfos", void *) = all, AT(second, TABS, "_levelFilterCategoryIconSegmentedControl", void *) = game_new("icons");
    GAME(TABS, "Setup", (void *, int, void *, void *), second, OURS, game_array(NULL, 4), NULL), GAME(TABS, "DidActivate", (void *, bool, bool, bool, void *), second, true, true, true, NULL);
    assert(MENU(second).w == 45 && put_at.x == 22.5f && put_at.y == 0);
    void *more = AT(tabs, TABS, "_allLevelCategoryInfos", void *);
    assert(count_of(more) == 5 && ITEM(more, 0, void *) == ITEM(all, 0, void *) && AT(ITEM(more, 4, void *), TAB, "levelCategory", int) == OURS && AT(ITEM(more, 4, void *), TAB, "categoryIcon", void *));

    void *lists = game_new(LISTS), *row = AT(lists, LISTS, "_annotatedBeatmapLevelCollectionsViewController", void *) = menu_new(NULL, NULL), *first = game_new("BeatmapLevelPack");
    AT(lists, LISTS, "_beatmapLevelsModel", void *) = game_new("model"), AT(lists, LISTS, "_selectLevelCategoryViewController", void *) = tabs, AT(lists, LISTS, "_emptyCustomSongListInfoPrefab", void *) = first;
    AT(first, "BeatmapLevelPack", "packID", void *) = game_string("OstVol1"), AT(first, "BeatmapLevelPack", "packBuyOption", int) = 7, AT(first, "BeatmapLevelPack", "contentRating", int) = 2;
    ITEM(AT(lists, LISTS, "_ostBeatmapLevelPacks", void *) = game_array(NULL, 1), 0, void *) = first;
    assert(!strcmp(list(lists, OURS), "1 2 1 ") && !stock_contents && !strcmp(game_text(pack_id), "OstVol1") && !MENU(row).on && AT(lists, LISTS, "_currentNoDataInfoPrefab", void *) == first);
    once.now = 1, assert(!strcmp(list(lists, OURS), "1 2 ")), once.now = 0;
    list(lists, 3), assert(shown_category == 3 && !MENU(row).on), list(lists, 1), assert(MENU(row).on);
    MENU(row).on = false, list(lists, 2), assert(!MENU(row).on);  // Not hidden by this mod.

    // Songs that are played, and coming back to the list.
    scrolls = 0, selected_tab = OURS, play("song-9"), assert(!strncmp(game_option[1], "song-9\nsong-1\n", 14));
#define LISTS_SHOWN(added) GAME(LISTS, "DidActivate", (void *, bool, bool, bool, void *), lists, false, added, false, NULL)
    pack_levels = NULL, LISTS_SHOWN(false), assert(pack_levels && count_of(pack_levels) == 4 && !scrolls);
    pack_levels = NULL, LISTS_SHOWN(true), assert(!pack_levels), selected_tab = 1, LISTS_SHOWN(false), assert(!pack_levels);
    list(lists, OURS), assert(scrolls == 1);
    play(NULL), play(""), play("song-that-has-a-name-of-more-than-sixty-three-characters-0123456789"), play("song\n1"), assert(g_count == 5);
    keep.now = 7;
    for (int i = 0; i < 510; i++) { char id[LONGEST]; snprintf(id, sizeof(id), "song-%d", i + 100); play(id); }
    assert(g_count == MOST && !strcmp(g_played[0], "song-609") && !strcmp(g_played[499], "song-110"));
    load(), assert(g_count == MOST && !strcmp(g_played[499], "song-110"));
    char longest[LONGEST];
    memset(longest, 'x', 63), longest[63] = 0;
    for (int i = 0; i < MOST; i++) play(longest);
    load(), assert(g_count == MOST && !strcmp(g_played[499], longest));  // The longest names fit into the file.
    keep.now = 1, play("song-1"), assert(g_count == 10), keep.now = 0, list(lists, OURS), assert(!g_count && !game_option[1][0] && !count_of(pack_levels)), play("song-1"), assert(!g_count);
    puts("songs, file and category: all good");
}
