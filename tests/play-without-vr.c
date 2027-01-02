// The controls by themselves, then the mod in a pretended game: the start without the headset, the head and hands in the menu and in a song, and what is left alone in VR.
#include <math.h>
#include <stdlib.h>
#define MOD_ID "play-without-vr"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/play-without-vr/mod.c"

static OrbisPadData pad;
int32_t sceUserServiceGetInitialUser(int32_t *user) { return *user = 1, 0; }
int32_t scePadGetHandle(int32_t user, uint32_t type, uint32_t index) { return assert(user == 1 && !type && !index), 7; }
int32_t scePadReadState(int32_t handle, OrbisPadData *out) { return assert(handle == 7), *out = pad, 0; }
static int shaken;
int32_t scePadSetVibration(int32_t handle, const OrbisPadVibeParam *v) { return assert(handle == 7), shaken = v->lgMotor << 8 | v->smMotor, 0; }

static bool near(float a, float b) { return fabsf(a - b) < 0.01f; }
static struct v3 spin(struct q4 q, struct v3 v) {
    float tx = 2 * (q.y * v.z - q.z * v.y), ty = 2 * (q.z * v.x - q.x * v.z), tz = 2 * (q.x * v.y - q.y * v.x);
    return (struct v3){ v.x + q.w * tx + q.y * tz - q.z * ty, v.y + q.w * ty + q.z * tx - q.x * tz, v.z + q.w * tz + q.x * ty - q.y * tx };
}

static void maths(void) {
    float s[2], none[2] = { 0, 0 };
    // Sticks: rest is still, all ends reach 1, a round diagonal reaches the corner, up is up.
    nv_stick(128, 128, true, s); assert(!s[0] && !s[1]);
    nv_stick(140, 120, true, s); assert(!s[0] && !s[1]);
    nv_stick(255, 128, true, s); assert(near(s[0], 1) && near(s[1], 0));
    nv_stick(0, 0, true, s); assert(near(s[0], -1) && near(s[1], 1));
    nv_stick(128 + 90, 128 - 90, true, s); assert(s[0] > 0.97f && s[1] > 0.97f);
    nv_stick(128 + 90, 128 - 90, false, s); assert(s[0] < 0.75f);

    // The rotation, its direction and the way back from a direction agree.
    for (int p = -80; p <= 80; p += 20) for (int y = -160; y <= 160; y += 40) {
        struct v3 a = nv_ahead(p, y), b = spin(nv_turn(p, y), (struct v3){ 0, 0, 1 });
        float pitch, yaw;
        nv_look(a, &pitch, &yaw);
        assert(near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z) && near(pitch, p) && near(yaw, y));
    }

    // Out is quicker than back, and neither ever goes past the stick, also after a long frame.
    float now[2] = { 0, 0 }, full[2] = { 1, 0 };
    nv_follow(now, full, 1, 1 / 60.0f); assert(now[0] > 0.5f && now[0] < 1);
    now[0] = 1; nv_follow(now, none, 1, 1 / 60.0f); assert(now[0] > 0.85f);
    nv_follow(now, none, 2, 5); assert(now[0] >= 0 && now[0] < 0.01f);

    // Stick up points the saber up, stick right to the right, each hand on its side, both follow the body.
    float up[2] = { 0, 1 }, right[2] = { 1, 0 }, step[2] = { 0.5f, -0.6f };
    struct hand h = nv_hand(NV_LEFT, up, none, 1); assert(h.pitch < -80 && h.p.x < 0 && nv_ahead(h.pitch, h.yaw).y > 0.9f);
    h = nv_hand(NV_RIGHT, right, none, 1); assert(near(h.yaw, NV_YAW) && h.p.x > 0);
    assert(near(nv_hand(NV_RIGHT, none, step, 1).p.x, 0.75f) && nv_hand(NV_RIGHT, none, step, 1).p.y < 0.7f);

    // Aim assist: nothing at rest, nothing against the stick, closer to the note with it.
    struct v3 note = { 0.9f, 1.4f, 3 };
    struct hand plain = nv_hand(NV_RIGHT, none, none, 1), aimed = plain;
    nv_aim(&aimed, none, note, 1); assert(aimed.yaw == plain.yaw && aimed.pitch == plain.pitch);
    float left[2] = { -1, 0 };
    aimed = plain = nv_hand(NV_RIGHT, left, none, 1);
    nv_aim(&aimed, left, note, 1); assert(aimed.yaw == plain.yaw);
    aimed = plain = nv_hand(NV_RIGHT, right, none, 1);
    nv_aim(&aimed, right, note, 1);
    float pitch, yaw;
    nv_look((struct v3){ note.x - plain.p.x, note.y - plain.p.y, 0.6f }, &pitch, &yaw);
    assert(fabsf(aimed.yaw - yaw) < fabsf(plain.yaw - yaw) && fabsf(aimed.pitch - pitch) < fabsf(plain.pitch - pitch));

    // Walls: no wall no move, step out of a side wall, duck under a ceiling, stay down while the player ducks.
    float to[2];
    nv_dodge(NULL, 0, none, false, to); assert(!to[0] && !to[1]);
    struct wall side = { { -0.3f, 0, 5 }, { 1.2f, 3, 8 } }, roof = { { -1.2f, 1.3f, 5 }, { 1.2f, 3, 8 } }, both[2] = { side, roof };
    nv_dodge(&side, 1, none, false, to); assert(to[0] < -0.4f && to[0] >= -NV_STEP && !to[1]);
    nv_dodge(&roof, 1, none, false, to); assert(near(to[0], 0) && NV_HEAD + to[1] < 1.2f && NV_HEAD + to[1] >= NV_LOWEST - 0.01f);
    nv_dodge(both, 2, none, false, to); assert(to[0] < -0.4f && NV_HEAD + to[1] < 1.2f);
    nv_dodge(&side, 1, step, true, to); assert(to[1] == step[1]);

    // Taking the room out and putting it back, as the game does, gives the same place and direction.
    struct v3 room = { 0.4f, 1.5f, -0.7f }, p = { 0.25f, 1.2f, 0.7f }, was = p;
    struct q4 q = nv_turn(20, 50), first = q;
    nv_unroom(room, 30, &p, &q);
    struct v3 back = spin(nv_turn(0, 30), p), f = spin(nv_turn(0, 30), spin(q, (struct v3){ 0, 0, 1 })), g = spin(first, (struct v3){ 0, 0, 1 });
    assert(near(back.x + room.x, was.x) && near(back.y + room.y, was.y) && near(back.z + room.z, was.z));
    assert(near(f.x, g.x) && near(f.y, g.y) && near(f.z, g.z));
    // In VR: the hands follow a duck and a lean, but not a headset that lies on the floor.
    float lean[2];
    nv_lean((struct v3){ 0.3f, 1.4f, 0 }, lean); assert(near(lean[0], 0.3f) && near(lean[1], -0.3f));
    nv_lean((struct v3){ 9, 0, 0 }, lean); assert(near(lean[0], 1.5f) && near(lean[1], -0.6f));
    // The menu laser ends where the head looks, in every direction, and starts in front of the player.
    for (int turn = -180; turn <= 180; turn += 45) for (int tilt = -90; tilt <= 90; tilt += 30) {
        struct v3 head = { 0.2f, 1.5f, -0.1f }, a = nv_ahead(tilt, turn);
        struct hand h = nv_gaze(head, a, 4);
        struct v3 want = { head.x + a.x * 4 - h.p.x, head.y + a.y * 4 - h.p.y, head.z + a.z * 4 - h.p.z }, d = nv_ahead(h.pitch, h.yaw);
        float len = sqrtf(want.x * want.x + want.y * want.y + want.z * want.z);
        assert(fabsf(d.x * len - want.x) < 0.01f && fabsf(d.y * len - want.y) < 0.01f && fabsf(d.z * len - want.z) < 0.01f);
        if (abs(tilt) < 90) assert((h.p.x - head.x) * a.x + (h.p.z - head.z) * a.z > 0);
    }
}

// The start of a function as the two kinds look, and the same after it was moved.
static void moving(void) {
    uint8_t plain[32], with[32] = { 0x55, 0x48, 0x89, 0xE5, 0x41, 0x56, 0x53, 0x80, 0x3D, 0x10, 0, 0, 0, 0, 0x89, 0xD3 }, out[MOVED];
    for (int i = 0; i < 32; i++) plain[i] = (uint8_t)(0x50 + i);
    const uint8_t *to;
    assert(move_start(plain, out) == TAKEN && !memcmp(out, plain, TAKEN) && !memcmp(out + TAKEN, "\xFF\x25\0\0\0\0", 6)), memcpy(&to, out + TAKEN + 6, 8), assert(to == plain + TAKEN);
    assert(move_start(with, out) == JUMP && !memcmp(out, with, 7) && !memcmp(out + 7, "\x50\x48\xB8", 3) && !memcmp(out + 18, "\x80\x38\0\x58\xFF\x25\0\0\0\0", 10));
    memcpy(&to, out + 10, 8), assert(to == with + JUMP + 0x10), memcpy(&to, out + 28, 8), assert(to == with + JUMP);
}

static int frame, next_scenes, began, set_up, scores, looked, moved_by_game;
static float view;
static int frames(const void *m) { return (void)m, frame; }
static float second(const void *m) { return (void)m, 1 / 60.0f; }
static bool running(void *o, const void *m) { return (void)m, o != NULL; }
static void next_scene(void *self, const void *m) { (void)self, (void)m, next_scenes++; }
static void begins(void *self, const void *m) { (void)self, (void)m, began++; }
static void sets_up(void *self, const void *m) { (void)self, (void)m, set_up++; }
static void sends(void *self, void *score, const void *m) { (void)self, (void)score, (void)m, scores++; }
static void looks(void *self, const void *m) { (void)self, (void)m, looked++; }
static void game_moves(void *self, const void *m) { (void)self, (void)m, moved_by_game++; }
static void *find(void *o, void *type, bool all, const void *m) { return (void)type, (void)m, assert(o && all), game_new("UnityEngine.Camera"); }
static float get_view(void *o, const void *m) { return (void)m, assert(o), view; }
static void set_view(void *o, float v, const void *m) { (void)m, assert(o), view = v; }
static void *same(void *o, const void *m) { return (void)m, o; }
static bool moves_hand(void *self, int node, int index, struct v3 *p, struct q4 *q, const void *m) { (void)self, (void)node, (void)index, (void)q, (void)m; p->x = 42; return true; }

static struct v3 hand(int node, struct q4 *q) {
    struct v3 p = { 0 };
    frame++;
    assert(((bool (*)(void *, int, int, struct v3 *, struct q4 *, const void *))game_code("PSVRHelper", "GetNodePose"))(NULL, node, 0, &p, q, NULL));
    return p;
}
static void rest(void) { memset(&pad, 0, sizeof(pad)), pad.connected = 1, pad.leftStick.x = pad.leftStick.y = pad.rightStick.x = pad.rightStick.y = 128; }

int main(void) {
    maths(), moving();

    // Before OrBeats is there: the headset is left out, the next scene comes, and what is said waits for the log.
    char manager[0x60] = { 0 }, state[0x40] = { 0 }, callback[0x50] = { 0 };
    ORB_FIELD(void *, callback, 0x18) = (void *)next_scene;
    ORB_FIELD(int, state, 0) = -1, ORB_FIELD(void *, state, 0x28) = manager, o_init = (void *)begins, o_setup = (void *)sets_up, o_again = (void *)sets_up;
    hk_init(state, NULL), assert(began == 1 && !next_scenes && !g_tv);  // No next scene to go to: as without the mod.
    ORB_FIELD(void *, manager, 0x28) = callback;
    hk_init(state, NULL), assert(began == 1 && next_scenes == 1 && g_tv && ORB_FIELD(int, manager, 0x30) == STARTED);
    hk_again(state, NULL), assert(!set_up);  // The game's second try for the headset.

    // Without its hooks in the start it changes nothing at all.
    orb = &game_api;
    assert(start() && !game_hooks[0].m && !bsmod_settings_v3.mark[0] && strstr(game_log, "playing without VR"));
    g_hooked = true;
    DEF("UnityEngine.Time", "get_frameCount", 0, frames), DEF("UnityEngine.Time", "get_unscaledDeltaTime", 0, second), DEF("UnityEngine.Behaviour", "get_isActiveAndEnabled", 0, running);
    DEF("UnityEngine.Component", "get_transform", 0, same), DEF("UnityEngine.Component", "GetComponentInChildren", 2, find), DEF("UnityEngine.Camera", "get_fieldOfView", 0, get_view), DEF("UnityEngine.Camera", "set_fieldOfView", 1, set_view);
    DEF("LeaderboardScoreUploader", "AddScore", 1, sends), DEF("SafeAreaRectChecker", "Update", 0, looks), DEF("PSVRHelper", "GetNodePose", 4, moves_hand), DEF("UnityEngine.SpatialTracking.TrackedPoseDriver", "PerformUpdate", 0, game_moves);
    assert(start() && !strcmp(bsmod_settings_v3.mark, BS_SETTINGS_MARK));

    // The menu: the right stick turns the view, the laser follows, and Cross clicks.
    struct q4 q;
    frame = 29, rest();
    struct v3 p = hand(HEAD, &q);
    assert(near(p.y, NV_HEAD) && near(q.w, 1));
    pad.rightStick.x = 255;
    for (int i = 0; i < 30; i++) hand(HEAD, &q);
    assert(spin(q, (struct v3){ 0, 0, 1 }).x > 0.5f);
    hand(RIGHT_HAND, &q), assert(spin(q, (struct v3){ 0, 0, 1 }).x > 0.5f);
    rest(), pad.buttons = ORBIS_PAD_BUTTON_CROSS, frame++;
    assert(((float (*)(void *, int, const void *))game_code("PSVRHelper", "GetTriggerValue"))(NULL, RIGHT_HAND, NULL) == 1);
    GAME("UnityEngine.SpatialTracking.TrackedPoseDriver", "PerformUpdate", (void *, const void *), game_new("driver"), NULL);
    assert(view == 90 && !moved_by_game && game_kept(g_camera));
    GAME("SafeAreaRectChecker", "Update", (void *, const void *), game_new("SafeAreaRectChecker"), NULL), assert(!looked);

    // A song: the stick is the saber, Circle ducks, and a pause gives the view back.
    void *song = game_new("PauseController");
    AT(song, "PauseController", "_paused", int) = 1, AT(song, "PauseController", "_beatmapObjectManager", void *) = game_new("BeatmapObjectManager");
    GAME("PauseController", "Start", (void *, const void *), song, NULL), assert(game_kept(song));
    rest(), pad.leftStick.y = 0;
    for (int i = 0; i < 30; i++) hand(LEFT_HAND, &q);
    assert(spin(q, (struct v3){ 0, 0, 1 }).y > 0.8f && game_kept(g_objects));
    rest(), pad.buttons = ORBIS_PAD_BUTTON_CIRCLE;
    for (int i = 0; i < 60; i++) p = hand(HEAD, &q);
    assert(near(p.y, NV_DUCK));
    ((void (*)(void *, int, float, float, float, const void *))game_code("PSVRHelper", "TriggerHapticPulse"))(NULL, LEFT_HAND, 0.1f, 1, 1, NULL), assert(shaken == 255 << 8);
    rest();
    for (int i = 0; i < 30; i++) hand(HEAD, &q);
    assert(!shaken);
    AT(song, "PauseController", "_paused", int) = PAUSED, rest(), pad.rightStick.x = 0;
    for (int i = 0; i < 30; i++) hand(HEAD, &q);
    assert(spin(q, (struct v3){ 0, 0, 1 }).x < -0.5f);
    GAME("LeaderboardScoreUploader", "AddScore", (void *, void *, const void *), NULL, NULL, NULL), assert(!scores);

    // In VR with Moves everything is the game's. With "DualShock in VR" only the hands are ours.
    g_tv = false;
    p = hand(LEFT_HAND, &q), assert(p.x == 42);
    GAME("LeaderboardScoreUploader", "AddScore", (void *, void *, const void *), NULL, NULL, NULL), assert(scores == 1);
    GAME("SafeAreaRectChecker", "Update", (void *, const void *), NULL, NULL), assert(looked == 1);
    padvr.now = 1;
    p = hand(LEFT_HAND, &q), assert(p.x != 42);
    p = hand(HEAD, &q), assert(p.x == 42);

    // "Start on" is kept for the next start. Another game, or novr.prx in the same place, is left alone.
    mkdtemp(disk), mkdir(on_disk("/data"), 0777), mkdir(on_disk(ORB_HOME), 0777), mkdir(on_disk(ORB_CHOSEN), 0777);
    char text[16];
    bsmod_settings_v3.list[0].step(1), bsmod_settings_v3.list[0].value(text, sizeof(text)), assert(!strcmp(text, "PSVR") && g_start == TV);
    g_hooked = false, orb = NULL, g_early[0] = 0;
    early((uint8_t *)text, sizeof(text)), assert(g_start == PSVR && !g_hooked && !g_no_window && strstr(g_early, "novr.prx"));
    orb = &game_api, orbeats_defaults_v1(), bsmod_settings_v3.list[0].value(text, sizeof(text)), assert(!strcmp(text, "TV"));
    puts("without VR: all good");
}
