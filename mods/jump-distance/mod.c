// Jump Distance: how early notes come. After JDFixer for the Quest by Metalit (GPL-3.0), which follows zeph-yr's mod for the PC.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdio.h>
#include "orbeats_mod.h"

ORB_CHOICE(mode, "Change it by", 0, "Off", "Reaction time", "Distance")
enum { FASTEST = 300, SHORTEST = 12 };  // The first values below; each step is 25 ms or 1 m.
ORB_CHOICE(reaction, "Reaction time", 8, "300 ms", "325 ms", "350 ms", "375 ms", "400 ms", "425 ms", "450 ms", "475 ms", "500 ms", "525 ms", "550 ms", "575 ms", "600 ms", "625 ms", "650 ms",
           "675 ms", "700 ms", "725 ms", "750 ms", "775 ms", "800 ms", "850 ms", "900 ms")
ORB_CHOICE(distance, "Distance", 6, "12 m", "13 m", "14 m", "15 m", "16 m", "17 m", "18 m", "19 m", "20 m", "21 m", "22 m", "23 m", "24 m", "25 m", "26 m", "27 m", "28 m", "29 m", "30 m")

ORB_CHOICE(bounds, "Limit jump distance", 0, "Off", "12 to 30 m", "14 to 24 m", "16 to 20 m")
// QuestJDFixer 3.4.0, src/utils.cpp BoundDistance and BoundDuration
// (Metalit, GPL-3.0, 172dda2e0ddaec71a60d635836fcbfd2ea895d42).
static float bounded(float duration, float speed, int profile) {
    static const float min[] = {0, 6, 7, 8}, max[] = {0, 15, 12, 10};  // half distances
    if (profile < 1 || profile > 3 || !(speed > 1 && speed < 1000) || !(duration > 0)) return duration;
    float d = duration * speed;
    if (d < min[profile]) d = min[profile];
    if (d > max[profile]) d = max[profile];
    return d / speed;
}

enum { JUMP_DURATION = 1 };  // NoteJumpValueType: the value is half the time of a jump, in seconds.
static void (*o_init)(void *, float, float, float, float, float, int, float, struct vec3, struct vec3, const void *);
static void hk_init(void *self, float beats, float most, float speed, float slowest, float bpm, int type, float value, struct vec3 centre, struct vec3 forward, const void *method) {
    float wanted = 0;
    if (mode.now == 1) wanted = (reaction.now <= 20 ? FASTEST + 25 * (float)reaction.now : 800 + 50 * (float)(reaction.now - 20)) / 1000;
    if (mode.now == 2 && speed > 1) wanted = (SHORTEST + (float)distance.now) / speed / 2;
    wanted = bounded(wanted, speed, bounds.now);
    if (wanted > 0) {
        char line[120];
        snprintf(line, sizeof(line), "notes come at %.1f m/s, %.0f ms before they reach you", (double)speed, (double)wanted * 1000);
        orb_log(line);
        type = JUMP_DURATION, value = wanted;
    }
    o_init(self, beats, most, speed, slowest, bpm, type, value, centre, forward, method);
}

static bool start(void) { return orb->hook("VariableMovementDataProvider", "Init", 9, (void *)hk_init, (void **)&o_init); }
ORB_MOD("Jump Distance", start, &mode, &reaction, &distance, &bounds)
