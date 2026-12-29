// Quick Restart: hold the button that pauses the game to begin the song again, also while you fail.
// It does what QuickRestart for Quest does (ethanp4/quick-restart 20b3731, which has no license); the code is our own.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include "orbeats_helpers.h"

ORB_CHOICE(hold, "Hold the pause button", 0, "0.25 seconds", "0.5 seconds", "1 second", "2 seconds")
ORB_SWITCH(failed, "Also when you fail", true)

#define PAUSED "PauseMenuManager"
#define PLAY "StandardLevelGameplayManager"
#define FAIL "StandardLevelFailedController"
#define FIELDS(X) \
    X(setup, PAUSED, "_initData") X(allowed, "PauseMenuManager/InitData", "showRestartButton") X(menu_vr, PAUSED, "_vrPlatformHelper") X(pause, PLAY, "_pauseController") X(state, PLAY, "_gameState") \
    X(pause_vr, "PauseController", "_vrPlatformHelper") X(results, FAIL, "_prepareLevelCompletionResults") X(level, FAIL, "_standardLevelSceneSetupData")
#define METHODS(X) \
    X(button, "PSVRHelper", "GetMenuButton", 0) X(press, PAUSED, "RestartButtonPressed", 0) X(restart, "PauseController", "Restart", 0) X(stop, "UnityEngine.MonoBehaviour", "StopAllCoroutines", 0) \
    X(fill, "PrepareLevelCompletionResults", "FillLevelCompletionResults", 2) X(finish, "StandardLevelScenesTransitionSetupDataSO", "Finish", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static const void *m_##id;
METHODS(X)
#undef X
static void *k_helper;

enum { FAILED = 5, ENDED_FAILED = 2, THEN_RESTART = 2 };  // GameState, LevelEndStateType and LevelEndAction.
static void *g_failing;  // The fail controller of the song that was just lost. Only compared with NULL after the game's own state says so.
static bool g_open, g_resuming, g_allowed;
static uint64_t g_since;  // When the button went down, 0: it is not.

static bool held(void *helper) {
    if (!helper || ORB_FIELD(void *, helper, 0) != k_helper || !ORB_CODE(m_button, bool, void *)(helper, m_button)) return g_since = 0, false;
    static const uint32_t wait[] = { 250000, 500000, 1000000, 2000000 };
    const uint64_t now = sceKernelGetProcessTime();  // The game's own clock stands still while it is paused.
    if (!g_since) g_since = now;
    return now - g_since >= wait[hold.now & 3];
}

static void (*o_show)(void *, const void *), (*o_resume)(void *, const void *), (*o_resumed)(void *, const void *), (*o_menu)(void *, const void *), (*o_play)(void *, const void *), (*o_fail)(void *, const void *);
static void hk_show(void *self, const void *method) {
    o_show(self, method);
    void *setup = ORB_FIELD(void *, self, f_setup);
    g_open = true, g_resuming = false, g_since = 0, g_allowed = setup && ORB_FIELD(bool, setup, f_allowed);  // Campaign and multiplayer have no such button.
}
static void hk_resume(void *self, const void *method) { o_resume(self, method), g_resuming = g_open; }
static void hk_resumed(void *self, const void *method) { o_resumed(self, method), g_open = g_resuming = false; }
static void hk_menu(void *self, const void *method) {
    o_menu(self, method);
    if (!g_open || g_resuming || !g_allowed || !held(ORB_FIELD(void *, self, f_menu_vr))) return;
    g_open = false, g_since = 0;
    ORB_CODE(m_press, void, void *)(self, m_press);
}
static void hk_fail(void *self, const void *method) { o_fail(self, method), g_failing = self, BS_KEEP(g_failing), g_since = 0; }
static void hk_play(void *self, const void *method) {
    o_play(self, method);
    void *pause = ORB_FIELD(void *, self, f_pause), *helper = pause ? ORB_FIELD(void *, pause, f_pause_vr) : NULL;
    const int state = ORB_FIELD(int, self, f_state);
    if (state != FAILED) g_failing = NULL;
    if (g_resuming) {  // The menu is on its way out and no longer counts.
        if (!g_allowed || !held(helper)) return;
        g_open = g_resuming = false, g_since = 0;
        ORB_CODE(m_restart, void, void *)(pause, m_restart);
    } else if (g_failing && orb_on(&failed) && held(helper)) {
        void *fail = g_failing, *results = ORB_FIELD(void *, fail, f_results), *level = ORB_FIELD(void *, fail, f_level);
        g_failing = NULL, g_since = 0;
        if (!results || !level) return;
        ORB_CODE(m_stop, void, void *)(fail, m_stop);  // Or the game would end the song a second time.
        ORB_CODE(m_finish, void, void *, void *)(level, ORB_CODE(m_fill, void *, void *, int, int)(results, ENDED_FAILED, THEN_RESTART, m_fill), m_finish);
    }
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
#define X(id, cls, name) if ((f_##id = orb->field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) if (!(m_##id = orb->method(cls, name, argc))) return false;
    METHODS(X)
#undef X
    return (k_helper = orb->class_named("PSVRHelper")) && orb->hook(PAUSED, "ShowMenu", 0, (void *)hk_show, (void **)&o_show) && orb->hook(PAUSED, "StartResumeAnimation", 0, (void *)hk_resume, (void **)&o_resume)
        && orb->hook(PAUSED, "HandleResumeFromPauseAnimationDidFinish", 0, (void *)hk_resumed, (void **)&o_resumed) && orb->hook(PAUSED, "Update", 0, (void *)hk_menu, (void **)&o_menu)
        && orb->hook(FAIL, "HandleLevelFailed", 0, (void *)hk_fail, (void **)&o_fail) && orb->hook(PLAY, "Update", 0, (void *)hk_play, (void **)&o_play);
}
ORB_MOD("Quick Restart", start, &hold, &failed)
