// Holding the button restarts once, only where the game has a restart button, and never after a short press.
#define MOD_ID "quick-restart"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/quick-restart/mod.c"
static bool button;
static int pressed, restarted, stopped, finished;
static bool get_button(void *vr) { return assert(vr), button; }
static void press(void *menu) { assert(menu), pressed++; }
static void restart(void *pause) { assert(pause), restarted++; }
static void stop(void *fail) { assert(fail), stopped++; }
static void *fill(void *results, int state, int action) { assert(results && state == 2 && action == 2 && stopped == finished + 1); return results; }
static void finish(void *level, void *results) { assert(level && results), finished++; }
int main(void) {
    orb = &game_api;
    DEF("PSVRHelper", "GetMenuButton", 0, get_button), DEF(PAUSED, "RestartButtonPressed", 0, press), DEF("PauseController", "Restart", 0, restart), DEF("UnityEngine.MonoBehaviour", "StopAllCoroutines", 0, stop);
    DEF("PrepareLevelCompletionResults", "FillLevelCompletionResults", 2, fill), DEF("StandardLevelScenesTransitionSetupDataSO", "Finish", 1, finish);
    assert(start());
    void *vr = game_new("PSVRHelper"), *menu = game_new(PAUSED), *setup = game_new("setup"), *play = game_new(PLAY), *pause = game_new("PauseController"), *fail = game_new(FAIL);
    ORB_FIELD(void *, menu, f_setup) = setup, ORB_FIELD(void *, menu, f_menu_vr) = vr, ORB_FIELD(void *, play, f_pause) = pause, ORB_FIELD(void *, pause, f_pause_vr) = vr;
    ORB_FIELD(bool, setup, f_allowed) = true, ORB_FIELD(void *, fail, f_results) = game_new("results"), ORB_FIELD(void *, fail, f_level) = game_new("level");
#define DO(cls, name, on) GAME(cls, name, (void *, const void *), on, NULL)
#define MENU_AT(ms) (clock_now = (ms) * 1000 + 1, DO(PAUSED, "Update", menu))
#define PLAY_AT(ms) (clock_now = (ms) * 1000 + 1, DO(PLAY, "Update", play))
    button = true, MENU_AT(0), MENU_AT(900), assert(!pressed);  // Not paused.
    DO(PAUSED, "ShowMenu", menu), MENU_AT(1000), MENU_AT(1200), assert(!pressed);
    button = false, MENU_AT(1240), button = true, MENU_AT(1260), MENU_AT(1500), assert(!pressed);  // Let go in between.
    MENU_AT(1511), MENU_AT(3000), assert(pressed == 1);
    hold_time.option.now = 18, DO(PAUSED, "ShowMenu", menu), MENU_AT(4000), MENU_AT(4900), assert(pressed == 1), MENU_AT(5000), assert(pressed == 2);
    hold_time.option.now = 3, ORB_FIELD(bool, setup, f_allowed) = false, DO(PAUSED, "ShowMenu", menu), MENU_AT(6000), MENU_AT(9000), assert(pressed == 2);  // Campaign.
    ORB_FIELD(bool, setup, f_allowed) = true;
    DO(PAUSED, "ShowMenu", menu), DO(PAUSED, "StartResumeAnimation", menu), MENU_AT(10000), MENU_AT(11000), assert(pressed == 2);
    PLAY_AT(11000), PLAY_AT(11300), PLAY_AT(12000), assert(restarted == 1);
    DO(PAUSED, "ShowMenu", menu), DO(PAUSED, "StartResumeAnimation", menu), DO(PAUSED, "HandleResumeFromPauseAnimationDidFinish", menu), PLAY_AT(13000), PLAY_AT(14000), assert(restarted == 1);
    ORB_FIELD(int, play, f_state) = FAILED, DO(FAIL, "HandleLevelFailed", fail), failed.now = 0, PLAY_AT(15000), PLAY_AT(16000), assert(!finished);
    failed.now = 1, PLAY_AT(17000), PLAY_AT(17300), PLAY_AT(18000), assert(finished == 1 && stopped == 1);
    DO(FAIL, "HandleLevelFailed", fail), ORB_FIELD(int, play, f_state) = 0, PLAY_AT(19000), PLAY_AT(20000), assert(finished == 1);  // Another song.
    ORB_FIELD(void *, vr, 0) = game_class("DevicelessVRHelper"), DO(PAUSED, "ShowMenu", menu), MENU_AT(21000), MENU_AT(22000), assert(pressed == 2);
    puts("pause menu, resuming and failing: all good");
}
