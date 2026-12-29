// TrickSaber: animate the model, never the hand, saber, blade markers or movement data.
// SPDX-License-Identifier: GPL-3.0-only
#include <math.h>
#include "orbeats_helpers.h"

enum { OFF, SPIN, THROW };
ORB_CHOICE(trick, "PS Move trigger (experimental)", OFF, "Off", "Spin", "Throw and return")

// PC TrickSaber SpinTrick (Toni Macaroni, MIT): signed rate and cubic input.
// Independent hand rates like Quest Lite, expressed in turns per second on PS4.
#define RATES "Normal", "Half", "Fast", "Reverse", "Reverse fast", "Disabled"
ORB_CHOICE(left_spin, "Left spin", 0, RATES)
ORB_CHOICE(right_spin, "Right spin", 0, RATES)
ORB_SWITCH(analog, "Spin speed follows pressure", false)
ORB_CHOICE(pull, "Trigger threshold", 0, "50%", "25%", "80%")
static float threshold(void) { return pull.now == 1 ? .25f : pull.now == 2 ? .8f : .5f; }
static float rate(int side, float value) {
    const float rates[] = {2, 1, 3, -2, -3, 0};
    unsigned setting = side ? right_spin.now : left_spin.now;
    float speed = setting < 6 ? rates[setting] : 0;
    return analog.now ? speed * value * value * value : speed;
}
#define METHODS(X) \
    X(trigger, "PSVRHelper", "GetTriggerValue", 1) \
    X(frame, "UnityEngine.Time", "get_frameCount", 0) \
    X(delta, "UnityEngine.Time", "get_deltaTime", 0) \
    X(id, "UnityEngine.Object", "GetInstanceID", 0) \
    X(active, "UnityEngine.Behaviour", "get_isActiveAndEnabled", 0) \
    X(parent, "UnityEngine.Component", "GetComponentInParent", 2) \
    X(descendant, "UnityEngine.Component", "GetComponentInChildren", 2) \
    X(transform, "UnityEngine.Component", "get_transform", 0) \
    X(child, "UnityEngine.Transform", "IsChildOf", 1) \
    X(local, "UnityEngine.Transform", "GetLocalPositionAndRotation", 2) \
    X(place, "UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2)
#define FIELDS(X) \
    X(devices, "PSVRHelper", "_psvrDeviceManager") \
    X(input, "PSVRHelper", "_hasInputFocus") \
    X(vr, "PSVRHelper", "_hasVrFocus") \
    X(left, "SaberManager", "_leftSaber") \
    X(right, "SaberManager", "_rightSaber") \
    X(trail, "SaberModelController", "_saberTrail") \
    X(top, "Saber", "_saberBladeTopTransform") \
    X(bottom, "Saber", "_saberBladeBottomTransform") \
    X(handle, "Saber", "_handleTransform")
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
static BsClass *k_model, *k_saber;
#define STATIC(id, ret) ((ret (*)(const void *))*(void *const *)m_##id)(m_##id)
static int instance(void *obj) { return bs_alive(obj) ? BS_CODE(m_id, int, void *)(obj, m_id) : 0; }
static bool active(void *obj) { return bs_alive(obj) && BS_CODE(m_active, bool, void *)(obj, m_active); }
static void *transform(void *obj) { return BS_CODE(m_transform, void *, void *)(obj, m_transform); }
static void *ancestor(void *obj, BsClass *cls) {
    void *type = il2cpp_class_get_type(cls);
    void *managed = type ? il2cpp_type_get_object(type) : NULL;
    return managed ? BS_CODE(m_parent, void *, void *, void *, bool)(obj, managed, true, m_parent) : NULL;
}
static bool under(void *obj, void *root) { return obj == root || BS_CODE(m_child, bool, void *, void *)(obj, root, m_child); }

// Keep IDs, not managed pointers, across callbacks. Stock trails run after both Updates.
static void custom_trails(void *manager, bool disabling);
static void (*o_manager_disable)(void *, BsMethod *);
static struct { int frame; bool seen; float value[2]; } input;
static struct { int frame; bool seen; int id[2]; } sabers;
static void (*o_input)(void *, BsMethod *), (*o_sabers)(void *, BsMethod *), (*o_late)(void *, BsMethod *), (*o_disable)(void *, BsMethod *);
static void hk_input(void *self, BsMethod *method) {
    o_input(self, method);
    if (trick.now == OFF) return;
    int frame = STATIC(frame, int);
    bool duplicate = input.seen && input.frame == frame;
    input.frame = frame, input.seen = true;
    input.value[0] = input.value[1] = -1;
    if (duplicate || !active(self) || !BS_FIELD(void *, self, f_devices) || !BS_FIELD(bool, self, f_input) || !BS_FIELD(bool, self, f_vr)) return;
    // XRNode.LeftHand / RightHand, as in Saber Offset. PSVRHelper maps these to Move devices; no guessed button masks.
    for (int i = 0; i < 2; i++) input.value[i] = BS_CODE(m_trigger, float, void *, int)(self, 4 + i, m_trigger);
}
static void hk_sabers(void *self, BsMethod *method) {
    o_sabers(self, method);
    int frame = STATIC(frame, int);
    bool duplicate = sabers.seen && sabers.frame == frame;
    sabers.frame = frame, sabers.seen = true;
    sabers.id[0] = sabers.id[1] = 0;
    if (duplicate || !active(self)) return;
    sabers.id[0] = instance(BS_FIELD(void *, self, f_left));
    sabers.id[1] = instance(BS_FIELD(void *, self, f_right));
    custom_trails(self, false);
}
static void hk_manager_disable(void *self, BsMethod *method) {
    custom_trails(self, true);
    o_manager_disable(self, method);
}

struct pose { struct vec3 p; struct quat q; };
struct hand {
    int trail, saber, model, frame, mode;
    float turns;
    struct pose base, written;
};
static struct hand hands[2];
static bool valid(struct pose a) {
    struct quat q = a.q;
    return isfinite(a.p.x) && isfinite(a.p.y) && isfinite(a.p.z) && fabsf(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w - 1) < 0.001f;
}
static bool same_position(struct vec3 a, struct vec3 b) {
    return fabsf(a.x-b.x) < 1e-5f && fabsf(a.y-b.y) < 1e-5f && fabsf(a.z-b.z) < 1e-5f;
}
static bool same_rotation(struct quat a, struct quat b) {
    float s = a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w < 0 ? -1 : 1;
    return fabsf(a.x-s*b.x) < 1e-5f && fabsf(a.y-s*b.y) < 1e-5f && fabsf(a.z-s*b.z) < 1e-5f && fabsf(a.w-s*b.w) < 1e-5f;
}
static bool same(struct pose a, struct pose b) { return same_position(a.p, b.p) && same_rotation(a.q, b.q); }
static struct pose moved(struct hand *h) {
    struct pose a = h->base;
    struct quat q = a.q;
    float angle = h->turns * 3.14159265f, s = sinf(angle), c = cosf(angle);
    a.q = (struct quat){ q.x*c + q.w*s, q.y*c + q.z*s, q.z*c - q.y*s, q.w*c - q.x*s };
    if (h->mode == THROW) {  // One turn out along the resting blade, backwards on release. Always relative to the hand.
        float d = 0.45f * h->turns;
        a.p.x += d * 2 * (q.x*q.z + q.w*q.y);
        a.p.y += d * 2 * (q.y*q.z - q.w*q.x);
        a.p.z += d * (1 - 2 * (q.x*q.x + q.y*q.y));
    }
    return a;
}
static void place(void *tr, struct pose a) { BS_CODE(m_place, void, void *, struct vec3 *, struct quat *)(tr, &a.p, &a.q, m_place); }

// Only a model owning this exact trail, strictly below a saber, with all three gameplay markers outside its subtree.
static void *cosmetic(void *model, void *saber, void *trail) {
    if (!bs_alive(model) || !bs_alive(saber) || BS_FIELD(void *, model, f_trail) != trail) return NULL;
    void *tr = transform(model), *root = transform(saber);
    if (!bs_alive(tr) || !bs_alive(root) || tr == root || !under(tr, root)) return NULL;
    int fields[] = { f_top, f_bottom, f_handle };
    for (int i = 0; i < 3; i++) {
        void *marker = BS_FIELD(void *, saber, fields[i]);
        if (!bs_alive(marker) || under(marker, tr)) return NULL;
    }
    return tr;
}
static bool idle(bool disabling) {
    return !hands[0].trail && !hands[1].trail && (disabling || trick.now == OFF || (input.value[0] < threshold() && input.value[1] < threshold()));
}
static void animate(void *trail, bool disabling, bool custom) {
    if (idle(disabling)) return;
    int id = instance(trail);
    if (!id) return;
    struct hand *h = hands[0].trail == id ? &hands[0] : hands[1].trail == id ? &hands[1] : NULL;
    if (disabling && !h) return;
    void *model = ancestor(trail, k_model), *saber = ancestor(trail, k_saber);
    void *tr = cosmetic(model, saber, trail);
    int sid = instance(saber), mid = instance(tr);
    if (!tr || !sid || !mid || (h && (h->saber != sid || h->model != mid))) {
        if (h) *h = (struct hand){0};
        return;
    }
    struct pose now = {0};
    BS_CODE(m_local, void, void *, struct vec3 *, struct quat *)(tr, &now.p, &now.q, m_local);
    if (!valid(now)) {
        if (h) *h = (struct hand){0};
        return;
    }
    if (h && !same(now, h->written)) {  // Give back only the part that still belongs to us.
        struct pose restored = now;
        if (same_position(now.p, h->written.p)) restored.p = h->base.p;
        if (same_rotation(now.q, h->written.q)) restored.q = h->base.q;
        if (!same(now, restored)) place(tr, restored);
        *h = (struct hand){0};
        return;
    }
    int frame = STATIC(frame, int), side = sid == sabers.id[1];
    float dt = STATIC(delta, float), value = input.value[side];
    // A manager can update just before PSVRHelper. Only that path may use the
    // preceding frame's sample; a stopped input stream cannot sustain a trick.
    bool fresh = input.frame == frame || (custom && (unsigned)frame - (unsigned)input.frame == 1);
    bool ready = !disabling && (trick.now == SPIN || trick.now == THROW) && (custom ? active(model) : active(trail)) && active(saber)
        && sabers.seen && sabers.frame == frame && sabers.id[side] == sid && sabers.id[0] != sabers.id[1]
        && input.seen && fresh && value >= 0 && value <= 1 && dt > 0 && dt <= .1f;
    if (trick.now == SPIN && (value < threshold() || !rate(side, value))) ready = false;
    if (h && (!ready || h != &hands[side] || trick.now != h->mode)) {
        place(tr, h->base);
        *h = (struct hand){0};
        return;
    }
    if (!ready) return;
    if (!h) {
        h = &hands[side];
        if (value < threshold() || h->trail) return;
        static unsigned started;
        if (started < 4) { ++started; bs_log("started %s on hand %d, %s trail", trick.now == SPIN ? "spin" : "throw", side, custom ? "disabled" : "active"); }
        *h = (struct hand){ .trail = id, .saber = sid, .model = mid, .mode = trick.now, .base = now };
    } else if (h->frame == frame) return;
    h->frame = frame;
    if (h->mode == SPIN) {
        h->turns += dt * rate(side, value);
        if (h->turns >= 1) h->turns -= 1;
        if (h->turns < 0) h->turns += 1;
    } else {
        h->turns += dt * (value >= threshold() ? 4 : -6);
        if (h->turns > 1) h->turns = 1;
        if (h->turns <= 0) {
            place(tr, h->base);
            *h = (struct hand){0};
            return;
        }
    }
    h->written = moved(h);
    if (!same(now, h->written)) place(tr, h->written);
}
// Custom Models disables the stock SaberTrail when the model supplies effects.
// That disables LateUpdate too. Resolve the exact model from this frame's saber
// and retain the same hierarchy, blade marker and pose ownership checks.
static void custom_trails(void *manager, bool disabling) {
    if (idle(disabling)) return;
    void *type = il2cpp_class_get_type(k_model);
    void *managed = type ? il2cpp_type_get_object(type) : NULL;
    if (!managed) return;
    for (int side = 0; side < 2; ++side) {
        void *saber = BS_FIELD(void *, manager, side ? f_right : f_left);
        if (!bs_alive(saber)) continue;
        void *model = BS_CODE(m_descendant, void *, void *, void *, bool)(saber, managed, true, m_descendant);
        if (!bs_alive(model)) continue;
        void *trail = BS_FIELD(void *, model, f_trail);
        if (!bs_alive(trail) || active(trail) || ancestor(trail, k_saber) != saber || ancestor(trail, k_model) != model) continue;
        animate(trail, disabling, true);
    }
}
static void hk_late(void *self, BsMethod *method) {
    o_late(self, method);
    animate(self, false, false);
}
static void hk_disable(void *self, BsMethod *method) {
    animate(self, true, false);
    o_disable(self, method);
}
static bool install_hooks(void) {
    if (!bs_hook("SaberTrail", "OnDisable", 0, (void *)hk_disable, (void **)&o_disable)
        || !bs_hook("PSVRHelper", "Update", 0, (void *)hk_input, (void **)&o_input)
        || !bs_hook("SaberManager", "Update", 0, (void *)hk_sabers, (void **)&o_sabers)
        || !bs_hook("SaberTrail", "LateUpdate", 0, (void *)hk_late, (void **)&o_late)) return false;
    // On PS4 2.04 this is a short jump stub. Don't bypass the loader's relocation
    // checks: inactive trails can also restore on the next manager update.
    if (!bs_hook("SaberManager", "OnDisable", 0, (void *)hk_manager_disable, (void **)&o_manager_disable))
        bs_log("manager cleanup unavailable; using update and trail cleanup");
    return true;
}
static bool start(void) {
    if (!bs_runtime_ready() || !(k_model = bs_class("SaberModelController")) || !(k_saber = bs_class("Saber"))) return false;
#define X(id, cls, name, argc) if (!(m_##id = bs_method(cls, name, argc))) return false;
    METHODS(X)
#undef X
#define X(id, cls, name) if ((f_##id = bs_field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
    return install_hooks();
}
ORB_MOD("TrickSaber", start, &trick, &left_spin, &right_spin, &analog, &pull)
