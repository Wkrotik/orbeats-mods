// mods_test                      the marker, and that the mods rest for every other song
// mods_test <damaged> <chart>... reads charts like the game does, each one also <damaged> times with random damage
#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include <time.h>
#include <orbis/libkernel.h>
static uint64_t fake_clock;  // microseconds; 0: the stand-in's own clock
static uint64_t test_time(void) { return fake_clock ? fake_clock : sceKernelGetProcessTime(); }
#define sceKernelGetProcessTime test_time
#include "engine.c"

static int rotation, opened;
static int sceKernelRename(const char *from, const char *to) {
    assert(!strcmp(from, "/data/orbeats/logs/map-mods.txt"));
    assert(!strcmp(to, "/data/orbeats/logs/map-mods-previous.txt"));
    return rotation;
}
static int sceKernelOpen(const char *p, int f, int m) {
    assert(!strcmp(p, "/data/orbeats/logs/map-mods.txt") && f == 0xa01 && m == 0666);
    opened++;
    return 3;
}
static char written[1 << 16];
static size_t writtenSize;
static bool keepLog;
static int64_t sceKernelWrite(int f, const void *p, size_t n) {
    (void)f;
    if (keepLog && writtenSize + n < sizeof written) memcpy(written + writtenSize, p, n), written[writtenSize += n] = 0;
    return (int64_t)n;
}
// Every piece ends at memory that can't be read, so one byte too far is noticed.
static long mapped;
static bool refuse_map;
static int sceKernelMmap(void *a, size_t n, int p, int f, int d, int64_t o, void **out) {
    (void)a, (void)p, (void)f, (void)d, (void)o;
    if (refuse_map) { *out = NULL; return -1; }
    char *at = mmap(NULL, n + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(at != MAP_FAILED && !mprotect(at + n, 4096, PROT_NONE));
    return *out = at, mapped += (long)n, 0;
}
static int sceKernelMunmap(void *p, size_t n) { mapped -= (long)n; return munmap(p, n); }

struct text { char head[0x10]; int32_t size; uint16_t chars[]; };
static struct text *text(const char *s, size_t n) {  // A System.String.
    struct text *t = malloc(sizeof *t + 2 * (n + 1));
    memset(t, 0, sizeof *t);
    t->size = (int32_t)n;
    for (size_t i = 0; i < n; i++) t->chars[i] = (uint8_t)s[i];
    return t->chars[n] = 0, t;
}
static struct text *made;  // Text that the hooks made for the game.
static Il2CppString *string_new(const char *s) { return free(made), made = text(s, strlen(s)); }

static unsigned reads, objects;
static void *json(void *text, void *l, int d, float b, int g, void *e, int v, void *s, void *i, void *m) {
    (void)text, (void)l, (void)d, (void)b, (void)g, (void)e, (void)v, (void)s, (void)i, (void)m;
    return reads++, objects += (unsigned)(g_nx.n[NX_K_NOTE] + g_nx.n[NX_K_BOMB] + g_nx.n[NX_K_OBST]), NULL;
}
static void *load(void *s, void *l, int v, void *c, const MethodInfo *m) { (void)s, (void)l, (void)v, (void)c, (void)m; return NULL; }
static void choose(const char *id) { struct text *t = text(id, strlen(id)); hk_ModelLoad(NULL, t, 0, NULL, NULL); free(t); }
static void chart(const char *s, size_t n, bool v2) {
    struct text *t = text(s, n);
    (v2 ? hk_NxV2Json : hk_NxV3Json)(t, NULL, 4, 120, 0, NULL, 0, NULL, NULL, NULL);
    free(t);
    g_nx_spawned = g_me_spawned = true;  // As if it had been played, so the next one starts clean.
}

// ---- The game's names: a class is its path, a field or method its number in our own lists ----
static const char *broken = "";  // This one is missing or elsewhere.
static int elsewhere;
static const void *assemblies[2];
static Il2CppDomain *domain(void) { return assemblies; }
static const Il2CppAssembly **domain_assemblies(const Il2CppDomain *d, size_t *n) { (void)d; return *n = 2, assemblies; }
static const Il2CppImage *image(const Il2CppAssembly *a) { return a ? a : assemblies; }
static const char *path_of(int i, size_t *n) {  // Of a field's class, or of a method's.
    int fields = sizeof g_fields / sizeof *g_fields;
    if (i < fields) return *n = strlen(g_fields[i].cls), g_fields[i].cls;
    const char *sym = i < fields + T_COUNT ? T[i - fields].sym : NULL;
    return *n = sym ? (size_t)(strstr(sym, "$$") - sym) : 0, i < fields + T_COUNT ? sym ? sym : "" : NULL;
}
static Il2CppClass *known(const char *path, size_t n) {  // The class itself or one around it.
    size_t m;
    const char *p;
    for (int i = 0; (p = path_of(i, &m)); i++)
        if (n && m >= n && !memcmp(p, path, n) && (m == n || p[n] == '.')) {
            static char names[600][200];
            for (int k = 0;; k++) {
                if (!names[k][0]) memcpy(names[k], p, n);
                if (strlen(names[k]) == n && !memcmp(names[k], p, n)) return names[k];
            }
        }
    return NULL;
}
static bool is_namespace(const char *n) { return !strncmp(n, "BeatmapDataLoaderVersion", 24) || !strncmp(n, "BeatmapSaveDataVersion", 22); }
static Il2CppClass *class_from_name(const Il2CppImage *i, const char *ns, const char *name) {
    char path[300];
    if (i != assemblies || (*ns ? !is_namespace(ns) : is_namespace(name))) return NULL;
    return known(path, (size_t)snprintf(path, sizeof path, "%s%s%s", ns, *ns ? "." : "", name));
}
static const char *class_name(Il2CppClass *k) { const char *dot = strrchr(k, '.'); return dot ? dot + 1 : k; }
static Il2CppClass *nested(Il2CppClass *k, void **it) {
    size_t n = strlen(k), m;
    const char *p;
    for (int i = (int)(intptr_t)*it; (p = path_of(i, &m)); i++)
        if (m > n && !memcmp(p, k, n) && p[n] == '.') {
            size_t end = n + 1;
            while (end < m && p[end] != '.') end++;
            return *it = (void *)(intptr_t)(i + 1), known(p, end);
        }
    return NULL;
}
static FieldInfo *field(Il2CppClass *k, const char *name) {
    for (size_t i = 0; i < sizeof g_fields / sizeof *g_fields; i++)
        if (!strcmp(g_fields[i].cls, k) && !strcmp(g_fields[i].name, name)) return strcmp(name, broken) || elsewhere ? (void *)&g_fields[i] : NULL;
    return NULL;
}
static size_t field_offset(FieldInfo *f) {
    const struct field *i = f;
    return (size_t)(*i->var + (i->flag & FLD_INSIDE ? 0x10 : 0) + (strcmp(i->name, broken) ? 0 : elsewhere));
}
struct method { void *code; const char *name; } methods[4000];
static int nmethods;
static const MethodInfo *class_methods(Il2CppClass *k, void **it) {  // Those of one class follow each other, overloads in their order.
    size_t n = strlen(k);
    for (int i = (int)(intptr_t)*it; i < T_COUNT * 4; i++) {
        int want = i % 4;
        for (int t = i / 4; t < T_COUNT; t++, want = 0) {
            const char *sym = T[t].sym;
            if (!sym || strncmp(sym, k, n) || strncmp(sym + n, "$$", 2) || want > T[t].ord) continue;
            struct method *m = &methods[nmethods++ % 4000];
            *it = (void *)(intptr_t)(want < T[t].ord ? t * 4 + want + 1 : t * 4 + 4);
            m->name = sym + n + 2, m->code = want < T[t].ord ? NULL : AT(T[t].rva);
            if (m->code && !strcmp(m->name, broken)) m->code = (char *)m->code + elsewhere, m->name = elsewhere ? m->name : "renamed";
            return m;
        }
        return NULL;
    }
    return NULL;
}
static const char *method_name(const MethodInfo *m) { return ((const struct method *)m)->name; }
static void test_names(void) {
    g_base = 0x10000000, assemblies[1] = &assemblies[1];
    p_domain_get = domain, p_domain_get_assemblies = domain_assemblies, p_assembly_get_image = image, p_class_from_name = class_from_name;
    p_class_get_name = class_name, p_class_get_nested_types = nested, p_class_get_field_from_name = field, p_field_get_offset = field_offset;
    p_class_get_methods = class_methods, p_method_get_name = method_name;
    writtenSize = 0;
    if (!mods_verify()) printf("%s", written), abort();
    assert(!g_mods_off && strstr(written, " 0 differ"));
    broken = "levelID", assert(!mods_verify() && g_mods_off);
    elsewhere = 8, assert(!mods_verify());
    broken = "GetJumpingNoteSpawnData", assert(!mods_verify());
    elsewhere = 0, assert(mods_verify());  // Not found, but its code was compared.
    broken = "SetAllProperties", assert(!mods_verify());
    broken = "", assert(mods_verify());
}

static void test_pressure(void) {
    long before = mapped;
    static struct tk_event events[65537];
    for (unsigned i = 0; i < 65537; i++) events[i] = (struct tk_event){ .beat = (65536 - i) / 4, .anim = i };
    refuse_map = true;
    assert(!tk_order(events, 65537));
    refuse_map = false;
    assert(tk_order(events, 65537));
    for (unsigned i = 1; i < 65537; i++) {
        assert(events[i - 1].beat <= events[i].beat);
        if (events[i - 1].beat == events[i].beat) assert(events[i - 1].anim < events[i].anim);
    }
    refuse_map = true;
    assert(tk_order(events, 65537));  // Sorted maps need no scratch memory.
    refuse_map = false;
    nx_free_load();
    g_nx_chroma = true;
    refuse_map = true;
    assert(!nx_parse_item("{}", false, NX_K_NOTE));
    assert(!nx_parse_array("[null]", false, NX_K_NOTE, NULL));
    const char *colored = "{\"customData\":{\"color\":[1,0,0]}}";
    assert(!nx_parse_item(colored, false, NX_K_NOTE));
    assert(!g_nx.ncd && !g_nx.capcd && !g_nx.cap[NX_K_NOTE]);
    refuse_map = false;
    assert(nx_parse_item(colored, false, NX_K_NOTE) && g_nx.ncd == 1);
    struct nx_cd *old = g_nx.cds;
    g_nx.ncd = g_nx.capcd;
    refuse_map = true;
    assert(!nx_parse_item(colored, false, NX_K_NOTE));
    assert(g_nx.cds == old && g_nx.ncd == g_nx.capcd);
    refuse_map = false;
    nx_free_load();
    assert(mapped == before);
    g_ens.room = 10; g_ens.n = 9;
    assert(en_clone_allowed(EN_CLONES - 1) && !en_clone_allowed(EN_CLONES));
    g_ens.n++;
    assert(!en_clone_allowed(0));
    memset(&g_ens, 0, sizeof g_ens);
    _Alignas(8) char wall[256] = {0};
    me_fix_obst(wall, -2, 1, 2, 2);
    assert(me_tab_get(wall) && ME_I(wall, OD_LINE) == 0);
    me_fix_obst(wall, 1, 1, 1, 2);
    assert(!me_tab_get(wall));
    g_me_spawned = true; me_tab_touch();
}

// Notes and walls with their reflections: 400 at once, more than the busiest map seen so far has.
enum { RF_NOTES = 400 };
struct rf_thing { _Alignas(16) char raw[0x60]; struct rf_thing *tr, *body, *arrow; an_v3 pos, scale; bool mirror; };
static struct rf_thing rf_note[RF_NOTES], rf_mirror[RF_NOTES], rf_tr[2 * RF_NOTES], rf_part[4 * RF_NOTES], rf_wall, rf_wall_tr[2];
static int rf_updates, rf_sets;
static an_v3 rf_get_pos(void *o, const MethodInfo *m) { (void)m; return ((struct rf_thing *)o)->pos; }
static an_v3 rf_get_scale(void *o, const MethodInfo *m) { (void)m; return ((struct rf_thing *)o)->scale; }
static void rf_set_scale(void *o, an_v3 v, const MethodInfo *m) { (void)m; ((struct rf_thing *)o)->scale = v, rf_sets++; }
static void *rf_get_tr(void *o, const MethodInfo *m) { (void)m; return ((struct rf_thing *)o)->tr; }
static void rf_cutout(void *o, float v, const MethodInfo *m) { (void)m; ME_F(o, DS_CUTOUT) = v; }
static const struct { void *code; const char *name; } rf_methods[] = { { (void *)rf_get_pos, "get_position" }, { (void *)rf_get_scale, "get_localScale" }, { NULL, "GetComponentInChildren" }, { NULL, "get_name" } };
static Il2CppClass *rf_class(void *o) { return o; }
static const MethodInfo *rf_method(Il2CppClass *k, const char *name, int n) {
    (void)k, (void)n;
    for (int i = 0; i < 4; i++) if (!strcmp(rf_methods[i].name, name)) return (const void *)&rf_methods[i];
    abort();
}
static Il2CppObject *rf_invoke(const MethodInfo *m, void *o, void **args, Il2CppObject **e) {
    static _Alignas(16) char effect[0x40], name[2][0x40];
    static struct { char head[0x18]; uint64_t n; void *at[2]; } parts;
    (void)e;
    if (strcmp(*(const char *const *)((const char *)m + 8), "GetComponentInChildren")) { const bool arrow = ((struct rf_thing *)o)->mirror; ME_I(name[arrow], 0x10) = arrow ? 9 : 4; memcpy(name[arrow] + 0x14, arrow ? u"NoteArrow" : u"Cube", arrow ? 18 : 8); return (void *)name[arrow]; }
    if (strcmp(args[0], "CutoutAnimateEffect")) return NULL;
    parts.n = 2, parts.at[0] = ((struct rf_thing *)o)->body, parts.at[1] = ((struct rf_thing *)o)->arrow;
    *(void **)(effect + DS_CUTOUTS) = &parts;
    return (void *)effect;
}
static void rf_bind(void *self, void *of, const void *method) { (void)self, (void)of, (void)method; }
static void rf_update(void *self, const void *method) { (void)self, (void)method; rf_updates++; }
static float rf_seen(const struct rf_thing *o) { return ME_F(o, DS_CUTOUT); }
static unsigned grad_mask;
static float grad_red[QUEST_GRADIENTS];
static void check_gradient(int id, const float *v) {
    assert(!(grad_mask & (1u << id)));
    grad_mask |= 1u << id; grad_red[id] = v[0];
}
static void quest_controller_test(void) {
    const float a[4] = {0,0,0,1}, b[4] = {1,1,1,1}; float result[4];
    quest_grad_reset();
    for (int i=0; i<QUEST_GRADIENTS; i++) {
        quest_grad_add(i, a,b, 5,5.5f,2,120,QT_EaseLinear,result);
        assert(result[0] == .5f && quest_grad_active(i));
    }
    quest_grad_add(1,b,a,5,5.5f,2,60,QT_EaseLinear,result);
    assert(result[0] == .75f);
    quest_grad_cancel(0); quest_grad_cancel(31);
    grad_mask = 0; quest_grad_update(6,check_gradient);
    assert(grad_mask == 0x7ffffffe && grad_red[1] == .5f && grad_red[2] == 1 && quest_grad_active(2));
    grad_mask = 0; quest_grad_update(6.5f,check_gradient);
    assert(grad_mask == 0x7ffffffe && !quest_grad_active(2) && grad_red[1] == .25f);
    grad_mask = 0; quest_grad_update(8,check_gradient);
    assert(grad_mask == 2 && !quest_grad_active(1));
    quest_grad_add(2,a,b,5,8,2,120,QT_EaseLinear,result);
    assert(!quest_grad_active(2) && result[0] == 1);
    quest_grad_add(3,a,b,5,5,0,120,QT_EaseLinear,result);
    assert(!quest_grad_active(3) && result[0] == 1);
    quest_grad_add(4,a,b,5,5,2,120,QT_EaseLinear,result);
    quest_grad_reset(); grad_mask = 0; quest_grad_update(6,check_gradient);
    assert(!grad_mask && !quest_grad_active(4));
    g_nx_chroma = true; ev_free_file();
    const char *end = ev_parse_array("[{\"_customData\":{\"_lightGradient\":{\"_duration\":2,\"_startColor\":[1,0,0],\"_endColor\":[0,1,0]},\"_color\":[0,0,1]}},"
        "{\"_customData\":{\"_lightGradient\":{\"_duration\":2,\"_startColor\":[1,0,0],\"_endColor\":[0,1,0]}}}]", true);
    assert(end && !*end && g_evf.n == 2 && !g_evf.items[0].g.on && g_evf.items[0].col[2] == 1);
    assert(g_evf.items[1].g.on && g_evf.items[1].col[0] == 1);
    ev_free_file();
}
static void quest_legacy_test(void) {
    ev_free_file();
    g_nx_chroma = true;
    const char *end = ev_parse_array("[{\"_time\":0,\"_type\":1,\"_value\":1},"
        "{\"_time\":1,\"_type\":1,\"_value\":1},{\"_time\":1,\"_type\":1,\"_value\":2000000003},"
        "{\"_time\":1,\"_type\":1,\"_value\":2000066051},{\"_time\":2,\"_type\":2,\"_value\":1},"
        "{\"_time\":3,\"_type\":1,\"_value\":1,\"_customData\":{\"_color\":[1,0,0]}},"
        "{\"_time\":4,\"_type\":1,\"_value\":2}]", true);
    assert(end && !*end && g_evf.markers == 2 && g_evf.n == 7);
    ev_legacy(); ev_legacy();
    assert(g_evf.coloured == 3 && !g_evf.items[0].has && !g_evf.items[4].has);
    assert(g_evf.items[5].col[0] == 1 && !g_evf.items[5].col[2]);
    for (int i = 0; i < 3; i++) assert(g_evf.items[1].col[i] == (i+1)/255.f && g_evf.items[6].col[i] == (i+1)/255.f);
    ev_free_file();
    end = ev_parse_array("[{\"et\":2,\"i\":2000000000},{\"et\":2,\"i\":1},{\"et\":1,\"i\":1},{\"et\":64,\"i\":2147483648}]", false);
    assert(end && !*end && g_evf.markers == 1);
    g_nx_chroma = false; ev_legacy(); assert(!g_evf.coloured);
    g_nx_chroma = true; ev_legacy();
    assert(g_evf.coloured == 1 && g_evf.items[1].own_col && g_evf.items[1].col[3] == 1 && !g_evf.items[2].has);
    ev_free_file();
}
static void quest_chroma_ids_test(void) {
    g_nx_chroma = true;
    const char *end = ev_parse_array("["
        "{\"_customData\":{\"_propID\":{\"z\":9,\"a\":2,\"x\":9,\"skip\":null}}},"
        "{\"_customData\":{\"_propID\":[9,2,9]}},"
        "{\"_customData\":{\"_propID\":9}},"
        "{\"_customData\":{\"_propID\":{\"a\":3},\"_lightID\":7}},"
        "{\"_customData\":{\"_lightID\":7,\"_propID\":{\"a\":3}}},"
        "{\"_customData\":{\"_lightID\":{\"a\":7}}}]", true);
    assert(end && !*end && g_evf.n == 6);
    const uint16_t expected[] = {9, 2, 9};
    for (int i = 0; i < 5; ++i) {
        struct ev_item e = g_evf.items[i];
        assert(e.has && e.prop == (i < 3) && e.id_count == (i < 2 ? 3 : 1));
        if (i < 3) assert(!memcmp(g_ev_ids + e.id_first, expected, e.id_count * sizeof(uint16_t)));
        else assert(g_ev_ids[e.id_first] == 7);
    }
    assert(!g_evf.items[5].has && !ev_parse_item("{\"_customData\":{\"_propID\":{\"a\":", true));
    ev_free_file(); g_ev_nids = 0; g_nx_chroma = false;
}

static void quest_tracks_test(void) {
    g_nx_chroma = true;
    uint32_t anim = 0; float v[4];
    assert(an_parse("{\"color\":[[2,0,0,0,0],[0,0,2,1,0.5,\"lerpHSV\"],[2,0,0,1,1,\"splineCatmullRom\"]],"
                    "\"dissolve\":[[0,0],[1,1,\"splineCatmullRom\"]],\"scale\":[[0,0,0,0],[1,1,1,1,\"splineCatmullRom\"]]}", false, &anim));
    assert(an_eval(anim, AN_COLOR, .25f, false, v) && v[0] == 0 && v[1] == 2 && v[2] == 0 && v[3] == .5f);
    assert(an_eval(anim, AN_COLOR, .625f, false, v) && v[0] == .5f && v[1] == 0 && v[2] == 1.5f && v[3] == 1);
    assert(an_eval(anim, AN_DISSOLVE, .25f, false, v) && v[0] == .25f);
    assert(an_eval(anim, AN_SCALE, .25f, false, v) && v[0] == .203125f);
    g_an_npts = g_an_nobjs = g_an_splines = 0; g_nx_chroma = false;
}

static void quest_mapping_test(void) {
    int layer = 1, height = 4;
    quest_wall_v2(999, &layer, &height);
    assert(layer == 1 && height == 4);
    for (int type = 1000; type <= 4005000; ++type) {
        quest_wall_v2(type, &layer, &height);
        int start = type >= 4001 ? (type - 4001) % 1000 : 0;
        int units = type >= 4001 ? (type - 4001) / 1000 : type - 1000;
        assert(layer == 1334 + start * 20 / 3 && height == 1000 + 5 * units);
    }
    quest_wall_v2(4005001, &layer, &height);
    assert(layer == 7994 && height == 21000);
    assert(quest_line_x(-1000, 4, .6f) == quest_line_x(1000, 4, .6f));
    assert(__builtin_fabsf(quest_line_x(2500, 4, .6f)) < 1e-6f && quest_line_x(2, 4, .6f) == .3f);
    assert(quest_layer_y(2, 1, 2, 17) == 17 && __builtin_fabsf(quest_layer_y(1500, 1, 2, 17) - .5f) < 1e-6f);
    assert(quest_wall_width(-1500, .6f) == -.3f && quest_precise_height(-1500, .6f) == .3f);
    int32_t kind = 5;
    float angle = 15;
    assert(!quest_cut(1361, &kind, &angle) && kind == 5 && angle == 15);
    assert(quest_cut(1090, &kind, &angle) && kind == 1 && angle == -75);
    assert(quest_cut(2360, &kind, &angle) && kind == 8 && angle == -435);
}

// Light events through the real hook, with a light effect and a tween made of plain memory.
static _Alignas(16) char lse[0x100], lse_tween[0x80];
static int light_sets, light_forces;
static float light_shown[4], game_alpha[2];
static Il2CppClass *light_class(void *o) { return o == lse ? (void *)"LightSwitchEventEffect" : (void *)"ColorTween"; }
static const MethodInfo *light_method(Il2CppClass *k, const char *name, int n) {
    (void)k;
    if (!strcmp(name, "SetColor") && n == 1) return (void *)&light_sets;
    return !strcmp(name, "ForceOnUpdate") && !n ? (void *)&light_forces : NULL;
}
static Il2CppObject *light_invoke(const MethodInfo *m, void *o, void **args, Il2CppObject **e) {
    (void)e;
    if ((void *)m == &light_sets) { assert(o == lse); light_sets++; memcpy(light_shown, args[0], 16); }
    else { assert((void *)m == &light_forces && o == lse_tween); light_forces++; memcpy(light_shown, lse_tween + TW_TO, 16); }
    return NULL;
}
static void game_light(void *self, void *ev, void *mi) {  // What the game does: its own colours, and the brightness of the event.
    (void)ev, (void)mi;
    const float from[4] = {.1f, .2f, .3f, game_alpha[0]}, to[4] = {.1f, .2f, .3f, game_alpha[1]};
    memcpy(lse_tween + TW_FROM, from, 16), memcpy(lse_tween + TW_TO, to, 16);
    memcpy((char *)self + CH_LSE_ALT_FROM, from, 16), memcpy((char *)self + CH_LSE_ALT_TO, to, 16);
}
static void quest_light_event_test(void) {
    enum { GRADIENT, PLAIN, COLOUR, SINGLE, WHITE, EVENTS };
    static _Alignas(16) char event[EVENTS][0x60];
    static struct ev_entry table[32];
    static struct ev_col cols[EVENTS];
    p_object_get_class = light_class, p_class_get_method_from_name = light_method, p_runtime_invoke = light_invoke, o_ChLight = game_light;
    *(void **)(lse + CH_LSE_TWEEN) = lse_tween;
    g_ev_orig = (struct ev_tab){ table, 32, 0 };
    const bool muted = g_muted; const float bpm = g_tk.bpm, time = g_song_time;
    g_muted = false; g_tk.bpm = 60; g_nbpm = 0;
    for (int i = 0; i < EVENTS; i++) {
        ME_I(event[i], BEV_TYPE) = 1; ME_I(event[i], BEV_VALUE) = i == WHITE ? 9 : 1; ME_F(event[i], BDI_TIME) = 0;
        cols[i] = (struct ev_col){ .type = 1, .value = i == WHITE ? 9 : 1, .own_col = true, .col = {0, 0, 1, 1} };
        if (i != PLAIN) assert(ev_put(&g_ev_orig, event[i], &cols[i]));
    }
    cols[GRADIENT].g = (struct ev_grad){ {0,0,0,1}, {1,0,0,.5f}, 4, QT_EaseLinear, 1 };
    memset(cols[GRADIENT].col, 0, 16); cols[GRADIENT].col[3] = 1;
    cols[SINGLE].id_count = 1;
#define SEND(e, a, b) (game_alpha[0] = a, game_alpha[1] = b, hk_ChLight(lse, event[e], NULL))
#define AT_SECOND(t) (g_song_time = t, ch_grad_frame())
    ch_light_reset();
    AT_SECOND(0); SEND(GRADIENT, 1, .2f);
    assert(ch_grad_find(lse) == 0 && light_sets == 1 && !light_shown[0]);
    AT_SECOND(2);  // Both ends of a fade keep their own brightness, and the tween is not thrown back to its start.
    assert(light_forces == 1 && light_sets == 1);
    assert(ME_F(lse_tween, TW_FROM) == .5f && ME_F(lse_tween, TW_FROM + 12) == .75f && ME_F(lse_tween, TW_TO) == .5f && ME_F(lse_tween, TW_TO + 12) == .2f * .75f);
    assert(ME_F(lse, CH_LSE_ALT_FROM + 12) == .75f && ME_F(lse, CH_LSE_ALT_TO + 12) == .2f * .75f);
    SEND(PLAIN, 0, 0);  // Off: dark at once, but the gradient goes on.
    assert(ch_grad_find(lse) == 0 && light_shown[0] == .5f && !light_shown[3]);
    AT_SECOND(3);
    assert(light_shown[0] == .75f && !light_shown[3]);
    SEND(PLAIN, 1, 1);
    assert(light_shown[0] == .75f && light_shown[3] == .625f);
    AT_SECOND(4); assert(light_shown[0] == 1 && light_shown[3] == .5f);
    AT_SECOND(5); assert(ch_grad_find(lse) < 0);  // Over: the next plain event has the game's colour.
    int sets = light_sets; SEND(PLAIN, 1, 1); assert(light_sets == sets && ME_F(lse_tween, TW_FROM) == .1f);
    AT_SECOND(0); SEND(GRADIENT, 1, 1); SEND(COLOUR, 1, 1);
    assert(ch_grad_find(lse) < 0 && light_shown[2] == 1);
    SEND(GRADIENT, 1, 1); SEND(SINGLE, 1, 1);  // A colour for single lights ends it as well.
    assert(ch_grad_find(lse) < 0 && !quest_grad_active(0));
    sets = light_sets; SEND(WHITE, 1, 1);  // White stays white.
    assert(light_sets == sets && ME_F(lse_tween, TW_FROM) == .1f);
    SEND(GRADIENT, 1, 1); ch_light_reset();  // The level starts again at the same song time: the old light is gone.
    int forces = light_forces; AT_SECOND(0);
    assert(ch_grad_find(lse) < 0 && light_forces == forces && !quest_grad_active(0));
#undef SEND
#undef AT_SECOND
    p_object_get_class = NULL, p_class_get_method_from_name = NULL, p_runtime_invoke = NULL, o_ChLight = NULL;
    memset(&g_ev_orig, 0, sizeof(g_ev_orig));
    g_muted = muted; g_tk.bpm = bpm; g_song_time = time;
}

// ---- A small game of plain memory for quest_more.c and the tracks: every object says its class, and methods are found by name ----
struct thing { const char *cls; char raw[0x200]; bool on; struct thing *parent, *transform; float pos[3], rot[4], scale[3]; };
#define RAW(t) ((void *)(t))
// The engine reads fields at offsets from the object, so an object is the raw memory and the rest is looked up.
static struct thing things[400];
static int nthings;
static _Alignas(16) char boxes[64][0x20];
static struct { void *code; const char *name; } more_methods[64];
static float parent_was;  // How far away an object was when something was hung under it.
static int nboxes, wrong_cut, fog_calls, colour_calls;
static float fog_transition, colour_seen[4];
static void *fog_given;
static struct thing *thing_of(const void *raw) { for (int i = 0; i < nthings; i++) if (things[i].raw == (const char *)raw) return &things[i]; return NULL; }
static void *new_thing(const char *cls) {
    assert(nthings < 400);
    struct thing *t = &things[nthings++];
    memset(t, 0, sizeof *t);
    t->cls = cls, t->on = true, t->rot[3] = 1, t->scale[0] = t->scale[1] = t->scale[2] = 1;
    return t->raw;
}
static void *box(const void *v, size_t n) { char *b = boxes[nboxes++ % 64]; memset(b, 0, 0x20); return memcpy(b + 0x10, v, n), b; }
static Il2CppClass *more_class(void *o) { struct thing *t = thing_of(o); return (void *)(t ? t->cls : "?"); }
static const MethodInfo *more_method(Il2CppClass *k, const char *name, int n) {
    (void)k, (void)n;
    for (int i = 0; i < 64; i++) {
        if (!more_methods[i].name) more_methods[i].name = strdup(name);
        if (!strcmp(more_methods[i].name, name)) return (void *)&more_methods[i];
    }
    abort();
}
static Il2CppClass *more_from_name(const Il2CppImage *i, const char *ns, const char *name) {
    static char names[40][60];
    (void)i, (void)ns;
    for (int k = 0; k < 40; k++) {
        if (!names[k][0]) strcpy(names[k], name);
        if (!strcmp(names[k], name)) return (void *)names[k];
    }
    abort();
}
static const Il2CppType *more_type(Il2CppClass *k) { return (void *)k; }
static Il2CppObject *more_type_object(const Il2CppType *t) { return (void *)t; }
static Il2CppObject *more_new(Il2CppClass *k) { return new_thing((void *)k); }
static uint32_t handles_made, handles_freed;
static uint32_t more_handle(Il2CppObject *o, bool pinned) { (void)pinned; assert(o); return ++handles_made; }
static void more_free(uint32_t h) { assert(h); handles_freed++; }
static Il2CppObject *more_invoke(const MethodInfo *m, void *o, void **args, Il2CppObject **e) {
    if ((void *)m == &light_sets || (void *)m == &light_forces) return NULL;  // The engine keeps the methods the light test gave it.
    const char *name = *(const char **)((char *)m + 8);
    struct thing *t = thing_of(o);
    (void)e;
    if (!strcmp(name, "get_isActiveAndEnabled")) return box(&t->on, 1);
    if (!strcmp(name, "get_saberType")) return box(&(int){ 1 }, 4);
    if (!strcmp(name, "get_bladeSpeedForLogic")) return box(&(float){ 7 }, 4);
    if (!strcmp(name, "GetBasicCutInfo")) {
        assert(!o && *(int *)args[1] == 0 && *(int *)args[2] == 1 && *(int *)args[3] == 1 && *(float *)args[4] == 7 && ((float *)args[5])[1] == -1 && *(float *)args[6] == 60);
        for (int i = 0; i < 3; i++) *(bool *)args[7 + i] = !(wrong_cut & (1 << i));
        return NULL;
    }
    if (!strcmp(name, "FindObjectsOfTypeAll")) {
        static _Alignas(16) struct { char head[0x18]; uint64_t n; void *at[400]; } all;
        all.n = 0;
        for (int i = 0; i < nthings; i++) if (!strcmp(things[i].cls, args[0])) all.at[all.n++] = things[i].raw;
        return (void *)&all;
    }
    if (!strcmp(name, ".ctor")) return NULL;
    if (!strcmp(name, "get_transform")) { if (!t->transform) t->transform = thing_of(new_thing("Transform")); return (void *)t->transform->raw; }
    if (!strcmp(name, "get_parent")) return t->parent ? (void *)t->parent->raw : NULL;
    if (!strcmp(name, "get_localRotation")) return box(t->rot, 16);
    if (!strcmp(name, "SetParent")) return t->parent = thing_of(args[0]), parent_was = t->parent ? t->parent->pos[2] : 0, NULL;
    if (!strcmp(name, "get_leftHandVRController")) return *(void **)(t->raw + 0x20);
    if (!strcmp(name, "get_rightHandVRController")) return *(void **)(t->raw + 0x28);
    if (!strcmp(name, "Internal_CloneSingle")) { void *c = new_thing("BloomFogEnvironmentParams"); return memcpy(c, args[0], 0x100), c; }
    if (!strcmp(name, "set_transitionFogParams")) return fog_given = args[0], NULL;
    if (!strcmp(name, "set_transition")) return fog_transition = ME_F(o, EN_BLOOM_TRANSITION) = *(float *)args[0], fog_calls++, NULL;
    if (!strcmp(name, "SetColor")) return NULL;
    if (!strcmp(name, "set_color")) return memcpy(colour_seen, args[0], 16), colour_calls++, NULL;
    if (!strcmp(name, "get_name")) return NULL;
    if (!strcmp(name, "get_localPosition")) return box(t->pos, 12);
    if (!strcmp(name, "get_rotation")) return box(t->rot, 16);
    if (!strcmp(name, "ColorWasSet")) return memcpy(o, args[0], 16), t->on = true, NULL;  // What a light shows is its first four numbers.
    if (!strcmp(name, "get_isRegistered")) return box(&(bool){ true }, 1);
    if (!strcmp(name, "GetNormalColor") || !strcmp(name, "GetHighlightColor")) {
        const bool second = *(int *)args[0] >= 5, boost = *(bool *)args[1];
        return box((float[]){ second ? 0 : 1, boost ? 1 : 0, second ? 1 : 0, name[3] == 'N' ? .5f : 1 }, 16);
    }
    if (!strcmp(name, "get_playerHeight")) return box(&(float){ 1.7f }, 4);
    if (!strcmp(name, "get_leftHanded")) return box(&(bool){ true }, 1);
    if (!strcmp(name, "get_position")) return box(t->pos, 12);
    if (!strcmp(name, "get_localScale")) return box(t->scale, 12);
    if (!strcmp(name, "set_canBeCut")) return *(bool *)((char *)o + BOX_CAN_BE_CUT) = *(bool *)args[0], NULL;
    if (!strcmp(name, "GetComponentsInChildren")) {  // Every object stands alone here: its "children" are those that say it is their parent.
        static _Alignas(16) struct { char head[0x18]; uint64_t n; void *at[400]; } of;
        of.n = 0;
        for (int i = 0; i < nthings; i++) if (things[i].parent == t && (!strcmp(args[0], "MonoBehaviour") || !strcmp(things[i].cls, args[0]))) of.at[of.n++] = things[i].raw;
        return (void *)&of;
    }
    if (!strcmp(name, "get_Container")) return *(void **)(t->raw + 0x20);
    if (!strcmp(name, "Inject")) {
        struct thing *script = thing_of(args[0]);
        assert(!strcmp(t->cls, "DiContainer") && script);
        if (!strcmp(script->cls, "Unknown")) return *e = new_thing("ZenjectException"), NULL;
        return *(void **)(script->raw + CH_LMB_MANAGER) = o, NULL;
    }
    if (!strcmp(name, "set_enabled")) return t->on = *(bool *)args[0], NULL;
    fprintf(stderr, "no stand-in for %s\n", name), abort();
}
static an_v3 more_get_pos(void *o, const MethodInfo *m) { (void)m; const float *p = thing_of(o)->pos; return (an_v3){ p[0], p[1], p[2] }; }
static int placed;  // How often a position was written.
static void more_set_pos(void *o, an_v3 v, const MethodInfo *m) { (void)m; placed++; memcpy(thing_of(o)->pos, &v, 12); }
static void more_set_rot(void *o, an_q v, const MethodInfo *m) { (void)m; memcpy(thing_of(o)->rot, &v, 16); }
static void more_set_scale(void *o, an_v3 v, const MethodInfo *m) { (void)m; memcpy(thing_of(o)->scale, &v, 12); }
static void *more_get_tr(void *o, const MethodInfo *m) { (void)m; return more_invoke(more_method(NULL, "get_transform", 0), o, NULL, NULL); }
static void events(const char *text, bool v2) {  // The custom events of a map, as the parser reads them.
    g_tk.n = g_tk.nev = 0; g_tk.bpm = 60; g_nbpm = 0;
    assert(tk_parse_events(text, v2) && tk_states());
    tk_reset();
}
static void at(float second) { g_song_time = second; tk_advance(); }
static bool near(float a, float b) { return fabsf(a - b) < 1e-4f; }

static void point(const char *text, int prop, float t, const float *want, int n) {  // Of `scale` and the like, as AnimateTrack would read it.
    char all[600];
    uint32_t anim;
    float v[4];
    static const char *const names[AN_NAMED] = { [AN_SCALE] = "scale", [AN_LROT] = "localRotation", [AN_COLOR] = "color", [AN_DISSOLVE] = "dissolve" };
    snprintf(all, sizeof all, "{\"%s\":%s}", names[prop], text);
    assert(an_parse(all, false, &anim) && anim && an_eval(anim, prop, t, prop == AN_LROT, v));
    for (int i = 0; i < n; i++) if (!near(v[i], want[i])) printf("%s: %f instead of %f\n", text, v[i], want[i]), fflush(stdout), abort();
}
#define POINT(text, prop, t, ...) point(text, prop, t, (const float[]){ __VA_ARGS__ }, sizeof((const float[]){ __VA_ARGS__ }) / sizeof(float))
static float pv_now(const char *name) { float v[4]; const uint32_t id = pv_source(name, (int)strlen(name)); assert(id); return pv_values((int)id - 1, v), v[0]; }
static void test_base_values(void) {
    char *setup = new_thing("GameplayCoreSceneSetupData"), *settings = new_thing("PlayerSpecificSettings"), *scheme = new_thing("ColorScheme");
    *(void **)(setup + GCS_PLAYER_SETTINGS) = settings, *(void **)(setup + GCS_COLOR_SCHEME) = scheme;
    for (int i = 0; i < 4; i++) ME_F(scheme, CS_A + 4 * i) = .1f * (float)(i + 1), ME_F(scheme, CS_B + 4 * i) = .9f;
    pv_reset(), base_level(setup);
    assert(near(g_pv_base[PV_HEIGHT][0], 1.7f) && g_pv_base[PV_NOTE0][0] == .9f && near(g_pv_base[PV_SABER_A][1], .2f));  // Left-handed.
    // Modifiers of plain numbers are worked out once: ((1, 2, 3) + 1 1 1) * (2, 2, 2 * 5).
    const uint32_t nodes = g_pv_nnode;
    POINT("[[1,2,3,[1,1,1,\"opAdd\"],[2,2,2,[1,1,5,\"opMul\"],\"opMul\"],0.5]]", AN_SCALE, 0, 4, 6, 40);
    POINT("[[0,0,0,0],[8,8,8,[2,4,8,\"opDiv\"],[1,0,0,\"opSub\"],1]]", AN_SCALE, .5f, 1.5f, 1, .5f);
    assert(g_pv_nnode == nodes && !g_pv_used);
    POINT("[\"baseNote0Color\"]", AN_COLOR, 0, .9f, .9f, .9f, .9f);
    POINT("[[\"baseSaberAColor\",[2,2,2,1,\"opMul\"],0]]", AN_COLOR, 0, .2f, .4f, .6f, .4f);

    char *pt = new_thing("PlayerTransforms"), *head = new_thing("Transform"), *provider = new_thing("Provider"), *score = new_thing("ScoreController"), *counter = new_thing("ScoreMultiplierCounter"), *combo = new_thing("ComboController");
    *(void **)(provider + MV_PLAYER) = pt, *(void **)(pt + NX_PT_HEAD) = head, g_mv.real = provider, ME_F(provider, MV_NJS) = 18;
    *(void **)(score + SC_MULTIPLIER) = counter, ME_I(counter, SMC_MULTIPLIER) = 8, ME_I(combo, CC_COMBO) = 40;
    thing_of(head)->pos[1] = 1.5f, thing_of(head)->pos[2] = 3;
    const float turned[3] = { 20, -70, 35 };
    nx_quat_euler(turned, thing_of(head)->rot);
    float back[3];
    pv_angles(thing_of(head)->rot, back);
    for (int i = 0; i < 3; i++) assert(fabsf(back[i] - turned[i]) < 1e-3f);
    const char *mixed = "[[\"baseHeadPosition.yz\",7,[\"baseCombo\",\"baseMultiplier\",\"baseNoteJumpMovementSpeed\",\"opAdd\"],0]]";
    uint32_t anim;
    float v[4];
    assert(pv_source("baseHeadPosition.y.s2", 21) && pv_source("baseHeadRotation.s1", 19) && pv_source("baseCombo.s0_5", 14) && !pv_source("baseNothing", 11));
    an_parse("{\"scale\":[\"baseHeadPosition\"],\"localRotation\":[\"baseHeadRotation\"]}", false, &anim);
    assert(pv_source("baseMultiplier", 14) && pv_source("baseNoteJumpMovementSpeed", 25));
    fake_clock = 1000000, base_frame();
    POINT(mixed, AN_SCALE, 0, 1.5f + 40, 3 + 8, 7 + 18);
    thing_of(head)->pos[1] = 2.5f, base_frame();  // Followed while the song plays.
    assert(an_eval(anim, AN_SCALE, 0, false, v) && v[1] == 2.5f && v[2] == 3 && an_eval(anim, AN_LROT, 0, true, v) && near(v[1], thing_of(head)->rot[1]) && near(v[3], thing_of(head)->rot[3]));
    // Smoothed ones begin at zero and take speed * seconds of what is missing.
    const float first = pv_now("baseHeadPosition.y.s2");
    fake_clock += 250000, base_frame();
    assert(near(pv_now("baseHeadPosition.y.s2"), first + (2.5f - first) * .5f) && near(pv_now("baseCombo.s0_5"), 5));
    fake_clock += 2000000, base_frame();
    assert(near(pv_now("baseHeadPosition.y.s2"), 2.5f) && fabsf(pv_now("baseHeadRotation.s1") - 20) < 1e-3f);
    more_reset(), assert(handles_made == handles_freed);
    g_mv.real = NULL, pv_reset(), fake_clock = 0;
}

// Copies of scenery: the scripts of a copy get what the game gives its own, or they stay off.
static void test_copies(void) {
    assert(!en_container());
    new_thing("GameplayCoreInstaller");  // One whose scene has not begun.
    char *installer = new_thing("GameplayCoreInstaller"), *container = new_thing("DiContainer"), *copy = new_thing("Transform"), *script[4];
    *(void **)(installer + 0x20) = container;
    assert(en_container() == container);
    static const char *const kinds[4] = { "GraphicSettingsConditionalActivator", "Unknown", "LightPairRotationEventEffect", "LightRotationEventEffect" };
    for (int i = 0; i < 4; i++) script[i] = new_thing(kinds[i]), thing_of(script[i])->parent = thing_of(copy), thing_of(script[i])->on = i < 2;
    assert(en_inject(container, more_method(NULL, "Inject", 1), copy) == 1);
    for (int i = 0; i < 4; i++) assert((*(void **)(script[i] + CH_LMB_MANAGER) == container) == (i != 1));
    assert(thing_of(script[0])->on && !thing_of(script[1])->on && thing_of(script[2])->on && !thing_of(script[3])->on);
}
// The ids of a group's lights stay with their lights when the map hides, copies or numbers some.
static void test_light_ids(void) {
    char *list = new_thing("List"), *items = new_thing("Array"), *light[8];
    void **at = (void **)(items + 0x20);
    for (int i = 0; i < 8; i++) light[i] = new_thing("Light");
    static const int16_t places[] = { 2, 1, -1, 3 };  // The ids 1 to 4. The light at place 0 has none.
    static const struct lid_row row = { "Test", 2, 4, places };
    snprintf(g_lid.level, sizeof g_lid.level, "%s", g_cur_level), memset(g_lid.row, 0, sizeof g_lid.row), g_lid.row[2] = &row;
    lid_order_reset();
    *(void **)(list + 0x10) = items, ME_I(list, 0x18) = 4, ME_I(list, 0x1C) = 1;
    for (int i = 0; i < 4; i++) at[i] = light[i];
#define LIGHT(id) (lid_index(o, id) < 0 ? NULL : (char *)o->light[lid_index(o, id)])
    const struct lid_order *o = lid_sync(2, list);
    assert(LIGHT(1) == light[2] && LIGHT(2) == light[1] && !LIGHT(3) && LIGHT(4) == light[3] && !LIGHT(5) && !LIGHT(0));
    // The game forgets the hidden light 1, and two copied ones have registered.
    at[1] = light[2], at[2] = light[3], at[3] = light[4], at[4] = light[5], ME_I(list, 0x18) = 5, ME_I(list, 0x1C) = 7;
    assert(lid_sync(2, list) == o && LIGHT(1) == light[2] && LIGHT(4) == light[3] && LIGHT(5) == light[4] && LIGHT(6) == light[5] && !LIGHT(7));
    assert(o->at[1] == 2 && o->at[4] == 5);
    // The map numbers one more: 5 is taken, 6 too. A light of the group loses its old id for the new one.
    g_lid_over[g_nlid_over++] = (struct lid_over){ 2, 5, light[6] }, g_lid_over[g_nlid_over++] = (struct lid_over){ 3, 1, light[7] };
    g_lid_over[g_nlid_over++] = (struct lid_over){ 2, 2000, light[2] };
    lid_sync(2, list);
    assert(LIGHT(5) == light[4] && LIGHT(7) == light[6] && !LIGHT(1) && LIGHT(2000) == light[2] && lid_sync(3, NULL)->light[lid_index(lid_sync(3, NULL), 1)] == light[7]);
    lid_order_reset(), assert(!g_nlid_over && handles_made == handles_freed);
    // Without a table they are counted from 1.
    g_lid.row[2] = NULL, o = lid_sync(2, list);
    assert(LIGHT(1) == light[0] && LIGHT(2) == light[2] && LIGHT(5) == light[5] && !LIGHT(6));
#undef LIGHT
    lid_order_reset(), assert(handles_made == handles_freed);
}

// A light effect with four lights whose events name single ones.
static char *light_at[4];
static bool shows(int light, float r, float g, float b, float a) {
    const float *c = (const float *)light_at[light];
    if (near(c[0], r) && near(c[1], g) && near(c[2], b) && near(c[3], a)) return true;
    return printf("light %d shows %f %f %f %f\n", light, c[0], c[1], c[2], c[3]), fflush(stdout), false;
}
static void no_boost(void *self, void *ev, const MethodInfo *m) { (void)ev, (void)m; *(bool *)((char *)self + CH_LSE_BOOST) = true; }
static void test_single_lights(void) {
    char *effect = new_thing("LightSwitchEventEffect"), *manager = new_thing("LightWithIdManager"), *arr = new_thing("Array"), *list = new_thing("List"), *items = new_thing("Array");
    *(void **)(effect + CH_LSE_MANAGER) = manager, *(void **)(manager + CH_LWM_LIGHTS) = arr, ME_I(arr, 0x18) = 4, ((void **)(arr + 0x20))[2] = list;
    *(void **)(list + 0x10) = items, ME_I(list, 0x18) = 4, ME_I(effect, CH_LSE_LIGHTS_ID) = 2, ME_I(effect, CH_LSE_EVENT) = 3;
    for (int i = 0; i < 4; i++) ((void **)(items + 0x20))[i] = light_at[i] = new_thing("Light");
    snprintf(g_lid.level, sizeof g_lid.level, "%s", g_cur_level), memset(g_lid.row, 0, sizeof g_lid.row);  // No table for this environment: ids count from 1.
    // The file: parsed as a map's events are, then bound to the game's objects by hand.
    const bool chroma = g_nx_chroma;
    const uint32_t ids = g_ev_nids;
    g_nx_chroma = true, ev_free_file();
    assert(ev_parse_array("[{\"b\":0,\"et\":3,\"i\":1,\"customData\":{\"color\":[0,0,1,1]}},"
        "{\"b\":1,\"et\":3,\"i\":1,\"customData\":{\"lightID\":[1,2],\"color\":[0,1,0]}},"
        "{\"b\":3,\"et\":3,\"i\":4,\"customData\":{\"lightID\":2,\"color\":[1,1,1,0.5]}},"
        "{\"b\":4,\"et\":3,\"i\":0,\"customData\":{\"lightID\":[3],\"easing\":\"easeInQuad\"}},"
        "{\"b\":6,\"et\":3,\"i\":8},"
        "{\"b\":7,\"et\":3,\"i\":3,\"customData\":{\"lightID\":[4],\"color\":[1,0,0,1],\"easing\":\"easeLinear\",\"lerpType\":\"HSV\"}}]", false));
    assert(g_evf.n == 6 && g_evf.coloured == 5 && g_evf.items[3].eased && !g_evf.items[3].hsv && g_evf.items[5].hsv);
    static struct ev_entry table[32];
    static struct ev_col cols[6];
    char *ev[6];
    memset(table, 0, sizeof table), g_ev_orig = (struct ev_tab){ table, 32, 0 };
    for (int i = 0; i < 6; i++) {
        const struct ev_item *f = &g_evf.items[i];
        ev[i] = new_thing("BasicBeatmapEventData");
        ME_I(ev[i], BEV_TYPE) = 3, ME_I(ev[i], BEV_VALUE) = f->value, ME_F(ev[i], BEV_FLOAT) = 1, ME_F(ev[i], BDI_TIME) = f->beat;
        if (i) *(void **)(ev[i - 1] + BEV_NEXT) = ev[i];
        cols[i] = (struct ev_col){ .type = 3, .value = f->value, .time = f->beat, .own_col = f->own_col, .id_first = f->id_first, .id_count = f->id_count, .ease = f->ease, .eased = f->eased, .hsv = f->hsv };
        memcpy(cols[i].col, f->col, 16);
        if (f->has) assert(ev_put(&g_ev_orig, ev[i], &cols[i]));
    }
    g_ev_single = g_ev_waits = 1 << 3;
    ch_light_reset();
    g_song_time = 0, hk_ChLight(effect, ev[0], NULL);  // All lights. The next event of the lights 3 and 4 is the transition for the group at 6; its colour is the game's.
    assert(shows(0, 0, 0, 1, .5f) && shows(3, 0, 0, 1, .5f) && *(bool *)(manager + CH_LWM_CHANGED));
    g_song_time = 1, hk_ChLight(effect, ev[1], NULL);  // Light 1 stays on until 6 as well, light 2 goes white until 3.
    assert(shows(0, 0, 1, 0, .5f) && shows(1, 0, 1, 0, .5f));
    g_song_time = 2, lt_frame();
    assert(shows(1, .5f, 1, .5f, .375f) && shows(0, 0, .8f, .2f, .5f));
    g_song_time = 3, lt_frame(), hk_ChLight(effect, ev[2], NULL);
    assert(shows(1, 1, 1, 1, .25f));
    g_song_time = 4, hk_ChLight(effect, ev[3], NULL);  // Off, and from there to the next colour, slow at first. The map's colour is no longer in force.
    assert(shows(2, 0, 0, 1, 0));
    g_song_time = 5, lt_frame();
    assert(shows(2, 0, 0, 1, .125f) && shows(0, 0, .2f, .8f, .5f));
    o_LightBoost = no_boost, hk_LightBoost(effect, NULL, NULL);  // The boost colours change what every light is on its way to.
    assert(shows(2, 0, 1, 1, .125f));
    *(bool *)(effect + CH_LSE_BOOST) = false;
    g_song_time = 6, hk_ChLight(effect, ev[4], NULL);
    for (int i = 0; i < 4; i++) assert(shows(i, 0, 0, 1, .5f));
    ME_F(effect, CH_LSE_OFF_INTENSITY) = .1f;
    g_song_time = 7, hk_ChLight(effect, ev[5], NULL);
    assert(shows(3, 1, 0, 0, 1) && shows(0, 0, 0, 1, .5f));
    g_song_time = 7.75f, lt_frame(), assert(shows(3, 1, 0, 0, .55f));
    g_song_time = 9, lt_frame(), assert(shows(3, 1, 0, 0, .1f));
    ch_light_reset(), lid_order_reset(), assert(handles_made == handles_freed);
    // A group the game fades itself gets only the end of the fade.
    g_ev_single = 0;
    char *tween = new_thing("ColorTween");
    *(void **)(effect + CH_LSE_TWEEN) = tween, o_ChLight = game_light, game_alpha[0] = game_alpha[1] = .5f;
    *(void **)(ev[0] + BEV_NEXT) = ev[2];
    hk_ChLight(effect, ev[0], NULL);
    assert(ME_F(tween, TW_FROM + 8) == 1 && !ME_F(tween, TW_FROM) && ME_F(tween, TW_TO) == 1 && near(ME_F(tween, TW_TO + 12), .25f) && near(ME_F(effect, CH_LSE_ALT_TO), 1));
    g_ev_waits = 0, o_ChLight = NULL, o_LightBoost = NULL, g_nx_chroma = chroma, g_ev_nids = ids;
    memset(&g_ev_orig, 0, sizeof g_ev_orig), ev_free_file();
}
static void test_removal(void) {
    const bool chroma = g_nx_chroma;
    g_nx_chroma = true, g_en.n = 0;
    assert(en_parse("[{\"_id\":\"Floor\",\"_lookupMethod\":\"Contains\",\"_active\":false}]", true) && en_parse_removal("[\"TrackLaneRing\", 5, \"Spectro\"]") && g_en.n == 3);
    en_only_removal(), assert(g_en.n == 2);
    const struct en_entry *ring = &g_en.e[0], *other = &g_en.e[1];
    assert(en_match(ring, "GameCore.[12]SmallTrackLaneRing(Clone)") && !en_match(ring, "GameCore.[12]BigTrackLaneRing(Clone)") && !en_match(ring, "GameCore.[12]SmallTrackLaneRing(Clone).[0]Ring"));
    assert(en_match(other, "BigMirrorEnvironment.[0]Environment.[4]Spectrograms") && !en_match(other, "GameCore.[4]Spectrograms") && !en_match(other, "BigMirrorEnvironment.[0]Spectrograms.[1]Bar"));
    g_nx_chroma = chroma, g_en.n = 0;
}

static void test_track_events(void) {
    float v[4];
    events("[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"a\",\"duration\":\"2\",\"repeat\":2,\"offsetPosition\":[[0,0,0,0],[4,0,0,1]],\"time\":[[0.25,0]],\"interactable\":[[0,0]]}},"
           "{\"b\":10,\"t\":\"AnimateTrack\",\"d\":{\"track\":[\"a\"],\"offsetPosition\":null}},"
           "{\"b\":11,\"t\":\"AssignPathAnimation\",\"d\":{\"track\":\"a\",\"scale\":[[2,2,2,0]]}},{\"b\":12,\"t\":\"AssignPathAnimation\",\"d\":{\"track\":\"a\",\"scale\":null}}]", false);
    assert(g_tk.nev == 4 && g_tk.ev[0].dur == 2 && g_tk.ev[0].repeat == 2 && g_an_cuts);
    const struct tk_state *s = &g_tk.st[0];
    const float when[] = { 1, 2, 3, 5, 5.5f, 6, 9 }, want[] = { 2, 4, 2, 2, 3, 4, 4 };  // Three times two seconds, then the last value stays.
    for (int i = 0; i < 7; i++) at(when[i]), assert(tk_act(s, AN_POS, false, v) && near(v[0], want[i]));
    struct nx_entry e = { .track = { 1 } };
    float t;
    assert(an_time(&e, &t) && t == .25f && an_get(&e, AN_CUT, 0, false, v) && !v[0]);
    at(10), assert(!tk_act(s, AN_POS, false, v) && an_time(&e, &t));
    at(11), assert(an_path1(s, AN_SCALE, .5f, false, v) && v[0] == 2);
    at(12), assert(!an_path1(s, AN_SCALE, .5f, false, v));
    at(0), assert(tk_act(s, AN_POS, false, v));  // Started again.
    // Hundreds of tracks, and names of any length.
    static char many[200000];
    size_t n = (size_t)sprintf(many, "[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"%0100d\",\"scale\":[1,2,3]}}", 0);
    for (int i = 1; i < 700; i++) n += (size_t)sprintf(many + n, ",{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"%0100d\",\"dissolve\":[%d]}}", i, i);
    sprintf(many + n, "]");
    events(many, false), at(0);
    assert(g_tk.n == 700 && !g_tk.dropped && tk_act(&g_tk.st[699], AN_DISSOLVE, false, v) && v[0] == 699 && !tk_act(&g_tk.st[699], AN_SCALE, false, v));
}

static void test_parents(void) {
    float p[3], q[4], s[3];
    events("[{\"b\":0,\"t\":\"AssignTrackParent\",\"d\":{\"parentTrack\":\"p\",\"childrenTracks\":[\"c\"],\"worldPositionStays\":true,\"localPosition\":[1,0,0],\"scale\":[2,2,2]}},"
           "{\"b\":1,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"p\",\"localPosition\":[5,0,0],\"localRotation\":[0,90,0]}}]", false);
    at(0), tk_track_xf(1, p, q, s);
    assert(g_tk.st[0].parent == 2 || g_tk.st[1].parent == 1);
    int child = g_tk.st[0].parent ? 1 : 2, parent = 3 - child;
    assert(g_tk.st[child - 1].stays);
    tk_track_xf((uint16_t)parent, p, q, s), assert(p[0] == 1 && s[0] == 2);  // Metres in version 3.
    at(1), tk_track_xf((uint16_t)parent, p, q, s), assert(p[0] == 5 && near(q[1], sqrtf(.5f)) && s[0] == 2);  // In place of the first one.
    events("[{\"_time\":0,\"_type\":\"AssignTrackParent\",\"_data\":{\"_parentTrack\":\"p\",\"_childrenTracks\":[\"c\"],\"_position\":[1,0,0]}},"
           "{\"_time\":1,\"_type\":\"AnimateTrack\",\"_data\":{\"_track\":\"p\",\"_position\":[5,0,0]}}]", true);
    at(1), tk_track_xf(g_tk.st[0].self ? 1 : 2, p, q, s), assert(near(p[0], 3.6f));  // Lanes in version 2, and both together.
}

static void *cut_order[8], *cut_data[8];
static int ncuts;
static void game_cut_event(void *self, void *info, const void *mi) { (void)mi; cut_order[ncuts] = self, cut_data[ncuts++] = *(void **)info; assert(*(int *)((char *)info + 0x1c) == 77); }
static int game_cuts, game_debris, game_bangs;
static void game_handle_cut(void *self, void *saber, mv_vec3 point, an_q turn, mv_vec3 dir, bool allow, void *mi) {
    (void)self, (void)saber, (void)mi;
    assert(point.z == 3 && turn.w == 1 && dir.y == -1 && allow), game_cuts++;
}
static void game_make_debris(void *self, int kind, mv_vec3 point, mv_vec3 normal, float speed, mv_vec3 dir, mv_vec3 pos, an_q turn, mv_vec3 scale, int color, float next, mv_vec3 move, void *mi) {
    (void)self, (void)mi, (void)normal, (void)dir, (void)pos;
    assert(kind == 5 && point.x == 1 && speed == 4 && turn.y == 8 && scale.z == 9 && color == 1 && next == 2 && move.z == 6), game_debris++;
}
static void game_bang(void *self, mv_vec3 pos, void *mi) { (void)self, (void)mi; assert(pos.y == 2), game_bangs++; }
static void game_effects(void *self, void *nc, void *info, void *mi) {
    (void)nc, (void)info;
    const mv_vec3 z = { 0, 0, 0 };
    hk_Debris(self, 5, (mv_vec3){ 1, 0, 0 }, z, 4, z, z, (an_q){ 0, 8, 0, 0 }, (mv_vec3){ 0, 0, 9 }, 1, 2, (mv_vec3){ 0, 0, 6 }, mi), hk_Explosion(self, (mv_vec3){ 0, 2, 0 }, mi);
}
static void *spawn(const char *custom) {  // A note with this customData, as its controller.
    struct nx_cd cd;
    memset(&cd, 0, sizeof cd);
    assert(nx_parse_cd(custom, false, &cd));
    char *nc = new_thing("GameNoteController"), *data = new_thing("NoteData");
    struct nx_entry e = { .key = data, .flags = cd.flags, .link = cd.link };
    memcpy(e.size, cd.size, 12);
    nx_tab_put(&e);
    *(void **)(nc + NX_NC_NOTE_DATA) = data;
    ME_I(data, ND_COLOR) = 0, ME_I(data, ND_CUTDIR) = 1, ME_F(nc, GNC_TOLERANCE) = 60;
    nx_linked(nc, data, nx_tab_get(data));
    return nc;
}
static void test_cuts(void) {
    static struct { void *code; } event = { (void *)hk_CutEvent };
    g_cut_event = (void *)&event, o_CutEvent = game_cut_event;
    void *a = spawn("{\"link\":\"x\"}"), *b = spawn("{\"link\":\"x\"}"), *gone = spawn("{\"link\":\"x\"}"), *other = spawn("{\"link\":\"y\"}"), *alone = spawn("{}");
    assert(g_nlinks == 4);
    thing_of(gone)->on = false;  // Already back in its pool.
    _Alignas(16) char info[CUT_INFO] = { 0 };
    *(int *)(info + 0x1c) = 77, *(void **)info = *(void **)((char *)a + NX_NC_NOTE_DATA);
    hk_CutEvent(a, info, NULL);
    assert(ncuts == 2 && cut_order[0] == b && cut_data[0] == *(void **)((char *)b + NX_NC_NOTE_DATA) && cut_order[1] == a && cut_data[1] == *(void **)info && g_nlinks == 1);
    hk_CutEvent(alone, info, NULL), hk_CutEvent(b, info, NULL);
    assert(ncuts == 4 && g_links[0].note == other);
    for (int i = 0; i < 3; i++) nx_linked(other, NULL, NULL);
    assert(!g_nlinks);

    static char text[200];
    static const char *const names[3] = { "disableBadCutDirection", "disableBadCutSpeed", "disableBadCutSaberType" };
    g_cut_info = more_method(NULL, "GetBasicCutInfo", 12), o_HandleCut = game_handle_cut;
    void *saber = new_thing("Saber");
#define CUT(note) (game_cuts = 0, hk_HandleCut(note, saber, (mv_vec3){ 1, 2, 3 }, (an_q){ 0, 0, 0, 1 }, (mv_vec3){ 0, -1, 0 }, true, NULL), game_cuts)
    for (int i = 0; i < 3; i++) {
        sprintf(text, "{\"%s\":true}", names[i]);
        void *n = spawn(text);
        for (wrong_cut = 0; wrong_cut < 8; wrong_cut++) assert(CUT(n) == !(wrong_cut >> i & 1));
    }
    wrong_cut = 7, assert(CUT(alone) == 1);
    g_nx_noodle = false, assert(CUT(spawn("{\"disableBadCutSpeed\":true}")) == 1), g_nx_noodle = true;
#undef CUT
    o_CutEffects = game_effects, o_Debris = game_make_debris, o_Explosion = game_bang;
    hk_CutEffects(NULL, alone, info, NULL), assert(game_debris == 1 && game_bangs == 1);
    hk_CutEffects(NULL, spawn("{\"disableDebris\":true}"), info, NULL), assert(game_debris == 1 && game_bangs == 1 && !g_no_debris);
    hk_CutEffects(NULL, spawn("{\"disableDebris\":false}"), info, NULL), assert(game_debris == 2 && game_bangs == 2);
    const struct nx_entry *big = nx_tab_get(*(void **)((char *)spawn("{\"scale\":[2,3,4]}") + NX_NC_NOTE_DATA));
    assert((big->flags & NX_F_SIZE) && an_size(big).y == 3 && an_size(NULL).y == 1);
}

static void test_fog_and_materials(void) {
    char *so = new_thing("BloomFogSO"), *usual = new_thing("BloomFogEnvironmentParams");
    *(void **)(so + EN_BLOOM_DEFAULT) = usual, ME_F(usual, EN_FP_ATTENUATION) = .5f, ME_F(usual, EN_FP_HEIGHT) = 3;
    events("[{\"_time\":0,\"_type\":\"AnimateTrack\",\"_data\":{\"_track\":\"f\",\"_duration\":2,\"_attenuation\":[[0,0],[1,1]],\"_startY\":[-7]}},{\"_time\":1,\"_type\":\"AssignFogTrack\",\"_data\":{\"_track\":\"f\"}}]", true);
    fog_calls = 0, g_song_time = .5f, fog_track_frame(), assert(!fog_calls);
    g_level_end = false, g_song_time = 1, fog_track_frame(), assert(!fog_calls);  // It could not be put back.
    g_level_end = true, fog_track_frame();
    assert(fog_transition == 1 && fog_given && fog_given != usual && near(ME_F(fog_given, EN_FP_ATTENUATION), .5f) && ME_F(fog_given, EN_FP_START_Y) == -7 && ME_F(fog_given, EN_FP_HEIGHT) == 3);
    g_song_time = 2, fog_track_frame(), assert(near(ME_F(fog_given, EN_FP_ATTENUATION), 1) && ME_F(usual, EN_FP_ATTENUATION) == .5f);
    int calls = fog_calls;
    g_song_time = 5, fog_track_frame(), assert(fog_calls == calls);  // Nothing changed.
    more_reset(), assert(!fog_given && !fog_transition && !g_fog_so && handles_made == handles_freed);

    void *mat = new_thing("Material");
    g_nkw = 1, g_kw[0].n = 0;
    events("[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"m\",\"duration\":2,\"color\":[[0,0,0,1,0],[1,0,0,1,1]]}}]", false);
    mat_track_add(mat, 1, 0, 0), mat_track_add(mat, 1, 0, 0), assert(g_nmtr == 1);
    g_song_time = 1, mat_track_frame(), assert(colour_calls == 1 && near(colour_seen[0], .5f) && colour_seen[3] == 1);
    mat_track_frame(), assert(colour_calls == 1);
    g_mtr[0].clear = true, g_song_time = 2, mat_track_frame(), assert(colour_calls == 2 && colour_seen[0] == 1 && !colour_seen[3]);
    more_reset(), assert(!g_nmtr && handles_made == handles_freed);
    struct en_entry e;
    memset(&e, 0, sizeof e);
    assert(en_parse_geo("{\"type\":\"Cube\",\"collision\":true,\"material\":{\"shader\":\"Standard\",\"track\":\"m\"}}", &e) && e.gsolid && e.gtrack == 1);
}

static float seen_time;
static int updates;
static void game_note_update(void *self, void *mi) { (void)mi; seen_time = ME_F(*(char **)(*(char **)((char *)self + NC_MOVEMENT) + NM_JUMP), NJ_NOTE_TIME), updates++; }
static void game_wall_update(void *self, void *mi) { (void)mi; seen_time = ME_F(self, OC_START_OFFSET), updates++; }
static void test_objects_in_flight(void) {
    // AnimateTrack `time` and `interactable`, `scale` of the object, and a parent track.
    events("[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"t\",\"time\":[0.25],\"interactable\":[0]}},{\"b\":10,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"t\",\"time\":null,\"interactable\":[1]}},"
           "{\"b\":10,\"t\":\"AssignPathAnimation\",\"d\":{\"track\":\"t\",\"scale\":[2,2,2]}}]", false);
    char *pv = new_thing("Provider"), *note = spawn("{\"track\":\"t\",\"scale\":[1,3,1]}"), *data = *(char **)(note + NX_NC_NOTE_DATA);
    char *move = new_thing("NoteMovement"), *jump = new_thing("NoteJump"), *floor = new_thing("NoteFloorMovement"), *cube = new_thing("Transform"), *box = new_thing("BoxCuttableBySaber");
    ((struct nx_entry *)nx_tab_get(data))->track[0] = 1;
    ME_F(pv, MV_HALF_DUR) = 1, ME_F(pv, MV_JUMP_DUR) = 2, ME_F(data, BDI_TIME) = 5;
    *(void **)(note + NC_MOVEMENT) = move, *(void **)(move + NM_JUMP) = jump, *(void **)(move + NM_FLOOR) = floor, *(void **)(move + NM_PROVIDER) = pv;
    *(void **)(jump + NJ_PROVIDER) = pv, *(void **)(jump + NJ_ROTATED) = cube, ME_F(jump, NJ_NOTE_TIME) = 5, ME_F(jump, NJ_WORLD + 12) = 1, *(bool *)(box + BOX_CAN_BE_CUT) = true;
    static _Alignas(16) char list[0x28];
    ME_I(list, NX_ARR_LEN) = 1, *(void **)(list + NX_ARR_DATA) = box, *(void **)(note + NX_GNC_BIG_CUT) = list;
    o_AnNoteUpdate = game_note_update, updates = 0;
    g_song_time = 7, hk_AnNoteUpdate(note, NULL);
    assert(updates == 1 && near(7 - (seen_time - 1), .5f) && ME_F(jump, NJ_NOTE_TIME) == 5);  // A quarter of two seconds into its jump.
    assert(!*(bool *)(box + BOX_CAN_BE_CUT) && thing_of(note)->transform->scale[1] == 3);
    g_song_time = 10, hk_AnNoteUpdate(note, NULL);
    assert(updates == 2 && seen_time == 5 && *(bool *)(box + BOX_CAN_BE_CUT) && thing_of(note)->transform->scale[1] == 6);

    char *wall = new_thing("ObstacleController"), *wd = new_thing("ObstacleData");
    struct nx_entry e = { .key = wd, .track = { 1 }, .flags = NX_F_TRACK };
    nx_tab_put(&e);
    *(void **)(wall + OC_DATA) = wd, *(void **)(wall + OC_PROVIDER) = pv, ME_F(wd, BDI_TIME) = 5;
    ME_F(wall, OC_START_OFFSET) = 3.5f, ME_F(wall, OC_T_FINISH) = 3.5f, ME_F(wall, OC_DURATION) = 1;  // Half a second of first movement, then a jump and its own length.
    ME_F(wall, OC_WIDTH) = 2, ME_F(wall, OC_HEIGHT) = 4, ME_F(wall, OC_LENGTH) = 6, ME_F(wall, OC_WORLD_ROTATION + 12) = 1;
    o_PfObstUpdate = game_wall_update;
    const float *half = (const float *)(wall + OC_BOUNDS + 0xC);
    g_song_time = 3.75f, hk_PfObstUpdate(wall, NULL), assert(seen_time == 3.5f);  // Still in its first movement.
    g_song_time = 7, hk_PfObstUpdate(wall, NULL);
    assert(near(7 - seen_time, .5f + .75f) && ME_F(wall, OC_START_OFFSET) == 3.5f && half[0] == 1 && half[1] == 2 && half[2] == 3);
    g_song_time = 10, hk_PfObstUpdate(wall, NULL), assert(seen_time == 3.5f && !half[0] && !half[2]);
    ((struct nx_entry *)nx_tab_get(wd))->flags |= NX_F_FAKE;
    g_song_time = 7, hk_PfObstUpdate(wall, NULL), assert(!half[0]);  // Never to be touched.
    o_AnNoteUpdate = NULL, o_PfObstUpdate = NULL;
}

static void test_scenery(void) {
    char *pillar = new_thing("Transform"), *ring = new_thing("Transform");
    struct { const char *text; bool v2; } maps[2] = {
        { "[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"s\",\"localPosition\":[1,2,3],\"position\":[9,9,9],\"rotation\":[0,180,0]}},"
          "{\"b\":1,\"t\":\"AssignTrackParent\",\"d\":{\"parentTrack\":\"p\",\"childrenTracks\":[\"s\"]}},{\"b\":1,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"p\",\"localPosition\":[0,0,7]}},"
          "{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"u\",\"localPosition\":[1,0,0]}}]", false },
        { "[{\"_time\":0,\"_type\":\"AnimateTrack\",\"_data\":{\"_track\":\"s\",\"_position\":[10,0,0]}}]", true } };
    for (int i = 0; i < 2; i++) {
        en_tracked_reset();
        events(maps[i].text, maps[i].v2), g_en.v2 = maps[i].v2;
        g_en_tracked[0].t = pillar, g_en_tracked[0].track[0] = 1, g_en_tracked[0].track[1] = i ? 0 : (uint16_t)g_tk.n, g_en_tracked[0].parent = 0;
        g_en_tracked[1].t = ring, g_en_tracked[1].track[0] = i ? 1 : (uint16_t)g_tk.n, g_en_tracked[1].parent = 0;
        g_en_ntracked = 2;
        g_song_time = 0, en_track_frame();
        const float *p = thing_of(pillar)->pos;
        if (i) { assert(near(p[0], 6)); continue; }
        assert(p[0] == 2 && p[1] == 2 && p[2] == 3 && near(fabsf(thing_of(pillar)->rot[1]), 1) && !thing_of(pillar)->parent);  // Two tracks add up; the local place wins.
        g_song_time = 1, en_track_frame();
        assert(thing_of(pillar)->parent && thing_of(pillar)->parent->pos[2] == 7 && !thing_of(ring)->parent && g_nholder == 1);
        en_track_frame(), assert(g_nholder == 1);
    }
    // The score display goes with the player: its parent has a place before it hangs under it, and it keeps its own beside that.
    en_tracked_reset();
    events("[{\"_time\":0,\"_type\":\"AnimateTrack\",\"_data\":{\"_track\":\"far\",\"_position\":[0,0,1000]}},"
           "{\"_time\":1,\"_type\":\"AssignTrackParent\",\"_data\":{\"_parentTrack\":\"far\",\"_childrenTracks\":[\"hud\"],\"_worldPositionStays\":true}}]", true);
    g_en.v2 = true;
    g_en_tracked[0].t = pillar, g_en_tracked[0].parent = 0, g_en_tracked[0].track[1] = 0, g_en_ntracked = 1;
    g_en_tracked[0].track[0] = 2;  // "hud"
    parent_was = -1, g_song_time = 0, en_track_frame(), g_song_time = 1, en_track_frame();
    assert(parent_was == 0 && near(thing_of(pillar)->parent->pos[2], 600));
    en_tracked_reset(), assert(!g_nholder && handles_made == handles_freed);

    // An object is written while its track moves, once more at the end, and then belongs to the game and to its parent again.
    events("[{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"w\",\"duration\":2,\"repeat\":1,\"position\":[[0,0,0,0],[8,0,0,1]]}},"
           "{\"b\":10,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"q\",\"localPosition\":[0,0,3]}},{\"b\":10,\"t\":\"AssignTrackParent\",\"d\":{\"parentTrack\":\"q\",\"childrenTracks\":[\"w\"]}},"
           "{\"b\":20,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"w\",\"position\":[5,0,0]}}]", false);
    g_en.v2 = false;
    const uint16_t moves[NX_TRACKS] = { 1 }, none[NX_TRACKS] = { 0 };
    assert(en_follow(pillar, moves) && !en_follow(ring, none) && g_en_ntracked == 1);
    const float second = 60 / tk_base();  // A beat.
    float *x = thing_of(pillar)->pos;
    g_song_time = second, en_track_frame(), assert(near(x[0], 4) && !en_rests(0));
    g_song_time = 3 * second, en_track_frame(), assert(near(x[0], 4));  // The second time.
    g_song_time = 4.5f * second, en_track_frame(), assert(near(x[0], 8));
    placed = 0, x[0] = 77;
    for (int f = 0; f < 5; f++) g_song_time += .1f * second, en_track_frame();
    assert(!placed && x[0] == 77 && en_rests(0));
    // With another parent it gets its place in the world again, before the parent takes it along.
    thing_of(pillar)->parent = NULL, g_song_time = 10 * second, en_track_frame();
    assert(x[0] == 8 && thing_of(pillar)->parent && thing_of(pillar)->parent->pos[2] == 3);
    placed = 0, x[0] = 77, g_song_time = 11 * second, en_track_frame(), en_track_frame(), assert(!placed && x[0] == 77);
    g_song_time = 20 * second, en_track_frame(), assert(x[0] == 5);
    g_song_time = second, en_track_frame(), assert(near(x[0], 4));  // The song starts again.
    // As many as a map has, and the rest is counted.
    en_tracked_reset();
    for (int n = 0; n < EN_TRACKED; n++) assert(en_follow(pillar, moves));
    assert(EN_TRACKED >= 2870 && EN_CLONES >= 2258 && EN_SHAPES >= 2867 && !en_follow(pillar, moves) && g_en_dropped == 1 && g_en_ntracked == EN_TRACKED);
    en_tracked_reset(), assert(!g_en_ntracked && !g_en_dropped);
}

static void game_nothing(void *self, void *mi) { (void)self, (void)mi; }

// A room: the notes and walls of another player have a movement of their own, and nothing of the map changes them.
static char *other_provider;
static int inits;
static void game_mv_init(void *self, float a, float b, float njs, float c, float bpm, int type, float value, mv_vec3 centre, mv_vec3 forward, void *mi) {
    (void)a, (void)b, (void)c, (void)bpm, (void)type, (void)value, (void)centre, (void)forward, (void)mi;
    ME_F(self, MV_NJS) = njs, inits++;
}
static void start_provider(void *provider, float njs) { hk_MvInit(provider, 4, 18, njs, 0, 100, 0, 0, (mv_vec3){ 0, 0, 0 }, (mv_vec3){ 0, 0, 1 }, NULL); }
static void game_other_notes(void *self, void *a, void *b, void *c, void *d, void *e, void *f, void *g, void *provider, void *mi) {
    assert(self && a == (void *)1 && b == (void *)2 && c == (void *)3 && d == (void *)4 && e == (void *)5 && f == (void *)6 && g == (void *)7 && !mi);
    start_provider(provider, 11);
}
static void game_note_init(void *self, void *data, void *spawn, float end, float scale, int look, int random, void *mi) {
    (void)self, (void)data, (void)spawn, (void)mi;
    assert(end == 5 && scale == .5f && look == 1 && !random), inits++;
}
static void game_wall_init(void *self, void *data, void *spawn, void *mi) { (void)self, (void)data, (void)spawn, (void)mi, inits++; }
static void game_seen(void *self, void *mi) { (void)self, (void)mi, inits++; }
static void test_room(void) {
    char *mine = new_thing("VariableMovementDataProvider"), *manager = new_thing("MultiplayerConnectedPlayerBeatmapObjectManager");
    other_provider = new_thing("VariableMovementDataProvider");
    o_MvInit = game_mv_init, o_OtherNotes = game_other_notes, g_nx_noodle = true;
#define OTHERS() hk_OtherNotes(manager, (void *)1, (void *)2, (void *)3, (void *)4, (void *)5, (void *)6, (void *)7, other_provider, NULL)
    start_provider(mine, 20), assert(g_mv.real == mine && g_mv.njs == 20);
    g_nlinks = 1, OTHERS(), assert(g_mv.real == mine && g_mv.njs == 20 && g_nlinks == 1 && ME_F(other_provider, MV_NJS) == 11 && inits == 2 && !g_mv_other);
    OTHERS(), start_provider(mine, 21), assert(g_mv.real == mine && g_mv.njs == 21 && !g_nlinks);  // The other one was there first.

    o_NxNoteInit = game_note_init, o_ChObstInit = game_wall_init, o_AnNoteUpdate = o_PfObstUpdate = o_NxNoteMissed = game_seen, inits = 0, g_mv.nclone = 1;
    const char *const notes[] = { "MultiplayerConnectedPlayerGameNoteController", "MultiplayerConnectedPlayerBombNoteController" };
    for (int i = 0; i < 2; i++) {
        char *note = new_thing(notes[i]), *data = new_thing("NoteData"), *move = new_thing("NoteMovement");
        struct nx_entry e = { .key = data, .flags = NX_F_FAKE | NX_F_NJS | NX_F_LOOK, .njs = 40 };  // As if an old note had been in the same place.
        nx_tab_put(&e);
        *(void **)(note + NX_NC_NOTE_DATA) = data, *(void **)(note + NC_MOVEMENT) = move, *(void **)(move + NM_PROVIDER) = other_provider;
        hk_NxNoteInit(note, data, NULL, 5, .5f, 1, 0, NULL), hk_AnNoteUpdate(note, NULL), hk_NxNoteMissed(note, NULL);
        assert(inits == 3 && *(void **)(move + NM_PROVIDER) == other_provider), inits = 0;
    }
    char *wall = new_thing("MultiplayerConnectedPlayerObstacleController"), *data = new_thing("ObstacleData");
    struct nx_entry e = { .key = data, .flags = NX_F_FAKE | NX_F_NJS, .njs = 40 };
    nx_tab_put(&e);
    *(void **)(wall + OC_DATA) = data, *(void **)(wall + OC_PROVIDER) = other_provider, ME_F(wall, OC_BOUNDS + 0xC) = 3;
    hk_ChObstInit(wall, data, NULL, NULL), hk_PfObstUpdate(wall, NULL);
    assert(inits == 2 && *(void **)(wall + OC_PROVIDER) == other_provider && ME_F(wall, OC_BOUNDS + 0xC) == 3);
    assert(!of_another(new_thing("GameNoteController")) && !of_another(mine) && !of_another(NULL) && of_another(wall));

    g_nlinks = 1, inits = 0, o_ClockGone = game_seen, hk_ClockGone(new_thing("AudioTimeSyncController"), NULL), assert(!g_nlinks && inits == 1);  // Nobody can pause there, so this is the end.
    memset(&g_mv, 0, sizeof g_mv), o_MvInit = NULL, o_OtherNotes = NULL, o_NxNoteInit = NULL, o_ChObstInit = NULL, o_AnNoteUpdate = o_PfObstUpdate = o_NxNoteMissed = o_ClockGone = NULL;
#undef OTHERS
}
static void test_player(void) {
    char *provider = new_thing("Provider"), *pt = new_thing("PlayerTransforms"), *origin = new_thing("Transform"), *room = new_thing("Transform"), *head = new_thing("Transform");
    char *manager = new_thing("PlayerVRControllersManager"), *left = new_thing("VRController"), *pause = new_thing("PauseController");
    *(void **)(provider + MV_PLAYER) = pt, *(void **)(pt + NX_PT_ORIGIN) = origin, *(void **)(pt + NX_PT_HEAD) = head, *(void **)(manager + 0x20) = left;
    thing_of(origin)->parent = thing_of(room), thing_of(head)->parent = thing_of(origin);
    thing_of(origin)->pos[2] = 1;  // The room settings: one metre ahead.
    g_mv.real = provider, o_Pause = o_Resumed = o_LevelGone = game_nothing;
    events("[{\"b\":0,\"t\":\"AssignPlayerToTrack\",\"d\":{\"track\":\"h\",\"target\":\"Head\"}},{\"b\":0,\"t\":\"AssignPlayerToTrack\",\"d\":{\"track\":\"l\",\"target\":\"LeftHand\"}},"
           "{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"h\",\"localPosition\":[0,2,0]}},{\"b\":0,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"l\",\"localPosition\":[3,0,0]}},"
           "{\"b\":2,\"t\":\"AssignPlayerToTrack\",\"d\":{\"track\":\"r\"}},{\"b\":2,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"r\",\"localPosition\":[0,0,5],\"localRotation\":[0,90,0]}}]", false);
    g_tk.nplayer = 3;
    g_song_time = 0, tk_frame();
    struct thing *in = thing_of(head)->parent, *moved = in->parent;  // head < room settings < moved by the track < where the origin is
    assert(in->pos[2] == 1 && moved->pos[1] == 2 && moved->parent == thing_of(room) && thing_of(origin)->pos[2] == 1);
    struct thing *hand = thing_of(left)->transform->parent->parent;
    assert(hand->pos[0] == 3 && !g_part[TK_RIGHT].holder);
    g_song_time = 2, tk_frame();
    // All of the player turns and moves, with the room settings and with what moves the head.
    assert(near(thing_of(origin)->pos[0], 1) && near(thing_of(origin)->pos[2], 5) && near(moved->pos[1], 2) && near(moved->pos[2], 5) && near(hand->pos[2], 2) && near(hand->rot[1], sqrtf(.5f)));
    ME_I(pause, PC_STATE) = 2, hk_Pause(pause, NULL), assert(!g_paused);  // The game refused.
    ME_I(pause, PC_STATE) = 0, hk_Pause(pause, NULL), assert(g_paused && !moved->pos[1] && near(moved->pos[2], 5));
    tk_frame(), assert(!moved->pos[1]);
    hk_Resumed(pause, NULL), tk_frame(), assert(near(moved->pos[1], 2));
    hk_LevelGone(pause, NULL), assert(!g_part[TK_HEAD].holder && handles_made == handles_freed);
    g_mv.real = NULL, tk_reset();
}

// Everything around the player on a map that carries the player 800 m away and turns them round.
static char *fly_effect;
static float fly_from[3], fly_to[3], fly_turn[4];
static void game_fly(void *self, float duration, mv_vec3 to, an_q turn, bool shake, void *mi) {
    (void)duration, (void)shake, (void)mi;
    memcpy(&ME_F(self, FO_START), fly_from, 12), memcpy(&ME_F(self, FO_TARGET), &to, 12), memcpy(&ME_F(self, FO_ROTATION), &turn, 16);
}
static void fly(const char *cls, float x, float y, float z, float tx, float ty, float tz) {
    fly_effect = new_thing(cls);
    memcpy(fly_from, (float[]){ x, y, z }, 12), memcpy(fly_to, (float[]){ tx, ty, tz }, 12);
    hk_Fly(fly_effect, .7f, (mv_vec3){ tx, ty, tz }, (an_q){ fly_turn[0], fly_turn[1], fly_turn[2], fly_turn[3] }, false, NULL);
}
static bool flies(float x, float y, float z, float tx, float ty, float tz) {
    const float *a = &ME_F(fly_effect, FO_START), *b = &ME_F(fly_effect, FO_TARGET), want[6] = { x, y, z, tx, ty, tz };
    bool ok = true;
    for (int i = 0; i < 3; i++) ok &= fabsf(a[i] - want[i]) < 1e-3f && fabsf(b[i] - want[3 + i]) < 1e-3f;
    if (!ok) printf("flies from %f %f %f to %f %f %f\n", a[0], a[1], a[2], b[0], b[1], b[2]), fflush(stdout);
    return ok;
}
static struct thing *game_menu;  // What the pause menu hung under when the game showed it.
static void game_pause(void *self, void *mi) { (void)mi; game_menu = thing_of(call0(*(void **)((char *)self + PC_MENU), "get_transform"))->parent; }
static void test_carried(void) {
    char *provider = new_thing("Provider"), *pt = new_thing("PlayerTransforms"), *origin = new_thing("Transform"), *above = new_thing("Transform"), *miss = new_thing("MissedNoteEffectSpawner");
    char *pause = new_thing("PauseController"), *menu = new_thing("PauseMenuManager"), *box_ = new_thing("Transform"), *hud = new_thing("CoreGameHUDController"), *scenery = new_thing("Transform");
    *(void **)(provider + MV_PLAYER) = pt, *(void **)(pt + NX_PT_ORIGIN) = origin, *(void **)(pause + PC_MENU) = menu, *(void **)(menu + PM_CONTAINER) = box_, ME_F(miss, FX_MISS_Z) = 2;
    thing_of(origin)->parent = thing_of(above), g_mv.real = provider, o_Pause = game_pause, o_LevelGone = game_nothing, o_Fly = game_fly;
    struct thing *menu_tr = thing_of(call0(menu, "get_transform")), *hud_tr = thing_of(call0(hud, "get_transform"));
    menu_tr->parent = thing_of(above), hud_tr->parent = thing_of(scenery), hud_tr->pos[2] = 7;
    fly_turn[3] = 1;
    events("[{\"b\":1,\"t\":\"AssignPlayerToTrack\",\"d\":{\"track\":\"r\"}},{\"b\":2,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"r\",\"localPosition\":[0,3,0]}},"
           "{\"b\":3,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"r\",\"localPosition\":[100,0,800]}},{\"b\":4,\"t\":\"AnimateTrack\",\"d\":{\"track\":\"r\",\"localRotation\":[0,180,0]}}]", false);
    g_tk.nplayer = 1;
    g_song_time = 0, tk_frame();
    struct thing *root = thing_of(g_root.tr);
    assert(root && root->parent == thing_of(above) && !root->pos[2]);
    ME_I(pause, PC_STATE) = 0, hk_Pause(pause, NULL), assert(game_menu == thing_of(above));  // Not moved: the game's own way.
    fly("FlyingSpriteEffect", .4f, 1, .8f, 1.2f, -.3f, 9), assert(flies(.4f, 1, .8f, 1.2f, -.3f, 9));
    // A little higher: too near to tell by the distance alone.
    g_song_time = 2, tk_frame(), assert(root->pos[1] == 3 && hud_tr->parent == thing_of(scenery));
    fly("FlyingSpriteEffect", .4f, 4, .8f, 1.2f, -.3f, 9), assert(flies(.4f, 4, .8f, 1.2f, 2.7f, 9));
    fly("FlyingSpriteEffect", -.6f, 4, 2, -1.2f, -.3f, 9), assert(flies(-.6f, 4, 2, -1.2f, 2.7f, 9));
    char *score = (char *)find_class_any("FlyingScoreEffect");
    fly(score, .4f, -.24f, 0, .4f, -.24f, 7.5f), assert(flies(.4f, 2.76f, 0, .4f, 2.76f, 7.5f));
    // Far away: cut points are where the player is, the game's own numbers are not. The signs go to the side on which the player sees the note.
    g_song_time = 3, tk_frame(), assert(hud_tr->parent == root && root->pos[2] == 800 && flies(100.4f, -.24f, 800, 100.4f, -.24f, 807.5f));  // And one that is flying comes along.
    fly("FlyingSpriteEffect", 99.6f, 1, 800.8f, 1.2f, -.3f, 9), assert(flies(99.6f, 1, 800.8f, 98.8f, -.3f, 809));
    fly("FlyingSpriteEffect", 100.6f, 1, 2, 1.2f, -.3f, 9), assert(flies(100.6f, 1, 802, 101.2f, -.3f, 809));
    fly(score, 100.4f, -.24f, 0, 100.4f, -.24f, 7.5f), assert(flies(100.4f, -.24f, 800, 100.4f, -.24f, 807.5f));
    fly(score, 0, 2, 5, 0, 2, 5), assert(flies(100, 2, 805, 100, 2, 805));  // A fixed place for all scores.
    hk_Pause(pause, NULL), assert(game_menu == root && g_paused);
    hk_Resumed(pause, NULL);
    // Turned round: what is ahead is behind, in the world.
    g_song_time = 4, tk_frame(), assert(near(fabsf(root->rot[1]), 1));
    thing_of(box_)->rot[1] = 0, thing_of(box_)->rot[3] = 1, hk_Pause(pause, NULL), assert(near(thing_of(box_)->rot[3], 1));
    fly("FlyingSpriteEffect", 99.6f, 1, 799.2f, -1.2f, -.3f, 9), assert(flies(99.6f, 1, 799.2f, 98.8f, -.3f, 791));
    assert(near(fabsf(thing_of(fly_effect)->transform->rot[1]), 1));
    // A map that turns its notes itself says where the front is.
    fly_turn[1] = 1, fly_turn[3] = 0;
    fly("FlyingSpriteEffect", 99.6f, 1, 799.2f, -1.2f, -.3f, -9), assert(flies(99.6f, 1, 799.2f, 98.8f, -.3f, 791));
    fly_turn[1] = 0, fly_turn[3] = 1;
    for (int i = 0; i < 3 * FLYING; i++) fly("FlyingSpriteEffect", 99.6f, 1, 799.2f, -1.2f, -.3f, 9), nthings--;
    for (int i = 0; i <= FLY_FRAMES; i++) tk_frame();
    for (int i = 0; i < FLYING; i++) assert(!g_fly[i].effect);
    hk_LevelGone(pause, NULL), assert(!g_root.tr && handles_made == handles_freed);
    // The map carries the display itself.
    hud_tr->parent = thing_of(scenery), g_en_tracked[0].t = scenery, g_en_ntracked = 1, tk_reset();
    g_en_tracked[0].track[0] = 0, g_song_time = 3, tk_frame(), assert(g_root.hud_done && hud_tr->parent == thing_of(scenery));
    g_en_ntracked = 0, g_en_tracked[0].t = NULL, hk_LevelGone(pause, NULL);
    o_Fly = NULL, g_mv.real = NULL, tk_reset();
}

static void test_more(void) {
    p_object_get_class = more_class, p_class_get_method_from_name = more_method, p_runtime_invoke = more_invoke, p_class_from_name = more_from_name;
    p_class_get_type = more_type, p_type_get_object = more_type_object, p_object_new = more_new, p_gchandle_new = more_handle, p_gchandle_free = more_free;
    p_domain_get = domain, p_domain_get_assemblies = domain_assemblies, p_assembly_get_image = image, p_class_get_name = class_name;
    p_string_new = string_new;
    g_tr.ready = true, g_tr.get_pos = more_get_pos, g_tr.set_pos = more_set_pos, g_tr.set_wpos = more_set_pos, g_tr.set_rot = more_set_rot, g_tr.set_wrot = more_set_rot, g_tr.set_scale = more_set_scale, g_tr.get_tr = more_get_tr;
    const bool muted = g_muted;
    g_muted = false, g_nx_noodle = g_nx_chroma = true;
    test_base_values();
    test_single_lights();
    test_copies();
    test_light_ids();
    test_removal();
    test_track_events();
    test_parents();
    test_cuts();
    test_fog_and_materials();
    test_objects_in_flight();
    test_scenery();
    test_room();
    test_player();
    test_carried();
    g_muted = muted, g_nx_noodle = g_nx_chroma = false, memset(&g_tr, 0, sizeof g_tr), m_FindObjectsOfTypeAll = NULL;
    memset(g_nx_tab, 0, NX_SLOTS * sizeof *g_nx_tab), g_nx_count = 0;
    g_tk.n = g_tk.nev = 0, tk_states();
    g_an_npts = g_an_nobjs = g_an_splines = 0, g_an_cuts = false, g_nkw = 0;
    p_object_get_class = NULL, p_class_get_method_from_name = NULL, p_runtime_invoke = NULL, p_object_new = NULL;
}

static void test_reflections(void) {
    const uint64_t base = g_base;
    p_object_get_class = rf_class, p_class_get_method_from_name = rf_method, p_runtime_invoke = rf_invoke, p_class_from_name = more_from_name;
    p_class_get_type = more_type, p_type_get_object = more_type_object, p_domain_get = domain, p_domain_get_assemblies = domain_assemblies, p_assembly_get_image = image;
    g_base = (uint64_t)rf_cutout - T[T_X_CUTOUT].rva;
    g_tr.ready = true, g_tr.get_tr = rf_get_tr, g_tr.set_scale = rf_set_scale;
    o_WallMirror = o_NoteMirror = rf_bind, o_WallMirrorUpdate = rf_update;
    f_mr_tr = 0x48, f_mr_followed = 0x50;
    const bool muted = g_muted;
    g_muted = false, g_nx_noodle = true, g_pf_nohead = false, g_ds_reset = true;

    *(void **)(rf_wall.raw + f_mr_tr) = &rf_wall_tr[0], *(void **)(rf_wall.raw + f_mr_followed) = &rf_wall_tr[1];
    rf_wall_tr[0].scale = (an_v3){ 1, 1, 1 }, rf_wall_tr[1].pos = (an_v3){ 0, 2, 0 }, rf_wall_tr[1].scale = (an_v3){ .5f, .1f, .5f };
    hk_WallMirror(&rf_wall, &rf_wall, NULL);  // Ghost Choir: 6 cm long, and its reflection was 60.
    assert(rf_wall_tr[0].scale.y == .1f);
    hk_WallMirrorUpdate(&rf_wall, NULL), assert(rf_updates == 1 && rf_sets == 1);  // Nothing changed, so nothing is set.
    rf_wall_tr[1].pos.y = -.1f, hk_WallMirrorUpdate(&rf_wall, NULL), assert(rf_updates == 2 && !rf_wall_tr[0].scale.y);
    rf_wall_tr[1].pos.y = 1, hk_WallMirrorUpdate(&rf_wall, NULL), assert(rf_wall_tr[0].scale.x == .5f);
    g_pf_nohead = true, hk_WallMirror(&rf_wall, &rf_wall, NULL), hk_WallMirrorUpdate(&rf_wall, NULL), assert(rf_updates == 3 && !rf_wall_tr[0].scale.x);
    g_nx_noodle = false, rf_wall_tr[0].scale.x = 1, hk_WallMirrorUpdate(&rf_wall, NULL), assert(rf_updates == 4 && rf_wall_tr[0].scale.x == 1);  // Other maps: as the game does it.
    g_nx_noodle = true, g_pf_nohead = false;

    for (int i = 0; i < RF_NOTES; i++) {
        struct rf_thing *part = &rf_part[4 * i];
        part[1].mirror = part[3].mirror = true;
        rf_note[i] = (struct rf_thing){ .tr = &rf_tr[2 * i], .body = part, .arrow = part + 1 }, rf_mirror[i] = (struct rf_thing){ .tr = &rf_tr[2 * i + 1], .body = part + 2, .arrow = part + 3 };
        rf_tr[2 * i].scale = (an_v3){ 17, 17, 3 }, rf_tr[2 * i].pos.y = i % 2 ? 1 : -1;
        hk_NoteMirror(&rf_mirror[i], &rf_note[i], NULL);
    }
    for (int i = 0; i < RF_NOTES; i++) {
        const struct ds_note *n = ds_find(&rf_note[i]);
        assert(n && n->mirror == &rf_mirror[i] && n->nbody == 1);
        ds_fade(n, &(float){ .25f }, &(float){ 0 }), ds_fade(ds_find(n->mirror), &(float){ .25f }, NULL);
        assert(rf_seen(rf_note[i].body) == .75f && rf_seen(rf_note[i].arrow) == 1 && rf_seen(rf_mirror[i].body) == .75f && !rf_seen(rf_mirror[i].arrow));
        mr_note_frame(&rf_note[i]), assert(rf_mirror[i].tr->scale.x == (i % 2 ? 17 : 0));
    }
    g_base = base, g_muted = muted, g_nx_noodle = false, g_ds_reset = true, o_NoteMirror = NULL;
    memset(&g_tr, 0, sizeof g_tr), memset(&g_mr, 0, sizeof g_mr);
    p_object_get_class = NULL, p_class_get_method_from_name = NULL, p_runtime_invoke = NULL;
}

// NoVR hooks one of our functions before us. It stays in place behind ours, and anything else that was changed is still refused.
static void test_shared_hook(void) {
    static uint8_t code[64];
    static const uint8_t other = 0;
    const uint64_t base = g_base, size = g_text_size;
    const struct target *t = &T[T_PF_HEAD];
    void *original = NULL;
    uint64_t to = (uint64_t)&other;
    g_base = (uint64_t)code - t->rva, g_text_size = t->rva + sizeof(code);
    memcpy(code, t->exp, (size_t)t->explen), assert(check_target(T_PF_HEAD));
    code[0] ^= 1, assert(!check_target(T_PF_HEAD));
    memcpy(code, "\xFF\x25\0\0\0\0", 6), to = (uint64_t)code + 32, memcpy(code + 6, &to, 8), assert(!check_target(T_PF_HEAD));
    to = 0x7fff00000000, memcpy(code + 6, &to, 8), assert(check_target(T_PF_HEAD));
    const int before = g_npatch;
    assert(detour(T_PF_HEAD, (void *)test_shared_hook, &original) && original == (void *)to && g_npatch == before + 1);
    const struct patch *p = &g_patch[before];
    const uint64_t ours = (uint64_t)test_shared_hook;
    assert(p->fn == code && p->size == 14 && !memcmp(p->old, code, 14) && !memcmp(p->bytes, code, 6) && !memcmp(p->bytes + 6, &ours, 8));
    g_npatch = before, g_base = base, g_text_size = size;
}

int main(int argc, char **argv) {
    rotation = (int)0x80020002;
    assert(open_map_log() == 3 && opened == 1);
    rotation = 0;
    assert(open_map_log() == 3 && opened == 2);
    rotation = -1;
    assert(open_map_log() == -1 && opened == 2);
    test_shared_hook();
    quest_mapping_test();
    quest_controller_test();
    quest_light_event_test();
    quest_legacy_test();
    quest_chroma_ids_test();
    quest_tracks_test();
    assert(!strcmp(an_ease_names[QT_EaseInBack], "easeInBack"));
    assert(!strcmp(an_ease_names[QT_EaseInCirc], "easeInCirc"));
    assert(an_ease(QT_EaseInBack, .5f) == -.375f);
    assert(an_ease(QT_EaseStep, .99f) == 0 && an_ease(QT_EaseStep, 1) == 1);
    float black[4] = {0}, white[4] = {1, 1, 1, 1}, rgba[4];
    quest_grad_add(0, black, white, 3, 4, 2, 60, QT_EaseInBack, rgba);
    assert(rgba[3] == -.375f && quest_grad_active(0));
    quest_grad_add(0, black, white, 3, 5, 2, 60, QT_EaseLinear, rgba);
    assert(rgba[0] == 1 && quest_grad_active(0));
    quest_grad_add(0, black, white, 3, 6, 2, 60, QT_EaseLinear, rgba);
    assert(rgba[0] == 1 && !quest_grad_active(0));
    // Ghost Choir: 6 mm wall scaled to half width, even a long way from the player.
    assert(art_scale(.006f, .5f, .06f) == .625f);
    assert(art_scale(.006f, -.5f, .06f) == -.625f);
    assert(art_scale(.006f, 0, .06f) == 0 && art_scale(.6f, 1, .06f) == 1);
    static const char *const mine = "bsd_additive_0123456789abcdef01234567";
    p_string_new = string_new, o_NxV3Json = o_NxV2Json = json, o_ModelLoad = load;
    g_nx_tab = calloc(NX_SLOTS, sizeof *g_nx_tab), g_me_tab = calloc(ME_SLOTS, sizeof *g_me_tab);
    pthread_mutex_init(&g_logmtx, NULL);
    g_logfd = 3, keepLog = true;
    test_reflections();
    test_more();
#define CHART(mods) "{\"version\":\"3.3.0\"," mods "\"colorNotes\":[{\"b\":1,\"x\":0,\"y\":0,\"c\":0,\"d\":1,\"customData\":{\"color\":[1,0,0]}}]}"
#define TRY(id, mods, N, M, C) choose(id), chart(CHART(mods), sizeof(CHART(mods)) - 1, false), assert(g_nx_noodle == N && g_me_on == M && g_nx_chroma == C && g_muted == !(N || M || C))
    TRY(mine, "\"orbeatsMods\":\"NMC\",", false, false, false);  // Not verified yet.
    test_names(), writtenSize = 0;
    TRY(mine, "\"orbeatsMods\":\"NMC\",", false, false, false);  // None of the mods is installed.
    mods_allow(MAP_CHROMA);
    TRY(mine, "\"orbeatsMods\":\"NMC\",", false, false, true);
    mods_allow(MAP_NOODLE | MAP_MAPPING), writtenSize = 0;
    TRY(mine, "\"orbeatsMods\":\"NMC\",", true, true, true);
    assert(strstr(written, "1 notes"));
    test_pressure();
    TRY(mine, "\"orbeatsMods\":\"C\",", false, false, true);
    TRY(mine, "\"orbeatsMods\":\"\",", false, false, false);
    TRY(mine, "", false, false, false);
    TRY("BeatSaber", "\"orbeatsMods\":\"NMC\",", false, false, false);  // One of the game's own.
    TRY(mine, "\"bpmEvents\":[],\"rotationEvents\":[],\"bombNotes\":[],\"obstacles\":[],\"orbeatsMods\":\"NMC\",", false, false, false);  // Not at the start.
    TRY(mine, "\"orbeatsMods\":\"M\",", false, true, false);
    choose("BeatSaber"), assert(g_muted);
    choose(mine), assert(!g_muted);  // The chart that was read last is still known.
    mods_refresh(3), assert(g_muted);
    mods_refresh(4), assert(!g_muted);
    choose("");
    for (size_t n = 0; n < 60; n++) chart(CHART("\"orbeatsMods\":\"N\","), n, false), chart(CHART("\"orbeatsMods\":\"N\","), n, true);

    int damaged = argc > 1 ? atoi(argv[1]) : 0;
    unsigned seed = 1;
    for (int i = 2; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        assert(f);
        fseek(f, 0, SEEK_END);
        size_t n = (size_t)ftell(f);
        rewind(f);
        char *s = malloc(n + 1);
        assert(fread(s, 1, n, f) == n);
        s[n] = 0, fclose(f);
        bool v2 = strstr(s, "\"_notes\"") != NULL;
        choose(mine);
        writtenSize = 0, written[0] = 0, g_logged = 0, objects = 0;
        struct timespec from, to;
        clock_gettime(CLOCK_MONOTONIC, &from);
        chart(s, n, v2);
        clock_gettime(CLOCK_MONOTONIC, &to);
        assert(!g_muted);
        bool bad = strstr(written, "not understood");
        printf("%s\t%s\t%u\t%.0f ms\t%s\n", argv[i], v2 ? "v2" : "v3", objects, (double)(to.tv_sec - from.tv_sec) * 1e3 + (double)(to.tv_nsec - from.tv_nsec) / 1e6, bad ? "NOT UNDERSTOOD" : "read");
        for (int k = 0; k < damaged; k++) {
            // A piece of the chart, so that this stays quick: the start with the marker, and any place after it.
            size_t from = 120 + (size_t)rand_r(&seed) % (n > 400 ? n - 200 : 200), size = 4000 + (size_t)rand_r(&seed) % 60000;
            char *copy = malloc(n + 1);
            size_t head = n < 3000 ? n : 3000, tail = from >= n ? 0 : n - from < size ? n - from : size;
            memcpy(copy, s, head);
            if (head + tail > n) tail = n - head;
            memcpy(copy + head, s + from, tail);
            size_t m = head + tail;
            for (int hit = 1 + (int)(rand_r(&seed) % 12); hit--;) {
                size_t at = 60 + (size_t)rand_r(&seed) % (m > 120 ? m - 60 : 60);
                if (at >= m) continue;
                switch (rand_r(&seed) % 4) {
                    case 0: copy[at] = "{}[],:\"\\0-e."[rand_r(&seed) % 12]; break;
                    case 1: copy[at] = (char)rand_r(&seed); break;
                    case 2: for (size_t x = at; x < m && x < at + 12; x++) if (copy[x] >= '0' && copy[x] <= '9') copy[x] = '9'; break;
                    default: if (rand_r(&seed) % 8 == 0) m = at;
                }
            }
            if (m > 100) chart(copy, m, v2);
            free(copy);
        }
        free(s);
    }
    choose(""), assert(g_muted);
    free(made);
    printf("pass: %u charts read, %ld KB kept for the next one\n", reads, mapped >> 10);
    return 0;
}
