// AntiVertigo: a floor below you in every song, for environments that look bottomless.
// After AntiVertigo for Quest by RedBrumbler, kept by FrozenAlex (GPL-3.0, LICENSE.upstream), 502d00fe8eb51aeb529c631a6cf65ce7f8ad003b: src/VertigoPlatform.cpp. Three sizes instead of a page with four sliders.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"

ORB_CHOICE(size, "Size", 0, "7 x 12 m, with the lane", "4 x 4 m", "2 x 2 m")
ORB_CHOICE(shape, "Shape", 0, "Box", "Round")

#define METHODS(X) \
    X(primitive, "UnityEngine.GameObject", "CreatePrimitive", 1) X(go_tr, "UnityEngine.GameObject", "get_transform", 0) X(children, "UnityEngine.Component", "GetComponentsInChildren", 2) \
    X(all, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1) X(name, "UnityEngine.Object", "get_name", 0) X(paint, "UnityEngine.Renderer", "set_sharedMaterial", 1) X(remove, "UnityEngine.Object", "DestroyImmediate", 1) \
    X(at, "UnityEngine.Transform", "set_position_Injected", 1) X(scale, "UnityEngine.Transform", "set_localScale_Injected", 1)
#define CLASSES(X) X(renderer, "UnityEngine.MeshRenderer") X(collider, "UnityEngine.Collider") X(material, "UnityEngine.Material")
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
CLASSES(X)
#undef X

static void *type_object(BsClass *k) { return il2cpp_type_get_object(il2cpp_class_get_type(k)); }
static void *first(void *tr, BsClass *k) {
    void *all = BS_CODE(m_children, void *, void *, void *, bool)(tr, type_object(k), true, m_children);
    return all && BS_FIELD(int, all, 0x18) > 0 ? BS_FIELD(void *, all, 0x20) : NULL;
}
static void *dark_material(void) {
    static const char want[] = "DarkEnvironmentSimple";
    void *all = BS_CODE(m_all, void *, void *)(type_object(k_material), m_all);
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *one = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), *name = bs_alive(one) ? BS_CODE(m_name, void *, void *)(one, m_name) : NULL;
        if (!name || BS_FIELD(int, name, 0x10) != (int)sizeof(want) - 1) continue;
        size_t k = 0;
        while (k < sizeof(want) - 1 && BS_FIELD(uint16_t, name, 0x14 + 2 * k) == want[k]) k++;
        if (k == sizeof(want) - 1) return one;
    }
    return NULL;
}
static void *g_floor;  // It goes away with the song.
static void (*o_begin)(void *, BsMethod *);
static void hk_begin(void *self, BsMethod *method) {
    o_begin(self, method);
    if (bs_alive(g_floor)) return;
    enum { CYLINDER = 2, CUBE = 3 };
    static const struct { struct vec3 at, size; } place[] = { { { 0, -0.15f, 3 }, { 7, 0.2f, 12 } }, { { 0, -0.15f, 0 }, { 4, 0.2f, 4 } }, { { 0, -0.15f, 0 }, { 2, 0.2f, 2 } } };
    void *material = dark_material();
    if (!material) { bs_log("NOT SHOWN: the game's dark material is not there"); return; }  // Without it, the floor would be bright pink.
    void *go = ((void *(*)(int, BsMethod *))*(void *const *)m_primitive)(shape.now ? CYLINDER : CUBE, m_primitive), *tr = go ? BS_CODE(m_go_tr, void *, void *)(go, m_go_tr) : NULL;
    void *renderer = tr ? first(tr, k_renderer) : NULL, *collider = tr ? first(tr, k_collider) : NULL;
    if (!renderer) { bs_log("NOT SHOWN: no shape"); return; }
    if (collider) BS_CODE(m_remove, void, void *)(collider, m_remove);  // Nothing should touch it.
    struct vec3 at = place[size.now % 3].at, scale = place[size.now % 3].size;
    if (shape.now) scale.y /= 2;  // A cylinder is 2 m high.
    BS_CODE(m_paint, void, void *, void *)(renderer, material, m_paint);
    BS_CODE(m_scale, void, void *, struct vec3 *)(tr, &scale, m_scale), BS_CODE(m_at, void, void *, struct vec3 *)(tr, &at, m_at);
    g_floor = go, BS_KEEP(g_floor);
}

static bool start(void) {
    bool ok = bs_runtime_ready();
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
#define X(id, name) ok = ok && (k_##id = bs_class(name));
    CLASSES(X)
#undef X
    return ok && bs_hook("AudioTimeSyncController", "Start", 0, (void *)hk_begin, (void **)&o_begin);
}
ORB_MOD("AntiVertigo", start, &size, &shape)
