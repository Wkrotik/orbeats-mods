// BombNoteControllerInit adapted from FrozenAlex/bomb-qolorer v0.2.1 (TheZipCreator)
// src/main.cpp f817505803360b56d8b926da8519584e6e33f4fe. SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"
ORB_CHOICE(tint, "Bomb color", 0, "Original", "Amber", "Mint", "Violet", "Pink", "Your own")
ORB_COLOR(own, "Your own color", 0xFF8800)
enum { OWN = 5 };
struct color { float r, g, b, a; };
static const struct color palette[] = {{0}, {.9f,.38f,.03f,1}, {.05f,.7f,.42f,1}, {.36f,.12f,.85f,1}, {.88f,.09f,.34f,1}};
static struct color chosen(int choice) { return choice == OWN ? (struct color){ orb_part(&own, 0), orb_part(&own, 1), orb_part(&own, 2), 1 } : palette[choice]; }
static const char *keys[] = {"_SimpleColor", "_Color"};
#define METHODS(X) \
    X(renderer, "UnityEngine.Component", "GetComponentInChildren", 2) \
    X(materials, "UnityEngine.Renderer", "get_materials", 0) \
    X(property, "UnityEngine.Shader", "PropertyToID", 1) \
    X(has, "UnityEngine.Material", "HasVectorImpl", 1) \
    X(read, "UnityEngine.Material", "GetColorImpl_Injected", 2) \
    X(write, "UnityEngine.Material", "SetColorImpl_Injected", 2) \
    X(instance, "UnityEngine.Object", "GetInstanceID", 0)
#define X(id, cls, name, n) static BsMethod *m_##id;
METHODS(X)
#undef X
static BsClass *renderer;
static int properties[2];
static bool ready;
// Pooled bombs can return after a setting change. Retain values, never Unity pointers.
struct saved { int id; struct color before, applied; };
static struct saved history[2][512];
static void paint(void *material, int index, int choice) {
    int prop = properties[index];
    if (!BS_CODE(m_has, bool, void *, int)(material, prop, m_has)) return;
    int id = BS_CODE(m_instance, int, void *)(material, m_instance);
    if (!id) return;
    struct saved *slot = NULL;
    for (unsigned i = 0; i < 512; ++i) {
        struct saved *s = &history[index][i];
        if (s->id == id) { slot = s; break; }
        if (!s->id && !slot) slot = s;
    }
    if (!slot || (!slot->id && !choice)) return;
    struct color current;
    BS_CODE(m_read, void, void *, int, struct color *)(material, prop, &current, m_read);
    if (!slot->id || memcmp(&current, &slot->applied, sizeof(current))) {
        slot->before = current;  // Respect changes made by the game or another mod.
        if (!choice) { slot->id = 0; return; }
    }
    struct color next = choice ? chosen(choice) : slot->before;
    slot->id = choice ? id : 0;
    BS_CODE(m_write, void, void *, int, struct color *)(material, prop, &next, m_write);
    if (choice) BS_CODE(m_read, void, void *, int, struct color *)(material, prop, &slot->applied, m_read);
}
static void (*original)(void *, void *, void *, BsMethod *);
static void init(void *self, void *data, void *spawn, BsMethod *method) {
    original(self, data, spawn, method);
    int choice = tint.now;
    if ((!choice && !ready) || choice < 0 || choice > OWN || !bs_alive(self)) return;
    if (!ready) {
        for (int i = 0; i < 2; ++i) {
            void *key = il2cpp_string_new(keys[i]);
            if (!key) return;
            properties[i] = BS_CODE(m_property, int, void *)(key, m_property);
        }
        ready = true;
    }
    void *type = il2cpp_class_get_type(renderer);
    void *managed = type ? il2cpp_type_get_object(type) : NULL;
    if (!managed) return;
    void *r = BS_CODE(m_renderer, void *, void *, void *, bool)(self, managed, false, m_renderer);
    if (!bs_alive(r)) return;
    void *array = BS_CODE(m_materials, void *, void *)(r, m_materials);
    if (!array) return;
    uintptr_t count = BS_FIELD(uintptr_t, array, 0x18);
    if (count > 32) return;
    for (uintptr_t i = 0; i < count; ++i) {
        void *m = BS_FIELD(void *, array, 0x20 + sizeof(void *) * i);
        if (bs_alive(m)) for (int j = 0; j < 2; ++j) paint(m, j, choice);
    }
}
static bool start(void) {
    if (!bs_runtime_ready() || !(renderer = bs_class("UnityEngine.Renderer"))) return false;
#define X(id, cls, name, n) if (!(m_##id = bs_method(cls, name, n))) return false;
    METHODS(X)
#undef X
    return bs_hook("BombNoteController", "Init", 2, (void *)init, (void **)&original);
}
ORB_MOD("Bomb Qolorer", start, &tint, &own)
