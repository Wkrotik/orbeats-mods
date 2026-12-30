// Song Downloader: gets maps from BeatSaver while the game runs, and shows them without a restart. engine.h does the work on a thread of its own; SongCore
// puts the songs into the game's list. page.h is the page where they are found. Other mods ask for a map through sdk/orbeats_live.h.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdlib.h>
#include "orbeats_helpers.h"
#include "orbeats_live.h"
#include "orbeats_screen.h"
#include "engine.h"

ORB_SWITCH(page, "Browse BeatSaver beside the menu", true)
ORB_SWITCH(shows, "Show downloads above the menu", true)

static const struct orb_live *g_live;
static bool g_ready, g_playing, g_waiting;  // Maps can be asked for. | A song is being played. | Songs were saved that the game doesn't show yet.
static char g_late[MOST_MAPS][38];  // Saved, but only shown after the game's next start.
static int g_lates;

static void say(const char *line) { bs_log("%s", line); }
static bool late(const char *level) {
    for (int i = 0; i < g_lates; i++) if (!strcmp(g_late[i], level)) return true;
    return false;
}

// ---------------------------------------------------------------- for other mods

static bool ready(void) { return g_ready; }
static bool want(const char *hash) { return g_ready && hash && strlen(hash) == MAP_HASH && engine_want(hash, g_live->works()); }
static bool map(const char *hash, struct orb_map *out) {
    static const enum orb_map_step steps[] = { ORB_MAP_NONE, ORB_MAP_WAITING, ORB_MAP_LOADING, ORB_MAP_LOADING, ORB_MAP_CONVERTING, ORB_MAP_ADDING, ORB_MAP_FAILED };
    struct map_state now;
    if (!hash || strlen(hash) != MAP_HASH || !engine_state(hash, &now)) return false;
    memset(out, 0, sizeof(*out));
    out->step = steps[now.step], out->percent = now.step == STEP_LOADING ? now.percent : -1, out->again = now.again;
    memcpy(out->level, now.level, sizeof(out->level)), memcpy(out->title, now.title, sizeof(out->title)), memcpy(out->why, now.why, sizeof(out->why));
    if (now.step != STEP_SAVED) return true;
    if (g_live && g_live->has(now.level)) out->step = ORB_MAP_READY;
    else if (late(now.level)) out->step = ORB_MAP_FAILED, snprintf(out->why, sizeof(out->why), "The song is installed. It is shown after the next start of Beat Saber.");
    return true;
}
__attribute__((visibility("default"))) const struct orb_maps orbeats_maps_v1 = { ORB_MAPS_MARK, ready, want, map };

// ---------------------------------------------------------------- the line above the menu

enum { TITLE = 48 };
static int f_solo;
static struct { struct screen screen; void *text; char said[400]; } g_line;
static void *g_from;  // A text of the game to copy.
// In quotes and not too long. A "<" would begin a tag of the text, so something that nobody sees follows it.
static void title_of(char out[4 * TITLE], const char *title) {
    size_t n = 0, letters = 0;
    n += (size_t)sprintf(out, "\"");
    for (const char *s = title; *s; s++) {
        if ((*s & 0xC0) != 0x80 && ++letters > TITLE - 8) { n += (size_t)sprintf(out + n, "..."); break; }
        out[n++] = *s;
        if (*s == '<') n += (size_t)sprintf(out + n, "\xE2\x80\x8B");
        if (n > 4 * TITLE - 12) break;
    }
    strcpy(out + n, "\"");
}
static void describe(char out[400], const struct map_state *s, const char *level_state) {
    char title[4 * TITLE] = "The map";
    if (s->title[0]) title_of(title, s->title);
    if (s->step == STEP_LOOKING) snprintf(out, 400, "Asking BeatSaver for a map");
    else if (s->step == STEP_LOADING && s->percent >= 0) snprintf(out, 400, "%s from BeatSaver: %d%%", title, s->percent);
    else if (s->step == STEP_LOADING) snprintf(out, 400, "%s from BeatSaver", title);
    else if (s->step == STEP_CONVERTING) snprintf(out, 400, "Preparing %s", title);
    else if (s->step == STEP_SAVED) snprintf(out, 400, "%s %s", title, level_state);
    else snprintf(out, 400, "%s is not installed\n<size=70%%>%s", title, s->why);
}
static void write_line(const char *line) {
    if (!bs_alive(g_line.screen.go)) {
        if (!line[0] || !bs_alive(g_from)) return;
        g_line.screen = new_screen("SongDownloader", (struct vec3){ 0, 2.8f, 4.2f }, (struct vec3){ -10, 0, 0 }, 0.02f, 160, 16);  // Below the clock.
        g_line.text = new_text(g_from, g_line.screen.tr, "", 0, 0, 5, NULL), g_line.said[0] = 0;
        BS_KEEP(g_line);
    }
    if (strcmp(line, g_line.said)) strcpy(g_line.said, line), CALL(text, void, (void *, void *), g_line.text, il2cpp_string_new(line));
}
static void show_progress(void) {  // Ten times a second.
    static uint64_t next, until;
    static int last = -1;  // The map that the line is about. It says for a while how that ended.
    const uint64_t now = sceKernelGetProcessTime();
    struct map_state s;
    char line[400] = "";
    if (now < next) return;
    next = now + 100000;
    for (int i = 0; engine_nth(i, &s); i++) if (s.step > STEP_WAITING && s.step < STEP_SAVED) { last = i, until = 0; break; }
    if (last >= 0 && orb_on(&shows) && engine_nth(last, &s) && s.step > STEP_WAITING) {
        const bool ended = s.step >= STEP_SAVED;
        if (ended && !until) until = now + (s.step == STEP_FAILED ? 8000000 : 4000000);
        if (!ended || now < until) describe(line, &s, g_live->has(s.level) ? "is in your songs" : "is installed. The game shows it after its next start");
        else last = -1;
    }
    write_line(line);
}

#include "page.h"

// ---------------------------------------------------------------- the game's thread

static void show_saved(void) {
    g_waiting = false;
    const bool shown = g_live->refresh();
    struct map_state now;
    for (int i = 0; engine_nth(i, &now); i++)
        if (now.step == STEP_SAVED && !g_live->has(now.level) && !late(now.level) && g_lates < MOST_MAPS) {
            memcpy(g_late[g_lates++], now.level, sizeof(*g_late));
            bs_log("\"%s\" is shown after the game's next start%s", now.title, shown ? ": SongCore left it out" : "");
        }
}
static void (*o_input)(void *, BsMethod *);
static void hk_input(void *self, BsMethod *method) {
    o_input(self, method);
    if (engine_saved()) g_waiting = true;
    if (g_playing) return;
    if (g_waiting) show_saved();  // Not in the middle of a song: the game's list is loaded again.
    show_progress();
    page_frame(orb_on(&page));
}
static void (*o_menu)(void *, bool, bool, bool, BsMethod *);
static void hk_menu(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_menu(self, first, added, enabling, method);
    void *button = BS_FIELD(void *, self, f_solo);
    if (bs_alive(button)) g_from = within(button, k_tmp), BS_KEEP(g_from);
}
static void (*o_begin)(void *, BsMethod *), (*o_end)(void *, BsMethod *);
static void hk_begin(void *self, BsMethod *method) { g_playing = true, o_begin(self, method); }
static void hk_end(void *self, BsMethod *method) { o_end(self, method), g_playing = false; }

static bool start(void) {
    if (!bs_runtime_ready()) return false;
    const bool menus = ui_ready() && screen_ready();
    if (!menus || (f_solo = bs_field("MainMenuViewController", "_soloButton")) < 0 || !bs_hook("MainMenuViewController", "DidActivate", 3, (void *)hk_menu, (void **)&o_menu)) bs_log("downloads are not shown in the menu");
    g_live = orb_from_other(ORB_LIVE_SYMBOL, ORB_LIVE_MARK);
    if (!g_live) { bs_log("needs SongCore 2.1.0 or newer"); return false; }
    if (!bs_hook("AudioTimeSyncController", "Start", 0, (void *)hk_begin, (void **)&o_begin) || !bs_hook("AudioTimeSyncController", "OnDestroy", 0, (void *)hk_end, (void **)&o_end)
        || !bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_input, (void **)&o_input)) return false;
    if (!(g_ready = engine_start(say))) bs_log("no memory for downloads");
    else if (!menus || !page_start()) bs_log("no page beside the menu");
    return true;
}
ORB_MOD("Song Downloader", start, &page, &shows)
