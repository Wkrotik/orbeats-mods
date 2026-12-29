// When the resolution changes, and what the counter says.
#define MOD_ID "steady-frame-rate"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/steady-frame-rate/mod.c"
static float scale = -1;
static void set_scale(float to) { scale = to; }
static char said[100];
static void set_text(void *label, void *text) { assert(label), snprintf(said, sizeof(said), "%s", game_text(text)); }

// A headset that shows a frame every `rate` microseconds, and a game that needs `work` at full resolution, of which `fixed` does not depend on it.
static uint32_t frame(uint32_t rate, uint32_t work, uint32_t fixed, int percent) {
    const uint32_t need = fixed + (uint32_t)((uint64_t)(work - fixed) * (uint64_t)(percent * percent) / 10000);
    return (need + rate - 1) / rate * rate;
}
static int run(struct pace *p, int seconds, uint32_t rate, uint32_t work, uint32_t fixed, int floor, int *changes, int *lates) {
    int least = FULL;
    *changes = *lates = 0;
    for (uint64_t t = 0; t < (uint64_t)seconds * 1000000;) {
        const uint32_t took = frame(rate, work, fixed, p->percent);
        t += took, *lates += took > rate, *changes += pace_frame(p, took, floor);
        assert(p->percent >= floor && p->percent <= FULL);
        if (p->percent < least) least = p->percent;
    }
    return least;
}
int main(void) {
    orb = &game_api, game_menus();
    struct pace p;
    int changes, lates;
    const uint32_t rates[] = { 8333, 11111, 16667 };
    for (int i = 0; i < 3; i++) {
        const uint32_t r = rates[i];
        pace_reset(&p), assert(run(&p, 60, r, r * 9 / 10, 1000, 60, &changes, &lates) == FULL && !changes && p.target == r);  // Quick enough: never touched.
        run(&p, 60, r, r * 6 / 5, r / 5, 60, &changes, &lates);  // Too slow, and the resolution helps.
        assert(!p.gave_up && lates < (int)(60000000 / r / 20)), assert(p.percent <= 95 && p.percent >= 80);
        run(&p, 130, r, r / 2, 1000, 60, &changes, &lates), assert(p.percent == FULL && !lates);  // Calm again.
        pace_reset(&p), run(&p, 5, r, r / 2, 0, 60, &changes, &lates);
        run(&p, 60, r, r * 3 / 2, r * 3 / 2 - 1, 80, &changes, &lates), assert(p.gave_up && p.percent == FULL);  // Something else is slow.
        pace_reset(&p), run(&p, 5, r, r / 2, 0, 60, &changes, &lates), assert(run(&p, 30, r, r * 2, 0, FULL, &changes, &lates) == FULL && !changes);  // Switched off
    }
    pace_reset(&p);
    for (int i = 0; i < FIRST; i++) pace_frame(&p, i % 3 ? 33333 : 16600, 60);  // A bad beginning still shows what is usual.
    assert(p.target == 16667);
    for (int i = 0; i < 2000; i++) assert(!pace_frame(&p, i % 30 ? 16667 : 33333, 60));  // A late one now and then is no reason.
    for (int i = 0; i < 200; i++) assert(!pace_frame(&p, 700000, 60));

    DEF("UnityEngine.XR.XRSettings", "set_renderViewportScale", 1, set_scale), DEF("TMPro.TMP_Text", "set_text", 1, set_text);
    assert(start());
    void *song = game_new("song"), *score = game_new("ScoreUIController");
#define SONG(us) (clock_now += (us), GAME("AudioTimeSyncController", "Update", (void *, void *), song, NULL))
    clock_now = 1000000;
    GAME("AudioTimeSyncController", "Start", (void *, void *), song, NULL), assert(scale == 1);
    ORB_FIELD(void *, score, f_score) = game_new("text"), GAME("ScoreUIController", "Start", (void *, void *), score, NULL);
    counter.now = 1;
    for (int i = 0; i < 200; i++) SONG(16667);
    assert(!strcmp(said, "60") && scale == 1 && g_shown.screen.go);
    counter.now = 2;
    for (int i = 0; i < 90; i++) SONG(33333);
    assert(scale > 0.79f && scale < 0.81f && !strcmp(said, "30  <size=70%>16 late  80%"));
    lowest.now = 1, SONG(16667), assert(scale > 0.89f && scale < 0.91f);
    lowest.now = 0, SONG(16667), assert(scale == 1);
    counter.now = 0;
    for (int i = 0; i < 60; i++) SONG(16667);
    assert(!g_shown.screen.go);
    lowest.now = 2;
    for (int i = 0; i < 60; i++) SONG(33333);
    assert(scale < 1), GAME("AudioTimeSyncController", "OnDestroy", (void *, void *), song, NULL), assert(scale == 1);
    puts("pace, limits and counter: all good");
}
