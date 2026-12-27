// A fail lets the song go on, and its result is a failed one.
#include <assert.h>
#include <stdio.h>
#define MOD_ID "bail-out"
#define MOD_VERSION "test"
#include "../mods/bail-out/mod.c"

static int ended, result;
static void log_(const char *id, const char *line) { (void)id, (void)line; }
static void begin(void *s, const void *m) { (void)s, (void)m; }
static void empty(void *s, const void *m) { (void)s, (void)m; ended++; }
static void *results(void *s, int state, int action, const void *m) { (void)action, (void)m; result = state; return s; }
int main(void) {
    static const struct orb_api api = { .size = sizeof(api), .log = log_ };
    struct { bool goes_on; } init = { false };
    struct { void *init; } manager = { &init };
    orb = &api, o_energy = begin, o_empty = empty, o_results = results;
    hk_energy(NULL, NULL), hk_results(&init, CLEARED, 0, NULL);
    assert(result == CLEARED);
    hk_empty(&manager, NULL), hk_results(&init, CLEARED, 0, NULL);
    assert(!ended && result == FAILED);
    hk_results(&init, 0, 1, NULL);
    assert(result == 0);  // Left on the way.
    hk_energy(NULL, NULL), hk_results(&init, CLEARED, 0, NULL);
    assert(result == CLEARED);
    init.goes_on = true, hk_empty(&manager, NULL), hk_results(&init, CLEARED, 0, NULL);
    assert(ended == 1 && result == CLEARED);
    init.goes_on = false, on.now = 0, hk_empty(&manager, NULL);
    assert(ended == 2 && !g_failed);
    puts("all good");
}
