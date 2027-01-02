// The control maths of Play without VR: sticks to sabers, aim assist and wall dodging. Calls nothing of the game or the PS4.
// Rewritten in C from PadSaber, MIT License, Copyright (c) 2026 lastman2211: https://github.com/lastman2211/PadSaber
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>
#include <stdbool.h>

struct v3 { float x, y, z; };
struct q4 { float x, y, z, w; };
struct hand { struct v3 p; float yaw, pitch; };  // degrees; a positive pitch points down, as in Unity
struct wall { struct v3 min, max; };

#define NV_RAD 0.01745329252f
enum { NV_LEFT, NV_RIGHT };
// Metres and degrees, PadSaber's own values.
static const float NV_HEAD = 1.7f, NV_DUCK = 1.1f, NV_LOWEST = 0.5f, NV_STEP = 1.3f, NV_DODGE_SPEED = 6, NV_MARGIN = 0.12f, NV_AHEAD = 14,
    NV_YAW = 70, NV_PITCH = 80, NV_REST = -10, NV_AIM = 0.6f, NV_AIM_RANGE = 10;

static inline float nv_clamp(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
static inline float nv_towards(float v, float to, float step) { return fabsf(to - v) <= step ? to : v + (to > v ? step : -step); }

static inline struct q4 nv_turn(float pitch, float yaw) {
    float sx = sinf(pitch * NV_RAD / 2), cx = cosf(pitch * NV_RAD / 2), sy = sinf(yaw * NV_RAD / 2), cy = cosf(yaw * NV_RAD / 2);
    return (struct q4){ cy * sx, sy * cx, -sy * sx, cy * cx };
}
static inline struct v3 nv_ahead(float pitch, float yaw) {
    return (struct v3){ sinf(yaw * NV_RAD) * cosf(pitch * NV_RAD), -sinf(pitch * NV_RAD), cosf(yaw * NV_RAD) * cosf(pitch * NV_RAD) };
}
static inline void nv_look(struct v3 d, float *pitch, float *yaw) {
    *yaw = atan2f(d.x, d.z) / NV_RAD;
    *pitch = -atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z)) / NV_RAD;
}

// A stick as the pad reports it (0 to 255, up is 0) to -1..1 with up as 1. No jump at the edge of the dead zone. `square`
// stretches the circle a stick moves in, so that a diagonal reaches the corner notes.
static inline void nv_stick(int rawx, int rawy, bool square, float out[2]) {
    const float dead = 0.18f;
    float x = nv_clamp((rawx - 128) / 127.0f, -1, 1), y = nv_clamp((128 - rawy) / 127.0f, -1, 1), len = sqrtf(x * x + y * y);
    out[0] = out[1] = 0;
    if (len <= dead) return;
    float scale = (fminf(len, 1) - dead) / (1 - dead) / len;
    x *= scale;
    y *= scale;
    float big = fmaxf(fabsf(x), fabsf(y));
    if (square) scale = sqrtf(x * x + y * y) / big; else scale = 1;
    out[0] = nv_clamp(x * scale, -1, 1);
    out[1] = nv_clamp(y * scale, -1, 1);
}

// Quick on the way out and slow on the way back: a quick way back would count as a cut in the wrong direction.
static const float nv_preset[3][3] = { { 0.8f, 0.7f, 0.8f }, { 1, 1, 1 }, { 1.2f, 1.4f, 1.5f } };  // reach, way out, way back
static inline void nv_follow(float now[2], const float to[2], int preset, float dt) {
    bool out = to[0] * to[0] + to[1] * to[1] >= now[0] * now[0] + now[1] * now[1];
    float t = 1 - expf(-dt * (out ? 45 * nv_preset[preset][1] : 7 * nv_preset[preset][2]));
    for (int i = 0; i < 2; i++) now[i] += (to[i] - now[i]) * t;
}

static inline float nv_curve(float v) { return copysignf(powf(fabsf(v), 1.2f), v); }

// The stick says where the saber points; the hand itself hardly moves. `step` is how far the body leans (x) and ducks (y).
static inline struct hand nv_hand(int side, const float stick[2], const float step[2], int preset) {
    float x = nv_curve(stick[0]), y = nv_curve(stick[1]), reach = nv_preset[preset][0];
    return (struct hand){ { (side == NV_LEFT ? -0.25f : 0.25f) + x * 0.15f + step[0], fmaxf(0.35f, 1.2f + y * 0.15f + step[1]), 0.7f },
                          x * NV_YAW * reach, -y * NV_PITCH * reach + NV_REST };
}

// With a headset on: the body is where the head is. How far it leans and ducks, for nv_hand.
static inline void nv_lean(struct v3 head, float step[2]) {
    step[0] = nv_clamp(head.x, -1.5f, 1.5f);
    step[1] = nv_clamp(head.y - NV_HEAD, -0.6f, 0.3f);
}
// In the menu the right hand is below the head and points at what the head looks at, `far` metres away.
static inline struct hand nv_gaze(struct v3 head, struct v3 ahead, float far) {
    float flat = sqrtf(ahead.x * ahead.x + ahead.z * ahead.z), s = flat < 0.01f ? 0 : ahead.x / flat, c = flat < 0.01f ? 1 : ahead.z / flat;
    struct hand h = { { head.x + 0.25f * c + 0.35f * s, head.y - 0.4f, head.z - 0.25f * s + 0.35f * c }, 0, 0 };
    nv_look((struct v3){ head.x + ahead.x * far - h.p.x, head.y + ahead.y * far - h.p.y, head.z + ahead.z * far - h.p.z }, &h.pitch, &h.yaw);
    return h;
}

// Pulls the saber to the next note of its colour, but only when the stick already goes that way: the player still has to cut.
static inline void nv_aim(struct hand *h, const float stick[2], struct v3 note, int preset) {
    float x = nv_curve(stick[0]), y = nv_curve(stick[1]), len = sqrtf(x * x + y * y), yaw, pitch;
    if (len < 0.15f) return;
    float most = NV_YAW * nv_preset[preset][0], tall = NV_PITCH * nv_preset[preset][0];
    nv_look((struct v3){ note.x - h->p.x, note.y - h->p.y, 0.6f }, &pitch, &yaw);
    yaw = nv_clamp(yaw, -most * 1.2f, most * 1.2f);
    float wx = yaw / most, wy = -(pitch - NV_REST) / tall, far = sqrtf(wx * wx + wy * wy);
    float same = far < 0.01f ? 0 : (x * wx + y * wy) / (len * far), push = nv_clamp((len - 0.15f) / 0.45f, 0, 1);
    float w = NV_AIM * push * push * (3 - 2 * push) * nv_clamp((same - 0.2f) / 0.5f, 0, 1);
    h->yaw += (yaw - h->yaw) * w;
    h->pitch += (pitch - h->pitch) * w;
}

// Where the head should go: as few walls as possible, then as little movement as possible. The game tests one point, the
// margin is for the time the head needs to get there. With `ducked` the height stays where the player holds it.
static inline void nv_dodge(const struct wall *walls, int count, const float now[2], bool ducked, float to[2]) {
    to[0] = to[1] = 0;
    if (!count) return;
    float best = 1e9f;
    for (int i = -13; i <= 13; i++) for (int j = 0; j <= (ducked ? 0 : 12); j++) {
        float x = i * NV_STEP / 13, down = ducked ? now[1] : -0.1f * j, y = NV_HEAD + down;
        int hits = 0;
        for (int k = 0; k < count; k++)
            hits += x + NV_MARGIN > walls[k].min.x && x - NV_MARGIN < walls[k].max.x && y + NV_MARGIN > walls[k].min.y && y - NV_MARGIN < walls[k].max.y;
        float cost = hits * 100 + fabsf(x) - down * 1.2f + fabsf(x - now[0]) * 0.25f;
        if (cost < best) { best = cost; to[0] = x; to[1] = down; }
    }
}

// The game moves the player's whole room by its own setting (recentering changes it). This takes it out again.
static inline void nv_unroom(struct v3 room, float turn, struct v3 *p, struct q4 *q) {
    float s = sinf(-turn * NV_RAD), c = cosf(-turn * NV_RAD), x = p->x - room.x, z = p->z - room.z;
    *p = (struct v3){ c * x + s * z, p->y - room.y, c * z - s * x };
    struct q4 t = nv_turn(0, -turn), a = *q;
    *q = (struct q4){ t.w * a.x + t.y * a.z, t.w * a.y + t.y * a.w, t.w * a.z - t.y * a.x, t.w * a.w - t.y * a.y };
}
// And puts it back, for a place.
static inline struct v3 nv_room(struct v3 room, float turn, struct v3 p) {
    float s = sinf(turn * NV_RAD), c = cosf(turn * NV_RAD);
    return (struct v3){ c * p.x + s * p.z + room.x, p.y + room.y, c * p.z - s * p.x + room.z };
}
