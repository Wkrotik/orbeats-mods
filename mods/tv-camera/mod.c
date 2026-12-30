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

// For the two views that come with the mod. Your own camera files say all of this themselves.
ORB_NUMBER(side, "Third person: to the right", 20, -50, 50, 1, 1, " m")
ORB_NUMBER(height, "Third person: height", 19, 0, 60, 1, 1, " m")
ORB_NUMBER(behind, "Third person: behind you", 18, -50, 80, 1, 1, " m")
ORB_SWITCH(face, "Third person: always face you", false)
ORB_NUMBER(turn, "Third person: turn", -33, -180, 180, 3, 0, "°")
ORB_NUMBER(tilt, "Third person: tilt down", 10, -90, 90, 5, 0, "°")
ORB_NUMBER(wide, "Third person: field of view", 60, 30, 120, 5, 0, "°")
ORB_NUMBER(first_wide, "First person: field of view", 75, 40, 120, 5, 0, "°")
ORB_NUMBER(smoothing, "First person: smoothing", 10, 0, 20, 1, 0, "")
ORB_NUMBER(back, "First person: further back", 0, 0, 20, 1, 1, " m")
ORB_SWITCH(level, "First person: keep the picture level", true)
ORB_SWITCH(eyes, "First person: a replay shows what was seen", true)
ORB_CHOICE(walls, "Walls on the TV", 0, "Visible", "Only their frame", "Hidden")
ORB_SWITCH(interface, "Score and texts on the TV", true)
ORB_SWITCH(debris, "Note debris on the TV", true)
ORB_SWITCH(sparks, "Cut particles on the TV", true)
ORB_SWITCH(sixty, "60 pictures a second (from the next start)", false)
ORB_MORE(&first_wide.option, &smoothing.option, &back.option, &level, &eyes, &walls, &interface, &debris, &sparks, &sixty)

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
    X(msaa, "UnityEngine.Camera", "set_allowMSAA", 1) \
    X(all_of_type, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define FIELDS(X) \
    X(smooth, "SmoothCameraController", "_smoothCamera") \
    X(camera, "SmoothCamera", "_camera") \
    X(main, "SmoothCamera", "_mainCamera") \
    X(song_time, "AudioTimeSyncController", "_songTime") \
    X(replayed, "PlayerTransforms", "_overrideHeadPos") \
    X(seen_pos, "PlayerTransforms", "_headWorldPos") \
    X(seen_rot, "PlayerTransforms", "_headWorldRot")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X

static BsClass *k_player;
static struct cam_config g_file[2], g_config[2];  // As the file says, and with the options.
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

// What the player has set for First person and Third person.
static void tune(int scene) {
    struct cam_config *c = &g_config[scene];
    *c = g_file[scene];
    const bool first = !strcmp(g_pick[scene].now, ORB_FIRST_PERSON);
    if (!first && strcmp(g_pick[scene].now, ORB_THIRD_PERSON)) return;
    c->third = !first;
    if (first) {
        const int s = smoothing.option.now;
        c->fov = orb_number(&first_wide);
        c->smooth_rot = s ? 4 * powf(2, (float)(10 - s) / 3) : 1e6f, c->smooth_pos = s ? 2.5f * c->smooth_rot : 1e6f;
        c->pos = (struct vec){ 0, 0, -orb_number(&back) }, c->rot = (struct vec){ 0, 0, 0 }, c->pivot = true;
        c->limit[5][0] = orb_on(&level) ? 0 : -INFINITY, c->limit[5][1] = orb_on(&level) ? 0 : INFINITY;
    } else {
        c->fov = orb_number(&wide), c->face = orb_on(&face);
        c->pos = (struct vec){ orb_number(&side), orb_number(&height), -orb_number(&behind) }, c->rot = (struct vec){ orb_number(&tilt), orb_number(&turn), 0 };
    }
    c->keep = ~0u, c->hide = walls.now == 1 ? 1u << 25 : walls.now == 2 ? 1u << 11 | 1u << 25 : 0;
    if (!orb_on(&interface)) c->hide |= 1u << 5;
    if (!orb_on(&debris)) c->hide |= 1u << 9;
    if (!orb_on(&sparks)) c->hide |= 1u << 16;
    c->fps = orb_on(&sixty) ? 60 : 30;
}
static bool changed(void) {  // Whether an option is another one than in the last frame.
    static int before[17];
    const int now[17] = { side.option.now, height.option.now, behind.option.now, face.now, turn.option.now, tilt.option.now, wide.option.now, first_wide.option.now, smoothing.option.now,
                          back.option.now, level.now, eyes.now, walls.now, interface.now, debris.now, sparks.now, sixty.now };
    if (!memcmp(before, now, sizeof(now))) return false;
    memcpy(before, now, sizeof(now));
    return true;
}

// Read at every song start, so an edited file works without restarting the game.
static void load(int scene) {
    static struct json_reader reader;
    static char text[256 * 1024];
    char path[160];
    g_on[scene] = g_has_script[scene] = false;
    if (!g_pick[scene].now[0]) return;
    snprintf(path, sizeof(path), FOLDER "/%s.json", g_pick[scene].now);
    if (!bs_read_text(path, text, sizeof(text))) { bs_log("%s: cannot be read", path); return; }
    struct cam_config *c = &g_file[scene];
    const char *why = cam_load(c, &reader, text);
    if (why) { bs_log("%s: %s", path, why); return; }
    g_on[scene] = true;
    tune(scene);
    c = &g_config[scene];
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

static void *g_camera[2];  // Of the menu and the song. Only compared: whose layers these are, before the mod took some away.
static int g_layers[2];
static void look(void *camera, int scene) {
    const struct cam_config *c = &g_config[scene];
    const int mask = c->third ? g_layers[scene] | BODY : g_layers[scene] & ~BODY;  // from the player's own eyes they would be in the way
    BS_CODE(m_set_mask, void, void *, int)(camera, (int)((unsigned)mask & ~c->hide & c->keep), m_set_mask);
}

// In a replay the game is told where the head was. The headset itself is somewhere else.
static void *g_player[4];
static void find_players(void) {
    void *all = BS_CODE(m_all_of_type, void *, void *)(il2cpp_type_get_object(il2cpp_class_get_type(k_player)), m_all_of_type);
    memset(g_player, 0, sizeof(g_player));
    for (int i = 0, n = 0; all && i < BS_FIELD(int, all, 0x18) && n < 4; i++) if (bs_alive(BS_FIELD(void *, all, 0x20 + 8 * i))) g_player[n++] = BS_FIELD(void *, all, 0x20 + 8 * i);
    BS_KEEP(g_player);
}
static void *replayed(void) {
    for (int i = 0; i < 4; i++) if (bs_alive(g_player[i]) && BS_FIELD(bool, g_player[i], f_replayed)) return g_player[i];
    return NULL;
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
    if (camera != g_camera[scene]) g_camera[scene] = camera, g_layers[scene] = BS_CODE(m_mask, int, void *)(camera, m_mask);
    look(camera, scene);
    BS_CODE(m_msaa, void, void *, bool)(camera, !c->no_msaa, m_msaa);
}

static void *g_menu;  // the camera of the menu, to show a new pick at once

static void hk_start(void *self, const BsMethod *method) {
    static uint32_t handle;
    void *smooth = BS_FIELD(void *, self, f_smooth);
    if (!smooth || !BS_FIELD(void *, smooth, f_main) || !BS_FIELD(void *, smooth, f_camera)) { o_start(self, method); return; }
    int scene = scene_of(smooth);
    g_camera[scene] = NULL;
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
static void both_back(void) {
    for (int i = 0; i < 2; i++) strcpy(g_pick[i].now, ORB_FIRST_PERSON);
    bs_picks_save(CHOICE, &g_pick[MENU], &g_pick[SONG]);
    if (bs_alive(g_menu)) apply(g_menu, MENU);
}
ORB_DEFAULTS(both_back)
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
    if (changed()) {
        for (int i = 0; i < 2; i++) if (g_on[i]) tune(i);
        if (camera == g_camera[g_scene]) look(camera, g_scene);
    }
    if (fresh) tv(true, c->fps);
    if (fresh && g_scene == SONG) find_players();
    void *seen = g_scene == SONG && orb_on(&eyes) ? replayed() : NULL;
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
        if (c->face) {
            struct vec pos = seen ? BS_FIELD(struct vec, seen, f_seen_pos) : BS_CODE(m_head_pos, struct vec, void *)(main, m_head_pos);
            struct cam_quat rot = { 0, 0, 0, 1 };
            if (root) cam_into(&base, &pos, &rot);
            pos.y -= 0.3f;  // The body, too.
            g_smooth.pos = fresh ? pos : vec_mix(g_smooth.pos, pos, cam_clamp(dt * 3, 0, 1));
            at.rot = cam_look(at.pos, g_smooth.pos);
        }
    } else {
        struct vec pos = seen ? BS_FIELD(struct vec, seen, f_seen_pos) : BS_CODE(m_head_pos, struct vec, void *)(main, m_head_pos);
        struct cam_quat rot = seen ? BS_FIELD(struct cam_quat, seen, f_seen_rot) : BS_CODE(m_head_rot, struct cam_quat, void *)(main, m_head_rot);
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
    if (!ok || !(k_player = bs_class("PlayerTransforms"))) return false;
    changed();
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
ORB_MOD("TV Camera", start, &side.option, &height.option, &behind.option, &face, &turn.option, &tilt.option, &wide.option)
