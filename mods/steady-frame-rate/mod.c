// Steady Frame Rate: a lower resolution for as long as frames come late, and a counter.
// The counter and the idea of a changing resolution are from GraphicsTweaks for Quest (FrozenAlex/GraphicsTweaks, which has no license); the code is our own.
// The fixed settings are in the mod Performance.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include <stdlib.h>
#include "orbeats_screen.h"
#include "orbeats_player.h"

ORB_CHOICE(lowest, "Lower the resolution when frames are late", 2, "Never", "Down to 90%", "Down to 80%", "Down to 70%", "Down to 60%")
ORB_CHOICE(counter, "Frame rate in songs", 0, "Hidden", "Frames per second", "With late frames and resolution")
ORB_CHOICE(place, "Its place", 0, "Above, on the right", "On the floor")

// ---- When to change it. Times are in microseconds, the resolution in percent.
enum { FULL = 100, DOWN = 10, UP = 5, LOOK = 45, FIRST = 90, CALM = 4000000, MOST_CALM = 60000000, LONGEST = 500000 };
static struct pace {
    int percent, frames, late, before;  // before: late frames when it first went down.
    int stuck;                          // How often it was late at the lowest one.
    bool gave_up, raised;
    uint32_t target, calm, wait;
    uint32_t first[FIRST];
    int firsts;
} g_pace;
static void pace_reset(struct pace *p) { *p = (struct pace){ .percent = FULL, .wait = CALM }; }

// What the headset asks for: 60, 90 or 120 frames per second. A frame can come late but never early, so the quick ones tell.
static uint32_t usual(uint32_t *took, int n) {
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && took[k - 1] > took[k]; k--) { const uint32_t t = took[k]; took[k] = took[k - 1], took[k - 1] = t; }
    static const uint32_t RATES[] = { 8333, 11111, 16667 };
    uint32_t best = RATES[0];
    const int64_t quick = took[n / 5];
    for (int i = 1; i < 3; i++) if (llabs(quick - RATES[i]) < llabs(quick - best)) best = RATES[i];
    return best;
}
static bool is_late(const struct pace *p, uint32_t took) { return p->target && took > p->target + p->target / 3; }

// After each frame. Returns whether the resolution is another one now.
static bool pace_frame(struct pace *p, uint32_t took, int floor) {
    if (took >= LONGEST) { p->frames = p->late = 0; return false; }  // Loading, or the game was not shown.
    if (!p->target) {
        p->first[p->firsts++] = took;
        if (p->firsts == FIRST) p->target = usual(p->first, FIRST);
        return false;
    }
    if (p->gave_up || floor >= FULL) return false;
    p->late += is_late(p, took), p->calm += took;
    if (++p->frames < LOOK && !(p->raised && p->late >= 3)) return false;  // Going up was too much: that is undone at once.
    const int late = p->late, was = p->percent;
    p->frames = p->late = 0;
    if (late >= 3) {
        if (p->percent > floor) {
            if (p->percent == FULL) p->before = late;
            if (p->raised) p->wait = p->wait * 2 < MOST_CALM ? p->wait * 2 : MOST_CALM;  // It needed the lower one: try again later than last time.
            p->percent = p->percent - DOWN > floor ? p->percent - DOWN : floor, p->stuck = 0;
        } else if (late * 2 > p->before && ++p->stuck >= 12) p->percent = FULL, p->gave_up = true;  // It is not the drawing that takes so long.
        p->calm = 0, p->raised = false;
    } else if (late) p->calm = 0;
    else if (p->percent < FULL && p->calm >= p->wait) p->percent = p->percent + UP < FULL ? p->percent + UP : FULL, p->calm = 0, p->raised = true, p->stuck = 0;
    return p->percent != was;
}

// ---- In the game
static BsMethod *m_scale;
static int f_score;
static void use(int percent) { ORB_CODE(m_scale, void, float)((float)percent / 100, m_scale); }

static struct { struct screen screen; void *text, *from; uint64_t since; int frames, late; char said[80]; } g_shown;
static uint64_t g_last;
static int g_lows, g_lowest;
static void count(uint64_t now, bool late) {
    g_shown.frames++, g_shown.late += late;
    if (!g_shown.since || now - g_shown.since > 2000000) { g_shown.since = now, g_shown.frames = g_shown.late = 0; return; }
    if (now - g_shown.since < 500000) return;
    const int fps = (int)(((uint64_t)g_shown.frames * 1000000 + (now - g_shown.since) / 2) / (now - g_shown.since)), missed = g_shown.late;
    g_shown.since = now, g_shown.frames = g_shown.late = 0;
    if (!counter.now) { remove_screen(&g_shown.screen); return; }
    if (!bs_alive(g_shown.screen.go)) {
        if (!bs_alive(g_shown.from)) return;
        const bool floor = place.now;
        g_shown.said[0] = 0;
        g_shown.screen = new_screen("Frame rate", floor ? (struct vec3){ 0.55f, 0.05f, 1.3f } : (struct vec3){ 2.6f, 3.4f, 7 }, (struct vec3){ floor ? 60 : -10, 0, 0 }, floor ? 0.008f : 0.05f, 60, 12);
        g_shown.text = new_text(g_shown.from, g_shown.screen.tr, "", 0, 0, 5, NULL);
        BS_KEEP(g_shown.screen), BS_KEEP(g_shown.text);
    }
    char line[80];
    if (counter.now == 1) snprintf(line, sizeof(line), "%d", fps);
    else snprintf(line, sizeof(line), "%d  <size=70%%>%d late  %d%%", fps, missed, g_pace.percent);
    if (strcmp(line, g_shown.said)) strcpy(g_shown.said, line), CALL(text, void, (void *, void *), g_shown.text, il2cpp_string_new(line));
}

static void (*o_begin)(void *, BsMethod *), (*o_end)(void *, BsMethod *), (*o_update)(void *, BsMethod *), (*o_score)(void *, BsMethod *);
static void hk_begin(void *self, BsMethod *method) { o_begin(self, method), player_song(), pace_reset(&g_pace), use(FULL), g_last = g_shown.since = 0, g_lows = 0, g_lowest = FULL; }
static void hk_end(void *self, BsMethod *method) {
    o_end(self, method), use(FULL);  // The menu, and the next song, begin with the full one.
    if (g_lows) bs_log("the resolution went down %d times, to %d%% at the lowest%s", g_lows, g_lowest, g_pace.gave_up ? ". It did not help, so the rest of the song had the full one" : "");
    pace_reset(&g_pace), g_lows = 0, g_last = 0;
}
static void hk_update(void *self, BsMethod *method) {  // Once per frame while a song is loaded.
    o_update(self, method);
    const uint64_t now = sceKernelGetProcessTime(), took = now - g_last;
    const bool first = !g_last;
    g_last = now;
    if (first) return;
    const uint32_t us = took < LONGEST ? (uint32_t)took : LONGEST;
    const int before = g_pace.percent, floor = FULL - DOWN * lowest.now;
    if (g_pace.percent < floor) g_pace.percent = floor, use(floor);  // Another choice in the pause menu.
    if (pace_frame(&g_pace, us, floor)) use(g_pace.percent);
    if (g_pace.percent < before) g_lows++, g_lowest = g_pace.percent < g_lowest ? g_pace.percent : g_lowest;
    count(now, is_late(&g_pace, us)), player_carry(g_shown.screen.tr);
}
static void hk_score(void *self, BsMethod *method) { o_score(self, method), g_shown.from = BS_FIELD(void *, self, f_score), BS_KEEP(g_shown.from), remove_screen(&g_shown.screen); }

static bool start(void) {
    pace_reset(&g_pace);
    if (bs_runtime_ready() && !player_ready()) bs_log("the display stays behind when a map moves the player");
    return bs_runtime_ready() && ui_ready() && screen_ready() && (m_scale = bs_method("UnityEngine.XR.XRSettings", "set_renderViewportScale", 1)) && (f_score = bs_field("ScoreUIController", "_scoreText")) >= 0
        && bs_hook("AudioTimeSyncController", "Start", 0, (void *)hk_begin, (void **)&o_begin) && bs_hook("AudioTimeSyncController", "OnDestroy", 0, (void *)hk_end, (void **)&o_end)
        && bs_hook("AudioTimeSyncController", "Update", 0, (void *)hk_update, (void **)&o_update) && bs_hook("ScoreUIController", "Start", 0, (void *)hk_score, (void **)&o_score);
}
ORB_MOD("Steady Frame Rate", start, &lowest, &counter, &place)
