// When the pitch follows the speed, and that the preview goes back to normal.
#define MOD_ID "nightcore"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/nightcore/mod.c"
static float speed = 1, pitch, music;
static int pitches;
static float get_speed(void *modifiers) { return assert(modifiers), speed; }
static void set_pitch(void *audio, float v) { assert(audio), pitch = v, pitches++; }
static void set_music(void *audio, float v) { assert(audio), music = v; }
int main(void) {
    orb = &game_api;
    DEF("GameplayModifiers", "get_songSpeedMul", 0, get_speed), DEF("AudioManagerSO", "set_musicPitch", 1, set_pitch), DEF("AudioManagerSO", "set_musicSpeed", 1, set_music);
    assert(start());
    void *installer = game_new("GameplayCoreInstaller"), *data = game_new("data"), *drill = game_new("PracticeSettings"), *panel = game_new(PANEL), *page = game_new(PAGE), *player = game_new("SongPreviewPlayer"), *audio = game_new("audio");
#define PLAY() (pitches = 0, GAME("GameplayCoreInstaller", "InstallBindings", (void *, const void *), installer, NULL), pitches)
#define DO(cls, name, on) GAME(cls, name, (void *, const void *), on, NULL)
    assert(!PLAY());
    ORB_FIELD(void *, installer, f_data) = data, ORB_FIELD(void *, installer, f_audio) = audio, assert(!PLAY());
    ORB_FIELD(void *, data, f_modifiers) = game_new("modifiers"), assert(!PLAY());
    speed = 1.2f, assert(PLAY() == 1 && pitch == 1), speed = .85f, assert(PLAY() == 1), slower.now = 0, assert(!PLAY());
    ORB_FIELD(void *, data, f_practising) = drill, ORB_FIELD(float, drill, f_practice_speed) = 1.5f, assert(PLAY() == 1), practice.now = 0, assert(!PLAY());
    DO(PANEL, "RefreshTotalMultiplierAndRankUI", panel), assert(!music);  // No player and no modifiers yet.
    ORB_FIELD(void *, player, f_menu_audio) = audio, DO("SongPreviewPlayer", "OnEnable", player), DO(PAGE, "OnDisable", page), assert(!music);
    ORB_FIELD(void *, page, f_panel) = panel, ORB_FIELD(void *, panel, f_chosen) = game_new("modifiers");
    GAME(PAGE, "DidActivate", (void *, bool, bool, bool, const void *), page, true, true, true, NULL), assert(music == 1);  // Slower songs keep their pitch, so the preview is as always.
    slower.now = 1, DO(PANEL, "RefreshTotalMultiplierAndRankUI", panel), assert(music == .85f);
    DO(PAGE, "OnDisable", page), assert(music == 1);
    preview.now = 0, music = 0, DO(PANEL, "RefreshTotalMultiplierAndRankUI", panel), DO(PAGE, "OnDisable", page), assert(!music);
    puts("songs, practice and previews: all good");
}
