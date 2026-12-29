// Lights that change one by one. A light effect whose events name single lights (`lightID`, `_propID`), an `easing` or a `lerpType` is not left to the game,
// whose fade is one for the whole group: every light has its own fade here, as in Chroma (ChromaLightSwitchEventEffect and ChromaIDColorTween, MIT).
// A light that a fade is waiting for ("transition", values 4, 8 and 12) looks for its own next event, which may be one for the whole group.
// SPDX-License-Identifier: GPL-3.0-only
enum { LT_MAX = 2048, LT_SLOTS = 4096, LT_GROUP = LID_LIGHTS, LT_EFFECTS = 32, LT_AHEAD = 2048 };
struct lt { void *light, *effect, *ev, *next; uint32_t handle; float from[4], to[4], start, dur; uint8_t ease; bool hsv, run; };
static struct lt g_lt[LT_MAX];
static uint16_t g_lt_slot[LT_SLOTS];  // by the light's address: 1 + its place in g_lt
static int g_lt_n;
static struct { void *self; bool own; float col[4]; } g_lt_effect[LT_EFFECTS];  // own: the map's colour is in col
static unsigned g_ch_id_events, g_ch_id_missing;

// Each run of a level has new lights. The song time alone does not show a restart right at the start of the song.
static void ch_light_reset(void) {
    quest_grad_reset();
    memset(g_ch_grad, 0, sizeof(g_ch_grad));
    for (int i = 0; i < g_lt_n; i++) if (g_lt[i].handle) p_gchandle_free(g_lt[i].handle);
    memset(g_lt_slot, 0, sizeof(g_lt_slot)), memset(g_lt_effect, 0, sizeof(g_lt_effect));
    g_lt_n = 0;
}
static struct lt *lt_of(void *light) {
    unsigned h = (unsigned)(((uintptr_t)light >> 4) * 2654435761u) % LT_SLOTS;
    while (g_lt_slot[h]) {
        if (g_lt[g_lt_slot[h] - 1].light == light) return &g_lt[g_lt_slot[h] - 1];
        h = (h + 1) % LT_SLOTS;
    }
    if (g_lt_n == LT_MAX) return NULL;
    struct lt *t = &g_lt[g_lt_n++];
    memset(t, 0, sizeof(*t));
    t->light = light, t->handle = p_gchandle_new(light, false);
    g_lt_slot[h] = (uint16_t)g_lt_n;
    return t;
}
static int lt_effect(void *self) {
    int free = -1;
    for (int i = 0; i < LT_EFFECTS; i++) {
        if (g_lt_effect[i].self == self) return i;
        if (free < 0 && !g_lt_effect[i].self) free = i;
    }
    if (free >= 0) g_lt_effect[free].self = self;
    return free;
}
static void lt_send(const struct lt *t, const float *rgba) {
    static Il2CppClass *k_last; static const MethodInfo *m_set, *m_on;
    Il2CppClass *k = p_object_get_class(t->light);
    if (k != k_last) { k_last = k; m_set = p_class_get_method_from_name(k, "ColorWasSet", 1); m_on = p_class_get_method_from_name(k, "get_isRegistered", 0); }
    if (!m_set) { g_ch_id_missing++; return; }
    Il2CppObject *on = m_on ? invoke("ILightWithId.get_isRegistered", m_on, t->light, NULL) : NULL;
    if (on && !*(bool *)((char *)on + 0x10)) return;
    void *manager = *(void **)((char *)t->effect + CH_LSE_MANAGER);
    if (manager) *(bool *)((char *)manager + CH_LWM_CHANGED) = true;
    float col[4]; memcpy(col, rgba, 16);
    void *a[1] = { col };
    invoke("ILightWithId.ColorWasSet", m_set, t->light, a);
}
static void lt_show(struct lt *t) {
    float f = t->dur > 0 ? (g_song_time - t->start) / t->dur : 0, col[4];
    f = f < 0 ? 0 : f;
    if (f >= 1) f = 1, t->run = false;
    f = an_ease(t->ease, f);
    if (t->hsv) track_color(t->from, t->to, f, col);
    else for (int k = 0; k < 4; k++) col[k] = t->from[k] + (t->to[k] - t->from[k]) * f;
    lt_send(t, col);
}
static void lt_frame(void) {
    for (int i = 0; i < g_lt_n; i++) {
        if (!g_lt[i].run) continue;
        if (g_song_time < g_lt[i].start - 0.1f) g_lt[i].run = false;  // the song started again: the light is gone
        else lt_show(&g_lt[i]);
    }
}
// The game's own colour for an event value (GetNormalColor, GetHighlightColor); the map's colour takes the place of red, green and blue.
static void lt_color(void *self, int value, bool high, const float *map, float light, float *out) {
    static const MethodInfo *m[2];
    if (!m[high]) m[high] = p_class_get_method_from_name(p_object_get_class(self), high ? "GetHighlightColor" : "GetNormalColor", 2);
    bool boost = *(bool *)((char *)self + CH_LSE_BOOST);
    void *a[2] = { &value, &boost };
    Il2CppObject *c = m[high] ? invoke("LightSwitchEventEffect.GetColor", m[high], self, a) : NULL;
    if (c) memcpy(out, (char *)c + 0x10, 16); else out[0] = out[1] = out[2] = out[3] = 1;
    if (map && !ch_white(value)) memcpy(out, map, 12), out[3] *= map[3];
    out[3] *= light;
}
static int lt_kind(int value) { return value == -1 ? 3 : value < 0 || value > 12 ? -1 : value ? (value - 1) % 4 + 1 : 0; }  // 0 off, 1 on, 2 flash, 3 fade, 4 transition
// The colour a transition goes to: the next event's.
static bool lt_next_color(void *self, void *next, float *out) {
    if (!next || lt_kind(ME_I(next, BEV_VALUE)) != 4) return false;
    const struct ev_col *e = ev_get(next);
    lt_color(self, ME_I(next, BEV_VALUE), false, e && e->own_col && !e->g.on ? e->col : NULL, ME_F(next, BEV_FLOAT), out);
    return true;
}
static bool lt_colors(int effect, void *ev, void *next, float *from, float *to) {  // -> the light goes on to the next event
    void *self = g_lt_effect[effect].self;
    const float *map = g_lt_effect[effect].own ? g_lt_effect[effect].col : NULL;
    const int value = ME_I(ev, BEV_VALUE), kind = lt_kind(value);
    const float light = ME_F(ev, BEV_FLOAT), off = ME_F(self, CH_LSE_OFF_INTENSITY) * light;
    lt_color(self, kind ? value : 0, kind == 2 || kind == 3, map, light, from);
    if (kind == 2 || kind == 3) {
        lt_color(self, value, false, map, light, to);
        if (kind == 3) to[3] = off;
        return false;
    }
    if (!kind) from[3] = off;
    if (!lt_next_color(self, next, to)) { memcpy(to, from, 16); return false; }
    if (!kind) memcpy(from, to, 12), from[3] = 0;
    return true;
}
// Another colour for what the lights show already: a gradient went on, or the boost colours came or went.
static void lt_refresh(void *self) {
    const int effect = lt_effect(self);
    if (effect < 0) return;
    void *ev = NULL, *next = NULL;
    float from[4], to[4];
    for (int i = 0; i < g_lt_n; i++) {
        struct lt *t = &g_lt[i];
        if (t->effect != self || !t->ev) continue;
        if (t->ev != ev || t->next != next) lt_colors(effect, ev = t->ev, next = t->next, from, to);
        memcpy(t->from, from, 16), memcpy(t->to, to, 16);
        lt_show(t);
    }
}
// Marks the lights an event is for, by their place in the group's order (see lid_sync).
static void lt_pick(const struct ev_col *e, const struct lid_order *o, void *list, bool *mark) {
    if (!e || !e->id_count) { memset(mark, true, LT_GROUP); return; }
    memset(mark, false, LT_GROUP);
    int nsets = 0;
    const uint8_t *sets = e->prop && o->count ? ch_prop_sets(list, o->items, o->count, &nsets) : NULL;
    for (unsigned j = 0; j < e->id_count && e->id_first + j < g_ev_nids; j++) {
        const int id = (int)g_ev_ids[e->id_first + j];
        if (e->prop) { for (int i = 0; sets && i < o->count && i < CH_PROP_LIGHTS; i++) if (sets[i] == id && o->at[i] >= 0) mark[o->at[i]] = true; continue; }
        const int i = lid_index(o, id);
        if (i >= 0) mark[i] = true;
    }
}
static void lt_event(void *self, void *ev, const struct ev_col *e) {
    static void *next[LT_GROUP];
    static bool mark[LT_GROUP], ahead[LT_GROUP];
    void *manager = *(void **)((char *)self + CH_LSE_MANAGER), *arr = manager ? *(void **)((char *)manager + CH_LWM_LIGHTS) : NULL;
    const int group = ME_I(self, CH_LSE_LIGHTS_ID), type = ME_I(ev, BEV_TYPE), kind = lt_kind(ME_I(ev, BEV_VALUE)), effect = lt_effect(self);
    void *list = arr && group >= 0 && group < ME_I(arr, 0x18) ? ((void **)((char *)arr + 0x20))[group] : NULL;
    if (kind < 0 || effect < 0) return;
    lid_setup();
    const struct lid_order *o = lid_sync(group, list);
    if (!o) return;
    void *const *lights = o->light;
    const int count = o->n;
    int left = 0;
    lt_pick(e, o, list, mark);
    memset(next, 0, sizeof(next));
    for (int i = 0; i < count; i++) left += mark[i] && lights[i];
    const int done = left;
    void *n = kind != 2 && kind != 3 && (g_ev_waits >> type & 1) ? *(void **)((char *)ev + BEV_NEXT) : NULL;
    for (int steps = 0; n && left && steps < LT_AHEAD; steps++, n = *(void **)((char *)n + BEV_NEXT)) {
        lt_pick(ev_get(n), o, list, ahead);
        for (int i = 0; i < count; i++) if (ahead[i] && mark[i] && lights[i] && !next[i]) next[i] = n, left--;
    }
    float from[4], to[4]; bool first = true, on = false; void *last = NULL;
    for (int i = 0; i < count; i++) {
        struct lt *t = mark[i] && lights[i] ? lt_of(lights[i]) : NULL;
        if (!t) continue;
        if (first || next[i] != last) on = lt_colors(effect, ev, last = next[i], from, to), first = false;
        t->effect = self, t->ev = ev, t->next = next[i];
        memcpy(t->from, from, 16), memcpy(t->to, to, 16);
        t->run = on || kind == 2 || kind == 3;
        t->start = on ? ME_F(ev, BDI_TIME) : g_song_time;
        t->dur = on ? ME_F(next[i], BDI_TIME) - t->start : kind == 2 ? 0.6f : kind == 3 ? 1.5f : 0;
        t->ease = e && e->eased ? e->ease : kind == 2 ? QT_EaseOutCubic : kind == 3 ? QT_EaseOutExpo : QT_EaseLinear;
        t->hsv = e && e->hsv;
        lt_show(t);
    }
    g_ch_id_events++;
    if (g_ch_id_logged++ < 6 && !first) slog("Chroma single lights: event type %d value %d, group %d has %d lights, %u ids in the event, %d lights set, colour %.2f %.2f %.2f %.2f (%s)",
                                             type, ME_I(ev, BEV_VALUE), group, count, e ? e->id_count : 0, done, from[0], from[1], from[2], from[3], g_lt_effect[effect].own ? "from the map" : "of the game");
}
