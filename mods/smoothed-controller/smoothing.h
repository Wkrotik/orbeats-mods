// The filter of SmoothedController for Quest by FrozenAlex and contributors (GPL-3.0, LICENSE.upstream), v2.0.0 5a554239c28eb24874c7cdf53b2c9bed36a1f9e5:
// include/types/SmoothingState.hpp, in C. tests/smoothed-controller.c has its test cases.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>
#include "orbeats_mod.h"

struct smoothing { struct vec3 p; struct quat q; bool started; float snap; };
struct smoothing_settings { float position, rotation, threshold; };  // Up to 20, 20 and 15. Less than that means less smoothing.
enum { MOVE = 1, TURN = 2 };                                         // What has to be written back.

static float limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
static float setting(float v, float normal, float most) { return isfinite(v) ? limit(v, 0, most) : normal; }
static float dot(struct quat a, struct quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
static float angle_between(struct quat a, struct quat b) {
    const float d = fabsf(dot(a, b));
    return d >= 1 ? 0 : 2 * acosf(d) * 57.29577951f;
}
static float weight(float smoothing, float delta, float times) { return limit(fmaxf(0.5f, 20 - smoothing) * delta * times, 0, 1); }  // The strongest setting still moves.
static struct quat between(struct quat a, struct quat b, float t) {
    const float side = dot(a, b) < 0 ? -1 : 1;
    struct quat r = { a.x + (side * b.x - a.x) * t, a.y + (side * b.y - a.y) * t, a.z + (side * b.z - a.z) * t, a.w + (side * b.w - a.w) * t };
    const float n = sqrtf(dot(r, r));
    return n > 1e-6f ? (struct quat){ r.x / n, r.y / n, r.z / n, r.w / n } : b;
}
static int smooth(struct smoothing *s, struct vec3 p, struct quat q, struct smoothing_settings set, float delta) {
    if (!s->started || !isfinite(delta) || delta <= 0) { *s = (struct smoothing){ p, q, true, 0 }; return 0; }
    const float position = setting(set.position, 3, 20), rotation = setting(set.rotation, 12, 20), threshold = setting(set.threshold, 6, 15);
    s->snap = limit(s->snap + angle_between(s->q, q), 0, 90);
    const float times = threshold > 0 ? limit(s->snap / threshold, 0.1f, 2.5f) : 1;  // A hand that hardly turns is held back more, a fast one less.
    if (s->snap > 0.1f) s->snap = fmaxf(0, s->snap - fmaxf(0.4f, s->snap / 1.7f));
    const float t = weight(position, delta, times);
    s->p = position > 0 ? (struct vec3){ s->p.x + (p.x - s->p.x) * t, s->p.y + (p.y - s->p.y) * t, s->p.z + (p.z - s->p.z) * t } : p;
    s->q = rotation > 0 ? between(s->q, q, weight(rotation, delta, times)) : q;
    return (position > 0 ? MOVE : 0) | (rotation > 0 ? TURN : 0);
}
