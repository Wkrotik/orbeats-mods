// Tweaks: leaves out effects of the game. After Tweaks55 by Kinsi (MIT, see LICENSE.tweaks55): which methods, and what to do in them.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_mod.h"

ORB_SWITCH(debris, "Hide note debris", true)
ORB_SWITCH(burn_marks, "Hide burn marks on the floor", true)
// Preserve saved 0/1 values, reduce only the two emission counts, never gameplay.
ORB_CHOICE(sparks, "Cut particles", 0, "Original", "Off", "Half", "Quarter", "Sparks only", "Explosions only")
ORB_SWITCH(bombs, "Hide bomb explosions", false)
ORB_SWITCH(scores, "Hide score numbers", false)
ORB_SWITCH(clash, "Hide the clash of sabers", false)
ORB_SWITCH(beat_lines, "Hide lines on the floor", false)

struct color { float r, g, b, a; };
struct color32 { uint32_t rgba; };

static void (*o_debris)(void *, int, struct vec3, struct vec3, float, struct vec3, struct vec3, struct quat, struct vec3, int, float, struct vec3, const void *);
static void hk_debris(void *self, int kind, struct vec3 point, struct vec3 normal, float speed, struct vec3 saber, struct vec3 note, struct quat turn, struct vec3 scale, int color, float next,
                      struct vec3 move, const void *method) {
    if (!orb_on(&debris)) o_debris(self, kind, point, normal, speed, saber, note, turn, scale, color, next, move, method);
}

static void (*o_sparks)(void *, struct vec3, struct vec3, struct vec3, float, struct vec3, struct color32, int, int, float, const void *);
static void hk_sparks(void *self, struct vec3 point, struct vec3 normal, struct vec3 saber, float speed, struct vec3 move, struct color32 color, int sparkles, int explosions, float life,
                      const void *method) {
    if (sparks.now == 1) return;
    int divisor = sparks.now == 2 ? 2 : sparks.now == 3 ? 4 : 1;
    if (sparks.now == 4) explosions = 0;
    if (sparks.now == 5) sparkles = 0;
    o_sparks(self, point, normal, saber, speed, move, color, sparkles / divisor, explosions / divisor, life, method);
}

static void (*o_bomb)(void *, struct vec3, const void *);
static void hk_bomb(void *self, struct vec3 at, const void *method) { if (!orb_on(&bombs)) o_bomb(self, at, method); }

static void (*o_score)(void *, void *, struct color, const void *);
static void hk_score(void *self, void *buffer, struct color color, const void *method) { if (!orb_on(&scores)) o_score(self, buffer, color, method); }

// Parts that work all the time are switched off when they start, so these count from the next song on.
static const void *m_enable;
static void off(void *part) { ORB_CODE(m_enable, void, void *, bool)(part, false, m_enable); }
#define PART(id, option) \
    static void (*o_##id)(void *, const void *); \
    static void hk_##id(void *self, const void *method) { if (orb_on(&option)) off(self); else o_##id(self, method); }
PART(burn, burn_marks)
PART(clash_effect, clash)
PART(lines, beat_lines)

static bool start(void) {
    return (m_enable = orb->method("UnityEngine.Behaviour", "set_enabled", 1))
        && orb->hook("NoteDebrisSpawner", "SpawnDebris", 11, (void *)hk_debris, (void **)&o_debris)
        && orb->hook("NoteCutParticlesEffect", "SpawnParticles", 9, (void *)hk_sparks, (void **)&o_sparks)
        && orb->hook("BombExplosionEffect", "SpawnExplosion", 1, (void *)hk_bomb, (void **)&o_bomb)
        && orb->hook("FlyingScoreSpawner", "SpawnFlyingScore", 2, (void *)hk_score, (void **)&o_score)
        && orb->hook("SaberBurnMarkArea", "OnEnable", 0, (void *)hk_burn, (void **)&o_burn)
        && orb->hook("SaberClashEffect", "Start", 0, (void *)hk_clash_effect, (void **)&o_clash_effect)
        && orb->hook("BeatLineManager", "Start", 0, (void *)hk_lines, (void **)&o_lines);
}
ORB_MOD("Tweaks", start, &debris, &burn_marks, &sparks, &bombs, &scores, &clash, &beat_lines)
