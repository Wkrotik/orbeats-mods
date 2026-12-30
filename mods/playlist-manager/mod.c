// PlaylistManager: your playlists as packs beside your songs, and changing them in the game.
// After PlaylistManager for Quest by Metalit (GPL-3.0, LICENSE.upstream), 7833ed50fc8d17fe12e9895fa48e628cb7ce97c9, and the part of
// Metalit's PlaylistCore (GPL-3.0), 3d8f0ad033a3d543c698fc3c2b6b6e297d4b6600, that it needs. The files are the same as on Quest and PC.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_ui.h"

ORB_SWITCH(shown, "Show playlists", true)
ORB_SWITCH(buttons, "Buttons next to a song", true)

#define LISTS "LevelFilteringNavigationController"
#define NAV "LevelCollectionNavigationController"
#define VIEW "StandardLevelDetailView"
#define FIELDS(X) \
    X(level_id, "BeatmapLevel", "levelID") X(title, "BeatmapLevel", "songName") X(pack_id, "BeatmapLevelPack", "packID") X(pack_cover, "BeatmapLevelPack", "coverImage") X(pack_small, "BeatmapLevelPack", "smallCoverImage") \
    X(pack_levels, "BeatmapLevelPack", "_beatmapLevels") X(pack_all, "BeatmapLevelPack", "_allBeatmapLevels") X(model, LISTS, "_beatmapLevelsModel") X(categories, LISTS, "_selectLevelCategoryViewController") \
    X(wanted_pack, LISTS, "_levelPackIdToBeSelectedAfterPresent") X(shown_tabs, "SelectLevelCategoryViewController", "_levelCategoryInfos") X(active, "HMUI.ViewController", "_isActivated") \
    X(owned, "BeatmapLevelsModel", "_entitlements") X(owned_packs, "BeatmapLevelsEntitlementModel", "_alwaysOwnedPacksIds") \
    X(practice, VIEW, "_practiceButton") X(bar, VIEW, "_levelBar") X(view_level, VIEW, "_beatmapLevel") X(author, "LevelBar", "_authorNameText")
#define METHODS(X) \
    X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(pack_new, "BeatmapLevelPack", ".ctor", 8) X(category, "SelectLevelCategoryViewController", "get_selectedLevelCategory", 0) \
    X(show_again, LISTS, "UpdateSecondChildControllerContent", 1) X(pack_now, LISTS, "get_selectedBeatmapLevelPack", 0) X(select, NAV, "SelectLevel", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
static BsClass *k_level, *k_pack;
static const char *(*il2cpp_class_get_name)(BsClass *);
static BsMethod *(*il2cpp_class_get_method_from_name)(BsClass *, const char *, int);
static void *(*il2cpp_runtime_invoke)(BsMethod *, void *, void **, void **);

#include "page.h"

enum { OWN_SONGS = 2 };           // The tab.
struct kept { void *object; uint32_t handle; };
static struct kept g_tabs, g_nav, g_chosen;  // The page with the packs, the one with the songs, and the song to choose again.
static bool g_waits, g_refresh;   // The packs were shown before the files were read, or something has changed since.
static int g_choose;              // In how many frames.

static void keep(struct kept *k, void *object) {
    if (k->object == object) return;
    if (k->handle) il2cpp_gchandle_free(k->handle);
    k->object = object, k->handle = object ? il2cpp_gchandle_new(object, false) : 0;
}
static bool plain_text(void *string, char *out, int room) {  // Level IDs. False for anything that is none.
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    if (n < 1 || n >= room) return false;
    for (int i = 0; i < n; i++) { const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i); if (c < 32 || c > 126) return false; out[i] = (char)c; }
    return out[n] = 0, true;
}
static void utf8(void *string, char *out, size_t room) {
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    size_t at = 0;
    for (int i = 0; i < n && at + 5 < room; i++) {
        uint32_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i), low = i + 1 < n ? BS_FIELD(uint16_t, string, 0x16 + 2 * i) : 0;
        if (c >= 0xD800 && c < 0xDC00 && low >= 0xDC00 && low < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00), i++;
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        if (c < 0x80) out[at++] = (char)c;
        else if (c < 0x800) out[at++] = (char)(0xC0 | c >> 6), out[at++] = (char)(0x80 | (c & 63));
        else if (c < 0x10000) out[at++] = (char)(0xE0 | c >> 12), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
        else out[at++] = (char)(0xF0 | c >> 18), out[at++] = (char)(0x80 | (c >> 12 & 63)), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
    }
    out[at] = 0;
}
static int song_of(void *level) {  // As in struct list, or MISSING.
    char id[LEVEL_NAME];
    read_new_songs();
    if (!level || !plain_text(BS_FIELD(void *, level, f_level_id), id, sizeof(id))) return MISSING;
    for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].level, id)) return i;
    const int other = other_song(id);
    return other < 0 ? MISSING : -1 - other;
}

// ---------------------------------------------------------------- packs

// The songs of a list that the game has. One can be missing although its file is there, such as one that needs a mod.
static void *levels_of(const struct list *l, void *model) {
    void *found[MOST_ROWS];
    int n = 0;
    for (int i = 0; i < l->rows; i++) {
        void *level = CALL(level_of, void *, (void *, void *), model, il2cpp_string_new(l->row[i] >= 0 ? g_song[l->row[i]].level : g_other[-1 - l->row[i]]));
        if (level) found[n++] = level;
    }
    if (!n) return NULL;
    void *all = il2cpp_array_new(k_level, (uintptr_t)n);
    for (int i = 0; i < n; i++) BS_SET_ITEM(all, i, found[i]);
    return all;
}
// The game asks whether you own a pack before it lets you open it. Only the ID of a playlist is added; for each song in it, the game still asks as always.
static bool own_pack(void *model, void *id) {
    void *owned = BS_FIELD(void *, model, f_owned), *set = owned ? BS_FIELD(void *, owned, f_owned_packs) : NULL, *thrown = NULL, *with[] = { id };
    BsClass *class = set ? BS_FIELD(BsClass *, set, 0) : NULL;
    BsMethod *add = class && !strcmp(il2cpp_class_get_name(class), "HashSet`1") ? il2cpp_class_get_method_from_name(class, "Add", 1) : NULL;
    if (add) il2cpp_runtime_invoke(add, set, with, &thrown);
    return add && !thrown;
}
static void *make_pack(struct list *l, void *model) {
    void *levels = levels_of(l, model), *cover = cover_of(l);
    uint32_t hash = 0x811c9dc5;
    char id[32];
    if (!levels) return NULL;
    for (const char *s = l->file; *s; s++) hash = (hash ^ (uint8_t)*s) * 0x01000193;
    snprintf(id, sizeof(id), "orbeats_list_%08x", hash);
    void *pack_id = il2cpp_string_new(id), *title = il2cpp_string_new(l->title), *pack = il2cpp_object_new(k_pack);
    if (!own_pack(model, pack_id)) return NULL;
    CALL(pack_new, void, (void *, void *, void *, void *, void *, void *, int, void *, int), pack, pack_id, title, title, cover, cover, 1, levels, 1);  // Not for sale, and nothing explicit.
    return pack;
}
static void hold_pack(struct list *l, void *pack) {
    if (l->handle) il2cpp_gchandle_free(l->handle);
    l->pack = pack, l->handle = pack ? il2cpp_gchandle_new(pack, false) : 0;
}
static int category_now(void *tabs) {
    void *view = bs_alive(tabs) ? BS_FIELD(void *, tabs, f_categories) : NULL;
    return bs_alive(view) && BS_FIELD(void *, view, f_shown_tabs) ? CALL(category, int, (void *), view) : 0;
}
static void *const *items_of(void *list, int *n) {  // Of an array or a List. NULL for anything else.
    const char *name = list ? il2cpp_class_get_name(BS_FIELD(BsClass *, list, 0)) : "";
    const size_t length = strlen(name);
    *n = 0;
    if (length > 2 && !strcmp(name + length - 2, "[]")) return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, list, 0x20);
    if (strcmp(name, "List`1") || !BS_FIELD(void *, list, 0x10)) return NULL;
    return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, BS_FIELD(void *, list, 0x10), 0x20);
}
// First all of your songs, then the playlists, then the packs that the app makes.
static void (*o_packs)(void *, void *, BsMethod *);
static void hk_packs(void *self, void *packs, BsMethod *method) {
    void *model = BS_FIELD(void *, self, f_model), *made[MOST_LISTS];
    int n, count = 0;
    void *const *given = items_of(packs, &n);
    const bool ours = given && n > 0 && model && orb_on(&shown) && category_now(self) == OWN_SONGS;
    keep(&g_tabs, self);
    read_new_songs();
    g_waits = ours && !g_lists_read, g_refresh = false;
    if (ours && g_lists_read)
        for (int i = 0; i < g_lists; i++) {
            void *pack = make_pack(&g_list[i], model);
            hold_pack(&g_list[i], pack);
            if (pack) made[count++] = pack;
        }
    if (count) {
        void *all = il2cpp_array_new(k_pack, (uintptr_t)(n + count));
        BS_SET_ITEM(all, 0, given[0]);
        for (int i = 0; i < count; i++) BS_SET_ITEM(all, 1 + i, made[i]);
        for (int i = 1; i < n; i++) BS_SET_ITEM(all, count + i, given[i]);
        packs = all;
    }
    o_packs(self, packs, method);
}
// Shows the packs again, with the same one and the same song still chosen.
static void refresh(void) {
    void *tabs = g_tabs.object;
    g_refresh = g_waits = false;
    if (!bs_alive(tabs) || !BS_FIELD(bool, tabs, f_active) || category_now(tabs) != OWN_SONGS) return;  // It is made anew when it is opened.
    void *pack = CALL(pack_now, void *, (void *), tabs), *level = bs_alive(g_page.view) ? BS_FIELD(void *, g_page.view, f_view_level) : NULL;
    const int song = song_of(level);
    char id[32] = "";
    if (pack) plain_text(BS_FIELD(void *, pack, f_pack_id), id, sizeof(id));
    bool playlist = !strncmp(id, "orbeats_list_", 13), there = pack && level && !playlist;
    for (int i = 0; i < g_lists; i++) if (playlist && g_list[i].pack == pack) playlist = false, there = level && has_song(&g_list[i], song);
    if (pack && !playlist)  // Not the one that was just deleted.
        BS_SET(tabs, f_wanted_pack, BS_FIELD(void *, pack, f_pack_id));
    CALL(show_again, void, (void *, int), tabs, OWN_SONGS);
    bs_log("the packs are shown again");
    keep(&g_chosen, there ? level : NULL), g_choose = there ? 3 : 0;
}
// The pack that the game already has gets the new songs, so nothing has to be shown again. Not when it is open, or comes or goes.
static void list_changed(struct list *l) {
    void *tabs = g_tabs.object, *model = bs_alive(tabs) ? BS_FIELD(void *, tabs, f_model) : NULL, *new = model && l->pack ? make_pack(l, model) : NULL;
    if (!new || CALL(pack_now, void *, (void *), tabs) == l->pack) { g_refresh = true; return; }
    BS_SET(l->pack, f_pack_levels, BS_FIELD(void *, new, f_pack_levels));
    BS_SET(l->pack, f_pack_all, BS_FIELD(void *, new, f_pack_all));
}

// ---------------------------------------------------------------- the page

static int song_here(void) { return bs_alive(g_page.view) ? song_of(BS_FIELD(void *, g_page.view, f_view_level)) : MISSING; }
static bool change(struct list *l, int song) {
    char title[200];
    utf8(BS_FIELD(void *, BS_FIELD(void *, g_page.view, f_view_level), f_title), title, sizeof(title));
    if (!change_list(l, song, !has_song(l, song), title)) { bs_log("%s could not be changed", l->file); return false; }
    return list_changed(l), true;
}
static void name_list(int at, int song) {  // Shows the field, with the name it has now.
    g_page.naming = at, fill_page(song);
    write_on(g_page.words, "New name of the playlist");
    BS_CODE(g_name.write, void, void *, void *)(g_page.field, il2cpp_string_new(g_list[at].title), g_name.write);
}
static void save_name(int song) {
    char typed[400], title[MOST_TITLE];
    struct list *l = &g_list[g_page.naming];
    utf8(BS_CODE(g_name.read, void *, void *)(g_page.field, g_name.read), typed, sizeof(typed)), clean_title(title, typed);
    if (!title[0]) { write_on(g_page.words, "It needs a name"); return; }
    for (int i = 0; i < g_lists; i++) if (&g_list[i] != l && !strcmp(g_list[i].title, title)) { write_on(g_page.words, "Another playlist has that name"); return; }
    if (strcmp(title, l->title)) {
        if (!rename_list(l, title)) { bs_log("%s could not be renamed", l->file), write_on(g_page.words, "It could not be saved"); return; }
        bs_log("%s has a new name", l->file), g_refresh = true;
    }
    g_page.naming = -1, fill_page(song), show_covers(song);
}
static void (*o_enter)(void *, BsMethod *);
static void hk_enter(void *self, BsMethod *method) {  // The keyboard's own OK.
    const bool ours = g_page.open && g_page.naming >= 0 && bs_alive(g_page.panel) && BS_FIELD(void *, self, g_name.chosen) == g_page.field;
    o_enter(self, method);
    const int song = song_here();
    if (ours && song != MISSING) save_name(song);
}
static void clicked(void *button) {
    const int song = song_here();
    if (song == MISSING) return;
    if (button == g_page.plus) { bs_log("+ clicked: the list %s", g_page.open ? "closes" : "opens"); if (g_page.open) close_page(); else open_page(song); return; }
    if (!g_page.open) return;
    const int sure = g_page.sure;
    g_page.sure = -1;
    if (g_page.naming >= 0) {  // The field has a button, too.
        if (button == g_page.create) save_name(song);
        else if (button == g_page.close) g_page.naming = -1, fill_page(song);
        return;
    }
    if (button == g_page.close) { close_page(); return; }
    if (button == g_page.more) g_page.page = (g_page.page + 1) * PER_PAGE < g_lists ? g_page.page + 1 : 0;
    else if (button == g_page.create) {
        struct list *l = new_list();
        if (!l) bs_log("no new playlist could be made"); else change(l, song), g_page.page = (int)(l - g_list) / PER_PAGE;
    } else for (int i = 0; i < PER_PAGE; i++) {
        const int at = g_page.page * PER_PAGE + i;
        if (at >= g_lists) break;
        if (g_page.field && button == g_page.row[i].name) { name_list(at, song); return; }
        if (button == g_page.row[i].flip) { change(&g_list[at], song); break; }
        if (button != g_page.row[i].drop) continue;
        if (sure != at) g_page.sure = at;
        else if (!delete_list(&g_list[at])) bs_log("%s could not be deleted", g_list[at].file);
        else if (g_refresh = true, g_page.page && g_page.page * PER_PAGE >= g_lists) g_page.page--;
        break;
    }
    fill_page(song), show_covers(song);
}
static void (*o_click)(void *, void *, BsMethod *);
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (g_page.view && bs_alive(self) && bs_alive(g_page.panel)) clicked(self);
}
static void (*o_view)(void *, BsMethod *);
static void hk_view(void *self, BsMethod *method) {  // Another song, or another difficulty of the same one.
    static void *before;  // Only compared.
    o_view(self, method);
    void *level = BS_FIELD(void *, self, f_view_level), *bar = BS_FIELD(void *, self, f_bar);
    const int song = g_lists_read && orb_on(&buttons) ? song_of(level) : MISSING;
    if (g_page.view == self && (level != before || song == MISSING)) close_page();
    before = level;
    if (song != MISSING && !make_page(self, BS_FIELD(void *, self, f_practice), bs_alive(bar) ? BS_FIELD(void *, bar, f_author) : NULL)) return;
    if (g_page.view != self) return;
    activate(g_page.plus_go, song != MISSING), show_covers(song);
}
static void (*o_nav)(void *, bool, bool, bool, BsMethod *);
static void hk_nav(void *self, bool first, bool added, bool enabling, BsMethod *method) { keep(&g_nav, self), o_nav(self, first, added, enabling, method); }

static void take_cover(void) {
    struct list *l = list_with(g_cover.file);
    const uint8_t *bytes = (const uint8_t *)g_cover.bytes.text;
    uint32_t wide = 0, high = 0;
    if (l && size_of_image(bytes, g_cover.bytes.size, &wide, &high) && wide && high && wide <= 1024 && high <= 1024 && picture_with_size(&l->cover, bytes, g_cover.bytes.size, wide, high)) {
        if (l->pack) BS_SET(l->pack, f_pack_cover, l->cover.sprite), BS_SET(l->pack, f_pack_small, l->cover.sprite);
    } else if (l) bs_log("%s: its picture cannot be shown (%u x %u)", l->file, wide, high);
    drop_file(&g_cover.bytes), g_cover.full = false;
}
static void (*o_frame)(void *, BsMethod *);
static void hk_frame(void *self, BsMethod *method) {  // Each frame of the menus.
    o_frame(self, method);
    if (g_cover.full) take_cover();
    if ((g_waits && g_lists_read) || (g_refresh && !g_page.open)) refresh();
    if (g_choose && !--g_choose) {
        if (bs_alive(g_nav.object) && g_chosen.object) CALL(select, void, (void *, void *), g_nav.object, g_chosen.object);
        keep(&g_chosen, NULL);
    }
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && (*(void **)&il2cpp_class_get_name = orb->runtime("il2cpp_class_get_name")) && (*(void **)&il2cpp_class_get_method_from_name = orb->runtime("il2cpp_class_get_method_from_name"))
        && (*(void **)&il2cpp_runtime_invoke = orb->runtime("il2cpp_runtime_invoke")) && (k_level = bs_class("BeatmapLevel")) && (k_pack = bs_class("BeatmapLevelPack"));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    if (!ok || !bs_hook(LISTS, "ShowPacksInSecondChildController", 1, (void *)hk_packs, (void **)&o_packs) || !bs_hook(VIEW, "RefreshContent", 0, (void *)hk_view, (void **)&o_view) || !bs_hook(NAV, "DidActivate", 3, (void *)hk_nav, (void **)&o_nav)
        || !bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click) || !bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_frame, (void **)&o_frame)) return false;
    if ((g_name.chosen = bs_field(KEYS, "_selectedInput")) < 0 || !bs_hook(KEYS, "HandleKeyboardOkButton", 0, (void *)hk_enter, (void **)&o_enter)) bs_log("NOT FOUND the keyboard's OK: a new name needs Save");
    OrbisPthread reader;
    if (scePthreadCreate(&reader, NULL, read_all, &g_lists, "PlaylistManager") == 0) scePthreadDetach(reader); else read_all(NULL);
    return true;
}
ORB_ORDER(10)  // Mods that sort or choose among the packs have to see these, too.
ORB_MOD("PlaylistManager", start, &shown, &buttons)
