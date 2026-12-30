// RecentlyPlayed: a category in the song selection with the songs you played last.
// After RecentlyPlayed for Quest (GPL-3.0, LICENSE.upstream), 21c2ea6204bef6006ea03fd62d91ad05b89c3a25: src/main.cpp. history.png is ours.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_ui.h"

static const uint8_t history[] = {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
#embed "history.png"
#pragma clang diagnostic pop
};
enum { OURS = 5, MOST = 500, LONGEST = 64 };  // The game's own categories are 1 to 4.
ORB_SWITCH(once, "Show each song only once", false)
ORB_CHOICE(keep, "Songs to remember", 4, "None, forget all", "10", "25", "50", "100", "200", "300", "500")
static const int g_keep[] = { 0, 10, 25, 50, 100, 200, 300, MOST };
_Static_assert(sizeof(g_keep) / sizeof(*g_keep) == sizeof(keep_values) / sizeof(*keep_values), "one number for each choice");

#define TABS "SelectLevelCategoryViewController"
#define TAB "SelectLevelCategoryViewController/LevelCategoryInfo"
#define LISTS "LevelFilteringNavigationController"
#define FIELDS(X) \
    X(tabs, TABS, "_allLevelCategoryInfos") X(icons, TABS, "_levelFilterCategoryIconSegmentedControl") X(tab_category, TAB, "levelCategory") X(tab_text, TAB, "localizedKey") X(tab_icon, TAB, "categoryIcon") \
    X(nothing, LISTS, "_currentNoDataInfoPrefab") X(no_songs, LISTS, "_emptyCustomSongListInfoPrefab") X(model, LISTS, "_beatmapLevelsModel") X(categories, LISTS, "_selectLevelCategoryViewController") \
    X(packs, LISTS, "_annotatedBeatmapLevelCollectionsViewController") X(own_packs, LISTS, "_ostBeatmapLevelPacks") \
    X(pack_id, "BeatmapLevelPack", "packID") X(pack_buy, "BeatmapLevelPack", "packBuyOption") X(pack_rating, "BeatmapLevelPack", "contentRating") \
    X(setup, "GameplayCoreInstaller", "_sceneSetupData") X(level, "GameplayCoreSceneSetupData", "beatmapLevel") X(level_id, "BeatmapLevel", "levelID")
#define METHODS(X) \
    X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(pack_new, "BeatmapLevelPack", ".ctor", 8) X(show, LISTS, "ShowPacksInSecondChildController", 1) X(selected, TABS, "get_selectedLevelCategory", 0) \
    X(tab_new, TAB, ".ctor", 0) X(place, "UnityEngine.Transform", "set_localPosition_Injected", 1) X(pivot_of, "UnityEngine.RectTransform", "get_pivot", 0)
#define CLASSES(X) X(tab, TAB) X(category, "SelectLevelCategoryViewController/LevelCategory") X(pack, "BeatmapLevelPack") X(level, "BeatmapLevel")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
CLASSES(X)
#undef X
static int count_of(const void *array) { return array ? (int)ORB_FIELD(const uint64_t, array, 0x18) : 0; }

// ---------------------------------------------------------------- the songs, the last one first

static char g_played[MOST][LONGEST];
static int g_count;
static void load(void) {
    static char text[MOST * LONGEST + 2];  // A file that fills all the room counts as too large.
    g_count = 0;
    if (!orb->option_read("recently-played.txt", text, sizeof(text))) return;
    for (char *line = text; *line && g_count < MOST;) {
        const size_t n = strcspn(line, "\r\n");
        if (n && n < LONGEST) memcpy(g_played[g_count], line, n), g_played[g_count++][n] = 0;
        line += n, line += strspn(line, "\r\n");
    }
}
static void save(void) {
    static char text[MOST * LONGEST + 1];
    size_t n = 0;
    for (int i = 0; i < g_count; i++) n += (size_t)snprintf(text + n, sizeof(text) - n, "%s\n", g_played[i]);
    text[n] = 0;
    orb->option_write("recently-played.txt", text);
}
static bool forget(int most) { return g_count > most ? g_count = most, true : false; }
static void played(void *id) {  // A System.String.
    const int n = id ? BS_FIELD(int, id, 0x10) : 0, most = g_keep[keep.now];
    char name[LONGEST];
    if (n < 1 || n >= LONGEST) return;
    for (int i = 0; i < n; i++) {
        const uint16_t c = BS_FIELD(uint16_t, id, 0x14 + 2 * i);
        if (c < 32 || c > 126) return;
        name[i] = (char)c;
    }
    name[n] = 0;
    if (!most) { if (forget(0)) save(); return; }
    forget(most - 1);
    memmove(g_played[1], g_played[0], (size_t)g_count * LONGEST);
    strcpy(g_played[0], name), g_count++;
    save();
}

// ---------------------------------------------------------------- the category

static struct picture g_icon;
static int g_tabs;            // How many are shown.
static void *g_hidden;        // The row of packs, while it is hidden.
static bool g_still;          // The list keeps its place while its content is made again.

static void show_history(void *self) {
    void *model = BS_FIELD(void *, self, f_model), *own = BS_FIELD(void *, self, f_own_packs), *first = count_of(own) ? BS_FIELD(void *, own, 0x20) : NULL;
    void *found[MOST];
    int n = 0;
    if (forget(g_keep[keep.now])) save();
    for (int i = 0; model && i < g_count; i++) {
        bool again = false;
        for (int k = 0; orb_on(&once) && k < i && !again; k++) again = !strcmp(g_played[k], g_played[i]);
        void *level = again ? NULL : BS_CODE(m_level_of, void *, void *, void *)(model, il2cpp_string_new(g_played[i]), m_level_of);
        if (level) found[n++] = level;  // On the stack, where the garbage collector sees them. Deleted songs are left out.
    }
    void *levels = il2cpp_array_new(k_level, (uintptr_t)n), *packs = il2cpp_array_new(k_pack, 1), *pack = il2cpp_object_new(k_pack), *name = il2cpp_string_new("Recently Played");
    for (int i = 0; i < n; i++) BS_SET_ITEM(levels, i, found[i]);
    // On Quest the pack has an id of its own. Here the game would ask the PlayStation Store who owns it, so it gets the one of the first pack of the game.
    void *id = first ? BS_FIELD(void *, first, f_pack_id) : il2cpp_string_new("custom_levelPack_HLP"), *sprite = picture_of(&g_icon, history, sizeof(history));
    BS_CODE(m_pack_new, void, void *, void *, void *, void *, void *, void *, int, void *, int)(pack, id, name, name, sprite, sprite, first ? BS_FIELD(int, first, f_pack_buy) : 0, levels,
                                                                                               first ? BS_FIELD(int, first, f_pack_rating) : 0, m_pack_new);
    BS_SET_ITEM(packs, 0, pack);
    BS_SET(self, f_nothing, BS_FIELD(void *, self, f_no_songs));
    BS_CODE(m_show, void, void *, void *)(self, packs, m_show);
}

static void (*o_tabs)(void *, int, void *, BsMethod *);
static void hk_tabs(void *self, int selected, void *enabled, BsMethod *method) {
    void *all = BS_FIELD(void *, self, f_tabs), *sprite = picture_of(&g_icon, history, sizeof(history));
    const int n = count_of(all), shown = count_of(enabled);
    bool there = false;
    for (int i = 0; i < n; i++) there |= BS_FIELD(int, BS_FIELD(void *, all, 0x20 + 8 * i), f_tab_category) == OURS;
    if (all && !there && sprite) {
        void *more = il2cpp_array_new(k_tab, (uintptr_t)n + 1), *tab = il2cpp_object_new(k_tab);
        BS_CODE(m_tab_new, void, void *)(tab, m_tab_new);
        BS_FIELD(int, tab, f_tab_category) = OURS;
        BS_SET(tab, f_tab_text, il2cpp_string_new(""));
        BS_SET(tab, f_tab_icon, sprite);
        for (int i = 0; i < n; i++) BS_SET_ITEM(more, i, BS_FIELD(void *, all, 0x20 + 8 * i));
        BS_SET_ITEM(more, n, tab);
        BS_SET(self, f_tabs, more);
        there = true;
    }
    if (there && enabled) {
        void *more = il2cpp_array_new(k_category, (uintptr_t)shown + 1);
        memcpy(&BS_FIELD(int, more, 0x20), &BS_FIELD(int, enabled, 0x20), (size_t)shown * 4);
        BS_FIELD(int, more, 0x20 + 4 * shown) = OURS;
        enabled = more;
    }
    g_tabs = count_of(enabled);
    o_tabs(self, selected, enabled, method);
}
static void (*o_tabs_shown)(void *, bool, bool, bool, BsMethod *);
static void hk_tabs_shown(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    static void *wide;
    void *icons = BS_FIELD(void *, self, f_icons);
    if (g_tabs > 4 && wide != self && bs_alive(icons)) {  // There is room for four.
        void *tr = CALL(comp_tr, void *, (void *), self);
        const struct vec2 from = CALL(pivot_of, struct vec2, (void *), tr);  // The game moves it to the middle after the page was open once.
        const struct vec3 at = { 45 * (1 - from.x), 15 * (0.5f - from.y), 0 };  // The right edge, halfway up.
        CALL(size, void, (void *, struct vec2), tr, (struct vec2){ 45, 15 });
        CALL(place, void, (void *, const struct vec3 *), CALL(comp_tr, void *, (void *), icons), &at);
        wide = self;
    }
    o_tabs_shown(self, first, added, enabling, method);
}
static void (*o_content)(void *, int, BsMethod *);
static void hk_content(void *self, int category, BsMethod *method) {
    void *packs = BS_FIELD(void *, self, f_packs);
    if (category == OURS) show_history(self); else o_content(self, category, method);
    if (!bs_alive(packs)) return;
    if (category == OURS) activate(CALL(comp_go, void *, (void *), packs), false), g_hidden = packs;
    else if (g_hidden == packs && (category == 1 || category == 2)) activate(CALL(comp_go, void *, (void *), packs), true), g_hidden = NULL;  // Only these two show it.
}
// Back from a song, which is now the first one of the list.
static void (*o_lists_shown)(void *, bool, bool, bool, BsMethod *);
static void hk_lists_shown(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    void *categories = BS_FIELD(void *, self, f_categories);
    if (!added && bs_alive(categories) && BS_CODE(m_selected, int, void *)(categories, m_selected) == OURS) g_still = true, hk_content(self, OURS, NULL), g_still = false;
    o_lists_shown(self, first, added, enabling, method);
}
static void (*o_scroll)(void *, float, bool, BsMethod *);
static void hk_scroll(void *self, float to, bool animated, BsMethod *method) { if (!g_still) o_scroll(self, to, animated, method); }
static void (*o_present)(void *, BsMethod *);
static void hk_present(void *self, BsMethod *method) { if (!g_still) o_present(self, method); }

static void (*o_install)(void *, BsMethod *);
static void hk_install(void *self, BsMethod *method) {
    o_install(self, method);
    void *setup = BS_FIELD(void *, self, f_setup), *level = setup ? BS_FIELD(void *, setup, f_level) : NULL;
    if (level) played(BS_FIELD(void *, level, f_level_id));
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && ORB_HAS(option_write);
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
#define X(id, name) ok = ok && (k_##id = bs_class(name));
    CLASSES(X)
#undef X
    if (!ok || !bs_hook(TABS, "Setup", 2, (void *)hk_tabs, (void **)&o_tabs) || !bs_hook(TABS, "DidActivate", 3, (void *)hk_tabs_shown, (void **)&o_tabs_shown)
        || !bs_hook(LISTS, "UpdateSecondChildControllerContent", 1, (void *)hk_content, (void **)&o_content) || !bs_hook(LISTS, "DidActivate", 3, (void *)hk_lists_shown, (void **)&o_lists_shown)
        || !bs_hook("HMUI.ScrollView", "ScrollTo", 2, (void *)hk_scroll, (void **)&o_scroll) || !bs_hook("LevelCollectionNavigationController", "PresentViewControllersForPack", 0, (void *)hk_present, (void **)&o_present)
        || !bs_hook("GameplayCoreInstaller", "InstallBindings", 0, (void *)hk_install, (void **)&o_install)) return false;
    load();
    return true;
}
ORB_MOD("RecentlyPlayed", start, &once, &keep)
