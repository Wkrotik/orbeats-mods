// Custom Sounds: your own sounds and menu music from /data/orbeats/sounds.
// It does what QuestSounds does (EnderdracheLP/QuestSounds cba0a51, which has no license); the code is our own. Not here: the music of multiplayer lobbies and volumes.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include "decode.h"

ORB_SWITCH(cuts, "Cuts, misses and bombs", true)
ORB_CHOICE(early, "Your cut sound begins", 0, "0.185 s before the note", "With the note")
ORB_SWITCH(music, "Menu music", true)
ORB_SWITCH(others, "Clicks, results and fireworks", true)

#define FOLDER "/data/orbeats/sounds"
// Short ones first, because they are needed first. The name of a sound is the name of its file.
#define SOUNDS(X) X(CLICK, "click", others, 10) X(HIT, "hit", cuts, 10) X(BAD_HIT, "bad-hit", cuts, 10) X(MISS, "miss", cuts, 10) X(BOMB, "bomb", cuts, 10) \
    X(CLEARED, "cleared", others, 30) X(FAILED, "failed", others, 30) X(FIREWORK, "firework", others, 10) X(MUSIC, "menu-music", music, 120)
#define X(id, file, option, seconds) id,
enum { SOUNDS(X) COUNT };
#undef X
#define X(id, file, option, seconds) { file, &option, seconds },
static const struct { const char *file; const struct orb_option *option; int seconds; } g_kind[COUNT] = { SOUNDS(X) };
#undef X

#define RESULTS "ResultsViewController"
#define CUTS "NoteCutSoundEffectManager"
#define PLAYER "SongPreviewPlayer"
#define FIELDS(X) \
    X(clicks, "BasicUIAudioManager", "_clickSounds") X(long_cuts, CUTS, "_longCutEffectsAudioClips") X(short_cuts, CUTS, "_shortCutEffectsAudioClips") X(offset, CUTS, "_audioSamplesBeatAlignOffset") \
    X(bad, "NoteCutSoundEffect", "_badCutSoundEffectAudioClips") X(bombs, "BombCutSoundEffectManager", "_bombExplosionAudioClips") X(bursts, "FireworkItemController", "_explosionClips") \
    X(cleared, RESULTS, "_levelClearedAudioClip") X(player, RESULTS, "_songPreviewPlayer") X(result, RESULTS, "_levelCompletionResults") X(ended, "LevelCompletionResults", "levelEndStateType") \
    X(menu_music, PLAYER, "_defaultAudioClip") X(note, "NoteController", "_noteData") X(kind, "NoteData", "<gameplayType>k__BackingField") X(points, "NoteData", "<scoringType>k__BackingField")
#define METHODS(X) \
    X(create, "UnityEngine.AudioClip", "Create", 5) X(fill, "UnityEngine.AudioClip", "SetData", 2) X(flags, "UnityEngine.Object", "set_hideFlags", 1) X(new_music, PLAYER, "CrossfadeToNewDefault", 1) \
    X(play, PLAYER, "CrossfadeTo", 5) X(go_new, "UnityEngine.GameObject", ".ctor", 1) X(go_add, "UnityEngine.GameObject", "AddComponent", 1) X(once, "UnityEngine.AudioSource", "PlayOneShot", 2)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
static BsClass *k_clip, *k_float, *k_go, *k_source;

// ---- The files are read beside the game, and become sounds of the game when they are first needed.
static struct { struct sound sound; float length; void *clip; } g_sound[COUNT];
static _Atomic int g_read;  // So many of them are done.
static void *read_all(void *unused) {
    char path[96];
    for (int i = 0; i < COUNT; i++) {
        for (int wav = 0; wav < 2 && !g_sound[i].sound.pcm; wav++) {
            snprintf(path, sizeof(path), FOLDER "/%s.%s", g_kind[i].file, wav ? "wav" : "ogg");
            if (read_sound(path, 32u << 20, g_kind[i].seconds, &g_sound[i].sound))
                g_sound[i].length = (float)g_sound[i].sound.frames / (float)g_sound[i].sound.rate, bs_log("%s: %.1f s", g_kind[i].file, (double)g_sound[i].length);
        }
        g_read = i + 1;
    }
    return unused;
}
static void *clip_of(int i, bool wait) {
    if (!orb_on(g_kind[i].option)) return NULL;
    for (int n = 0; wait && g_read <= i && n < 100; n++) sceKernelUsleep(5000);
    if (g_read <= i) return NULL;
    if (bs_alive(g_sound[i].clip)) return g_sound[i].clip;
    struct sound *s = &g_sound[i].sound;
    if (!s->pcm) return NULL;
    enum { PART = 1 << 16 };  // Not all samples at once: the game would keep that much memory.
    void *clip = ((void *(*)(void *, int, int, int, bool, BsMethod *))*(void *const *)m_create)(il2cpp_string_new(g_kind[i].file), s->frames, s->channels, s->rate, false, m_create);
    for (int at = 0; clip && at < s->frames; at += PART) {
        const int n = (s->frames - at < PART ? s->frames - at : PART) * s->channels;
        void *data = il2cpp_array_new(k_float, (uintptr_t)n);
        for (int k = 0; k < n; k++) BS_FIELD(float, data, 0x20 + 4 * (size_t)k) = (float)s->pcm[(size_t)at * (size_t)s->channels + (size_t)k] / 32768;
        if (!BS_CODE(m_fill, bool, void *, void *, int)(clip, data, at, m_fill)) clip = NULL;
    }
    drop_sound(s);
    if (!bs_alive(clip)) { bs_log("the game does not take %s", g_kind[i].file); return NULL; }
    BS_CODE(m_flags, void, void *, int)(clip, 32, m_flags), il2cpp_gchandle_new(clip, false);  // Kept in all scenes.
    return g_sound[i].clip = clip;
}
static bool replace_all(void *object, int field, int sound) {  // The game picks one of a list.
    void *clip = clip_of(sound, true), *list = clip ? il2cpp_array_new(k_clip, 1) : NULL;
    if (!list) return false;
    BS_SET_ITEM(list, 0, clip);
    BS_SET(object, field, list);
    return true;
}

// ---- Menus
static void *g_player, *g_own_player, *g_given;
static void (*o_clicks)(void *, BsMethod *), (*o_player)(void *, BsMethod *), (*o_input)(void *, BsMethod *), (*o_burst)(void *, BsMethod *), (*o_results)(void *, bool, bool, bool, BsMethod *);
static void hk_clicks(void *self, BsMethod *method) { replace_all(self, f_clicks, CLICK), o_clicks(self, method); }
static void hk_burst(void *self, BsMethod *method) { replace_all(self, f_bursts, FIREWORK), o_burst(self, method); }
static void hk_player(void *self, BsMethod *method) {
    void *clip = clip_of(MUSIC, false);
    g_player = self, BS_KEEP(g_player);
    if (clip) g_own_player = self, g_given = clip, BS_KEEP(g_own_player), BS_KEEP(g_given), BS_SET(self, f_menu_music, clip);
    o_player(self, method);
}
static void hk_input(void *self, BsMethod *method) {  // The music may be read later than the menu opens.
    o_input(self, method);
    if (g_own_player == g_player || g_read < COUNT || !bs_alive(g_player)) return;
    g_own_player = g_player, BS_KEEP(g_own_player);
    void *clip = clip_of(MUSIC, false);
    if (clip) BS_CODE(m_new_music, void, void *, void *)(g_player, clip, m_new_music);
}
static void hk_results(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    enum { CLEAR = 1, FAIL = 2 };
    void *result = BS_FIELD(void *, self, f_result), *player = BS_FIELD(void *, self, f_player), *clip;
    const int ended = result ? BS_FIELD(int, result, f_ended) : 0;
    if (ended == CLEAR && (clip = clip_of(CLEARED, true))) BS_SET(self, f_cleared, clip);
    o_results(self, first, added, enabling, method);
    if (ended != FAIL || !added || !bs_alive(player)) return;
    if ((clip = clip_of(FAILED, true))) ((void (*)(void *, void *, float, float, float, void *, BsMethod *))*(void *const *)m_play)(player, clip, -4, 0, g_sound[FAILED].length, NULL, m_play);
}

// ---- Songs
static void *g_source;  // For misses, which have no sound in the game.
static void (*o_cuts)(void *, BsMethod *), (*o_cut)(void *, BsMethod *), (*o_bombs)(void *, BsMethod *), (*o_missed)(void *, void *, BsMethod *);
static void hk_cuts(void *self, BsMethod *method) {
    if (replace_all(self, f_long_cuts, HIT)) {
        replace_all(self, f_short_cuts, HIT);
        if (early.now) BS_FIELD(float, self, f_offset) = 0;
    }
    g_source = NULL;
    if (clip_of(MISS, true)) {
        void *go = il2cpp_object_new(k_go);
        BS_CODE(m_go_new, void, void *, void *)(go, il2cpp_string_new("CustomSounds"), m_go_new);
        g_source = BS_CODE(m_go_add, void *, void *, void *)(go, il2cpp_type_get_object(il2cpp_class_get_type(k_source)), m_go_add);
        BS_KEEP(g_source);
    }
    o_cuts(self, method);
}
static void hk_cut(void *self, BsMethod *method) { replace_all(self, f_bad, BAD_HIT), o_cut(self, method); }
static void hk_bombs(void *self, BsMethod *method) { replace_all(self, f_bombs, BOMB), o_bombs(self, method); }
static void hk_missed(void *self, void *controller, BsMethod *method) {
    o_missed(self, controller, method);
    void *note = controller ? BS_FIELD(void *, controller, f_note) : NULL, *clip;
    if (!note || BS_FIELD(int, note, f_kind) == 1 || BS_FIELD(int, note, f_points) == -1 || !bs_alive(g_source)) return;  // A bomb, or a note that does not count.
    if ((clip = clip_of(MISS, false))) BS_CODE(m_once, void, void *, void *, float)(g_source, clip, 0.5f, m_once);
}

static bool start(void) {
    bool ok = bs_runtime_ready() && (k_clip = bs_class("UnityEngine.AudioClip")) && (k_float = bs_class("System.Single")) && (k_go = bs_class("UnityEngine.GameObject")) && (k_source = bs_class("UnityEngine.AudioSource"));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    if (!ok || !bs_hook("BasicUIAudioManager", "Start", 0, (void *)hk_clicks, (void **)&o_clicks) || !bs_hook(PLAYER, "OnEnable", 0, (void *)hk_player, (void **)&o_player)
        || !bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_input, (void **)&o_input) || !bs_hook(RESULTS, "DidActivate", 3, (void *)hk_results, (void **)&o_results)
        || !bs_hook("FireworkItemController", "Awake", 0, (void *)hk_burst, (void **)&o_burst) || !bs_hook(CUTS, "Start", 0, (void *)hk_cuts, (void **)&o_cuts)
        || !bs_hook("NoteCutSoundEffect", "Awake", 0, (void *)hk_cut, (void **)&o_cut) || !bs_hook("BombCutSoundEffectManager", "Start", 0, (void *)hk_bombs, (void **)&o_bombs)
        || !bs_hook("ComboController", "HandleNoteWasMissed", 1, (void *)hk_missed, (void **)&o_missed)) return false;
    bs_folder(FOLDER);
    OrbisPthread reader;
    if (scePthreadCreate(&reader, NULL, read_all, NULL, "CustomSounds") == 0) scePthreadDetach(reader); else read_all(NULL);
    return true;
}
ORB_MOD("Custom Sounds", start, &cuts, &early, &music, &others)
