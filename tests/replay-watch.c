// Jumps, speed, places and the buttons of a replay, with a stand-in for the song.
#define MOD_ID "replays"
#define MOD_VERSION "test"
#include "game.h"
#undef ITEM
#undef ORB_UNLOADED
#include "../mods/replays/mod.c"
#define SOUND "NoteCutSoundEffectManager"
#define NEAR(a, b) assert(fabsf((float)(a) - (float)(b)) < 1e-3f)

static void *sounds, *updater, *points, *energy, *helper, *score_ui;
static void *find(void *type) {
    static const char *const names[] = { SOUND, "BeatmapCallbacksUpdater", "ScoreController", "GameEnergyCounter", "PSVRHelper", "ScoreUIController" };
    void *const one[] = { sounds, updater, points, energy, helper, score_ui };
    for (int i = 0; i < 6; i++) if (!strcmp(type, names[i])) { void *a = game_array(type, 1); return ITEM(a, 0) = one[i], a; }
    return menu_materials(type);
}
static int dissolved, seeks;
static void dissolve(void *o, float s) { assert(o && s > 0), dissolved++; }
static void seek(void *clock, float from) { assert(!from), seeks++, BS_FIELD(float, clock, f_time) = BS_FIELD(float, clock, f_song_start); }
static float length(void *clock) { return assert(clock), 200; }
static float pitch, music;
static void audio_pitch(void *a, float v) { assert(a), pitch = v; }
static void music_pitch(void *a, float v) { assert(a), music = v; }
static bool no_fail;
static void set_no_fail(void *a, bool on) { assert(a), no_fail = on; }
static float pulled[2];
static float trigger(void *h, int hand) { return assert(h == helper && (hand == 4 || hand == 5)), pulled[hand - 4]; }
static float stands[7];
static void get_local(void *tr, float *at) { assert(tr), at[0] = 1, at[1] = 0, at[2] = 5; }
static void set_local(void *tr, const float *at, const float *way) { assert(tr), memcpy(stands, at, 12), memcpy(stands + 3, way, 16); }
static char words[60][80];
static void *label[60];
static void set_text(void *l, void *text) { int i = 0; while (label[i] && label[i] != l) assert(++i < 60); label[i] = l, snprintf(words[i], 80, "%s", game_text(text)); }
static const char *text_of(const void *l) { for (int i = 0; i < 60; i++) if (label[i] == l) return words[i]; return ""; }
#define CLICK(b) GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), b, NULL, NULL)

int main(void) {
    assert(watch_target(100, 30, 120) == 120 && watch_target(5, -30, 120) == 0.1f && watch_target(50, -10, 120) == 40 && watch_target(130, 5, 120) == 130);
    orb = &game_api, game_menus();
    DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, find), DEF("TMPro.TMP_Text", "set_text", 1, set_text);
    DEF("AudioTimeSyncController", "SeekTo", 1, seek), DEF("AudioTimeSyncController", "get_songLength", 0, length), DEF("UnityEngine.AudioSource", "set_pitch", 1, audio_pitch), DEF("AudioManagerSO", "set_musicPitch", 1, music_pitch);
    DEF("GameEnergyCounter", "set_noFail", 1, set_no_fail), DEF("PSVRHelper", "GetTriggerValue", 1, trigger);
    DEF("UnityEngine.Transform", "get_localPosition_Injected", 1, get_local), DEF("UnityEngine.Transform", "SetLocalPositionAndRotation_Injected", 2, set_local);
    DEF("GameNoteController", "Dissolve", 1, dissolve), DEF("ObstacleController", "Dissolve", 1, dissolve);
    assert(bs_runtime_ready() && watch_ready());
#define X(id, cls, name) f_##id = bs_field(cls, name);
    FIELDS(X)
#undef X

    // The song: two notes in the air, a wall that is gone, and what waits for them.
    void *clock = game_new("AudioTimeSyncController"), *objects = game_new("BeatmapObjectManager"), *list = game_new("List"), *items = game_array(NULL, 4), *callbacks = game_new("BeatmapCallbacksController"), *lists = game_new("Dictionary"), *times = game_new("List");
    sounds = game_new(SOUND), updater = game_new("BeatmapCallbacksUpdater"), points = game_new("ScoreController"), energy = game_new("GameEnergyCounter"), helper = game_new("PSVRHelper"), score_ui = game_new("ScoreUIController");
    BS_FIELD(void *, clock, f_audio) = game_new("audio"), BS_FIELD(float, clock, f_scale) = 1.2f, BS_FIELD(void *, sounds, f_sound_objects) = objects, BS_FIELD(void *, sounds, f_sound_audio) = game_new("AudioManagerSO");
    BS_FIELD(void *, objects, f_objects) = list, BS_FIELD(void *, list, 0x10) = items, BS_FIELD(int, list, 0x18) = 3;
    ITEM(items, 0) = game_new("GameNoteController"), ITEM(items, 1) = game_new("ObstacleController"), ITEM(items, 2) = game_new("ObstacleController"), ((struct object *)ITEM(items, 2))->alive = NULL;
    BS_FIELD(void *, updater, f_callbacks) = callbacks, BS_FIELD(void *, callbacks, f_lists) = lists, BS_FIELD(float, callbacks, f_before) = 50;
    struct entry { int hash, next; float key; void *value; };
    char *entries = calloc(1, 0x20 + 3 * sizeof(struct entry));
    void *in_time[2] = { game_new("CallbacksInTime"), game_new("CallbacksInTime") };
    for (int i = 0; i < 2; i++) BS_FIELD(void *, in_time[i], f_last_node) = clock, BS_FIELD(struct entry, entries, 0x20 + sizeof(struct entry) * (size_t)(2 * i)) = (struct entry){ 5, -1, 1, in_time[i] };
    BS_FIELD(struct entry, entries, 0x20 + sizeof(struct entry)) = (struct entry){ -1, 0, 0, NULL };  // One that was removed.
    BS_FIELD(void *, lists, 0x18) = entries, BS_FIELD(int, lists, 0x20) = 3;
    BS_FIELD(void *, points, f_note_times) = times, BS_FIELD(int, times, 0x18) = 2;
    BS_FIELD(void *, helper, f_devices) = clock, BS_FIELD(bool, helper, f_focus) = BS_FIELD(bool, helper, f_vr_focus) = true, BS_FIELD(void *, score_ui, f_score_text) = menu_new(NULL, NULL);

    // The song has a speed of its own, 120%. At 100% nothing is touched.
    pulled[1] = 1, watch_begin(clock), BS_FIELD(float, clock, f_time) = 50;
    watch(clock, 180), assert(!seeks && !pitch && !dissolved);  // The trigger that started it is still held.
    assert(!strcmp(text_of(g_time.text), "REPLAY   0:50 / 3:00   100%"));
    pulled[1] = 0, watch(clock, 180), pulled[1] = 1, watch(clock, 180), assert(seeks == 1 && dissolved == 2 && no_fail);
    NEAR(BS_FIELD(float, clock, f_time), 55), NEAR(BS_FIELD(float, callbacks, f_filter), 55);
    assert(!BS_FIELD(float, callbacks, f_before) && !BS_FIELD(void *, in_time[0], f_last_node) && !BS_FIELD(void *, in_time[1], f_last_node) && !BS_FIELD(int, times, 0x18));
    watch(clock, 180), assert(seeks == 1);  // Once for each pull.
    pulled[0] = 1, skip.now = 3, watch(clock, 180), assert(seeks == 2), NEAR(BS_FIELD(float, clock, f_time), 25);
    pulled[0] = pulled[1] = 0, watch(clock, 180), skip.now = 0, pulled[0] = 1, watch(clock, 180), assert(seeks == 2);
    watch_speed(-1), watch(clock, 180), assert(seeks == 3), NEAR(pitch, 1.08f), NEAR(music, 1 / 1.08f), NEAR(BS_FIELD(float, clock, f_scale), 1.08f), NEAR(BS_FIELD(float, clock, f_time), 25);
    for (int i = 0; i < 30; i++) watch_speed(1);
    NEAR(g_watch.speed, 2);
    for (int i = 0; i < 30; i++) watch_speed(-1);
    NEAR(g_watch.speed, 0.3f);
    watch_finish(), NEAR(music, 1 / 1.2f);

    // While the song is paused, the buttons choose, and it happens when the song goes on.
    static struct frame two[2] = { { .t = 0 }, { .t = 180 } };
    void *menu = game_new("PauseMenuManager"), *manager = game_new("SaberManager");
    BS_FIELD(void *, menu, f_pause_bar) = game_new("bar"), BS_FIELD(void *, menu, f_pause_text) = menu_new(NULL, NULL);
#define X(id, cls, name, argc) m_##id = bs_method(cls, name, argc);
    METHODS(X)
#undef X
    assert(bs_hook("PauseMenuManager", "ShowMenu", 0, (void *)hk_pause, (void **)&o_pause) && bs_hook("PauseMenuManager", "StartResumeAnimation", 0, (void *)hk_resume, (void **)&o_resume));
    assert(bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click));
    GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL), assert(!g_panel.screen.go);  // Not a replay.
    g_frames = two, g_info.frames = 2, g_mode = PLAY, g_clock = clock, g_manager = manager, BS_FIELD(float, clock, f_scale) = 1, BS_FIELD(float, clock, f_time) = 60, BS_FIELD(int, clock, f_state) = 1;
    watch_begin(clock), GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL);
    assert(MENU(g_panel.screen.go).on && !strcmp(text_of(g_panel.text), "1:00 / 3:00   100%") && !strcmp(text_of(g_panel.label[VIEW]), "First person"));
    CLICK(g_panel.button[ON_30]), CLICK(g_panel.button[BACK_10]), CLICK(g_panel.button[SLOWER]), assert(!strcmp(text_of(g_panel.text), "1:20 / 3:00   90%"));
    seeks = 0, watch(clock, 180), assert(!seeks);
    CLICK(g_panel.button[VIEW]), assert(g_stand.outside && !strcmp(text_of(g_panel.label[VIEW]), "Third person"));
    NEAR(stands[0], 1.9f), NEAR(stands[1], 0.3f), NEAR(stands[2], 3), NEAR(stands[4], -0.130526f), NEAR(stands[6], 0.991445f);  // Where it was before there were options.
    CLICK(g_panel.button[VIEW]), assert(!g_stand.outside && !g_tries), NEAR(stands[0], 1), NEAR(stands[2], 5), NEAR(stands[6], 1);
    GAME("PauseMenuManager", "StartResumeAnimation", (void *, void *), menu, NULL), assert(!MENU(g_panel.screen.go).on);
    BS_FIELD(int, clock, f_state) = 0, watch(clock, 180), NEAR(BS_FIELD(float, clock, f_time), 80), NEAR(BS_FIELD(float, clock, f_scale), 0.9f), assert(seeks == 1);
    const int made = menu_count;
    GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL), assert(menu_count == made && MENU(g_panel.screen.go).on);
    puts("jumps, speed and places of a replay: all good");
}
