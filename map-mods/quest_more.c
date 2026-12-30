// Parts of Noodle Extensions and Chroma that need further methods of the game (Heck, MIT: NoteLinker, GameNoteCutNoodlifier, DebrisSpawnerSkip,
// FogAnimatorV2, MaterialColorAnimator, NoodlePlayerTransformManager, PlayerTrack). Included after customdata.c.
// The hooks are optional: more_install() takes those that the game has, and a map plays without the others.
// SPDX-License-Identifier: GPL-3.0-only

static bool behaviour_on(void *o) {  // A despawned object of a pool is switched off.
    void *r = o ? call0(o, "get_isActiveAndEnabled") : NULL;
    return r && *(bool *)((char *)r + 0x10);
}

// ---- Linked notes: cutting one cuts the others with the same `link` in the same way ----
enum { LINKS = 256, CUT_INFO = 0x90 };  // CUT_INFO: bytes of the struct NoteCutInfo; its last field is the pointer at 0x88
static struct { void *note, *data; uint32_t link; } g_links[LINKS];
static int g_nlinks;
static const MethodInfo *g_cut_event;  // NoteController.SendNoteWasCutEvent(in NoteCutInfo)
static void (*o_CutEvent)(void *self, void *info, const void *mi);
static bool link_alive(int i) { return *(void **)((char *)g_links[i].note + NX_NC_NOTE_DATA) == g_links[i].data && behaviour_on(g_links[i].note); }
static void nx_linked(void *self, void *data, const struct nx_entry *e) {
    for (int i = 0; i < g_nlinks; i++) if (g_links[i].note == self) { g_links[i] = g_links[--g_nlinks]; break; }
    if (!self || !e || !(e->flags & NX_F_LINK) || !g_nx_noodle || !g_cut_event) return;
    if (g_nlinks == LINKS) for (int i = LINKS; i--;) if (!link_alive(i)) g_links[i] = g_links[--g_nlinks];
    if (g_nlinks < LINKS) g_links[g_nlinks].note = self, g_links[g_nlinks].data = data, g_links[g_nlinks++].link = e->link;
}
static void hk_CutEvent(void *self, void *info, const void *mi) {
    uint32_t link = 0;
    bool linked = false;
    for (int i = 0; i < g_nlinks && !linked; i++) if (g_links[i].note == self) linked = g_links[i].data == *(void **)((char *)self + NX_NC_NOTE_DATA), link = g_links[i].link;
    if (linked && info) {
        // All of them leave the list first, so the cuts sent below don't come back here.
        void *others[LINKS]; int n = 0;
        for (int i = g_nlinks; i--;) {
            if (g_links[i].link != link) continue;
            if (g_links[i].note != self && link_alive(i)) others[n++] = g_links[i].note;
            g_links[i] = g_links[--g_nlinks];
        }
        for (int i = 0; i < n; i++) {
            _Alignas(16) char copy[CUT_INFO];
            memcpy(copy, info, CUT_INFO);
            *(void **)copy = *(void **)((char *)others[i] + NX_NC_NOTE_DATA);
            ORB_CODE(g_cut_event, void, void *, void *)(others[i], copy, g_cut_event);
        }
    }
    o_CutEvent(self, info, mi);
}

// ---- disableBadCutDirection, disableBadCutSpeed, disableBadCutSaberType: such a cut goes through the note ----
static const MethodInfo *g_cut_info;  // NoteBasicCutInfoHelper.GetBasicCutInfo, static
static void (*o_HandleCut)(void *self, void *saber, mv_vec3 point, an_q turn, mv_vec3 dir, bool allow_bad, void *mi);
static bool cut_ignored(void *self, void *saber, mv_vec3 dir, uint32_t flags) {
    void *data = *(void **)((char *)self + NX_NC_NOTE_DATA), *type = call0(saber, "get_saberType"), *speed = call0(saber, "get_bladeSpeedForLogic");
    if (!data || !type || !speed) return false;
    bool dir_ok = true, speed_ok = true, saber_ok = true;
    float deviation = 0, angle = 0;
    void *args[12] = { *(void **)((char *)self + NC_TRANSFORM), (char *)data + ND_COLOR, (char *)data + ND_CUTDIR, (char *)type + 0x10, (char *)speed + 0x10, &dir,
                       (char *)self + GNC_TOLERANCE, &dir_ok, &speed_ok, &saber_ok, &deviation, &angle };
    invoke("NoteBasicCutInfoHelper.GetBasicCutInfo", g_cut_info, NULL, args);
    return ((flags & NX_F_ANYWAY) && !dir_ok) || ((flags & NX_F_ANYSPEED) && !speed_ok) || ((flags & NX_F_ANYSABER) && !saber_ok);
}
static void hk_HandleCut(void *self, void *saber, mv_vec3 point, an_q turn, mv_vec3 dir, bool allow_bad, void *mi) {
    const struct nx_entry *e = self && saber && g_nx_noodle && g_nx_count ? nx_of_controller(self) : NULL;
    if (e && (e->flags & (NX_F_ANYWAY | NX_F_ANYSPEED | NX_F_ANYSABER)) && cut_ignored(self, saber, dir, e->flags)) return;
    o_HandleCut(self, saber, point, turn, dir, allow_bad, mi);
}

// ---- disableDebris: no pieces of a cut note, no explosion of a cut bomb ----
static bool g_no_debris;  // while the game shows the effects of such a cut
static void (*o_CutEffects)(void *self, void *nc, void *info, void *mi);
static void hk_CutEffects(void *self, void *nc, void *info, void *mi) {
    const struct nx_entry *e = nc && g_nx_chroma && g_nx_count ? nx_of_controller(nc) : NULL;
    g_no_debris = e && (e->flags & NX_F_NODEBRIS);
    o_CutEffects(self, nc, info, mi);
    g_no_debris = false;
}
static void (*o_Debris)(void *self, int kind, mv_vec3 point, mv_vec3 normal, float speed, mv_vec3 dir, mv_vec3 pos, an_q turn, mv_vec3 scale, int color, float next, mv_vec3 move, void *mi);
static void hk_Debris(void *self, int kind, mv_vec3 point, mv_vec3 normal, float speed, mv_vec3 dir, mv_vec3 pos, an_q turn, mv_vec3 scale, int color, float next, mv_vec3 move, void *mi) {
    if (!g_no_debris) o_Debris(self, kind, point, normal, speed, dir, pos, turn, scale, color, next, move, mi);
}
static void (*o_Explosion)(void *self, mv_vec3 pos, void *mi);
static void hk_Explosion(void *self, mv_vec3 pos, void *mi) { if (!g_no_debris) o_Explosion(self, pos, mi); }

// ---- AssignFogTrack (version 2) ----
// The game mixes two sets of fog values by `transition`. The track writes to a copy of the usual set, and the mix is all of it.
static bool g_level_end;  // the end of a level is seen, so the fog can be put back
static void *g_fog_so, *g_fog_copy;
static uint32_t g_fog_handle[2];
static float g_fog_last[4];
static void *first_of(const char *cls, bool active) {  // The object of a class, or the first that is switched on.
    Il2CppClass *k = find_class_any(cls);
    void *all = k ? objects_of(k) : NULL;
    for (int i = 0; all && i < ME_I(all, 0x18); i++) {
        void *o = ((void **)((char *)all + 0x20))[i];
        if (o && (!active || behaviour_on(o))) return o;
    }
    return NULL;
}
static void fog_mix(float how_much, void *params) {
    const MethodInfo *set = p_class_get_method_from_name(p_object_get_class(g_fog_so), "set_transitionFogParams", 1);
    const MethodInfo *mix = p_class_get_method_from_name(p_object_get_class(g_fog_so), "set_transition", 1);
    void *a[1] = { params }, *b[1] = { &how_much };
    if (set) invoke("BloomFogSO.set_transitionFogParams", set, g_fog_so, a);
    if (mix) invoke("BloomFogSO.set_transition", mix, g_fog_so, b);
}
static void fog_restore(void) {
    if (!g_fog_so) return;
    if (g_fog_copy) fog_mix(0, NULL);
    for (int i = 0; i < 2; i++) if (g_fog_handle[i]) p_gchandle_free(g_fog_handle[i]), g_fog_handle[i] = 0;
    g_fog_so = g_fog_copy = NULL;
}
static void fog_track_frame(void) {
    if (!g_tk.nev || !g_tk.st || !g_nx_chroma || !g_level_end || !fx_mine()) return;
    tk_advance();
    if (!g_tk.fog) return;
    if (!g_fog_so) {
        if (!(g_fog_so = first_of("BloomFogSO", false))) { g_tk.fog = 0; return; }
        g_fog_handle[0] = p_gchandle_new(g_fog_so, false);
        Il2CppClass *k = find_class_any("UnityEngine.Object");
        const MethodInfo *clone = k ? p_class_get_method_from_name(k, "Internal_CloneSingle", 1) : NULL;
        void *a[1] = { *(void **)((char *)g_fog_so + EN_BLOOM_DEFAULT) };
        g_fog_copy = clone && a[0] ? invoke("Object.Internal_CloneSingle", clone, NULL, a) : NULL;
        slog("Chroma fog track: %s", g_fog_copy ? "started" : "the game's fog was not found");
        if (!g_fog_copy) return;
        g_fog_handle[1] = p_gchandle_new(g_fog_copy, false);
        const int32_t at[4] = { EN_FP_ATTENUATION, EN_FP_OFFSET, EN_FP_START_Y, EN_FP_HEIGHT };
        for (int i = 0; i < 4; i++) g_fog_last[i] = ME_F(g_fog_copy, at[i]);
        fog_mix(1, g_fog_copy);
    }
    if (!g_fog_copy) return;
    const int32_t at[4] = { EN_FP_ATTENUATION, EN_FP_OFFSET, EN_FP_START_Y, EN_FP_HEIGHT };
    bool changed = ME_F(g_fog_so, EN_BLOOM_TRANSITION) != 1;
    float v[4];
    for (int i = 0; i < 4; i++) if (tk_act(&g_tk.st[g_tk.fog - 1], AN_FOG_ATT + i, false, v) && v[0] != g_fog_last[i]) ME_F(g_fog_copy, at[i]) = g_fog_last[i] = v[0], changed = true;
    if (changed) fog_mix(1, g_fog_copy);
}

// ---- The colour of a material on a track ----
enum { MAT_TRACKED = 256 };
static struct { void *mat; uint32_t handle; uint16_t track; bool clear, any; float last[4]; } g_mtr[MAT_TRACKED];  // clear: its colour has no alpha (see en_material)
static int g_nmtr;
static void mat_track_reset(void) {
    for (int i = 0; i < g_nmtr; i++) p_gchandle_free(g_mtr[i].handle);
    g_nmtr = 0;
}
static void mat_track_add(void *mat, uint16_t track, uint8_t shader, uint8_t kw) {
    if (!mat || !track || g_nmtr == MAT_TRACKED) return;
    for (int i = 0; i < g_nmtr; i++) if (g_mtr[i].mat == mat) return;
    memset(&g_mtr[g_nmtr], 0, sizeof(g_mtr[0]));
    g_mtr[g_nmtr].mat = mat, g_mtr[g_nmtr].track = track, g_mtr[g_nmtr].handle = p_gchandle_new(mat, false);
    g_mtr[g_nmtr++].clear = !shader && kw && kw <= KW_SETS && !g_kw[kw - 1].n;
}
static void mat_track_frame(void) {
    if (!g_nmtr || !g_tk.nev || !g_tk.st || !fx_mine()) return;
    tk_advance();
    static const MethodInfo *set;
    if (!set) set = p_class_get_method_from_name(p_object_get_class(g_mtr[0].mat), "set_color", 1);
    for (int i = 0; set && i < g_nmtr; i++) {
        float v[4];
        if (g_mtr[i].track > g_tk.stcap || !tk_act(&g_tk.st[g_mtr[i].track - 1], AN_COLOR, false, v)) continue;
        if (g_mtr[i].clear) v[3] = 0;
        if (g_mtr[i].any && !memcmp(v, g_mtr[i].last, 16)) continue;
        memcpy(g_mtr[i].last, v, 16), g_mtr[i].any = true;
        void *a[1] = { v };
        invoke("Material.set_color", set, g_mtr[i].mat, a);
    }
}

// ---- AssignPlayerToTrack with the target Head, LeftHand or RightHand ----
// As in the mod, the head or the controller moves into an object of its own, which the track moves. A second one inside it stands where the
// player's origin stood, because the game writes positions that are relative to that (the room settings).
static struct { void *holder, *room; uint32_t handle[2]; bool tried; } g_part[TK_TARGETS];
static bool g_paused;
static void player_pause(void *controller), player_paused(void *controller), player_reset(void);
static void parts_reset(void) {
    for (int i = 0; i < TK_TARGETS; i++) for (int k = 0; k < 2; k++) if (g_part[i].handle[k]) p_gchandle_free(g_part[i].handle[k]);
    memset(g_part, 0, sizeof(g_part));
}
static void *part_transform(int part, void *pt) {
    if (part == TK_HEAD) return *(void **)((char *)pt + NX_PT_HEAD);
    void *manager = first_of("PlayerVRControllersManager", true);
    void *hand = manager ? call0(manager, part == TK_LEFT ? "get_leftHandVRController" : "get_rightHandVRController") : NULL;
    return hand ? call0(hand, "get_transform") : NULL;
}
static void part_place(int part, bool rest) {
    float p[3] = { 0, 0, 0 }, q[4] = { 0, 0, 0, 1 }, s[3];
    if (!rest) tk_track_xf(g_tk.part[part], p, q, s);
    if (g_tk.moved) {  // everything of the player goes where the origin goes
        an_rotate(g_tk.mr, p, p);
        for (int k = 0; k < 3; k++) p[k] += g_tk.mp[k];
        nx_quat_mul(g_tk.mr, q, q);
    }
    g_tr.set_pos(g_part[part].holder, (an_v3){ p[0], p[1], p[2] }, g_tr.m_set_pos);
    g_tr.set_rot(g_part[part].holder, (an_q){ q[0], q[1], q[2], q[3] }, g_tr.m_set_rot);
}
static void tk_parts_frame(void) {  // After the origin was moved.
    void *pt = g_mv.real ? *(void **)((char *)g_mv.real + MV_PLAYER) : NULL;
    if (!pt || !g_tk.origin) return;
    for (int i = TK_HEAD; i < TK_TARGETS; i++) {
        if (!g_tk.part[i]) continue;
        if (!g_part[i].tried) {
            static const char *const names[TK_TARGETS] = { "", "NoodlePlayerTransformHead", "NoodlePlayerTransformLeftHand", "NoodlePlayerTransformRightHand" };
            g_part[i].tried = true;
            void *t = part_transform(i, pt), *above = call0(g_tk.origin, "get_parent");
            void *holder = t ? new_transform(names[i]) : NULL, *room = holder ? new_transform("NoodleRoomOffset") : NULL;
            slog("Noodle player track: %s %s", names[i], room ? "ready" : "not found");
            if (!room) continue;
            g_part[i].handle[0] = p_gchandle_new(holder, false), g_part[i].handle[1] = p_gchandle_new(room, false);
            set_parent(holder, above, false);
            set_parent(room, holder, false);
            g_tr.set_pos(room, (an_v3){ g_tk.obase[0], g_tk.obase[1], g_tk.obase[2] }, g_tr.m_set_pos);
            g_tr.set_rot(room, (an_q){ g_tk.orot[0], g_tk.orot[1], g_tk.orot[2], g_tk.orot[3] }, g_tr.m_set_rot);
            g_part[i].holder = holder, g_part[i].room = room;
            part_place(i, true);
            set_parent(t, room, true);
        }
        if (g_part[i].holder) part_place(i, g_paused);
    }
}
static void (*o_Pause)(void *self, void *mi);
static void hk_Pause(void *self, void *mi) {
    if (self) player_pause(self);
    o_Pause(self, mi);
    if (!self || ME_I(self, PC_STATE) != 0) return;  // 0: paused. The game may refuse.
    player_paused(self);
    g_paused = true;
    if (g_tr.ready) for (int i = TK_HEAD; i < TK_TARGETS; i++) if (g_part[i].holder) part_place(i, true);
}
static void (*o_Resumed)(void *self, void *mi);
static void hk_Resumed(void *self, void *mi) { g_paused = false; o_Resumed(self, mi); }

// ---- What points may use while the song plays (base_values.h; Tracks: BaseProviderHooks) ----
enum { BO_SCORE, BO_COMBO, BO_ENERGY, BO_RELATIVE, BO_HEIGHT, BO_HANDS, BO_OBJECTS };
static void *g_bo[BO_OBJECTS];
static uint32_t g_bo_handle[BO_OBJECTS];
static bool g_bo_looked[BO_OBJECTS];
static uint64_t g_base_at;
static void base_reset(void) {
    for (int i = 0; i < BO_OBJECTS; i++) if (g_bo_handle[i]) p_gchandle_free(g_bo_handle[i]);
    memset(g_bo, 0, sizeof(g_bo)), memset(g_bo_handle, 0, sizeof(g_bo_handle)), memset(g_bo_looked, 0, sizeof(g_bo_looked));
    g_base_at = 0;
}
static void *base_object(int which) {
    static const char *const names[BO_OBJECTS] = { "ScoreController", "ComboController", "GameEnergyCounter", "RelativeScoreAndImmediateRankCounter", "PlayerHeightDetector", "PlayerVRControllersManager" };
    if (!g_bo_looked[which]) {
        g_bo_looked[which] = true;
        if ((g_bo[which] = first_of(names[which], true))) g_bo_handle[which] = p_gchandle_new(g_bo[which], false);
    }
    return g_bo[which];
}
static void base_level(void *setup) {  // A level is being set up.
    memset(g_pv_base, 0, sizeof(g_pv_base));
    g_pv_base[PV_MULTIPLIER][0] = g_pv_base[PV_RELATIVE][0] = 1, g_pv_base[PV_ENERGY][0] = 0.5f;
    for (int i = 0; i < 3; i++) g_pv_base[PV_HEAD + 5 * i + 1][3] = g_pv_base[PV_HEAD + 5 * i + 4][3] = 1;
    void *settings = *(void **)((char *)setup + GCS_PLAYER_SETTINGS), *scheme = *(void **)((char *)setup + GCS_COLOR_SCHEME);
    void *height = settings ? call0(settings, "get_playerHeight") : NULL, *left = settings ? call0(settings, "get_leftHanded") : NULL;
    if (height) g_pv_base[PV_HEIGHT][0] = *(float *)((char *)height + 0x10);
    if (!scheme) return;
    const bool swapped = left && *(bool *)((char *)left + 0x10);
    const int32_t from[] = { CS_ENV0, CS_ENV0B, CS_ENV1, CS_ENV1B, CS_ENVW, CS_ENVWB, swapped ? CS_B : CS_A, swapped ? CS_A : CS_B, CS_WALL, CS_A, CS_B };
    for (int i = 0; i < 11; i++) memcpy(g_pv_base[PV_ENV0 + i], (char *)scheme + from[i], 16);
}
static void base_number(int which, int object, const char *getter, bool whole) {
    if (!(g_pv_used >> which & 1)) return;
    void *o = base_object(object), *v = o ? call0(o, getter) : NULL;
    if (v) g_pv_base[which][0] = whole ? (float)*(int32_t *)((char *)v + 0x10) : *(float *)((char *)v + 0x10);
}
static bool base_length(void) { return g_pv_used >> PV_LENGTH & 1; }
static void base_frame(void) {
    if (!fx_mine()) return;
    const uint64_t now = sceKernelGetProcessTime();
    const float seconds = g_base_at && now > g_base_at ? (float)(now - g_base_at) * 1e-6f : 0;
    g_base_at = now;
    g_pv_base[PV_TIME][0] = g_song_time, g_pv_base[PV_LENGTH][0] = g_song_len > 0 ? g_song_len : 0;
    if (g_mv.real) g_pv_base[PV_NJS][0] = ME_F(g_mv.real, MV_NJS), g_pv_base[PV_JUMP][0] = ME_F(g_mv.real, MV_JUMP_DIST), g_pv_base[PV_OFFSET][0] = g_mv.value;
    base_number(PV_HEIGHT, BO_HEIGHT, "get_playerHeight", false);
    base_number(PV_SCORE, BO_SCORE, "get_multipliedScore", true);
    base_number(PV_SCORE_MAX, BO_SCORE, "get_immediateMaxPossibleMultipliedScore", true);
    base_number(PV_SCORE_MOD, BO_SCORE, "get_modifiedScore", true);
    base_number(PV_SCORE_MOD_MAX, BO_SCORE, "get_immediateMaxPossibleModifiedScore", true);
    base_number(PV_RELATIVE, BO_RELATIVE, "get_relativeScore", false);
    base_number(PV_ENERGY, BO_ENERGY, "get_energy", false);
    void *o;
    if ((g_pv_used >> PV_COMBO & 1) && (o = base_object(BO_COMBO))) g_pv_base[PV_COMBO][0] = (float)ME_I(o, CC_COMBO);
    if ((g_pv_used >> PV_MULTIPLIER & 1) && (o = base_object(BO_SCORE)) && (o = *(void **)((char *)o + SC_MULTIPLIER))) g_pv_base[PV_MULTIPLIER][0] = (float)ME_I(o, SMC_MULTIPLIER);
    for (int part = 0; part < 3; part++) {
        const int first = PV_HEAD + 5 * part;
        if (!(g_pv_used >> first & 31)) continue;
        void *pt = g_mv.real ? *(void **)((char *)g_mv.real + MV_PLAYER) : NULL, *hands = part ? base_object(BO_HANDS) : NULL, *t = NULL;
        if (!part) t = pt ? *(void **)((char *)pt + NX_PT_HEAD) : NULL;
        else if (hands && (o = call0(hands, part == 1 ? "get_leftHandVRController" : "get_rightHandVRController"))) t = call0(o, "get_transform");
        static const char *const getters[5] = { "get_localPosition", "get_localRotation", "get_localScale", "get_position", "get_rotation" };
        for (int i = 0; t && i < 5; i++) if ((g_pv_used >> (first + i) & 1) && (o = call0(t, getters[i]))) memcpy(g_pv_base[first + i], (char *)o + 0x10, i == 1 || i == 4 ? 16 : 12);
    }
    pv_smooth(seconds);
}

static void more_reset(void) {  // A level starts, or it is over.
    fog_restore();
    mat_track_reset();
    parts_reset();
    player_reset();
    base_reset();
    g_nlinks = 0, g_paused = g_no_debris = false;
}
static void (*o_LevelGone)(void *self, void *mi);
static void hk_LevelGone(void *self, void *mi) { more_reset(); o_LevelGone(self, mi); }
static void (*o_ClockGone)(void *self, void *mi);  // In multiplayer nobody can pause, so only the song's clock tells that it is over.
static void hk_ClockGone(void *self, void *mi) { more_reset(); o_ClockGone(self, mi); }
