// SmoothedController: steadier pointers in the menus. The sabers in songs are never touched.
// After SmoothedController for Quest (GPL-3.0, LICENSE.upstream), src/hooks/VRController.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#include "smoothing.h"

#define STEPS "Off", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15"
ORB_SWITCH(enabled, "Smooth the pointers in menus", true)
ORB_CHOICE(position, "Movement", 3, STEPS, "16", "17", "18", "19", "20")
ORB_CHOICE(rotation, "Turning", 12, STEPS, "16", "17", "18", "19", "20")
ORB_CHOICE(threshold, "Hold still below", 6, "Off", "1°", "2°", "3°", "4°", "5°", "6°", "7°", "8°", "9°", "10°", "11°", "12°", "13°", "14°", "15°")

static struct seen { void *controller; bool pointer; struct smoothing state; } g_seen[8];
static int g_next;
static const void *m_name, *m_tr, *m_get_p, *m_get_q, *m_set, *m_delta;
static void (*o_update)(void *, const void *), (*o_enable)(void *, const void *), (*o_disable)(void *, const void *);

static void forget(void *controller) { for (int i = 0; i < 8; i++) if (g_seen[i].controller == controller) g_seen[i].controller = NULL; }
static bool is_pointer(void *controller) {  // ControllerLeft and ControllerRight. In songs they are LeftSaber and RightSaber.
    void *name = ORB_CODE(m_name, void *, void *)(controller, m_name);
    return name && ORB_FIELD(int, name, 0x10) > 0 && ORB_FIELD(uint16_t, name, 0x14) == 'C';
}
static void hk_enable(void *self, const void *method) { forget(self), o_enable(self, method); }  // The game's OnEnable calls Update.
static void hk_disable(void *self, const void *method) { forget(self), o_disable(self, method); }
static void hk_update(void *self, const void *method) {
    o_update(self, method);
    if (!orb_on(&enabled)) { forget(self); return; }
    if (!self || !ORB_FIELD(void *, self, 0x10)) return;
    struct seen *s = NULL;
    for (int i = 0; i < 8; i++) if (g_seen[i].controller == self) s = &g_seen[i];
    if (!s) s = &g_seen[g_next++ % 8], *s = (struct seen){ .controller = self, .pointer = is_pointer(self) };
    if (!s->pointer) return;
    void *tr = ORB_CODE(m_tr, void *, void *)(self, m_tr);
    if (!tr) return;
    struct vec3 p;
    struct quat q;
    ORB_CODE(m_get_p, void, void *, struct vec3 *)(tr, &p, m_get_p);
    ORB_CODE(m_get_q, void, void *, struct quat *)(tr, &q, m_get_q);
    const int changed = smooth(&s->state, p, q, (struct smoothing_settings){ (float)position.now, (float)rotation.now, (float)threshold.now }, ((float (*)(const void *))*(void *const *)m_delta)(m_delta));
    if (changed) ORB_CODE(m_set, void, void *, struct vec3 *, struct quat *)(tr, changed & MOVE ? &s->state.p : &p, changed & TURN ? &s->state.q : &q, m_set);
}

static bool start(void) {
    return (m_name = orb->method("UnityEngine.Object", "get_name", 0)) && (m_tr = orb->method("UnityEngine.Component", "get_transform", 0))
        && (m_get_p = orb->method("UnityEngine.Transform", "get_localPosition_Injected", 1)) && (m_get_q = orb->method("UnityEngine.Transform", "get_localRotation_Injected", 1))
        && (m_set = orb->method("UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2)) && (m_delta = orb->method("UnityEngine.Time", "get_unscaledDeltaTime", 0))
        && orb->hook("VRController", "OnEnable", 0, (void *)hk_enable, (void **)&o_enable) && orb->hook("VRController", "OnDisable", 0, (void *)hk_disable, (void **)&o_disable)
        && orb->hook("VRController", "Update", 0, (void *)hk_update, (void **)&o_update);
}
ORB_MOD("SmoothedController", start, &enabled, &position, &rotation, &threshold)
