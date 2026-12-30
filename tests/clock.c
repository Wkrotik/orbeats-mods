// What the clock says, and where it is.
#define MOD_ID "clock"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/clock/mod.c"
static struct rtc now_is = { 2026, 12, 29, 0, 5, 9, 0 };
static int get_rtc(struct rtc *t) { return *t = now_is, 0; }
static int get_utc(struct since_1970 *t) { return *t = (struct since_1970){ 86400 * 20000ll + 12 * 3600 + 60, 5 }, 0; }
static int get_local(int64_t utc, int64_t *local, void *zone, uint64_t *summer) { return assert(zone && summer), *local = utc + 3600, 0; }
static bool old;
static void *symbol(int module, const char *name) {
    if (module == 3 && !old && !strcmp(name, "sceRtcGetCurrentClockLocalTime")) return (void *)get_rtc;
    return module != 1 ? NULL : !strcmp(name, "sceKernelGettimeofday") ? (void *)get_utc : !strcmp(name, "sceKernelConvertUtcToLocaltime") ? (void *)get_local : NULL;
}
static char said[100];
static int written;
static void set_text(void *label, void *text) { assert(label), written++, snprintf(said, sizeof(said), "%s", game_text(text)); }
static const char *text_at(int hour, int minute, int second, int played) { static char out[64]; describe(out, sizeof(out), hour * 3600 + minute * 60 + second, played); return out; }
static struct rgba colored;
static void set_color(void *label, struct rgba c) { assert(label), colored = c; }
int main(void) {
    orb = &game_api, game_menus(), module_symbol = symbol;
    DEF("TMPro.TMP_Text", "set_color", 1, set_color);
    DEF("TMPro.TMP_Text", "set_text", 1, set_text);
    assert(time_of_day() == -1 && !strcmp(text_at(0, 0, -1, 0), ""));
    old = true, assert(start() && !rtc_now && time_of_day() == 13 * 3600 + 60), memset(game_hooks, 0, sizeof(game_hooks));
    old = false, assert(start() && rtc_now == get_rtc && time_of_day() == 309);
    assert(!strcmp(text_at(0, 5, 9, 0), "00:05"));
    seconds.now = 1, assert(!strcmp(text_at(23, 5, 9, 0), "23:05:09"));
    twelve.now = 1, assert(!strcmp(text_at(0, 5, 9, 0), "12:05:09 AM") && !strcmp(text_at(12, 0, 0, 0), "12:00:00 PM") && !strcmp(text_at(23, 0, 0, 0), "11:00:00 PM"));
    seconds.now = twelve.now = 0, shows.now = 1, assert(!strcmp(text_at(9, 5, 9, 3700), "09:05  <size=70%>1:01"));
    shows.now = 2, seconds.now = 1, assert(!strcmp(text_at(9, 5, 9, 3700), "1:01:40"));
    shows.now = seconds.now = 0;

    void *menu = game_new("MainMenuViewController"), *input = game_new("input"), *song = game_new("song"), *score = game_new("ScoreUIController");
#define FRAME(us) (clock_now = (us) + 1, GAME("VRUIControls.VRInputModule", "Process", (void *, void *), input, NULL))
#define SONG(us) (clock_now = (us) + 1, GAME("AudioTimeSyncController", "Update", (void *, void *), song, NULL))
    FRAME(1000000), assert(!menu_count);
    ORB_FIELD(void *, menu, f_solo) = game_new("button"), GAME("MainMenuViewController", "DidActivate", (void *, bool, bool, bool, void *), menu, true, true, true, NULL);
    FRAME(1100000), assert(!menu_count), FRAME(2000000), assert(written == 2 && !strcmp(said, "00:05"));  // The first one empties the copy.
    FRAME(3000000), assert(written == 2), now_is.minute = 6, FRAME(3100000), assert(written == 2), FRAME(4000000), assert(written == 3 && !strcmp(said, "00:06"));
    GAME("AudioTimeSyncController", "Start", (void *, void *), song, NULL), now_is.minute = 7, FRAME(5000000), assert(written == 3);  // Not while a song is on.
    SONG(5000000), assert(!g_song.screen.go);
    ORB_FIELD(void *, score, f_score) = game_new("text"), GAME("ScoreUIController", "Start", (void *, void *), score, NULL), SONG(6000000), assert(g_song.screen.go && !strcmp(said, "00:07"));
    GAME("AudioTimeSyncController", "OnDestroy", (void *, void *), song, NULL), FRAME(7000000), assert(!strcmp(g_menu.said, "00:07"));
    void *const old_place = g_song.screen.go;
    side.option.now += 5, paint.now = 0xFF0000, SONG(7500000), assert(g_song.screen.go && g_song.screen.go != old_place && colored.g == 0 && colored.r == 1);  // Moved while it is there.
    in_song.now = 0, GAME("ScoreUIController", "Start", (void *, void *), score, NULL), SONG(8000000), assert(!g_song.screen.go);
    puts("texts, menu and songs: all good");
}
