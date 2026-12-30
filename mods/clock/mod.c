// Clock: what time it is, or how long you have been playing, in the menu and in songs.
// It does what ClockMod for Quest does (EnderdracheLP/ClockMod d2d772f, which has no license); the code is our own. Not here: stopwatches and the battery of the headset, which has none.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include "orbeats_screen.h"
#include "orbeats_player.h"

ORB_CHOICE(shows, "It shows", 0, "Time", "Time and how long you play", "How long you play")
ORB_SWITCH(twelve, "12 hours, with AM and PM", false)
ORB_SWITCH(seconds, "Seconds", false)
ORB_CHOICE(place, "Place", 0, "Above", "On the floor")
ORB_SWITCH(in_song, "Also in songs", true)
ORB_COLOR(paint, "Color", 0xFFFFFF)
ORB_NUMBER(big, "Size", 100, 40, 300, 10, 0, "%")
ORB_NUMBER(side, "Move to the right", 0, -50, 50, 1, 1, " m")
ORB_NUMBER(up, "Move up", 0, -30, 50, 1, 1, " m")
ORB_NUMBER(away, "Move away", 0, -50, 50, 1, 1, " m")
ORB_MORE(&big.option, &side.option, &up.option, &away.option)

#define FIELDS(X) X(solo, "MainMenuViewController", "_soloButton") X(score, "ScoreUIController", "_scoreText")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X

// ---- The time of the PS4, in seconds since midnight. The game does not always load the first library; the second one is always there.
struct rtc { uint16_t year, month, day, hour, minute, second; uint32_t microsecond; };
struct since_1970 { int64_t seconds, microseconds; };
static int (*rtc_now)(struct rtc *), (*utc_now)(struct since_1970 *), (*to_local)(int64_t utc, int64_t *local, void *zone, uint64_t *summer);
static void *system_function(const char *name) {
    void *code = NULL;
    for (int module = 0; module < 1024; module++) if (sceKernelDlsym(module, name, &code) == 0 && code) return code;
    return NULL;
}
static int time_of_day(void) {
    struct rtc t = { 0 };
    if (rtc_now && rtc_now(&t) == 0 && t.hour < 24 && t.minute < 60 && t.second < 60) return t.hour * 3600 + t.minute * 60 + t.second;
    struct since_1970 utc = { 0, 0 };
    int64_t local = 0, zone[2];
    uint64_t summer;
    return utc_now && to_local && utc_now(&utc) == 0 && to_local(utc.seconds, &local, zone, &summer) == 0 && local > 0 ? (int)(local % 86400) : -1;
}
static void describe(char *out, size_t size, int day, int played) {
    size_t n = 0;
    out[0] = 0;
    if (shows.now < 2 && day >= 0) {
        const int hour = day / 3600, shown = twelve.now ? (hour + 11) % 12 + 1 : hour;
        n += (size_t)snprintf(out, size, twelve.now ? "%d:%02d" : "%02d:%02d", shown, day / 60 % 60);
        if (seconds.now) n += (size_t)snprintf(out + n, size - n, ":%02d", day % 60);
        if (twelve.now) n += (size_t)snprintf(out + n, size - n, " %s", hour < 12 ? "AM" : "PM");
    }
    if (shows.now == 1) n += (size_t)snprintf(out + n, size - n, "  <size=70%%>");
    if (shows.now) n += (size_t)snprintf(out + n, size - n, "%d:%02d", played / 3600, played / 60 % 60);
    if (shows.now && seconds.now) snprintf(out + n, size - n, ":%02d", played % 60);
}

// ---- One screen in the menu, which stays there, and one in each song.
struct clock { struct screen screen; void *text; char said[64]; int as[6]; };  // as: the options it was made with.
static struct clock g_menu, g_song;
static void *g_from[2];  // Texts of the game to copy.
static void tick(struct clock *c, bool song) {
    static uint64_t last[2];
    const uint64_t now = sceKernelGetProcessTime() / 250000;  // Four times a second.
    if (now == last[song]) return;
    last[song] = now;
    const int as[6] = { place.now, paint.now, big.option.now, side.option.now, up.option.now, away.option.now };
    if (memcmp(as, c->as, sizeof(as))) remove_screen(&c->screen);
    if (!bs_alive(c->screen.go)) {
        if (!bs_alive(g_from[song])) return;
        memcpy(c->as, as, sizeof(as));
        const bool floor = place.now;
        c->said[0] = 0;
        struct vec3 at = floor ? (struct vec3){ 0, 0.05f, 1.3f } : song ? (struct vec3){ 0, 3.4f, 7 } : (struct vec3){ 0, 3.1f, 4.2f };
        at.x += orb_number(&side), at.y += orb_number(&up), at.z += orb_number(&away);
        c->screen = new_screen("Clock", at, (struct vec3){ floor ? 60 : -10, 0, 0 }, (song && !floor ? 0.04f : 0.02f) * orb_number(&big) / 100, 100, 12);
        c->text = new_text(g_from[song], c->screen.tr, "", 0, 0, 7, NULL);
        CALL(text_color, void, (void *, struct rgba), c->text, (struct rgba){ orb_part(&paint, 0), orb_part(&paint, 1), orb_part(&paint, 2), 1 });
        BS_KEEP(c->screen), BS_KEEP(c->text);
    }
    char line[64];
    describe(line, sizeof(line), time_of_day(), (int)(sceKernelGetProcessTime() / 1000000));
    if (strcmp(line, c->said)) strcpy(c->said, line), CALL(text, void, (void *, void *), c->text, il2cpp_string_new(line));
}
static void (*o_menu)(void *, bool, bool, bool, BsMethod *), (*o_input)(void *, BsMethod *), (*o_score)(void *, BsMethod *), (*o_update)(void *, BsMethod *);
static void hk_menu(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_menu(self, first, added, enabling, method);
    void *button = BS_FIELD(void *, self, f_solo);
    if (bs_alive(button)) g_from[0] = within(button, k_tmp), BS_KEEP(g_from);
}
static bool g_playing;
static void hk_input(void *self, BsMethod *method) { o_input(self, method); if (!g_playing) tick(&g_menu, false); }
static void hk_score(void *self, BsMethod *method) { o_score(self, method), g_from[1] = BS_FIELD(void *, self, f_score), BS_KEEP(g_from), remove_screen(&g_song.screen); }
static void hk_update(void *self, BsMethod *method) { o_update(self, method); if (orb_on(&in_song)) tick(&g_song, true), player_carry(g_song.screen.tr); }
static void (*o_begin)(void *, BsMethod *), (*o_end)(void *, BsMethod *);
static void hk_begin(void *self, BsMethod *method) { o_begin(self, method), player_song(), g_playing = true; }
static void hk_end(void *self, BsMethod *method) { o_end(self, method), g_playing = false; }

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && screen_ready();
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
    if (!(*(void **)&rtc_now = system_function("sceRtcGetCurrentClockLocalTime"))) *(void **)&utc_now = system_function("sceKernelGettimeofday"), *(void **)&to_local = system_function("sceKernelConvertUtcToLocaltime");
    if (time_of_day() < 0) bs_log("the PS4 does not say what time it is");
    if (!player_ready()) bs_log("the clock stays behind when a map moves the player");
    return ok && bs_hook("MainMenuViewController", "DidActivate", 3, (void *)hk_menu, (void **)&o_menu) && bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_input, (void **)&o_input)
        && bs_hook("ScoreUIController", "Start", 0, (void *)hk_score, (void **)&o_score) && bs_hook("AudioTimeSyncController", "Update", 0, (void *)hk_update, (void **)&o_update)
        && bs_hook("AudioTimeSyncController", "Start", 0, (void *)hk_begin, (void **)&o_begin) && bs_hook("AudioTimeSyncController", "OnDestroy", 0, (void *)hk_end, (void **)&o_end);
}
ORB_MOD("Clock", start, &shows, &twelve, &seconds, &place, &in_song, &paint)
