// While a replay runs: jump back and forth, change the speed, see it from outside, and what time it is.
// The jump is that of Heck's ReLoader (Aeroluna, MIT): the notes in the air dissolve, the map is read again from its start, and the music goes to the new time.
// What the options are is after the Replay mod for Quest by Metalit; it has no license, so nothing here is taken from it.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_screen.h"
#include "orbeats_player.h"

#define WATCH_FIELDS(X) \
    X(audio, "AudioTimeSyncController", "_audioSource") X(scale, "AudioTimeSyncController", "_timeScale") X(song_start, "AudioTimeSyncController", "_startSongTime") \
    X(objects, "BeatmapObjectManager", "_allBeatmapObjects") X(sound_objects, "NoteCutSoundEffectManager", "_beatmapObjectManager") X(sound_audio, "NoteCutSoundEffectManager", "_audioManager") \
    X(sound_a, "NoteCutSoundEffectManager", "_prevNoteATime") X(sound_b, "NoteCutSoundEffectManager", "_prevNoteBTime") \
    X(callbacks, "BeatmapCallbacksUpdater", "_beatmapCallbacksController") X(lists, "BeatmapCallbacksController", "_callbacksInTimes") X(filter, "BeatmapCallbacksController", "_startFilterTime") \
    X(before, "BeatmapCallbacksController", "_prevSongTime") X(last_node, "CallbacksInTime", "lastProcessedNode") X(note_times, "ScoreController", "_sortedNoteTimesWithoutScoringElements") \
    X(pause_bar, "PauseMenuManager", "_levelBar") X(pause_text, "PauseMenuManager", "_backButtonText") X(score_text, "ScoreUIController", "_scoreText") \
    X(focus, "PSVRHelper", "_hasInputFocus") X(vr_focus, "PSVRHelper", "_hasVrFocus") X(devices, "PSVRHelper", "_psvrDeviceManager")
#define WATCH_METHODS(X) \
    X(seek, "AudioTimeSyncController", "SeekTo", 1) X(length, "AudioTimeSyncController", "get_songLength", 0) X(audio_pitch, "UnityEngine.AudioSource", "set_pitch", 1) X(music_pitch, "AudioManagerSO", "set_musicPitch", 1) \
    X(no_fail, "GameEnergyCounter", "set_noFail", 1) X(trigger, "PSVRHelper", "GetTriggerValue", 1)
#define WATCH_CLASSES(X) \
    X(sounds, "NoteCutSoundEffectManager") X(updater, "BeatmapCallbacksUpdater") X(points, "ScoreController") X(energy, "GameEnergyCounter") X(helper, "PSVRHelper") X(score_ui, "ScoreUIController")
#define X(id, cls, name) static int f_##id;
WATCH_FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
WATCH_METHODS(X)
#undef X
#define X(id, cls) static BsClass *k_##id;
WATCH_CLASSES(X)
#undef X

ORB_NUMBER(speed, "Speed", 100, 30, 200, 10, 0, "%")
ORB_CHOICE(skip, "Triggers jump back and forth", 1, "Off", "5 seconds", "10 seconds", "30 seconds")
ORB_SWITCH(said, "Show the time in a replay", true)
ORB_SWITCH(panel, "Buttons in the pause menu", true)

static struct {
    void *sounds, *updater, *helper;  // Of this song
    float base, speed, jump;          // The speed of the song itself; what it is multiplied with; where to go, or -1
    bool tuned, down[2], ready;
    double told;                      // When the time was written last
} g_watch;
static struct { struct screen screen; void *text; } g_time;
static struct { struct screen screen; void *owner, *button[7], *label[7], *text; } g_panel;
enum { BACK_30, BACK_10, ON_10, ON_30, SLOWER, FASTER, VIEW };

static bool watch_ready(void) {
    bool ok = ui_ready() && screen_ready();
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    WATCH_FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    WATCH_METHODS(X)
#undef X
#define X(id, cls) ok = ok && (k_##id = bs_class(cls));
    WATCH_CLASSES(X)
#undef X
    player_ready();
    return g_watch.ready = ok;
}
static void *all_of(BsClass *k) { return CALL(all_of_type, void *, (void *), type_object(k)); }
static void *used_one(BsClass *k, int field) {  // The one of this song: one that the game only copies has nothing in the field.
    void *all = all_of(k);
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *one = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i);
        if (bs_alive(one) && BS_FIELD(void *, one, field)) return one;
    }
    return NULL;
}

static void watch_begin(void *clock) {
    const bool ready = g_watch.ready;
    memset(&g_watch, 0, sizeof(g_watch)), g_watch.ready = ready, g_watch.jump = g_watch.told = -1, g_watch.speed = orb_number(&speed) / 100;
    g_watch.down[0] = g_watch.down[1] = true;  // The one that started the replay has to be let go first.
    if (!ready) return;
    player_song();
    g_watch.base = BS_FIELD(float, clock, f_scale);
    g_watch.sounds = used_one(k_sounds, f_sound_objects), g_watch.updater = used_one(k_updater, f_callbacks), g_watch.helper = used_one(k_helper, f_devices);
    BS_KEEP(g_watch.sounds), BS_KEEP(g_watch.updater), BS_KEEP(g_watch.helper);
    remove_screen(&g_time.screen);
    if (!g_watch.sounds || !g_watch.updater) bs_log("NOT FOUND what a jump needs in this song");
}
static void set_pitch_of_music(float value) { if (bs_alive(g_watch.sounds)) CALL(music_pitch, void, (void *, float), BS_FIELD(void *, g_watch.sounds, f_sound_audio), value); }

// The game works out its times from here on.
static void set_song_time(void *clock, float to) { BS_FIELD(float, clock, f_song_start) = to, CALL(seek, void, (void *, float), clock, 0); }

static void clear_notes(void) {
    static const void *(*method_of)(void *, const char *, int);
    if (!method_of) method_of = (const void *(*)(void *, const char *, int))orb->runtime("il2cpp_class_get_method_from_name");
    void *list = BS_FIELD(void *, BS_FIELD(void *, g_watch.sounds, f_sound_objects), f_objects), *items = list ? BS_FIELD(void *, list, 0x10) : NULL, *now[512];
    int count = items ? BS_FIELD(int, list, 0x18) : 0;
    if (count > 512) count = 512;
    for (int i = 0; i < count; i++) now[i] = BS_FIELD(void *, items, 0x20 + 8 * (size_t)i);  // The list can change below.
    for (int i = 0; i < count; i++) {
        if (!bs_alive(now[i])) continue;
        const void *dissolve = method_of ? method_of(BS_FIELD(void *, now[i], 0), "Dissolve", 1) : NULL;
        if (dissolve) BS_CODE(dissolve, void, void *, float)(now[i], 0.1f, dissolve);
    }
    // The points wait for every note that was made. These are neither cut nor missed any more.
    void *points = all_of(k_points);
    for (int i = 0; points && i < BS_FIELD(int, points, 0x18); i++) {
        void *times = BS_FIELD(void *, BS_FIELD(void *, points, 0x20 + 8 * (size_t)i), f_note_times);
        if (times) BS_FIELD(int, times, 0x18) = 0;
    }
}
static void read_map_again(float from) {
    void *callbacks = BS_FIELD(void *, g_watch.updater, f_callbacks), *lists = BS_FIELD(void *, callbacks, f_lists), *entries = lists ? BS_FIELD(void *, lists, 0x18) : NULL;
    struct entry { int hash, next; float key; void *value; };  // Of a Dictionary<float, CallbacksInTime>
    for (int i = 0, n = entries ? BS_FIELD(int, lists, 0x20) : 0; i < n; i++) {
        const struct entry *e = &BS_FIELD(struct entry, entries, 0x20 + sizeof(struct entry) * (size_t)i);
        if (e->hash >= 0 && e->value) BS_FIELD(void *, e->value, f_last_node) = NULL;
    }
    BS_FIELD(float, callbacks, f_before) = 0, BS_FIELD(float, callbacks, f_filter) = from;  // Lights and turns from the start, notes from here.
    BS_FIELD(float, g_watch.sounds, f_sound_a) = BS_FIELD(float, g_watch.sounds, f_sound_b) = 0;
}
static float watch_end(void *clock, float last) { const float end = CALL(length, float, (void *), clock) - 1; return last < end ? last : end; }
static float watch_target(float now, float by, float end) { const float to = now + by; return to < 0.1f ? 0.1f : to > end ? (now > end ? now : end) : to; }
static void watch_jump(void *clock, float by, float end) {
    g_watch.jump = watch_target(g_watch.jump >= 0 ? g_watch.jump : BS_FIELD(float, clock, f_time), by, end);
}
static void watch_speed(int by) {
    const float next = roundf(g_watch.speed * 10 + (float)by) / 10;
    g_watch.speed = next < 0.3f ? 0.3f : next > 2 ? 2 : next, g_watch.tuned = false;
}

static void time_text(char *out, size_t size, float now, float end) {
    const int a = now < 0 ? 0 : (int)now, b = (int)end;
    snprintf(out, size, "%d:%02d / %d:%02d   %d%%", a / 60, a % 60, b / 60, b % 60, (int)(g_watch.speed * 100 + 0.5f));
}
static void show_time(float now, float end) {
    if (!orb_on(&said)) return;
    const double clock = (double)sceKernelGetProcessTime() / 1e6;
    if (clock - g_watch.told < 0.5) return;
    g_watch.told = clock;
    if (!bs_alive(g_time.screen.go)) {
        void *from = used_one(k_score_ui, f_score_text), *text = from ? BS_FIELD(void *, from, f_score_text) : NULL;
        if (!bs_alive(text)) return;  // Without the game's texts there is none either.
        g_time.screen = new_screen("ReplayTime", (struct vec3){ 0, 2.9f, 7 }, (struct vec3){ -5, 0, 0 }, 0.04f, 100, 12);
        g_time.text = new_text(text, g_time.screen.tr, "", 0, 0, 5, NULL);
        BS_KEEP(g_time);
    }
    char line[80] = "REPLAY   ";
    time_text(line + 9, sizeof(line) - 9, now, end);
    CALL(text, void, (void *, void *), g_time.text, il2cpp_string_new(line)), player_carry(g_time.screen.tr);
}

static void watch_triggers(void *clock, float end) {
    static const int seconds[] = { 0, 5, 10, 30 };
    void *h = g_watch.helper;
    if (!skip.now || !bs_alive(h) || !BS_FIELD(void *, h, f_devices) || !BS_FIELD(bool, h, f_focus) || !BS_FIELD(bool, h, f_vr_focus)) return;
    for (int i = 0; i < 2; i++) {
        const float value = CALL(trigger, float, (void *, int), h, 4 + i);
        if (value > 0.8f && !g_watch.down[i]) g_watch.down[i] = true, watch_jump(clock, (float)(i ? seconds[skip.now] : -seconds[skip.now]), end);
        else if (value < 0.3f) g_watch.down[i] = false;
    }
}

// Every frame of a replay, before the sabers are placed. `last` is the time of the last thing that was recorded.
static void watch(void *clock, float last) {
    if (!g_watch.ready || BS_FIELD(int, clock, f_state)) return;  // Paused: what was chosen happens when it goes on.
    const float now = BS_FIELD(float, clock, f_time), end = watch_end(clock, last);
    void *audio = BS_FIELD(void *, clock, f_audio);
    if (now < 0.1f || !bs_alive(audio)) return;
    watch_triggers(clock, end);
    if (!g_watch.tuned) {
        g_watch.tuned = true;
        const float to = g_watch.base * g_watch.speed;
        if (g_watch.base > 0 && fabsf(to - BS_FIELD(float, clock, f_scale)) > 0.001f) {
            BS_FIELD(float, clock, f_scale) = to;
            CALL(audio_pitch, void, (void *, float), audio, to), set_pitch_of_music(1 / to);
            if (g_watch.jump < 0) set_song_time(clock, now);
            bs_log("speed %d%%", (int)(g_watch.speed * 100 + 0.5f));
        }
    }
    if (g_watch.jump >= 0) {
        const float to = g_watch.jump;
        g_watch.jump = -1;
        if (bs_alive(g_watch.sounds) && bs_alive(g_watch.updater)) {
            bs_log("from %.1f to %.1f seconds", (double)now, (double)to);
            void *all = all_of(k_energy);  // Notes that are left out give no energy. The replay must not fail because of that.
            for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) CALL(no_fail, void, (void *, bool), BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), true);
            clear_notes(), read_map_again(to), set_song_time(clock, to), g_watch.told = -1;
        }
    }
    show_time(BS_FIELD(float, clock, f_time), end);
}
static void watch_finish(void) {
    if (g_watch.ready && g_watch.base > 0 && bs_alive(g_watch.sounds)) set_pitch_of_music(1 / g_watch.base);
    g_watch.base = 0;
}

// ---- The buttons beside the pause menu
static void panel_words(void *clock, float last, bool outside) {
    char line[64];
    time_text(line, sizeof(line), g_watch.jump >= 0 ? g_watch.jump : BS_FIELD(float, clock, f_time), watch_end(clock, last));
    CALL(text, void, (void *, void *), g_panel.text, il2cpp_string_new(line));
    CALL(text, void, (void *, void *), g_panel.label[VIEW], il2cpp_string_new(outside ? "Third person" : "First person"));
}
static void show_panel(void *menu, void *clock, float last, bool outside) {
    void *bar = BS_FIELD(void *, menu, f_pause_bar), *text = BS_FIELD(void *, menu, f_pause_text);
    if (!g_watch.ready || !orb_on(&panel) || !bs_alive(bar) || !bs_alive(text)) return;
    if (g_panel.owner != menu || !bs_alive(g_panel.screen.go)) {
        static const struct { const char *text; float x, y, w; } key[7] = { { "-30 s", -27, 0, 16 }, { "-10 s", -9, 0, 16 }, { "+10 s", 9, 0, 16 }, { "+30 s", 27, 0, 16 }, { "Slower", -27, -9, 16 }, { "Faster", -9, -9, 16 }, { "", 18, -9, 34 } };
        remove_screen(&g_panel.screen), memset(&g_panel, 0, sizeof(g_panel)), g_panel.owner = menu;
        g_panel.screen = new_screen("ReplayPanel", (struct vec3){ 0 }, (struct vec3){ 0 }, 0.02f, 74, 32);
        if (!screen_pointer(&g_panel.screen)) bs_log("NOT FOUND what the pointers need, the buttons can't be pressed");
        screen_box(g_panel.screen.tr, "Replay", white_picture(), (struct rgba){ 0, 0, 0, 0.55f }, 0, 0, 74, 32, NULL);
        g_panel.text = screen_words(text, g_panel.screen.tr, 0, 10, 4.5f);
        for (int i = 0; i < 7; i++) {
            g_panel.button[i] = screen_key(text, g_panel.screen.tr, key[i].text, key[i].x, key[i].y, key[i].w, 7, &g_panel.label[i], 3.5f);
            CALL(text, void, (void *, void *), g_panel.label[i], il2cpp_string_new(key[i].text));
        }
        BS_KEEP(g_panel);
    }
    screen_beside(&g_panel.screen, CALL(comp_tr, void *, (void *), bar), 1.9f, -0.2f);
    activate(g_panel.screen.go, true), panel_words(clock, last, outside);
}
static void hide_panel(void) { activate(g_panel.screen.go, false); }
static int panel_key(const void *button) {
    if (!bs_alive(g_panel.screen.go)) return -1;
    for (int i = 0; i < 7; i++) if (g_panel.button[i] == button) return i;
    return -1;
}
