// Play without VR: the game on the TV with a DualShock 4. The headset start is left out, and the head and both hands come from the pad.
// Or on the TV with two PS Moves, which needs no camera: move.h. Or in VR with a DualShock 4 instead of two Moves: then only the hands come from the pad.
// The controls are PadSaber's (MIT, see LICENSE.padsaber), rewritten for the PS4 in controls.h. Scores made this way are not sent to the online leaderboards.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdbool.h>
static void loaded(void);
static void unloaded(void);
#define ORB_LOADED() loaded()
#define ORB_UNLOADED() unloaded()
#include "orbeats_files.h"
#include "move.h"
#include <orbis/Pad.h>
#include <orbis/UserService.h>

#define CHOICE ORB_CHOSEN "/play-without-vr.txt"     // What the game starts on. It is needed before OrBeats and the profile are there, so it is no option.
#define TRIED ORB_CHOSEN "/play-without-vr-started.txt"  // 1 from the start without a headset until this mod runs. Still there the next time: it never did.
enum { TV, PSVR };
enum { HEAD = 3, LEFT_HAND = 4, RIGHT_HAND = 5 };    // UnityEngine.XR.XRNode
enum { STARTED = 3, PAUSED = 0, CANCELED = 1, WALLS = 64 };

ORB_CHOICE(with, "On the TV with", 0, "DualShock 4", "PS Move")
ORB_CHOICE(swing, "Swing", 1, "Soft", "Normal", "Fast")
ORB_SWITCH(aim, "Aim assist", true)
ORB_SWITCH(dodge, "Dodge walls", true)
ORB_NUMBER(wide, "Field of view", 90, 50, 110, 5, 0, "\u00b0")
ORB_SWITCH(swap, "Swap left and right", false)
ORB_SWITCH(rumble, "Vibration", true)
ORB_SWITCH(padvr, "DualShock in VR", false)
ORB_SWITCH(records, "Save your records", true)
ORB_MORE(&padvr, &records)

#define METHODS(X) \
    X(frame, "UnityEngine.Time", "get_frameCount", 0) \
    X(delta, "UnityEngine.Time", "get_unscaledDeltaTime", 0) \
    X(go_active, "UnityEngine.GameObject", "SetActive", 1) \
    X(is_on, "UnityEngine.Behaviour", "get_isActiveAndEnabled", 0) \
    X(comp_tr, "UnityEngine.Component", "get_transform", 0) \
    X(comp_find, "UnityEngine.Component", "GetComponentInChildren", 2) \
    X(tr_pos, "UnityEngine.Transform", "get_position_Injected", 1) \
    X(tr_point, "UnityEngine.Transform", "TransformPoint_Injected", 2) \
    X(tr_set_local, "UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2) \
    X(fov, "UnityEngine.Camera", "get_fieldOfView", 0) \
    X(set_fov, "UnityEngine.Camera", "set_fieldOfView", 1) \
    X(aspect, "UnityEngine.Camera", "ResetAspect", 0) \
    X(set_eye, "UnityEngine.Camera", "set_stereoTargetEye", 1) \
    X(vsync, "UnityEngine.QualitySettings", "set_vSyncCount", 1) \
    X(enable, "UnityEngine.Behaviour", "set_enabled", 1) \
    X(tr_parent, "UnityEngine.Transform", "get_parent", 0) \
    X(tr_inverse, "UnityEngine.Transform", "InverseTransformPoint_Injected", 2) \
    X(moves, "UnityEngine.PS4.PS4Input", "MoveGetUsersMoveHandles", 3) \
    X(which, "PSVRHelper", "XRNodeToPSDeviceIndex", 1)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define CALL(id, ret, types, ...) BS_CODE(m_##id, ret, BS_ARGS types)(__VA_ARGS__, m_##id)
#define BS_ARGS(...) __VA_ARGS__
#define GET(id, ret) ((ret (*)(const BsMethod *))*(void *const *)m_##id)(m_##id)

#define FIELDS(X) \
    X(manager, "PlayerHeadAndObstacleInteraction", "_beatmapObjectManager") \
    X(objects, "BeatmapObjectManager", "_allBeatmapObjects") \
    X(note_tr, "NoteController", "_noteTransform") \
    X(note_data, "NoteController", "_noteData") \
    X(color, "NoteData", "<colorType>k__BackingField") \
    X(passed, "ObstacleController", "_passedAvoidedMarkReported") \
    X(bounds, "ObstacleController", "_bounds") \
    X(paused, "PauseController", "_paused") \
    X(pause_objects, "PauseController", "_beatmapObjectManager") \
    X(inside, "SafeAreaRectChecker", "_activeObjectWhenInsideSafeArea") \
    X(outside, "SafeAreaRectChecker", "_activeObjectWhenNotInsideSafeArea") \
    X(boxes, "GameNoteController", "_bigCuttableBySaberList") \
    X(can_cut, "BoxCuttableBySaber", "_canBeCut") \
    X(tv_camera, "SmoothCamera", "_camera") \
    X(settings, "VRCenterAdjust", "_settingsManager") \
    X(room, "SettingsManager", "settings")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define CLASSES(X) X(camera, "UnityEngine.Camera") X(note, "GameNoteController") X(link, "BurstSliderGameNoteController") X(wall, "ObstacleController") X(number, "System.Int32")
#define X(id, cls) static BsClass *k_##id;
CLASSES(X)
#undef X

static bool g_tv;                       // this run is without VR
static struct v3 g_head, g_ahead = { 0, 0, 1 };  // in VR: where the headset is and what it looks at
static OrbisPadData g_pad;
static uint32_t g_was;                  // the buttons of the frame before
static int g_start = TV, g_next = TV, g_handle = -1, g_frame = -1, g_song_frame = -9, g_room_frame = -9;
static float g_stick[2][2], g_soft[2][2], g_step[2], g_yaw, g_pitch, g_shake;  // sticks: raw and followed; left, right
static struct hand g_hand[2];
static struct v3 g_room;
static float g_room_turn;
static void *g_objects, *g_pause, *g_camera, *g_origin;  // g_origin: what the head and the hands are placed in. Some maps move it.
static bool g_song;

static bool by_pad(void) { return g_tv || orb_on(&padvr); }  // the hands and the buttons

// ---------------------------------------------------------------- starting without the headset

// OrBeats starts its mods when the game loads its song list, and that can be after the headset. So these steps of PSVRDeviceManager are hooked here, as soon
// as the game's code is loaded and before any of it runs. No name can be looked up then: they are found by place, after comparing the code.
// `self` is the state of an async method: its step comes first, -1 at the start.
enum { STEPS = 4, JUMP = 14, TAKEN = 17, MOVED = 64 };
static const struct { uint32_t at, sum; } g_known[STEPS] = { { 0x197F780, 0x7AA2F209 }, { 0x197FF60, 0x22866F54 }, { 0x197E000, 0xABB755F2 }, { 0x197EBD0, 0xFC44731D } };
static uint8_t *g_step_code[STEPS], g_step_old[STEPS][TAKEN];
static bool g_hooked, g_skipped;
static char g_early[400];  // OrBeats is not there yet to write the log.
static void say(const char *line) { if (orb) orb_log(line); else snprintf(g_early + strlen(g_early), sizeof(g_early) - strlen(g_early), "%s%s", g_early[0] ? "; " : "", line); }

static uint32_t sum_of(const uint8_t *code) {  // FNV-1a over 128 bytes: the first few are the same in many functions
    uint32_t v = 0x811C9DC5;
    for (int i = 0; i < 128; i++) v = (v ^ code[i]) * 0x01000193;
    return v;
}
static void (*o_init)(void *, BsMethod *);
static void (*o_setup)(void *, BsMethod *);
static void (*o_dialog)(void *, int, int, BsMethod *);
static void (*o_again)(void *, BsMethod *);
static bool g_asked, g_canceled, g_no_window;

// What the game does itself once a headset is ready: it notes that and loads the next scene.
static bool start_tv(void *manager) {
    void *next = BS_FIELD(void *, manager, 0x28);
    g_no_window = next != NULL;
    if (!next) { say("the next scene is missing, the game starts the normal way"); return false; }
    BS_FIELD(int, manager, 0x30) = STARTED;
    g_tv = true;
    if (!orb) bs_write_text(TRIED, "1\n");
    say("playing without VR");
    ((void (*)(void *, void *))BS_FIELD(void *, next, 0x18))(BS_FIELD(void *, next, 0x40), BS_FIELD(void *, next, 0x28));
    return true;
}

static void hk_init(void *self, BsMethod *method) {  // StartVRInit
    if (BS_FIELD(int, self, 0) == -1) {
        void *manager = BS_FIELD(void *, self, 0x28);
        if (g_start == TV && start_tv(manager)) return;
        g_asked = true;
        BS_FIELD(bool, manager, 0x4A) = true;  // _debugSkipHmdRequirement: closing the PSVR window goes on, instead of opening it again
    }
    o_init(self, method);
}

// The game also opens the PSVR window when the headset or the camera is reported missing, at any time, and again after every Circle.
static void hk_again(void *self, BsMethod *method) {  // SetupHmdDevice
    if (BS_FIELD(int, self, 0) == -1 && g_no_window) { say("PSVR window kept closed"); return; }
    o_again(self, method);
}

static void hk_dialog(void *self, int status, int result, BsMethod *method) {
    g_canceled = result == CANCELED;
    o_dialog(self, status, result, method);
}

static void hk_setup(void *self, BsMethod *method) {  // VRSetupAsync, after the PSVR window
    if (BS_FIELD(int, self, 0) == -1 && g_asked) {
        void *manager = BS_FIELD(void *, self, 0x20);
        g_asked = false;
        BS_FIELD(bool, manager, 0x4A) = false;
        if (g_canceled && start_tv(manager)) return;
    }
    o_setup(self, method);
}

static void jump_to(uint8_t *at, const void *to) { memcpy(at, "\xFF\x25\0\0\0\0", 6), memcpy(at + 6, &to, 8); }
// The start of a step that the jump takes away, moved to `out`, and a jump to the rest. Returns how many bytes that are. All four are known: three begin with 17 bytes
// that work anywhere, the other one with 7 such bytes and `cmp byte [rip+d], 0`, whose address is then written out (push rax; movabs rax, address; cmp byte [rax], 0; pop rax).
static int move_start(const uint8_t *code, uint8_t *out) {
    const bool compares = code[7] == 0x80 && code[8] == 0x3D;
    const int taken = compares ? JUMP : TAKEN;
    int n = compares ? 7 : TAKEN;
    memcpy(out, code, (size_t)n);
    if (compares) {
        int32_t distance;
        memcpy(&distance, code + 9, 4);
        const uint8_t *address = code + JUMP + distance;
        memcpy(out + n, "\x50\x48\xB8", 3), memcpy(out + n + 3, &address, 8), memcpy(out + n + 11, "\x80\x38\0\x58", 4);
        n += 15;
    }
    jump_to(out + n, code + taken);
    return taken;
}
static void early(uint8_t *text, size_t size) {
    void *hook[STEPS] = { hk_init, hk_setup, hk_dialog, hk_again }, **original[STEPS] = { (void **)&o_init, (void **)&o_setup, (void **)&o_dialog, (void **)&o_again }, *room = NULL;
    char chosen[16];
    if (bs_read_text(CHOICE, chosen, sizeof(chosen))) g_start = chosen[0] == 'P' ? PSVR : TV;
    if (g_start == TV && bs_read_text(TRIED, chosen, sizeof(chosen)) && chosen[0] == '1') {
        // Without the rest of the mod nothing could be controlled on the TV. So the headset gets its turn, once.
        g_start = PSVR, g_skipped = true, bs_write_text(TRIED, "0\n"), say("the last start on the TV did not get as far as the menu, this one is for the headset");
    }
    g_no_window = g_start == TV;
    for (int i = 0; i < STEPS; i++) if (g_known[i].at + 128 > size || sum_of(text + g_known[i].at) != g_known[i].sum) { say("the start of the game looks different. Is novr.prx installed as well? Then remove one of the two"); return; }
    if (sceKernelMmap(0, 0x4000, 7, 0x1000 | 0x2, -1, 0, &room) < 0 || !room) { say("no memory for the hooks"); return; }
    for (int i = 0; i < STEPS; i++) if (sceKernelMprotect(text + g_known[i].at, TAKEN, 7) < 0) { say("the start of the game cannot be changed"); return; }
    for (int i = STEPS - 1; i >= 0; i--) {  // The first one last: it alone starts the others.
        uint8_t *code = text + g_known[i].at, *moved = (uint8_t *)room + MOVED * i;
        memcpy(g_step_old[i], code, TAKEN);
        move_start(code, moved);
        *original[i] = moved;
        jump_to(code, hook[i]);
        g_step_code[i] = code;
    }
    g_hooked = true;
}
static void *early_thread(void *unused) {
    (void)unused;
    for (int i = 0; i < 60000; i++) {
        OrbisKernelModule handles[256];
        size_t count = 0;
        if (sceKernelGetModuleList(handles, 256, &count) < 0 || count > 256) break;
        for (size_t k = 0; k < count; k++) {
            OrbisKernelModuleInfo info = { .size = sizeof(info) };
            if (sceKernelGetModuleInfo(handles[k], &info) == 0 && !strncmp(info.name, "Il2CppUserAssemblies.prx", sizeof(info.name))) { early(info.segmentInfo[0].address, info.segmentInfo[0].size); return NULL; }
        }
        sceKernelUsleep(1000);
    }
    say("the game's code was not found");
    return NULL;
}
static void loaded(void) {
    OrbisPthread thread;
    if (scePthreadCreate(&thread, NULL, early_thread, NULL, "PlayWithoutVR") == 0) scePthreadDetach(thread);
    else say("no thread for the start");
}
static void unloaded(void) { for (int i = 0; i < STEPS; i++) if (g_step_code[i]) memcpy(g_step_code[i], g_step_old[i], TAKEN); }

// ---------------------------------------------------------------- the pad

static bool held(uint32_t button) { return g_pad.buttons & button; }
static bool pressed(uint32_t button) { return held(button) && !(g_was & button); }

static void read_pad(void) {
    int user;
    g_was = g_pad.buttons;
    if (g_handle < 0 && g_frame % 30 == 0 && sceUserServiceGetInitialUser(&user) == 0) {
        g_handle = scePadGetHandle(user, 0, 0);  // the game has it open already
        if (g_handle >= 0) bs_log("pad found"); else if (g_frame % 1800 == 0) bs_log("no pad: %#x", g_handle);
    }
    OrbisPadData now;
    memset(&now, 0, sizeof(now));
    bool ok = g_handle >= 0 && scePadReadState(g_handle, &now) == 0 && now.connected && !(now.buttons & 0x80000000);  // taken by the system's menu
    if (!ok) { memset(&now, 0, sizeof(now)); now.leftStick.x = now.leftStick.y = now.rightStick.x = now.rightStick.y = 128; }
    g_pad = now;
    static uint32_t seen;
    uint32_t fresh = now.buttons & ~seen;
    if (fresh) bs_log("button %#x works", fresh);
    seen |= now.buttons;
    static bool was_ok = true;
    if (ok != was_ok && g_handle >= 0) bs_log("pad %s, buttons %#x, connected %d", ok ? "back" : "not readable", now.buttons, now.connected);
    was_ok = ok;
}

static void shake(int left, int right) {
    OrbisPadVibeParam v = { (uint8_t)left, (uint8_t)right };
    if (g_handle >= 0) scePadSetVibration(g_handle, &v);
}

// ---------------------------------------------------------------- two Moves on the TV

// By name when it is there: the game loads this library, maybe later than this mod.
static int (*p_latest)(int handle, struct mv_sample *out);
static int (*p_recent)(int handle, int64_t since, struct mv_sample *out, int *count);
static int (*p_shake)(int handle, uint8_t power);
static int (*p_open)(int user, int type, int index);
static struct device {
    struct mv_state s;
    int handle, lost;      // lost: frames without an answer
    bool on;
    uint32_t buttons, was;
    float trigger, shift[2], shake;
} g_move[2] = { { .handle = -1 }, { .handle = -1 } };  // left, right

static bool move_library(void) {
    static OrbisKernelModule handles[256];
    size_t count = 0;
    if (p_latest) return true;
    if (sceKernelGetModuleList(handles, 256, &count) < 0 || count > 256) return false;
    for (size_t i = 0; i < count; i++) {
        OrbisKernelModuleInfo info = { .size = sizeof(info) };
        if (sceKernelGetModuleInfo(handles[i], &info) != 0 || strncmp(info.name, "libSceMove.", 11)) continue;
        sceKernelDlsym(handles[i], "sceMoveReadStateRecent", (void **)&p_recent), sceKernelDlsym(handles[i], "sceMoveSetVibration", (void **)&p_shake), sceKernelDlsym(handles[i], "sceMoveOpen", (void **)&p_open);
        return sceKernelDlsym(handles[i], "sceMoveReadStateLatest", (void **)&p_latest) == 0 && p_latest;
    }
    return false;
}

// The game's engine has the Moves open already. If it has not, they are opened here, once.
static void find_moves(void) {
    enum { PLAYERS = 4 };
    static bool opened[2];
    void *list[2];
    for (int i = 0; i < 2; i++) {
        if (!(list[i] = il2cpp_array_new(k_number, PLAYERS))) return;
        for (int k = 0; k < PLAYERS; k++) BS_FIELD(int, list[i], 0x20 + 4 * k) = -1;
    }
    BS_CODE(m_moves, int, int, void *, void *)(PLAYERS, list[0], list[1], m_moves);
    for (int side = 0; side < 2; side++) {
        struct device *d = &g_move[side];
        if (d->on) continue;
        int index = BS_CODE(m_which, int, int)(side == NV_LEFT ? LEFT_HAND : RIGHT_HAND, m_which), user;  // as the game does it in VR
        if (index != 0 && index != 1) index = side == NV_LEFT;
        struct mv_sample now;
        int found = -1;
        for (int k = 0; k < PLAYERS && found < 0; k++) {
            int handle = BS_FIELD(int, list[index], 0x20 + 4 * k);
            if (handle >= 0 && p_latest(handle, &now) == 0) found = handle;
        }
        if (found < 0 && d->handle < 0 && !opened[side] && BS_FIELD(int, list[index], 0x20) < 0 && p_open && sceUserServiceGetInitialUser(&user) == 0) {
            opened[side] = true;
            found = p_open(user, 0, index);
            bs_log("%s Move opened here: %#x", side == NV_LEFT ? "left" : "right", found);
        }
        if (found >= 0) d->handle = found;
    }
}

static void move_shake(struct device *d, float power) { if (p_shake && d->handle >= 0) p_shake(d->handle, power > 0 ? (uint8_t)(70 + 185 * nv_clamp(power, 0, 1)) : 0); }

static void read_moves(float dt) {
    static bool told;
    const bool wanted = g_tv && with.now == 1;
    if (wanted && !move_library()) { if (!told) bs_log("the PS4's library for the Move is not there yet"); told = true; }
    if (wanted && p_latest && g_frame % 60 == 0 && !(g_move[0].on && g_move[1].on)) find_moves();
    for (int side = 0; side < 2; side++) {
        struct device *d = &g_move[side];
        const char *name = side == NV_LEFT ? "left" : "right";
        d->was = d->buttons;
        if (d->shake > 0 && (d->shake -= dt) <= 0) move_shake(d, 0);
        if (!wanted || !p_latest || d->handle < 0) { d->on = false, d->buttons = 0, d->trigger = 0; continue; }
        static struct mv_sample in[64];  // All since the last frame: a quick swing is over in a few of them.
        struct mv_sample last;
        int count = 0;
        if (p_latest(d->handle, &last) != 0) {
            d->buttons = 0, d->trigger = 0;
            if (d->on && ++d->lost > 30) d->on = false, bs_log("%s Move lost", name);
            continue;
        }
        if (!d->s.begun || !p_recent || p_recent(d->handle, d->s.time, in, &count) != 0 || count < 0 || count > 64) count = 0;
        const bool newest_first = count > 1 && in[0].time > in[count - 1].time;
        for (int i = 0; i < count; i++) mv_feed(&d->s, &in[newest_first ? count - 1 - i : i]);
        mv_feed(&d->s, &last);
        d->lost = 0;
        if (!d->on) bs_log("%s Move found, handle %#x, %d samples. Pull %.2f %.2f %.2f, turning %.2f %.2f %.2f", name, d->handle, count, last.accel[0], last.accel[1], last.accel[2], last.gyro[0], last.gyro[1], last.gyro[2]);
        d->on = d->s.begun;
        d->buttons = last.buttons & MV_TAKEN ? 0 : last.buttons;
        d->trigger = last.buttons & MV_TAKEN ? 0 : nv_clamp(last.trigger / 255.0f, 0, 1);
        if (d->buttons & ~d->was & MV_MOVE) {
            struct v3 f = mv_ahead(&d->s);
            bool done = mv_center(&d->s);
            bs_log("%s Move %s: it pointed %.2f %.2f %.2f, pull %.2f %.2f %.2f, %d samples in this frame, at rest it turns %.4f %.4f %.4f", name, done ? "set to ahead" : "points up or down", f.x, f.y, f.z, last.accel[0], last.accel[1], last.accel[2], count, d->s.bias.x, d->s.bias.y, d->s.bias.z);
        }
    }
}
static struct device *move_of(int side) { return &g_move[side ^ orb_on(&swap)]; }
static bool any_move(uint32_t button, bool fresh) { for (int i = 0; i < 2; i++) if (g_move[i].buttons & button && !(fresh && g_move[i].was & button)) return true; return false; }

// From the world to where the hands are reckoned: a map may have carried the player away.
static struct v3 seen_from_player(struct v3 p) {
    if (!bs_alive(g_origin)) return p;
    struct v3 at;
    CALL(tr_inverse, void, (void *, const struct v3 *, struct v3 *), g_origin, &p, &at);
    return g_frame - g_room_frame <= 2 ? nv_room(g_room, g_room_turn, at) : at;
}
static bool can_be_cut(void *note) {  // Not the ones a map has for decoration.
    void *boxes = BS_FIELD(void *, note, f_boxes), *box = boxes && BS_FIELD(uintptr_t, boxes, 0x18) ? BS_FIELD(void *, boxes, 0x20) : NULL;
    return !box || BS_FIELD(bool, box, f_can_cut);
}

static void note_and_walls(bool song, float dt, float to[2]) {
    struct v3 next[2] = { { 0, 0, 1e9f }, { 0, 0, 1e9f } };
    struct wall walls[WALLS];
    int count = 0;
    void *list = song && g_objects ? BS_FIELD(void *, g_objects, f_objects) : NULL, *items = list ? BS_FIELD(void *, list, 0x10) : NULL;
    for (int i = 0, n = items ? BS_FIELD(int, list, 0x18) : 0; i < n; i++) {
        void *obj = BS_FIELD(void *, items, 0x20 + 8 * i);
        if (!bs_alive(obj)) continue;
        void *k = BS_FIELD(void *, obj, 0);
        if (orb_on(&aim) && (k == k_note || k == k_link)) {
            void *data = BS_FIELD(void *, obj, f_note_data), *tr = BS_FIELD(void *, obj, f_note_tr);
            int color = data ? BS_FIELD(int, data, f_color) : -1;
            if ((unsigned)color > 1 || !bs_alive(tr) || (k == k_note && !can_be_cut(obj))) continue;
            struct v3 p;
            CALL(tr_pos, void, (void *, struct v3 *), tr, &p);
            p = seen_from_player(p);
            if (p.z > 0.4f && p.z < NV_AIM_RANGE && p.z < next[color].z) next[color] = p;
        } else if (g_tv && orb_on(&dodge) && k == k_wall && count < WALLS && !BS_FIELD(bool, obj, f_passed)) {
            const float *b = &BS_FIELD(float, obj, f_bounds);  // the middle, then half the size, before the wall is turned and moved
            if (b[3] == 0 && b[4] == 0 && b[5] == 0) continue;  // for decoration: nobody can touch it
            void *tr = CALL(comp_tr, void *, (void *), obj);
            struct wall w = { { 1e9f, 1e9f, 1e9f }, { -1e9f, -1e9f, -1e9f } };
            for (int c = 0; c < 8; c++) {
                struct v3 at = { b[0] + (c & 1 ? b[3] : -b[3]), b[1] + (c & 2 ? b[4] : -b[4]), b[2] + (c & 4 ? b[5] : -b[5]) }, p;
                CALL(tr_point, void, (void *, const struct v3 *, struct v3 *), tr, &at, &p);
                p = seen_from_player(p);
                w.min = (struct v3){ fminf(w.min.x, p.x), fminf(w.min.y, p.y), fminf(w.min.z, p.z) };
                w.max = (struct v3){ fmaxf(w.max.x, p.x), fmaxf(w.max.y, p.y), fmaxf(w.max.z, p.z) };
            }
            if (w.min.z <= NV_AHEAD && w.max.z >= -0.3f) walls[count++] = w;
        }
    }
    for (int i = 0; i < 2; i++) {
        const bool seen = song && next[i].z < 1e8f;
        if (move_of(i)->on) mv_reach(move_of(i)->shift, i, seen ? &next[i] : NULL, dt); else if (seen) nv_aim(&g_hand[i], g_soft[i], next[i], swing.now);
    }
    nv_dodge(walls, count, g_step, held(ORBIS_PAD_BUTTON_CIRCLE), to);
}

// In the menu the view follows a Move that points past its edge: nobody has a stick then. Degrees per second.
static float look_along(void) {
    static int used = NV_RIGHT;
    for (int i = 0; i < 2; i++) if (move_of(i)->trigger > 0.5f) used = i;
    if (!move_of(used)->on) used = !used;
    if (!move_of(used)->on) return 0;
    struct v3 f = mv_ahead(&move_of(used)->s);
    float beside = atan2f(f.x, f.z) / NV_RAD - g_yaw, past = fabsf(beside) - 40;
    return past <= 0 || past > 60 || fabsf(f.y) > 0.7f ? 0 : copysignf(fminf(past * 3, 60), beside);  // Not for one that hangs down or lies beside the player.
}

// Once per frame, whoever asks first.
static void tick(void) {
    static bool was_song;
    int frame = GET(frame, int);
    if (frame == g_frame) return;
    g_frame = frame;
    float dt = nv_clamp(GET(delta, float), 0, 0.1f);
    read_pad();
    read_moves(dt);
    if (g_shake > 0 && (g_shake -= dt) <= 0) shake(0, 0);

    // Solo levels have a pause controller, multiplayer does not. The head check alone is not enough: Noodle Extensions leaves it out in some levels.
    bool solo = bs_alive(g_pause) && CALL(is_on, bool, (void *), g_pause), song = solo ? BS_FIELD(int, g_pause, f_paused) != PAUSED : frame - g_song_frame <= 2;
    if (solo) g_objects = BS_FIELD(void *, g_pause, f_pause_objects), BS_KEEP(g_objects);
    nv_stick(g_pad.leftStick.x, g_pad.leftStick.y, song, g_stick[orb_on(&swap)]);
    nv_stick(g_pad.rightStick.x, g_pad.rightStick.y, song, g_stick[!orb_on(&swap)]);

    if (song != was_song) bs_log(song ? "song: the sticks move the sabers" : "menu: the right stick moves the view");
    if (song != was_song || pressed(ORBIS_PAD_BUTTON_L3 | ORBIS_PAD_BUTTON_R3)) g_yaw = g_pitch = 0;
    was_song = g_song = song;
    const float *look = g_stick[NV_RIGHT];
    float x = (90.0f * (!!held(ORBIS_PAD_BUTTON_RIGHT) - !!held(ORBIS_PAD_BUTTON_LEFT)) + (song ? 0 : 110 * look[0])) * dt;
    float y = (90.0f * (!!held(ORBIS_PAD_BUTTON_UP) - !!held(ORBIS_PAD_BUTTON_DOWN)) + (song ? 0 : 110 * look[1])) * dt;
    if (!song) x += look_along() * dt;
    g_yaw = nv_clamp(g_yaw + x, song ? -60 : -120, song ? 60 : 120);
    g_pitch = nv_clamp(g_pitch - y, song ? -40 : -80, song ? 40 : 80);
    if (song && pressed(ORBIS_PAD_BUTTON_TRIANGLE)) swing.now = (swing.now + 1) % 3;

    float to[2];
    if (!g_tv) nv_lean(g_head, g_step);
    for (int i = 0; i < 2; i++) {
        nv_follow(g_soft[i], song ? g_stick[i] : (float[2]){ 0, 0 }, swing.now, dt);
        g_hand[i] = nv_hand(i, g_soft[i], g_step, swing.now);
        if (!g_tv) g_hand[i].p.z += nv_clamp(g_head.z, -1.5f, 1.5f);
    }
    note_and_walls(song, dt, to);
    if (!g_tv) {  // the player dodges, and points with the head in the menu
        if (song) return;
        g_hand[NV_LEFT] = (struct hand){ { g_head.x - 0.25f, g_head.y - 0.6f, g_head.z }, 0, 80 };
        g_hand[NV_RIGHT] = nv_gaze(g_head, g_ahead, 4);
        return;
    }
    int side = !!held(ORBIS_PAD_BUTTON_R1) - !!held(ORBIS_PAD_BUTTON_L1);
    if (song && side) to[0] = side * NV_STEP;
    if (song && held(ORBIS_PAD_BUTTON_CIRCLE)) to[1] = NV_DUCK - NV_HEAD;
    for (int i = 0; i < 2; i++) g_step[i] = nv_towards(g_step[i], to[i], NV_DODGE_SPEED * dt);

    if (!song) {  // the right laser goes through the middle of the screen, the left one is put away
        struct v3 a = nv_ahead(g_pitch, g_yaw);
        g_hand[NV_LEFT] = (struct hand){ { -0.25f, NV_HEAD - 0.4f, 0.35f }, 0, 0 };
        g_hand[NV_RIGHT].p = (struct v3){ 0.25f, NV_HEAD - 0.4f, 0.35f };
        nv_look((struct v3){ a.x * 8 - 0.25f, a.y * 8 + 0.4f, a.z * 8 - 0.35f }, &g_hand[NV_RIGHT].pitch, &g_hand[NV_RIGHT].yaw);
    }
    for (int i = 0; i < 2; i++) if (move_of(i)->on) g_hand[i].p = mv_hand(i, mv_ahead(&move_of(i)->s), move_of(i)->shift, g_step);
}

static void pose_of(int node, struct v3 *p, struct q4 *q) {
    tick();
    if (node == LEFT_HAND || node == RIGHT_HAND) {
        const struct hand *h = &g_hand[node == RIGHT_HAND];
        *p = h->p;
        const struct device *d = move_of(node == RIGHT_HAND);
        *q = d->on ? d->s.q : nv_turn(h->pitch, h->yaw);
    } else {
        *p = (struct v3){ g_step[0], NV_HEAD + g_step[1], 0 };
        *q = nv_turn(g_pitch, g_yaw);
    }
    if (g_frame - g_room_frame <= 2) nv_unroom(g_room, g_room_turn, p, q);
}

// ---------------------------------------------------------------- what the game asks its headset helper

static bool (*o_pose)(void *, int, int, struct v3 *, struct q4 *, BsMethod *);
static bool (*o_offset)(void *, void *, int *, void *, BsMethod *);
static float (*o_trigger)(void *, int, BsMethod *);
struct v2 { float x, y; };
static struct v2 (*o_thumb)(void *, int, BsMethod *);
static struct v2 (*o_any)(void *, BsMethod *);
static bool (*o_menu)(void *, BsMethod *);
static bool (*o_menu_down)(void *, BsMethod *);
static void (*o_haptic)(void *, int, float, float, float, BsMethod *);
static void (*o_head)(void *, BsMethod *);
static void (*o_center)(void *, BsMethod *);
static void (*o_song)(void *, BsMethod *);
static void (*o_pause)(void *, BsMethod *);
static void (*o_score)(void *, void *, BsMethod *);
static void (*o_look)(void *, BsMethod *);
static void (*o_lost)(void *, BsMethod *);
static void (*o_graphics)(void *, void *, int, BsMethod *);

static bool hk_pose(void *self, int node, int index, struct v3 *p, struct q4 *q, BsMethod *method) {
    if (!g_tv && !(orb_on(&padvr) && (node == LEFT_HAND || node == RIGHT_HAND))) return o_pose(self, node, index, p, q, method);
    pose_of(node, p, q);
    return true;
}
static bool hk_offset(void *helper, void *offset, int *node, void *pose, BsMethod *method) {  // the grip of a real controller
    if (!by_pad()) return o_offset(helper, offset, node, pose, method);
    static const float none[7] = { 0, 0, 0, 0, 0, 0, 1 };
    memcpy(pose, none, sizeof(none));
    return true;
}
static float hk_trigger(void *self, int node, BsMethod *method) {
    if (!by_pad()) return o_trigger(self, node, method);
    tick();
    if ((node == LEFT_HAND || node == RIGHT_HAND) && move_of(node == RIGHT_HAND)->trigger > 0.05f) return move_of(node == RIGHT_HAND)->trigger;
    if (node == LEFT_HAND) return g_song ? g_pad.analogButtons.l2 / 255.0f : 0;  // In the menu it would take the laser to the left hand.
    return node != RIGHT_HAND ? 0 : held(ORBIS_PAD_BUTTON_CROSS) ? 1 : g_pad.analogButtons.r2 / 255.0f;
}
static struct v2 scroll(void) { tick(); return (struct v2){ g_stick[NV_LEFT][0], g_stick[NV_LEFT][1] }; }
static struct v2 hk_thumb(void *self, int node, BsMethod *method) { return by_pad() ? scroll() : o_thumb(self, node, method); }
static struct v2 hk_any(void *self, BsMethod *method) { return by_pad() ? scroll() : o_any(self, method); }
static bool hk_menu(void *self, BsMethod *method) {
    if (!by_pad()) return o_menu(self, method);
    tick();
    return held(ORBIS_PAD_BUTTON_OPTIONS) || any_move(MV_START, false);
}
static bool hk_menu_down(void *self, BsMethod *method) {
    if (!by_pad()) return o_menu_down(self, method);
    tick();
    return pressed(ORBIS_PAD_BUTTON_OPTIONS) || any_move(MV_START, true);
}
static void hk_haptic(void *self, int node, float duration, float strength, float frequency, BsMethod *method) {
    if (!by_pad()) { o_haptic(self, node, duration, strength, frequency, method); return; }
    if (!orb_on(&rumble)) return;
    struct device *d = move_of(node != LEFT_HAND);
    if (d->on) { move_shake(d, strength), d->shake = nv_clamp(duration, 0.02f, 0.5f); return; }
    int power = (int)(255 * nv_clamp(strength, 0, 1));
    bool left = (node == LEFT_HAND) != orb_on(&swap);
    shake(left ? power : 0, left ? 0 : power);
    g_shake = nv_clamp(duration, 0.02f, 0.5f);
}

static void hk_head(void *self, BsMethod *method) {  // TrackedPoseDriver, on the player's camera
    if (!g_tv) {
        o_head(self, method);
        if (!orb_on(&padvr)) return;
        void *tr = CALL(comp_tr, void *, (void *), self);
        struct v3 one = { 0, 0, 1 }, to;
        CALL(tr_pos, void, (void *, struct v3 *), tr, &g_head);
        CALL(tr_point, void, (void *, const struct v3 *, struct v3 *), tr, &one, &to);
        g_ahead = (struct v3){ to.x - g_head.x, to.y - g_head.y, to.z - g_head.z };
        static bool told;
        if (!told) bs_log("VR with the pad: head at %d %d %d cm", (int)(g_head.x * 100), (int)(g_head.y * 100), (int)(g_head.z * 100));
        told = true;
        return;
    }
    static void *driver;
    struct v3 p;
    struct q4 q;
    g_origin = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), self)), BS_KEEP(g_origin);
    pose_of(HEAD, &p, &q);
    CALL(tr_set_local, void, (void *, const struct v3 *, const struct q4 *), CALL(comp_tr, void *, (void *), self), &p, &q);
    if (driver != self || !bs_alive(g_camera)) {
        driver = self;
        g_camera = CALL(comp_find, void *, (void *, void *, bool), self, il2cpp_type_get_object(il2cpp_class_get_type(k_camera)), true);
        BS_KEEP(g_camera);
        if (!bs_alive(g_camera)) return;
        CALL(set_eye, void, (void *, int), g_camera, 0);  // a normal camera, as the game's own desktop mode does it
        CALL(aspect, void, (void *), g_camera);
        CALL(vsync, void, (int), 1);
        struct v3 at;
        CALL(tr_pos, void, (void *, struct v3 *), CALL(comp_tr, void *, (void *), self), &at);
        bs_log("new view at %d %d %d cm, room %d %d %d cm", (int)(at.x * 100), (int)(at.y * 100), (int)(at.z * 100), (int)(g_room.x * 100), (int)(g_room.y * 100), (int)(g_room.z * 100));
    }
    if (bs_alive(g_camera) && fabsf(CALL(fov, float, (void *), g_camera) - orb_number(&wide)) > 0.01f) CALL(set_fov, void, (void *, float), g_camera, orb_number(&wide));
}

static void hk_center(void *self, BsMethod *method) {
    o_center(self, method);
    void *settings = BS_FIELD(void *, self, f_settings);
    if (!by_pad() || !settings) return;
    const float *room = &BS_FIELD(float, settings, f_room);  // the middle, then the turn in degrees
    g_room = (struct v3){ room[0], room[1], room[2] };
    g_room_turn = room[3];
    g_room_frame = GET(frame, int);
}
static void hk_song(void *self, BsMethod *method) {  // for multiplayer, see tick
    if (by_pad()) { g_song_frame = GET(frame, int); g_objects = BS_FIELD(void *, self, f_manager), BS_KEEP(g_objects); }
    o_song(self, method);
}
static void hk_pause(void *self, BsMethod *method) {
    g_pause = self, BS_KEEP(g_pause);
    o_pause(self, method);
}
static void hk_lost(void *self, BsMethod *method) {  // a Move went off: the game would pause the song
    if (!by_pad()) o_lost(self, method);
}
// The health warning and a few questions can only be answered while the head looks straight at them. No use on a TV.
static void hk_look(void *self, BsMethod *method) {
    if (!g_tv) { o_look(self, method); return; }
    void *inside = BS_FIELD(void *, self, f_inside), *outside = BS_FIELD(void *, self, f_outside);
    if (bs_alive(outside)) CALL(go_active, void, (void *, bool), outside, false);
    if (bs_alive(inside)) CALL(go_active, void, (void *, bool), inside, true);
}
// The game's PS4 settings have vsync off, because the headset does that itself. On a TV the picture tears then.
static void hk_graphics(void *self, void *settings, int scene, BsMethod *method) {
    o_graphics(self, settings, scene, method);
    if (g_tv) CALL(vsync, void, (int), 1);
}
static void hk_score(void *self, void *score, BsMethod *method) {
    if (by_pad()) bs_log("the score is not sent to the leaderboards"); else o_score(self, score, method);
}

static void (*o_record)(void *, void *, void *, void *, void *, void *, BsMethod *);
static void hk_record(void *key, void *player, void *stats, void *results, void *beatmap, void *boards, BsMethod *method) {  // the player's own records on this PS4
    if (by_pad() && !orb_on(&records)) bs_log("the record is not saved"); else o_record(key, player, stats, results, beatmap, boards, method);
}
// The camera of TV Camera. Here the TV already has the player's view, and a second picture would lie over it.
static void (*o_tv_camera)(void *, BsMethod *);
static void hk_tv_camera(void *self, BsMethod *method) {
    if (!g_tv) { o_tv_camera(self, method); return; }
    void *camera = BS_FIELD(void *, self, f_tv_camera);
    if (bs_alive(camera)) CALL(enable, void, (void *, bool), camera, false);
    CALL(enable, void, (void *, bool), self, false);
}

// ---------------------------------------------------------------- start

static void start_value(char *out, size_t size) { snprintf(out, size, g_next == TV ? "TV" : "PSVR"); }
static void start_step(int direction) { (void)direction; g_next = g_next == TV ? PSVR : TV; bs_write_text(CHOICE, g_next == TV ? "TV\n" : "PSVR\n"); }
__attribute__((visibility("default"))) struct { char mark[16]; const char *title; struct bs_setting list[2]; } bsmod_settings_v3 = { "", "Play without VR", { { .name = "Start on", .value = start_value, .step = start_step, .at_start = true } } };
static void defaults(void) { if (g_next != TV) start_step(1); }
ORB_DEFAULTS(defaults)

static bool start(void) {
    if (g_early[0]) orb_log(g_early);
    g_next = g_skipped ? TV : g_start;
    if (!g_hooked) return true;  // Said above. Without the start, the rest would do nothing.
    strcpy(bsmod_settings_v3.mark, BS_SETTINGS_MARK);
    if (!bs_runtime_ready()) return false;
#define X(id, cls, name, argc) if (!(m_##id = bs_method(cls, name, argc))) return false;
    METHODS(X)
#undef X
#define X(id, cls, name) if ((f_##id = bs_field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
#define X(id, cls) if (!(k_##id = bs_class(cls))) return false;
    CLASSES(X)
#undef X
    const bool on = bs_hook("PSVRHelper", "GetNodePose", 4, (void *)hk_pose, (void **)&o_pose) &&
        bs_hook("VRController", "TryGetControllerOffset", 4, (void *)hk_offset, (void **)&o_offset) &&
        bs_hook("PSVRHelper", "GetTriggerValue", 1, (void *)hk_trigger, (void **)&o_trigger) &&
        bs_hook("PSVRHelper", "GetThumbstickValue", 1, (void *)hk_thumb, (void **)&o_thumb) &&
        bs_hook("PSVRHelper", "GetAnyJoystickMaxAxis", 0, (void *)hk_any, (void **)&o_any) &&
        bs_hook("PSVRHelper", "GetMenuButton", 0, (void *)hk_menu, (void **)&o_menu) &&
        bs_hook("PSVRHelper", "GetMenuButtonDown", 0, (void *)hk_menu_down, (void **)&o_menu_down) &&
        bs_hook("PSVRHelper", "TriggerHapticPulse", 4, (void *)hk_haptic, (void **)&o_haptic) &&
        bs_hook("UnityEngine.SpatialTracking.TrackedPoseDriver", "PerformUpdate", 0, (void *)hk_head, (void **)&o_head) &&
        bs_hook("VRCenterAdjust", "Update", 0, (void *)hk_center, (void **)&o_center) &&
        bs_hook("PlayerHeadAndObstacleInteraction", "Update", 0, (void *)hk_song, (void **)&o_song) &&
        bs_hook("PauseController", "Start", 0, (void *)hk_pause, (void **)&o_pause) &&
        bs_hook("SafeAreaRectChecker", "Update", 0, (void *)hk_look, (void **)&o_look) &&
        bs_hook("PSVRHelper", "HandleMoveDeviceDidDisconnectEvent", 0, (void *)hk_lost, (void **)&o_lost) &&
        bs_hook("SettingsApplicatorSO", "ApplyGraphicSettings", 2, (void *)hk_graphics, (void **)&o_graphics) &&
        bs_hook("LeaderboardScoreUploader", "AddScore", 1, (void *)hk_score, (void **)&o_score) &&
        bs_hook("LevelCompletionResultsHelper", "ProcessScore", 6, (void *)hk_record, (void **)&o_record) &&
        bs_hook("SmoothCamera", "OnEnable", 0, (void *)hk_tv_camera, (void **)&o_tv_camera);
    if (on && g_tv) bs_write_text(TRIED, "0\n");
    return on;
}
ORB_MOD("Play without VR", start, &with, &swing, &aim, &dodge, &wide.option, &swap, &rumble)
