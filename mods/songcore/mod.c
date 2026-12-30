// SongCore: what a map says about itself, in the game: names of its difficulties and modes, the number of sabers and the lines of 360 degree maps.
// After Quest SongCore by raineaeternal and contributors (MIT, LICENSE.upstream), 851cb601d6862c82e5e5d283cfa243ec16489b5e:
// src/Hooks/CustomLabelHooks.cpp, OneSaberHooks.cpp, NoteSpawnLinesHooks.cpp and src/Overrides; colors.h, list.h and pictures.h name theirs. It also adds the songs themselves, by a PS4 way: songs.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#include "songs.h"
#define ORB_UNLOADED() songs_remove()
#include "list.h"
#include "orbeats_room.h"

ORB_SWITCH(own_tab, "Tab for your songs", true)
ORB_SWITCH(labels, "Difficulty names from the map", true)
ORB_SWITCH(sabers, "Maps can change the number of sabers", true)
ORB_SWITCH(notes, "Note colors from the map", true)
ORB_SWITCH(walls, "Wall colors from the map", true)
ORB_SWITCH(lights, "Light colors from the map", true)

#define VIEW "StandardLevelDetailView"
#define DIFFICULTIES "BeatmapDifficultySegmentedControlController"
#define CHARACTERISTICS "BeatmapCharacteristicSegmentedControlController"
#define SETUP "GameplayCoreSceneSetupData"
#define SCENES "StandardLevelScenesTransitionSetupDataSO"
#define FIELDS(X) \
    X(modes, VIEW, "_beatmapCharacteristicSegmentedControlController") \
    X(diffs, VIEW, "_beatmapDifficultySegmentedControlController") \
    X(key, VIEW, "<beatmapKey>k__BackingField") \
    X(diff_control, DIFFICULTIES, "_difficultySegmentedControl") \
    X(diff_list, DIFFICULTIES, "_difficulties") \
    X(mode_control, CHARACTERISTICS, "_segmentedControl") \
    X(mode_list, CHARACTERISTICS, "_currentlyAvailableBeatmapCharacteristics") \
    X(texts, "HMUI.TextSegmentedControl", "_texts") \
    X(disabled, "HMUI.TextSegmentedControl", "_disabledIndexes") \
    X(text_size, "HMUI.TextSegmentedControl", "_fontSize") \
    X(text_cells, "HMUI.SegmentedControl", "_cells") \
    X(cell_text, "HMUI.TextSegmentedControlCell", "_text") \
    X(icons, "HMUI.IconSegmentedControl", "_dataItems") \
    X(hint, "HMUI.IconSegmentedControl/DataItem", "<hintText>k__BackingField") \
    X(cell_icon, "HMUI.IconSegmentedControl/DataItem", "<icon>k__BackingField") \
    X(selected, "HMUI.SegmentedControl", "_selectedCellNumber") \
    X(name, "BeatmapCharacteristicSO", "_serializedName")
#define GAME_FIELDS(X) \
    X(setup, "GameplayCoreInstaller", "_sceneSetupData") \
    X(played, SETUP, "beatmapKey") \
    X(init, "SaberManager", "_initData") \
    X(one, "SaberManager/InitData", "oneSaberMode")
#define X(id, cls, name) static int f_##id;
FIELDS(X) GAME_FIELDS(X)
#undef X
static BsMethod *m_texts, *m_icons, *m_select;
static bool g_names, g_has_list, g_colors;  // Everything for the names, the list and the colours was found.
static const char *(*il2cpp_class_get_name)(BsClass *);

struct key { void *mode; int difficulty, unused; void *level; };  // BeatmapKey

static bool ascii(void *string, char *out, size_t size) {
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    if (n < 1 || (size_t)n >= size) return false;
    for (int i = 0; i < n; i++) {
        const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i);
        if (c < 33 || c > 126) return false;
        out[i] = (char)c;
    }
    out[n] = 0;
    return true;
}
static bool mode_name(void *mode, char out[32]) { return bs_alive(mode) && ascii(BS_FIELD(void *, mode, f_name), out, 32); }

// The objects of an array or a List<T>, whichever the game made.
struct items { void *array; int count; };
static struct items items_of(void *from) {
    struct items none = { NULL, 0 };
    if (!from) return none;
    const char *type = il2cpp_class_get_name(BS_FIELD(BsClass *, from, 0));
    void *array = from;
    uint64_t count = BS_FIELD(uint32_t, from, 0x18);  // Of both.
    if (type && !strcmp(type, "List`1")) array = BS_FIELD(void *, from, 0x10);
    else if (!type || !strstr(type, "[]")) return none;
    if (!array || count > 32 || count > BS_FIELD(uint64_t, array, 0x18)) return none;
    return (struct items){ array, (int)count };
}
static void **item(struct items list, int i) { return &BS_FIELD(void *, list.array, 0x20 + 8 * i); }

// The game's own names are short. Those of maps get two lines and smaller letters, so they stay in their cells.
static void fit_names(void *control) {
    const struct items cells = items_of(BS_FIELD(void *, control, f_text_cells));
    const float size = BS_FIELD(float, control, f_text_size);
    for (int i = 0; i < cells.count; i++) {
        void *cell = *item(cells, i), *tmp = bs_alive(cell) ? BS_FIELD(void *, cell, f_cell_text) : NULL;
        if (!bs_alive(tmp)) continue;
        void *tr = CALL(comp_tr, void *, (void *), tmp);
        CALL(anchor_min, void, (void *, struct vec2), tr, (struct vec2){ 0, 0 });
        CALL(anchor_max, void, (void *, struct vec2), tr, (struct vec2){ 1, 1 });
        CALL(position, void, (void *, struct vec2), tr, (struct vec2){ 0, 0 });
        CALL(size, void, (void *, struct vec2), tr, (struct vec2){ -1, 0 });
        CALL(text_wrap, void, (void *, bool), tmp, true);
        CALL(text_min, void, (void *, float), tmp, 1.4f);
        CALL(text_max, void, (void *, float), tmp, size > 1.4f ? size : 4);
        CALL(text_fit, void, (void *, bool), tmp, true);
        CALL(text_cut, void, (void *, int), tmp, 1);
    }
}
// The game has just made these texts for its cells. The new ones take their places, then the cells are made again.
static void name_difficulties(void *view, const struct details *d) {
    const struct key *key = &BS_FIELD(struct key, view, f_key);
    void *controller = BS_FIELD(void *, view, f_diffs), *control = bs_alive(controller) ? BS_FIELD(void *, controller, f_diff_control) : NULL;
    char mode[32];
    if (!bs_alive(control) || !mode_name(key->mode, mode)) return;
    void *texts = BS_FIELD(void *, control, f_texts), *list = BS_FIELD(void *, controller, f_diff_list);  // List<BeatmapDifficulty>: numbers of four bytes.
    const struct items cells = items_of(texts);
    if (!list || !cells.count || BS_FIELD(int, list, 0x18) != cells.count || !BS_FIELD(void *, list, 0x10)) return;
    int changed = 0;
    for (int i = 0; i < cells.count; i++) {
        const struct diff *own = diff_of(d, mode, BS_FIELD(int, BS_FIELD(void *, list, 0x10), 0x20 + 4 * i));
        void *text = own && own->label[0] ? il2cpp_string_new(own->label) : NULL;
        if (text) il2cpp_gc_wbarrier_set_field(cells.array, item(cells, i), text), changed++;
    }
    if (!changed) return;
    const int selected = BS_FIELD(int, control, f_selected);
    BS_CODE(m_texts, void, void *, void *, void *)(control, texts, BS_FIELD(void *, control, f_disabled), m_texts);
    if (g_pictures) fit_names(control);  // Then the functions for texts are there.
    if (selected >= 0 && selected < cells.count) BS_CODE(m_select, void, void *, int)(control, selected, m_select);
}
static void name_modes(void *view, const struct details *d) {  // The names are shown when the icon is pointed at.
    void *controller = BS_FIELD(void *, view, f_modes), *control = bs_alive(controller) ? BS_FIELD(void *, controller, f_mode_control) : NULL;
    if (!bs_alive(control)) return;
    void *icons = BS_FIELD(void *, control, f_icons);
    const struct items cells = items_of(icons), modes = items_of(BS_FIELD(void *, controller, f_mode_list));
    if (!cells.count || cells.count != modes.count) return;
    int changed = 0;
    for (int i = 0; i < cells.count; i++) {
        char name[32];
        const struct mode *own = mode_name(*item(modes, i), name) ? mode_of(d, name) : NULL;
        void *cell = *item(cells, i), *text = cell && own && own->label[0] ? il2cpp_string_new(own->label) : NULL;
        if (text) BS_SET(cell, f_hint, text), changed++;
        void *picture = cell && own ? map_picture(d->level, own->icon) : NULL;
        if (picture) BS_SET(cell, f_cell_icon, picture), changed++;
    }
    if (!changed) return;
    const int selected = BS_FIELD(int, control, f_selected);
    BS_CODE(m_icons, void, void *, void *)(control, icons, m_icons);
    if (selected >= 0 && selected < cells.count) BS_CODE(m_select, void, void *, int)(control, selected, m_select);
}
static const struct details *shown(void *view) {
    char level[64];
    return g_names && orb_on(&labels) && bs_alive(view) && ascii(BS_FIELD(struct key, view, f_key).level, level, sizeof(level)) ? details_of(level) : NULL;
}

static void (*o_content)(void *, void *, int, void *, int, void *, void *, BsMethod *);
static void (*o_mode)(void *, void *, void *, BsMethod *);
static void hk_content(void *self, void *level, int allowed, void *forbidden, int difficulty, void *mode, void *player, BsMethod *method) {
    o_content(self, level, allowed, forbidden, difficulty, mode, player, method);
    const struct details *d = shown(self);
    if (!d || !d->modes) return;
    name_modes(self, d);
    name_difficulties(self, d);
}
static void hk_mode(void *self, void *controller, void *mode, BsMethod *method) {  // Another mode has other difficulties.
    o_mode(self, controller, mode, method);
    const struct details *d = shown(self);
    if (d && d->modes) name_difficulties(self, d);
}

// ---------------------------------------------------------------- the list of the song that is chosen

static void (*o_refresh)(void *, BsMethod *);
static void (*o_click)(void *, void *, BsMethod *);
static const struct diff *chosen(void *view, const struct details **d) {
    const struct key *key = &BS_FIELD(struct key, view, f_key);
    char level[64], mode[32];
    *d = ascii(key->level, level, sizeof(level)) ? details_of(level) : NULL;
    return *d && mode_name(key->mode, mode) ? diff_of(*d, mode, key->difficulty) : NULL;
}
static void look_up(void *view) {
    const struct key *key = &BS_FIELD(struct key, view, f_key);
    const struct details *d;
    const struct diff *own = chosen(view, &d);
    void *level = BS_FIELD(void *, view, f_view_level);
    void *stage = d && level && bs_alive(key->mode) ? CALL(stage_of, void *, (void *, void *, int), level, key->mode, key->difficulty) : NULL;
    collect(d, own, stage, &notes, &walls, &lights, &sabers);
}
static void hk_refresh(void *self, BsMethod *method) {
    o_refresh(self, method);
    if (!g_has_list) return;
    look_up(self);
    if (g_list.view == self) close_list();
    if (!g_entries && g_list.view != self) return;
    if (make_list(self)) activate(g_list.question, g_entries);
}
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (!g_list.view || !bs_alive(self) || !bs_alive(g_list.panel)) return;
    if (self == g_list.button) { bs_log("? clicked: %d rows, %s", g_entries, g_list.open ? "closes" : "opens"); if (g_list.open) close_list(); else open_list(); return; }
    if (!g_list.open) return;
    if (self == g_list.close) { close_list(); return; }
    if (self == g_list.more) { g_list.page = (g_list.page + 1) * PER_PAGE < g_entries ? g_list.page + 1 : 0; fill_list(); return; }
    for (int i = 0; i < PER_PAGE; i++) {
        const int at = g_list.page * PER_PAGE + i;
        if (self != g_list.row[i].flip || at >= g_entries || !g_entry[at].option) continue;
        flip_option(g_entry[at].option);
        look_up(g_list.view);
        fill_list();
        return;
    }
}

#include "live.h"

// ---------------------------------------------------------------- modes that the game does not know

static void *(*o_mode_named)(void *, void *, BsMethod *);
static void *hk_mode_named(void *self, void *name, BsMethod *method) {
    void *found = o_mode_named(self, name, method);
    char text[32];
    return found || !ascii(name, text, sizeof(text)) ? found : extra_characteristic(text);
}
static void loaded(void *model, unsigned works) {
    g_works = works, g_model = model;
    if (g_live && model) BS_KEEP(g_model);
    make_modes();
    songs_loaded(model, works);
}

// ---------------------------------------------------------------- in the song

static void (*o_scenes)(void *, void *, void *, bool, BsMethod *);
static int f_scenes_key, f_scenes_scheme, f_scenes_core, f_core_scheme;
static void hk_scenes(void *self, void *player, void *back, bool paused, BsMethod *method) {
    const struct key *key = &BS_FIELD(struct key, self, f_scenes_key);
    char level[64], mode[32];
    const struct diff *own = ascii(key->level, level, sizeof(level)) && mode_name(key->mode, mode) ? diff_of(details_of(level), mode, key->difficulty) : NULL;
    const unsigned allowed = (orb_on(&notes) ? NOTE_COLORS : 0) | (orb_on(&walls) ? WALL_COLORS : 0) | (orb_on(&lights) ? LIGHT_COLORS : 0);
    void *scheme = map_scheme(BS_FIELD(void *, self, f_scenes_scheme), own, allowed), *core = BS_FIELD(void *, self, f_scenes_core);
    if (scheme) {
        BS_SET(self, f_scenes_scheme, scheme);
        if (core) BS_SET(core, f_core_scheme, scheme);
        bs_log("%s: its own colors (%03x)", level, own->colors & allowed);
    }
    o_scenes(self, player, back, paused, method);
}

static int g_one_saber = -1;  // For the sabers that start next, and only for them: the tutorial has some, too.
static bool g_no_lines;
static void (*o_install)(void *, BsMethod *);
static void (*o_sabers)(void *, BsMethod *);
static void (*o_line)(void *, void *, BsMethod *);
static void hk_install(void *self, BsMethod *method) {
    void *setup = BS_FIELD(void *, self, f_setup);
    char level[64], mode[32];
    g_one_saber = -1, g_no_lines = false;
    if (setup) {
        const struct key *key = &BS_FIELD(struct key, setup, f_played);
        const struct diff *own = ascii(key->level, level, sizeof(level)) && mode_name(key->mode, mode) ? diff_of(details_of(level), mode, key->difficulty) : NULL;
        if (own) {
            if (orb_on(&sabers)) g_one_saber = own->one_saber;
            g_no_lines = own->lines == 0;
            if (own->one_saber >= 0 || g_no_lines) bs_log("%s: sabers %d, rotation lines %d", level, own->one_saber, own->lines);
        }
    }
    o_install(self, method);
}
static void hk_sabers(void *self, BsMethod *method) {
    if (of_other(self)) { o_sabers(self, method); return; }
    void *init = BS_FIELD(void *, self, f_init);
    if (g_one_saber >= 0 && init) BS_FIELD(bool, init, f_one) = g_one_saber;
    g_one_saber = -1;
    o_sabers(self, method);
}
static void hk_line(void *self, void *note, BsMethod *method) { if (!g_no_lines) o_line(self, note, method); }

bool songs_want_tab(void) { return orb_on(&own_tab); }
__attribute__((visibility("default"))) const struct orb_songs orbeats_songs_v1 = { ORB_SONGS_MARK, songs_early, loaded };

// The songs do not need any of this. So whatever is missing here is left out alone.
static bool start(void) {
    bool ok = bs_runtime_ready() && (il2cpp_class_get_name = (const char *(*)(BsClass *))orb->runtime("il2cpp_class_get_name"));
    g_live = ok && live_ready();
    if (!g_live) bs_log("songs that are installed while the game runs are shown after its next start");
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
    const bool names = ok && (m_texts = bs_method("HMUI.TextSegmentedControl", "SetTexts", 2)) && (m_icons = bs_method("HMUI.IconSegmentedControl", "SetData", 1))
        && (m_select = bs_method("HMUI.SegmentedControl", "SelectCellWithNumber", 1))
        && bs_hook(VIEW, "SetContent", 6, (void *)hk_content, (void **)&o_content)
        && bs_hook(VIEW, "HandleBeatmapCharacteristicSegmentedControlControllerDidSelectBeatmapCharacteristic", 2, (void *)hk_mode, (void **)&o_mode);
    g_names = names;
    if (!names) bs_log("maps cannot name their difficulties");
    if (!ok || !pictures_ready() || !bs_hook("BeatmapCharacteristicCollection", "GetBeatmapCharacteristicBySerializedName", 1, (void *)hk_mode_named, (void **)&o_mode_named)) bs_log("no Lawless, Lightshow and pictures of maps");
    g_has_list = ok && g_pictures && list_ready() && bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click) && bs_hook(VIEW, "RefreshContent", 0, (void *)hk_refresh, (void **)&o_refresh);
    if (!g_has_list) bs_log("no list of requirements");
    g_colors = ok && colors_ready() && (f_scenes_key = bs_field(SCENES, "<beatmapKey>k__BackingField")) >= 0 && (f_scenes_scheme = bs_field(SCENES, "<colorScheme>k__BackingField")) >= 0
        && (f_scenes_core = bs_field("LevelScenesTransitionSetupDataSO", "<gameplayCoreSceneSetupData>k__BackingField")) >= 0 && (f_core_scheme = bs_field(SETUP, "colorScheme")) >= 0
        && bs_hook(SCENES, "InitAndSetupScenes", 3, (void *)hk_scenes, (void **)&o_scenes);
    if (!g_colors) bs_log("maps cannot bring their own colors");
    GAME_FIELDS(X)
#undef X
    if (!ok || !bs_hook("GameplayCoreInstaller", "InstallBindings", 0, (void *)hk_install, (void **)&o_install)) { bs_log("maps cannot change the sabers or lines"); return true; }
    if (!room_ready()) bs_log("cannot tell the sabers of other players from yours");
    if (!bs_hook("SaberManager", "Start", 0, (void *)hk_sabers, (void **)&o_sabers)) bs_log("maps cannot change the number of sabers");
    if (!bs_hook("BeatLineManager", "HandleNoteWasSpawned", 1, (void *)hk_line, (void **)&o_line)) bs_log("maps cannot hide rotation lines");
    return true;
}
ORB_MOD("SongCore", start, &own_tab, &labels, &sabers, &notes, &walls, &lights)
