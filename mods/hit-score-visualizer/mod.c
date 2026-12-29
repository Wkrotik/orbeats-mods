// HitScoreVisualizer: other texts and colours for the score of each cut, from the files that people share for the PC mod.
// After HitScoreVisualizer for PC by Eris and contributors (MIT, LICENSE.upstream), HarmonyPatches/FlyingScoreEffectPatch.cs. config.h has the files.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_files.h"
#include "config.h"

#define FOLDER ORB_HOME "/hit-scores"
#define CHOICE "hit-scores.txt"
#define ORIGINAL "(Original)"

#define FIELDS(X) \
    X(text, "FlyingScoreEffect", "_text") X(color, "FlyingScoreEffect", "_color") X(fade, "FlyingScoreEffect", "_colorAMultiplier") X(mark, "FlyingScoreEffect", "_maxCutDistanceScoreIndicator") \
    X(buffer, "FlyingScoreEffect", "_cutScoreBuffer") \
    X(info, "CutScoreBuffer", "_noteCutInfo") X(points, "CutScoreBuffer", "_noteScoreDefinition") X(before, "CutScoreBuffer", "_beforeCutScore") X(center, "CutScoreBuffer", "_centerDistanceCutScore") \
    X(after, "CutScoreBuffer", "_afterCutScore") X(most_after, "ScoreModel/NoteScoreDefinition", "maxAfterCutScore") \
    X(data, "NoteCutInfo", "noteData") X(normal, "NoteCutInfo", "cutNormal") X(cut_at, "NoteCutInfo", "cutPoint") X(note_at, "NoteCutInfo", "notePosition") \
    X(kind, "NoteData", "<gameplayType>k__BackingField")
#define FAIL_FIELDS(X) \
    X(hand, "NoteData", "<colorType>k__BackingField") X(speed_ok, "NoteCutInfo", "speedOK") X(way_ok, "NoteCutInfo", "directionOK") X(hand_ok, "NoteCutInfo", "saberTypeOK") X(early, "NoteCutInfo", "wasCutTooSoon") \
    X(note_data, "NoteController", "_noteData") X(note_tr, "NoteController", "_noteTransform") X(note_hidden, "NoteController", "<hidden>k__BackingField") \
    X(miss_sprites, "MissedNoteEffectSpawner", "_missedNoteFlyingSpriteSpawner") X(miss_clock, "MissedNoteEffectSpawner", "_audioTimeSyncController") X(miss_depth, "MissedNoteEffectSpawner", "_spawnPosZ") \
    X(bad_sprites, "BadNoteCutEffectSpawner", "_failFlyingSpriteSpawner") X(bad_clock, "BadNoteCutEffectSpawner", "_audioTimeSyncController") \
    X(from_duration, "FlyingSpriteSpawner", "_duration") X(from_spread, "FlyingSpriteSpawner", "_xSpread") X(from_y, "FlyingSpriteSpawner", "_targetYPos") X(from_z, "FlyingSpriteSpawner", "_targetZPos") \
    X(to_duration, "FlyingTextSpawner", "_duration") X(to_spread, "FlyingTextSpawner", "_xSpread") X(to_y, "FlyingTextSpawner", "_targetYPos") X(to_z, "FlyingTextSpawner", "_targetZPos") X(to_color, "FlyingTextSpawner", "_color") \
    X(to_size, "FlyingTextSpawner", "_fontSize") X(to_shake, "FlyingTextSpawner", "_shake") X(pool, "FlyingTextSpawner", "_flyingTextEffectPool") \
    X(prefab, "EffectPoolsManualInstaller", "_flyingTextEffectPrefab") X(prefab_text, "FlyingTextEffect", "_text")
#define FAIL_METHODS(X) \
    X(go_new, "UnityEngine.GameObject", ".ctor", 1) X(add, "UnityEngine.GameObject", "AddComponent", 1) X(resolve, "Zenject.DiContainer", "TryResolve", 1) X(spawn, "FlyingTextSpawner", "SpawnText", 4) X(note_time, "NoteController", "get_noteTime", 0) \
    X(song_time, "AudioTimeSyncController", "get_songTime", 0) X(world, "NoteController", "get_worldRotation", 0) X(world_back, "NoteController", "get_inverseWorldRotation", 0) X(tr_at, "UnityEngine.Transform", "get_position", 0)
#define METHODS(X) \
    X(set_text, "TMPro.TMP_Text", "set_text", 1) X(rich, "TMPro.TMP_Text", "set_richText", 1) X(wrap, "TMPro.TMP_Text", "set_enableWordWrapping", 1) X(cut_off, "TMPro.TMP_Text", "set_overflowMode", 1) \
    X(total, "CutScoreBuffer", "get_cutScore", 0) X(most, "CutScoreBuffer", "get_maxPossibleCutScore", 0) X(enable, "UnityEngine.Renderer", "set_enabled", 1) \
    X(tr, "UnityEngine.Component", "get_transform", 0) X(place, "UnityEngine.Transform", "set_position_Injected", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
FAIL_FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
FAIL_METHODS(X)
#undef X
enum { HEADER = 0x10 };  // Fields of a struct are counted as if it were an object.
struct rgba { float r, g, b, a; };
static BsClass *k_buffer, *k_go, *k_spawner, *k_pool;

static struct bs_pick g_pick = { .folder = FOLDER, .ending = ".json", .none = "Default", .more = { ORIGINAL } };
static struct hsv g_hsv;
static bool g_on;

static void load(void) {
    static struct json_reader reader;
    static char text[256 << 10];
    char path[160];
    g_on = false;
    if (!strcmp(g_pick.now, ORIGINAL)) return;
    if (g_pick.now[0]) {
        snprintf(path, sizeof(path), FOLDER "/%s.json", g_pick.now);
        const char *why = bs_read_text(path, text, sizeof(text)) ? hsv_load(&g_hsv, &reader, text) : "cannot be read";
        if (!why) { g_on = true, bs_log("%s", path); return; }
        bs_log("%s: %s. The default is used", path, why);
    }
    strcpy(text, HSV_DEFAULT);
    g_on = !hsv_load(&g_hsv, &reader, text);
}
static void choice_value(char *out, size_t size) { bs_pick_value(&g_pick, out, size); }
static void choice_step(int direction) { bs_pick_step(&g_pick, direction), orb->option_write(CHOICE, g_pick.now), load(); }
static void defaults(void) { g_pick.now[0] = 0, orb->option_write(CHOICE, ""), load(); }
ORB_DEFAULTS(defaults)
__attribute__((visibility("default"))) struct { char mark[16]; const char *title; struct bs_setting list[2]; } bsmod_settings_v3 = { "", "HitScoreVisualizer", { { .name = "Look of the scores", .value = choice_value, .step = choice_step } } };

static bool ours(void *buffer) { return g_on && buffer && BS_FIELD(BsClass *, buffer, 0) == k_buffer; }
static void show(void *self, void *buffer, bool first) {
    void *text = BS_FIELD(void *, self, f_text);
    const char *info = (const char *)buffer + f_info - HEADER;
    void *note = BS_FIELD(void *, info, f_data), *points = BS_FIELD(void *, buffer, f_points);
    if (!bs_alive(text) || !note || !points) return;
    struct cut cut = { BS_FIELD(int, buffer, f_before), BS_FIELD(int, buffer, f_center), BS_FIELD(int, buffer, f_after), BS_CODE(m_total, int, void *)(buffer, m_total), BS_CODE(m_most, int, void *)(buffer, m_most) };
    const int kind = BS_FIELD(int, note, f_kind);  // Normal, Bomb, BurstSliderHead, BurstSliderElement
    if (kind != 0 && kind != 2 && kind != 3) return;
    cut.kind = kind == 0 ? NORMAL : kind == 2 ? HEAD : LINK;
    if (first && g_hsv.full_swing) cut.after = BS_FIELD(int, points, f_most_after);
    for (int i = 0; i < 3; i++) {
        cut.normal[i] = (&BS_FIELD(float, info, f_normal))[i];
        cut.from[i] = (&BS_FIELD(float, info, f_note_at))[i] - (&BS_FIELD(float, info, f_cut_at))[i];
    }
    char line[600];
    float color[4];
    hsv_judge(&g_hsv, &cut, line, sizeof(line), color);
    BS_CODE(m_set_text, void, void *, void *)(text, il2cpp_string_new(line), m_set_text);
    memcpy(&BS_FIELD(float, self, f_color), color, sizeof(color));
}

// When a score appears, while the saber still moves, and when it has stopped.
static void (*o_present)(void *, void *, float, struct vec3, struct rgba, BsMethod *);
static void (*o_change)(void *, void *, BsMethod *), (*o_finish)(void *, void *, BsMethod *);
static void hk_present(void *self, void *buffer, float duration, struct vec3 to, struct rgba color, BsMethod *method) {
    const bool on = ours(buffer);
    if (on && g_hsv.has_place) {
        to = (struct vec3){ g_hsv.place[0], g_hsv.place[1], g_hsv.place[2] };
        void *tr = BS_CODE(m_tr, void *, void *)(self, m_tr);
        if (tr) BS_CODE(m_place, void, void *, struct vec3 *)(tr, &to, m_place);
    } else if (on && g_hsv.has_offset) {
        to.x += g_hsv.offset[0], to.y += g_hsv.offset[1], to.z += g_hsv.offset[2];
    }
    o_present(self, buffer, duration, to, color, method);
    if (!on) return;
    void *text = BS_FIELD(void *, self, f_text), *mark = BS_FIELD(void *, self, f_mark);
    if (bs_alive(text)) {
        BS_CODE(m_rich, void, void *, bool)(text, true, m_rich);
        BS_CODE(m_wrap, void, void *, bool)(text, false, m_wrap);
        BS_CODE(m_cut_off, void, void *, int)(text, 0, m_cut_off);
    }
    if (bs_alive(mark)) BS_CODE(m_enable, void, void *, bool)(mark, false, m_enable);  // The game's line under a centred cut.
    BS_FIELD(float, self, f_fade) = 1;
    show(self, buffer, true);
}
static void hk_change(void *self, void *buffer, BsMethod *method) {
    if (!ours(buffer)) o_change(self, buffer, method);
    else if (g_hsv.updates) show(self, buffer, false);
}
static void hk_finish(void *self, void *buffer, BsMethod *method) {
    if (ours(buffer)) show(self, buffer, false);
    o_finish(self, buffer, method);
}

// ---- Misses and bad cuts: MissedNoteEffectSpawnerPatch.cs, BadNoteCutEffectSpawnerPatch.cs and HsvFlyingEffectSpawner.cs. The tutorial has texts that fly like
// this, and every song has what they need, so one of the tutorial's spawners is added to the song. A song without texts for them never gets one.
static struct { void *container, *spawner; uint32_t container_handle, spawner_handle; } g_scene;

static struct vec3 turned(struct quat q, struct vec3 v) {
    const struct vec3 t = { 2 * (q.y * v.z - q.z * v.y), 2 * (q.z * v.x - q.x * v.z), 2 * (q.x * v.y - q.y * v.x) };
    return (struct vec3){ v.x + q.w * t.x + q.y * t.z - q.z * t.y, v.y + q.w * t.y + q.z * t.x - q.x * t.z, v.z + q.w * t.z + q.x * t.y - q.y * t.x };
}
static void hold(void **slot, uint32_t *handle, void *object) {
    if (*handle) il2cpp_gchandle_free(*handle);
    *slot = object, *handle = object ? il2cpp_gchandle_new(object, false) : 0;
}
static void (*o_pools)(void *, void *, bool, BsMethod *);
static void hk_pools(void *self, void *container, bool quick, BsMethod *method) {  // Before each song.
    void *prefab = BS_FIELD(void *, self, f_prefab), *text = bs_alive(prefab) ? BS_FIELD(void *, prefab, f_prefab_text) : NULL;
    if (bs_alive(text)) BS_CODE(m_rich, void, void *, bool)(text, true, m_rich), BS_CODE(m_wrap, void, void *, bool)(text, false, m_wrap), BS_CODE(m_cut_off, void, void *, int)(text, 0, m_cut_off);
    hold(&g_scene.container, &g_scene.container_handle, container), hold(&g_scene.spawner, &g_scene.spawner_handle, NULL);
    for (int i = 0; i < FAILS; i++) g_hsv.fail[i].next = 0;
    o_pools(self, container, quick, method);
}
static void *spawner_like(void *sprites) {  // With the timing of the game's own sign.
    if (!bs_alive(g_scene.spawner)) {
        if (!g_scene.container || !bs_alive(sprites)) return NULL;
        void *pool = BS_CODE(m_resolve, void *, void *, void *)(g_scene.container, il2cpp_type_get_object(il2cpp_class_get_type(k_pool)), m_resolve), *go = il2cpp_object_new(k_go);
        BS_CODE(m_go_new, void, void *, void *)(go, il2cpp_string_new("HitScoreVisualizer"), m_go_new);
        void *made = pool ? BS_CODE(m_add, void *, void *, void *)(go, il2cpp_type_get_object(il2cpp_class_get_type(k_spawner)), m_add) : NULL;
        if (!bs_alive(made)) { bs_log("no texts for misses here"); hold(&g_scene.container, &g_scene.container_handle, NULL); return NULL; }
        hold(&g_scene.spawner, &g_scene.spawner_handle, made);
        BS_SET(made, f_pool, pool);
        BS_FIELD(float, made, f_to_duration) = BS_FIELD(float, sprites, f_from_duration), BS_FIELD(float, made, f_to_spread) = BS_FIELD(float, sprites, f_from_spread);
        BS_FIELD(float, made, f_to_y) = BS_FIELD(float, sprites, f_from_y), BS_FIELD(float, made, f_to_z) = BS_FIELD(float, sprites, f_from_z);
        BS_FIELD(float, made, f_to_size) = 4.5f, BS_FIELD(bool, made, f_to_shake) = false;
    }
    return g_scene.spawner;
}
static bool spawn(int kind, void *sprites, void *note, const struct vec3 *cut, float depth) {
    static uint64_t state;
    if (!g_on || !g_hsv.fail[kind].count) return false;
    void *spawner = spawner_like(sprites), *tr = BS_FIELD(void *, note, f_note_tr);
    if (!spawner || !bs_alive(tr)) return false;
    state = (state ^ sceKernelGetProcessTime()) * 0x9E3779B97F4A7C15u + 1;
    const struct fail *f = hsv_fail(&g_hsv, kind, (uint32_t)(state >> 33));
    const struct quat world = BS_CODE(m_world, struct quat, void *)(note, m_world), back = BS_CODE(m_world_back, struct quat, void *)(note, m_world_back);
    struct vec3 at = cut ? *cut : turned(back, BS_CODE(m_tr_at, struct vec3, void *)(tr, m_tr_at));
    if (!cut) at.z = depth, at = turned(world, at);
    memcpy(&BS_FIELD(float, spawner, f_to_color), f->color, sizeof(f->color));
    BS_CODE(m_spawn, void, void *, struct vec3, struct quat, struct quat, void *)(spawner, at, world, back, il2cpp_string_new(f->text), m_spawn);
    return true;
}
static bool too_late(void *note, void *clock) { return !bs_alive(clock) || BS_CODE(m_note_time, float, void *)(note, m_note_time) + 0.5f < BS_CODE(m_song_time, float, void *)(clock, m_song_time); }
static void (*o_missed)(void *, void *, BsMethod *);
static void hk_missed(void *self, void *note, BsMethod *method) {
    void *data = note ? BS_FIELD(void *, note, f_note_data) : NULL;
    if (data && !BS_FIELD(bool, note, f_note_hidden) && BS_FIELD(int, data, f_hand) != -1 && !too_late(note, BS_FIELD(void *, self, f_miss_clock))
        && spawn(MISS, BS_FIELD(void *, self, f_miss_sprites), note, NULL, BS_FIELD(float, self, f_miss_depth))) return;
    o_missed(self, note, method);
}
static void (*o_bad)(void *, void *, const char *, BsMethod *);
static void hk_bad(void *self, void *note, const char *cut, BsMethod *method) {
#define CUT(type, field) (*(const type *)(cut + (field) - HEADER))
    void *data = note ? BS_FIELD(void *, note, f_note_data) : NULL;
    const bool bomb = data && BS_FIELD(int, data, f_hand) == -1, good = CUT(bool, f_speed_ok) && CUT(bool, f_way_ok) && CUT(bool, f_hand_ok) && !CUT(bool, f_early);
    if (data && (bomb || !good) && !too_late(note, BS_FIELD(void *, self, f_bad_clock))
        && spawn(bomb ? BOMB : CUT(bool, f_hand_ok) ? WRONG_DIRECTION : WRONG_COLOR, BS_FIELD(void *, self, f_bad_sprites), note, &CUT(struct vec3, f_cut_at), 0)) return;
    o_bad(self, note, cut, method);
}

static bool start(void) {
    if (!bs_runtime_ready() || !ORB_HAS(option_write) || !(k_buffer = bs_class("CutScoreBuffer"))) return false;
    bool ok = true;
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
    if (!ok || !bs_hook("FlyingScoreEffect", "InitAndPresent", 4, (void *)hk_present, (void **)&o_present) || !bs_hook("FlyingScoreEffect", "HandleCutScoreBufferDidChange", 1, (void *)hk_change, (void **)&o_change)
        || !bs_hook("FlyingScoreEffect", "HandleCutScoreBufferDidFinish", 1, (void *)hk_finish, (void **)&o_finish)) return false;
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FAIL_FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    FAIL_METHODS(X)
#undef X
    if (!ok || !(k_go = bs_class("UnityEngine.GameObject")) || !(k_spawner = bs_class("FlyingTextSpawner")) || !(k_pool = bs_class("FlyingTextEffect/Pool")) || !bs_hook("EffectPoolsManualInstaller", "ManualInstallBindings", 2, (void *)hk_pools, (void **)&o_pools)
        || !bs_hook("MissedNoteEffectSpawner", "HandleNoteWasMissed", 1, (void *)hk_missed, (void **)&o_missed) || !bs_hook("BadNoteCutEffectSpawner", "HandleNoteWasCut", 2, (void *)hk_bad, (void **)&o_bad))
        bs_log("no texts for misses and bad cuts");
    bs_folder(FOLDER);
    char saved[BS_NAME + 2];
    if (orb->option_read(CHOICE, saved, sizeof(saved))) saved[strcspn(saved, "\n")] = 0, snprintf(g_pick.now, sizeof(g_pick.now), "%s", saved);
    load();
    strcpy(bsmod_settings_v3.mark, BS_SETTINGS_MARK);
    return true;
}
ORB_MOD("HitScoreVisualizer", start, NULL)
