// Replays: records every finished song in solo and party, and plays it back with a button next to Play.
// Playback starts the level the normal way with the recorded modifiers, then moves the sabers as they were moved. The
// headset itself is never moved. The game is told that the result does not count, so nothing is saved or uploaded.
// By HyperNfs. It was a part of OrBeats until 0.10.
// SPDX-License-Identifier: GPL-3.0-only
#define ORB_UNLOADED() film_unload()
#include "film.h"
#include "replay.h"
static int f_time, f_state;
#include "watch.h"

#define FOLDER ORB_HOME "/replays"
ORB_CHOICE(view, "Watch replays in", 0, "First person", "Third person")
ORB_NUMBER(side, "Third person: to the right", 9, -50, 50, 1, 1, " m")
ORB_NUMBER(above, "Third person: higher", 3, -10, 50, 1, 1, " m")
ORB_NUMBER(behind, "Third person: behind", 20, -50, 80, 1, 1, " m")
ORB_NUMBER(turn, "Third person: turn", -15, -180, 180, 5, 0, "°")
ORB_SWITCH(head, "Third person: show the head", true)
ORB_CHOICE(what, "Record", 0, "Every finished song", "Only passed songs", "Nothing")
ORB_CHOICE(which, "Keep for each level", 0, "The last play", "The best score")
ORB_SWITCH(video, "Save replays to the Capture Gallery (experimental)", false)
ORB_MORE(&turn.option, &head, &said, &panel, &what, &which, &video)

// shortcut: 131072 frames, 18 minutes at 120 a second, the rest of a longer song is not recorded; raise when someone plays one
enum { MAX_FRAMES = 1 << 17, BUFFER = (MAX_FRAMES * sizeof(struct frame) + 0x3FFF) & ~0x3FFF, LAYER_AVATAR = 10, CUBE = 3 };
enum { IDLE, RECORD, PLAY };

#define METHODS(X) \
    X(clone, "UnityEngine.Object", "Internal_CloneSingleWithParent", 3) \
    X(remove, "UnityEngine.Object", "DestroyImmediate", 1) \
    X(name, "UnityEngine.Object", "get_name", 0) \
    X(go_active, "UnityEngine.GameObject", "SetActive", 1) \
    X(go_is_active, "UnityEngine.GameObject", "get_activeSelf", 0) \
    X(go_tr, "UnityEngine.GameObject", "get_transform", 0) \
    X(go_layer, "UnityEngine.GameObject", "set_layer", 1) \
    X(primitive, "UnityEngine.GameObject", "CreatePrimitive", 1) \
    X(find, "UnityEngine.GameObject", "Find", 1) \
    X(comp_tr, "UnityEngine.Component", "get_transform", 0) \
    X(comp_go, "UnityEngine.Component", "get_gameObject", 0) \
    X(comp_children, "UnityEngine.Component", "GetComponentsInChildren", 2) \
    X(tr_parent, "UnityEngine.Transform", "get_parent", 0) \
    X(tr_pos, "UnityEngine.Transform", "get_position_Injected", 1) \
    X(tr_rot, "UnityEngine.Transform", "get_rotation_Injected", 1) \
    X(tr_place, "UnityEngine.Transform", "SetPositionAndRotation_Injected", 2) \
    X(tr_local, "UnityEngine.Transform", "get_localPosition_Injected", 1) \
    X(tr_set_local, "UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2) \
    X(tr_scale, "UnityEngine.Transform", "set_localScale_Injected", 1) \
    X(rend_mat, "UnityEngine.Renderer", "get_sharedMaterial", 0) \
    X(rend_set_mat, "UnityEngine.Renderer", "set_sharedMaterial", 1) \
    X(text, "TMPro.TMP_Text", "set_text", 1) \
    X(min_width, "UnityEngine.UI.LayoutElement", "set_minWidth", 1) \
    X(get_min_width, "UnityEngine.UI.LayoutElement", "get_minWidth", 0) \
    X(press, "UnityEngine.UI.Button", "Press", 0)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define CALL(id, ret, types, ...) BS_CODE(m_##id, ret, BS_ARGS types)(__VA_ARGS__, m_##id)
#define BS_ARGS(...) __VA_ARGS__

#define SETUP "StandardLevelScenesTransitionSetupDataSO"
#define FIELDS(X) \
    X(play, "StandardLevelDetailView", "_actionButton") \
    X(practice, "StandardLevelDetailView", "_practiceButton") \
    X(view_key, "StandardLevelDetailView", "<beatmapKey>k__BackingField") \
    X(key, SETUP, "<beatmapKey>k__BackingField") \
    X(practising, SETUP, "<practiceSettings>k__BackingField") \
    X(modifiers, SETUP, "<gameplayModifiers>k__BackingField") \
    X(characteristic, "BeatmapCharacteristicSO", "_serializedName") \
    X(mod_first, "GameplayModifiers", "_energyType") \
    X(mod_last, "GameplayModifiers", "_smallCubes") \
    X(left_handed, "PlayerSpecificSettings", "_leftHanded") \
    X(height, "PlayerSpecificSettings", "_playerHeight") \
    X(auto_height, "PlayerSpecificSettings", "_automaticPlayerHeight") \
    X(auto_restart, "PlayerSpecificSettings", "_autoRestart") \
    X(jump_type, "PlayerSpecificSettings", "_noteJumpDurationTypeSettings") \
    X(jump_duration, "PlayerSpecificSettings", "_noteJumpFixedDuration") \
    X(jump_offset, "PlayerSpecificSettings", "_noteJumpStartBeatOffset") \
    X(time, "AudioTimeSyncController", "_songTime") \
    X(state, "AudioTimeSyncController", "_state") \
    X(left, "SaberManager", "_leftSaber") \
    X(right, "SaberManager", "_rightSaber") \
    X(override, "PlayerTransforms", "_overrideHeadPos") \
    X(head_pos, "PlayerTransforms", "_headWorldPos") \
    X(head_rot, "PlayerTransforms", "_headWorldRot") \
    X(local_pos, "PlayerTransforms", "_headPseudoLocalPos") \
    X(local_z, "PlayerTransforms", "_headPseudoLocalZOnlyPos") \
    X(end_state, "LevelCompletionResults", "levelEndStateType") \
    X(end_action, "LevelCompletionResults", "levelEndAction") \
    X(invalid, "LevelCompletionResults", "invalidated") \
    X(score, "LevelCompletionResults", "modifiedScore")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X

#define CLASSES(X) \
    X(button, "UnityEngine.UI.Button") X(tmp, "TMPro.TextMeshProUGUI") X(localized, "BGLib.Polyglot.LocalizedTextMeshProUGUI") \
    X(layout, "UnityEngine.UI.LayoutElement") X(transforms, "PlayerTransforms") X(renderer, "UnityEngine.MeshRenderer") \
    X(collider, "UnityEngine.Collider")
#define X(id, cls) static BsClass *k_##id;
CLASSES(X)
#undef X

static struct replay g_info;        // of the song that is recorded or played
static struct frame *g_frames;
static uint32_t g_at;
static char g_name[128];
static int g_mode;
static bool g_wanted;               // the Replay button was pressed
static bool g_filmed;               // this replay is saved as a video. A restart makes a new one
static void *g_clock, *g_manager, *g_transforms;
static void *g_ghost[2];            // the head in third person
static int g_frame, g_tries;               // frames left to make it in
static void *g_button, *g_view;     // the Replay button and the song page it is on

static void (*o_refresh)(void *, const BsMethod *);
static void (*o_click)(void *, void *, const BsMethod *);
static void (*o_setup)(void *, void *, void *, bool, const BsMethod *);
static void (*o_finish)(void *, void *, void *, const BsMethod *);
static void (*o_sabers)(void *, const BsMethod *);
static void (*o_clock)(void *, const BsMethod *);

static void *tr_of(void *component) { return CALL(comp_tr, void *, (void *), component); }
static void *go_of(void *component) { return CALL(comp_go, void *, (void *), component); }

// Keeps the C# half from being freed while a pointer here still names it.
static void keep(void **slot, uint32_t *handle, void *obj) {
    if (*slot == obj) return;
    if (*handle) il2cpp_gchandle_free(*handle);
    *handle = obj ? il2cpp_gchandle_new(obj, false) : 0;
    *slot = obj;
}

static void *children(void *component, BsClass *k, int *count) {
    void *all = CALL(comp_children, void *, (void *, void *, bool), component, il2cpp_type_get_object(il2cpp_class_get_type(k)), true);
    *count = all ? BS_FIELD(int, all, 0x18) : 0;
    return all;
}
#define ITEM(a, i) BS_FIELD(void *, a, 0x20 + 8 * (i))

static void *first(void *component, BsClass *k) {
    int n;
    void *all = children(component, k, &n);
    return n ? ITEM(all, 0) : NULL;
}

// ---------------------------------------------------------------- files

static bool name_of(char *out, size_t size, const void *key) {  // key: BeatmapKey is characteristic, difficulty, level id
    void *characteristic = BS_FIELD(void *, key, 0), *level = BS_FIELD(void *, key, 0x10), *s;
    if (!characteristic || !level || !(s = BS_FIELD(void *, characteristic, f_characteristic))) return false;
    char word[32];
    int n = 0;
    for (; n < 31 && n < BS_FIELD(int, s, 0x10); n++) {
        uint16_t c = BS_FIELD(uint16_t, s, 0x14 + 2 * n);
        word[n] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? (char)c : '_';
    }
    word[n] = 0;
    replay_name(out, size, &BS_FIELD(uint16_t, level, 0x14), BS_FIELD(int, level, 0x10), word, BS_FIELD(int, key, 8));
    return true;
}

static void path_of(char *out, size_t size, const char *name) { snprintf(out, size, FOLDER "/%s.bsr", name); }

static bool transfer(ssize_t (*step)(int, void *, size_t), int fd, void *data, size_t size) {
    for (size_t done = 0; done < size;) {
        ssize_t n = step(fd, (char *)data + done, size - done);
        if (n <= 0) return false;
        done += n;
    }
    return true;
}
static ssize_t read_step(int fd, void *data, size_t size) { return (ssize_t)sceKernelRead(fd, data, size); }
static ssize_t write_step(int fd, void *data, size_t size) { return (ssize_t)sceKernelWrite(fd, data, size); }

static bool read_start(int fd, struct replay *info) {
    memset(info, 0, sizeof(*info));
    if (!transfer(read_step, fd, info, REPLAY_OLD)) return false;
    if (!memcmp(info->mark, "BSR1", 4)) return memcpy(info->mark, REPLAY_MARK, 4), true;  // Before 1.2 there was no score.
    return !memcmp(info->mark, REPLAY_MARK, 4) && transfer(read_step, fd, &info->score, sizeof(info->score));
}
static bool read_info(const char *name, struct replay *info) {
    char path[192];
    path_of(path, sizeof(path), name);
    int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    bool ok = read_start(fd, info);
    sceKernelClose(fd);
    return ok;
}

static bool buffer(void) {
    void *memory = NULL;
    if (!g_frames && sceKernelMmap(0, BUFFER, 3, 0x1000 | 0x2, -1, 0, &memory) >= 0) g_frames = memory;
    if (!g_frames) bs_log("no memory for a replay");
    return g_frames != NULL;
}

static bool load(void) {
    char path[192];
    path_of(path, sizeof(path), g_name);
    if (!buffer()) return false;
    int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    bool ok = read_start(fd, &g_info) && g_info.frames <= MAX_FRAMES;
    size_t size = ok ? g_info.frames * sizeof(struct frame) : 0;
    char extra;
    ok = ok && transfer(read_step, fd, g_frames, size) && sceKernelRead(fd, &extra, 1) == 0;
    sceKernelClose(fd);
    const char *why = ok ? replay_wrong(&g_info, g_frames, sizeof(g_info) + size) : "wrong size";
    if (why) { bs_log("%s: %s", path, why); return false; }
    return true;
}

// Written beside the old file and then renamed, so a crash cannot lose the replay that was there.
static void save(bool cleared, uint32_t score) {
    struct replay old;
    char path[192], fresh[200];
    if (g_info.frames < 2) return;
    const char *why = !read_info(g_name, &old) ? NULL : !cleared && old.cleared ? "failed, the finished one stays" : which.now && cleared == old.cleared && old.score > score ? "the better one stays" : NULL;
    if (why) { bs_log("%s: %s", g_name, why); return; }
    g_info.cleared = cleared, g_info.score = score;
    path_of(path, sizeof(path), g_name);
    snprintf(fresh, sizeof(fresh), "%s.new", path);
    int fd = bs_create(fresh);
    bool ok = fd >= 0 && transfer(write_step, fd, &g_info, sizeof(g_info)) && transfer(write_step, fd, g_frames, g_info.frames * sizeof(struct frame));
    if (fd >= 0) sceKernelClose(fd);
    if (ok) ok = sceKernelRename(fresh, path) >= 0;
    if (!ok) sceKernelUnlink(fresh);
    bs_log("%s: %s, %u frames, %d seconds", path, ok ? "saved" : "CANNOT BE SAVED", g_info.frames, (int)g_frames[g_info.frames - 1].t);
}

// ---------------------------------------------------------------- the button

// The row of Play and Practice ends where PlaylistManager's "+" and SongCore's "?" are. Three buttons fit only when all of them are narrower.
static void narrow(void *view, bool on) {
    enum { MOST = 4 };
    static void *row;              // the row that is narrow now
    static uint32_t row_handle;
    static float was[2][MOST];     // how wide Play and Practice are without us
    void *two[2] = { BS_FIELD(void *, view, f_play), BS_FIELD(void *, view, f_practice) };
    if (!bs_alive(two[0]) || !bs_alive(two[1])) return;
    void *this = CALL(tr_parent, void *, (void *), tr_of(two[1]));
    if (on == (row == this)) return;
    for (int k = 0; k < 2; k++) {
        int n;
        void *layout = children(tr_of(two[k]), k_layout, &n);
        for (int i = 0; i < n && i < MOST; i++) {
            if (on) was[k][i] = CALL(get_min_width, float, (void *), ITEM(layout, i));
            CALL(min_width, void, (void *, float), ITEM(layout, i), on ? 16 : was[k][i]);
        }
    }
    const float size = on ? 0.9f : 1;
    CALL(tr_scale, void, (void *, const struct vec3 *), this, &(struct vec3){ size, size, size });
    keep(&row, &row_handle, on ? this : NULL);
}

static bool make_button(void *view, void *practice) {
    if (bs_alive(g_button) && g_view == view) return true;
    static uint32_t button_handle, view_handle;
    if (bs_alive(g_button)) CALL(remove, void, (void *), go_of(g_button));
    void *go = CALL(clone, void *, (void *, void *, bool), go_of(practice), CALL(tr_parent, void *, (void *), tr_of(practice)), false);
    if (!bs_alive(go)) return false;
    void *tr = CALL(go_tr, void *, (void *), go);
    if (!bs_alive(tr)) { CALL(remove, void, (void *), go); return false; }
    void *text = first(tr, k_tmp), *old = first(tr, k_localized);
    if (old) CALL(remove, void, (void *), old);  // it would write Practice again
    if (text) CALL(text, void, (void *, void *), text, il2cpp_string_new("REPLAY"));
    int n;
    void *layout = children(tr, k_layout, &n);
    for (int i = 0; i < n; i++) CALL(min_width, void, (void *, float), ITEM(layout, i), 16);
    void *button = first(tr, k_button);
    if (!bs_alive(button)) { CALL(remove, void, (void *), go); return false; }
    keep(&g_button, &button_handle, button);
    keep(&g_view, &view_handle, view);
    bs_log("button made");
    return g_button != NULL;
}

static void hk_refresh(void *self, const BsMethod *method) {
    o_refresh(self, method);
    void *practice = BS_FIELD(void *, self, f_practice);
    char name[128];
    struct replay info;
    if (!bs_alive(practice)) return;
    // Practice is hidden where a level is only picked, as in multiplayer.
    bool show = CALL(go_is_active, bool, (void *), go_of(practice)) && name_of(name, sizeof(name), &BS_FIELD(char, self, f_view_key)) && read_info(name, &info);
    if (show ? make_button(self, practice) : bs_alive(g_button) && g_view == self) {
        CALL(go_active, void, (void *, bool), go_of(g_button), show);
        narrow(self, show);
    }
}

static bool watching(void);
static void press_panel(int key);
static void hk_click(void *self, void *event, const BsMethod *method) {
    const int key = panel_key(self);
    if (key >= 0) { o_click(self, event, method); if (watching()) press_panel(key); return; }
    if (bs_alive(g_button) && bs_alive(g_view)) {
        void *play = BS_FIELD(void *, g_view, f_play);
        if (self == play || self == BS_FIELD(void *, g_view, f_practice)) g_wanted = false;
        if (self == g_button) {
            o_click(self, event, method);
            g_wanted = bs_alive(play) && bs_alive(g_view) && name_of(g_name, sizeof(g_name), &BS_FIELD(char, g_view, f_view_key)) && load();
            bs_log("replay of %s: %s", g_name, g_wanted ? "starting" : "not possible");
            if (g_wanted) CALL(press, void, (void *), play);
            return;
        }
    }
    o_click(self, event, method);
}

// ---------------------------------------------------------------- start and end of a level

static void *copy_plain(void *obj) {
    BsClass *k = BS_FIELD(void *, obj, 0);
    int size = il2cpp_class_instance_size(k);
    if (size < 16) return NULL;
    void *copy = il2cpp_object_new(k);
    if (!copy) return NULL;
    memcpy((char *)copy + 16, (char *)obj + 16, size - 16);  // both kinds hold only plain values
    return copy;
}

#define SETTINGS(X) \
    X(left_handed, uint8_t) X(auto_height, uint8_t) X(height, float) X(jump_type, int32_t) X(jump_duration, float) X(jump_offset, float)

static void hk_setup(void *self, void *settings, void *back, bool paused, const BsMethod *method) {
    char name[128];
    void *modifiers = BS_FIELD(void *, self, f_modifiers);
    bool usable = modifiers && settings && !BS_FIELD(void *, self, f_practising) && name_of(name, sizeof(name), &BS_FIELD(char, self, f_key));
    bool play = usable && g_wanted && !strcmp(name, g_name);
    g_wanted = false;
    g_at = 0;
    g_manager = NULL;
    g_mode = play ? PLAY : usable && what.now != 2 && buffer() ? RECORD : IDLE;
    film_end(false);  // The last level did not end the usual way.
    g_filmed = false;
    if (play) {
        modifiers = copy_plain(modifiers);
        void *copy = copy_plain(settings);
        if (!modifiers || !copy) {
            bs_log("no memory for replay settings; starting a normal level");
            g_mode = IDLE;
            o_setup(self, settings, back, paused, method);
            return;
        }
        settings = copy;
        memcpy(&BS_FIELD(uint8_t, modifiers, f_mod_first), g_info.modifiers, sizeof(g_info.modifiers));
        BS_SET(self, f_modifiers, modifiers);
#define X(id, type) BS_FIELD(type, settings, f_##id) = g_info.id;
        SETTINGS(X)
#undef X
        BS_FIELD(bool, settings, f_auto_restart) = false;  // a failed replay would start over for ever
        if ((g_filmed = orb_on(&video))) film_open();
        else bs_log("video: Capture Gallery export is off for this replay");
    } else if (g_mode == RECORD) {
        strcpy(g_name, name);
        g_info = (struct replay){ .frames = 0 };
        memcpy(g_info.mark, REPLAY_MARK, 4);
        memcpy(g_info.modifiers, &BS_FIELD(uint8_t, modifiers, f_mod_first), sizeof(g_info.modifiers));
#define X(id, type) g_info.id = BS_FIELD(type, settings, f_##id);
        SETTINGS(X)
#undef X
    }
    bs_log("level %s: %s", usable ? name : "(practice)", play ? "replay" : g_mode ? "recording" : "nothing");
    o_setup(self, settings, back, paused, method);
}

static void hk_finish(void *self, void *setup, void *results, const BsMethod *method) {
    int mode = g_mode;
    bool restart = results && BS_FIELD(int, results, f_end_action) == 2;
    int state = results ? BS_FIELD(int, results, f_end_state) : 0;  // 0 left early, 1 cleared, 2 failed
    if (mode == PLAY) watch_finish();
    if (mode == PLAY) film_end(!restart);  // Leaving early keeps what was seen so far.
    if (!restart) g_mode = IDLE;
    g_manager = NULL;
    if (mode == PLAY && results) BS_FIELD(bool, results, f_invalid) = true;
    if (mode == RECORD && state && (state == 1 || !what.now)) save(state == 1, (uint32_t)BS_FIELD(int, results, f_score));
    if (mode == RECORD) g_info.frames = 0;
    o_finish(self, setup, results, method);
}

// ---------------------------------------------------------------- every frame

// Not in its Update: the mods for the maps have that one.
static void hk_clock(void *self, const BsMethod *method) {
    static uint32_t handle;
    if (g_mode != IDLE) keep(&g_clock, &handle, self);
    o_clock(self, method);
}

// A head and a headset out of two boxes, so that third person shows more than two sabers.
static const struct { struct vec3 size; float at[3]; } part[2] = { { { 0.17f, 0.23f, 0.19f }, { 0, 0, -0.08f } }, { { 0.19f, 0.1f, 0.1f }, { 0, 0.03f, 0.06f } } };

static void make_ghost(void *saber) {
    int n;
    void *all = children(saber, k_renderer, &n), *material = NULL;
    for (int i = 0; i < n; i++) {  // SaberHandle, the only solid part of the game's saber
        void *s = CALL(name, void *, (void *), ITEM(all, i));
        if (s && BS_FIELD(int, s, 0x10) == 11 && BS_FIELD(uint16_t, s, 0x14 + 2 * 5) == 'H') material = CALL(rend_mat, void *, (void *), ITEM(all, i));
    }
    if (!material) { if (!--g_tries) bs_log("NOT SHOWN: the head, no saber handle found"); return; }  // the sabers come a little later
    static uint32_t handle[2];
    g_tries = 0;
    for (int i = 0; i < 2; i++) {
        void *go = ((void *(*)(int, const BsMethod *))*(void *const *)m_primitive)(CUBE, m_primitive);
        void *tr = go ? CALL(go_tr, void *, (void *), go) : NULL, *renderer = tr ? first(tr, k_renderer) : NULL, *collider = tr ? first(tr, k_collider) : NULL;
        if (!renderer) { bs_log("NOT SHOWN: the head, no box"); return; }
        if (collider) CALL(remove, void, (void *), collider);
        CALL(rend_set_mat, void, (void *, void *), renderer, material);
        CALL(go_layer, void, (void *, int), go, LAYER_AVATAR);
        CALL(tr_scale, void, (void *, const struct vec3 *), tr, &part[i].size);
        keep(&g_ghost[i], &handle[i], tr);
    }
}

static void place(void *tr, const struct pose *at) { CALL(tr_place, void, (void *, const float *, const float *), tr, at->p, at->q); }

// This object holds the headset camera and both hands.
static struct { float at[3], turn[4]; bool known, outside; } g_stand;
static void stand(bool outside) {
    if (!bs_alive(g_manager)) return;
    void *tr = tr_of(g_manager);
    if (!g_stand.known) CALL(tr_local, void, (void *, float *), tr, g_stand.at), g_stand.known = true;
    const float half = orb_number(&turn) * (float)M_PI / 360;
    const float at[3] = { g_stand.at[0] + orb_number(&side), g_stand.at[1] + orb_number(&above), g_stand.at[2] - orb_number(&behind) };
    const float way[2][4] = { { 0, 0, 0, 1 }, { 0, sinf(half), 0, cosf(half) } };
    CALL(tr_set_local, void, (void *, const float *, const float *), tr, outside ? at : g_stand.at, way[outside]);
    g_stand.outside = outside, g_tries = outside && orb_on(&head) && !bs_alive(g_ghost[0]) ? 600 : 0;
    for (int i = 0; i < 2; i++) if (bs_alive(g_ghost[i])) CALL(go_active, void, (void *, bool), go_of(g_ghost[i]), outside);
}

static void begin(void *manager) {
    g_manager = manager;
    g_transforms = first(manager, k_transforms);
    BS_KEEP(g_manager), BS_KEEP(g_transforms);
    g_ghost[0] = g_ghost[1] = NULL;
    g_tries = 0, g_stand.known = g_stand.outside = false;
    if (g_mode == PLAY) watch_begin(g_clock);
    if (!g_transforms) {
        bs_log("NOT FOUND: the player in this level");
        if (g_mode == RECORD) g_mode = IDLE;  // Keep PLAY so the result is still invalidated.
        film_end(false);
        return;
    }
    if (g_mode == PLAY && g_filmed) {
        if (g_film_stop) film_open();  // Restarted: there was no setup, and the recorder was closed.
        film_go();
    }
    if (g_mode == PLAY && view.now) stand(true);
}

static void record(void *const saber[2]) {
    uint32_t n = g_info.frames;
    float t = BS_FIELD(float, g_clock, f_time);
    if (BS_FIELD(int, g_clock, f_state) || !(fabsf(t) < 1e5f) || n >= MAX_FRAMES || (n && !(t > g_frames[n - 1].t))) return;  // paused or not started
    struct frame *f = &g_frames[n];
    f->t = t;
    for (int i = 0; i < 2; i++) {
        void *tr = tr_of(saber[i]);
        CALL(tr_pos, void, (void *, float *), tr, f->saber[i].p);
        CALL(tr_rot, void, (void *, float *), tr, f->saber[i].q);
    }
    memcpy(f->head.p, &BS_FIELD(float, g_transforms, f_head_pos), 12);
    memcpy(f->head.q, &BS_FIELD(float, g_transforms, f_head_rot), 16);
    memcpy(f->local, &BS_FIELD(float, g_transforms, f_local_pos), 12);
    f->local[3] = BS_FIELD(float, g_transforms, f_local_z + 8);
    if (++g_info.frames == MAX_FRAMES) bs_log("this song is too long, the rest is not recorded");
}

static void play(void *const saber[2]) {
    watch(g_clock, g_frames[g_info.frames - 1].t);
    struct frame f = replay_at(g_frames, g_info.frames, &g_at, BS_FIELD(float, g_clock, f_time));
    for (int i = 0; i < 2; i++) place(tr_of(saber[i]), &f.saber[i]);
    // Notes turn to the head and walls hit it, so the game gets the recorded one. With this on, it stops reading the headset.
    BS_FIELD(bool, g_transforms, f_override) = true;
    memcpy(&BS_FIELD(float, g_transforms, f_head_pos), f.head.p, 12);
    memcpy(&BS_FIELD(float, g_transforms, f_head_rot), f.head.q, 16);
    memcpy(&BS_FIELD(float, g_transforms, f_local_pos), f.local, 12);
    BS_FIELD(float, g_transforms, f_local_z + 8) = f.local[3];
    if (g_tries) make_ghost(saber[0]);
    if (bs_alive(g_ghost[0]) && ++g_frame % 32 == 0) {  // a custom character has a head of its own
        bool other = ((void *(*)(void *, const BsMethod *))*(void *const *)m_find)(il2cpp_string_new("CustomCharacter"), m_find) != NULL;
        for (int i = 0; i < 2; i++) if (bs_alive(g_ghost[i])) CALL(go_active, void, (void *, bool), go_of(g_ghost[i]), g_stand.outside && !other);
    }
    for (int i = 0; i < 2; i++) {
        if (!bs_alive(g_ghost[i])) continue;
        struct pose box = f.head;
        pose_offset(&box, part[i].at);
        place(g_ghost[i], &box);
    }
}

// Runs after the hands were moved to the controllers, and before the game looks at what the sabers cut.
static void hk_sabers(void *self, const BsMethod *method) {
    void *saber[2] = { BS_FIELD(void *, self, f_left), BS_FIELD(void *, self, f_right) };
    if (g_mode != IDLE && bs_alive(g_clock) && bs_alive(saber[0]) && bs_alive(saber[1])) {
        if (self != g_manager) begin(self);
        if (g_mode == PLAY && g_transforms) play(saber);
        if (g_mode == RECORD) record(saber);
    }
    o_sabers(self, method);
}

// ---------------------------------------------------------------- the pause menu

static void (*o_pause)(void *, const BsMethod *), (*o_resume)(void *, const BsMethod *);
static bool watching(void) { return g_mode == PLAY && g_info.frames && bs_alive(g_clock) && bs_alive(g_manager); }
static void hk_pause(void *self, const BsMethod *method) {
    o_pause(self, method);
    if (watching()) show_panel(self, g_clock, g_frames[g_info.frames - 1].t, g_stand.outside);
}
static void hk_resume(void *self, const BsMethod *method) { hide_panel(), o_resume(self, method); }
static void press_panel(int key) {
    static const float by[4] = { -30, -10, 10, 30 };
    const float last = g_frames[g_info.frames - 1].t;
    if (key <= ON_30) watch_jump(g_clock, by[key], watch_end(g_clock, last));
    else if (key == VIEW) stand(!g_stand.outside);
    else watch_speed(key == FASTER ? 1 : -1);
    panel_words(g_clock, last, g_stand.outside);
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
    bool ok = true;
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls) ok &= (k_##id = bs_class(cls)) != NULL;
    CLASSES(X)
#undef X
    if (!ok) return false;
    if (f_mod_last - f_mod_first + 1 != sizeof(g_info.modifiers)) { bs_log("the modifiers look different"); return false; }
    bs_folder(FOLDER);
    // Without these a replay plays as it was, from its start to its end.
    if (!watch_ready() || !bs_hook("PauseMenuManager", "ShowMenu", 0, (void *)hk_pause, (void **)&o_pause) || !bs_hook("PauseMenuManager", "StartResumeAnimation", 0, (void *)hk_resume, (void **)&o_resume))
        g_watch.ready = false, bs_log("NOT FOUND what jumps, speed and the buttons need");
    // The end of a level first: nothing starts recording unless everything else is in place.
    return bs_hook("MenuTransitionsHelper", "HandleMainGameSceneDidFinish", 2, (void *)hk_finish, (void **)&o_finish)
        && bs_hook("SaberManager", "Update", 0, (void *)hk_sabers, (void **)&o_sabers)
        && bs_hook("AudioTimeSyncController", "Start", 0, (void *)hk_clock, (void **)&o_clock)
        && bs_hook("StandardLevelScenesTransitionSetupDataSO", "InitAndSetupScenes", 3, (void *)hk_setup, (void **)&o_setup)
        && bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click)
        && bs_hook("StandardLevelDetailView", "RefreshContent", 0, (void *)hk_refresh, (void **)&o_refresh);
}
ORB_MOD("Replays", start, &view, &speed.option, &skip, &side.option, &above.option, &behind.option)
