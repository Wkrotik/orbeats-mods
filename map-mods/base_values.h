// Points whose values are worked out while the song plays: base values ("baseHeadPosition", parts of them with ".x", smoothed with ".s0_5") and
// modifiers ([1, 2, 3, "opMul"], which may hold further ones). The rules are those of Tracks 2.5.4 (tracks-rs, src/providers and src/modifiers; Heck, MIT).
// SPDX-License-Identifier: GPL-3.0-only
enum {
    PV_NJS, PV_OFFSET, PV_JUMP, PV_HEIGHT, PV_COMBO, PV_SCORE, PV_SCORE_MAX, PV_SCORE_MOD, PV_SCORE_MOD_MAX, PV_RELATIVE, PV_MULTIPLIER, PV_ENERGY, PV_TIME, PV_LENGTH,
    PV_ENV0, PV_ENV0B, PV_ENV1, PV_ENV1B, PV_ENVW, PV_ENVWB, PV_NOTE0, PV_NOTE1, PV_WALL, PV_SABER_A, PV_SABER_B,
    PV_HEAD, PV_LEFT = PV_HEAD + 5, PV_RIGHT = PV_LEFT + 5, PV_BASES = PV_RIGHT + 5  // of each: local position, rotation and scale, then position and rotation
};
static const struct { const char *name; uint8_t parts; bool turn; } pv_bases[PV_BASES] = {
    { "baseNoteJumpMovementSpeed", 1 }, { "baseNoteJumpStartBeatOffset", 1 }, { "baseJumpDistance", 1 }, { "basePlayerHeight", 1 }, { "baseCombo", 1 }, { "baseMultipliedScore", 1 },
    { "baseImmediateMaxPossibleMultipliedScore", 1 }, { "baseModifiedScore", 1 }, { "baseImmediateMaxPossibleModifiedScore", 1 }, { "baseRelativeScore", 1 }, { "baseMultiplier", 1 },
    { "baseEnergy", 1 }, { "baseSongTime", 1 }, { "baseSongLength", 1 },
    { "baseEnvironmentColor0", 4 }, { "baseEnvironmentColor0Boost", 4 }, { "baseEnvironmentColor1", 4 }, { "baseEnvironmentColor1Boost", 4 }, { "baseEnvironmentColorW", 4 },
    { "baseEnvironmentColorWBoost", 4 }, { "baseNote0Color", 4 }, { "baseNote1Color", 4 }, { "baseObstaclesColor", 4 }, { "baseSaberAColor", 4 }, { "baseSaberBColor", 4 },
    { "baseHeadLocalPosition", 3 }, { "baseHeadLocalRotation", 3, true }, { "baseHeadLocalScale", 3 }, { "baseHeadPosition", 3 }, { "baseHeadRotation", 3, true },
    { "baseLeftHandLocalPosition", 3 }, { "baseLeftHandLocalRotation", 3, true }, { "baseLeftHandLocalScale", 3 }, { "baseLeftHandPosition", 3 }, { "baseLeftHandRotation", 3, true },
    { "baseRightHandLocalPosition", 3 }, { "baseRightHandLocalRotation", 3, true }, { "baseRightHandLocalScale", 3 }, { "baseRightHandPosition", 3 }, { "baseRightHandRotation", 3, true },
};
static float g_pv_base[PV_BASES][4];  // Rotations are quaternions here and three angles for a point, as in the mod.
static uint64_t g_pv_used;            // the base values this map asks for

enum { PV_SOURCES = 256, PV_NODES = 60000, PV_DEEP = 8 };
enum { PV_IS_BASE, PV_IS_PART, PV_IS_SMOOTH, PV_IS_SMOOTH_TURN };
static struct pv_source { uint64_t name; uint8_t kind, parts, part[4]; uint16_t from; float speed, now[4], turn[4]; } g_pv_src[PV_SOURCES];  // from: a base value, or an earlier source
static unsigned g_pv_nsrc;
enum { PV_NUMBER, PV_SOURCE, PV_MODIFIER, PV_NONE };
static struct pv_node { uint8_t kind, op; uint16_t next, inside; float number; } *g_pv_node;  // op: + - * / as text; inside: a source, or the first node of a modifier
static uint32_t g_pv_nnode, g_pv_capnode;
static void pv_reset(void) { g_pv_nsrc = g_pv_nnode = 0, g_pv_used = 0; }

static void nx_quat_euler(const float *deg, float *q);
static void q_slerp(const float *a, const float *b, float t, float *o);
static void pv_angles(const float *q, float *deg) {  // Back from a quaternion, in Unity's order.
    const float x = q[0], y = q[1], z = q[2], w = q[3], s = 2 * (x * w - y * z), r = 57.29577951f;
    if (fabsf(s) > 0.99999f) { deg[0] = s > 0 ? 90 : -90, deg[1] = atan2f(2 * (y * w - x * z), 1 - 2 * (y * y + z * z)) * r, deg[2] = 0; return; }
    deg[0] = asinf(s) * r, deg[1] = atan2f(2 * (x * z + y * w), 1 - 2 * (x * x + y * y)) * r, deg[2] = atan2f(2 * (x * y + z * w), 1 - 2 * (x * x + z * z)) * r;
}
static int pv_values(int source, float *v) {
    const struct pv_source *s = &g_pv_src[source];
    v[0] = v[1] = v[2] = v[3] = 0;
    if (s->kind == PV_IS_BASE) {
        if (pv_bases[s->from].turn) pv_angles(g_pv_base[s->from], v); else memcpy(v, g_pv_base[s->from], 16);
    } else if (s->kind == PV_IS_PART) {
        float all[4];
        const int n = pv_values(s->from, all);
        for (int i = 0; i < s->parts; i++) v[i] = s->part[i] < n ? all[s->part[i]] : 0;
    } else memcpy(v, s->now, 16);
    return s->parts;
}
// "baseHeadRotation.s4.x": 1 + its number, 0: no such value, or no room.
static uint32_t pv_source(const char *name, int len) {
    int dot = len;
    while (dot > 0 && name[dot - 1] != '.') dot--;
    const uint64_t h = name_hash(name, len);
    for (unsigned i = 0; i < g_pv_nsrc; i++) if (g_pv_src[i].name == h) return i + 1;
    struct pv_source s = { .name = h };
    if (!dot) {
        int base = 0;
        while (base < PV_BASES && !nx_key(name, len, pv_bases[base].name)) base++;
        if (base == PV_BASES) { slog("map: there is no base value %.*s", len, name); return 0; }
        s.from = (uint16_t)base, s.parts = pv_bases[base].parts, g_pv_used |= 1ull << base;
    } else {
        const char *part = name + dot;
        const int n = len - dot;
        int points = 0;
        for (int i = 0; i < dot; i++) points += name[i] == '.';
        const uint32_t from = points > PV_DEEP ? 0 : pv_source(name, dot - 1);
        if (!from || n <= 0) return 0;
        s.from = (uint16_t)(from - 1);
        if (*part == 's') {
            char number[16];
            int k = 0;
            for (; k + 1 < n && k < 15; k++) number[k] = part[k + 1] == '_' ? '.' : part[k + 1];
            number[k] = 0;
            char *end;
            s.speed = strtof(number, &end);
            if (end == number || *end) s.speed = 1;
            s.kind = g_pv_src[from - 1].kind == PV_IS_BASE && pv_bases[g_pv_src[from - 1].from].turn ? PV_IS_SMOOTH_TURN : PV_IS_SMOOTH;
            s.parts = g_pv_src[from - 1].parts, s.turn[3] = 1;
        } else {
            s.kind = PV_IS_PART;
            for (int i = 0; i < n && i < 4; i++) { const char c = part[i] | 32; s.part[s.parts++] = c == 'y' ? 1 : c == 'z' ? 2 : c == 'w' ? 3 : 0; }
        }
    }
    if (g_pv_nsrc == PV_SOURCES) return 0;
    g_pv_src[g_pv_nsrc] = s;
    return ++g_pv_nsrc;
}
static uint32_t pv_node(struct pv_node n) {  // 1 + its number
    if (g_pv_nnode == PV_NODES) return 0;
    if (g_pv_nnode == g_pv_capnode) {
        const uint32_t cap = g_pv_capnode ? g_pv_capnode * 2 : 512;
        struct pv_node *more = bm_realloc(g_pv_node, cap * sizeof(*more));
        if (!more) return 0;
        g_pv_node = more, g_pv_capnode = cap;
    }
    g_pv_node[g_pv_nnode] = n;
    return ++g_pv_nnode;
}
// The values and modifiers of one array. *count: values, *live: some of them are known only during the song.
static const char *pv_parse(const char *p, int depth, uint32_t *first, uint8_t *op, int *count, bool *live) {
    struct nx_it it = { p + 1, false };
    uint32_t last = 0;
    *first = 0;
    while (nx_elem(&it)) {
        struct pv_node n = { PV_NONE };
        if (*it.p == '"') {
            const char *end = nx_str_end(it.p), *s = it.p + 1;
            if (!end) return NULL;
            const int len = (int)(end - it.p) - 2;
            static const char *const ops[] = { "opAdd", "opSub", "opMul", "opDiv" };
            for (int i = 0; op && i < 4; i++) if (nx_key(s, len, ops[i])) *op = (uint8_t)"+-*/"[i];
            if (len > 4 && !memcmp(s, "base", 4)) {
                const uint32_t source = pv_source(s, len);
                if (source) n = (struct pv_node){ .kind = PV_SOURCE, .inside = (uint16_t)(source - 1) }, *count += g_pv_src[source - 1].parts, *live = true;
            }
            it.p = end;
        } else if (*it.p == '[') {
            uint32_t inside = 0; uint8_t how = 0; int values = 0;
            if (depth == PV_DEEP) { it.p = nx_skip(it.p); if (!it.p) return NULL; continue; }
            if (!(it.p = pv_parse(it.p, depth + 1, &inside, &how, &values, live))) return NULL;
            if (inside && how) n = (struct pv_node){ .kind = PV_MODIFIER, .op = how, .inside = (uint16_t)inside };
        } else {
            float f; bool has;
            if (!(it.p = nx_num(it.p, &f, &has))) return NULL;
            if (has) n = (struct pv_node){ .kind = PV_NUMBER, .number = f }, ++*count;
        }
        if (n.kind == PV_NONE) continue;
        const uint32_t id = pv_node(n);
        if (!id) continue;
        if (last) g_pv_node[last - 1].next = (uint16_t)id; else *first = id;
        last = id;
    }
    return it.fail ? NULL : it.p;
}
static void pv_eval(uint32_t first, int parts, float *out) {
    int n = 0;
    float v[4];
    for (int i = 0; i < 4; i++) out[i] = 0;
    for (uint32_t i = first; i; i = g_pv_node[i - 1].next) {
        const struct pv_node *a = &g_pv_node[i - 1];
        if (a->kind == PV_NUMBER) { if (n < parts) out[n++] = a->number; }
        else if (a->kind == PV_SOURCE) { const int m = pv_values(a->inside, v); for (int k = 0; k < m && n < parts; k++) out[n++] = v[k]; }
    }
    for (uint32_t i = first; i; i = g_pv_node[i - 1].next) {
        const struct pv_node *a = &g_pv_node[i - 1];
        if (a->kind != PV_MODIFIER) continue;
        pv_eval(a->inside, parts, v);
        for (int k = 0; k < parts; k++) out[k] = a->op == '+' ? out[k] + v[k] : a->op == '-' ? out[k] - v[k] : a->op == '*' ? out[k] * v[k] : out[k] / v[k];
    }
}
// A point with base values or modifiers, p at its '['. parts: as in an_parse_prop. A point that never changes becomes an ordinary one.
static bool pv_point(const char *p, int parts, struct an_pt *a) {
    const uint32_t before = g_pv_nnode;
    uint32_t first; int count = 0; bool live = false;
    if (!pv_parse(p, 0, &first, NULL, &count, &live)) return false;
    if (!parts) parts = count <= 2 ? 1 : count >= 5 ? 4 : 3;
    struct pv_node *time = NULL;
    for (uint32_t i = first; i; i = g_pv_node[i - 1].next) if (g_pv_node[i - 1].kind != PV_MODIFIER) time = &g_pv_node[i - 1];
    a->t = 0;
    if (count > parts && time && time->kind == PV_NUMBER) a->t = time->number, time->kind = PV_NONE;
    if (live) { a->live = (uint8_t)parts, memcpy(a->v, &first, 4); return true; }
    pv_eval(first, parts, a->v);
    g_pv_nnode = before;
    return true;
}
static const float *pt_values(const struct an_pt *p, float *room) {
    if (!p->live) return p->v;
    uint32_t first;
    memcpy(&first, p->v, 4);
    pv_eval(first, p->live, room);
    return room;
}
static void pv_smooth(float seconds) {  // Once per frame, after the base values are read.
    for (unsigned i = 0; i < g_pv_nsrc; i++) {
        struct pv_source *s = &g_pv_src[i];
        if (s->kind < PV_IS_SMOOTH) continue;
        float to[4], f = s->speed * seconds;
        f = f < 0 ? 0 : f > 1 ? 1 : f;
        if (s->kind == PV_IS_SMOOTH) { pv_values(s->from, to); for (int k = 0; k < 4; k++) s->now[k] += (to[k] - s->now[k]) * f; }
        else { q_slerp(s->turn, g_pv_base[g_pv_src[s->from].from], f, s->turn), pv_angles(s->turn, s->now), s->now[3] = 0; }
    }
}
