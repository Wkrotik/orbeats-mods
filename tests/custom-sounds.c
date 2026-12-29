// Files of both kinds, broken ones, and which sounds the game gets.
#define MOD_ID "custom-sounds"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/custom-sounds/mod.c"
#pragma clang diagnostic ignored "-Wc23-extensions"
static const uint8_t beep[] = {
#embed "beep.ogg"
};
static int made, given, once, crossed;
static float peak;
static struct { int frames, channels, rate; } last;
static void *create(void *name, int frames, int channels, int rate, bool stream) { return assert(name && !stream), made++, last.frames = frames, last.channels = channels, last.rate = rate, given = 0, game_new("UnityEngine.AudioClip"); }
static bool fill(void *clip, void *data, int at) {
    const int n = (int)ORB_FIELD(uint64_t, data, 0x18);
    assert(clip && at == given && n % last.channels == 0), given += n / last.channels;
    for (int i = 0; i < n; i++) peak = fmaxf(peak, fabsf(ITEM(data, i, float)));
    return given <= last.frames;
}
static void play_once(void *source, void *clip, float volume) { assert(source && clip && volume == 0.5f), once++; }
static void crossfade(void *player, void *clip, float volume, float from, float length, void *then) { assert(player && clip && volume == -4 && !from && fabsf(length - 0.25f) < 0.01f && !then), crossed++; }
static void *new_music;
static void set_music(void *player, void *clip) { assert(player), new_music = clip; }
static void put_file(const char *name, const void *data, size_t size) {
    char path[200];
    snprintf(path, sizeof(path), "%s/data/orbeats/sounds/%s", disk, name);
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, size, f) == size), fclose(f);
}
static size_t wav(uint8_t *out, int frames, int channels, int rate, int bits) {
    const uint32_t bytes = (uint32_t)(frames * channels * bits / 8), all = 36 + bytes, each = 16;
    memcpy(out, "RIFF....WAVEfmt ", 16), memcpy(out + 4, &all, 4), memcpy(out + 16, &each, 4), memset(out + 20, 0, 16), out[20] = 1, out[22] = (uint8_t)channels, memcpy(out + 24, &rate, 4), out[34] = (uint8_t)bits;
    memcpy(out + 36, "data", 4), memcpy(out + 40, &bytes, 4);
    for (uint32_t i = 0; i < bytes / 2; i++) { const int16_t v = i & 1 ? 16384 : -16384; memcpy(out + 44 + 2 * i, &v, 2); }
    return 44 + bytes;
}
int main(void) {
    static uint8_t file[2000000];
    orb = &game_api;
    DEF("UnityEngine.AudioClip", "Create", 5, create), DEF("UnityEngine.AudioClip", "SetData", 2, fill), DEF("UnityEngine.AudioSource", "PlayOneShot", 2, play_once), DEF(PLAYER, "CrossfadeTo", 5, crossfade), DEF(PLAYER, "CrossfadeToNewDefault", 1, set_music);
    DEF("UnityEngine.GameObject", "AddComponent", 1, game_same), DEF("UnityEngine.GameObject", ".ctor", 1, menu_go);
    assert(mkdtemp(disk));
    char command[300];
    snprintf(command, sizeof(command), "mkdir -p %s/data/orbeats/sounds", disk), assert(!system(command));
    struct sound s;
    put_file("a", beep, sizeof(beep)), assert(read_sound(FOLDER "/a", sizeof(beep), 10, &s) && s.channels == 1 && s.rate == 22050 && abs(s.frames - 11025) < 200), drop_sound(&s);
    assert(!read_sound(FOLDER "/a", sizeof(beep) - 1, 10, &s) && !read_sound(FOLDER "/none", 1000, 10, &s));
    for (size_t cut = 0; cut < sizeof(beep); cut += 97) put_file("a", beep, cut), read_sound(FOLDER "/a", 1 << 20, 10, &s), drop_sound(&s);
    memcpy(file, beep, sizeof(beep));
    srand(3);
    for (int i = 0; i < 1500; i++) { const size_t at = (size_t)rand() % sizeof(beep); const uint8_t old = file[at]; file[at] = (uint8_t)rand(), put_file("a", file, sizeof(beep)), read_sound(FOLDER "/a", 1 << 20, 10, &s), drop_sound(&s), file[at] = old; }
    size_t size = wav(file, 88200 * 2, 2, 44100, 16);
    put_file("a", file, size), assert(read_sound(FOLDER "/a", 32 << 20, 10, &s) && s.frames == 176400 && s.channels == 2 && s.pcm[1] == 16384), drop_sound(&s);
    assert(read_sound(FOLDER "/a", 32 << 20, 1, &s) && s.frames == 44100), drop_sound(&s);  // Too long.
    put_file("a", file, 1000), assert(read_sound(FOLDER "/a", 32 << 20, 10, &s) && s.frames == (1000 - 44) / 4), drop_sound(&s);  // Cut off.
    put_file("a", file, wav(file, 100, 1, 44100, 24)), assert(!read_sound(FOLDER "/a", 32 << 20, 10, &s));
    assert(!mapped);

    put_file("hit.ogg", beep, sizeof(beep)), put_file("miss.wav", file, wav(file, 4000, 1, 16000, 16)), put_file("failed.wav", file, wav(file, 4000, 1, 16000, 16)), put_file("menu-music.wav", file, wav(file, 200000, 2, 44100, 16));
    put_file("click.wav", "RIFF", 4);
    no_thread = true, assert(start() && g_read == COUNT && !made);
    void *ui = game_new("ui"), *stock = game_new("stock"), *manager = game_new(CUTS), *player = game_new(PLAYER), *results = game_new(RESULTS), *result = game_new("result"), *controller = game_new("controller"), *note = game_new("NoteData"), *input = game_new("input");
#define DO(cls, name, on) GAME(cls, name, (void *, void *), on, NULL)
    ORB_FIELD(void *, ui, f_clicks) = stock, DO("BasicUIAudioManager", "Start", ui), assert(ORB_FIELD(void *, ui, f_clicks) == stock && !made);  // The file is damaged.
    ORB_FIELD(float, manager, f_offset) = 8000, DO(CUTS, "Start", manager), assert(made == 2 && ORB_FIELD(float, manager, f_offset) == 8000 && ITEM(ORB_FIELD(void *, manager, f_long_cuts), 0, void *) == g_sound[HIT].clip);
    early.now = 1, DO(CUTS, "Start", manager), assert(made == 2 && !ORB_FIELD(float, manager, f_offset) && peak <= 1);
    ORB_FIELD(void *, controller, f_note) = note;
#define MISS_NOTE() GAME("ComboController", "HandleNoteWasMissed", (void *, void *, void *), manager, controller, NULL)
    MISS_NOTE(), assert(once == 1), ORB_FIELD(int, note, f_kind) = 1, MISS_NOTE(), ORB_FIELD(int, note, f_kind) = 0, ORB_FIELD(int, note, f_points) = -1, MISS_NOTE(), assert(once == 1);
    ORB_FIELD(void *, results, f_result) = result, ORB_FIELD(void *, results, f_player) = player, ORB_FIELD(int, result, f_ended) = 2;
#define RESULT() GAME(RESULTS, "DidActivate", (void *, bool, bool, bool, void *), results, true, true, true, NULL)
    RESULT(), RESULT(), assert(crossed == 2), ORB_FIELD(int, result, f_ended) = 1, RESULT(), assert(crossed == 2 && !ORB_FIELD(void *, results, f_cleared));
    g_read = 3, DO(PLAYER, "OnEnable", player), DO("VRUIControls.VRInputModule", "Process", input), assert(!new_music && !ORB_FIELD(void *, player, f_menu_music));  // Not read yet.
    g_read = COUNT, DO("VRUIControls.VRInputModule", "Process", input), assert(new_music && new_music == g_sound[MUSIC].clip && last.frames == 200000 && given == 200000), new_music = NULL;
    DO("VRUIControls.VRInputModule", "Process", input), assert(!new_music);
    player = game_new(PLAYER), DO(PLAYER, "OnEnable", player), DO("VRUIControls.VRInputModule", "Process", input), assert(!new_music && ORB_FIELD(void *, player, f_menu_music) == g_sound[MUSIC].clip);
    assert(!mapped);
    music.now = 0, assert(!clip_of(MUSIC, false));
    snprintf(command, sizeof(command), "rm -r %s", disk), assert(!system(command));
    puts("files, cuts, misses, results and music: all good");
}
