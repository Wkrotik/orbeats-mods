// TV Camera: a second view for the TV, smooth first person or anywhere on the stage, while the headset stays as it is.
// Port of https://github.com/kinsi55/CS_BeatSaber_Camera2, Copyright (c) 2021 Kinsi, MIT licence. Reads its camera files.
// The game already has a smooth camera in every scene, switched off. This mod switches it on, moves it, and gives it the TV.
// By HyperNfs. It was a part of OrBeats until 0.10.
// SPDX-License-Identifier: GPL-3.0-only
static void loaded(void);
#define ORB_LOADED() loaded()
#include "orbeats_files.h"
#include "orbeats_player.h"
#include "camera.h"

#define FOLDER ORB_HOME "/camera"
#define CHOICE ORB_CHOSEN "/mod-tv-camera.txt"
#define ORB_HEADSET "Headset view"
#define ORB_FIRST_PERSON "First person"
#define ORB_THIRD_PERSON "Third person"
enum { MENU, SONG };

#define METHODS(X) \
    X(name, "UnityEngine.Object", "get_name", 0) \
    X(enable, "UnityEngine.Behaviour", "set_enabled", 1) \
    X(transform, "UnityEngine.Component", "get_transform", 0) \
    X(place, "UnityEngine.Transform", "SetPositionAndRotation", 2) \
    X(tr_pos, "UnityEngine.Transform", "get_position", 0) \
    X(tr_rot, "UnityEngine.Transform", "get_rotation", 0) \
    X(head_pos, "MainCamera", "get_position", 0) \
    X(head_rot, "MainCamera", "get_rotation", 0) \
    X(init, "SmoothCamera", "Init", 6) \
    X(delta, "UnityEngine.Time", "get_deltaTime", 0) \
    X(fov, "UnityEngine.Camera", "set_fieldOfView", 1) \
    X(mask, "UnityEngine.Camera", "get_cullingMask", 0) \
    X(set_mask, "UnityEngine.Camera", "set_cullingMask", 1) \
    X(msaa, "UnityEngine.Camera", "set_allowMSAA", 1)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define FIELDS(X) \
    X(smooth, "SmoothCameraController", "_smoothCamera") \
    X(camera, "SmoothCamera", "_camera") \
    X(main, "SmoothCamera", "_mainCamera") \
    X(song_time, "AudioTimeSyncController", "_songTime")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X

static struct cam_config g_config[2];
static struct cam_script g_script[2];
static bool g_on[2], g_has_script[2];
static struct bs_pick g_pick[2] = {  // the camera file for each; none: the TV shows the headset
    { .folder = FOLDER, .ending = ".json", .none = ORB_HEADSET }, { .folder = FOLDER, .ending = ".json", .none = ORB_HEADSET },
};
static void *g_self, *g_song;       // the camera of the last frame; the clock of the last song started
static void *g_root;                // what the last frame was relative to; only compared
static int g_scene;
static float g_time;
static struct cam_pose g_smooth;
enum { BODY = 1 << 3 | 1 << 10 };   // custom characters: the face is on layer 3 and the rest on 10

static void (*o_start)(void *, const BsMethod *);
static void (*o_late)(void *, const BsMethod *);
static void (*o_song)(void *, float, const BsMethod *);

// ---------------------------------------------------------------- files

// Read at every song start, so an edited file works without restarting the game.
static void load(int scene) {
    static struct json_reader reader;
    static char text[256 * 1024];
    char path[160];
    g_on[scene] = g_has_script[scene] = false;
    if (!g_pick[scene].now[0]) return;
    snprintf(path, sizeof(path), FOLDER "/%s.json", g_pick[scene].now);
    if (!bs_read_text(path, text, sizeof(text))) { bs_log("%s: cannot be read", path); return; }
    struct cam_config *c = &g_config[scene];
    const char *why = cam_load(c, &reader, text);
    if (why) { bs_log("%s: %s", path, why); return; }
    g_on[scene] = true;
    bs_log("%s: %s person, FOV %d", path, c->third ? "third" : "first", (int)c->fov);
    if (!c->third || !c->nscripts || (scene == MENU && !c->script_in_menu)) return;
    char file[160];
    snprintf(file, sizeof(file), FOLDER "/MovementScripts/%s.json", c->script[sceKernelGetProcessTime() % c->nscripts]);
    why = bs_read_text(file, text, sizeof(text)) ? cam_script_load(&g_script[scene], &reader, text) : "cannot be read";
    if (why) bs_log("%s: %s", file, why); else g_has_script[scene] = true;
}

// ---------------------------------------------------------------- the TV

// The engine makes a picture for the TV alone only when a build setting is on while it starts. Beat Saber has it off, and
// then every later call quietly does nothing. With it on, the engine also opens the second screen while VR starts, and VR
// fails if the PS4 refuses. So that part is held back, and tv() opens it later, where a refusal is harmless.
static uint8_t *volatile g_open_at_start;
static char g_early[160];  // OrBeats is not there yet to write the log.
#define early_log(...) snprintf(g_early, sizeof(g_early), __VA_ARGS__)

static void early_end(void) { *g_open_at_start = 0; }  // the engine has set its own start values by now

static bool early(int game) {
    // Internal_SetSocialScreenEnabled of this version of the engine: the address of the value is taken from its code.
    static const uint8_t code[] = { 0x85, 0xFF, 0x0F, 0x95, 0xC0, 0x45, 0x31, 0xF6, 0x38, 0x05 };
    enum { AT = 0x5F89A7 };
    OrbisKernelModule handles[256];
    OrbisKernelModuleInfo engine = { .size = sizeof(engine) };
    size_t count = 0;
    int *setting = NULL;
    int32_t distance;
    if (sceKernelDlsym(game, "g_SocialScreenEnabled", (void **)&setting) != 0 || !setting) { early_log("the TV setting is not in this game"); return false; }
    if (sceKernelGetModuleList(handles, 256, &count) != 0 || !count || sceKernelGetModuleInfo(handles[0], &engine) != 0) { early_log("the engine was not found"); return false; }
    const uint8_t *at = (const uint8_t *)engine.segmentInfo[0].address + AT;
    if (engine.segmentInfo[0].size < AT + 64 || memcmp(at, code, sizeof(code))) { early_log("the engine looks different, the TV stays as it is"); return false; }
    memcpy(&distance, at + sizeof(code), 4);
    g_open_at_start = (uint8_t *)at + sizeof(code) + 4 + distance;
    early_log("TV setting %d -> 1, %d ms after the start", *setting, (int)(sceKernelGetProcessTime() / 1000));
    *setting = 1;
    return true;
}

// Waits for the game's code, changes the setting, and takes back a part of it as soon as the engine has read it.
static void *early_thread(void *unused) {
    (void)unused;
    int game = 0;
    for (int i = 0; i < 10000 && !game; i++) {
        OrbisKernelModule handles[256];
        size_t count = 0;
        if (sceKernelGetModuleList(handles, 256, &count) < 0 || count > 256) return NULL;
        for (size_t k = 0; k < count && !game; k++) {
            OrbisKernelModuleInfo info = { .size = sizeof(info) };
            if (sceKernelGetModuleInfo(handles[k], &info) == 0 && !strncmp(info.name, "Il2CppUserAssemblies.prx", sizeof(info.name))) game = handles[k];
        }
        if (!game) sceKernelUsleep(1000);
    }
    // il2cpp_domain_get() itself would create the domain too early, so this watches the variable that it reads (mov rax, [rip+d]).
    const uint8_t *code = NULL;
    int32_t distance;
    if (!game || sceKernelDlsym(game, "il2cpp_domain_get", (void **)&code) != 0 || !code || memcmp(code, "\x48\x8b\x05", 3)) { early_log("the game's code looks different"); return NULL; }
    memcpy(&distance, code + 3, 4);
    void *volatile *domain = (void *volatile *)(code + 7 + distance);
    if (*domain) { early_log("too late: the game has already started"); return NULL; }
    if (!early(game)) return NULL;
    while (!*domain) sceKernelUsleep(1000);
    early_end();
    return NULL;
}
static void loaded(void) {
    OrbisPthread thread;
    if (scePthreadCreate(&thread, NULL, early_thread, NULL, "TVCamera") == 0) scePthreadDetach(thread);
    else early_log("no thread for the start");
}

// The TV either mirrors the headset, or shows the cameras that belong to no eye. Looked up by name: a missing call gives NULL.
static void tv(bool own_view, int fps) {
#define VR "UnityEngine.PS4.VR.PlayStationVRSettings::"
    void (*show)(bool) = il2cpp_resolve_icall("UnityEngine.XR.XRSettings::set_showDeviceView(System.Boolean)");
    void (*mode)(int) = il2cpp_resolve_icall(VR "Internal_SetSocialScreenMode(UnityEngine.PS4.VR.PlayStationVRSocialScreenMode)");
    int (*get_mode)(void) = il2cpp_resolve_icall(VR "Internal_GetSocialScreenMode()");
    bool (*enabled)(void) = il2cpp_resolve_icall(VR "Internal_GetSocialScreenEnabled()");
    int (*enable)(bool) = il2cpp_resolve_icall(VR "Internal_SetSocialScreenEnabled(System.Boolean)");
    void (*rate)(int) = il2cpp_resolve_icall(VR "set_socialScreenOutputMode(UnityEngine.PS4.VR.PlayStationVRSocialScreenOutputMode)");
    if (!show || !mode) { bs_log("this game cannot give the TV its own view"); return; }
    int was = get_mode ? get_mode() : -1, was_on = enabled ? enabled() : -1, error = 0;
    if (own_view && fps > 0 && rate) rate(fps <= 30 ? 0 : 2);  // 30 Hz, or 60 Hz that may fall back to 30; read when opened
    if (own_view && was_on == 0 && enable) error = enable(true);
    own_view = own_view && !error && enabled && enabled();
    mode(own_view);
    show(!own_view);
    bs_log("TV %s: mode %d -> %d, output %d -> %d, error %#x", own_view ? "own view" : "mirror", was, get_mode ? get_mode() : -1, was_on, enabled ? enabled() : -1, error);
}

// ---------------------------------------------------------------- the camera

// Every menu scene calls its headset camera MenuMainCamera.
static int scene_of(void *smooth) {
    void *s = BS_CODE(m_name, void *, void *)(BS_FIELD(void *, smooth, f_main), m_name);
    return s && BS_FIELD(int, s, 0x10) > 0 && BS_FIELD(uint16_t, s, 0x14 + 2) == 'e' ? MENU : SONG;  // MEnu... or MAin...: the second letter tells
}

// Gives a camera of the game the picked file, or switches it off.
static void apply(void *smooth, int scene) {
    load(scene);
    g_self = NULL;
    if (!g_on[scene]) tv(false, 0);
    BS_CODE(m_enable, void, void *, bool)(smooth, g_on[scene], m_enable);
    if (!g_on[scene]) return;
    const struct cam_config *c = &g_config[scene];
    void *camera = BS_FIELD(void *, smooth, f_camera);
    const struct vec zero = { 0, 0, 0 };
    BS_CODE(m_init, void, void *, float, float, float, bool, struct vec, struct vec)(smooth, c->fov, 1, 1, false, zero, zero, m_init);
    int mask = BS_CODE(m_mask, int, void *)(camera, m_mask);
    mask = c->third ? mask | BODY : mask & ~BODY;  // from the player's own eyes they would be in the way
    BS_CODE(m_set_mask, void, void *, int)(camera, (int)((unsigned)mask & ~c->hide & c->keep), m_set_mask);
    BS_CODE(m_msaa, void, void *, bool)(camera, !c->no_msaa, m_msaa);
}

static void *g_menu;  // the camera of the menu, to show a new pick at once

static void hk_start(void *self, const BsMethod *method) {
    static uint32_t handle;
    void *smooth = BS_FIELD(void *, self, f_smooth);
    if (!smooth || !BS_FIELD(void *, smooth, f_main) || !BS_FIELD(void *, smooth, f_camera)) { o_start(self, method); return; }
    int scene = scene_of(smooth);
    if (scene == MENU) {
        if (handle) il2cpp_gchandle_free(handle);
        handle = il2cpp_gchandle_new(smooth, false);
        g_menu = smooth;
    }
    apply(smooth, scene);
}

static void menu_value(char *out, size_t size) { bs_pick_value(&g_pick[MENU], out, size); }
static void song_value(char *out, size_t size) { bs_pick_value(&g_pick[SONG], out, size); }
static void menu_step(int direction) {
    bs_pick_step(&g_pick[MENU], direction);
    bs_picks_save(CHOICE, &g_pick[MENU], &g_pick[SONG]);
    if (bs_alive(g_menu)) apply(g_menu, MENU);
}
static void song_step(int direction) { bs_pick_step(&g_pick[SONG], direction); bs_picks_save(CHOICE, &g_pick[MENU], &g_pick[SONG]); }
// The page finds this by its name. The mark is written when the mod runs.
__attribute__((visibility("default"))) struct { char mark[16]; const char *title; struct bs_setting list[3]; } bsmod_settings_v3 = { "", "TV Camera", {
    { .name = "TV in the menu", .value = menu_value, .step = menu_step }, { .name = "TV in songs", .value = song_value, .step = song_step } } };

// Takes the place of the game's own following, which has no offset, limits or scripts.
static void hk_late(void *self, const BsMethod *method) {
    void *main = BS_FIELD(void *, self, f_main), *camera = BS_FIELD(void *, self, f_camera);
    bool fresh = self != g_self;
    if (fresh && main) { g_self = self; g_scene = scene_of(self); g_time = 0; }
    if (!main || !camera || !g_on[g_scene]) { o_late(self, method); return; }
    const struct cam_config *c = &g_config[g_scene];
    if (fresh) tv(true, c->fps);
    float dt = ((float (*)(const BsMethod *))*(void *const *)m_delta)(m_delta);
    // Some maps carry the player away. The camera goes along, as Camera2 does with its MoveWithMap.
    void *root = g_scene == SONG ? player_root() : NULL;
    struct cam_pose base = { { 0, 0, 0 }, { 0, 0, 0, 1 }, 0 }, at;
    if (root) base.pos = BS_CODE(m_tr_pos, struct vec, void *)(root, m_tr_pos), base.rot = BS_CODE(m_tr_rot, struct cam_quat, void *)(root, m_tr_rot);
    if (c->third) {
        const struct cam_script *s = g_has_script[g_scene] ? &g_script[g_scene] : NULL;
        g_time += dt;
        if (s && s->sync && g_scene == SONG) g_time = bs_alive(g_song) ? BS_FIELD(float, g_song, f_song_time) : 0;
        at = cam_place(c, s, g_time);
    } else {
        struct vec pos = BS_CODE(m_head_pos, struct vec, void *)(main, m_head_pos);
        struct cam_quat rot = BS_CODE(m_head_rot, struct cam_quat, void *)(main, m_head_rot);
        if (root) cam_into(&base, &pos, &rot);  // Smooth is what the player does, not how the map moves them.
        if (root && root != g_root) cam_into(&base, &g_smooth.pos, &g_smooth.rot);
        g_root = root;
        at = cam_follow(c, &g_smooth, pos, rot, dt, fresh);
    }
    if (root) at = cam_from(&base, at);
    void *transform = BS_CODE(m_transform, void *, void *)(self, m_transform);
    BS_CODE(m_place, void, void *, struct vec, struct cam_quat)(transform, at.pos, at.rot, m_place);
    BS_CODE(m_fov, void, void *, float)(camera, at.fov, m_fov);
}

static void hk_song(void *self, float offset, const BsMethod *method) {
    static uint32_t handle;
    if (handle) il2cpp_gchandle_free(handle);
    handle = il2cpp_gchandle_new(self, false);
    g_song = self;
    player_song();
    o_song(self, offset, method);
}

static bool start(void) {
    if (g_early[0]) bs_log("%s", g_early);
    if (!g_open_at_start) { bs_log("the TV setting was not changed at the start"); return false; }
    if (!bs_runtime_ready()) return false;
    if (!bs_picks_load(CHOICE, &g_pick[MENU], &g_pick[SONG])) for (int i = 0; i < 2; i++) strcpy(g_pick[i].now, ORB_FIRST_PERSON);
    bool ok = true;
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
    if (!ok) return false;
    if (!player_ready()) bs_log("the camera stays behind when a map moves the player");
    if (bs_folder(FOLDER)) {  // first time: files to start from
        bs_folder(FOLDER "/MovementScripts");
        bs_write_text(FOLDER "/" ORB_FIRST_PERSON ".json", cam_default);
        bs_write_text(FOLDER "/" ORB_THIRD_PERSON ".json", cam_default_third);
    } else {
        char now[1024];  // Who has changed the file keeps it.
        if (bs_read_text(FOLDER "/" ORB_THIRD_PERSON ".json", now, sizeof(now)) && !strcmp(now, cam_old_third)) bs_write_text(FOLDER "/" ORB_THIRD_PERSON ".json", cam_default_third);
    }
    if (!(bs_hook("AudioTimeSyncController", "StartSong", 1, (void *)hk_song, (void **)&o_song) &&
          bs_hook("SmoothCamera", "LateUpdate", 0, (void *)hk_late, (void **)&o_late) &&
          bs_hook("SmoothCameraController", "Start", 0, (void *)hk_start, (void **)&o_start))) return false;
    strcpy(bsmod_settings_v3.mark, BS_SETTINGS_MARK);
    return true;
}
ORB_MOD("TV Camera", start, NULL)
