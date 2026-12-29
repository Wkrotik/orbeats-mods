// What stands around the player goes where a map carries the player (AssignPlayerToTrack). Included after quest_more.c.
// Noodle Extensions for PC makes the object "NoodlePlayerTrackRoot" and hangs the pause menu under it (PlayerTrack.cs and PauseMenuUseLocal.cs, MIT), and
// Camera2 looks for that name. Here the TV camera and the displays of other mods do the same (sdk/orbeats_player.h).
// The signs that fly out of a cut or a miss, and the score display, stay behind on PC. Here they come along.
// SPDX-License-Identifier: GPL-3.0-only

enum { FLYING = 64, FLY_FRAMES = 400 };
#define FLY_REACH 20.0f  // Nothing that flies out of a cut is farther than this from the player, in metres.
static struct { void *tr; uint32_t handle; bool tried; float miss_z; bool hud_done; float p[3], r[4]; } g_root;
static struct { void *effect; int frames; } g_fly[FLYING];
static unsigned g_nfly;

static void player_reset(void) {
    if (g_root.handle) p_gchandle_free(g_root.handle);
    memset(&g_root, 0, sizeof(g_root)), memset(g_fly, 0, sizeof(g_fly)), g_nfly = 0;
}
static void player_root(void *origin) {  // Once per level, before the player has moved.
    if (g_root.tried) return;
    g_root.tried = true, g_root.r[3] = 1, g_root.miss_z = NAN;
    void *root = new_transform("NoodlePlayerTrackRoot"), *above = call0(origin, "get_parent"), *miss = first_of("MissedNoteEffectSpawner", false);
    if (miss) g_root.miss_z = ME_F(miss, FX_MISS_Z);
    if (!root) return;
    g_root.handle = p_gchandle_new(root, false);
    set_parent(root, above, false);
    g_root.tr = root;
}

// ---- The pause menu ----
static void player_pause(void *controller) {  // Before the menu is shown.
    void *menu = g_root.tr && g_tk.moved ? *(void **)((char *)controller + PC_MENU) : NULL, *tr = menu ? call0(menu, "get_transform") : NULL;
    if (!tr || call0(tr, "get_parent") == g_root.tr) return;
    for (void *t = tr; t; t = call0(t, "get_parent")) if (t == g_tk.origin) return;
    set_parent(tr, g_root.tr, false);
    slog("the pause menu goes with the player, who is at %.1f %.1f %.1f", g_tk.mp[0], g_tk.mp[1], g_tk.mp[2]);
}
static void player_paused(void *controller) {  // The game has turned the menu in the world. It means the turn from the player's own front.
    void *menu = g_root.tr && g_tk.moved ? *(void **)((char *)controller + PC_MENU) : NULL, *tr = menu ? call0(menu, "get_transform") : NULL;
    void *box = tr && call0(tr, "get_parent") == g_root.tr ? *(void **)((char *)menu + PM_CONTAINER) : NULL, *turn = box ? call0(box, "get_rotation") : NULL;
    if (!turn) return;
    an_q q;
    memcpy(&q, (char *)turn + 0x10, 16);
    g_tr.set_rot(box, q, g_tr.m_set_rot);
}

// ---- Signs that fly out of a cut or a miss ----
// The game makes a place from numbers of its own (how high, how far away) and from where the note was cut. The first ones mean the place where the player
// normally stands, the second one is already where the player is. `fixed` has a bit for each of x, y and z that is a number of the game's own.
static void fly_place(const float *turn, const float *p, unsigned fixed, float *rel) {  // As seen by the player who looks along the lane.
    float back[4], at[3], me[3];
    q_conj(turn, back), an_rotate(back, p, at), an_rotate(back, g_tk.mp, me);
    for (int k = 0; k < 3; k++) {
        const bool here = fabsf(at[k]) <= FLY_REACH, there = fabsf(at[k] - me[k]) <= FLY_REACH;
        if (here != there) fixed = here ? fixed | 1u << k : fixed & ~(1u << k);  // Only one of the two is possible.
        rel[k] = fixed >> k & 1 ? 0 : at[k] - me[k];
    }
    if (fabsf(turn[3]) > 0.9999f) q_conj(g_tk.mr, back), an_rotate(back, rel, rel);  // The note does not say where the front is, so it is the player's.
    for (int k = 0; k < 3; k++) if (fixed >> k & 1) rel[k] = at[k];
}
static void (*o_Fly)(void *self, float duration, mv_vec3 to, an_q turn, bool shake, void *mi);
static void hk_Fly(void *self, float duration, mv_vec3 to, an_q turn, bool shake, void *mi) {
    o_Fly(self, duration, to, turn, shake, mi);
    if (!self || !g_tk.moved || !g_tk.origin || !g_tr.ready || !fx_mine()) return;
    float *start = &ME_F(self, FO_START), *target = &ME_F(self, FO_TARGET), *rotation = &ME_F(self, FO_ROTATION), from[3], goal[3], back[4], lane[3];
    q_conj(rotation, back), an_rotate(back, start, lane);
    static Il2CppClass *k_score;
    if (!k_score) k_score = find_class_any("FlyingScoreEffect");
    const bool score = p_object_get_class(self) == k_score, still = !memcmp(start, target, 12);
    const unsigned y = 2, z = 4, all = 7;
    fly_place(rotation, start, still ? all : score ? y | z : fabsf(lane[2] - g_root.miss_z) < 0.01f ? z : 0, from);
    fly_place(rotation, target, still || !score ? all : y | z, goal);
    if (!still && !score) goal[0] = copysignf(goal[0], from[0]);  // To the side where the note was, seen by the player.
    const float *front = fabsf(rotation[3]) > 0.9999f ? g_tk.mr : rotation;
    float now[4];
    memcpy(now, front, 16);
    an_rotate(now, from, from), an_rotate(now, goal, goal);
    for (int k = 0; k < 3; k++) start[k] = from[k] + g_tk.mp[k], target[k] = goal[k] + g_tk.mp[k];
    memcpy(rotation, now, 16);
    void *tr = g_tr.get_tr(self, g_tr.m_get_tr);
    if (tr) g_tr.set_wpos(tr, (an_v3){ start[0], start[1], start[2] }, g_tr.m_set_wpos), g_tr.set_wrot(tr, (an_q){ now[0], now[1], now[2], now[3] }, g_tr.m_set_wrot);
    int slot = -1;
    for (int i = 0; i < FLYING; i++) if (g_fly[i].effect == self) slot = i;
    if (slot < 0) slot = (int)(g_nfly++ % FLYING);
    g_fly[slot].effect = self, g_fly[slot].frames = FLY_FRAMES;
}
// The effects of a pool live as long as the level, so one that has ended may be written to: the next flight sets all of it again.
static void fly_frame(const float *p, const float *r) {
    const bool same = !memcmp(p, g_root.p, 12) && !memcmp(r, g_root.r, 16);
    float back[4], turn[4];
    q_conj(g_root.r, back), nx_quat_mul(r, back, turn);
    for (int i = 0; i < FLYING; i++) {
        if (!g_fly[i].effect || !g_fly[i].frames) continue;
        if (!--g_fly[i].frames) { g_fly[i].effect = NULL; continue; }
        if (same) continue;
        float *at[2] = { &ME_F(g_fly[i].effect, FO_START), &ME_F(g_fly[i].effect, FO_TARGET) }, *rotation = &ME_F(g_fly[i].effect, FO_ROTATION);
        for (int j = 0; j < 2; j++) {
            float d[3] = { at[j][0] - g_root.p[0], at[j][1] - g_root.p[1], at[j][2] - g_root.p[2] };
            an_rotate(turn, d, d);
            for (int k = 0; k < 3; k++) at[j][k] = d[k] + p[k];
        }
        nx_quat_mul(turn, rotation, rotation), q_norm(rotation);
    }
}

// ---- The score display ----
// A map that carries it along itself is left alone, and so is one that has put it away. Otherwise it follows once the player is too far away to read it.
static void hud_follow(void) {
    if (g_root.hud_done || fabsf(g_tk.mp[0]) + fabsf(g_tk.mp[1]) + fabsf(g_tk.mp[2]) < 10) return;
    g_root.hud_done = true;
    void *hud = first_of("CoreGameHUDController", true), *tr = hud ? call0(hud, "get_transform") : NULL, *at = tr ? call0(tr, "get_position") : NULL;
    if (!at) return;
    const float *p = (const float *)((char *)at + 0x10);
    const float away[3] = { p[0] - g_tk.mp[0], p[1] - g_tk.mp[1], p[2] - g_tk.mp[2] };
    if (sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) > 15 || sqrtf(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]) < 10) return;
    for (void *t = tr; t; t = call0(t, "get_parent")) for (int i = 0; i < g_en_ntracked; i++) if (g_en_tracked[i].t == t) return;
    set_parent(tr, g_root.tr, false);
    slog("the score display goes with the player");
}

static void player_frame(const float *p, const float *r) {  // Each frame, after the origin was moved.
    if (!g_root.tr) return;
    fly_frame(p, r);
    memcpy(g_root.p, p, 12), memcpy(g_root.r, r, 16);
    g_tr.set_pos(g_root.tr, (an_v3){ p[0], p[1], p[2] }, g_tr.m_set_pos);
    g_tr.set_rot(g_root.tr, (an_q){ r[0], r[1], r[2], r[3] }, g_tr.m_set_rot);
    hud_follow();
}
