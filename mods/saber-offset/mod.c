// Saber Offset: moves and turns the sabers in your hands, like EasyOffset by Reezonate does on a PC. All of this is written for the PS4.
// SPDX-License-Identifier: GPL-3.0-only
#include <math.h>
#include "orbeats_mod.h"

#define CENTIMETRES \
    "-20 cm", "-19.5 cm", "-19 cm", "-18.5 cm", "-18 cm", "-17.5 cm", "-17 cm", "-16.5 cm", "-16 cm", "-15.5 cm", "-15 cm", "-14.5 cm", "-14 cm", \
    "-13.5 cm", "-13 cm", "-12.5 cm", "-12 cm", "-11.5 cm", "-11 cm", "-10.5 cm", "-10 cm", "-9.5 cm", "-9 cm", "-8.5 cm", "-8 cm", "-7.5 cm", \
    "-7 cm", "-6.5 cm", "-6 cm", "-5.5 cm", "-5 cm", "-4.5 cm", "-4 cm", "-3.5 cm", "-3 cm", "-2.5 cm", "-2 cm", "-1.5 cm", "-1 cm", "-0.5 cm", \
    "0 cm", "+0.5 cm", "+1 cm", "+1.5 cm", "+2 cm", "+2.5 cm", "+3 cm", "+3.5 cm", "+4 cm", "+4.5 cm", "+5 cm", "+5.5 cm", "+6 cm", "+6.5 cm", \
    "+7 cm", "+7.5 cm", "+8 cm", "+8.5 cm", "+9 cm", "+9.5 cm", "+10 cm", "+10.5 cm", "+11 cm", "+11.5 cm", "+12 cm", "+12.5 cm", "+13 cm", \
    "+13.5 cm", "+14 cm", "+14.5 cm", "+15 cm", "+15.5 cm", "+16 cm", "+16.5 cm", "+17 cm", "+17.5 cm", "+18 cm", "+18.5 cm", "+19 cm", "+19.5 cm", \
    "+20 cm"
#define DEGREES \
    "-90°", "-87.5°", "-85°", "-82.5°", "-80°", "-77.5°", "-75°", "-72.5°", "-70°", "-67.5°", "-65°", "-62.5°", "-60°", "-57.5°", "-55°", "-52.5°", \
    "-50°", "-47.5°", "-45°", "-42.5°", "-40°", "-37.5°", "-35°", "-32.5°", "-30°", "-27.5°", "-25°", "-22.5°", "-20°", "-17.5°", "-15°", "-12.5°", \
    "-10°", "-7.5°", "-5°", "-2.5°", "0°", "+2.5°", "+5°", "+7.5°", "+10°", "+12.5°", "+15°", "+17.5°", "+20°", "+22.5°", "+25°", "+27.5°", "+30°", \
    "+32.5°", "+35°", "+37.5°", "+40°", "+42.5°", "+45°", "+47.5°", "+50°", "+52.5°", "+55°", "+57.5°", "+60°", "+62.5°", "+65°", "+67.5°", "+70°", \
    "+72.5°", "+75°", "+77.5°", "+80°", "+82.5°", "+85°", "+87.5°", "+90°"
enum { NO_SHIFT = 40, NO_TURN = 36 };  // The places of "0 cm" and "0°" above. The steps are half a centimetre and 2.5 degrees.
ORB_CHOICE(forward, "Along the blade", NO_SHIFT, CENTIMETRES)
ORB_CHOICE(up, "Up", NO_SHIFT, CENTIMETRES)
ORB_CHOICE(out, "Outwards", NO_SHIFT, CENTIMETRES)
ORB_CHOICE(tilt, "Tilt up", NO_TURN, DEGREES)
ORB_CHOICE(turn, "Turn outwards", NO_TURN, DEGREES)
ORB_CHOICE(roll, "Roll outwards", NO_TURN, DEGREES)
ORB_CHOICE(hands, "Use it for", 0, "Both hands", "The left hand", "The right hand")

struct pose { struct vec3 p; struct quat q; };
static struct quat times(struct quat a, struct quat b) {
    return (struct quat){ a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                          a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
static struct vec3 rotated(struct quat q, struct vec3 v) {
    struct quat r = times(times(q, (struct quat){ v.x, v.y, v.z, 0 }), (struct quat){ -q.x, -q.y, -q.z, q.w });
    return (struct vec3){ r.x, r.y, r.z };
}
static bool same(const struct pose *a, const struct pose *b) {
    const float *x = &a->p.x, *y = &b->p.x;
    for (int i = 0; i < 7; i++) if (!(fabsf(x[i] - y[i]) < 1e-4f)) return false;
    return true;
}
// Where a saber goes, from where the game has it. x is to the right, y up and z along the blade; the left hand is the mirror image of the right one.
static struct pose moved(struct pose at, bool left) {
    if (hands.now && (hands.now == 1) != left) return at;
    const float half = 2.5f * 3.14159265f / 180 / 2, side = left ? -1 : 1;
    const float x = -(float)(tilt.now - NO_TURN) * half, y = side * (float)(turn.now - NO_TURN) * half, z = -side * (float)(roll.now - NO_TURN) * half;
    const struct vec3 shift = { side * (float)(out.now - NO_SHIFT) * 0.005f, (float)(up.now - NO_SHIFT) * 0.005f, (float)(forward.now - NO_SHIFT) * 0.005f };
    const struct vec3 d = rotated(at.q, shift);
    const struct quat by = times(times((struct quat){ 0, sinf(y), 0, cosf(y) }, (struct quat){ sinf(x), 0, 0, cosf(x) }), (struct quat){ 0, 0, sinf(z), cosf(z) });
    return (struct pose){ { at.p.x + d.x, at.p.y + d.y, at.p.z + d.z }, times(at.q, by) };
}

// The part of a controller that holds the saber, or the pointer in menus. The game places it when the controller appears and when its own settings
// change, so this looks after every update whether it still is where it was put.
static struct seen { void *controller; struct pose game, ours; } g_seen[8];
static int g_next;
static int f_node, f_anchor;
static const void *m_get_p, *m_get_q, *m_set;
static void (*o_update)(void *, const void *);
static void hk_update(void *self, const void *method) {
    o_update(self, method);
    void *anchor = ORB_FIELD(void *, self, f_anchor);
    const int node = ORB_FIELD(int, self, f_node);
    if (!anchor || !ORB_FIELD(void *, anchor, 0x10) || (node != 4 && node != 5)) return;  // XRNode: LeftHand and RightHand
    struct seen *s = NULL;
    for (int i = 0; i < 8; i++) if (g_seen[i].controller == self) s = &g_seen[i];
    struct pose now;
    ORB_CODE(m_get_p, void, void *, struct vec3 *)(anchor, &now.p, m_get_p);
    ORB_CODE(m_get_q, void, void *, struct quat *)(anchor, &now.q, m_get_q);
    if (!s) {
        s = &g_seen[g_next++ % 8];
        *s = (struct seen){ self, now, now };
    } else if (!same(&now, &s->ours)) {
        s->game = now;  // The game has placed it again.
    }
    s->ours = moved(s->game, node == 4);
    if (!same(&now, &s->ours)) ORB_CODE(m_set, void, void *, struct vec3 *, struct quat *)(anchor, &s->ours.p, &s->ours.q, m_set);
}

static bool start(void) {
    return (f_node = orb->field("VRController", "_node")) >= 0 && (f_anchor = orb->field("VRController", "_viewAnchorTransform")) >= 0
        && (m_get_p = orb->method("UnityEngine.Transform", "get_localPosition_Injected", 1)) && (m_get_q = orb->method("UnityEngine.Transform", "get_localRotation_Injected", 1))
        && (m_set = orb->method("UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2)) && orb->hook("VRController", "Update", 0, (void *)hk_update, (void **)&o_update);
}
ORB_MOD("Saber Offset", start, &forward, &up, &out, &tilt, &turn, &roll, &hands)
