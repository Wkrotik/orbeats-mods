// A PS Move without the headset: no camera looks at it, so there is only what it feels, turning and gravity. That gives where the saber points. Where the
// hand is comes from an arm that reaches out in that direction. Calls nothing of the game or the PS4.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "controls.h"
#include <stdint.h>

// What libSceMove gives (layout, units and axes: REMovePS4 by nekohaku, scemove.h and PROTOCOL.md). Acceleration in G with what gravity does, turning in radians
// per second. With the sphere up and the Move button towards you: x to the right, y towards you, z down.
struct mv_sample {
    float accel[3], gyro[3];
    uint16_t buttons, trigger;  // trigger: 0 to 255
    uint16_t port[7];
    uint8_t port_more[5];
    int64_t time;               // microseconds
    int32_t count;
    float heat;
};
_Static_assert(sizeof(struct mv_sample) == 64, "as in libSceMove");
enum { MV_SELECT = 1 << 0, MV_MOVE = 1 << 2, MV_START = 1 << 3, MV_TAKEN = 1 << 15 };  // MV_TAKEN: the system's menu is open

struct mv_state {
    struct q4 q;       // z is where the sphere points, y where the Move button is
    struct v3 bias;    // what the gyroscope says at rest
    float still;       // for how long it has been at rest
    int64_t time;
    bool begun;
};

static inline struct q4 mv_mul(struct q4 a, struct q4 b) {
    return (struct q4){ a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
static inline struct v3 mv_spin(struct q4 q, struct v3 v) {
    float x = 2 * (q.y * v.z - q.z * v.y), y = 2 * (q.z * v.x - q.x * v.z), z = 2 * (q.x * v.y - q.y * v.x);
    return (struct v3){ v.x + q.w * x + q.y * z - q.z * y, v.y + q.w * y + q.z * x - q.x * z, v.z + q.w * z + q.x * y - q.y * x };
}
static inline struct q4 mv_by(struct v3 turn) {  // radians around each axis
    float angle = sqrtf(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z), s = angle < 1e-6f ? 0.5f : sinf(angle / 2) / angle;
    return (struct q4){ turn.x * s, turn.y * s, turn.z * s, cosf(angle / 2) };
}
static inline struct q4 mv_unit(struct q4 q) {
    float n = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return (struct q4){ q.x * n, q.y * n, q.z * n, q.w * n };
}
static inline struct v3 mv_ahead(const struct mv_state *s) { return mv_spin(s->q, (struct v3){ 0, 0, 1 }); }

// Takes one sample in, in the order of time.
static inline void mv_feed(struct mv_state *s, const struct mv_sample *in) {
    // To Unity's axes, which are a mirror image: turning goes the other way round there.
    const struct v3 a = { in->accel[0], in->accel[1], -in->accel[2] }, w = { -in->gyro[0], -in->gyro[1], in->gyro[2] };
    const float pull = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z), fast = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    if (!(pull < 100) || !(fast < 1000)) return;  // not a number, or nonsense
    if (!s->begun) {
        if (pull < 0.5f) return;
        // Level at once. Which way is ahead cannot be felt: it starts at the TV, and the Move button sets it.
        float roll = atan2f(a.x, a.y) / 2;
        s->q = mv_mul(nv_turn(-asinf(nv_clamp(a.z / pull, -1, 1)) / NV_RAD, 0), (struct q4){ 0, 0, sinf(roll), cosf(roll) });
        s->time = in->time, s->begun = true;
        return;
    }
    if (in->time <= s->time) return;
    const float dt = fminf((float)(in->time - s->time) * 1e-6f, 0.05f);  // After a gap it goes on from where it was.
    s->time = in->time;
    s->q = mv_mul(s->q, mv_by((struct v3){ (w.x - s->bias.x) * dt, (w.y - s->bias.y) * dt, (w.z - s->bias.z) * dt }));
    if (fabsf(pull - 1) < 0.15f) {  // Only gravity pulls, so it says what is up. In a swing it does not.
        struct v3 up = mv_spin(s->q, (struct v3){ a.x / pull, a.y / pull, a.z / pull });
        float by = (fast < 1 ? 2.0f : 0.3f) * dt;
        s->q = mv_mul(mv_by((struct v3){ -up.z * by, 0, up.x * by }), s->q);
    }
    s->q = mv_unit(s->q);
    // At rest it learns what the gyroscope says then. Without this the saber turns to the side during a song.
    s->still = fast < 0.06f && fabsf(pull - 1) < 0.05f ? s->still + dt : 0;
    if (s->still > 0.7f) {
        float by = nv_clamp(dt * 0.5f, 0, 1);
        s->bias.x += (w.x - s->bias.x) * by, s->bias.y += (w.y - s->bias.y) * by, s->bias.z += (w.z - s->bias.z) * by;
    }
}

// What it points at now is ahead. Not when it points up or down: then there is no such direction.
static inline bool mv_center(struct mv_state *s) {
    struct v3 f = mv_ahead(s);
    if (!s->begun || fabsf(f.y) > 0.9f) return false;
    s->q = mv_unit(mv_mul(nv_turn(0, -atan2f(f.x, f.z) / NV_RAD), s->q));
    return true;
}

// The hand at the end of an arm that reaches to where the saber points. `shift` is from mv_reach, `step` as in nv_hand.
static inline struct v3 mv_hand(int side, struct v3 ahead, const float shift[2], const float step[2]) {
    return (struct v3){ (side == NV_LEFT ? -0.25f : 0.25f) + 0.3f * ahead.x + shift[0] + step[0], fmaxf(0.3f, 1.2f + 0.3f * ahead.y + shift[1] + step[1]), 0.45f + 0.25f * ahead.z };
}
// Aim assist: the hand goes towards the lane and the row of the next note, which a real arm does and nobody can see here. The swing stays the player's.
static inline void mv_reach(float shift[2], int side, const struct v3 *note, float dt) {
    float to[2] = { 0, 0 };
    if (note) {
        float near = nv_clamp((9 - note->z) / 4, 0, 1);
        to[0] = near * nv_clamp(0.7f * (note->x - (side == NV_LEFT ? -0.25f : 0.25f)), -0.7f, 0.7f);
        to[1] = near * nv_clamp(0.6f * (note->y - 1.2f), -0.3f, 0.5f);
    }
    for (int i = 0; i < 2; i++) shift[i] = nv_towards(shift[i], to[i], 3 * dt);
}
