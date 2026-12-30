// Playlist files from other programs, the packs made of them, their covers, and every change on the page.
#define MOD_ID "playlist-manager"
#define MOD_VERSION "test"
#include <math.h>
#include "game.h"
#include "../mods/playlist-manager/mod.c"
#include "live.h"

#define OWN(n) "bsd_additive_00000000000000000000000" #n
#define HASH(c) c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c c
static void write_file(const char *path, const char *text) {
    char folder[200];
    snprintf(folder, sizeof(folder), "%.*s", (int)(strrchr(path, (int)0x2f) - path), path), sceKernelMkdir(folder, 0777);
    const int fd = sceKernelOpen(path, 0x601, 0666);
    assert(fd >= 0 && write(fd, text, strlen(text)) == (ssize_t)strlen(text)), sceKernelClose(fd);
}
static const char *read_file(const char *path) {
    static char out[4000];
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return "";
    const ssize_t n = read(fd, out, sizeof(out) - 1);
    return sceKernelClose(fd), out[n] = 0, out;
}

static void *all_levels[8];
static void *level(int i, const char *id, const char *title) { void *l = all_levels[i] = game_new("BeatmapLevel"); AT(l, "BeatmapLevel", "levelID", void *) = game_string(id), AT(l, "BeatmapLevel", "songName", void *) = game_string(title); return l; }
static void *level_of(void *model, void *id) {
    char want[80];
    assert(model), strcpy(want, game_text(id));
    for (int i = 0; i < 8 && all_levels[i]; i++) if (!strcmp(game_text(AT(all_levels[i], "BeatmapLevel", "levelID", void *)), want)) return all_levels[i];
    return NULL;
}
static void new_pack(void *p, void *id, void *title, void *short_title, void *cover, void *small, int buy, void *levels, int rating) {
    assert(p && title == short_title && cover && cover == small && buy == 1 && rating == 1 && ORB_FIELD(uint64_t, levels, 0x18));
    AT(p, "BeatmapLevelPack", "packID", void *) = id, AT(p, "BeatmapLevelPack", "packName", void *) = title, AT(p, "BeatmapLevelPack", "coverImage", void *) = cover;
    AT(p, "BeatmapLevelPack", "_beatmapLevels", void *) = AT(p, "BeatmapLevelPack", "_allBeatmapLevels", void *) = levels;
}
static char owned_ids[2000];
static bool add_owned(void *set, void *id) { assert(set && !strncmp(game_text(id), "orbeats_list_", 13)); strcat(owned_ids, game_text(id)); return true; }

static int tab = 2, packs_shown;
static void *row, *given, *selected_pack, *selected_level, *tabs;
static int get_tab(void *self) { assert(self); return tab; }
static void show_packs(void *self, void *packs) {
    void *wanted = AT(self, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *);
    AT(self, LISTS, "_levelPackIdToBeSelectedAfterPresent", void *) = NULL;
    row = packs, packs_shown++, selected_pack = ITEM(packs, 0, void *);
    char want[80];
    strcpy(want, game_text(wanted));
    for (int i = 0; wanted && i < (int)ORB_FIELD(uint64_t, packs, 0x18); i++) if (!strcmp(game_text(AT(ITEM(packs, i, void *), "BeatmapLevelPack", "packID", void *)), want)) selected_pack = ITEM(packs, i, void *);
}
static void show_tab(void *self, int category) { assert(category == 2); GAME(LISTS, "ShowPacksInSecondChildController", (void *, void *, void *), self, given, NULL); }
static void *pack_now(void *self) { assert(self); return selected_pack; }
static void select_level(void *nav, void *l) { assert(nav && l); selected_level = l; }
static void write_text(void *tmp, void *text) { MENU(tmp).name = strdup(game_text(text)); }
static const char *says(void *o) { return MENU(o).name ? MENU(o).name : ""; }

static void frame(void) { GAME("VRUIControls.VRInputModule", "Process", (void *, void *), row, NULL); }
static void click(void *button) { assert(button); GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), button, NULL, NULL); }
static void view_song(void *view, void *l) { AT(view, VIEW, "_beatmapLevel", void *) = l; GAME(VIEW, "RefreshContent", (void *, void *), view, NULL); }
static const char *packs(void) {  // Name and songs of each pack that is shown.
    static char out[600];
    out[0] = 0;
    for (int i = 0; i < (int)ORB_FIELD(uint64_t, row, 0x18); i++) {
        void *p = ITEM(row, i, void *), *levels = AT(p, "BeatmapLevelPack", "_beatmapLevels", void *);
        sprintf(out + strlen(out), "%s%s", i ? "|" : "", game_text(AT(p, "BeatmapLevelPack", "packName", void *)));
        for (int k = 0; levels && k < (int)ORB_FIELD(uint64_t, levels, 0x18); k++) sprintf(out + strlen(out), "%c%s", k ? ',' : ':', game_text(AT(ITEM(levels, k, void *), "BeatmapLevel", "songName", void *)));
    }
    return out;
}
static void shows(const char *want, int line) { if (strcmp(packs(), want)) { printf("line %d\nshown: %s\nwant:  %s\n", line, packs(), want), fflush(stdout), abort(); } }
#define SHOWS(want) shows(want, __LINE__)

// The page of a song is 70 wide, and what is outside of it can't be pressed.
#define INSIDE(what) assert(MENU(what).w > 0 && fabsf(MENU(what).x) + MENU(what).w / 2 <= 35 && fabsf(MENU(what).y) + MENU(what).h / 2 <= 28)

// The game's text field and keyboard.
static bool no_field;
static void *field_text, *guest, *guest_field;
static void *all_objects(void *type) {
    if (strcmp(type, "EnterPlayerGuestNameViewController")) return menu_materials(type);
    void *a = game_array(type, 1);
    return ITEM(a, 0, void *) = guest, AT(guest, "EnterPlayerGuestNameViewController", "_nameInputFieldView", void *) = no_field ? NULL : guest_field, a;
}
static void *read_field(void *f) { assert(f == g_page.field); return field_text; }
static void write_field(void *f, void *text) { assert(f == g_page.field && MENU(g_page.field_go).on && MENU(g_page.panel).on); field_text = text; }
static void keyboard_ok(void *keys) { AT(keys, "UIKeyboardManager", "_selectedInput", void *) = NULL; }
static void press_ok(void *field) {
    void *keys = game_new("UIKeyboardManager");
    AT(keys, "UIKeyboardManager", "_selectedInput", void *) = field, GAME("UIKeyboardManager", "HandleKeyboardOkButton", (void *, void *), keys, NULL);
}

int main(void) {
    assert(mkdtemp(disk));
    orb = &game_api, game_menus(), module_symbol = live_symbol;
    DEF("BeatmapLevelsModel", "GetBeatmapLevel", 1, level_of), DEF("BeatmapLevelPack", ".ctor", 8, new_pack), DEF("SelectLevelCategoryViewController", "get_selectedLevelCategory", 0, get_tab), DEF("HashSet`1", "Add", 1, add_owned);
    DEF(LISTS, "ShowPacksInSecondChildController", 1, show_packs), DEF(LISTS, "UpdateSecondChildControllerContent", 1, show_tab), DEF(LISTS, "get_selectedBeatmapLevelPack", 0, pack_now), DEF(NAV, "SelectLevel", 1, select_level);
    DEF("TMPro.TMP_Text", "set_text", 1, write_text);
    guest = game_new("EnterPlayerGuestNameViewController"), guest_field = menu_new(guest, NULL);
    DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, all_objects), DEF("HMUI.InputFieldView", "get_text", 0, read_field), DEF("HMUI.InputFieldView", "set_text", 1, write_field), DEF("UIKeyboardManager", "HandleKeyboardOkButton", 0, keyboard_ok);
    void *a = level(0, OWN(1), "A"), *b = level(1, OWN(2), "B \"2\""), *c = level(2, OWN(3), "C"), *ost = level(3, "BeatSaber", "Theme");

    // JSON parts.
    char text[200];
    assert(!whole("{\"a\": [1, 2").at && !whole("").at && !whole("\"abc").at && !part_of(whole("[1]"), "a").at && !part_of(whole("{\"a\" 1}"), "a").at && !part_of((struct span){ 0 }, "a").at);
    assert(!part_of(whole("{\"b\":1 \"a\":2}"), "a").at && !part_of(whole("{\"b\":oops,\"a\":2}"), "a").at && part_of(whole("{\"b\":-1.5e3,\"c\":null,\"a\":true}"), "a").at);
    assert(!strcmp(text_in(part_of(whole("\xEF\xBB\xBF { \"x\" : {\"a\":\"no\"}, \"q\\\"]\" : [\"}\"], \"a\" : \"\\u00e9\\\"\\/\" }"), "a"), text, 200), "\xC3\xA9\"/") && !text_in(part_of(whole("{\"a\":5}"), "a"), text, 200)[0]);

    // Files: from a PC, damaged, without a name, another kind, and one with a cover and unknown fields.
    sceKernelMkdir("/data", 0777), sceKernelMkdir("/data/orbeats", 0777), sceKernelMkdir(SONG_FILES, 0777);
    write_file(SONG_FILES "/" OWN(1) "-media/map-info.json", "{\"id\":\"1A\",\"versions\":[{\"hash\":\"" HASH("A") "\"}]}");
    write_file(SONG_FILES "/" OWN(2) "-media/map-info.json", "{\"id\":\"1b\",\"versions\":[{\"hash\":\"" HASH("b") "\"}]}");
    write_file(SONG_FILES "/" OWN(3) "-media/map-info.json", "{}");
    write_file(LIST_FILES "/mix.BPLIST", "{\"playlistTitle\":\" Mi\\u0078\\n\",\"customData\":{\"syncURL\":\"x\",\"songs\":[1]},\"songs\" : [ {\"hash\":\"" HASH("B") "\",\"difficulties\":[{\"name\":\"]\"}]},{\"key\":\"1a\"} , {\"levelid\":\"BeatSaber\"},"
        "{\"levelid\":\"custom_level_" HASH("b") "\"},{\"key\":\"gone\"},{},7,{\"levelid\":\"NotHere\"}],\"image\":\"data:image\\/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAAAAAA6fptVAAAACklEQVR4AWP4DwABAQEAHLCMmQAAAABJRU5ErkJggg==\"}");
    write_file(LIST_FILES "/broken.bplist", "{\"playlistTitle\":\"Broken\",\"songs\":[{\"key\":\"1a\"}"), write_file(LIST_FILES "/unnamed.bplist", "{\"songs\":[]}"), write_file(LIST_FILES "/notes.txt", "{\"playlistTitle\":\"Text\",\"songs\":[]}");
    write_file(LIST_FILES "/Away.bplist", "{\"playlistTitle\":\"Away <b>\",\"songs\":[{\"hash\":\"" HASH("c") "\"}],\"image\":\"not a picture, only some words that are long enough\"}");

    // The packs are shown before the files have been read.
    void *model = game_new("BeatmapLevelsModel"), *owned = game_new("BeatmapLevelsEntitlementModel"), *categories = game_new("SelectLevelCategoryViewController");
    AT(model, "BeatmapLevelsModel", "_entitlements", void *) = owned, AT(owned, "BeatmapLevelsEntitlementModel", "_alwaysOwnedPacksIds", void *) = game_new("System.Collections.Generic.HashSet`1"), AT(categories, "SelectLevelCategoryViewController", "_levelCategoryInfos", void *) = owned;
    DEF("System.Collections.Generic.HashSet`1", "Add", 1, add_owned);
    tabs = game_new(LISTS), AT(tabs, LISTS, "_beatmapLevelsModel", void *) = model, AT(tabs, LISTS, "_selectLevelCategoryViewController", void *) = categories, AT(tabs, "HMUI.ViewController", "_isActivated", bool) = true;
    given = game_array(game_class("BeatmapLevelPack"), 2);
    for (int i = 0; i < 2; i++) { void *p = ITEM(given, i, void *) = game_new("BeatmapLevelPack"); AT(p, "BeatmapLevelPack", "packID", void *) = game_string(i ? "auto" : "all"), AT(p, "BeatmapLevelPack", "packName", void *) = game_string(i ? "Auto" : "All"); }
    no_thread = true, assert(start()), assert(g_lists_read && g_lists == 2 && g_songs == 3 && strstr(game_log, "broken.bplist is not") && strstr(game_log, "unnamed.bplist is not"));
    assert(!strcmp(g_list[0].file, "Away.bplist") && g_list[0].missing == 1 && !g_list[0].rows && !strcmp(g_list[1].title, "Mix") && g_list[1].rows == 4 && g_list[1].missing == 1);
    g_lists_read = false;
    show_tab(tabs, 2), SHOWS("All|Auto"), frame(), assert(packs_shown == 1);
    g_lists_read = true, frame(), SHOWS("All|Mix:B \"2\",A,Theme|Auto"), assert(packs_shown == 2 && strlen(owned_ids) == 21), frame(), assert(packs_shown == 2);
    tab = 1, GAME(LISTS, "ShowPacksInSecondChildController", (void *, void *, void *), tabs, given, NULL), SHOWS("All|Auto"), tab = 2;
    shown.now = 0, show_tab(tabs, 2), SHOWS("All|Auto"), shown.now = 1, show_tab(tabs, 2);

    // Covers. One is a picture, one is not.
    no_thread = false;
    struct file f;
    void *mix = ITEM(row, 1, void *), *before = AT(mix, "BeatmapLevelPack", "coverImage", void *);
    assert(load_file("mix.BPLIST", &f) && read_cover(f.text, f.size, &g_cover.bytes) && g_cover.bytes.size == 67), drop_file(&f), strcpy(g_cover.file, "mix.BPLIST"), g_cover.full = true, frame();
    assert(!g_cover.full && AT(mix, "BeatmapLevelPack", "coverImage", void *) != before && AT(mix, "BeatmapLevelPack", "smallCoverImage", void *) == g_list[1].cover.sprite && !g_list[0].cover.sprite);
    assert(load_file("Away.bplist", &f) && read_cover(f.text, f.size, &g_cover.bytes)), drop_file(&f), strcpy(g_cover.file, "Away.bplist"), g_cover.full = true, frame(), assert(!g_list[0].cover.sprite && strstr(game_log, "Away.bplist: its picture"));
    static const uint8_t jpeg[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 1, 2, 0xFF, 0xC2, 0, 17, 8, 1, 0, 2, 0, 3, 1, 1 };
    uint32_t wide, high;
    assert(size_of_image(jpeg, sizeof(jpeg), &wide, &high) && wide == 512 && high == 256 && !size_of_image(jpeg, 12, &wide, &high) && !size_of_image((const uint8_t *)"GIF89a....", 10, &wide, &high));

    // The page of a song.
    void *view = game_new("view"), *bar = game_new("bar"), *nav = game_new("nav");
    AT(view, VIEW, "_practiceButton", void *) = menu_new(view, NULL), AT(view, VIEW, "_levelBar", void *) = bar, AT(bar, "LevelBar", "_authorNameText", void *) = menu_new(bar, NULL);
    GAME(NAV, "DidActivate", (void *, bool, bool, bool, void *), nav, true, true, false, NULL);
    view_song(view, a), assert(MENU(g_page.plus_go).on && MENU(g_page.cover[0].go).on && !MENU(g_page.cover[1].go).on && MENU(g_page.cover[0].image).sprite == g_list[1].cover.sprite && !MENU(g_page.panel).on);
    INSIDE(g_page.plus), INSIDE(g_page.close), INSIDE(g_page.create), INSIDE(g_page.more), assert(MENU(g_page.plus).x + MENU(g_page.plus).w / 2 <= -27);
    for (int i = 0; i < PER_PAGE; i++) INSIDE(g_page.row[i].name), INSIDE(g_page.row[i].flip), INSIDE(g_page.row[i].drop), assert(MENU(g_page.row[i].name).x + MENU(g_page.row[i].name).w / 2 < MENU(g_page.row[i].flip).x - MENU(g_page.row[i].flip).w / 2 && MENU(g_page.row[i].flip).x + MENU(g_page.row[i].flip).w / 2 < MENU(g_page.row[i].drop).x - MENU(g_page.row[i].drop).w / 2);
    click(g_page.plus), assert(g_page.open && MENU(g_page.panel).on && !strcmp(says(g_page.row[0].flip_text), "Add") && !strcmp(says(g_page.row[1].flip_text), "Remove") && !MENU(g_page.row[2].text_go).on && !MENU(g_page.more_go).on);
    assert(strstr(says(g_page.row[0].text), "0 songs, 1 not on this PS4") && strstr(says(g_page.row[1].text), "Mix\n<size=75%><color=#A8A8B4>4 songs, 1"));

    // Taking a song out keeps everything else in the file as it was. The pack has it at once, without being shown again.
    int times = packs_shown;
    selected_pack = ITEM(row, 0, void *), click(g_page.row[1].flip), assert(!strcmp(says(g_page.row[1].flip_text), "Add") && !MENU(g_page.cover[0].go).on), SHOWS("All|Mix:B \"2\",Theme|Auto");
    const char *now = read_file(LIST_FILES "/mix.BPLIST");
    assert(strstr(now, "\"customData\":{\"syncURL\":\"x\",\"songs\":[1]},\"songs\" : [{\"hash\":\"" HASH("B") "\",\"difficulties\":[{\"name\":\"]\"}]},{\"levelid\":\"BeatSaber\"},{\"levelid\":\"custom_level_" HASH("b") "\"},{\"key\":\"gone\"},{},7,{\"levelid\":\"NotHere\"}],\"image\":\"data:"));
    assert(!strncmp(now, "{\"playlistTitle\":\" Mi\\u0078\\n\"", 29) && strstr(now, "HLCMmQAAAABJRU5ErkJggg==\"}") == now + strlen(now) - 26);
    click(g_page.row[1].flip), assert(strstr(read_file(LIST_FILES "/mix.BPLIST"), "{\"levelid\":\"NotHere\"},{\"key\":\"1a\",\"hash\":\"" HASH("a") "\",\"levelid\":\"custom_level_" HASH("a") "\",\"songName\":\"A\"}],\"image\""));
    SHOWS("All|Mix:B \"2\",Theme,A|Auto"), click(g_page.close), frame(), assert(packs_shown == times && !g_page.open && !MENU(g_page.panel).on);

    // From the playlist that is open: the packs are shown again when the page is closed. The song is chosen again only when it is still there.
    selected_pack = ITEM(row, 1, void *), click(g_page.plus), click(g_page.row[1].flip), frame(), assert(packs_shown == times), click(g_page.close), frame(), assert(packs_shown == times + 1 && selected_pack == ITEM(row, 1, void *));
    for (int i = 0; i < 5; i++) frame();
    assert(!selected_level), SHOWS("All|Mix:B \"2\",Theme|Auto");

    // A playlist without songs of yours comes when it gets one. This song did not come from BeatSaver, and the next is the game's own.
    selected_pack = ITEM(row, 0, void *), view_song(view, c), click(g_page.plus), click(g_page.row[0].flip), click(g_page.close), frame(), SHOWS("All|Away <b>:C|Mix:B \"2\",Theme|Auto");
    assert(strstr(read_file(LIST_FILES "/Away.bplist"), "\"},{\"levelid\":\"" OWN(3) "\",\"songName\":\"C\"}],\"image\"") && strstr(says(g_page.row[0].text), "Away <\xE2\x80\x8B" "b>\n") && !selected_level);
    for (int i = 0; i < 3; i++) frame();
    assert(selected_level == c), selected_level = NULL;
    view_song(view, ost), click(g_page.plus), click(g_page.row[0].flip), assert(strstr(read_file(LIST_FILES "/Away.bplist"), ",{\"levelid\":\"BeatSaber\",\"songName\":\"Theme\"}]")), SHOWS("All|Away <b>:C,Theme|Mix:B \"2\",Theme|Auto");

    // New ones, on the next page too, with the first free name. The title of the song has quotes.
    write_file(LIST_FILES "/Playlist 2.bplist", "someone else's");
    view_song(view, b), assert(!g_page.open), click(g_page.plus);
    for (int i = 0; i < 6; i++) click(g_page.create);
    assert(g_lists == 8 && g_page.page == 1 && MENU(g_page.more_go).on && !strcmp(g_list[2].title, "Playlist 1") && !strcmp(g_list[3].title, "Playlist 3") && !strcmp(g_list[7].file, "Playlist 7.bplist") && has_song(&g_list[7], 1));
    assert(!strcmp(read_file(LIST_FILES "/Playlist 1.bplist"), "{\"playlistTitle\":\"Playlist 1\",\"playlistAuthor\":\"OrBeats\",\"songs\":[{\"key\":\"1b\",\"hash\":\"" HASH("b") "\",\"levelid\":\"custom_level_" HASH("b") "\",\"songName\":\"B \\\"2\\\"\"}]}"));
    assert(!strcmp(read_file(LIST_FILES "/Playlist 2.bplist"), "someone else's") && MENU(g_page.cover[3].go).on);

    // A new name, by the keyboard's OK or by Save. Only the title in the file changes, and the packs are shown again when the page closes.
    click(g_page.more), assert(!g_page.page && !MENU(g_page.field_go).on), INSIDE(g_page.field);
    assert(AT(g_page.field, "HMUI.InputFieldView", "_useGlobalKeyboard", bool) && AT(g_page.field, "HMUI.InputFieldView", "_textLengthLimit", int) == 40);
    click(g_page.row[1].name), assert(g_page.naming == 1 && MENU(g_page.field_go).on && !MENU(g_page.row[1].flip_go).on && !MENU(g_page.more_go).on && !strcmp(says(g_page.create_text), "Save") && !strcmp(game_text(field_text), "Mix"));
    field_text = game_string("  "), press_ok(g_page.field), assert(g_page.naming == 1 && !strcmp(says(g_page.words), "It needs a name"));
    field_text = game_string("Playlist 3"), click(g_page.create), assert(g_page.naming == 1 && strstr(says(g_page.words), "Another playlist"));
    field_text = game_string(" My \"best\" <3 "), press_ok(guest_field), assert(g_page.naming == 1 && !strcmp(g_list[1].title, "Mix"));
    press_ok(g_page.field), assert(g_page.naming == -1 && !strcmp(g_list[1].title, "My \"best\" <3") && !MENU(g_page.field_go).on && MENU(g_page.row[1].flip_go).on && !strcmp(says(g_page.create_text), "New playlist") && !strcmp(says(g_page.close_text), "Close"));
    now = read_file(LIST_FILES "/mix.BPLIST"), assert(!strncmp(now, "{\"playlistTitle\":\"My \\\"best\\\" <3\",\"customData\":{\"syncURL\"", 57) && strstr(now, "HLCMmQAAAABJRU5ErkJggg==\"}") == now + strlen(now) - 26);
    click(g_page.row[1].name), field_text = game_string("No"), click(g_page.close), assert(g_page.open && g_page.naming == -1 && !strcmp(g_list[1].title, "My \"best\" <3"));
    click(g_page.row[1].name), field_text = game_string("Mix"), click(g_page.create), assert(!strcmp(g_list[1].title, "Mix") && g_lists == 8), click(g_page.close), frame(), SHOWS("All|Away <b>:C,Theme|Mix:B \"2\",Theme|Playlist 1:B \"2\"|Playlist 3:B \"2\"|Playlist 4:B \"2\"|Playlist 5:B \"2\"|Playlist 6:B \"2\"|Playlist 7:B \"2\"|Auto");
    clean_title(text, "\t 12345678901234567890123456789012345678\xC3\xA9\xC3\xA9\xC3\xA9"), assert(!strcmp(text, "12345678901234567890123456789012345678\xC3\xA9\xC3\xA9"));
    click(g_page.plus), click(g_page.more);

    // Deleting takes two presses in a row. The last page closes with its only playlist.
    click(g_page.row[0].drop), assert(!strcmp(says(g_page.row[0].drop_text), "Sure?")), click(g_page.more), click(g_page.more), click(g_page.row[0].drop), assert(g_lists == 8 && !strcmp(says(g_page.row[0].drop_text), "Sure?"));
    click(g_page.row[0].drop), assert(g_lists == 7 && !g_page.page && !*read_file(LIST_FILES "/Playlist 7.bplist") && !MENU(g_page.more_go).on && !strcmp(says(g_page.row[0].drop_text), "Delete"));
    click(g_page.row[0].flip), selected_pack = ITEM(row, 1, void *), click(g_page.row[0].drop), click(g_page.row[0].drop), click(g_page.close), frame(), SHOWS("All|Mix:B \"2\",Theme|Playlist 1:B \"2\"|Playlist 3:B \"2\"|Playlist 4:B \"2\"|Playlist 5:B \"2\"|Playlist 6:B \"2\"|Auto");
    for (int i = 0; i < 5; i++) frame();
    assert(selected_pack == ITEM(row, 0, void *) && !selected_level);

    // A file that was damaged in the meantime, or is gone, is left alone. So is a song that nobody can name.
    write_file(LIST_FILES "/mix.BPLIST", "{\"playlistTitle\":\"Mix\",\"songs\":[{\"key\":\"1b\"} oops ]}"), click(g_page.plus), times = g_list[0].rows, click(g_page.row[0].flip), assert(g_list[0].rows == times && strstr(read_file(LIST_FILES "/mix.BPLIST"), "oops") && strstr(game_log, "mix.BPLIST could not be changed"));
    path_of(text, "mix.BPLIST", ""), sceKernelUnlink(text), click(g_page.row[0].flip), assert(!*read_file(LIST_FILES "/mix.BPLIST")), click(g_page.close);
    view_song(view, level(4, "\x01", "Odd")), assert(!MENU(g_page.plus_go).on), view_song(view, b), assert(MENU(g_page.plus_go).on), buttons.now = 0, view_song(view, b), assert(!MENU(g_page.plus_go).on);

    // A picture that OrBeats painted has the old name in it, so it goes. Then OrBeats sees none and paints a new one.
    buttons.now = 1, write_file(LIST_FILES "/Playlist 3.bplist", "{\"image\":\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAAAAAA6fptVAAAACklEQVR4AWP4DwABAQEAHLCMmQAAAABJRU5ErkJggg==\",\"playlistTitle\":\"Playlist 3\",\"songs\":[],\"customData\":{\"orbeatsCover\":\"abc\",\"other\":1}}");
    struct list *painted = list_with("Playlist 3.bplist");
    assert(load_file(painted->file, &f) && read_cover(f.text, f.size, &g_cover.bytes)), drop_file(&f), strcpy(g_cover.file, painted->file), g_cover.full = true, frame(), assert(painted->cover.sprite);
    assert(rename_list(painted, "Three") && !painted->cover.sprite && !strcmp(painted->title, "Three"));
    assert(!strcmp(read_file(LIST_FILES "/Playlist 3.bplist"), "{\"image\":\"\",\"playlistTitle\":\"Three\",\"songs\":[],\"customData\":{\"orbeatsCover\":\"\",\"other\":1}}"));

    // Without the game's field there is no renaming, and all else works.
    buttons.now = 1, no_field = true, ((struct object *)guest_field)->alive = NULL;
    void *other = game_new("view");
    AT(other, VIEW, "_practiceButton", void *) = AT(view, VIEW, "_practiceButton", void *), AT(other, VIEW, "_levelBar", void *) = bar;
    menu_count = 0, view_song(other, b), click(g_page.plus), assert(g_page.open && !g_page.field && !g_page.row[0].name && MENU(g_page.row[0].text_go).on), click(g_page.close);

    // A song that was installed while the game runs: a playlist that has been missing it gets it at once, and only the new song is read.
    write_file(LIST_FILES "/Waits.bplist", "{\"playlistTitle\":\"Waits\",\"songs\":[{\"hash\":\"" HASH("d") "\"},{\"key\":\"1b\"},{\"key\":\"never\"}]}");
    no_thread = true, g_lists_read = false, g_lists = g_songs = 0, memset(g_list, 0, sizeof(g_list)), read_all(NULL), no_thread = false;
    const struct list *waits = list_with("Waits.bplist");
    const int songs = g_songs;
    assert(waits->missing == 2 && waits->rows == 1);
    write_file(SONG_FILES "/" OWN(9) "-media/map-info.json", "{\"id\":\"1D\",\"versions\":[{\"hash\":\"" HASH("D") "\"}]}"), strcpy(g_song[0].key, "stays");
    show_tab(tabs, 2), assert(g_songs == songs && waits->missing == 2);
    songs_added = 1, level(5, OWN(9), "D"), show_tab(tabs, 2), assert(g_songs == songs + 1 && waits->missing == 1 && waits->rows == 2 && strstr(packs(), "|Waits:D,B \"2\"") && !strcmp(g_song[0].key, "stays"));
    show_tab(tabs, 2), assert(g_songs == songs + 1), view_song(other, all_levels[5]), assert(song_of(all_levels[5]) == songs);
    path_of(text, "Waits.bplist", ""), sceKernelUnlink(text);

    // The thread hands over the covers one by one.
    buttons.now = 1, write_file(LIST_FILES "/mix.BPLIST", "{\"playlistTitle\":\"Mix\",\"songs\":[],\"imageString\":\"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAAAAAA6fptVAAAACklEQVR4AWP4DwABAQEAHLCMmQAAAABJRU5ErkJggg==\"}");
    g_lists_read = false, g_lists = g_songs = 0, memset(g_list, 0, sizeof(g_list));
    pthread_t thread;
    pthread_create(&thread, NULL, read_all, &thread);
    while (!g_lists_read) usleep(1000);
    for (int i = 0; i < 2000 && !(list_with("mix.BPLIST") && list_with("mix.BPLIST")->cover.sprite); i++) usleep(1000), frame();
    pthread_join(thread, NULL), assert(list_with("mix.BPLIST")->cover.sprite && g_lists == 6);
    puts("files, packs, covers and every change: all good");
}
