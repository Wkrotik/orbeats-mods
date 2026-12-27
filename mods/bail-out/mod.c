// Bail Out: the song goes on after a fail and ends as a failed one. The idea is BailOutMode's by Zingabopp; this is written for the PS4.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_mod.h"

ORB_SWITCH(on, "Keep playing after a fail", true)

enum { CLEARED = 1, FAILED = 2 };  // LevelCompletionResults.LevelEndStateType
static bool g_failed;
static int f_init, f_goes_on;
static void (*o_energy)(void *, const void *);
static void hk_energy(void *self, const void *method) { g_failed = false, o_energy(self, method); }  // Every song starts with it.
static void (*o_empty)(void *, const void *);
static void hk_empty(void *self, const void *method) {
    void *init = ORB_FIELD(void *, self, f_init);
    if (!orb_on(&on) || !init || ORB_FIELD(bool, init, f_goes_on)) { o_empty(self, method); return; }  // Without fails the game goes on by itself.
    if (!g_failed) orb_log("failed, and the song goes on");
    g_failed = true;
}
static void *(*o_results)(void *, int, int, const void *);
static void *hk_results(void *self, int state, int action, const void *method) { return o_results(self, g_failed && state == CLEARED ? FAILED : state, action, method); }

static bool start(void) {
    return (f_init = orb->field("StandardLevelGameplayManager", "_initData")) >= 0 && (f_goes_on = orb->field("StandardLevelGameplayManager/InitData", "continueGameplayWith0Energy")) >= 0
        && orb->hook("GameEnergyCounter", "Start", 0, (void *)hk_energy, (void **)&o_energy)
        && orb->hook("StandardLevelGameplayManager", "HandleGameEnergyDidReach0", 0, (void *)hk_empty, (void **)&o_empty)
        && orb->hook("PrepareLevelCompletionResults", "FillLevelCompletionResults", 2, (void *)hk_results, (void **)&o_results);
}
ORB_MOD("Bail Out", start, &on)
