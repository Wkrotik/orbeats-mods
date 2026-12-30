// TrickSaber: animate the model and its trail, never the hand, saber, blade markers or what a cut is judged by.
// SPDX-License-Identifier: GPL-3.0-only
#include <math.h>
#include "orbeats_helpers.h"
#include "orbeats_player.h"
#include "orbeats_room.h"

enum { OFF, SPIN, THROW };
ORB_CHOICE(trick, "PS Move trigger (experimental)", OFF, "Off", "Spin", "Throw and return")

// PC TrickSaber SpinTrick (Toni Macaroni, MIT): signed rate and cubic input.
// Independent hand rates like Quest Lite, expressed in turns per second on PS4.
ORB_NUMBER(left_turns, "Left: turns a second", 20, -60, 60, 5, 1, "")
ORB_NUMBER(right_turns, "Right: turns a second", 20, -60, 60, 5, 1, "")
ORB_SWITCH(analog, "Spin speed follows pressure", false)
ORB_NUMBER(trigger_from, "Trigger counts from", 50, 10, 90, 5, 0, "%")
ORB_NUMBER(out_speed, "Throw: speed", 100, 20, 400, 10, 0, "%")
ORB_NUMBER(back_speed, "Throw: speed of the way back", 100, 20, 400, 10, 0, "%")
ORB_NUMBER(out_turn, "Throw: spinning", 100, 0, 400, 10, 0, "%")
ORB_MORE(&out_speed.option, &back_speed.option, &out_turn.option)
static float threshold(void) { return orb_number(&trigger_from) / 100; }
static float rate(int side, float value) {
    const float speed = orb_number(side ? &right_turns : &left_turns);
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
    X(world_p, "UnityEngine.Transform", "get_position_Injected", 1) \
    X(world_q, "UnityEngine.Transform", "get_rotation_Injected", 1) \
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
    X(handle, "Saber", "_handleTransform") \
    X(moves, "SaberTrail", "_movementData") \
    X(moves_all, "SaberMovementData", "_data") \
    X(moves_next, "SaberMovementData", "_nextAddIndex") \
    X(move_top, "BladeMovementDataElement", "topPos") \
    X(move_bottom, "BladeMovementDataElement", "bottomPos")
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
static BsClass *k_model, *k_saber, *k_moves;
static int move_size;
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

struct pose { struct vec3 p; struct quat q; };
enum { OUT, BACK, CATCH };
struct hand {
    int trail, saber, model, frame, mode;
    float turns;  // Of a spin, or of a thrown saber since it left the hand.
    bool thrown;
    int leg;      // Of a throw: OUT, BACK or CATCH.
    float rate, caught, catching;  // Turns per second; how much of the last part is over, and how long that part is.
    struct vec3 speed;
    struct pose fly, from;         // Where a thrown saber is without its turns, and where the last part began. As seen from where the map has the player.
    struct pose base, written;
    struct pose turn;  // From where the hand has a point of the saber to where it is shown, in the world.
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
static struct quat times(struct quat a, struct quat b) {
    return (struct quat){ a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y, a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x, a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w, a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z };
}
static struct vec3 put(struct pose a, struct vec3 v) {
    struct quat r = times(times(a.q, (struct quat){ v.x, v.y, v.z, 0 }), (struct quat){ -a.q.x, -a.q.y, -a.q.z, a.q.w });
    return (struct vec3){ a.p.x + r.x, a.p.y + r.y, a.p.z + r.z };
}
static struct pose join(struct pose a, struct pose b) { return (struct pose){ put(a, b.p), times(a.q, b.q) }; }
static struct pose back(struct pose a) {
    struct quat q = { -a.q.x, -a.q.y, -a.q.z, a.q.w };
    return (struct pose){ put((struct pose){ .q = q }, (struct vec3){ -a.p.x, -a.p.y, -a.p.z }), q };
}
static struct quat whole_turn(struct quat q) {  // Rounding would grow from frame to frame.
    const float n = sqrtf(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w);
    return n > .01f ? (struct quat){ q.x/n, q.y/n, q.z/n, q.w/n } : q;
}
static struct quat about_x(struct quat q, float turns) {
    const float angle = turns * 3.14159265f, s = sinf(angle), c = cosf(angle);
    return (struct quat){ q.x*c + q.w*s, q.y*c + q.z*s, q.z*c - q.y*s, q.w*c - q.x*s };
}
static struct pose world_of(void *tr) {
    struct pose a = {0};
    BS_CODE(m_world_p, void, void *, struct vec3 *)(tr, &a.p, m_world_p);
    BS_CODE(m_world_q, void, void *, struct quat *)(tr, &a.q, m_world_q);
    return a;
}

// PC TrickSaber ThrowTrick and MovementController (Toni Macaroni, MIT): the saber leaves with three times the speed the hand had over the last frames.
enum { SPEEDS = 5 };
static struct { bool known; struct pose at; struct vec3 speed[SPEEDS]; int next; float over; } g_move[2];
static struct pose g_player = { .q = { 0, 0, 0, 1 } };  // Where a map has moved the player.
static void watch(void *manager, bool usable) {
    static int seen;
    if (!usable || trick.now != THROW) { memset(g_move, 0, sizeof(g_move)); return; }
    const int id = instance(manager);
    if (id != seen) seen = id, player_song();
    void *root = player_root();
    g_player = root ? world_of(root) : (struct pose){ .q = { 0, 0, 0, 1 } };
    if (!valid(g_player)) g_player = (struct pose){ .q = { 0, 0, 0, 1 } };
    const float dt = STATIC(delta, float);
    for (int i = 0; i < 2; i++) {
        void *saber = BS_FIELD(void *, manager, i ? f_right : f_left);
        const struct pose now = bs_alive(saber) ? join(back(g_player), world_of(transform(saber))) : (struct pose){0};
        if (!valid(now) || !(dt > 0 && dt <= .1f)) { memset(&g_move[i], 0, sizeof(g_move[i])); continue; }
        if (g_move[i].known) {
            const struct pose old = g_move[i].at;
            g_move[i].speed[g_move[i].next++ % SPEEDS] = (struct vec3){ (now.p.x - old.p.x) / dt, (now.p.y - old.p.y) / dt, (now.p.z - old.p.z) / dt };
            const struct quat turn = times(now.q, (struct quat){ -old.q.x, -old.q.y, -old.q.z, old.q.w });
            g_move[i].over = turn.w < 0 ? -turn.x : turn.x;  // Above zero: the tip goes forwards and down.
        }
        g_move[i].at = now, g_move[i].known = true;
    }
}
static void throw_start(struct hand *h, int side, struct pose hand) {
    struct vec3 v = {0};
    for (int i = 0; i < SPEEDS; i++) v.x += g_move[side].speed[i].x / SPEEDS, v.y += g_move[side].speed[i].y / SPEEDS, v.z += g_move[side].speed[i].z / SPEEDS;
    const float push = orb_number(&out_speed) / 100;
    h->leg = OUT, h->fly = hand, h->speed = (struct vec3){ 3 * v.x * push, 3 * v.y * push, 3 * v.z * push };
    // The original pushes once with 150 times the speed, for one of 90 steps per second. Quest Lite has a slowest turn: half of one per second.
    const float turn = fmaxf(sqrtf(v.x*v.x + v.y*v.y + v.z*v.z) * 150 / 90 / 6.2831853f, .5f);
    h->rate = (g_move[side].over > 0 ? turn : -turn) * orb_number(&out_turn) / 100;
}
// One frame of a throw. `hand` is where the saber would be in the hand. False: it is there again.
static bool throw_step(struct hand *h, struct pose hand, float dt, bool held, struct pose *shown) {
    if (h->leg == OUT && !held) h->leg = BACK, h->rate += (h->rate < 0 ? -10 : 10) / 6.2831853f * orb_number(&out_turn) / 100;
    struct vec3 *p = &h->fly.p, way = { hand.p.x - p->x, hand.p.y - p->y, hand.p.z - p->z };
    const float far = sqrtf(way.x*way.x + way.y*way.y + way.z*way.z);
    if (h->leg == BACK && far < 1) {  // The original lets go of the flight 30 cm before the hand, with a jump. This turns it into the hand instead.
        h->leg = CATCH, h->from = (struct pose){ *p, about_x(h->fly.q, h->turns) }, h->caught = 0;
        h->catching = fminf(fmaxf(far / 10, .06f), .12f);
    }
    if (h->leg == CATCH) {
        h->caught += dt / h->catching;
        if (h->caught >= 1) return false;
        const float t = h->caught, u = t * t * (3 - 2 * t);
        struct quat a = h->from.q, b = hand.q;
        const float s = a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w < 0 ? -u : u;
        struct quat q = { a.x*(1-u) + b.x*s, a.y*(1-u) + b.y*s, a.z*(1-u) + b.z*s, a.w*(1-u) + b.w*s };
        struct vec3 f = h->from.p;
        *shown = (struct pose){ { f.x + (hand.p.x - f.x) * t, f.y + (hand.p.y - f.y) * t, f.z + (hand.p.z - f.z) * t }, whole_turn(q) };
        return true;
    }
    if (h->leg == BACK) {
        const float step = fminf(fminf(10 * far, 200) * dt * orb_number(&back_speed) / 100, far) / far;
        p->x += way.x * step, p->y += way.y * step, p->z += way.z * step;
    } else if (far < 60) p->x += h->speed.x * dt, p->y += h->speed.y * dt, p->z += h->speed.z * dt;
    h->turns += h->rate * dt, h->turns -= floorf(h->turns);
    *shown = (struct pose){ *p, about_x(h->fly.q, h->turns) };
    return true;
}

// Keep IDs, not managed pointers, across callbacks. Trails and effects are drawn after both Updates.
static void models(void *manager, bool disabling);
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
    if (trick.now != OFF && of_other(self)) return;
    int frame = STATIC(frame, int);
    bool duplicate = sabers.seen && sabers.frame == frame;
    sabers.frame = frame, sabers.seen = true;
    sabers.id[0] = sabers.id[1] = 0;
    if (!duplicate && active(self)) {
        sabers.id[0] = instance(BS_FIELD(void *, self, f_left));
        sabers.id[1] = instance(BS_FIELD(void *, self, f_right));
    }
    watch(self, sabers.id[0] && sabers.id[1]);
    models(self, false);
}
static void hk_manager_disable(void *self, BsMethod *method) {
    if (!of_other(self)) models(self, true);
    o_manager_disable(self, method);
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
static void animate(void *trail, bool disabling) {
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
    // The manager can update just before PSVRHelper, so the preceding frame's sample
    // is fine. A stopped input stream cannot sustain a trick.
    bool fresh = (unsigned)frame - (unsigned)input.frame <= 1;
    bool ready = !disabling && (trick.now == SPIN || trick.now == THROW) && active(model) && active(saber)
        && sabers.seen && sabers.frame == frame && sabers.id[side] == sid && sabers.id[0] != sabers.id[1]
        && input.seen && fresh && value >= 0 && value <= 1 && dt > 0 && dt <= .1f;
    bool wanted = value >= threshold() && (trick.now != SPIN || rate(side, value));
    if (h && (!ready || h != &hands[side] || trick.now != h->mode)) {
        place(tr, h->base);
        *h = (struct hand){0};
        return;
    }
    if (!ready) return;
    if (!h) {
        h = &hands[side];
        if (!wanted || h->trail) return;
        static unsigned started;
        if (started < 4) { ++started; bs_log("started %s on hand %d, %s trail", trick.now == SPIN ? "spin" : "throw", side, active(trail) ? "active" : "disabled"); }
        *h = (struct hand){ .trail = id, .saber = sid, .model = mid, .mode = trick.now, .base = now };
    } else if (h->frame == frame) return;
    h->frame = frame;
    const struct pose world = world_of(tr);
    struct pose above = { .q = whole_turn(times(world.q, back(now).q)) }, shown;
    const struct vec3 inside = put(above, now.p);
    above.p = (struct vec3){ world.p.x - inside.x, world.p.y - inside.y, world.p.z - inside.z };
    const struct pose rest = join(above, h->base);  // Where the hand has the model.
    if (h->mode == THROW) {
        const struct pose hand = join(back(g_player), rest);
        if (!h->thrown) h->thrown = true, throw_start(h, side, hand);
        if (!valid(hand) || !throw_step(h, hand, dt, value >= threshold(), &shown)) {
            place(tr, h->base);
            *h = (struct hand){0};
            return;
        }
        shown = join(g_player, shown);
        h->written = join(back(above), shown), h->written.q = whole_turn(h->written.q);
    } else if (!wanted) {  // Back the shorter way, as on PC. A jump would show in the trail.
        float home = h->turns > .5f ? 1 : 0;
        h->turns += (home - h->turns) * fminf(1, dt * 20);
        if (fabsf(home - h->turns) < 5 / 360.f) {
            place(tr, h->base);
            *h = (struct hand){0};
            return;
        }
    } else {
        h->turns += dt * rate(side, value);
        if (h->turns >= 1) h->turns -= 1;
        if (h->turns < 0) h->turns += 1;
    }
    if (h->mode == SPIN) h->written = (struct pose){ h->base.p, about_x(h->base.q, h->turns) }, shown = join(above, h->written);
    if (!valid(h->written)) h->written = h->base, shown = rest;
    if (!same(now, h->written)) place(tr, h->written);
    h->turn = join(shown, back(rest));
    if (!valid(h->turn)) h->turn = (struct pose){ .q = { 0, 0, 0, 1 } };
}
// Resolve the exact model from this frame's sabers. Before any LateUpdate, so that
// the trails and effects of Custom Models start from where the model is shown.
static void models(void *manager, bool disabling) {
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
        if (!bs_alive(trail) || ancestor(trail, k_saber) != saber || ancestor(trail, k_model) != model) continue;
        animate(trail, disabling);
    }
}
static void hk_late(void *self, BsMethod *method) {
    struct hand *h = NULL;
    if (hands[0].trail || hands[1].trail) {
        int id = instance(self), frame = STATIC(frame, int);
        for (int i = 0; i < 2 && id; i++) if (hands[i].trail == id) h = &hands[i];
        if (h && (h->frame != frame || sabers.frame != frame)) animate(self, true), h = NULL;  // The manager has stopped.
    }
    // The game's trail follows the newest place of the blade. Cuts are judged by the same data, so it is moved only while the trail reads it.
    void *data = h ? BS_FIELD(void *, self, f_moves) : NULL;
    void *all = data && BS_FIELD(BsClass *, data, 0) == k_moves ? BS_FIELD(void *, data, f_moves_all) : NULL;
    int count = all ? BS_FIELD(int, all, 0x18) : 0, last = count ? BS_FIELD(int, data, f_moves_next) - 1 : 0;
    if (last < 0) last += count;
    if (last >= count || last < 0 || move_size < 24) { o_late(self, method); return; }
    char *newest = (char *)all + 0x20 + (size_t)last * (size_t)move_size - 16;  // Offsets of a struct count its object header.
    struct vec3 *top = (void *)(newest + f_move_top), *bottom = (void *)(newest + f_move_bottom), hand[2] = { *top, *bottom };
    *top = put(h->turn, hand[0]), *bottom = put(h->turn, hand[1]);
    o_late(self, method);
    *top = hand[0], *bottom = hand[1];
}
static void hk_disable(void *self, BsMethod *method) {
    animate(self, true);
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
    if (!bs_runtime_ready() || !(k_model = bs_class("SaberModelController")) || !(k_saber = bs_class("Saber")) || !(k_moves = bs_class("SaberMovementData"))) return false;
    BsClass *move = bs_class("BladeMovementDataElement");
    if (!move) return false;
    move_size = il2cpp_class_instance_size(move) - 16;
#define X(id, cls, name, argc) if (!(m_##id = bs_method(cls, name, argc))) return false;
    METHODS(X)
#undef X
#define X(id, cls, name) if ((f_##id = bs_field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
    if (!room_ready()) bs_log("cannot tell the sabers of other players from yours");
    if (!player_ready()) bs_log("a thrown saber stays behind when a map moves the player");
    return install_hooks();
}
ORB_MOD("TrickSaber", start, &trick, &left_turns.option, &right_turns.option, &analog, &trigger_from.option)
