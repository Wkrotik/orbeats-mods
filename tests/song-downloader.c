// The part of Song Downloader that runs on the game's thread: what other mods are told, and when SongCore is asked to show the songs. The rest is in song_downloader.py.
#define MOD_ID "song-downloader"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/song-downloader/mod.c"
#include "live.h"

#define A "0123456789abcdef0123456789abcdef01234567"
#define B "1123456789abcdef0123456789abcdef01234567"
static struct map_state maps[2];
static bool saved_now, both = true, can = true;
static int wants, started;
static unsigned wanted_mods;
static bool memory = true;
bool engine_start(void (*log)(const char *line)) { log("ready"), started++; return memory; }
bool engine_want(const char *hash, unsigned mods) { assert(!strcmp(hash, A)), wants++, wanted_mods = mods; return true; }
bool engine_state(const char *hash, struct map_state *out) { const int i = hash[0] - '0'; return maps[i].step ? *out = maps[i], true : false; }
bool engine_nth(int i, struct map_state *out) { return i < 2 ? *out = maps[i], true : false; }
bool engine_saved(void) { const bool now = saved_now; return saved_now = false, now; }

static char in_game[2][38];
static bool has(const char *level) { return !strcmp(level, in_game[0]) || !strcmp(level, in_game[1]); }
static bool refreshes(void) {
    songs_added++;
    for (int i = 0; i < 2 && can; i++) if (maps[i].step == STEP_SAVED && (both || !i)) strcpy(in_game[i], maps[i].level);
    return can;
}
static void frame(void) { clock_now += 200000; GAME("VRUIControls.VRInputModule", "Process", (void *, void *), &songs_live, NULL); }
static enum orb_map_step step_of(const char *hash) { struct orb_map m; return orbeats_maps_v1.map(hash, &m) ? m.step : ORB_MAP_NONE; }

static void write_text(void *tmp, void *text) { MENU(tmp).name = strdup(game_text(text)); }
static const char *line(void) { return g_line.text ? MENU(g_line.text).name : ""; }

int main(void) {
    orb = &game_api, game_menus();
    DEF("TMPro.TMP_Text", "set_text", 1, write_text);
    assert(!start() && strstr(game_log, "needs SongCore") && !started && !orbeats_maps_v1.want(A));
    songs_live.refresh = refreshes, songs_live.has = has, songs_work = 5, module_symbol = live_symbol;
    memory = false, assert(start() && !orbeats_maps_v1.ready() && !orbeats_maps_v1.want(A)), memory = true, memset(game_hooks, 0, sizeof(game_hooks)), started = 0;
    assert(start() && orbeats_maps_v1.ready() && started == 1 && !strcmp(orbeats_maps_v1.mark, ORB_MAPS_MARK));

    struct orb_map m;
    assert(!orbeats_maps_v1.want(NULL) && !orbeats_maps_v1.want("12") && !orbeats_maps_v1.want(A "0") && !wants && orbeats_maps_v1.want(A) && wants == 1 && wanted_mods == 5);
    assert(!orbeats_maps_v1.map(A, &m) && !orbeats_maps_v1.map("x", &m) && !orbeats_maps_v1.map(NULL, &m));
    static const struct { enum step in; enum orb_map_step out; int percent; } steps[] = { { STEP_WAITING, ORB_MAP_WAITING, -1 }, { STEP_LOOKING, ORB_MAP_LOADING, -1 }, { STEP_LOADING, ORB_MAP_LOADING, 40 }, { STEP_CONVERTING, ORB_MAP_CONVERTING, -1 } };
    for (int i = 0; i < 4; i++) {
        maps[0] = (struct map_state){ steps[i].in, 40, false, "", "Title", "" }, frame();
        assert(orbeats_maps_v1.map(A, &m) && m.step == steps[i].out && m.percent == steps[i].percent && !strcmp(m.title, "Title") && !songs_added);
    }
    maps[0] = (struct map_state){ STEP_FAILED, 0, true, "", "Title", "No." }, assert(orbeats_maps_v1.map(A, &m) && m.step == ORB_MAP_FAILED && m.again && !strcmp(m.why, "No."));

    // Saved: the list of songs is loaded again in the next frame, but never in the middle of a song.
    maps[0] = (struct map_state){ STEP_SAVED, 100, false, "bsd_additive_1", "Title", "" };
    GAME("AudioTimeSyncController", "Start", (void *, void *), &m, NULL), saved_now = true, frame(), frame(), assert(!songs_added && step_of(A) == ORB_MAP_ADDING);
    GAME("AudioTimeSyncController", "OnDestroy", (void *, void *), &m, NULL), frame(), assert(songs_added == 1 && orbeats_maps_v1.map(A, &m) && m.step == ORB_MAP_READY && !strcmp(m.level, "bsd_additive_1"));
    frame(), assert(songs_added == 1);

    // SongCore leaves one out, or can't load the list again: both are there after the game's next start.
    both = false, saved_now = true, maps[1] = (struct map_state){ STEP_SAVED, 100, false, "bsd_additive_2", "Other", "" }, frame();
    assert(songs_added == 2 && step_of(A) == ORB_MAP_READY && orbeats_maps_v1.map(B, &m) && m.step == ORB_MAP_FAILED && !m.again && strstr(m.why, "next start") && strstr(game_log, "\"Other\" is shown after the game's next start: SongCore left it out"));
    in_game[0][0] = 0, can = false, saved_now = true, frame(), assert(songs_added == 3 && step_of(A) == ORB_MAP_FAILED && g_lates == 2);
    both = can = true, saved_now = true, frame(), assert(step_of(A) == ORB_MAP_READY && step_of(B) == ORB_MAP_READY);
    // The line above the menu.
    void *menu = game_new("MainMenuViewController");
    AT(menu, "MainMenuViewController", "_soloButton", void *) = menu_new(menu, NULL);
#define LINE(want) (frame(), strcmp(line(), want) ? fprintf(stderr, "line %d: %s\n", __LINE__, line()), abort() : (void)0)
    memset(maps, 0, sizeof(maps)), maps[0] = (struct map_state){ STEP_LOADING, 45, false, "", "Title", "" }, frame(), assert(!g_line.screen.go);  // Nothing to copy a text from yet.
    GAME("MainMenuViewController", "DidActivate", (void *, bool, bool, bool, void *), menu, true, true, false, NULL);
    LINE("\"Title\" from BeatSaver: 45%"), assert(game_kept(g_line.screen.go) && game_kept(g_line.text) && game_kept(g_from)), maps[0].percent = -1, LINE("\"Title\" from BeatSaver"), maps[0].step = STEP_LOOKING, LINE("Asking BeatSaver for a map"), maps[0].step = STEP_CONVERTING, LINE("Preparing \"Title\"");
    strcpy(maps[0].title, "A <b>\xC3\xA9 title that is much longer than there is room for in this line"), frame(), assert(strstr(line(), "Preparing \"A <\xE2\x80\x8B" "b>\xC3\xA9 title that is") && strstr(line(), "...\""));
    strcpy(maps[0].title, "Title"), strcpy(maps[0].level, "bsd_additive_1"), maps[0].step = STEP_SAVED, strcpy(in_game[0], "bsd_additive_1"), LINE("\"Title\" is in your songs");
    for (int i = 0; i < 18; i++) frame();
    LINE("\"Title\" is in your songs"), frame(), LINE("");
    maps[0].step = STEP_LOADING, frame(), maps[0].step = STEP_FAILED, strcpy(maps[0].why, "No."), LINE("\"Title\" is not installed\n<size=70%>No."), maps[0].title[0] = 0, LINE("The map is not installed\n<size=70%>No.");
    maps[1].step = STEP_LOADING, maps[1].percent = 0, strcpy(maps[1].title, "Other"), LINE("\"Other\" from BeatSaver: 0%"), shows.now = 0, LINE(""), shows.now = 1, LINE("\"Other\" from BeatSaver: 0%");
    ((struct object *)g_line.screen.go)->alive = NULL, LINE("\"Other\" from BeatSaver: 0%");  // The game has built its menu again.
    puts("what other mods see, and the right moment: all good");
    return 0;
}
