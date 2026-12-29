// HidePacks: takes packs of the game that you never play out of the list.
// After Quest.HidePacks by ThiagoAnd (GPL-3.0, LICENSE.upstream), 3b47d7a167949efaad53887b3d11a19b6c27ab54: src/Hooks/PackList.cpp and src/PackState.cpp. There, a tab of its own lists all packs;
// here, a button below the list hides the pack that is open, and a switch brings the hidden ones back into the list, so that they can be shown again.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_ui.h"

ORB_SWITCH(all, "Show hidden packs, too", false)

#define LISTS "LevelFilteringNavigationController"
#define PAGE "LevelSelectionNavigationController"
#define SONGS "LevelCollectionNavigationController"
#define FILE_NAME "hidden-packs.txt"
#define FIELDS(X) \
    X(pack_id, "BeatmapLevelPack", "packID") X(official, LISTS, "_allOfficialBeatmapLevelPacks") X(categories, LISTS, "_selectLevelCategoryViewController") X(shown_tabs, "SelectLevelCategoryViewController", "_levelCategoryInfos") \
    X(active, "HMUI.ViewController", "_isActivated") X(songs, PAGE, "_levelCollectionNavigationController") X(detail, SONGS, "_levelDetailViewController") \
    X(view, "StandardLevelDetailViewController", "_standardLevelDetailView") X(practice, "StandardLevelDetailView", "_practiceButton")
#define METHODS(X) X(category, "SelectLevelCategoryViewController", "get_selectedLevelCategory", 0) X(show_again, LISTS, "UpdateSecondChildControllerContent", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
static BsClass *k_pack;
static const char *(*il2cpp_class_get_name)(BsClass *);

enum { MOST = 64, ID = 80 };
static char g_hidden[MOST][ID];
static int g_count;
static void *g_lists, *g_pack, *g_page, *g_button, *g_label, *g_go;  // The page with the packs, the one that is open, and our button with the page it is on.

static bool id_of(void *pack, char out[ID]) {
    void *string = pack ? BS_FIELD(void *, pack, f_pack_id) : NULL;
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    if (n < 1 || n >= ID) return false;
    for (int i = 0; i < n; i++) { const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i); if (c <= 32 || c > 126) return false; out[i] = (char)c; }
    return out[n] = 0, true;
}
static int hidden(const char *id) { for (int i = 0; i < g_count; i++) if (!strcmp(g_hidden[i], id)) return i; return -1; }
static bool official(void *lists, void *pack) {  // Songs of your own, playlists and favorites always stay.
    void *packs = BS_FIELD(void *, lists, f_official);
    for (int i = 0; packs && i < BS_FIELD(int, packs, 0x18); i++) if (BS_FIELD(void *, packs, 0x20 + 8 * (size_t)i) == pack) return pack != NULL;
    return false;
}
static void load(void) {
    static char text[MOST * ID];
    if (!orb->option_read(FILE_NAME, text, sizeof(text))) return;
    for (char *line = text, *end; *line && g_count < MOST; line = end) {
        const size_t n = strcspn(line, "\r\n");
        end = line + n + strspn(line + n, "\r\n"), line[n] = 0;
        if (n && n < ID && hidden(line) < 0) strcpy(g_hidden[g_count++], line);
    }
}
static void save(void) {
    static char text[MOST * ID];
    size_t at = 0;
    text[0] = 0;
    for (int i = 0; i < g_count; i++) at += (size_t)snprintf(text + at, sizeof(text) - at, "%s\n", g_hidden[i]);
    orb->option_write(FILE_NAME, text);
}

static void *const *items_of(void *list, int *n) {  // Of an array or a List. NULL for anything else.
    const char *name = list ? il2cpp_class_get_name(BS_FIELD(BsClass *, list, 0)) : "";
    const size_t length = strlen(name);
    *n = 0;
    if (length > 2 && !strcmp(name + length - 2, "[]")) return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, list, 0x20);
    if (strcmp(name, "List`1") || !BS_FIELD(void *, list, 0x10)) return NULL;
    return *n = BS_FIELD(int, list, 0x18), &BS_FIELD(void *, BS_FIELD(void *, list, 0x10), 0x20);
}
static void (*o_packs)(void *, void *, BsMethod *);
static void hk_packs(void *self, void *packs, BsMethod *method) {
    int n, kept = 0;
    void *const *given = items_of(packs, &n), *stay[256];
    char id[ID];
    g_lists = self, BS_KEEP(g_lists);
    if (given && g_count && !orb_on(&all) && n <= 256) {
        for (int i = 0; i < n; i++) if (!official(self, given[i]) || !id_of(given[i], id) || hidden(id) < 0) stay[kept++] = given[i];
        if (kept && kept < n) {  // Never an empty list.
            packs = il2cpp_array_new(k_pack, (uintptr_t)kept);
            for (int i = 0; i < kept; i++) BS_SET_ITEM(packs, i, stay[i]);
        }
    }
    o_packs(self, packs, method);
}

static void name_button(void) {
    char id[ID];
    const bool can = bs_alive(g_lists) && official(g_lists, g_pack) && id_of(g_pack, id);
    activate(g_go, can);
    if (can && bs_alive(g_label)) CALL(text, void, (void *, void *), g_label, il2cpp_string_new(hidden(id) < 0 ? "Hide this pack" : "Show this pack"));
}
static void (*o_songs)(void *, void *, bool, bool, void *, bool, void *, int, void *, bool, BsMethod *);
static void hk_songs(void *self, void *pack, bool header, bool practice, void *action, bool sort, void *nothing, int difficulties, void *modes, bool filtered, BsMethod *method) {
    g_pack = pack, BS_KEEP(g_pack);
    o_songs(self, pack, header, practice, action, sort, nothing, difficulties, modes, filtered, method);
    name_button();
}
static void (*o_page)(void *, bool, bool, bool, BsMethod *);
static void hk_page(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_page(self, first, added, enabling, method);
    if (g_page != self || !bs_alive(g_go)) {
        void *songs = BS_FIELD(void *, self, f_songs), *detail = bs_alive(songs) ? BS_FIELD(void *, songs, f_detail) : NULL, *view = bs_alive(detail) ? BS_FIELD(void *, detail, f_view) : NULL;
        void *practice = bs_alive(view) ? BS_FIELD(void *, view, f_practice) : NULL;
        g_page = self, g_button = g_label = g_go = NULL;
        if (!bs_alive(practice)) { bs_log("no button to copy"); return; }
        // Below the song, beside what BetterSongList has below the list. The page of a pack would be the better place, but a song takes it at once.
        g_button = new_button(practice, CALL(comp_tr, void *, (void *), self), "", 27, -39, 28, 6, &g_go, &g_label);
        if (g_label) CALL(text_wrap, void, (void *, bool), g_label, false), CALL(text_min, void, (void *, float), g_label, 1.8f), CALL(text_max, void, (void *, float), g_label, 3.4f), CALL(text_fit, void, (void *, bool), g_label, true);
        BS_KEEP(g_page), BS_KEEP(g_button), BS_KEEP(g_label), BS_KEEP(g_go);
    }
    name_button();
}
static void clicked(void) {
    char id[ID];
    if (!bs_alive(g_lists) || !official(g_lists, g_pack) || !id_of(g_pack, id)) return;
    const int at = hidden(id);
    if (at >= 0) memmove(g_hidden[at], g_hidden[at + 1], (size_t)(--g_count - at) * ID);
    else if (g_count < MOST) strcpy(g_hidden[g_count++], id);
    else { bs_log("no more than %d packs can be hidden", MOST); return; }
    save(), name_button();
    void *tabs = BS_FIELD(void *, g_lists, f_categories);
    if (!orb_on(&all) && BS_FIELD(bool, g_lists, f_active) && bs_alive(tabs) && BS_FIELD(void *, tabs, f_shown_tabs))
        CALL(show_again, void, (void *, int), g_lists, CALL(category, int, (void *), tabs));
}
static void (*o_click)(void *, void *, BsMethod *);
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (g_button && self == g_button && bs_alive(self)) clicked();
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && ORB_HAS(option_write) && (*(void **)&il2cpp_class_get_name = orb->runtime("il2cpp_class_get_name")) && (k_pack = bs_class("BeatmapLevelPack"));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    if (!ok || !bs_hook(LISTS, "ShowPacksInSecondChildController", 1, (void *)hk_packs, (void **)&o_packs) || !bs_hook(SONGS, "SetData", 9, (void *)hk_songs, (void **)&o_songs)
        || !bs_hook(PAGE, "DidActivate", 3, (void *)hk_page, (void **)&o_page)
        || !bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click)) return false;
    load();
    return true;
}
ORB_MOD("HidePacks", start, &all)
