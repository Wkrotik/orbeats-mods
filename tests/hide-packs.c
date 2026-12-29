// Only packs of the game can be hidden, the list is never empty, and the choice is kept.
#define MOD_ID "hide-packs"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/hide-packs/mod.c"
static void *listed;
static int again;
static void show_packs(void *lists, void *packs) { assert(lists), listed = packs; }
static void show_again(void *lists, int category) { assert(lists && category == 3), again++; }
static int category_of(void *tabs) { return assert(tabs), 3; }
static void *text_now;
static void set_text(void *label, void *text) { assert(label), text_now = text; }
static void *packs[4], *lists, *page, *songs;
static void open_songs(void *self, void *pack, bool header, bool practice, void *action, bool sort, void *nothing, int difficulties, void *modes, bool filtered) {
    assert(self == songs && (!pack || pack == packs[0] || pack == packs[1] || pack == packs[2] || pack == packs[3]) && header && !practice && !action && sort && !nothing && difficulties == 31 && !modes && filtered);
}
static void *array(int from, int n) { void *a = game_array(game_class("BeatmapLevelPack"), (uintptr_t)n); for (int i = 0; i < n; i++) ITEM(a, i, void *) = packs[from + i]; return a; }
static int shown_of(void *list) { GAME(LISTS, "ShowPacksInSecondChildController", (void *, void *, const void *), lists, list, NULL); return ORB_FIELD(int, listed, 0x18); }
int main(void) {
    orb = &game_api, game_menus();
    DEF(LISTS, "ShowPacksInSecondChildController", 1, show_packs), DEF(LISTS, "UpdateSecondChildControllerContent", 1, show_again), DEF(SONGS, "SetData", 9, open_songs), DEF("SelectLevelCategoryViewController", "get_selectedLevelCategory", 0, category_of), DEF("TMPro.TMP_Text", "set_text", 1, set_text);
    snprintf(game_option[0], sizeof(game_option[0]), FILE_NAME), snprintf(game_option[1], sizeof(game_option[1]), "OstVol2\r\n\nOstVol2\nGone");
    assert(start() && g_count == 2);
    static const char *const ids[] = { "OstVol1", "OstVol2", "Extras", "orbeats_1" };
    for (int i = 0; i < 4; i++) packs[i] = game_new("BeatmapLevelPack"), ORB_FIELD(void *, packs[i], f_pack_id) = game_string(ids[i]);
    lists = game_new(LISTS), page = game_new(PAGE), songs = ORB_FIELD(void *, page, f_songs) = game_new(SONGS);
    void *detail = ORB_FIELD(void *, songs, f_detail) = game_new("detail"), *view = ORB_FIELD(void *, detail, f_view) = game_new("view");
    ORB_FIELD(void *, lists, f_official) = array(0, 3), ORB_FIELD(bool, lists, f_active) = true;
    void *tabs = ORB_FIELD(void *, lists, f_categories) = game_new("tabs");
    ORB_FIELD(void *, tabs, f_shown_tabs) = tabs;
    assert(shown_of(array(0, 4)) == 3 && ITEM(listed, 0, void *) == packs[0] && ITEM(listed, 1, void *) == packs[2] && ITEM(listed, 2, void *) == packs[3]);
    assert(shown_of(array(1, 1)) == 1);  // The only one stays.
    all.now = 1, assert(shown_of(array(0, 4)) == 4), all.now = 0;
#define OPEN(pack) GAME(SONGS, "SetData", (void *, void *, bool, bool, void *, bool, void *, int, void *, bool, void *), songs, pack, true, false, NULL, true, NULL, 31, NULL, true, NULL)
#define SHOW() GAME(PAGE, "DidActivate", (void *, bool, bool, bool, void *), page, true, true, true, NULL)
    OPEN(packs[0]), SHOW(), assert(!g_go && strstr(game_log, "no button")), ORB_FIELD(void *, view, f_practice) = game_new("practice"), SHOW();
    assert(g_go && MENU(g_go).parent == page && MENU(g_go).on && game_kept(g_go) && game_kept(g_button) && game_kept(g_label) && game_kept(g_page) && game_kept(g_pack) && game_kept(g_lists));
#define CLICK() GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), g_button, NULL, NULL)
    OPEN(packs[0]), assert(g_button && MENU(g_go).usable && MENU(g_go).loose && MENU(g_go).on && !strcmp(game_text(text_now), "Hide this pack"));
    CLICK(), assert(again == 1 && !strcmp(game_option[1], "OstVol2\nGone\nOstVol1\n") && !strcmp(game_text(text_now), "Show this pack"));
    assert(shown_of(array(0, 4)) == 2);
    OPEN(packs[3]), assert(!MENU(g_go).on), CLICK(), assert(again == 1 && g_count == 3);  // One of your own.
    OPEN(packs[1]), CLICK(), assert(!strcmp(game_option[1], "Gone\nOstVol1\n") && shown_of(array(0, 4)) == 3);
    const int made = menu_count;
    OPEN(NULL), assert(!MENU(g_go).on);  // The search and the favorites.
    OPEN(packs[2]), SHOW(), assert(menu_count == made && MENU(g_go).on);
    ((struct object *)g_go)->alive = NULL, SHOW(), assert(menu_count == made + 1 && MENU(g_go).on);  // The game has made its menus again.
    puts("list, button and file: all good");
}
